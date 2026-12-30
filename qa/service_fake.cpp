#include "sync.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace cs;
optional<string> current=string();
namespace cs {
optional<string> runningTitle(){return current;}
int lastAppId() noexcept{return 0;}
string displayName(const string &id){return id=="ab"?"Ana":"Joao";}
}
bool allow=false;
optional<Reply> deviceReply,tokenReply;
bool cancelInFlight=false;
Service *inflight=nullptr;
size_t sentGoogle=0,sentMS=0,totalMS=0,totalGoogle=0;
string nameMS,nameGoogle;
int respond(const J &r,char *out,size_t cap,int code=200){
    auto text=r.dump();assert(text.size()<cap);strcpy(out,text.c_str());return code;
}
extern "C" int cs_request_location(const char *verb,const char *url,const char *h,const void *p,size_t n,char *out,size_t cap,char *location,size_t room){
    assert(string(url).starts_with(string(driveUpload)+"?")&&string(verb)=="POST");
    assert(string(h).find("Bearer google-access")!=string::npos);
    auto meta=J::parse(string(static_cast<const char*>(p),n));
    nameGoogle=meta.at("name");
    assert(nameGoogle.starts_with("fe-")&&meta.at("parents")[0]=="folder");
    string session=string(driveUpload)+"?upload_id=demo";
    assert(session.size()<room);strcpy(location,session.c_str());
    return respond(J::object(),out,cap);
}
extern "C" int cs_request(const char *verb,const char *uri,const char *h,const void *p,size_t n,char *out,size_t cap){
    string url(uri),headers(h),body(static_cast<const char*>(p),n);
    assert(url.starts_with("https://"));
    bool google=url.find("googleapis.com")!=string::npos;
    if(n==0 && headers.find("Authorization")==string::npos){
        assert(string(verb)=="GET"?headers.empty():string(verb)=="POST" && headers==formType);
        assert(any_of(begin(probes),end(probes),[&](auto &probe){return probe.url==url;}));
        return google?CS_NET_GOOGLE_ZERO:string(verb)=="GET"?401:400;
    }
    if(url.ends_with("/devicecode")||url.ends_with("/device/code")){
        if(google)assert(body.find("drive.file")!=string::npos);
        else assert(body.find("offline_access%20Files.ReadWrite.AppFolder")!=string::npos);
        assert(body.find("client_secret")==string::npos);
        if(deviceReply)return respond(deviceReply->data,out,cap,deviceReply->status);
        return respond({{google?"verification_url":"verification_uri",google?"https://www.google.com/device":"https://www.microsoft.com/devicelogin"},{"device_code","private-code"},{"user_code","DEMO1234"},{"expires_in",800}},out,cap);
    }
    if(url.ends_with("/token")){
        assert(google==(body.find("client_secret=private-secret")!=string::npos));
        if(body.find("grant_type=refresh_token")!=string::npos)
            assert(body.find("&refresh_token=secret-refresh")!=string::npos);
        else assert(body.find("grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&device_code=private-code")!=string::npos);
        if(cancelInFlight){
            cancelInFlight=false;
            inflight->action("/api/cancelLink",{{"id","fe"},{"provider","google"},{"generation",inflight->linkGeneration.at("fe")}});
        }
        if(tokenReply)return respond(tokenReply->data,out,cap,tokenReply->status);
        return respond({{"access_token",google?"google-access":"access-private"},{"refresh_token","secret-refresh"}},out,cap);
    }
    if(url.ends_with("/special/approot")){
        assert(headers.find("Bearer access-private")!=string::npos);
        return respond({{"id","item"}},out,cap);
    }
    if(url.ends_with("/createUploadSession")){
        auto start=url.find("item:/")+6;
        nameMS=url.substr(start,url.find(":/createUploadSession")-start);
        assert(nameMS.starts_with("ab-"));
        return respond({{"uploadUrl","https://test.up.1drv.com/content"}},out,cap);
    }
    if(url.starts_with(string(driveApi)+"?")){
        assert(headers.find("Bearer google-access")!=string::npos);
        if(url.find("folder")!=string::npos && url.find("mimeType")!=string::npos)
            return respond(J::parse(R"({"files":[{"id":"folder"}]})"),out,cap);
        return respond(J::parse(R"({"files":[]})"),out,cap);
    }
    assert(string(verb)=="PUT");
    assert(google?url.starts_with(driveUpload):url=="https://test.up.1drv.com/content");
    assert((headers.find("Authorization")!=string::npos)==google);
    if(!allow)return -1;
    auto &sent=google?sentGoogle:sentMS;
    auto &total=google?totalGoogle:totalMS;
    auto range=headers.find("Content-Range: bytes ");
    assert(range!=string::npos);
    total=stoull(headers.substr(headers.find("/",range)+1));
    assert(headers.find("bytes "+to_string(sent)+"-"+to_string(sent+n-1)+"/")!=string::npos);
    sent+=n;
    if(sent<total)return respond(J::object(),out,cap,google?308:202);
    assert(sent==total);
    return respond({{"id","uploaded"},{"name",google?nameGoogle:nameMS},{"size",google?J(to_string(total)):J(total)}},out,cap,201);
}
const string game="PPSA12345";
void change(const string &id,size_t n){
    auto folder=fs::path("home")/id/"savedata_prospero"/game;
    fs::create_directories(folder);
    ofstream(folder/"save",ios::binary)<<string(n,id[0]);
}
void linkUser(Service &s,string id,string provider){
    auto device=s.action("/api/link",{{"id",id},{"provider",provider}});
    assert(device.at("code")=="DEMO1234" && device.dump().find("private")==string::npos);
    s.pending[id]["next"]=0;
    s.authorize();
    assert(!s.config.at("accounts").at(id).at("enabled").get<bool>());
    s.action("/api/settings",{{"enabled",true},{"id",id}});
}
const J google{{"id","fe"},{"provider","google"}},ms{{"id","ab"},{"provider","onedrive"}};
const J client{{"provider","google"},{"clientId"," demo.apps.googleusercontent.com \t"},{"clientSecret","\nprivate-secret "}};
void errorIs(Service &s,string path,const J &body,int http,string name){
    try{s.action(path,body);assert(false);}
    catch(const ApiError &e){assert(e.code==http && e.message==name);}
}
void poll(Service &s,string id){
    assert(s.pending.contains(id));
    s.pending[id]["next"]=0;
    s.authorize();
    auto status=s.status().dump();
    for(const auto &needle:{"private","secret","device_code","refresh_token","access_token","client_id","error_description"})
        assert(status.find(needle)==string::npos);
}
void testAuthorization(Service &s){
    assert(s.status().at("cloudCheck").is_null());
    s.action("/api/checkCloud",J::object());
    for(int i=0;i<4;i++){
        assert(s.status()["cloudCheck"]["running"]==true);
        s.action("/api/checkCloud",J::object());
        s.authorize();
    }
    auto check=s.status()["cloudCheck"];
    assert(check["running"]==false && check["results"].size()==4);
    assert(check["results"]["msLogin"]=="ok" && check["results"]["msDrive"]=="ok");
    assert(check["results"]["googleLogin"]=="net_google_zero" && check["results"]["googleDrive"]=="net_google_zero");
    auto bad=client;
    bad["clientId"]="AIza-test";
    errorIs(s,"/api/client",bad,400,"google_api_key");
    bad["clientId"]=".apps.googleusercontent.com";
    errorIs(s,"/api/client",bad,400,"google_client");
    bad=client;bad["clientSecret"]=" ";
    errorIs(s,"/api/client",bad,400,"google_secret");
    bad["clientSecret"]="AIza-other";
    errorIs(s,"/api/client",bad,400,"google_api_key");
    errorIs(s,"/api/client",{{"provider","onedrive"},{"clientId","bad"}},400,"ms_client");
    s.action("/api/client",{{"provider","onedrive"},{"clientId"," 12345678-1234-1234-1234-123456789abc\t"}});
    s.action("/api/client",client);
    assert(s.config["clients"]["google"]["secret"]=="private-secret");
    assert(s.config["clients"]["google"]["id"]=="demo.apps.googleusercontent.com");
    for(const auto &[code,msg]:map<int,string>{{CS_NET_GOOGLE_ZERO,"net_google_zero"},{CS_NET_MS_ZERO,"net_ms_zero"},{CS_NET_DNS,"net_dns"},{CS_NET_TLS,"net_tls"},{CS_NET_CLOCK,"net_clock"},
        {CS_NET_CERT,"net_cert"},{CS_NET_CONNECT,"net_connect"},{CS_NET_IO,"net_io"}}){
        deviceReply=Reply{code,J::object()};
        errorIs(s,"/api/link",google,502,msg);
        errorIs(s,"/api/link",ms,502,msg);
    }
    deviceReply=Reply{401,{{"error","invalid_client"},{"error_description","private"}}};
    errorIs(s,"/api/link",google,502,"auth_client");
    deviceReply=Reply{403,{{"error_code","rate_limit_exceeded"}}};
    errorIs(s,"/api/link",google,502,"auth_slow");
    deviceReply=Reply{200,{{"verification_uri","https://www.google.com/device/extra"},{"device_code","private-code"},{"user_code","AB-CD"}}};
    errorIs(s,"/api/link",google,502,"auth_link");
    deviceReply->data["verification_uri"]="https://www.google.com/device/";
    assert(s.action("/api/link",google).at("url")=="https://www.google.com/device");
    deviceReply.reset();
    errorIs(s,"/api/client",client,409,"client_locked");
    for(const auto &request:{google,ms}){
        string uid=request.at("id");
        auto code=s.action("/api/link",request);
        J cancel=request;cancel["generation"]=code.at("generation");
        auto replacement=s.action("/api/link",request);
        errorIs(s,"/api/cancelLink",cancel,409,"busy");
        assert(s.pending.contains(uid));
        cancel["generation"]=replacement.at("generation");
        s.action("/api/cancelLink",cancel);
        assert(!s.pending.contains(uid));
        s.action("/api/link",request);
        tokenReply=Reply{400,{{"error","authorization_pending"}}};
        poll(s,uid);assert(s.pending.at(uid).at("interval")==5);
        tokenReply=Reply{403,{{"error","slow_down"}}};
        poll(s,uid);assert(s.pending.at(uid).at("interval")==10);
        tokenReply=Reply{400,{{"error","authorization_declined"},{"error_description","private"}}};
        poll(s,uid);
        assert(!s.pending.contains(uid) && s.status()["linkError"]["error"]=="auth_denied");
        for(const auto &[reply,msg]:vector<pair<Reply,string>>{
            {{400,{{"error","invalid_scope"}}},"auth_scope"},
            {{401,{{"error","invalid_client"}}},"auth_client"},
            {{400,{{"error","expired_token"}}},"auth_expired"},
            {{CS_NET_CERT,J::object()},"net_cert"},
            {{200,{{"access_token","private"}}},"auth_refresh"},
            {{200,{{"refresh_token",nullptr}}},"auth_refresh"}}){
            s.action("/api/link",request);
            tokenReply=reply;poll(s,uid);
            assert(!s.pending.contains(uid) && !s.config.at("accounts").contains(uid));
            assert(s.status()["linkError"]["error"]==msg && s.status()["linkError"]["id"]==uid);
        }
        s.action("/api/link",request);
        tokenReply=Reply{CS_NET_DNS,J::object()};
        poll(s,uid);poll(s,uid);assert(s.pending.contains(uid));
        poll(s,uid);assert(s.status()["linkError"]["error"]=="net_dns");
    }
    s.action("/api/link",ms);
    tokenReply=Reply{400,{{"error","invalid_client"},{"error_codes",{7000218}}}};
    poll(s,"ab");assert(s.status()["linkError"]["error"]=="auth_public");
    tokenReply.reset();
    s.action("/api/link",google);
    inflight=&s;cancelInFlight=true;
    poll(s,"fe");assert(!s.pending.contains("fe") && s.config.at("accounts").empty());
    s.action("/api/link",google);
    s.pending["fe"]["until"]=0;
    s.authorize();assert(s.status()["linkError"]["error"]=="auth_expired");
    s.action("/api/client",client);
    auto original=s.config;
    // A successful exchange followed by a failed local save must not report a linked account.
    s.action("/api/link",google);
    s.dir="state/nonexistent";
    poll(s,"fe");assert(s.status()["linkError"]["error"]=="storage_open");
    assert(s.config==original);
    s.dir="state";
    s.action("/api/client",client);
    assert(s.status()["linkError"].is_null());
    cout<<"PASS: both OAuth flows, pending, backoff, denial, retry, cancellation, malformed replies, storage rollback, no secrets"<<endl;
}
int main(){
    change("ab",20);change("fe",30);
    Service s("state","home");
    s.tick(0);
    assert(s.status()["profiles"].size()==2 && s.delay()==5);
    testAuthorization(s);
    linkUser(s,"ab","onedrive");linkUser(s,"fe","google");
    assert(s.status().dump().find("secret")==string::npos);
    current=game;s.tick(1000);
    change("ab",1700000);change("fe",1100000);
    current=string();s.tick(2000);
    assert(s.jobs.size()==2);
    change("ab",1700001);
    s.tick(6000);s.tick(6999);
    assert(s.status()["history"].empty());
    s.tick(7000);
    assert(s.status()["history"].size()==1);
    s.tick(10999);assert(s.jobs.size()==1);
    s.tick(11000);assert(s.jobs.empty());
    s.runBackups();
    assert(!sentMS&&!sentGoogle);
    Service reboot("state","home");
    reboot.tick(12000);allow=true;
    reboot.runBackups();
    assert(sentMS==totalMS && sentMS>1638400 && sentGoogle==totalGoogle && sentGoogle>1048576);
    assert(reboot.status()["history"].size()==2);
    for(auto &row:reboot.config["history"])assert(row["status"]=="success");
    current=game;reboot.tick(13000);
    current=string();reboot.tick(14000);
    assert(reboot.jobs.empty());
    change("fe",50);
    Service again("state","home");again.tick(15000);
    assert(again.jobs.size()==1);
    current=nullopt;again.tick(20000);assert(again.jobs.size()==1);
    current=game;again.tick(21000);current=string();again.tick(22000);again.tick(26999);
    assert(again.jobs.size()==1);
    again.tick(27000);assert(again.jobs.empty());
    again.action("/api/unlink",{{"id","ab"}});
    again.action("/api/automatic",{{"enabled",false},{"settleSeconds",2}});
    again.action("/api/backup",{{"id","ab"},{"title",game},{"local",true}});
    again.tick(30000);again.tick(32000);
    assert(again.status()["history"][0]["status"]=="local"&&!fs::is_empty("state/local"));
    assert(!uploadTarget("https://host.up.1drv.com.attacker.test/token"));
    cout<<"PASS: independent monitor, 5s stability reset, unmodified saves, unknown state, reboot, local ZIP, two cloud providers, chunked retries, privacy"<<endl;
}
