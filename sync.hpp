#pragma once
#include "service.hpp"
namespace cs {
inline bool trustedBackup(const J &row,const J &settings){
    string title=row.at("title_id"), file=row.at("filename"), root=row.at("destination");
    if(!titleId(title) || !filenameOK(file) || !file.ends_with(".zip") ||
        row.at("path")!=root+"/"+title+"/"+file) return false;
    if(root=="/data/ProsperoMgr/save_backups") return true;
    if((!root.starts_with("/mnt/usb") && !root.starts_with("/mnt/ext0/")) || root.find("..")!=string::npos) return false;
    for(auto &d:settings.at("destinations")) if(d.at("path")==root) return true;
    return false;
}
inline void Service::tick(){
    try {
        auto state=pro("saves/backup-config");
        if(time(nullptr)>=nextInventory) inventory();
        lock_guard lock(guard);
        online=true;
        automatic=state.at("enabled").get<bool>();
    } catch(...){
        lock_guard lock(guard);
        online=false;
        nextInventory=0;
    }
}
#ifndef _WIN32
// On restart look for a changed save that never made it into a Prospero ZIP.
// Make at most one request per sweep, only after settling and with no game open.
inline void recover(Service &svc,const J &users,const J &settings,const J &backups){
    if(!settings.at("enabled").get<bool>() || users.empty()) return;
    time_t now=time(nullptr);
    map<string,time_t> latest;
    for(auto &b:backups) if(trustedBackup(b,settings)){
        string title=b.at("title_id");
        latest[title]=max(latest[title],b.at("created_unix").get<time_t>());
    }
    for(auto &[uid,when]:users.items()){
        for(auto kind:{"savedata_prospero","savedata"}){
            string root="/user/home/"+uid+"/"+kind;
            error_code err;
            for(auto &folder:fs::directory_iterator(root,err)){
                string title=folder.path().filename().string();
                if(!titleId(title) || !fs::is_directory(folder.symlink_status())) continue;
                time_t newest=0;
                for(auto &file:fs::directory_iterator(folder.path())){
                    struct stat st{};
                    if(lstat(file.path().c_str(),&st)==0 && S_ISREG(st.st_mode)) newest=max(newest,st.st_mtime);
                }
                if(newest<=max(when.get<time_t>(),latest[title]) ||
                    newest>now-max(60,settings.value("settle_seconds",15)+30)) continue;
                if(!svc.active(uid,when.get<time_t>()) || !svc.pro("titles/running").at("title_id").get<string>().empty()) return;
                check(svc.pro("saves/backup-now",{{"title_id",title}}).value("ok",false));
                return;
            }
        }
    }
}
#endif
inline void Service::runBackups(){
    J users=J::object();
    {
        lock_guard lock(guard);
        if(!online) return;
        for(auto &[id,account]:config["accounts"].items())
            if(userId(id) && account.value("enabled",false) && profiles.contains(id)) users[id]=account.at("joined");
    }
    if(users.empty()) return;
    auto settings=pro("saves/backup-config");
    auto rows=pro("saves/backups").at("backups");
    check(rows.is_array());
    // Stage only this profile's files. The outbox survives a restart and
    // does not depend on Prospero retaining its five original versions.
    for(auto &[uid,when]:users.items()){
        time_t joined=when.get<time_t>();
        string prefix=uid+"-"+to_string(joined)+"-";
        string tmp=dir+"/staging.part";
        for(auto &row:rows){
            if(!active(uid,joined)) break;
            if(!trustedBackup(row,settings)) continue;
            string path=row.at("path"),title=row.at("title_id");
            string key=path+"@"+to_string(row.at("created_unix").get<time_t>())+"-"+to_string(row.at("size_bytes").get<uint64_t>());
            {
                lock_guard lock(guard);
                if(!active(uid,joined) || config["accounts"][uid]["seen"].contains(key)) continue;
            }
            try {
                check(fs::is_regular_file(fs::symlink_status(path)) && fs::file_size(path)==row.at("size_bytes").get<uint64_t>());
                auto bytes=fs::file_size(path);
                check(bytes<16ULL*1024*1024*1024 && fs::space(dir).available>bytes+512ULL*1024*1024);
                string hash=isolate(path,uid,title,tmp);
                lock_guard lock(guard);
                if(!active(uid,joined)) {fs::remove(tmp);break;}
                auto &a=config["accounts"][uid];
                if(!hash.empty()){
                    string name=title+"-"+hash+".zip";
                    string target=dir+"/"+prefix+name;
                    if(!a["sent"].contains(name) && !fs::exists(target)){
                        fs::rename(tmp,target);
                        record(uid,row.value("title_name",title),"pending",name);
                    } else fs::remove(tmp);
                }
                a["seen"][key]=time(nullptr);
                if(a["seen"].size()>3000) a["seen"].erase(a["seen"].begin());
                save();
            } catch(...){
                error_code ec;fs::remove(tmp,ec);
                lock_guard lock(guard);
                notice="Um ZIP não pôde ser validado. Confira o espaço livre e os backups no Prospero.";
            }
        }
        string token;
        for(auto &file:fs::directory_iterator(dir)){
            string local=file.path().filename().string();
            if(!local.starts_with(prefix)||!file.is_regular_file() || file.is_symlink()) continue;
            string name=local.substr(prefix.size());
            if(name.size()!=78 || !titleId(name.substr(0,9)) || name[9]!='-' || !name.ends_with(".zip") ||
                name.substr(10,64).find_first_not_of("0123456789abcdef")!=string::npos) continue;
            if(!active(uid,joined)) break;
            try {
                check(isolate(file.path().string(),uid,name.substr(0,9),"")==name.substr(10,64));
            } catch(...){
                lock_guard lock(guard);
                notice="Um arquivo da fila falhou na validação e não foi enviado.";
                record(uid,titles.value(name.substr(0,9),name.substr(0,9)),"failed",name);
                continue;
            }
            try {
                if(token.empty()) token=accessToken(uid,joined);
                upload(token,uid+"-"+name,file.path().string(),[&]{return active(uid,joined);});
                lock_guard lock(guard);
                if(!active(uid,joined)) break;
                auto &a=config["accounts"][uid];
                a["sent"][name]=time(nullptr);
                a["lastSync"]=time(nullptr);
                record(uid,titles.value(name.substr(0,9),name.substr(0,9)),"success",name);
                save();
                fs::remove(file.path());
                notice.clear();
            }catch(...){
                lock_guard lock(guard);
                if(active(uid,joined)) notice="Envio pendente. Confira a internet e o vínculo do OneDrive. O ZIP ficou no console.";
                break;
            }
        }
    }
#ifndef _WIN32
    recover(*this,users,settings,rows);
#endif
}
}
