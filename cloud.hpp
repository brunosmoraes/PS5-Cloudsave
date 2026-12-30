#pragma once
#include "native/transport.h"
#include "json.hpp"
#include <fstream>
#include <ctime>
#include <utility>
#include <vector>
#include "archive.hpp"

namespace cs {
using J=nlohmann::json;
using namespace std;
inline constexpr char login[]="https://login.microsoftonline.com/consumers/oauth2/v2.0/";
inline constexpr char graph[]="https://graph.microsoft.com/v1.0/me/drive/";
inline constexpr char formType[]="Content-Type: application/x-www-form-urlencoded\r\n";
inline constexpr char jsonType[]="Content-Type: application/json\r\n";
struct Reply { int status; J data; };
// Only these locally-defined codes can reach the panel. Provider text may contain
// confidential inputs, tenant identifiers or diagnostic data.
struct CloudFailure {const char *reason;};
inline const char *networkFailure(int code){
    switch(code){
        case CS_NET_DNS:return "net_dns";
        case CS_NET_GOOGLE_ZERO:return "net_google_zero";
        case CS_NET_MS_ZERO:return "net_ms_zero";
        case CS_NET_CONNECT:return "net_connect";
        case CS_NET_TLS:return "net_tls";
        case CS_NET_CLOCK:return "net_clock";
        case CS_NET_CERT:return "net_cert";
        default:return "net_io";
    }
}
// Connectivity tests are fixed, unauthenticated requests. They cannot use
// credentials, arbitrary destinations, file paths, or device codes.
struct CloudProbe {const char *name,*url;bool login;};
inline constexpr CloudProbe probes[]={
    {"googleLogin","https://oauth2.googleapis.com/device/code",true},
    {"googleDrive","https://www.googleapis.com/drive/v3/files",false},
    {"msLogin","https://login.microsoftonline.com/consumers/oauth2/v2.0/devicecode",true},
    {"msDrive","https://graph.microsoft.com/v1.0/me/drive/",false}
};
inline const char *checkCloud(const CloudProbe &probe){
    vector<char> reply(49152);
    int result=cs_request(probe.login?"POST":"GET",probe.url,probe.login?formType:"","",0,reply.data(),reply.size());
    if(result<100)return networkFailure(result);
    // Missing credentials normally elicit 400, 401 or 403 over verified TLS.
    if(result==400 || result==401 || result==403 || (result>=200 && result<300))return "ok";
    return result==429?"auth_slow":"auth_http";
}
inline string textField(const J &obj,const char *name){
    auto found=obj.find(name);
    return found!=obj.end() && found->is_string()?found->get<string>():string();
}
inline const char *oauthError(const Reply &reply,bool google){
    string err=textField(reply.data,"error");
    if(err.empty())err=textField(reply.data,"error_code");
    auto codes=reply.data.find("error_codes");
    if(!google && codes!=reply.data.end() && codes->is_array()){
        for(const auto &code:*codes)if(code==7000218 || code=="7000218")return "auth_public";
    }
    if(reply.status==429 || err=="slow_down" || err=="rate_limit_exceeded")return "auth_slow";
    if(err=="invalid_client" || err=="unauthorized_client" || err=="deleted_client")return "auth_client";
    if(err=="invalid_scope" || err=="invalid_resource")return "auth_scope";
    if(err=="expired_token" || err=="bad_verification_code" || err=="code_expired")return "auth_expired";
    if(err=="authorization_declined" || err=="access_denied" || err=="user_declined")return "auth_denied";
    return err.empty() || reply.status>=500?"auth_http":"auth_failed";
}
inline Reply request(const string &method,const string &url,const string &headers="",const string &body="",size_t maxSize=256*1024){
    vector<char> reply(maxSize+1);
    int code=cs_request(method.c_str(),url.c_str(),headers.c_str(),body.data(),body.size(),reply.data(),maxSize);
    if(code<100) throw CloudFailure{networkFailure(code)};
    auto parsed=J::parse(reply.data(),nullptr,false);
    return {code,parsed.is_object()?parsed:J::object()};
}
inline J success(Reply response){
    if(response.status<200 || response.status>=300 || response.data.empty()) throw runtime_error("API error");
    return std::move(response.data);
}
inline string encode(const string &s){
    string out;
    constexpr auto hex="0123456789ABCDEF";
    for(unsigned char c:s){
        if(isalnum(c) || c=='-' || c=='.' || c=='_' || c=='~') out+=c;
        else { out+='%';out+=hex[c>>4];out+=hex[c&15]; }
    }
    return out;
}
inline bool validId(const string &s){
    if(s.size()!=36) return false;
    for(size_t i=0;i<s.size();i++){
        if(i==8 || i==13 || i==18 || i==23){ if(s[i]!='-') return false; }
        else if(!isxdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}
inline string bearer(const string &s){
    check(!s.empty() && s.find_first_of("\r\n")==string::npos);
    return "Authorization: Bearer "+s+"\r\n";
}
inline bool uploadTarget(const string &url){
    if(!url.starts_with("https://") || url.find_first_of("\r\n\\ ")!=string::npos) return false;
    auto pos=url.find('/',8);
    if(pos==string::npos) return false;
    string host=url.substr(8,pos-8);
    if(host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=string::npos) return false;
    transform(host.begin(),host.end(),host.begin(),[](unsigned char c){return tolower(c);});
    return host.ends_with(".up.1drv.com") || host.ends_with(".onedrive.com") ||
           host.ends_with(".sharepoint.com") || host.ends_with(".storage.live.com") || host.ends_with(".1drv.com");
}
inline J device(const J &client){
    const bool google=client.contains("secret");
    string body="client_id="+encode(client.at("id"))+"&scope="+encode(google?
        "https://www.googleapis.com/auth/drive.file":"offline_access Files.ReadWrite.AppFolder");
    auto reply=request("POST",google?"https://oauth2.googleapis.com/device/code":string(login)+"devicecode",formType,body);
    const J &result=reply.data;
    if(reply.status!=200 || result.contains("error"))throw CloudFailure{oauthError(reply,google)};
    string url=textField(result,"verification_uri");
    if(url.empty())url=textField(result,"verification_url");
    if(url.ends_with('/'))url.pop_back();
    bool allowed=google ? (url=="https://www.google.com/device" || url=="https://google.com/device")
        : (url=="https://www.microsoft.com/devicelogin" || url=="https://microsoft.com/devicelogin");
    string code=textField(result,"user_code"),priv=textField(result,"device_code");
    if(!allowed || code.empty() || code.size()>64 || priv.empty() || priv.size()>8192 ||
       code.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=string::npos)
        throw CloudFailure{"auth_link"};
    auto seconds=[&](const char *key,int fallback,int cap){
        auto value=result.find(key);
        if(value==result.end())return fallback;
        if(!value->is_number_integer() || *value<1 || *value>86400)throw CloudFailure{"auth_http"};
        return min(cap,value->get<int>());
    };
    return {{"url",url},{"user_code",code},{"device_code",priv},
            {"expires_in",seconds("expires_in",900,1800)},{"interval",max(5,seconds("interval",5,1800))}};
}
inline Reply exchange(const J &client,const string &secret,bool refresh){
    bool google=client.contains("secret");
    string form="client_id="+encode(client.at("id"));
    if(google) form+="&client_secret="+encode(client.at("secret"));
    return request("POST",google?"https://oauth2.googleapis.com/token":string(login)+"token",formType,form+
        (refresh?"&grant_type=refresh_token&refresh_token=":"&grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&device_code=")+encode(secret));
}
// Microsoft supplies a preauthorized session URL. Only graph.microsoft.com
// receives the OAuth bearer. Send aligned fragments and verify the final item.
template<class Active>
void upload(const string &access,const string &name,const string &path,Active active){
    const string auth=bearer(access);
    const auto root=success(request("GET",string(graph)+"special/approot",auth));
    string id=root.at("id");
    check(!id.empty());
    const string base=string(graph)+"items/"+encode(id)+":/"+encode(name)+":/createUploadSession";
    const auto size=fs::file_size(path);
    check(size && active());
    auto session=success(request("POST",base,auth+jsonType,R"({"item":{"@microsoft.graph.conflictBehavior":"replace"}})"));
    string url=session.at("uploadUrl");
    check(uploadTarget(url));
    ifstream input(path,ios::binary);
    string block(5*320*1024,'\0');
    for(uint64_t offset=0;offset<size;){
        check(active());
        size_t n=min<uint64_t>(block.size(),size-offset);
        block.resize(n);
        check(bool(input.read(block.data(),n)));
        auto range="Content-Type: application/octet-stream\r\nContent-Range: bytes "+to_string(offset)+"-"+to_string(offset+n-1)+"/"+to_string(size)+"\r\n";
        auto result=request("PUT",url,range,block);
        offset+=n;
        if(offset<size) check(result.status==202);
        else check((result.status==200 || result.status==201) && !result.data.value("id","").empty()
            && result.data.at("size").get<uint64_t>()==size && result.data.value("name","")==name);
    }
}
inline constexpr char driveApi[]="https://www.googleapis.com/drive/v3/files";
inline constexpr char driveUpload[]="https://www.googleapis.com/upload/drive/v3/files";
inline string googleFind(const string &auth,const string &query,const string &size=""){
    J result=success(request("GET",string(driveApi)+"?fields=files(id,size)&pageSize=100&q="+encode("trashed=false and "+query),auth));
    for(const auto &item:result.at("files")){
        if(!size.empty() && item.value("size","")!=size)continue;
        string id=item.at("id");
        check(!id.empty() && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==string::npos);
        return id;
    }
    return {};
}
template<class Active>
void uploadGoogle(const string &access,const string &name,const string &path,Active active){
    const string auth=bearer(access);
    const auto size=fs::file_size(path);
    check(size && active() && filenameOK(name) && name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")==string::npos);
    string folder=googleFind(auth,"name='PS5 CloudSave' and mimeType='application/vnd.google-apps.folder' and 'root' in parents");
    if(folder.empty()){
        J meta={{"name","PS5 CloudSave"},{"mimeType","application/vnd.google-apps.folder"}};
        folder=success(request("POST",string(driveApi)+"?fields=id",auth+jsonType,meta.dump())).at("id").get<string>();
        check(!folder.empty() && folder.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==string::npos);
    }
    // A successful last fragment may have lost its HTTP response. Reconcile it
    // by the deterministic content name and length before starting a new upload.
    if(!googleFind(auth,"name='"+name+"' and '"+folder+"' in parents",to_string(size)).empty()) return;
    J meta={{"name",name},{"parents",J::array({folder})},{"mimeType","application/zip"}};
    string body=meta.dump();
    string head=auth+jsonType+"X-Upload-Content-Type: application/zip\r\nX-Upload-Content-Length: "+to_string(size)+"\r\n";
    vector<char> reply(65536),location(16384);
    string endpoint=string(driveUpload)+"?uploadType=resumable&fields=id,name,size";
    int status=cs_request_location("POST",endpoint.c_str(),head.c_str(),body.data(),body.size(),reply.data(),reply.size(),location.data(),location.size());
    string url=location.data();
    check(status==200 && url.starts_with(string(driveUpload)+"?") && url.find("upload_id=")!=string::npos &&
        url.find_first_of("\r\n\\ #")==string::npos);
    ifstream input(path,ios::binary);
    string chunk(1024*1024,'\0');
    for(uint64_t offset=0;offset<size;){
        check(active());
        size_t n=min<uint64_t>(chunk.size(),size-offset);
        chunk.resize(n);
        check(bool(input.read(chunk.data(),n)));
        auto range="Content-Type: application/zip\r\nContent-Range: bytes "+to_string(offset)+"-"+to_string(offset+n-1)+"/"+to_string(size)+"\r\n";
        auto part=request("PUT",url,auth+range,chunk);
        offset+=n;
        if(offset<size) check(part.status==308);
        else check((part.status==200 || part.status==201) && part.data.value("name","")==name &&
            part.data.value("size","")==to_string(size) && !part.data.value("id","").empty());
    }
}
}
