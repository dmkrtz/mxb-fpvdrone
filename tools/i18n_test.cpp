// Offline check of the translations: i18n.h (language files, placeholders, wide texts, glyph characters) and the REAL F8 description
// of tune.h (json()) - it must stay valid JSON in every state and language, and every text of it needs a translation in every
// lang\<code>.json.   sh tools/i18n_test.sh [repo folder]
// tune.h is compiled here with tools/i18n/winshim (a stand-in for the few Windows calls); nothing of the game is needed.
// Optional: --dump <file> writes all English F8 texts (what tools/i18n.js scan must also find in the source).
#include <windows.h>
#include <vector>
#include <set>
#include <map>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <functional>
#include <fstream>
#include <sstream>
namespace fs=std::filesystem;
namespace fx{static void note(const char*,...){}}
#include "../version.h"
#include "../mxbui_plugin_api.h"
#ifndef _WIN32
static const MXBUI_Api* MXBUI_Load(){return nullptr;}
#endif
#include "../tune.h"

static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
#define CHECKM(c,...) do{checks++;if(!(c)){bad++;printf("FAIL line %d: ",__LINE__);printf(__VA_ARGS__);printf("\n");}}while(0)

// ---- a strict JSON reader (what JSON.parse in MXB-UI accepts), small tree ----
struct J{char t=0;std::string s;std::vector<J> a;std::vector<std::pair<std::string,J>> o;   // t: o a s n b z
    const J* get(const char* k)const{for(auto& p:o)if(p.first==k)return &p.second;return nullptr;}};
struct Rd{const std::string& s;size_t i=0;bool bad=false;int depth=0;
    void ws(){while(i<s.size()&&(s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t'))i++;}
    bool eat(char c){ws();if(i<s.size()&&s[i]==c){i++;return true;}return false;}
    std::string str(){std::string r;if(!eat('"')){bad=true;return r;}
        while(i<s.size()&&s[i]!='"'){unsigned char c=(unsigned char)s[i++];
            if(c<32){bad=true;return r;}
            if(c=='\\'){if(i>=s.size()){bad=true;return r;}char e=s[i++];
                if(e=='u'){if(i+4>s.size()){bad=true;return r;}for(int k=0;k<4;k++)if(!isxdigit((unsigned char)s[i+k]))bad=true;i+=4;r+='?';}
                else if(e=='n')r+='\n';else if(e=='t')r+='\t';else if(strchr("\"\\/bfr",e))r+=e;else{bad=true;return r;}}
            else r+=char(c);}
        if(i>=s.size()){bad=true;return r;}i++;return r;}
    J val(){J v;ws();if(bad||i>=s.size()||++depth>40){bad=true;return v;}char c=s[i];
        if(c=='{'){v.t='o';i++;ws();if(eat('}')){depth--;return v;}
            for(;;){ws();std::string k=str();if(bad||!eat(':')){bad=true;break;}J x=val();if(bad)break;v.o.emplace_back(k,std::move(x));
                if(eat(','))continue;if(eat('}'))break;bad=true;break;}}
        else if(c=='['){v.t='a';i++;ws();if(eat(']')){depth--;return v;}
            for(;;){J x=val();if(bad)break;v.a.push_back(std::move(x));if(eat(','))continue;if(eat(']'))break;bad=true;break;}}
        else if(c=='"'){v.t='s';v.s=str();}
        else if(!strncmp(s.c_str()+i,"true",4)){v.t='b';i+=4;}
        else if(!strncmp(s.c_str()+i,"false",5)){v.t='b';i+=5;}
        else if(!strncmp(s.c_str()+i,"null",4)){v.t='z';i+=4;}
        else{char* e=nullptr;strtod(s.c_str()+i,&e);if(e==s.c_str()+i)bad=true;else{v.t='n';i=e-s.c_str();}}
        depth--;return v;}
};
// ---- texts of an F8 description: label, text (not of number items: that is the formatted value), tooltip, group, status, options, profile list, action labels ----
static void walk(const J& v,std::set<std::string>& out){
    if(v.t=='a'){for(auto& x:v.a)walk(x,out);return;}
    if(v.t!='o')return;
    const J* ty=v.get("type");bool num=ty&&ty->t=='s'&&ty->s=="number";
    for(auto& kv:v.o){
        const std::string& k=kv.first;const J& x=kv.second;
        if((k=="label"||k=="tooltip"||k=="group"||k=="status"||(k=="text"&&!num))&&x.t=='s'){if(!x.s.empty())out.insert(x.s);}
        else if((k=="options"||k=="list")&&x.t=='a'){for(auto& e:x.a)if(e.t=='s'&&!e.s.empty())out.insert(e.s);}
        else if(x.t=='a'||x.t=='o')walk(x,out);}
}
static bool collect(std::set<std::string>& out,std::string* raw=nullptr){
    std::string j=tune::json();if(raw)*raw=j;
    Rd r{j};J root=r.val();r.ws();
    if(r.bad||root.t!='o'||r.i!=j.size()){static int shown;if(shown++<2)printf("  invalid JSON at %zu: ...%.60s\n",r.i,j.c_str()+(r.i>30?r.i-30:0));return false;}
    walk(root,out);return true;
}
static const char* kModel="{\"fmt\":\"mxbfpv1\",\"name\":\"Test\",\"props\":{\"R\":63,\"y\":25,\"hubs\":[[10,10,1]],\"color\":[0.1,0.1,0.1]},\"parts\":[{\"s\":\"box\",\"c\":[1,0,0],\"a\":[0,0,0,1,1,1]}]}";

// every combination of the settings that changes the description
static void forEachState(const std::function<void()>& f){
    for(int pilot=0;pilot<=5;pilot++)for(int fm=0;fm<tune::NMODES;fm++)for(int lay=0;lay<2;lay++)for(int thr=0;thr<3;thr++)
    for(int sch=0;sch<2;sch++)for(int pre=0;pre<4;pre++){
        tune::pilot=pilot;tune::fmode=fm;tune::layout=lay;tune::thrIn=thr;tune::preset=pre;tune::setP("ctrl_scheme",float(sch));
        tune::setP("follow_style",float(pre&1));tune::setP("cc_manual",float(thr));tune::setP("cc_auto",float(2-thr));f();}
}

int main(int argc,char** argv){
    fs::path repo=".";std::string dumpTo;
    for(int i=1;i<argc;i++){if(!strcmp(argv[i],"--dump")&&i+1<argc)dumpTo=argv[++i];else repo=argv[i];}
    if(!fs::exists(repo/"lang")&&fs::exists(repo/".."/"lang"))repo=repo/"..";
    tune::file=repo/"fpvdrone_settings8.ini";

    // ---- i18n.h ----
    {using namespace i18n;
     CHECK(tr("Hello")=="Hello"&&tw(L"Hello")==L"Hello"&&code().empty());
     CHECK(set("de","{\"Hello\":\"Hallo\",\"Value: {0} of {1}\":\"Wert: {0} von {1}\",\"MOTORS OFF\":\"MOTOREN AUS\",\"Quote\":\"a \\\"b\\\" \\u00e4\\u00df \\ud83d\\ude00\",\"num\":5,\"arr\":[1,{\"x\":\"y\"}],\"Empty\":\"\"}")==4);
     CHECK(code()=="de"&&tr("Hello")=="Hallo"&&tr("Nope")=="Nope"&&tr("Empty")=="Empty");
     CHECK(tr("Value: {0} of {1}",{"3","7"})=="Wert: 3 von 7");
     CHECK(tr("Value: {0} of {1}",{"3"})=="Wert: 3 von {1}");   // a missing argument keeps its placeholder
     CHECK(tr("Unknown {0}",{"x"})=="Unknown x");
     CHECK(tw(L"MOTORS OFF")==L"MOTOREN AUS");
     CHECK(tw(L"Value: {0} of {1}",{L"3",L"7"})==L"Wert: 3 von 7");
     CHECK(tr("Quote")==std::string("a \"b\" \xC3\xA4\xC3\x9F \xF0\x9F\x98\x80"));
     {auto e=extraChars();CHECK(e.size()>=2&&std::is_sorted(e.begin(),e.end()));CHECK(std::find(e.begin(),e.end(),wchar_t(0xE4))!=e.end());}
     {std::string js=jsonFor();CHECK(js.find("\"Hello\":\"Hallo\"")!=std::string::npos&&js.find("MOTORS")==std::string::npos);   // all-capitals keys are OSD only
      std::unordered_map<std::string,std::string> back;CHECK(parse(js,back)&&back.size()==3&&back["Hello"]=="Hallo");}
     CHECK(set("de","{\"broken\":")==0&&code().empty()&&tr("Hello")=="Hello");   // an unusable file = English
     CHECK(set("fr","\xEF\xBB\xBF{\"Hello\":\"Bonjour\"}")==1&&tr("Hello")=="Bonjour");   // a BOM is fine
     CHECK(set("en","")==0&&tr("Hello")=="Hello");
     CHECK(validCode("de")&&validCode("pt")&&!validCode("")&&!validCode("D")&&!validCode("../x")&&!validCode("de.json")&&!validCode("abcdefghi"));
     std::wstring w=L"\u0414\u0430 \u00fc \u00b0";CHECK(widen(narrow(w))==w);
     CHECK(widen("\xF0\x9F\x98\x80").size()==(sizeof(wchar_t)==2?2u:1u));
     clear();}

    // ---- the real description, English ----
    tune::apply(1);
    std::set<std::string> all;int states=0;bool ok=true;
    rtmodel::clear();
    for(int withModel=0;withModel<2;withModel++){
        if(withModel){rtmodel::set(kModel);}else rtmodel::clear();
        for(int page=0;page<2;page++){tune::ioPage=page?"acro":"";tune::ioMsg=page?"Imported: 3 values loaded.":"";
            tune::onlineMsg=page?"Online.":"Off.";
            forEachState([&]{states++;if(!collect(all))ok=false;});}}
    CHECKM(ok,"the F8 description is not valid JSON in some state");
    printf("F8 description: %d states, %zu different texts\n",states,all.size());
    tune::setP("cc_manual",0);tune::setP("cc_auto",2);tune::pilot=5;rtmodel::clear();
    if(!dumpTo.empty()){std::ofstream f(dumpTo,std::ios::binary);for(auto& s:all)f<<s<<"\n";}

    // ---- every language file ----
    const char* langs[]={"de","es","fi","fr","it","pt","ru"};
    std::set<std::string> numberLike;   // texts that need no translation: only digits, units, symbols
    auto neutral=[&](const std::string& s){bool letter=false;for(unsigned char c:s)if((c>='A'&&c<='Z')||(c>='a'&&c<='z'))letter=true;return !letter;};
    // texts that are built in code from a translated key plus a value ("Preset: {0}" etc.): the whole text is not a key
    auto dynamic=[&](const std::string& s){for(const char* p:{"Preset: ","Status: ","Imported: ","Not imported: ","Active: "})if(!s.compare(0,strlen(p),p))return true;return false;};
    // every static F8 text must be in the catalog (the list tools/i18n.js scan keeps and the language files are checked against)
    {std::unordered_map<std::string,std::string> cat;std::ifstream cf((repo/"tools"/"i18n"/"catalog.json").string(),std::ios::binary);std::stringstream ss;ss<<cf.rdbuf();
     CHECKM(i18n::parse(ss.str(),cat)&&cat.size()>300,"tools/i18n/catalog.json not readable");
     int miss=0;for(auto& s:all){if(neutral(s)||dynamic(s))continue;if(!cat.count(s)){if(miss++<8)printf("  not in the catalog: \"%.70s\"\n",s.c_str());}}
     CHECKM(miss==0,"%d F8 texts are not in the catalog (run node tools/i18n.js scan)",miss);}
    for(auto code:langs){
        fs::path f=repo/"lang"/(std::string(code)+".json");
        CHECKM(fs::exists(f),"missing %s",f.string().c_str());
        if(!fs::exists(f))continue;
        tune::setLanguage(code,false);
        CHECKM(i18n::code()==code&&i18n::count()>100,"%s did not load (%zu texts)",code,i18n::count());
        int missing=0;
        for(auto& s:all){if(neutral(s)||dynamic(s))continue;if(!i18n::find(s)){if(missing++<8)printf("  %s: no translation for \"%.70s\"\n",code,s.c_str());}}
        CHECKM(missing==0,"%s: %d F8 texts without translation",code,missing);
        // the description in this language: still valid JSON, carries our texts once for MXB-UI, not twice
        tune::langSentGen=0;std::string raw;std::set<std::string> dummy;CHECK(collect(dummy,&raw));
        size_t a=raw.find("\"lang\":{\""),b=raw.find("\"lang\":{\"",a==std::string::npos?0:a+1);
        CHECKM(a!=std::string::npos&&b==std::string::npos,"%s: lang block %s",code,a==std::string::npos?"missing":"twice");
        if(a!=std::string::npos){std::string next;CHECK(collect(dummy,&next)&&next.find("\"lang\":{")==std::string::npos);}   // sent once
        // states with messages in this language
        {tune::ioPage="acro";tune::ioMsg="x";tune::onlineMsg="Off.";CHECK(collect(dummy));
         tune::onlineMsg="The relay closed the connection ({0}).\x1f""x";CHECK(collect(dummy));
         rtmodel::set(kModel);CHECK(collect(dummy));rtmodel::clear();}
        // OSD glyph atlas: how many extra characters
        auto ex=i18n::extraChars();CHECKM(97+ex.size()<=224,"%s: %zu extra characters (atlas holds 224 slots)",code,ex.size());
        printf("%s: %zu texts, %zu extra OSD characters\n",code,i18n::count(),ex.size());
    }
    i18n::clear();
    tune::ioPage="";tune::ioMsg="";tune::onlineMsg="Off.";
    // a missing file / an invalid code: English, no crash
    tune::setLanguage("xx",false);CHECK(i18n::code().empty());
    tune::setLanguage("../etc",false);CHECK(i18n::code().empty());
    {std::set<std::string> d;CHECK(collect(d));bool sub=true;for(auto& x:d)if(!all.count(x)&&!dynamic(x)){sub=false;printf("  new in English again: \"%.80s\"\n",x.c_str());};CHECKM(sub,"English again: texts that were not there before");}

    {   // "Reset this page to default": each page puts its own values back and leaves the other pages alone
     auto gv=[](const char* id){return tune::g(id);};
     tune::setP("mb_on",1);tune::setP("dist",2);tune::setP("dz_l",30);tune::setP("sound_vol",0);tune::soundVol=.9f;tune::soundOn=false;tune::dFrame=5;tune::setP("pan_limit",80);
     tune::resetPage("cam");CHECK(gv("mb_on")==0&&gv("pan_limit")==45&&gv("dist")==2&&gv("dz_l")==30);
     tune::resetPage("ctl");CHECK(gv("dz_l")==100||gv("dz_l")<30);
     tune::resetPage("hud");CHECK(tune::soundOn&&std::fabs(tune::soundVol-.35f)<1e-4f&&tune::dFrame==5);
     tune::resetPage("design");CHECK(tune::dFrame==0);
     tune::resetPage("follow");CHECK(gv("dist")!=2&&gv("dz_l")<30+1e6);
     CHECK(tune::resetPageKnown("acro")&&!tune::resetPageKnown("share")&&!tune::resetPageKnown("sound"));
    }
    printf("%d checks, %d failed\n",checks,bad);
    if(bad)return 1;printf("i18n test ok\n");return 0;
}
