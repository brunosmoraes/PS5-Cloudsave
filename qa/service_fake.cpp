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
    if(url.ends_with("/devicecode")||url.ends_with("/device/code")){
        if(google)assert(body.find("drive.file")!=string::npos);
        return respond({{google?"verification_url":"verification_uri",google?"https://www.google.com/device":"https://www.microsoft.com/devicelogin"},{"device_code","private-code"},{"user_code","DEMO1234"},{"expires_in",800}},out,cap);
    }
    if(url.ends_with("/token")){
        assert(google==(body.find("client_secret=private-secret")!=string::npos));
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
int main(){
    change("ab",20);change("fe",30);
    Service s("state","home");
    s.tick(0);
    assert(s.status()["profiles"].size()==2 && s.delay()==5);
    s.action("/api/client",{{"provider","onedrive"},{"clientId","12345678-1234-1234-1234-123456789abc"}});
    s.action("/api/client",{{"provider","google"},{"clientId","demo.apps.googleusercontent.com"},{"clientSecret","private-secret"}});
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
