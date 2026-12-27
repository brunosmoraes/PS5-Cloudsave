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
const string login="https://login.microsoftonline.com/consumers/oauth2/v2.0/";
const string graph="https://graph.microsoft.com/v1.0/me/drive/";
const string formType="Content-Type: application/x-www-form-urlencoded\r\n";
const string jsonType="Content-Type: application/json\r\n";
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
inline J device(const string &client){
    auto result=success(request("POST",login+"devicecode",formType,
        "client_id="+encode(client)+"&scope=offline_access%20Files.ReadWrite.AppFolder"));
    check(!result.at("user_code").get<string>().empty() && !result.at("device_code").get<string>().empty());
    return result;
}
inline Reply exchange(const string &client,const string &secret,bool refresh){
    return request("POST",login+"token",formType,"client_id="+encode(client)+
        (refresh?"&grant_type=refresh_token&refresh_token=":"&grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&device_code=")+encode(secret));
}
// Microsoft supplies a preauthorized session URL. Only graph.microsoft.com
// receives the OAuth bearer. Send aligned fragments and verify the final item.
template<class Active>
void upload(const string &access,const string &name,const string &path,Active active){
    const string auth=bearer(access);
    const auto root=success(request("GET",graph+"special/approot",auth));
    string id=root.at("id");
    check(!id.empty());
    const string base=graph+"items/"+encode(id)+":/"+encode(name)+":/createUploadSession";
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
}
