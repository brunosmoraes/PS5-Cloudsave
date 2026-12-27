#pragma once
#include "miniz.h"
#include "picosha2.h"
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <stdexcept>
#include <algorithm>
#include <cctype>
namespace cs {
using namespace std;
namespace fs = std::filesystem;
inline bool titleId(const string &s) {
    return s.size()==9 && s.substr(0,4).find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ")==string::npos &&
        s.find_first_not_of("0123456789",4)==string::npos;
}
inline bool userId(const string &s) {
    return !s.empty() && s.size()<=8 && s.find_first_not_of("abcdef0123456789ABCDEF")==string::npos;
}
inline bool filenameOK(const string &s) {
    return !s.empty() && s.size()<=255 && s!="." && s!=".." &&
        s.find_first_of("\\/:")==string::npos && none_of(s.begin(),s.end(),[](unsigned char c){return c<32;});
}
inline void check(bool value, int line=__builtin_LINE()) { if (!value) throw runtime_error("Archive or storage check failed at line "+to_string(line)); }
struct Reader {
    mz_zip_archive z{};
    explicit Reader(const string &src) { check(mz_zip_reader_init_file(&z,src.c_str(),0)); }
    ~Reader() { mz_zip_reader_end(&z); }
};
struct Writer {
    mz_zip_archive z{};
    explicit Writer(const string &out, bool large=false) { check(mz_zip_writer_init_file_v2(&z,out.c_str(),0,large?MZ_ZIP_FLAG_WRITE_ZIP64:0)); }
    ~Writer(){ if(z.m_pState) mz_zip_writer_end(&z); }
};
inline size_t feed(void *h,mz_uint64,const void *p,size_t n){
    auto start=static_cast<const unsigned char*>(p);
    static_cast<picosha2::hash256_one_by_one*>(h)->process(start,start+n);
    return n;
}
// Never extract entries to paths supplied by the archive. Hash the uncompressed
// content and canonical names so a timestamp change does not cause an upload.
inline string isolate(const string &src,const string &uid,const string &title,const string &out) {
    check(userId(uid) && titleId(title));
    Reader r(src);
    auto count=mz_zip_reader_get_num_files(&r.z);
    check(count>0 && count<50000);
    map<string,unsigned> entries;
    set<string> keys,images;
    uint64_t total=0;
    for(unsigned i=0;i<count;i++){
        mz_zip_archive_file_stat f{};
        check(mz_zip_reader_file_stat(&r.z,i,&f));
        string name=f.m_filename;
        check(mz_zip_reader_get_filename(&r.z,i,nullptr,0)==name.size()+1);
        auto slash=name.find('/');
        check(slash!=string::npos && userId(name.substr(0,slash)));
        if(name.substr(0,slash)!=uid) { check(!out.empty()); continue; }
        const string p4=uid+"/savedata/"+title+"/",p5=uid+"/savedata_prospero/"+title+"/";
        bool old=name.starts_with(p4);
        check(old || name.starts_with(p5));
        string file=name.substr(old?p4.size():p5.size());
        check(filenameOK(file) && !f.m_is_directory && !f.m_is_encrypted && f.m_uncomp_size>0);
        check(f.m_uncomp_size<=16ULL*1024*1024*1024-total);
        total+=f.m_uncomp_size;
        check(entries.emplace(name,i).second);
        if(old){
            if(file.ends_with(".bin")) keys.insert(file.substr(0,file.size()-4));
            else { check(file.starts_with("sdimg_") && file.size()>6); images.insert(file); }
        }
    }
    if(entries.empty()) return {};
    for(auto &img:images) check(keys.count(img) || keys.count(img.substr(6)));
    for(auto &key:keys) check(images.count(key) || images.count("sdimg_"+key));
    picosha2::hash256_one_by_one hash;
    for(auto &[name,i]:entries){
        mz_zip_archive_file_stat f{};
        check(mz_zip_reader_file_stat(&r.z,i,&f));
        string label=name+'\0'+to_string(f.m_uncomp_size)+'\0';
        hash.process(label.begin(),label.end());
        check(mz_zip_reader_extract_to_callback(&r.z,i,feed,&hash,0));
    }
    hash.finish();
    if(out.empty()) return picosha2::get_hash_hex_string(hash);
    Writer w(out,mz_zip_is_zip64(&r.z));
    for(auto &[name,i]:entries) check(mz_zip_writer_add_from_zip_reader(&w.z,&r.z,i));
    check(mz_zip_writer_finalize_archive(&w.z));
    check(mz_zip_writer_end(&w.z));
    Reader verify(out);
    check(mz_zip_reader_get_num_files(&verify.z)==entries.size());
    check(mz_zip_validate_archive(&verify.z,0));
    return picosha2::get_hash_hex_string(hash);
}
}
