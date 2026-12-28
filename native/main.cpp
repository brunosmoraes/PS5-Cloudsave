#include "console.hpp"
#include "entropy.hpp"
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
void notify(const char *message) {
    Toast toast{};
    std::snprintf(toast.message,sizeof toast.message,"%s",message);
    sceKernelSendNotificationRequest(0,&toast,sizeof toast,0);
}
bool localIp(char *out) {
    ifaddrs *interfaces=nullptr;
    if(getifaddrs(&interfaces)!=0)return false;
    bool found=false;
    for(auto *it=interfaces;it;it=it->ifa_next){
        if(!it->ifa_addr || it->ifa_addr->sa_family!=AF_INET)continue;
        auto &ip=reinterpret_cast<const sockaddr_in*>(it->ifa_addr)->sin_addr;
        const auto n=ntohl(ip.s_addr);
        if(!n || (n>>24)==127 || (n>>16)==0xa9fe)continue;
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
    std::snprintf(line,sizeof line,"CloudSave beta 3 | %s | %d\n",stage,code);
    if(fd>=0){(void)write(fd,line,strlen(line));close(fd);}
    if(code!=0)notify(line);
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
extern "C" void cs_ready(const char *key,bool allowBrowser) {
    char address[INET_ADDRSTRLEN]{},url[128]{},message[192]{};
    bool haveIp=localIp(address);
    if(!haveIp)std::snprintf(address,sizeof address,"IP-PS5");
    const char *prompt=translated("Abra no celular","Open on your phone","Abre en el móvil");
    std::snprintf(message,sizeof message,"CloudSave • %s\nhttp://%s:%hu/#%s",prompt,address,port,key);
    notify(message);
    if(!allowBrowser||!haveIp||access("/data/CloudSave/state.json",F_OK)==0)return;
    auto app=cs::runningTitle();
    if(app && app->empty()){
        std::snprintf(url,sizeof url,"http://%s:%hu/tv#%s",address,port,key);
        cs_stage("BROWSER",0);
        sceSystemServiceLaunchWebBrowser(url,nullptr);
    }
}
int main(){
    notify("CloudSave beta 3 - Starting / Iniciando");
    int err=0;
    if(mkdir("/data/CloudSave",0700)!=0 && errno!=EEXIST)err=errno;
    cs_stage("MAIN",0);
    if(err)cs_stage("DIRECTORY",err);
    signal(SIGPIPE,SIG_IGN);
    signal(SIGHUP,SIG_IGN);
    return cloudsave_run(port);
}
