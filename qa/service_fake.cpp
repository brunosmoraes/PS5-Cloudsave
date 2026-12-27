#include "sync.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace cs;
bool automatic=false,allow=false;
string outputName;
int blocks=0;
size_t totalSize;
extern "C" int cs_request(const char *verb,const char *uri,const char *h,const void *p,size_t n,char *out,size_t cap){
    string url(uri),headers(h),body(static_cast<const char*>(p),n);
    J response;
    int code=200;
    if(url.ends_with("/saves")) response=J::parse(R"({"saves":[{"user_id_hex":"ab","user_name":"Ana","title_id":"PPSA12345","title_name":"Jogo"},{"user_id_hex":"fe","user_name":"João","title_id":"PPSA12345"}]})");
    else if(url.ends_with("/backup-config")){
        if(string(verb)=="POST"){
            auto x=J::parse(body);
            assert(x.at("destinations").at(0)=="/mnt/usb0/Backup" && x.at("settle_seconds")==26);
            automatic=x.at("enabled");response={{"ok",true}};
        }else response=J::parse(R"({"enabled":false,"settle_seconds":26,"destinations":[{"path":"/mnt/usb0/Backup"}]})");
        response["enabled"]=automatic;
    }
    else if(url.ends_with("/backups")) response={{"backups",J::array()}};
    else if(url.ends_with("/devicecode")) response={{"device_code","internal-secret"},{"user_code","DEMO1234"},{"expires_in",800}};
    else if(url.ends_with("/token")) response={{"access_token","access-private"},{"refresh_token","secret-refresh"}};
    else if(url.ends_with("/special/approot")){
        assert(headers.find("Bearer access-private")!=string::npos);
        response={{"id","item"}};
    }else if(url.ends_with("/createUploadSession")){
        assert(url.find(outputName)!=string::npos);
        response={{"uploadUrl","https://test.up.1drv.com/content"}};
    }else if(url=="https://test.up.1drv.com/content"){
        assert(headers.find("Authorization")==string::npos);
        if(!allow) return -1;
        ++blocks;
        if(blocks==1){assert(n==1638400);code=202;response=J::object();}
        else{assert(blocks==2 && n==totalSize-1638400);code=201;response={{"size",totalSize},{"id","123"},{"name",outputName}};}
    }else{cerr<<"Unexpected fake request "<<url<<endl;abort();}
    auto text=response.dump();assert(text.size()<cap);strcpy(out,text.c_str());return code;
}
int main(){
    Service s("teststate");
    s.tick();
    assert(s.status()["profiles"].size()==2 && !automatic);
    s.action("/api/automatic",{{"enabled",true}});
    assert(automatic);
    s.action("/api/client",{{"clientId","12345678-1234-1234-1234-123456789abc"}});
    auto device=s.action("/api/link",{{"id","ab"}});
    assert(device.at("code")=="DEMO1234" && device.dump().find("secret")==string::npos);
    s.pending["ab"]["next"]=0;
    s.authorize();
    auto state=s.status();
    assert(state["profiles"][0]["linked"] && !state["profiles"][0]["enabled"] && !state["profiles"][1]["linked"]);
    assert(state.dump().find("secret")==string::npos);
    s.action("/api/settings",{{"enabled",true},{"id","ab"}});
    {
        Writer source("fixture.zip");
        string contents(1700000,'x');
        ofstream("save-original",ios::binary)<<contents;
        check(mz_zip_writer_add_file(&source.z,"ab/savedata_prospero/PPSA12345/test","save-original",nullptr,0,MZ_NO_COMPRESSION));
        check(mz_zip_writer_add_file(&source.z,"fe/savedata_prospero/PPSA12345/test","save-original",nullptr,0,MZ_NO_COMPRESSION));
        check(mz_zip_writer_finalize_archive(&source.z));
    }
    auto hash=isolate("fixture.zip","ab","PPSA12345","queued.zip");
    string name="PPSA12345-"+hash+".zip";
    outputName="ab-"+name;
    string file=s.dir+"/ab-"+to_string(s.config["accounts"]["ab"]["joined"].get<time_t>())+"-"+name;
    fs::rename("queued.zip",file);
    totalSize=fs::file_size(file);
    s.record("ab","Jogo","pending",name);
    s.save();
    s.runBackups();
    assert(fs::exists(file) && !s.config["accounts"]["ab"].contains("lastSync"));
    Service reboot("teststate");
    reboot.tick();
    allow=true;
    reboot.runBackups();
    assert(!fs::exists(file) && blocks==2 && reboot.status()["history"][0]["status"]=="success");
    assert(reboot.status()["history"].size()==1);
    reboot.action("/api/unlink",{{"id","ab"}});
    assert(!reboot.status()["profiles"][0]["linked"]);
    assert(!uploadTarget("https://host.up.1drv.com.attacker.test/token") && !uploadTarget("http://host.up.1drv.com/token"));
    cout<<"OK: profile, settings, OAuth, redaction, offline queue, reboot, upload chunks, unlink"<<endl;
}
