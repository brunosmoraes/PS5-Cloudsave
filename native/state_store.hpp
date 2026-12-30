#pragma once
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <string>
#ifdef _WIN32
#include <filesystem>
#include <io.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#endif

namespace cs {
struct StoreError { const char *code; int number; };

namespace store_detail {
struct Files {
#ifdef _WIN32
    static int create(const char *name){
        return ::_open(name,_O_WRONLY|_O_BINARY|_O_CREAT|_O_EXCL,_S_IREAD|_S_IWRITE);
    }
    static int write(int fd,const char *data,unsigned size){return ::_write(fd,data,size);}
    static int sync(int fd){return ::_commit(fd);}
    static int close(int fd){return ::_close(fd);}
    static int replace(const char *src,const char *dst){
        std::error_code error;
        std::filesystem::rename(src,dst,error);
        return error.value();
    }
#else
    static int create(const char *name){
        return ::open(name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    }
    static auto write(int fd,const char *data,unsigned size){return ::write(fd,data,size);}
    static int sync(int fd){return ::fsync(fd);}
    static int close(int fd){return ::close(fd);}
    static int replace(const char *src,const char *dst){
        return std::rename(src,dst)==0?0:errno;
    }
#endif
};

template<class IO>
inline void store(const std::string &path,const std::string &bytes){
    // Only clean up a file we created. Skip stale files from interrupted saves.
    std::string tmp;
    int fd=-1;
    for(unsigned i=0;i<64;++i){
        tmp=path+".tmp."+std::to_string(i);
        do {fd=IO::create(tmp.c_str());} while(fd<0 && errno==EINTR);
        if(fd>=0)break;
        if(errno!=EEXIST && errno!=ELOOP)throw StoreError{"storage_open",errno};
    }
    if(fd<0)throw StoreError{"storage_open",EEXIST};
    try {
        std::size_t offset=0;
        while(offset<bytes.size()){
            const auto remaining=bytes.size()-offset;
            const auto size=remaining>65536?65536u:static_cast<unsigned>(remaining);
            const auto n=IO::write(fd,bytes.data()+offset,size);
            if(n<0 && errno==EINTR)continue;
            if(n<=0)throw StoreError{"storage_write",n==0?EIO:errno};
            offset+=static_cast<std::size_t>(n);
        }
        while(IO::sync(fd)!=0){
            if(errno!=EINTR)throw StoreError{"storage_sync",errno};
        }
        // A failed close may already have released this descriptor.
        const int result=IO::close(fd);
        fd=-1;
        if(result!=0)throw StoreError{"storage_sync",errno};
        if(const int error=IO::replace(tmp.c_str(),path.c_str()))
            throw StoreError{"storage_commit",error};
    } catch(...) {
        if(fd>=0)IO::close(fd);
        std::remove(tmp.c_str());
        throw;
    }
}
}

inline void storePrivate(const std::string &path,const std::string &bytes){
    store_detail::store<store_detail::Files>(path,bytes);
}
}
