#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace {
enum class Mode { ok, fail, shortRead, overreported };
Mode mode=Mode::ok;
unsigned calls=0;
int sysctlbyname(const char *key,void *buf,std::size_t *len,const void *in,std::size_t inSize){
    assert(std::strcmp(key,"kern.rng_pseudo")==0);
    assert(buf && len && *len==64 && !in && inSize==0);
    std::memset(buf,++calls,64);
    if(calls==2){
        if(mode==Mode::fail) return -1;
        if(mode==Mode::shortRead) *len=63;
        if(mode==Mode::overreported) *len=65;
    }
    return 0;
}
}
#define CLOUDSAVE_ENTROPY_TEST
#include "entropy.hpp"

int main(){
    assert(cs::secureRandom(nullptr,0));
    assert(!cs::secureRandom(nullptr,12));
    assert(calls==0);
    std::array<unsigned char,132> buf{};
    for(unsigned count:{1u,12u,63u,64u,65u,128u,130u}){
        calls=0;
        buf.fill(0xaf);
        assert(cs::secureRandom(buf.data()+1,count));
        assert(calls==(count+63)/64);
        for(unsigned i=0;i<count;i++) assert(buf[i+1]==1+i/64);
        assert(buf.front()==0xaf && buf[count+1]==0xaf);
    }
    for(auto error:{Mode::fail,Mode::shortRead,Mode::overreported}){
        calls=0;
        mode=error;
        buf.fill(0xaf);
        assert(!cs::secureRandom(buf.data()+1,130));
        assert(calls==2 && buf.front()==0xaf && buf.back()==0xaf);
        assert(std::all_of(buf.begin()+1,buf.end()-1,[](unsigned char b){return b==0;}));
    }
    std::puts("entropy: 12 cases passed");
}
