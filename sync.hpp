#pragma once
#include "service.hpp"
namespace cs {
inline void Service::inventory(){
    check(directory(home));
    J users=J::object();
    for(auto &folder:fs::directory_iterator(home)){
        auto id=folder.path().filename().string();
        if(!userId(id)||!fs::is_directory(folder.symlink_status())) continue;
        set<string> titles;
        for(string kind:{"savedata_prospero","savedata"}){
            auto root=folder.path()/kind;
            if(!directory(root))continue;
            for(auto &game:fs::directory_iterator(root)){
                auto title=game.path().filename().string();
                if(titleId(title)&&fs::is_directory(game.symlink_status()))titles.insert(title);
            }
        }
        if(titles.empty())continue;
        J list=J::array();
        for(auto &title:titles)list.push_back({{"id",title},{"name",title}});
        users[id]={{"id",id},{"name",displayName(id)},{"games",titles.size()},{"titles",list}};
    }
    lock_guard lock(guard);
    profiles=std::move(users);
    online=true;
    if(!automatic())return;
    // Persisted metadata catches a close or reboot that happened while offline.
    for(auto &[id,a]:config["accounts"].items()){
        if(!a.value("enabled",false)||!profiles.contains(id))continue;
        for(auto &item:profiles[id]["titles"]){
            string title=item.at("id");
            try {
                auto snap=inspect(home,id,title);
                if(!snap.files.empty() && a.at("baseline").value(title,"")!=snap.stamp)
                    schedule(id,title,false,false,a.at("joined").get<time_t>());
            } catch(...){notice="scan";}
        }
    }
}
inline void Service::process(const string &key,int64_t now,const optional<string> &game){
    unique_lock lock(guard);
    if(!jobs.contains(key))return;
    Job &entry=jobs.at(key);
    if(!entry.local && (!active(entry.uid,entry.account) || (!entry.manual && !automatic()))){
        jobs.erase(key);return;
    }
    if(!game || *game==entry.title){entry.since=-1;return;}
    auto snap=inspect(home,entry.uid,entry.title);
    if(snap.files.empty()){jobs.erase(key);return;}
    if(!entry.manual && config["accounts"][entry.uid]["baseline"].value(entry.title,"")==snap.stamp){
        jobs.erase(key);return;
    }
#ifdef CLOUDSAVE_PS5
    now=clockMilliseconds();
#endif
    if(!stable(entry,game,snap,now,delay()))return;
    Job job=entry;
    lock.unlock();
    string tmp=dir+"/staging.part";
    try {
        check(fs::space(dir).available>snap.bytes+128ULL*1024*1024);
        auto before=runningTitle();
        check(before && *before!=job.title);
        auto hash=createZip(snap,job.uid,job.title,tmp);
        check(!hash.empty() && inspect(home,job.uid,job.title).stamp==snap.stamp);
        auto after=runningTitle();
        check(after && *after!=job.title);
        lock.lock();
        if(!jobs.contains(key)||jobs.at(key).generation!=job.generation||
            (!job.local && !active(job.uid,job.account))){fs::remove(tmp);return;}
        string name=job.title+"-"+hash+".zip";
        string target=dir+"/"+(job.local?"local/"+job.uid+"-":job.uid+"-"+to_string(job.account)+"-")+name;
        if(job.local){
            if(!fs::exists(target))fs::rename(tmp,target);else fs::remove(tmp);
            record(job.uid,job.title,"local","local-"+name);
        } else {
            auto &account=config["accounts"][job.uid];
            if(!account["sent"].contains(name) && !fs::exists(target)){
                fs::rename(tmp,target);
                record(job.uid,job.title,"pending",name);
            } else fs::remove(tmp);
            account["baseline"][job.title]=snap.stamp;
        }
        save();
        jobs.erase(key);
        notice.clear();
    }catch(...){
        error_code e;fs::remove(tmp,e);
        if(!lock.owns_lock())lock.lock();
        if(jobs.contains(key))jobs.at(key).since=-1;
        notice="storage";
    }
}
inline void Service::tick(int64_t now){
    auto game=runningTitle();
    bool closed=false;
    {
        lock_guard lock(guard);
        available=game.has_value();
        if(game && *game!=previous){
            closed=titleId(previous);
            previous=*game;
        }
    }
    if(closed || now>=nextInventory){
        try{inventory();nextInventory=now+60000;}
        catch(...){lock_guard lock(guard);online=false;nextInventory=now+5000;}
    }
    vector<string> keys;
    {lock_guard lock(guard);for(auto &[k,j]:jobs)keys.push_back(k);}
    for(auto &key:keys)try{process(key,now,game);}
    catch(...){lock_guard lock(guard);if(jobs.contains(key))jobs[key].since=-1;notice="scan";}
}
inline void Service::runBackups(){
    J users=J::object();
    {
        lock_guard lock(guard);
        for(auto &[id,a]:config["accounts"].items())
            if(userId(id) && a.value("enabled",false) && profiles.contains(id))
                users[id]={{"joined",a.at("joined")},{"provider",a.at("provider")}};
    }
    for(auto &[uid,account]:users.items()){
        time_t joined=account.at("joined").get<time_t>();
        string prefix=uid+"-"+to_string(joined)+"-";
        if(retryAt[prefix]>clockMilliseconds())continue;
        string token;
        for(auto &file:fs::directory_iterator(dir)){
            string local=file.path().filename().string();
            if(!local.starts_with(prefix)||!file.is_regular_file() || file.is_symlink()) continue;
            string name=local.substr(prefix.size());
            if(name.size()!=78 || !titleId(name.substr(0,9)) || name[9]!='-' || !name.ends_with(".zip") ||
                name.substr(10,64).find_first_not_of("0123456789abcdef")!=string::npos) continue;
            if(!active(uid,joined)) break;
            if(retryAt.contains(local) && retryAt[local]>clockMilliseconds())continue;
            try {
                check(isolate(file.path().string(),uid,name.substr(0,9),"")==name.substr(10,64));
            } catch(...){
                lock_guard lock(guard);
                notice="invalid";
                record(uid,name.substr(0,9),"failed",name);
                retryAt[local]=clockMilliseconds()+3600000;
                continue;
            }
            try {
                if(token.empty()) token=accessToken(uid,joined);
                auto linked=[&]{return active(uid,joined);};
                if(account.at("provider")=="google")uploadGoogle(token,uid+"-"+name,file.path().string(),linked);
                else upload(token,uid+"-"+name,file.path().string(),linked);
                lock_guard lock(guard);
                if(!active(uid,joined)) break;
                auto &a=config["accounts"][uid];
                a["sent"][name]=time(nullptr);
                a["lastSync"]=time(nullptr);
                record(uid,name.substr(0,9),"success",name);
                save();
                fs::remove(file.path());
                notice.clear();
            }catch(...){
                lock_guard lock(guard);
                retryAt[prefix]=clockMilliseconds()+60000;
                if(active(uid,joined))notice="queue";
                break;
            }
        }
    }
}
}
