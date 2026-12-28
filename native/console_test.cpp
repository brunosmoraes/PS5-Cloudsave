#include "console.hpp"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

namespace {
int first=0,second=0;
bool readFirst=true;
const char *title=nullptr;
void choose(int a,int b,const char *game=nullptr){
    first=a;second=b;readFirst=true;title=game;
}
}
extern "C" int sceSystemServiceGetAppIdOfRunningBigApp(){
    if(readFirst){readFirst=false;return first;}
    return second;
}
extern "C" int sceSystemServiceGetAppTitleId(int,char *out){
    if(!title) return -1;
    std::strcpy(out,title);
    return 0;
}
extern "C" int sceUserServiceGetUserName(std::int32_t id,char *out,std::size_t size){
    if(size<7 || id!=0xab) return -1;
    std::strcpy(out,"Player");
    return 0;
}
int main(){
    choose(0,0);
    assert(cs::runningTitle()==std::string{} && cs::lastAppId()==0);
    choose(-1,0);
    assert(!cs::runningTitle() && cs::lastAppId()==-1);
    choose(0,2);
    assert(!cs::runningTitle() && cs::lastAppId()==2);
    choose(11,11);
    assert(!cs::runningTitle());
    choose(11,11,"PPSA00001");
    assert(cs::runningTitle()=="PPSA00001");
    choose(11,12,"PPSA00001");
    assert(!cs::runningTitle() && cs::lastAppId()==12);
    choose(11,11,"");
    assert(!cs::runningTitle());
    choose(11,11,"INVALID\n");
    assert(!cs::runningTitle());
    assert(cs::displayName("000000ab")=="Player");
    assert(cs::displayName("AB")=="Player");
    assert(cs::displayName("ac")=="ac");
    assert(cs::displayName("ab/").empty());
    assert(cs::displayName("123456789").empty());
    std::cout<<"console: 13 checks passed\n";
}
