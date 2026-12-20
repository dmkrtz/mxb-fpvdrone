#pragma once
// Translations (docs/I18N.md). The English text in the code is the key; lang\<code>.json holds { "English text": "translation" },
// "{0}", "{1}" are placeholders. No Windows headers here: tools/i18n_test.cpp compiles this file on its own.
//
//   i18n::tr("Sound OFF")                     UTF-8 text for the F8 pages / messages (falls back to the English text)
//   i18n::tr("Imported: {0}", {detail})       with placeholders
//   i18n::tw(L"MOTORS OFF")                   the same as a wide string for the OSD / HUD (keys are ASCII)
//   TRK("text") / TWK(L"text")                mark a text in a static table: the scanner (tools/i18n.js) finds it, translate it where it is shown
//
// The language is the one MXB-UI tells ({"type":"lang","code":"de"}); until then (and for a language without a file) it is English.
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <initializer_list>
#include <cstring>
#include <cstdlib>
#include <cstdio>

#define TRK(s) s
#define TWK(s) s

#include <mutex>
namespace i18n {
// Model parsing in the relay worker also translates validation messages.
inline std::mutex& translationsMutex(){static std::mutex m;return m;}
struct State{std::string code;std::unordered_map<std::string,std::string> tab;unsigned gen=0;};
inline State& S(){static State s;return s;}
inline const std::string& code(){return S().code;}
inline unsigned generation(){return S().gen;}   // bumped whenever the language changes (the OSD builds its glyph atlas again)
inline size_t count(){return S().tab.size();}

// ---- UTF-8 <-> wchar_t (UTF-16 on Windows, UTF-32 elsewhere; no Windows API, so the offline test can use it) ----
inline void put8(std::string& o,unsigned c){
    if(c<0x80)o+=char(c);
    else if(c<0x800){o+=char(0xC0|(c>>6));o+=char(0x80|(c&63));}
    else if(c<0x10000){o+=char(0xE0|(c>>12));o+=char(0x80|((c>>6)&63));o+=char(0x80|(c&63));}
    else{o+=char(0xF0|(c>>18));o+=char(0x80|((c>>12)&63));o+=char(0x80|((c>>6)&63));o+=char(0x80|(c&63));}}
inline std::string narrow(const std::wstring& w){
    std::string o;o.reserve(w.size());
    for(size_t i=0;i<w.size();i++){unsigned c=(unsigned)w[i];
        if(sizeof(wchar_t)==2&&c>=0xD800&&c<0xDC00&&i+1<w.size()){unsigned d=(unsigned)w[i+1];if(d>=0xDC00&&d<0xE000){c=0x10000+((c-0xD800)<<10)+(d-0xDC00);i++;}}
        put8(o,c);}
    return o;}
inline std::wstring widen(const std::string& s){
    std::wstring o;o.reserve(s.size());
    for(size_t i=0;i<s.size();){unsigned char b=(unsigned char)s[i];unsigned c;int n;
        if(b<0x80){c=b;n=1;}else if((b>>5)==6){c=b&31;n=2;}else if((b>>4)==14){c=b&15;n=3;}else if((b>>3)==30){c=b&7;n=4;}else{c=0xFFFD;n=1;}
        if(i+n>s.size()){o+=wchar_t(0xFFFD);break;}
        for(int k=1;k<n;k++)c=(c<<6)|((unsigned char)s[i+k]&63);
        i+=n;
        if(sizeof(wchar_t)==2&&c>=0x10000){c-=0x10000;o+=wchar_t(0xD800+(c>>10));o+=wchar_t(0xDC00+(c&1023));}else o+=wchar_t(c);}
    return o;}

// ---- the language file: one flat JSON object of strings (everything else is ignored); false = not a usable file ----
inline bool parse(const std::string& t,std::unordered_map<std::string,std::string>& out){
    size_t i=0,n=t.size();
    auto ws=[&]{while(i<n&&(t[i]==' '||t[i]=='\t'||t[i]=='\r'||t[i]=='\n'))i++;};
    auto hex=[&](size_t p,unsigned& v){v=0;if(p+4>n)return false;for(int k=0;k<4;k++){char c=t[p+k];v<<=4;if(c>='0'&&c<='9')v|=c-'0';else if(c>='a'&&c<='f')v|=c-'a'+10;else if(c>='A'&&c<='F')v|=c-'A'+10;else return false;}return true;};
    auto str=[&](std::string& s)->bool{   // at the opening quote
        if(i>=n||t[i]!='"')return false;i++;s.clear();
        while(i<n){char c=t[i++];
            if(c=='"')return true;
            if(c!='\\'){s+=c;continue;}
            if(i>=n)return false;c=t[i++];
            switch(c){case 'n':s+='\n';break;case 't':s+='\t';break;case 'r':s+='\r';break;case 'b':s+='\b';break;case 'f':s+='\f';break;
                case '"':case '\\':case '/':s+=c;break;
                case 'u':{unsigned u;if(!hex(i,u))return false;i+=4;
                    if(u>=0xD800&&u<0xDC00&&i+6<=n&&t[i]=='\\'&&t[i+1]=='u'){unsigned d;if(hex(i+2,d)&&d>=0xDC00&&d<0xE000){u=0x10000+((u-0xD800)<<10)+(d-0xDC00);i+=6;}}
                    put8(s,u);break;}
                default:return false;}}
        return false;};
    ws();if(i>=n||t[i]!='{')return false;i++;
    for(;;){ws();if(i<n&&t[i]=='}')return true;
        std::string k,v;if(!str(k))return false;ws();if(i>=n||t[i]!=':')return false;i++;ws();
        if(i<n&&t[i]=='"'){if(!str(v))return false;if(!k.empty()&&!v.empty())out[k]=v;}
        else{int d=0;bool q=false;while(i<n){char c=t[i];if(q){if(c=='\\')i++;else if(c=='"')q=false;}else if(c=='"')q=true;else if(c=='{'||c=='[')d++;else if(c=='}'||c==']'){if(!d)break;d--;}else if(c==','&&!d)break;i++;}}   // a value that is no string: skipped
        ws();if(i<n&&t[i]==','){i++;continue;}
        if(i<n&&t[i]=='}')return true;
        return false;}}

// A language code is 2-8 lowercase letters (also used as a file name: nothing else gets through).
inline bool validCode(const std::string& c){if(c.size()<2||c.size()>8)return false;for(char ch:c)if(ch<'a'||ch>'z')return false;return true;}
// Sets the language from the text of lang\<code>.json (empty / unusable = English). Returns the number of texts.
inline size_t set(const std::string& code,const std::string& fileText){
    State& s=S();std::unordered_map<std::string,std::string> t;
    size_t b=fileText.compare(0,3,"\xEF\xBB\xBF")==0?3:0;
    if(!fileText.empty()&&!parse(b?fileText.substr(b):fileText,t))t.clear();
    std::lock_guard<std::mutex> guard(translationsMutex());
    s.tab.swap(t);s.code=s.tab.empty()?std::string():code;s.gen++;
    return s.tab.size();}
inline void clear(){set("","");}

// {0}, {1} ... replaced by the arguments (a brace that is no placeholder stays)
inline std::string subst(const std::string& s,std::initializer_list<std::string> a){
    if(!a.size()||s.find('{')==std::string::npos)return s;
    std::string o;o.reserve(s.size()+16);
    for(size_t i=0;i<s.size();i++){
        if(s[i]=='{'&&i+2<s.size()&&s[i+1]>='0'&&s[i+1]<='9'&&s[i+2]=='}'){size_t k=size_t(s[i+1]-'0');if(k<a.size()){o+=*(a.begin()+k);i+=2;continue;}}
        o+=s[i];}
    return o;}
inline const std::string* find(const std::string& en){auto& t=S().tab;if(t.empty())return nullptr;auto it=t.find(en);return it==t.end()?nullptr:&it->second;}
inline std::string tr(const std::string& en){std::lock_guard<std::mutex> guard(translationsMutex());auto p=find(en);return p?*p:en;}
inline std::string tr(const char* en){return tr(std::string(en));}
inline std::string tr(const std::string& en,std::initializer_list<std::string> a){return subst(tr(en),a);}
inline std::string tr(const char* en,std::initializer_list<std::string> a){return subst(tr(std::string(en)),a);}
// wide: the keys are ASCII English, the answer is the translation as a wide string
inline std::wstring tw(const wchar_t* en){
    if(S().tab.empty())return en;
    std::string k;for(const wchar_t* c=en;*c;c++)k+=char(*c<128?*c:'?');
    auto p=find(k);return p?widen(*p):std::wstring(en);}
inline std::wstring tw(const wchar_t* en,std::initializer_list<std::wstring> a){
    std::wstring s=tw(en);if(!a.size()||s.find(L'{')==std::wstring::npos)return s;
    std::wstring o;
    for(size_t i=0;i<s.size();i++){
        if(s[i]==L'{'&&i+2<s.size()&&s[i+1]>=L'0'&&s[i+1]<=L'9'&&s[i+2]==L'}'){size_t k=size_t(s[i+1]-L'0');if(k<a.size()){o+=*(a.begin()+k);i+=2;continue;}}
        o+=s[i];}
    return o;}

// Characters beyond ASCII (and the degree sign) that the current language needs in the OSD glyph atlas, sorted, without duplicates.
inline std::vector<wchar_t> extraChars(){
    std::vector<wchar_t> v;
    for(auto& kv:S().tab){std::wstring w=widen(kv.second);for(wchar_t c:w)if(c>126&&c!=0xB0&&(sizeof(wchar_t)>2||(c<0xD800||c>0xDFFF)))v.push_back(c);}
    std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());
    return v;}

// JSON text for MXB-UI's "lang" field: { "English": "translation" } of every text that has a lower-case letter in its key
// (the F8 pages; the all-capitals OSD texts are not shown in MXB-UI, so they do not need to be sent).
inline std::string jsonFor(){
    std::string o="{";bool first=true;
    auto esc=[&](const std::string& s){o+='"';for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=char(c);}else if(c<32){char b[8];snprintf(b,sizeof b,"\\u%04x",c);o+=b;}else o+=char(c);}o+='"';};
    std::vector<const std::pair<const std::string,std::string>*> v;
    for(auto& kv:S().tab){bool lc=false;for(char c:kv.first)if(c>='a'&&c<='z'){lc=true;break;}if(lc)v.push_back(&kv);}
    std::sort(v.begin(),v.end(),[](auto a,auto b){return a->first<b->first;});
    for(auto kv:v){if(!first)o+=',';first=false;esc(kv->first);o+=':';esc(kv->second);}
    return o+"}";}
}
