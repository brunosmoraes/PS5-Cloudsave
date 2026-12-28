#include "console.hpp"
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
int sceSystemServiceParamGetInt(int32_t, int32_t *);
int sceSystemServiceLaunchWebBrowser(const char *, void *);
struct Toast { unsigned char reserved[45]; char message[3075]; };
int sceKernelSendNotificationRequest(int, Toast *, unsigned long, int);
int cloudsave_run(const char *, unsigned short, const char *);
}

namespace {
constexpr unsigned short port=7079;
char address[INET_ADDRSTRLEN]{};
char pairing[13]{};
const char *messageForConsole(const char *pt, const char *en, const char *es) {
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
        local.sin_addr.s_addr!=htonl(INADDR_LOOPBACK) &&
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
    const char *prompt=messageForConsole("Abra no celular","Open on your phone","Abre en el móvil");
    std::snprintf(message,sizeof message,"CloudSave • %s\nhttp://%s:%hu/#%s",prompt,address,port,pairing);
    notify(message);
    auto app=cs::runningTitle();
    if(access("/data/CloudSave/state.json",F_OK)!=0 && app && app->empty()) {
        sceSystemServiceLaunchWebBrowser(url,nullptr);
    }
}
int main() {
    signal(SIGPIPE,SIG_IGN);
    sceNetInit();
    sceNetCtlInit();
    sceUserServiceInitialize(nullptr);
    unsigned waits=0;
    while(!get_ip()) {
        if(waits==6) notify(messageForConsole(
            "CloudSave • Aguardando conexão com a rede local.",
            "CloudSave • Waiting for the local network.",
            "CloudSave • Esperando conexión a la red local."));
        if(waits<7) ++waits;
        sleep(5);
    }
    if(!token()) {
        notify(messageForConsole(
            "CloudSave • Não foi possível gerar o código de acesso.",
            "CloudSave • Unable to generate an access code.",
            "CloudSave • No se pudo generar el código de acceso."));
        return 1;
    }
    int result=cloudsave_run(address,port,pairing);
    if(result!=0) notify(messageForConsole(
        "CloudSave • Falha ao iniciar. Verifique a porta 7079 e o armazenamento.",
        "CloudSave • Startup failed. Check port 7079 and storage.",
        "CloudSave • No se pudo iniciar. Revisa el puerto 7079 y el almacenamiento."));
    return result;
}
