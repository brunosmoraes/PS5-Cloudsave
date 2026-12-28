#pragma once
#include <charconv>
#include <string_view>

namespace cs {
// Only a complete, final line records the outcome of the latest attempt.
inline int mediaResult(std::string_view tail) {
    if(tail.empty() || tail.back()!='\n')return 2;
    tail.remove_suffix(1);
    tail.remove_prefix(tail.find_last_of('\n')+1);
    if(!tail.starts_with("RESULT "))return 2;
    tail.remove_prefix(7);
    int result=-1;
    auto end=tail.data()+tail.size();
    auto parsed=std::from_chars(tail.data(),end,result);
    if(parsed.ec!=std::errc{} || parsed.ptr!=end)return 2;
    return result==0 || result==1 || (result>=100 && result<=112)?result:2;
}
}
