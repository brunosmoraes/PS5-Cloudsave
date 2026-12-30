#include "native/state_store.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <string_view>
#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace fs=std::filesystem;
using namespace std;
using cs::storePrivate;
using Files=cs::store_detail::Files;

string readFile(const fs::path &path){
    ifstream input(path,ios::binary);
    assert(input);
    return {istreambuf_iterator<char>(input),istreambuf_iterator<char>()};
}
set<fs::path> entries(){
    set<fs::path> result;
    for(const auto &entry:fs::directory_iterator("."))result.insert(entry.path());
    return result;
}

// Use real files and inject failures into the same transaction as storePrivate.
struct Faults:Files {
    static inline string_view fault;
    static inline int writes,syncs,closes;
    static int write(int fd,const char *data,unsigned size){
        if(++writes==1){errno=EINTR;return -1;}
        if(writes==2)return Files::write(fd,data,1);
        if(fault=="full"){errno=ENOSPC;return -1;}
        if(fault=="zero")return 0;
        return Files::write(fd,data,size);
    }
    static int sync(int fd){
        if(++syncs==1){errno=EINTR;return -1;}
        if(fault=="sync"){errno=EIO;return -1;}
        return Files::sync(fd);
    }
    static int close(int fd){
        ++closes;
        const int result=Files::close(fd);
        if(fault=="close"){errno=EIO;return -1;}
        return result;
    }
    static int replace(const char *src,const char *dst){
        if(fault=="commit")return EACCES;
        return Files::replace(src,dst);
    }
};

template<class Action>
void expectError(Action action,string_view code,int number=0){
    const auto before=entries();
    try {
        action();
        assert(false);
    } catch(const cs::StoreError &e){
        assert(code==e.code && e.number!=0 && (!number || number==e.number));
    }
    assert(entries()==before);
}

int main(){
    const string path="state.json",data=string("A\0B\n",4)+string(140000,'x');
    ofstream(path+".new")<<"legacy";
    ofstream(path+".tmp.0")<<"other";
    ofstream("target")<<"unchanged";
    error_code ec;
    fs::create_symlink("target",path+".tmp.1",ec);
    const bool symlink=!ec;
    if(!symlink)fs::create_hard_link("target",path+".tmp.1",ec);
    if(ec)cout<<"SKIP: creating links is not permitted on this host\n";
    storePrivate(path,"first");
    assert(readFile(path)=="first");
    storePrivate(path,data);
    assert(readFile(path)==data);
    storePrivate(path,"");
    assert(readFile(path).empty());
    assert(readFile(path+".new")=="legacy" && readFile(path+".tmp.0")=="other");
    assert(readFile("target")=="unchanged");
    if(!ec)assert(fs::equivalent(path+".tmp.1","target"));
    assert(!fs::exists(path+(ec?".tmp.1":".tmp.2")));
#ifndef _WIN32
    struct stat info{};
    assert(::stat(path.c_str(),&info)==0 && (info.st_mode&0777)==0600);
#endif
    expectError([]{storePrivate("absent/file","a");},"storage_open");
    fs::create_directory("directory");
    expectError([]{storePrivate("directory","a");},"storage_commit");
    assert(fs::is_directory("directory"));
    storePrivate(path,"previous");
    auto checkFailure=[&](string_view fault,string_view code,int number){
        Faults::fault=fault;
        Faults::writes=Faults::syncs=Faults::closes=0;
        expectError([&]{cs::store_detail::store<Faults>(path,data);},code,number);
        assert(Faults::closes==1 && readFile(path)=="previous");
    };
    checkFailure("full","storage_write",ENOSPC);
    checkFailure("zero","storage_write",EIO);
    checkFailure("sync","storage_sync",EIO);
    checkFailure("close","storage_sync",EIO);
    checkFailure("commit","storage_commit",EACCES);
    Faults::fault="";
    Faults::writes=Faults::syncs=Faults::closes=0;
    cs::store_detail::store<Faults>(path,data);
    assert(readFile(path)==data && Faults::syncs==2 && Faults::closes==1);
    if(!ec)cout<<"PASS: "<<(symlink?"symlink":"hard link")<<" collision\n";
    cout<<"PASS: atomic updates, collisions, partial writes, EINTR, "
          "open/write/sync/close/commit failures and recovery\n";
}
