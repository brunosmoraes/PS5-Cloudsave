#pragma once
#include "cloud.hpp"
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
    string dir,prospero;
    recursive_mutex guard;
    J config=J::object(),profiles=J::object(),pending=J::object(),titles=J::object();
    bool online=false,automatic=false;
    string notice;
    time_t nextInventory=0;
    map<string,uint64_t> linkGeneration;
    explicit Service(string folder,string host="http://127.0.0.1:7070"):dir(folder),prospero(host){
        fs::create_directories(dir);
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
    }
    void save(){ writePrivate(dir+"/state.json",config); }
    J pro(const string &route,const J &post=nullptr){
        return success(request(post.is_null()?"GET":"POST",prospero+"/api/"+route,post.is_null()?"":jsonType,
            post.is_null()?"":post.dump(),route=="saves"?12*1024*1024:2*1024*1024));
    }
    void inventory(){
        auto listing=pro("saves").at("saves");
        check(listing.is_array());
        map<string,set<string>> distinct;
        J users=J::object(),games=J::object();
        for(auto &s:listing){
            string id=s.at("user_id_hex"),title=s.at("title_id");
            if(!userId(id)||!titleId(title)) continue;
            distinct[id].insert(title);
            users[id]={{"id",id},{"name",s.value("user_name",id)},{"games",distinct[id].size()}};
            games[title]=s.value("title_name",title);
        }
        lock_guard lock(guard);
        profiles=std::move(users);
        titles=std::move(games);
        nextInventory=time(nullptr)+300;
    }
    J status(){
        lock_guard lock(guard);
        J list=J::array();
        for(auto &[id,profile]:profiles.items()){
            J item=profile;
            J a=config["accounts"].value(id,J::object());
            item["linked"]=a.contains("refresh");
            item["enabled"]=a.value("enabled",false);
            item["provider"]="OneDrive";
            item["lastSync"]=a.contains("lastSync")?a["lastSync"]:J(nullptr);
            list.push_back(item);
        }
        return {{"console",{{"online",online},{"automatic",automatic},{"name","PlayStation 5"}}},
            {"profiles",list},{"history",config["history"]},{"cloudReady",validId(config.value("client",""))},
            {"message",notice}};
    }
    J action(const string &path,const J &body){
        if(path=="/api/automatic"){
            require(body.contains("enabled") && body["enabled"].is_boolean(),"Escolha ativar ou desativar.");
            auto old=pro("saves/backup-config");
            J dest=J::array();
            for(auto &d:old.at("destinations")) dest.push_back(d.at("path"));
            auto res=pro("saves/backup-config",{{"enabled",body["enabled"]},{"settle_seconds",old.at("settle_seconds")},{"destinations",dest}});
            require(res.value("ok",false),"Prospero recusou a alteração.",502);
            auto current=pro("saves/backup-config");
            lock_guard lock(guard);
            automatic=current.at("enabled").get<bool>();
            require(automatic==body["enabled"],"Não foi possível confirmar o ajuste.",502);
            return {{"ok",true}};
        }
        unique_lock lock(guard);
        if(path=="/api/client"){
            string client=body.value("clientId","");
            require(validId(client),"Informe um ID de aplicativo Microsoft válido.");
            require(config["accounts"].empty() && pending.empty(),"Conclua ou cancele os vínculos antes de trocar o aplicativo.",409);
            auto previous=config;
            config["client"]=client;
            try { save(); } catch(...){config=std::move(previous);throw;}
            return {{"ok",true}};
        }
        string id=body.value("id","");
        require(userId(id) && profiles.contains(id),"Perfil não encontrado.",404);
        auto &accounts=config["accounts"];
        if(path=="/api/link"){
            require(config.contains("client"),"Cadastre o ID do aplicativo nos ajustes.",409);
            require(!accounts.contains(id),"Desvincule a conta anterior primeiro.",409);
            string client=config.at("client");
            auto generation=++linkGeneration[id];
            pending.erase(id);
            lock.unlock();
            auto code=device(client);
            int expires=clamp(code.value("expires_in",900),30,1800);
            lock.lock();
            require(linkGeneration[id]==generation && client==config.at("client").get<string>() && !config.at("accounts").contains(id),
                "Esta solicitação foi substituída. Gere outro código.",409);
            pending[id]={{"secret",code.at("device_code")},{"interval",max(5,code.value("interval",5))},
                {"next",time(nullptr)+5},{"until",time(nullptr)+expires}};
            return {{"url","https://www.microsoft.com/devicelogin"},{"code",code.at("user_code")},{"expires",expires}};
        }
        auto before=config;
        if(path=="/api/settings"){
            require(accounts.contains(id) && accounts[id].contains("refresh"),"Vincule sua conta primeiro.",409);
            require(body.contains("enabled") && body["enabled"].is_boolean(),"Estado inválido.");
            accounts[id]["enabled"]=body["enabled"];
        } else if(path=="/api/unlink"){
            ++linkGeneration[id];
            pending.erase(id);
            accounts.erase(id);
        } else throw ApiError{404,"Rota inexistente."};
        try { save(); } catch(...){config=std::move(before);throw;}
        return {{"ok",true}};
    }
    void authorize(){
        unique_lock lock(guard);
        auto now=time(nullptr);
        string id;
        for(auto &[uid,job]:pending.items()) if(job["next"]<=now){id=uid;break;}
        if(id.empty()) return;
        auto job=pending.at(id);
        if(job["until"]<=now){pending.erase(id);notice="Código expirado. Solicite outro.";return;}
        string client=config.at("client");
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
            notice="O vínculo não foi concluído. Confira a autorização da Microsoft.";return;
        }
        auto &a=config["accounts"][id];
        a={{"refresh",reply.data["refresh_token"]},{"enabled",false},{"joined",now},{"seen",J::object()},{"sent",J::object()}};
        try {save();} catch(...){config["accounts"].erase(id);throw;}
        notice="Conta vinculada. Ative a sincronização no perfil escolhido.";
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
        string client=config.at("client"),secret=config["accounts"][id].at("refresh");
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
    void tick();
};
}
