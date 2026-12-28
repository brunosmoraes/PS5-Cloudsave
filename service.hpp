#pragma once
#include "watch.hpp"
#include <thread>
#include <mutex>
#include <chrono>
#include <cstdio>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace cs {
using namespace std;
struct ApiError { int code; string message; };
inline void require(bool ok,const string &message,int code=400){ if(!ok) throw ApiError{code,message}; }
inline void writePrivate(const string &path,const J &state){
    string tmp=path+".new", data=state.dump();
    FILE *f=fopen(tmp.c_str(),"wb");
    check(f!=nullptr);
#ifndef _WIN32
    bool ok=fchmod(fileno(f),0600)==0;
#else
    bool ok=true;
#endif
    ok=ok && fwrite(data.data(),1,data.size(),f)==data.size() && fflush(f)==0;
#ifndef _WIN32
    ok=ok && fsync(fileno(f))==0;
#endif
    ok=fclose(f)==0 && ok;
#ifdef _WIN32
    if(ok) fs::remove(path); // isolated test fixture only
#endif
    check(ok && std::rename(tmp.c_str(),path.c_str())==0);
}
struct Service {
    string dir;
    fs::path home;
    recursive_mutex guard;
    J config=J::object(),profiles=J::object(),pending=J::object();
    bool online=false,available=false;
    string notice,previous;
    int64_t nextInventory=0;
    map<string,uint64_t> linkGeneration;
    uint64_t revision=0;
    map<string,Job> jobs;
    map<string,int64_t> retryAt; // Owned by the sender thread only.
    explicit Service(string folder,string games="/user/home"):dir(folder),home(games){
        fs::create_directories(dir+"/local");
#ifndef _WIN32
        check(chmod(dir.c_str(),0700)==0);
#endif
        if(fs::exists(dir+"/state.json")){
            ifstream f(dir+"/state.json");
            f>>config;
            check(config.is_object());
        }
        if(!config.contains("accounts")) config["accounts"]=J::object();
        if(!config.contains("history")) config["history"]=J::array();
        if(!config.contains("clients"))config["clients"]=J::object();
        if(config.contains("client")){
            config["clients"]["onedrive"]={{"id",config["client"]}};
            config.erase("client");
        }
        for(auto &[id,a]:config["accounts"].items()){
            if(!a.contains("provider")){a["provider"]="onedrive";a["enabled"]=false;}
        }
    }
    void save(){ writePrivate(dir+"/state.json",config); }
    bool automatic() const {return config.value("automatic",true);}
    int delay() const {return clamp(config.value("settleSeconds",5),1,120);}
    J status(){
        lock_guard lock(guard);
        J list=J::array();
        for(auto &[id,profile]:profiles.items()){
            J item=profile;
            J a=config["accounts"].value(id,J::object());
            item["linked"]=a.contains("refresh");
            item["enabled"]=a.value("enabled",false);
            item["provider"]=a.empty()?"":a.value("provider","")=="google"?"Google Drive":"OneDrive";
            item["lastSync"]=a.contains("lastSync")?a["lastSync"]:J(nullptr);
            list.push_back(item);
        }
        return {{"console",{{"online",online},{"automatic",automatic()},{"settleSeconds",delay()},
                {"name","PlayStation 5"},{"game",previous},{"appId",lastAppId()},{"monitorReady",available}}},
            {"profiles",list},{"history",config["history"]},{"cloudReady",config["clients"].contains("onedrive")},
            {"googleReady",config["clients"].contains("google")},{"message",!online?"scan":!available?"unsupported":notice}};
    }
    void schedule(string id,string title,bool local,bool manual,time_t account) {
        auto key=id+"/"+title+(local?"/local":"/cloud");
        if(jobs.contains(key)&&!manual)return;
        jobs[key]=Job{id,title,"",local,manual,account,-1,++revision};
    }
    J baselines(const string &id){
        J stamps=J::object();
        for(auto &game:profiles.at(id).at("titles")){
            string title=game.at("id");
            stamps[title]=inspect(home,id,title).stamp;
        }
        return stamps;
    }
    J action(const string &path,const J &body){
        unique_lock lock(guard);
        auto persist=[&](auto change){
            J before=config;
            try{change();save();}catch(...){config=std::move(before);throw;}
            return J{{"ok",true}};
        };
        if(path=="/api/automatic"){
            int seconds=body.value("settleSeconds",delay());
            require(body.contains("enabled") && body["enabled"].is_boolean() && seconds>=1 && seconds<=120,"bad_request");
            auto reply=persist([&]{
                if(!automatic() && body.at("enabled")==true)
                    for(auto &[id,a]:config["accounts"].items())
                        if(a.value("enabled",false) && profiles.contains(id))a["baseline"]=baselines(id);
                config["automatic"]=body["enabled"];
                config["settleSeconds"]=seconds;
            });
            if(!automatic())erase_if(jobs,[](const auto &j){return !j.second.manual;});
            return reply;
        }
        string provider=body.value("provider","onedrive");
        auto &clients=config["clients"];
        auto &accounts=config["accounts"];
        if(path=="/api/client"){
            string client=body.value("clientId",""),secret=body.value("clientSecret","");
            require((provider=="onedrive" && validId(client)) || (provider=="google" &&
                client.ends_with(".apps.googleusercontent.com") && client.size()<256 &&
                client.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_")==string::npos &&
                !secret.empty() && secret.size()<=256),"client_invalid");
            for(auto &a:accounts)require(a.value("provider","")!=provider,"client_locked",409);
            for(auto &a:pending)require(a.value("provider","")!=provider,"client_locked",409);
            return persist([&]{
                clients[provider]={{"id",client}};
                if(provider=="google") clients[provider]["secret"]=secret;
            });
        }
        string id=body.value("id","");
        require(userId(id) && profiles.contains(id),"profile_missing",404);
        if(path=="/api/link"){
            require(clients.contains(provider),"no_client",409);
            require(!accounts.contains(id),"already_linked",409);
            J client=clients.at(provider);
            auto generation=++linkGeneration[id];
            pending.erase(id);
            lock.unlock();
            J code;
            try{code=device(client);}catch(...){throw ApiError{502,"auth_failed"};}
            string url=code.value(provider=="google"?"verification_url":"verification_uri","");
            bool allowed=provider=="google" ? (url=="https://www.google.com/device" || url=="https://google.com/device")
                : (url=="https://www.microsoft.com/devicelogin" || url=="https://microsoft.com/devicelogin");
            require(allowed,"auth_failed",502);
            int expires=clamp(code.value("expires_in",900),30,1800);
            lock.lock();
            require(linkGeneration[id]==generation && config.at("clients").at(provider)==client && !config.at("accounts").contains(id),"busy",409);
            int interval=max(5,code.value("interval",5));
            pending[id]={{"secret",code.at("device_code")},{"interval",interval},{"provider",provider},
                {"next",time(nullptr)+interval},{"until",time(nullptr)+expires}};
            return {{"url",url},
                {"code",code.at("user_code")},{"expires",expires}};
        }
        if(path=="/api/backup"){
            string title=body.value("title","");
            bool local=body.value("local",false);
            auto &games=profiles.at(id).at("titles");
            require(titleId(title)&&any_of(games.begin(),games.end(),[&](auto &t){return t.at("id")==title;}),"bad_request");
            require(local || (accounts.contains(id)&&accounts[id].value("enabled",false)),"not_linked",409);
            schedule(id,title,local,true,local?0:accounts[id]["joined"].get<time_t>());
            notice="waiting";
            return {{"ok",true}};
        }
        if(path=="/api/settings"){
            require(accounts.contains(id) && accounts[id].contains("refresh"),"not_linked",409);
            require(body.contains("enabled") && body["enabled"].is_boolean(),"bad_request");
            return persist([&]{
                if(body["enabled"]==true && !accounts[id].value("enabled",false))accounts[id]["baseline"]=baselines(id);
                accounts[id]["enabled"]=body.at("enabled");
                if(body["enabled"]==false)erase_if(jobs,[&](const auto &j){return j.second.uid==id&&!j.second.local;});
                notice.clear();
            });
        }
        if(path=="/api/unlink"){
            ++linkGeneration[id];
            pending.erase(id);
            erase_if(jobs,[&](const auto &j){return j.second.uid==id&&!j.second.local;});
            return persist([&]{accounts.erase(id);notice.clear();});
        }
        throw ApiError{404,"bad_request"};
    }
    void authorize(){
        unique_lock lock(guard);
        auto now=time(nullptr);
        string id;
        for(auto &[uid,job]:pending.items()) if(job["next"]<=now){id=uid;break;}
        if(id.empty()) return;
        auto job=pending.at(id);
        if(job["until"]<=now){pending.erase(id);notice="auth_expired";return;}
        J client=config.at("clients").at(job.at("provider").get<string>());
        pending[id]["next"]=now+job["interval"].get<int>();
        lock.unlock();
        auto reply=exchange(client,job.at("secret"),false);
        lock.lock();
        if(!pending.contains(id) || pending[id]["secret"]!=job["secret"]) return;
        string err=reply.data.value("error","");
        if(err=="authorization_pending") return;
        if(err=="slow_down"){pending[id]["interval"]=job["interval"].get<int>()+5;pending[id]["next"]=now+pending[id]["interval"].get<int>();return;}
        if(reply.status>=500 || reply.status==429) return;
        pending.erase(id);
        if(reply.status!=200 || reply.data.value("refresh_token","").empty()){
            notice="auth_failed";return;
        }
        auto &a=config["accounts"][id];
        a={{"provider",job["provider"]},{"refresh",reply.data["refresh_token"]},{"enabled",false},{"joined",max(now,config.value("serial",time_t(0))+1)},{"baseline",J::object()},{"sent",J::object()}};
        config["serial"]=a["joined"];
        try {save();} catch(...){config["accounts"].erase(id);throw;}
        notice="linked";
    }
    bool active(const string &id,time_t joined){
        lock_guard lock(guard);
        auto &accounts=config["accounts"];
        return profiles.contains(id) && accounts.contains(id) && accounts.at(id).value("enabled",false) &&
            accounts.at(id).value("joined",time_t(0))==joined;
    }
    string accessToken(const string &id,time_t joined){
        unique_lock lock(guard);
        check(active(id,joined));
        J client=config.at("clients").at(config["accounts"][id]["provider"].get<string>());
        string secret=config["accounts"][id].at("refresh");
        lock.unlock();
        auto tokens=success(exchange(client,secret,true));
        string access=tokens.at("access_token");
        lock.lock();
        check(active(id,joined));
        if(tokens.contains("refresh_token")){
            config["accounts"][id]["refresh"]=tokens["refresh_token"];
            save();
        }
        return access;
    }
    void record(const string &id,const string &title,const string &status,const string &version){
        J &h=config["history"];
        for(auto it=h.begin();it!=h.end();++it){
            if(it->value("profile","")==id && it->value("version","")==version){h.erase(it);break;}
        }
        h.insert(h.begin(),J{{"profile",id},{"title",title},{"status",status},{"time",time(nullptr)},{"version",version}});
        if(h.size()>50) h.erase(h.end()-1);
    }
    void runBackups();
    void tick(int64_t now=clockMilliseconds());
    void inventory();
    void process(const string &key,int64_t now,const optional<string> &game);
};
}
