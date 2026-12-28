#include "transport.h"
#include "ca.h"
#include <mbedtls/ssl.h>
#include <mbedtls/entropy.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <string>
#include <string_view>
#include <mutex>
#include <memory>
#include <stdexcept>
#include <chrono>

extern "C" int sceRandomGetRandomNumber(void *,size_t);
extern "C" int mbedtls_hardware_poll(void *,unsigned char *data,size_t n,size_t *done){
    *done=0;
    while(*done<n){
        auto amt=std::min<size_t>(n-*done,64);
        if(sceRandomGetRandomNumber(data+*done,amt)!=0) return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
        *done+=amt;
    }
    return 0;
}
namespace {
using namespace std;
void require(bool value){if(!value) throw runtime_error("Transport failure");}
int random_source(void *,unsigned char *data,size_t n){
    size_t done;
    return mbedtls_hardware_poll(nullptr,data,n,&done);
}
int put(void *fd,const unsigned char *data,size_t n){
    ssize_t count=send(*static_cast<int*>(fd),data,n,MSG_NOSIGNAL);
    return count>0?int(count):MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
int get(void *fd,unsigned char *data,size_t n){
    ssize_t count=recv(*static_cast<int*>(fd),data,n,0);
    return count>=0?int(count):MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
struct Connection {
    int fd=-1;
    mbedtls_ssl_context ctx{};
    mbedtls_ssl_config cfg{};
    mbedtls_x509_crt ca{};
    Connection(){
        mbedtls_ssl_init(&ctx);
        mbedtls_ssl_config_init(&cfg);
        mbedtls_x509_crt_init(&ca);
    }
    ~Connection(){
        if(fd>=0) close(fd);
        mbedtls_ssl_free(&ctx);
        mbedtls_ssl_config_free(&cfg);
        mbedtls_x509_crt_free(&ca);
    }
    void open(const string &host){
        addrinfo hints{},*info=nullptr;
        hints.ai_family=AF_INET;
        hints.ai_socktype=SOCK_STREAM;
        require(getaddrinfo(host.c_str(),"443",&hints,&info)==0 && info);
        unique_ptr<addrinfo,decltype(&freeaddrinfo)> cleanup(info,freeaddrinfo);
        for(auto p=info;p;p=p->ai_next){
            fd=socket(AF_INET,SOCK_STREAM,0);
            if(fd<0) continue;
            timeval tv{25,0};
            require(setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv)==0 &&
                setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv)==0);
            if(connect(fd,p->ai_addr,p->ai_addrlen)==0) break;
            close(fd);
            fd=-1;
        }
        require(fd>=0);
        require(psa_crypto_init()==PSA_SUCCESS);
        // Unsupported roots can be skipped, but an empty trust store is fatal.
        require(mbedtls_x509_crt_parse(&ca,reinterpret_cast<const unsigned char*>(roots),sizeof roots)>=0 &&
            ca.raw.len>0);
        require(mbedtls_ssl_config_defaults(&cfg,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,
            MBEDTLS_SSL_PRESET_DEFAULT)==0);
        mbedtls_ssl_conf_authmode(&cfg,MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&cfg,&ca,nullptr);
        mbedtls_ssl_conf_rng(&cfg,random_source,nullptr);
        require(mbedtls_ssl_setup(&ctx,&cfg)==0);
        require(mbedtls_ssl_set_hostname(&ctx,host.c_str())==0);
        mbedtls_ssl_set_bio(&ctx,&fd,put,get,nullptr);
        require(mbedtls_ssl_handshake(&ctx)==0 && mbedtls_ssl_get_verify_result(&ctx)==0);
    }
    void write(const void *p,size_t len){
        auto data=static_cast<const unsigned char*>(p);
        while(len){
            size_t n=min<size_t>(len,16384);
            int sent=mbedtls_ssl_write(&ctx,data,n);
            require(sent>0&&size_t(sent)<=n);
            data+=sent;
            len-=sent;
        }
    }
    int read(unsigned char *p,size_t n){
        int count=mbedtls_ssl_read(&ctx,p,n);
        if(count==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
        require(count>=0);
        return count;
    }
};
string lower(string s){
    for(char &c:s) c=static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
size_t number(string_view line,int base){
    size_t n{};
    auto result=from_chars(line.data(),line.data()+line.size(),n,base);
    require(result.ec==errc()&&result.ptr==line.data()+line.size());
    return n;
}
struct Response {
    Connection &conn;
    string buf;
    char *out;
    size_t left;
    chrono::steady_clock::time_point end=chrono::steady_clock::now()+chrono::seconds(120);
    bool more(){
        require(chrono::steady_clock::now()<end);
        unsigned char tmp[8192];
        int n=conn.read(tmp,sizeof tmp);
        buf.append(reinterpret_cast<char*>(tmp),n);
        return n>0;
    }
    string popline(){
        size_t pos;
        while((pos=buf.find("\r\n"))==string::npos) require(buf.size()<32768&&more());
        auto ret=buf.substr(0,pos);
        buf.erase(0,pos+2);
        return ret;
    }
    void receive(size_t n){
        require(n<left);
        while(n){
            if(buf.empty()) require(more());
            auto copy=min(n,buf.size());
            memcpy(out,buf.data(),copy);
            out+=copy;
            n-=copy;
            left-=copy;
            buf.erase(0,copy);
        }
        *out=0;
    }
    int read(string *location){
        auto status=popline();
        require((status.starts_with("HTTP/1.1 ")||status.starts_with("HTTP/1.0 ")) && status.size()>=12);
        int code=int(number(string_view(status).substr(9,3),10));
        require(code>=200&&code<=599);
        size_t length=0;
        bool known=false,chunked=false;
        for(unsigned count=0;;count++){
            require(count<256);
            auto line=popline();
            if(line.empty()) break;
            auto colon=line.find(':');
            require(colon!=string::npos);
            auto key=lower(line.substr(0,colon));
            string_view value(line);
            value.remove_prefix(colon+1);
            while(!value.empty()&&(value.front()==' '||value.front()=='\t')) value.remove_prefix(1);
            if(key=="location" && location){
                require(location->empty() && !value.empty() && value.size()<16384);
                require(value.find_first_of("\r\n\t \\#")==string::npos && value.find('\0')==string::npos);
                location->assign(value);
            } else if(key=="content-length") {
                require(!known&&!chunked);
                length=number(value,10);
                known=true;
            } else if(key=="transfer-encoding"){
                require(!known&&!chunked&&lower(string(value))=="chunked");
                chunked=true;
            } else if(key=="content-encoding") require(lower(string(value))=="identity");
        }
        if(code==204 || code==304 || code==308) return code;
        if(known) receive(length);
        else if(chunked){
            for(;;){
                auto size=popline();
                auto n=number(string_view(size).substr(0,size.find(';')),16);
                if(!n) break;
                receive(n);
                require(popline().empty());
            }
        } else {
            do {receive(buf.size());} while(more());
        }
        return code;
    }
};
}
extern "C" int cs_request(const char *method,const char *url,const char *headers,const void *body,size_t size,char *reply,size_t capacity){
    return cs_request_location(method,url,headers,body,size,reply,capacity,nullptr,0);
}
extern "C" int cs_request_location(const char *method,const char *url,const char *headers,const void *body,size_t size,
                                   char *reply,size_t capacity,char *location,size_t locationCapacity){
    if(location && locationCapacity) location[0]=0;
    if(!method||!url||!reply||!capacity||(!body&&size)||(location&&!locationCapacity)) return -1;
    reply[0]=0;
    try {
        string verb(method),uri(url),extra(headers?headers:"");
        require(verb=="GET"||verb=="POST"||verb=="PUT");
        require(uri.size()<16384&&uri.find_first_of("\r\n\t \\#")==string::npos);
        require(uri.starts_with("https://"));
        auto slash=uri.find('/',8);
        require(slash!=string::npos);
        auto host=lower(uri.substr(8,slash-8));
        bool upload=host.ends_with(".1drv.com")||host.ends_with(".onedrive.com")||
                    host.ends_with(".storage.live.com")||host.ends_with(".sharepoint.com");
        require(host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")==string::npos);
        bool api=host=="graph.microsoft.com"||host=="www.googleapis.com";
        bool oauth=host=="login.microsoftonline.com"||host=="oauth2.googleapis.com";
        require(api||(oauth&&verb=="POST")||(upload&&verb=="PUT"));
        require(!location||host=="www.googleapis.com");
        // Only app-provided headers are accepted. In particular the signed
        // Microsoft upload hosts must never receive a user's OAuth token.
        string_view rest(extra);
        while(!rest.empty()){
            auto split=rest.find("\r\n");
            require(split!=string_view::npos);
            auto line=rest.substr(0,split);
            auto colon=line.find(':');
            require(colon!=string_view::npos && line.find_first_of("\r\n")==string_view::npos);
            string key=lower(string(line.substr(0,colon)));
            require(key=="content-type"||key=="content-range"||key=="x-upload-content-type"||
                    key=="x-upload-content-length"||(key=="authorization"&&api));
            rest.remove_prefix(split+2);
        }
        static mutex tls_lock;
        lock_guard<mutex> lock(tls_lock);
        auto c=make_unique<Connection>();
        c->open(host);
        string head=verb+" "+uri.substr(slash)+" HTTP/1.1\r\nHost: "+host+
            "\r\nConnection: close\r\nUser-Agent: CloudSave/0.2\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n"+extra;
        if(verb!="GET") head+="Content-Length: "+to_string(size)+"\r\n";
        head+="\r\n";
        c->write(head.data(),head.size());
        c->write(body,size);
        Response r{*c,{},reply,capacity};
        string urlHeader;
        int status=r.read(location?&urlHeader:nullptr);
        if(location && status>=200 && status<300 && !urlHeader.empty()){
            require(urlHeader.size()<locationCapacity && urlHeader.starts_with("https://www.googleapis.com/"));
            memcpy(location,urlHeader.c_str(),urlHeader.size()+1);
        }
        return status;
    } catch(...) {reply[0]=0;return -1;}
}
