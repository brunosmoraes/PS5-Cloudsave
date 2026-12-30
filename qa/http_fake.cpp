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
// Only the outbound provider transport is simulated. No network call leaves the fixture.
static std::string oauthMode;
extern "C" int cs_request(const char *method,const char *url,const char *headers,
                          const void *data,size_t size,char *out,size_t capacity){
    using namespace cs;
    const string uri(url),form(static_cast<const char *>(data),size);
    assert(string(method)=="POST" && string(headers)==formType);
    const bool google=uri.starts_with("https://oauth2.googleapis.com/");
    const string base=google?"https://oauth2.googleapis.com/":"https://login.microsoftonline.com/consumers/oauth2/v2.0/";
    const string client=google?"test-http.apps.googleusercontent.com":"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee";
    assert(form.starts_with("client_id="+client+"&"));
    auto reply=[&](int status,const J &object){
        const auto bytes=object.dump();
        assert(bytes.size()<capacity);
        memcpy(out,bytes.c_str(),bytes.size()+1);
        return status;
    };
    const string deviceCode=google?"internal-google-device":"internal-ms-device";
    if(uri==base+(google?"device/code":"devicecode")){
        assert(form.ends_with(google?"&scope=https%3A%2F%2Fwww.googleapis.com%2Fauth%2Fdrive.file":
                                    "&scope=offline_access%20Files.ReadWrite.AppFolder"));
        assert(form.find("client_secret")==string::npos);
        return reply(200,{{google?"verification_url":"verification_uri",
                           google?"https://www.google.com/device/":"https://www.microsoft.com/devicelogin"},
                          {"device_code",deviceCode},{"user_code","TEST-HTTP"},
                          {"expires_in",900},{"interval",5}});
    }
    assert(uri==base+"token" && form.ends_with("&device_code="+deviceCode));
    assert(form.find("grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&")!=string::npos);
    if(google)assert(form.find("&client_secret=internal-google-secret&")!=string::npos);
    else assert(form.find("client_secret")==string::npos);
    if(oauthMode=="oauth_wait")return reply(google?428:400,{{"error","authorization_pending"}});
    if(oauthMode=="oauth_reject"){
        if(google)return reply(403,{{"error","access_denied"},{"error_description","internal-provider-detail"}});
        return reply(400,{{"error","invalid_client"},{"error_codes",J::array({7000218})},
                          {"error_description","internal-provider-detail"}});
    }
    assert(oauthMode=="oauth_accept");
    return reply(200,{{"access_token","internal-access"},{"refresh_token",google?"internal-google-refresh":"internal-ms-refresh"}});
}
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
        if(!mode.starts_with("oauth"))runtime.svc.reset();
        if(mode.starts_with("oauth")){
            if(mode=="oauth_load"){
                for(auto uid:{"ab","fe"})
                    fs::create_directories(fs::path("oauth-home")/uid/"savedata_prospero"/"PPSA12345");
                runtime.svc=make_unique<Service>("oauth-state","oauth-home");
                runtime.svc->tick(0);
                runtime.mark("READY");
            }
            assert(runtime.svc && runtime.svc->dir=="oauth-state");
            oauthMode=mode;
            if(mode=="oauth_wait" || mode=="oauth_reject" || mode=="oauth_accept"){
                // Run one real worker iteration, advancing the next poll without sleeping.
                auto &pending=runtime.svc->pending;
                assert(pending.size()==1);
                pending.begin()->at("next")=0;
                runtime.svc->authorize();
            }
        }else if(mode=="storage"){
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
