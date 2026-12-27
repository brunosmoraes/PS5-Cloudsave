#include "sync.hpp"
#include "assets.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <charconv>
#include <sstream>
#include <cerrno>
#include <cstring>
extern "C" void cs_ready();
namespace cs {
bool sendAll(int fd,string_view bytes){
    while(!bytes.empty()){
        auto n=send(fd,bytes.data(),bytes.size(),MSG_NOSIGNAL);
        if(n<=0) return false;
        bytes.remove_prefix(n);
    }
    return true;
}
void respond(int fd,int status,const string &type,string_view content){
    string header="HTTP/1.1 "+to_string(status)+(status==200?" OK":" Error")+
        "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
        "Content-Security-Policy: default-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'\r\n"
        "Referrer-Policy: no-referrer\r\nContent-Type: "+type+"; charset=utf-8\r\nContent-Length: "+
        to_string(content.size())+"\r\n\r\n";
    if(sendAll(fd,header)) sendAll(fd,content);
}
void handle(int fd,Service &svc,const string &host,const string &token){
    timeval timeout{4,0};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
    string input;
    auto readMore=[&]{
        char buf[2048];
        auto n=recv(fd,buf,sizeof buf,0);
        require(n>0 && input.size()+n<=16384,"Requisição inválida.");
        input.append(buf,n);
    };
    while(input.find("\r\n\r\n")==string::npos) readMore();
    size_t pos=input.find("\r\n\r\n")+4;
    istringstream head(input.substr(0,pos));
    string method,path,version,line;
    head>>method>>path>>version;
    require(version=="HTTP/1.1" || version=="HTTP/1.0","Versão inválida.");
    getline(head,line);
    map<string,string> fields;
    while(getline(head,line) && line!="\r"){
        size_t colon=line.find(':');
        require(colon!=string::npos,"Cabeçalho inválido.");
        string key=line.substr(0,colon);
        for(auto &c:key)c=tolower(static_cast<unsigned char>(c));
        require(!fields.contains(key),"Cabeçalho repetido.");
        auto value=line.substr(colon+1);
        value.erase(0,value.find_first_not_of(" \t"));
        if(!value.empty() && value.back()=='\r')value.pop_back();
        fields[key]=value;
    }
    require(fields["host"]==host && (!fields.contains("origin") || fields["origin"]=="http://"+host),"Origem inválida.",403);
    require(!fields.contains("transfer-encoding"),"Formato inválido.");
    if(method=="GET"){
        if(path=="/"||path=="/tv"||path=="/tv/")return respond(fd,200,"text/html",index_html);
        if(path=="/style.css")return respond(fd,200,"text/css",style_css);
        if(path=="/app.js")return respond(fd,200,"text/javascript",app_js);
        if(path=="/qr.js")return respond(fd,200,"text/javascript",qr_js);
    }
    string key=fields["x-cloudsave"];
    unsigned diff=key.size()!=token.size();
    key.resize(token.size());
    for(size_t i=0;i<token.size();++i) diff|=key[i]^token[i];
    require(!diff,"Código inválido ou expirado.",401);
    if(method=="GET" && path=="/api/status")return respond(fd,200,"application/json",svc.status().dump(-1,' ',false,J::error_handler_t::replace));
    require(method=="POST" && path.starts_with("/api/"),"Recurso não encontrado.",404);
    require(fields["content-type"].starts_with("application/json"),"Use JSON.",415);
    string size=fields["content-length"];
    size_t count=0;
    auto result=from_chars(size.data(),size.data()+size.size(),count);
    require(result.ec==errc{} && result.ptr==size.data()+size.size() && count>0 && count<=1024,"Tamanho inválido.");
    while(input.size()<pos+count) readMore();
    auto data=J::parse(input.substr(pos,count),nullptr,false);
    require(data.is_object(),"JSON inválido.");
    respond(fd,200,"application/json",svc.action(path,data).dump());
}
void serve(int fd,Service &svc,string host,string token){
    while(true){
        int c=accept(fd,nullptr,nullptr);
        if(c<0){this_thread::sleep_for(chrono::milliseconds(100));continue;}
        try{handle(c,svc,host,token);}
        catch(const ApiError &e){respond(c,e.code,"application/json",J{{"error",e.message}}.dump());}
        catch(...){respond(c,502,"application/json",R"({"error":"Não foi possível concluir. Confira a rede, o Prospero e o armazenamento."})");}
        close(c);
    }
}
}
extern "C" int cloudsave_run(const char *ip,unsigned short port,const char *token){
    using namespace cs;
    try{
        int fd=socket(AF_INET,SOCK_STREAM,0);
        if(fd<0)return 1;
        int on=1;
        setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&on,sizeof on);
        sockaddr_in address{};
        address.sin_family=AF_INET;
        address.sin_port=htons(port);
        if(inet_pton(AF_INET,ip,&address.sin_addr)!=1 || ::bind(fd,(sockaddr*)&address,sizeof address) || listen(fd,12)){
            close(fd);return 2;
        }
        static Service svc("/data/CloudSave");
        string host=string(ip)+":"+to_string(port);
        thread([]{for(;;){
            svc.tick();
            this_thread::sleep_for(chrono::seconds(20));
        }}).detach();
        thread([]{for(;;){
            try{svc.authorize();}catch(...){lock_guard lock(svc.guard);svc.notice="Aguardando conexão com a Microsoft.";}
            this_thread::sleep_for(chrono::seconds(1));
        }}).detach();
        thread([]{for(;;){
            try{svc.runBackups();}catch(...){lock_guard lock(svc.guard);svc.notice="Não foi possível conferir todos os backups. Nova tentativa em um minuto.";}
            this_thread::sleep_for(chrono::seconds(60));
        }}).detach();
        thread(serve,fd,ref(svc),host,string(token)).detach();
        cs_ready();
        serve(fd,svc,host,token);
    }catch(...){return 3;}
    return 0;
}
