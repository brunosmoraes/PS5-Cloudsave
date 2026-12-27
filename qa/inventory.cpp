#include "sync.hpp"
#include <iostream>
#include <cstring>
using namespace cs;
// Consume only the two read-only JSON responses passed in memory by the test.
J responses;
extern "C" int cs_request(const char *verb,const char *uri,const char*,const void*,size_t,char *out,size_t cap){
    string path(uri);
    if(string(verb)!="GET" || !responses.contains(path)) return -1;
    string value=responses.at(path).dump();
    if(value.size()+1>cap) return -1;
    memcpy(out,value.c_str(),value.size()+1);
    return 200;
}
int main(){
    cin>>responses;
    Service svc("inventory-test");
    svc.tick();
    auto result=svc.status();
    if(!result["console"]["online"] || result["profiles"].empty()) return 1;
    cout<<"Profiles: "<<result["profiles"].size()<<", titles: "<<svc.titles.size()
        <<", automatic: "<<result["console"]["automatic"]<<endl;
}
