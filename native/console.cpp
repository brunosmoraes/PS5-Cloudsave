#include "console.hpp"
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iterator>

extern "C" {
int sceSystemServiceGetAppIdOfRunningBigApp(void);
int sceSystemServiceGetAppTitleId(int app_id, char *title);
int sceUserServiceGetUserName(std::int32_t user_id, char *name, std::size_t capacity);
}

namespace cs {
namespace {
std::atomic<int> lastId{-1};
int queryAppId(){
    const int id=sceSystemServiceGetAppIdOfRunningBigApp();
    lastId.store(id,std::memory_order_relaxed);
    return id;
}
}
int lastAppId() noexcept { return lastId.load(std::memory_order_relaxed); }

std::optional<std::string> runningTitle(){
    const int id=queryAppId();
    if(id<0) return std::nullopt;
    if(id==0){
        // A single idle sample during an app switch isn't a stable observation.
        if(queryAppId()!=0) return std::nullopt;
        return std::string{};
    }
    char title[32]{};
    if(sceSystemServiceGetAppTitleId(id,title)!=0 || queryAppId()!=id) return std::nullopt;
    auto end=std::find(std::begin(title),std::end(title),'\0');
    if(end==std::end(title) || end==title) return std::nullopt;
    std::string value(title,end);
    if(value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
        return std::nullopt;
    return value;
}

std::string displayName(const std::string &hex){
    if(hex.empty() || hex.size()>8) return {};
    std::uint32_t id{};
    const auto parsed=std::from_chars(hex.data(),hex.data()+hex.size(),id,16);
    if(parsed.ec!=std::errc{} || parsed.ptr!=hex.data()+hex.size()) return {};
    char name[128]{};
    if(sceUserServiceGetUserName(static_cast<std::int32_t>(id),name,sizeof name)!=0) return hex;
    const auto end=std::find(std::begin(name),std::end(name),'\0');
    if(end==std::end(name) || end==name ||
        std::any_of(name,end,[](unsigned char c){return c<32 || c==127;})) return hex;
    return std::string(name,end);
}
}
