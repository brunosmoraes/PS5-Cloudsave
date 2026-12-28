#include "native/listener.hpp"
#include "sync.hpp"
#include "assets.h"
#include <memory>
#include <pthread.h>
#include <charconv>
#include <sstream>
#include <cerrno>
#include <cstring>
#include <chrono>
extern "C" void cs_ready(const char*,bool);
extern "C" int cs_notify_code(const char*);
extern "C" void cs_phone_origin(char*,size_t);
extern "C" int cs_media_status();
extern "C" void cs_stage(const char*,int);
extern "C" bool cs_pair(char*);
extern "C" int sceUserServiceInitialize(void*);
namespace cs {
struct Runtime {
    unique_ptr<Service> svc;
    string token;
    string stage="LISTEN";
    int error=0;
    // Only the single HTTP accept loop writes this deadline.
    chrono::steady_clock::time_point nextNotification{};
    void mark(const char *where,int code=0){
        stage=where;
        error=code;
        cs_stage(where,code);
    }
    J health() const {
        const int media=cs_media_status();
        return {{"app","CloudSave"},{"version","0.2.0-beta.5"},{"stage",stage},{"code",error},
                {"media",media==0?"REGISTERED":media==1?"PRESENT":media==2?"PENDING":media==3?"NOT_INSTALLED":"ERROR"},
                {"mediaError",media>=0 && media<=3?0:media}};
    }
};
bool sendAll(Socket fd,string_view bytes){
    while(!bytes.empty()){
        auto n=send(fd,bytes.data(),static_cast<int>(bytes.size()),sendFlags);
        if(n<=0) return false;
        bytes.remove_prefix(n);
    }
    return true;
}
void respond(Socket fd,int status,const string &type,string_view content){
    string header="HTTP/1.1 "+to_string(status)+(status==200?" OK":" Error")+
        "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
        "Content-Security-Policy: default-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'\r\n"
        "Referrer-Policy: no-referrer\r\nContent-Type: "+type+"; charset=utf-8\r\nContent-Length: "+
        to_string(content.size())+"\r\n\r\n";
    if(sendAll(fd,header)) sendAll(fd,content);
}
void handle(Socket fd,Runtime &runtime,const string &host,const sockaddr_in &peer){
    timeout(fd);
    const string &token=runtime.token;
    string input;
    auto readMore=[&]{
        char buf[2048];
        auto n=recv(fd,buf,sizeof buf,0);
        require(n>0 && input.size()+n<=16384,"bad_request");
        input.append(buf,n);
    };
    while(input.find("\r\n\r\n")==string::npos) readMore();
    size_t pos=input.find("\r\n\r\n")+4;
    istringstream head(input.substr(0,pos));
    string method,path,version,line;
    head>>method>>path>>version;
    require(version=="HTTP/1.1" || version=="HTTP/1.0","bad_request");
    getline(head,line);
    map<string,string> fields;
    while(getline(head,line) && line!="\r"){
        size_t colon=line.find(':');
        require(colon!=string::npos,"bad_request");
        string key=line.substr(0,colon);
        for(auto &c:key)c=tolower(static_cast<unsigned char>(c));
        require(!fields.contains(key),"bad_request");
        auto value=line.substr(colon+1);
        value.erase(0,value.find_first_not_of(" \t"));
        if(!value.empty() && value.back()=='\r')value.pop_back();
        fields[key]=value;
    }
    require(fields["host"]==host && (!fields.contains("origin") || fields["origin"]=="http://"+host),"bad_request",403);
    require(!fields.contains("transfer-encoding"),"bad_request");
    if(method=="GET" && path=="/health")return respond(fd,200,"application/json",runtime.health().dump());
    if(token.empty()){
        return respond(fd,503,"application/json",runtime.health().dump());
    }
    if(path=="/pair/console" || path=="/pair/notify"){
        // No simple cross-site requests, proxied origins or CORS preflights.
        require(method=="POST" && fields["origin"]=="http://"+host &&
                fields["x-cloudsave-pair"]=="1" && !fields.contains("forwarded") &&
                (!fields.contains("sec-fetch-site") || fields["sec-fetch-site"]=="same-origin"),
                "bad_request",403);
        for(const auto &[name,value]:fields)
            require(!name.starts_with("x-forwarded-"),"bad_request",403);
        require(!fields.contains("content-length") || fields["content-length"]=="0","bad_request");
        if(path=="/pair/console"){
            // Both ends of this accepted socket must be 127.0.0.1.
            // host was obtained with getsockname(), never from request headers.
            require(peer.sin_family==AF_INET && ntohl(peer.sin_addr.s_addr)==0x7f000001 &&
                    host.starts_with("127.0.0.1:"),"bad_request",403);
            char origin[64]{};
            cs_phone_origin(origin,sizeof origin);
            return respond(fd,200,"application/json",J{{"key",token},{"origin",origin}}.dump());
        }
        const auto now=chrono::steady_clock::now();
        require(now>=runtime.nextNotification,"wait",429);
        runtime.nextNotification=now+chrono::seconds(30);
        require(cs_notify_code(token.c_str())==0,"notification",503);
        return respond(fd,200,"application/json",R"({"ok":true})");
    }
    if(method=="GET"){
        if(path=="/"||path=="/tv"||path=="/tv/")return respond(fd,200,"text/html",index_html);
        if(path=="/style.css")return respond(fd,200,"text/css",style_css);
        if(path=="/app.js")return respond(fd,200,"text/javascript",app_js);
        if(path=="/qr.js")return respond(fd,200,"text/javascript",qr_js);
    }
    string key=fields["x-cloudsave"];
    unsigned diff=key.size()!=token.size();
    key.resize(token.size());
    for(size_t i=0;i<token.size();++i) diff|=key[i]^token[i];
    require(!diff,"bad_request",401);
    if(method=="GET" && path=="/api/status"){
        J status=runtime.svc?runtime.svc->status():J{
            {"console",{{"online",false},{"name","PlayStation 5"},{"automatic",false},{"settleSeconds",5}}},
            {"history",J::array()},{"profiles",J::array()},{"cloudReady",false},{"googleReady",false}};
        if(runtime.error) status["message"]="startup";
        status["health"]=runtime.health();
        return respond(fd,200,"application/json",status.dump(-1,' ',false,J::error_handler_t::replace));
    }
    require(runtime.svc && !runtime.error,"startup",503);
    auto &svc=*runtime.svc;
    require(method=="POST" && path.starts_with("/api/"),"bad_request",404);
    require(fields["content-type"].starts_with("application/json"),"bad_request",415);
    string size=fields["content-length"];
    size_t count=0;
    auto result=from_chars(size.data(),size.data()+size.size(),count);
    require(result.ec==errc{} && result.ptr==size.data()+size.size() && count>0 && count<=2048,"bad_request");
    while(input.size()<pos+count) readMore();
    auto data=J::parse(input.substr(pos,count),nullptr,false);
    require(data.is_object(),"bad_request");
    respond(fd,200,"application/json",svc.action(path,data).dump());
}
void handlePeer(Socket client,Runtime &runtime,const sockaddr_in &peer){
    try{
        const auto host=localHost(client);
        if(privateAddress(peer.sin_addr) && !host.empty())handle(client,runtime,host,peer);
    }catch(const ApiError &e){respond(client,e.code,"application/json",J{{"error",e.message}}.dump());}
    catch(...){respond(client,502,"application/json",R"({"error":"error"})");}
    closeFd(client);
}
#ifndef CLOUDSAVE_HTTP_TEST
using Worker=void*(*)(void*);
int worker(Worker function,void *s){
    pthread_attr_t attr;
    int code=pthread_attr_init(&attr);
    if(code)return code;
    code=pthread_attr_setstacksize(&attr,1024*1024);
    if(!code)code=pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
    pthread_t tid{};
    if(!code)code=pthread_create(&tid,&attr,function,s);
    pthread_attr_destroy(&attr);
    return code;
}
void *monitor(void *p){
    auto &svc=*static_cast<Service*>(p);
    for(;;){
        try{svc.tick();}catch(...){lock_guard lock(svc.guard);svc.notice="scan";}
        sleep(1);
    }
}
void *authorization(void *p){
    auto &svc=*static_cast<Service*>(p);
    for(;;){
        try{svc.authorize();}catch(...){lock_guard lock(svc.guard);svc.notice="network";}
        sleep(1);
    }
}
void *sender(void *p){
    auto &svc=*static_cast<Service*>(p);
    for(;;){
        try{svc.runBackups();}catch(...){lock_guard lock(svc.guard);svc.notice="queue";}
        sleep(2);
    }
}
void *showPairing(void *p){
    auto &runtime=*static_cast<Runtime*>(p);
    cs_ready(runtime.token.c_str(),true);
    return nullptr;
}
void initialize(Runtime &r){
    r.mark("PAIR");
    char key[13]{};
    if(!cs_pair(key)){r.mark("PAIR",errno?errno:EIO);return;}
    r.token=key;
    r.mark("STORAGE");
    try{r.svc=make_unique<Service>("/data/CloudSave");}
    catch(const fs::filesystem_error &e){r.mark("STORAGE",e.code().value()?e.code().value():EIO);return;}
    catch(const J::exception &){r.mark("STATE",EINVAL);return;}
    catch(...){r.mark("STORAGE",errno?errno:EIO);return;}
    r.mark("USERS");
    sceUserServiceInitialize(nullptr);
    struct Task { const char *name; Worker entry; };
    for(const Task task: {Task{"AUTH",authorization},Task{"SENDER",sender},Task{"MONITOR",monitor}}){
        r.mark(task.name);
        int rc=worker(task.entry,r.svc.get());
        if(rc){r.mark(task.name,rc);return;}
    }
    r.mark("READY");
}
#endif
}
#ifndef CLOUDSAVE_HTTP_TEST
extern "C" int cloudsave_run(unsigned short port){
    using namespace cs;
    static Runtime runtime;
    bool initialized=false;
    for(;;){
        const char *step="SOCKET";
        int error=0;
        Socket fd=openListener(port,step,error);
        if(fd==badFd){
            cs_stage(step,error);
            if(error==EADDRINUSE && !initialized)return 2;
            sleep(10);continue;
        }
        cs_stage("LISTEN",0);
        if(!initialized){
            initialize(runtime);
            initialized=true;
            // A browser request can wait for the first page to load. Keep
            // the accept loop independent of the system browser.
            if(!runtime.token.empty() && (runtime.error || worker(showPairing,&runtime)!=0))
                cs_ready(runtime.token.c_str(),false);
            if(!runtime.error)cs_stage("SERVING",0);
        }
        for(;;){
            sockaddr_in peer{};
            socklen_t n=sizeof peer;
            auto client=accept(fd,reinterpret_cast<sockaddr*>(&peer),&n);
            if(client==badFd){
                int e=netError();
                if(lostListener(e)){cs_stage("REOPEN",e);break;}
                usleep(100000);continue;
            }
            handlePeer(client,runtime,peer);
        }
        closeFd(fd);
    }
}
#endif
