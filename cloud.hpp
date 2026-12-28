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
inline Reply request(const string &method,const string &url,const string &headers="",const string &body="",size_t maxSize=256*1024){
    vector<char> reply(maxSize+1);
    int code=cs_request(method.c_str(),url.c_str(),headers.c_str(),body.data(),body.size(),reply.data(),maxSize);
    if(code<100) throw runtime_error("Network unavailable");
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
    auto result=success(request("POST",google?"https://oauth2.googleapis.com/device/code":string(login)+"devicecode",formType,body));
    check(!result.at("user_code").get<string>().empty() && !result.at("device_code").get<string>().empty());
    return result;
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
