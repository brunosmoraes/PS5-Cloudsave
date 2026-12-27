#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <cstdint>

extern "C" {
int sceNetInit(void);
int sceNetCtlInit(void);
int sceNetCtlGetInfo(int, void *);
int sceRandomGetRandomNumber(void *, size_t);
int sceUserServiceInitialize(void *);
int sceSystemServiceLaunchWebBrowser(const char *, void *);
struct Toast { unsigned char reserved[45]; char message[3075]; };
int sceKernelSendNotificationRequest(int, Toast *, unsigned long, int);
int cloudsave_run(const char *, unsigned short, const char *);
}

namespace {
constexpr unsigned short port=7079;
char address[INET_ADDRSTRLEN]{};
char pairing[13]{};
void notify(const char *message) {
    Toast toast{};
    std::snprintf(toast.message,sizeof toast.message,"%s",message);
    sceKernelSendNotificationRequest(0,&toast,sizeof toast,0);
}
bool get_ip() {
    alignas(16) char info[1024]{};
    in_addr ip{};
    if(sceNetCtlGetInfo(14,info)==0 && inet_pton(AF_INET,info,&ip)==1 &&
       ip.s_addr && ip.s_addr!=htonl(INADDR_LOOPBACK))
        return inet_ntop(AF_INET,&ip,address,sizeof address)!=nullptr;
    // UDP connect only chooses the outgoing interface. It transmits no data.
    int fd=socket(AF_INET,SOCK_DGRAM,0);
    if(fd<0) return false;
    sockaddr_in remote{},local{};
    remote.sin_family=AF_INET;
    remote.sin_port=htons(443);
    inet_pton(AF_INET,"192.0.2.1",&remote.sin_addr);
    socklen_t n=sizeof local;
    bool ok=connect(fd,reinterpret_cast<sockaddr*>(&remote),sizeof remote)==0 &&
        getsockname(fd,reinterpret_cast<sockaddr*>(&local),&n)==0 && local.sin_addr.s_addr &&
        inet_ntop(AF_INET,&local.sin_addr,address,sizeof address);
    close(fd);
    return ok;
}
bool token() {
    constexpr char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static_assert(sizeof alphabet==33);
    uint8_t bytes[12];
    if(sceRandomGetRandomNumber(bytes,sizeof bytes)!=0) return false;
    for(size_t i=0;i<sizeof bytes;i++) pairing[i]=alphabet[bytes[i]&31];
    return true;
}
}
extern "C" void cs_ready() {
    char url[128]{},message[192]{};
    std::snprintf(url,sizeof url,"http://%s:%hu/tv#%s",address,port,pairing);
    std::snprintf(message,sizeof message,"CloudSave • No celular, abra\nhttp://%s:%hu/#%s",address,port,pairing);
    notify(message);
    if(access("/data/CloudSave/state.json",F_OK)!=0) {
        sceUserServiceInitialize(nullptr);
        sceSystemServiceLaunchWebBrowser(url,nullptr);
    }
}
int main() {
    signal(SIGPIPE,SIG_IGN);
    sceNetInit();
    sceNetCtlInit();
    for(int i=0;i<30 && !get_ip();i++) sleep(1);
    if(!address[0] || !token()) {
        notify("CloudSave • Rede ou código de acesso indisponível.");
        return 1;
    }
    int result=cloudsave_run(address,port,pairing);
    if(result!=0) notify("CloudSave • O serviço não iniciou. Verifique a porta 7079.");
    return result;
}
