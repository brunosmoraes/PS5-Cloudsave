#include "transport.h"
#include "entropy.hpp"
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
#include <atomic>
#include <memory>
#include <chrono>

extern "C" int mbedtls_hardware_poll(void *,unsigned char *data,size_t n,size_t *done){
    if(!done) return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    *done=0;
    if(!cs::secureRandom(data,n)) return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    *done=n;
    return 0;
}
namespace {
using namespace std;
using Clock=chrono::steady_clock;
void require(bool value,cs_network_error code=CS_NET_IO){if(!value) throw code;}
// Serialize the shared PSA state. An OAuth request should not wait indefinitely
// for a large upload, even on SDKs without a timed mutex.
struct TlsGuard {
    inline static atomic_flag busy=ATOMIC_FLAG_INIT;
    explicit TlsGuard(Clock::time_point deadline){
        while(busy.test_and_set(memory_order_acquire)){
            require(Clock::now()<deadline);
            usleep(50000);
        }
    }
    TlsGuard(const TlsGuard&)=delete;
    TlsGuard &operator=(const TlsGuard&)=delete;
    ~TlsGuard(){busy.clear(memory_order_release);}
};
int random_source(void *,unsigned char *data,size_t n){
    size_t done;
    return mbedtls_hardware_poll(nullptr,data,n,&done);
}
struct Connection {
    int fd=-1;
    Clock::time_point deadline;
    mbedtls_ssl_context ctx{};
    mbedtls_ssl_config cfg{};
    mbedtls_x509_crt ca{};
    explicit Connection(Clock::time_point end):deadline(end){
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
    bool timeout(int option){
        timeval tv{25,0};
        if(deadline!=Clock::time_point::max()){
            auto left=chrono::duration_cast<chrono::milliseconds>(deadline-Clock::now()).count();
            if(left<=0) return false; // A zero socket timeout would wait indefinitely.
            auto ms=min<int64_t>(left,8000);
            tv.tv_sec=ms/1000;
            tv.tv_usec=(ms%1000)*1000;
        }
        return setsockopt(fd,SOL_SOCKET,option,&tv,sizeof tv)==0;
    }
    static int put(void *bio,const unsigned char *data,size_t n){
        auto &c=*static_cast<Connection*>(bio);
        if(c.deadline!=Clock::time_point::max()&&!c.timeout(SO_SNDTIMEO)) return MBEDTLS_ERR_SSL_TIMEOUT;
        ssize_t count=send(c.fd,data,n,MSG_NOSIGNAL);
        return count>0?int(count):MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    }
    static int get(void *bio,unsigned char *data,size_t n){
        auto &c=*static_cast<Connection*>(bio);
        if(c.deadline!=Clock::time_point::max()&&!c.timeout(SO_RCVTIMEO)) return MBEDTLS_ERR_SSL_TIMEOUT;
        ssize_t count=recv(c.fd,data,n,0);
        return count>=0?int(count):MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    }
    void open(const string &host){
        addrinfo hints{},*info=nullptr;
        hints.ai_family=AF_INET;
        hints.ai_socktype=SOCK_STREAM;
        require(Clock::now()<deadline);
        require(getaddrinfo(host.c_str(),"443",&hints,&info)==0 && info,CS_NET_DNS);
        unique_ptr<addrinfo,decltype(&freeaddrinfo)> cleanup(info,freeaddrinfo);
        require(Clock::now()<deadline,CS_NET_DNS);
        bool zero=false,attempted=false;
        for(auto p=info;p;p=p->ai_next){
            if(!p->ai_addr || p->ai_family!=AF_INET || p->ai_addrlen<sizeof(sockaddr_in)) continue;
            // The PS5 SDK resolver can leave sin_len and padding uninitialized.
            sockaddr_in endpoint{};
#ifdef CLOUDSAVE_PS5
            endpoint.sin_len=sizeof endpoint;
#endif
            endpoint.sin_family=AF_INET;
            endpoint.sin_port=htons(443);
            endpoint.sin_addr=reinterpret_cast<const sockaddr_in*>(p->ai_addr)->sin_addr;
            // A resolver may report success with only 0.0.0.0. Never connect
            // to that address or switch away from the console's resolver.
            if(endpoint.sin_addr.s_addr==INADDR_ANY){zero=true;continue;}
            attempted=true;
            fd=socket(AF_INET,SOCK_STREAM,0);
            if(fd<0) continue;
            require(timeout(SO_RCVTIMEO)&&timeout(SO_SNDTIMEO),CS_NET_CONNECT);
            if(connect(fd,reinterpret_cast<const sockaddr*>(&endpoint),sizeof endpoint)==0) break;
            close(fd);
            fd=-1;
        }
        if(!attempted && zero)throw host.ends_with(".googleapis.com")?CS_NET_GOOGLE_ZERO:CS_NET_MS_ZERO;
        require(attempted,CS_NET_DNS);
        require(fd>=0 && Clock::now()<deadline,CS_NET_CONNECT);
        require(psa_crypto_init()==PSA_SUCCESS,CS_NET_TLS);
        // Unsupported roots can be skipped, but an empty trust store is fatal.
        require(mbedtls_x509_crt_parse(&ca,reinterpret_cast<const unsigned char*>(roots),sizeof roots)>=0 &&
            ca.raw.len>0,CS_NET_CERT);
        require(mbedtls_ssl_config_defaults(&cfg,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,
            MBEDTLS_SSL_PRESET_DEFAULT)==0,CS_NET_TLS);
        mbedtls_ssl_conf_authmode(&cfg,MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&cfg,&ca,nullptr);
        mbedtls_ssl_conf_rng(&cfg,random_source,nullptr);
        require(mbedtls_ssl_setup(&ctx,&cfg)==0,CS_NET_TLS);
        require(mbedtls_ssl_set_hostname(&ctx,host.c_str())==0,CS_NET_TLS);
        mbedtls_ssl_set_bio(&ctx,this,put,get,nullptr);
        int result=mbedtls_ssl_handshake(&ctx);
        uint32_t flags=mbedtls_ssl_get_verify_result(&ctx);
        // UINT32_MAX means that the handshake did not yield a verification result.
        if(flags && flags!=UINT32_MAX){
            constexpr uint32_t dates=MBEDTLS_X509_BADCERT_EXPIRED|MBEDTLS_X509_BADCERT_FUTURE|
                MBEDTLS_X509_BADCRL_EXPIRED|MBEDTLS_X509_BADCRL_FUTURE;
            throw (flags&dates)?CS_NET_CLOCK:CS_NET_CERT;
        }
        require(result!=MBEDTLS_ERR_X509_CERT_VERIFY_FAILED,CS_NET_CERT);
        require(result==0 && flags==0,CS_NET_TLS);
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
    if(reply && capacity) reply[0]=0;
    if(!method||!url||!reply||!capacity||(!body&&size)||(location&&!locationCapacity)) return CS_NET_IO;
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
        // Leave headroom before the web panel's 30 s timeout. File transfers
        // retain their original per-operation timeouts and response limit.
        const bool probe=api && verb=="GET" && extra.empty();
        auto deadline=oauth || probe?Clock::now()+chrono::seconds(22):Clock::time_point::max();
        TlsGuard lock(deadline);
        auto c=make_unique<Connection>(deadline);
        c->open(host);
        string head=verb+" "+uri.substr(slash)+" HTTP/1.1\r\nHost: "+host+
            "\r\nConnection: close\r\nUser-Agent: CloudSave/0.2-beta.6\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n"+extra;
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
    } catch(cs_network_error code) {reply[0]=0;return code;}
      catch(...) {reply[0]=0;return CS_NET_IO;}
}
