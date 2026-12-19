#pragma once
// Settings file handling (1.4 alpha.2): tolerant parsing, versioned migration, unknown keys kept, backup, atomic write.
// Pure C++17, no Windows: tools/cfg_test.cpp runs it natively. tune.h applies the lines to its parameters.
#include <string>
#include <algorithm>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <system_error>
namespace cfg {
static constexpr int VERSION=4;            // 1 (no cfg_ver) = plugin 1.3.x and older, 2 = alpha.2 to alpha.4, 3 = alpha.5a to 5c, 4 = alpha.5e and later
struct Line{std::string key,val,raw;};
struct Doc{std::vector<Line> lines;};
// Every line "key=value"; blank lines, comments and lines without '=' are ignored, the rest is kept in file order
// (a later line wins when the keys repeat, as before). Bytes after the first NUL and CR characters are dropped.
inline Doc parse(const std::string& text){
    Doc d;size_t i=0,n=text.size();
    while(i<n){
        size_t e=text.find('\n',i);if(e==std::string::npos)e=n;
        std::string l=text.substr(i,e-i);i=e+1;
        l.erase(std::remove(l.begin(),l.end(),'\r'),l.end());
        size_t z=l.find('\0');if(z!=std::string::npos)l.resize(z);
        if(l.empty()||l[0]=='#'||l[0]==';')continue;
        size_t q=l.find('=');if(q==std::string::npos||q==0||q>63)continue;
        Line x;x.key=l.substr(0,q);x.val=l.substr(q+1);x.raw=l;d.lines.push_back(std::move(x));
    }
    return d;
}
inline const Line* find(const Doc& d,const char* key){const Line* r=nullptr;for(auto& l:d.lines)if(l.key==key)r=&l;return r;}   // the last one wins
inline bool number(const std::string& v,float& out){   // same reading as 1.3.2 (sscanf %f: a numeric prefix), but never inf / nan
    float f;if(sscanf(v.c_str(),"%f",&f)!=1||!std::isfinite(f))return false;out=f;return true;}
// Version of the file: cfg_ver, 0 when absent or unreadable (a file of plugin 1.3.x and older).
inline int version(const Doc& d){auto l=find(d,"cfg_ver");float f;if(!l||!number(l->val,f)||f<0||f>1000)return 0;return int(f);}
inline void set(Doc& d,const char* key,const std::string& val){
    for(auto& l:d.lines)if(l.key==key){l.val=val;l.raw=std::string(key)+"="+val;return;}
    Line x;x.key=key;x.val=val;x.raw=std::string(key)+"="+val;d.lines.push_back(std::move(x));}
// New keys of 1.4 with their defaults (concept section 5.3 / 14). None of them changes anything yet: they are read by later milestones.
struct Def{const char* key;const char* val;};
static const Def NEW_KEYS[]={{"body_heading","0"},{"cc_auto","2"},{"return_manual","0"},{"return_auto","1"},{"return_delay","1"},{"return_speed","60"},
    {"pan_speed","90"},{"tilt_speed","90"},{"horizon_lock","1"},{"action_gimbal","0"},{"key_menu","0"}};
// Horizon stabilization (alpha.4): the suggested percentages are for a NEW profile only. A settings file that exists but has no such key
// (every file written before alpha.4, also the inactive `horizon_lock=1` of alpha.2 / alpha.3) keeps the look it had: 0 %.
inline float horizonDefault(bool fileExisted,bool hasKey,float freshDefault){return(fileExisted&&!hasKey)?0.f:freshDefault;}
// alpha.5 (cfg_ver 3): control scheme, manual Target Lock options, Follow style. Added only where missing: an explicit choice of the player stays.
//   ctrl_scheme 0 Modern (default) / 1 Classic; tl_track_manual 1 = Horizontal Only (default for manual Target Lock) / 0 Full Tracking;
//   tl_track_auto 0 = Full Tracking (Follow / Watch default) / 1 Horizontal Only; tl_move 0 Subject Relative / 1 alpha.4 reference;
//   follow_style 0 Consistent / 1 Dynamic.
static const Def NEW_KEYS_3[]={{"ctrl_scheme","0"},{"tl_track_manual","1"},{"tl_track_auto","0"},{"tl_move","0"},{"follow_style","0"}};
// alpha.5e (cfg_ver 4): altitude control (alt_ctrl 0 Stable / 1 Terrain Follow / 2 Dynamic). A file that chose the Dynamic follow style keeps the
// height behaviour it had (Dynamic); every other file gets Terrain Follow, a constant height at every speed. Added only where missing.
inline const char* altCtrlFor(const Doc& d){auto f=find(d,"follow_style");float v=0;return(f&&number(f->val,v)&&v>.5f)?"2":"1";}
struct Result{int from=0;bool migrated=false;bool fresh=false;bool future=false;};
// Brings a parsed settings file to VERSION. Repeatable: a file that is already at VERSION is not touched. Only adds keys that are
// missing (a value the file has stays); cc_manual is derived from the 1.3.2 cinema switch (on = Free Look, off = Fixed). `fresh`: the
// file did not exist / had no lines, nothing to migrate.
inline Result migrate(Doc& d,bool existed){
    Result r;r.from=version(d);
    if(!existed||d.lines.empty()){r.fresh=true;return r;}
    if(r.from>VERSION){r.future=true;return r;}   // written by a NEWER plugin: read what we know, never write it back in an older format
    if(r.from>=VERSION)return r;
    if(r.from<2){
        float cin=0;if(auto l=find(d,"cinema"))number(l->val,cin);
        if(!find(d,"cc_manual"))set(d,"cc_manual",cin>.5f?"1":"0");
        for(auto& k:NEW_KEYS)if(!find(d,k.key))set(d,k.key,k.val);
    }
    for(auto& k:NEW_KEYS_3)if(!find(d,k.key))set(d,k.key,k.val);
    if(!find(d,"alt_ctrl"))set(d,"alt_ctrl",altCtrlFor(d));
    set(d,"cfg_ver",std::to_string(VERSION));
    r.migrated=true;return r;
}
// Lines whose key the plugin does not know (a newer version wrote them): kept and written back, so a downgrade-upgrade
// round trip loses nothing. At most 200 lines; a repeated key keeps its last value.
template<class Known>inline std::vector<std::string> unknown(const Doc& d,Known known){
    std::vector<Line> keep;
    for(auto& l:d.lines){if(known(l.key.c_str())||l.key=="cfg_ver")continue;
        bool dup=false;for(auto& k:keep)if(k.key==l.key){k=l;dup=true;break;}if(!dup&&keep.size()<200&&l.raw.size()<=120)keep.push_back(l);}
    std::vector<std::string> out;for(auto& k:keep)out.push_back(k.raw);return out;}
// Reading the file: the five outcomes are different (a missing file is a new user; the others must never lead to a rewrite with defaults).
enum class ReadStatus{Ok,Missing,OpenFailed,ReadFailed,TooLarge};
inline ReadStatus readFile(const std::filesystem::path& p,std::string& out,size_t cap=(1u<<20)){
    out.clear();std::error_code ec;
    bool ex=std::filesystem::exists(p,ec);if(ec)return ReadStatus::OpenFailed;
    if(!ex)return ReadStatus::Missing;
    if(!std::filesystem::is_regular_file(p,ec)||ec)return ReadStatus::OpenFailed;
    auto size=std::filesystem::file_size(p,ec);if(ec)return ReadStatus::OpenFailed;
    if(size>cap)return ReadStatus::TooLarge;
    FILE* f=
#ifdef _WIN32
        _wfopen(p.c_str(),L"rb")
#else
        fopen(p.c_str(),"rb")
#endif
        ;if(!f)return ReadStatus::OpenFailed;
    char b[4096];size_t n;while((n=fread(b,1,sizeof b,f))>0)out.append(b,n);
    bool bad=ferror(f)!=0;fclose(f);
    if(bad||out.size()!=size_t(size)){out.clear();return ReadStatus::ReadFailed;}   // (a partial read is no file)
    return ReadStatus::Ok;
}
// Copy of the file before the first write of a new format: never overwrites an existing backup. Returns true when a backup exists afterwards.
inline bool backupOnce(const std::filesystem::path& src,const char* suffix){
    std::error_code ec;auto dst=src;dst+=suffix;
    if(std::filesystem::is_regular_file(dst,ec))return true;   // (a folder with that name is no backup)
    std::filesystem::copy_file(src,dst,std::filesystem::copy_options::none,ec);
    return !ec&&std::filesystem::is_regular_file(dst,ec);
}
// Write to a temporary file in the same folder, then replace: a crash or a full disk never leaves a half file.
inline bool writeAtomic(const std::filesystem::path& dst,const std::string& text){
    std::error_code ec;auto tmp=dst;tmp+=".tmp";
    {FILE* f=
#ifdef _WIN32
        _wfopen(tmp.c_str(),L"wb")
#else
        fopen(tmp.c_str(),"wb")
#endif
        ;if(!f)return false;bool ok=fwrite(text.data(),1,text.size(),f)==text.size();ok=(fclose(f)==0)&&ok;if(!ok){std::filesystem::remove(tmp,ec);return false;}}
    std::filesystem::rename(tmp,dst,ec);
    if(ec){std::filesystem::remove(tmp,ec);return false;}
    return true;
}
}
