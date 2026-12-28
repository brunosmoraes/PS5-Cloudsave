#pragma once
#include "native/console.hpp"
#include "cloud.hpp"
#include <chrono>
#include <optional>
namespace cs {
using namespace std;
struct Source {
    string disk,member;
    uint64_t bytes;
    int64_t modified;
};
struct Snapshot {
    vector<Source> files;
    string stamp;
    uint64_t bytes=0;
};
inline bool directory(const fs::path &path){
    error_code err;
    auto stat=fs::symlink_status(path,err);
    if(err==errc::no_such_file_or_directory) return false;
    check(!err);
    return fs::is_directory(stat);
}
inline Snapshot inspect(const fs::path &home,const string &uid,const string &title){
    check(userId(uid) && titleId(title) && directory(home/uid));
    Snapshot result;
    for(string kind:{"savedata_prospero","savedata"}){
        auto base=home/uid/kind;
        if(!directory(base) || !directory(base/title))continue;
        for(auto &file:fs::directory_iterator(base/title)){
            auto name=file.path().filename().string();
            if(name.empty() || name.front()=='.' || !fs::is_regular_file(file.symlink_status())) continue;
            check(filenameOK(name));
            if(kind=="savedata" && !name.starts_with("sdimg_") && !name.ends_with(".bin")) continue;
            auto bytes=file.file_size();
            check(bytes>0 && bytes<=16ULL*1024*1024*1024-result.bytes);
            result.bytes+=bytes;
            result.files.push_back({file.path().string(),uid+"/"+kind+"/"+title+"/"+name,bytes,
                static_cast<int64_t>(file.last_write_time().time_since_epoch().count())});
        }
    }
    sort(result.files.begin(),result.files.end(),[](auto &a,auto &b){return a.member<b.member;});
    string manifest;
    for(auto &f:result.files) manifest+=f.member+'\0'+to_string(f.bytes)+'\0'+to_string(f.modified)+'\0';
    result.stamp=picosha2::hash256_hex_string(manifest);
    return result;
}
inline string createZip(const Snapshot &snap,const string &uid,const string &title,const string &tmp){
    check(!snap.files.empty());
    {
        Writer writer(tmp,snap.bytes>0xf0000000ULL);
        for(auto &f:snap.files){
            check(fs::is_regular_file(fs::symlink_status(f.disk)));
            check(mz_zip_writer_add_file(&writer.z,f.member.c_str(),f.disk.c_str(),nullptr,0,MZ_NO_COMPRESSION));
        }
        check(mz_zip_writer_finalize_archive(&writer.z));
    }
    return isolate(tmp,uid,title,"");
}
struct Job {
    string uid,title,stamp;
    bool local=false,manual=false;
    time_t account=0;
    int64_t since=-1;
    uint64_t generation=0;
};
inline int64_t clockMilliseconds(){
    return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count();
}
inline bool stable(Job &j,const optional<string> &running,const Snapshot &snap,int64_t now,int seconds){
    if(!running || *running==j.title || snap.files.empty()){
        j.since=-1;
        return false;
    }
    if(j.since<0 || j.stamp!=snap.stamp){
        j.stamp=snap.stamp;j.since=now;
        return false;
    }
    return now-j.since>=seconds*1000LL;
}
}
