#pragma once
#ifdef _WIN32
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket=SOCKET;
inline int netError(){return WSAGetLastError();}
inline void closeFd(Socket fd){closesocket(fd);}
constexpr int sendFlags=0;
constexpr Socket badFd=INVALID_SOCKET;
inline bool lostListener(int code){return code==WSAENOTSOCK || code==WSAENETDOWN || code==WSAEINVAL;}
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cerrno>
using Socket=int;
inline int netError(){return errno;}
inline void closeFd(Socket fd){close(fd);}
constexpr int sendFlags=MSG_NOSIGNAL;
constexpr Socket badFd=-1;
inline bool lostListener(int code){return code==EBADF || code==ENOTSOCK || code==ENETDOWN || code==EINVAL;}
#endif
#include <string>
namespace cs {
inline bool privateAddress(in_addr ip){
    auto n=ntohl(ip.s_addr);
    return (n>>24)==127 || (n>>24)==10 || (n>>16)==0xc0a8 ||
        (n>>20)==0xac1 || (n>>16)==0xa9fe;
}
inline Socket openListener(unsigned short port,const char *&step,int &error){
    step="SOCKET";
    Socket fd=socket(AF_INET,SOCK_STREAM,0);
    if(fd==badFd){error=netError();return badFd;}
#ifndef _WIN32
    int on=1;
    setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&on,sizeof on);
#endif
    sockaddr_in addr{};
#ifdef CLOUDSAVE_PS5
    addr.sin_len=sizeof addr;
#endif
    addr.sin_family=AF_INET;
    addr.sin_port=htons(port);
    addr.sin_addr.s_addr=htonl(INADDR_ANY);
    step="BIND";
    if(::bind(fd,reinterpret_cast<sockaddr*>(&addr),sizeof addr)==0){
        step="LISTEN";
        if(listen(fd,12)==0){error=0;return fd;}
    }
    error=netError();
    closeFd(fd);
    return badFd;
}
inline std::string localHost(Socket client){
    sockaddr_in bound{};
    socklen_t size=sizeof bound;
    char ip[INET_ADDRSTRLEN]{};
    if(getsockname(client,reinterpret_cast<sockaddr*>(&bound),&size)!=0 ||
       !privateAddress(bound.sin_addr) || !inet_ntop(AF_INET,&bound.sin_addr,ip,sizeof ip))return {};
    return std::string(ip)+":"+std::to_string(ntohs(bound.sin_port));
}
inline void timeout(Socket fd){
#ifdef _WIN32
    DWORD t=4000;
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&t),sizeof t);
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<char*>(&t),sizeof t);
#else
    timeval t{4,0};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
#endif
}
}
