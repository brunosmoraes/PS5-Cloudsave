#include "console.hpp"
#include "entropy.hpp"
#include "media_result.hpp"
#include <net/if.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <ifaddrs.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <csignal>
#include <cstdint>
#include <cerrno>

extern "C" {
int sceUserServiceInitialize(void *);
int sceSystemServiceParamGetInt(int32_t, int32_t *);
int sceSystemServiceLaunchWebBrowser(const char *, void *);
struct Toast { unsigned char reserved[45]; char message[3075]; };
int sceKernelSendNotificationRequest(int, Toast *, unsigned long, int);
int cloudsave_run(unsigned short port);
}
namespace {
constexpr unsigned short port=7079;
const char *translated(const char *pt,const char *en,const char *es){
    int32_t locale=1;
    if(sceSystemServiceParamGetInt(1,&locale)!=0) return en;
    if(locale==7 || locale==17) return pt;
    if(locale==3 || locale==20) return es;
    return en;
}
int notify(const char *message) {
    Toast toast{};
    std::snprintf(toast.message,sizeof toast.message,"%s",message);
    return sceKernelSendNotificationRequest(0,&toast,sizeof toast,0);
}
bool localIp(char *out) {
    ifaddrs *interfaces=nullptr;
    if(getifaddrs(&interfaces)!=0)return false;
    bool found=false;
    for(auto *it=interfaces;it;it=it->ifa_next){
        if(!it->ifa_addr || it->ifa_addr->sa_family!=AF_INET ||
           !(it->ifa_flags&IFF_UP) || (it->ifa_flags&IFF_LOOPBACK))continue;
        auto &ip=reinterpret_cast<const sockaddr_in*>(it->ifa_addr)->sin_addr;
        const auto n=ntohl(ip.s_addr);
        if((n>>24)!=10 && (n>>16)!=0xc0a8 && (n>>20)!=0xac1)continue;
        if(inet_ntop(AF_INET,&ip,out,INET_ADDRSTRLEN)){found=true;break;}
    }
    freeifaddrs(interfaces);
    return found;
}
}
// Only constant stage identifiers and numeric errors are allowed in this file.
extern "C" void cs_stage(const char* stage,int code){
    int saved=errno;
    int flags=O_WRONLY|O_CREAT|O_NOFOLLOW|(!strcmp(stage,"MAIN")?O_TRUNC:O_APPEND);
    int fd=open("/data/CloudSave/startup.log",flags,0600);
    char line[128]{};
    std::snprintf(line,sizeof line,"CloudSave beta 6 | %s | %d\n",stage,code);
    if(fd>=0){(void)write(fd,line,strlen(line));close(fd);}
    if(code!=0 && strcmp(stage,"NOTIFY")!=0)notify(line);
    errno=saved;
}
extern "C" bool cs_pair(char *key){
    constexpr char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static_assert(sizeof alphabet==33);
    uint8_t bytes[12]{};
    if(!cs::secureRandom(bytes,sizeof bytes))return false;
    for(size_t i=0;i<sizeof bytes;i++)key[i]=alphabet[bytes[i]&31];
    key[12]=0;
    return true;
}
extern "C" int cs_media_status(){
    // Only the standalone installer registers the tile. Never require its libraries.
    int fd=open("/data/CloudSave/media.log",O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return 3;
    char tail[96];
    const auto length=lseek(fd,0,SEEK_END);
    const auto start=length>static_cast<off_t>(sizeof tail)?length-sizeof tail:0;
    const auto count=length>0 && lseek(fd,start,SEEK_SET)>=0?read(fd,tail,sizeof tail):-1;
    close(fd);
    if(count<=0 || count!=length-static_cast<off_t>(start))return 2;
    // Report the installer's result. An access() probe from the separate
    // service can fail even when the title and icon are in the PS5 catalog.
    return cs::mediaResult({tail,static_cast<size_t>(count)});
}
extern "C" void cs_phone_origin(char *out,size_t capacity){
    char address[INET_ADDRSTRLEN]{};
    if(!capacity)return;
    out[0]=0;
    if(localIp(address))std::snprintf(out,capacity,"http://%s:%hu",address,port);
}
extern "C" int cs_notify_code(const char *key){
    char origin[64]{},message[160]{};
    cs_phone_origin(origin,sizeof origin);
    const char *prompt=translated("Código","Code","Código");
    std::snprintf(message,sizeof message,"CloudSave %s  %.4s %.4s %.4s\n%s",prompt,key,key+4,key+8,
                  origin[0]?origin:translated("IP do PS5 na porta 7079","PS5 IP, port 7079","IP de PS5, puerto 7079"));
    const int result=notify(message);
    cs_stage("NOTIFY",result);
    return result;
}
extern "C" void cs_ready(const char *key,bool allowBrowser) {
    if(allowBrowser)sleep(3);
    const auto media=cs_media_status();
    if(media==0 || media==1){
        cs_stage("MEDIA_HINT",notify(translated("Abra Mídia > CloudSave para ver o QR e o código",
            "Open Media > CloudSave for the QR and code",
            "Abre Multimedia > CloudSave para ver el QR y el código")));
        return;
    }
    cs_stage("NOTIFY_BEGIN",0);
    cs_notify_code(key);
    if(!allowBrowser || access("/data/CloudSave/state.json",F_OK)==0)return;
    auto app=cs::runningTitle();
    if(app && app->empty()){
        cs_stage("BROWSER_BEGIN",0);
        const int rc=sceSystemServiceLaunchWebBrowser("http://127.0.0.1:7079/tv",nullptr);
        cs_stage("BROWSER",rc);
    }
}
int main(){
    const int notice=notify("CloudSave 6 - Iniciando / Starting");
    int err=0;
    if(mkdir("/data/CloudSave",0700)!=0 && errno!=EEXIST)err=errno;
    cs_stage("MAIN",0);
    cs_stage("NOTIFY_START",notice);
    if(err)cs_stage("DIRECTORY",err);
    signal(SIGPIPE,SIG_IGN);
    signal(SIGHUP,SIG_IGN);
    return cloudsave_run(port);
}
