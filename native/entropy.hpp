#pragma once
#include <cstddef>
#include <cstring>
#ifndef CLOUDSAVE_ENTROPY_TEST
#include <sys/types.h>
#include <sys/sysctl.h>
#endif

namespace cs {
namespace entropy_detail {
inline void wipe(void *data, std::size_t count) noexcept {
    auto *p=static_cast<volatile unsigned char *>(data);
    while(count){ *p++=0; --count; }
}
}

// The PS5 kernel supplies one 64-byte record per read. A shorter buffer may
// produce ENOMEM even when only a few bytes are needed for pairing. Always
// validate a complete record, then use exactly the requested portion.
inline bool secureRandom(void *out, std::size_t size) noexcept {
    if(!size) return true;
    if(!out) return false;
    unsigned char record[64]{};
    auto *dest=static_cast<unsigned char *>(out);
    std::size_t remaining=size;
    while(remaining){
        std::size_t received=sizeof record;
        if(sysctlbyname("kern.rng_pseudo",record,&received,nullptr,0)!=0 ||
           received!=sizeof record){
            entropy_detail::wipe(record,sizeof record);
            entropy_detail::wipe(out,size);
            return false;
        }
        const auto count=remaining<sizeof record?remaining:sizeof record;
        std::memcpy(dest,record,count);
        dest+=count;
        remaining-=count;
    }
    entropy_detail::wipe(record,sizeof record);
    return true;
}
}
