// Exercise the actual HTTP parser and listener with synthetic, non-PS5 data.
#define CLOUDSAVE_HTTP_TEST
#include "../server.cpp"
#include "../native/media_result.hpp"
#include <iostream>
#include <cassert>
namespace cs {
std::optional<std::string> runningTitle(){return std::string();}
int lastAppId() noexcept{return 0;}
std::string displayName(const std::string &id){return id;}
}
extern "C" void cs_stage(const char *,int){}
static bool failNotification=false;
extern "C" int cs_notify_code(const char *key){
    assert(std::string(key)=="ABCDEFGH2345");
    return failNotification?-1:0;
}
extern "C" void cs_phone_origin(char *address,size_t size){
    snprintf(address,size,"http://192.168.2.5:7079");
}
extern "C" int cs_media_status(){return 0;}
extern "C" int cs_request(const char*,const char*,const char*,const void*,size_t,char*,size_t){return -1;}
extern "C" int cs_request_location(const char*,const char*,const char*,const void*,size_t,char*,size_t,char*,size_t){return -1;}
int main(){
    using namespace cs;
    assert(mediaResult("RESULT 0\n")==0);
    assert(mediaResult("RESULT 0\nRESULT 1\n")==1);
    assert(mediaResult("RESULT 0\nSTART\n")==2);
    assert(mediaResult("RESULT 0\nRESULT 10")==2);
    assert(mediaResult("RESULT 0\nRESULT 109\n")==109);
    assert(mediaResult("RESULT 109x\n")==2);
    assert(mediaResult("RESULT -1\n")==2);
#ifdef _WIN32
    WSADATA init{};
    assert(!WSAStartup(MAKEWORD(2,2),&init));
#endif
    const char *step=nullptr;
    int error=0;
    auto listener=openListener(0,step,error);
    assert(listener!=badFd);
    sockaddr_in addr{};
    socklen_t len=sizeof addr;
    assert(getsockname(listener,reinterpret_cast<sockaddr*>(&addr),&len)==0);
    auto port=ntohs(addr.sin_port);
    assert(openListener(port,step,error)==badFd&&string(step)=="BIND"&&error!=0);
    Runtime runtime;
    cout<<port<<endl;
    // The parent test requests one mode per connection.
    string mode;
    while(getline(cin,mode)){
        failNotification=mode=="no_notification";
        if(failNotification)runtime.nextNotification={};
        runtime.token=mode=="pair"?"":"ABCDEFGH2345";
        runtime.svc.reset();
        if(mode=="storage"){
            ofstream("not-a-directory")<<"keep";
            try{runtime.svc=make_unique<Service>("not-a-directory");assert(false);}
            catch(...){runtime.mark("STORAGE",13);}
        }else if(mode=="state"){
            fs::create_directories("corrupt");
            ofstream("corrupt/state.json")<<"{";
            try{runtime.svc=make_unique<Service>("corrupt");assert(false);}
            catch(...){runtime.mark("STATE",22);}
        }else if(mode=="pair")runtime.mark("PAIR",5);
        else{
            runtime.svc=make_unique<Service>("state","home");
            if(mode=="worker")runtime.mark("SENDER",11);
            else runtime.mark("READY");
        }
        sockaddr_in peer{};
        len=sizeof peer;
        auto c=accept(listener,reinterpret_cast<sockaddr*>(&peer),&len);
        assert(c!=badFd);
        if(mode=="remote")peer.sin_addr.s_addr=htonl(0xc0a80209);
        if(mode=="other_loopback")peer.sin_addr.s_addr=htonl(0x7f000002);
        handlePeer(c,runtime,peer);
    }
    closeFd(listener);
    return 0;
}
