#pragma once
#include "watch.hpp"
#include "native/state_store.hpp"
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
    try{storePrivate(path,state.dump());}
    catch(const StoreError &e){throw ApiError{500,e.code};}
}
inline string trimmed(string value){
    constexpr char blanks[]=" \t\r\n\f\v";
    value.erase(0,value.find_first_not_of(blanks));
    value.erase(value.find_last_not_of(blanks)+1);
    return value;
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
    // Never persist authorization codes or diagnostic replies.
    J linkErrors=J::object(),cloudCheck=nullptr;
    string lastErrorId;
    void failLink(const string &id,const string &provider,const string &error){
        pending.erase(id);
        lastErrorId=id;
        linkErrors[id]={{"id",id},{"provider",provider},{"error",error}};
    }
    void expireLinks(time_t now){
        for(auto it=pending.begin();it!=pending.end();){
            if(it->at("until")>now){++it;continue;}
            string id=it.key(),provider=it->at("provider");
            ++it;
            failLink(id,provider,"auth_expired");
        }
    }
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
            item["pendingLink"]=pending.contains(id)?
                J{{"provider",pending.at(id).at("provider")},{"generation",linkGeneration.at(id)}}:J(nullptr);
            item["linkError"]=linkErrors.value(id,J(nullptr));
            item["linked"]=a.contains("refresh");
            item["enabled"]=a.value("enabled",false);
            item["provider"]=a.empty()?"":a.value("provider","")=="google"?"Google Drive":"OneDrive";
            item["lastSync"]=a.contains("lastSync")?a["lastSync"]:J(nullptr);
            list.push_back(item);
        }
        return {{"cloudCheck",cloudCheck},{"console",{{"online",online},{"automatic",automatic()},{"settleSeconds",delay()},
                {"name","PlayStation 5"},{"game",previous},{"appId",lastAppId()},{"monitorReady",available}}},
            {"linkError",linkErrors.value(lastErrorId,J(nullptr))},{"profiles",list},{"history",config["history"]},{"cloudReady",config["clients"].contains("onedrive")},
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
        if(path=="/api/checkCloud"){
            if(cloudCheck.is_null() || !cloudCheck.at("running").get<bool>())
                cloudCheck={{"running",true},{"results",J::object()}};
            return {{"ok",true}};
        }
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
        string provider=textField(body,"provider");
        auto &clients=config["clients"];
        auto &accounts=config["accounts"];
        if(path=="/api/client" || path=="/api/link"){
            require(provider=="onedrive" || provider=="google","client_invalid");
            expireLinks(time(nullptr));
        }
        if(path=="/api/client"){
            string client=trimmed(textField(body,"clientId")),secret=trimmed(textField(body,"clientSecret"));
            if(provider=="google"){
                constexpr string_view suffix=".apps.googleusercontent.com";
                require(!client.starts_with("AIza") && !secret.starts_with("AIza"),"google_api_key");
                require(client.size()>suffix.size() && client.size()<256 && client.ends_with(suffix) &&
                    client.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_")==string::npos,
                    "google_client");
                require(!secret.empty() && secret.size()<=256 &&
                    all_of(secret.begin(),secret.end(),[](unsigned char c){return c>=33 && c<=126;}),"google_secret");
            }else require(validId(client),"ms_client");
            for(auto &a:accounts)require(a.value("provider","")!=provider,"client_locked",409);
            for(auto &a:pending)require(a.value("provider","")!=provider,"client_locked",409);
            auto reply=persist([&]{
                clients[provider]={{"id",client}};
                if(provider=="google")clients[provider]["secret"]=secret;
            });
            for(auto it=linkErrors.begin();it!=linkErrors.end();)
                if(it->at("provider")==provider)it=linkErrors.erase(it);else ++it;
            return reply;
        }
        string id=body.value("id","");
        require(userId(id) && profiles.contains(id),"profile_missing",404);
        if(path=="/api/cancelLink"){
            require(pending.contains(id) && pending.at(id).at("provider")==provider &&
                body.contains("generation") && body.at("generation").is_number_integer() &&
                body.at("generation")==linkGeneration.at(id),"busy",409);
            ++linkGeneration[id];
            pending.erase(id);
            return {{"ok",true}};
        }
        if(path=="/api/link"){
            require(clients.contains(provider),"no_client",409);
            require(!accounts.contains(id),"already_linked",409);
            J client=clients.at(provider);
            auto generation=++linkGeneration[id];
            pending.erase(id);
            linkErrors.erase(id);
            lock.unlock();
            J code;
            try{code=device(client);}
            catch(const CloudFailure &e){throw ApiError{502,e.reason};}
            catch(...){throw ApiError{502,"auth_failed"};}
            string url=code.at("url");
            int expires=code.at("expires_in");
            lock.lock();
            require(linkGeneration[id]==generation && config.at("clients").at(provider)==client && !config.at("accounts").contains(id),"busy",409);
            int interval=max(5,code.value("interval",5));
            pending[id]={{"secret",code.at("device_code")},{"interval",interval},{"provider",provider},
                {"next",time(nullptr)+interval},{"until",time(nullptr)+expires}};
            return {{"url",url},{"generation",generation},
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
            linkErrors.erase(id);
            erase_if(jobs,[&](const auto &j){return j.second.uid==id&&!j.second.local;});
            return persist([&]{accounts.erase(id);notice.clear();});
        }
        throw ApiError{404,"bad_request"};
    }
    void authorize(){
        unique_lock lock(guard);
        auto now=time(nullptr);
        expireLinks(now);
        string id;
        for(auto &[uid,job]:pending.items())if(job["next"]<=now){id=uid;break;}
        if(id.empty()){
            if(cloudCheck.is_null() || !cloudCheck.at("running").get<bool>())return;
            // At most one fixed endpoint per iteration, behind due token exchanges.
            const auto &probe=probes[cloudCheck.at("results").size()];
            lock.unlock();
            const char *result;
            try{result=checkCloud(probe);}catch(...){result="net_io";}
            lock.lock();
            cloudCheck["results"][probe.name]=result;
            cloudCheck["running"]=cloudCheck.at("results").size()<std::size(probes);
            return;
        }
        const auto job=pending.at(id);
        const auto generation=linkGeneration.at(id);
        string provider=job.at("provider");
        J client=config.at("clients").at(provider);
        int interval=job.at("interval");
        pending[id]["next"]=now+interval;
        lock.unlock();
        Reply reply{};
        const char *failure=nullptr;
        try{reply=exchange(client,job.at("secret"),false);}
        catch(const CloudFailure &e){failure=e.reason;}
        catch(...){failure="auth_failed";}
        lock.lock();
        if(!pending.contains(id) || linkGeneration.at(id)!=generation)return;
        now=time(nullptr);
        if(job["until"]<=now)return failLink(id,provider,"auth_expired");
        string err=textField(reply.data,"error");
        if(!failure && reply.status>=400 && reply.status<500 &&
           (err=="authorization_pending" || err=="slow_down")){
            if(err=="slow_down")interval+=5;
            pending[id]["interval"]=interval;
            pending[id]["next"]=now+interval;
            pending[id]["retries"]=0;
            return;
        }
        // Retry transient failures twice, leaving a bounded wait for the panel.
        if((failure && string_view(failure).starts_with("net_") &&
            string_view(failure)!="net_clock" && string_view(failure)!="net_cert" && !string_view(failure).ends_with("_zero")) ||
            reply.status>=500 || reply.status==429){
            int retries=job.value("retries",0);
            if(retries<2){
                pending[id]["retries"]=retries+1;
                pending[id]["next"]=now+interval+5*(retries+1);
                return;
            }
        }
        if(failure)return failLink(id,provider,failure);
        if(reply.status!=200 || reply.data.contains("error"))
            return failLink(id,provider,oauthError(reply,provider=="google"));
        if(textField(reply.data,"refresh_token").empty())return failLink(id,provider,"auth_refresh");
        pending.erase(id);
        J before=config;
        auto &a=config["accounts"][id];
        a={{"provider",provider},{"refresh",reply.data["refresh_token"]},{"enabled",false},{"joined",max(now,config.value("serial",time_t(0))+1)},{"baseline",J::object()},{"sent",J::object()}};
        config["serial"]=a["joined"];
        try{save();}
        catch(const ApiError &e){config=std::move(before);return failLink(id,provider,e.message);}
        catch(...){config=std::move(before);return failLink(id,provider,"storage");}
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
