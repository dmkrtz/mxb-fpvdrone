// Offline check of the F8 description (tune::json) that MXB-UI parses with JSON.parse: every page, every control scheme and
// setting combination must be strictly valid JSON (no double comma, no trailing comma) and well formed as a plugin description.
// Windows names come from tools/stubs (no game, no Windows).   sh tools/json_test.sh
#ifdef _WIN32
#include <windows.h>
#include <vector>
#include <algorithm>
#include <cmath>
#include <string>
#endif
#include <filesystem>
namespace fs=std::filesystem;
namespace fx{static void note(const char*,...){}}
#include "../version.h"
#include "../tune.h"
#include <set>
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)

// strict JSON (RFC 8259) value parser; err holds the first problem with its position
struct J{
    enum T{Null,Bool,Num,Str,Arr,Obj}t=Null;double n=0;bool b=false;std::string s;std::vector<J> a;std::vector<std::pair<std::string,J>> o;
    const J* get(const char* k)const{for(auto&e:o)if(e.first==k)return &e.second;return nullptr;}
};
struct P{
    const std::string& s;size_t i=0;std::string err;
    P(const std::string& x):s(x){}
    bool fail(const char* m){if(err.empty()){char b[160];snprintf(b,sizeof b,"%s at %zu near '%s'",m,i,s.substr(i>20?i-20:0,40).c_str());err=b;}return false;}
    void ws(){while(i<s.size()&&(s[i]==' '||s[i]=='\t'||s[i]=='\n'||s[i]=='\r'))i++;}
    bool lit(const char* w){size_t n=strlen(w);if(s.compare(i,n,w)==0){i+=n;return true;}return fail("bad literal");}
    bool str(std::string& out){
        if(i>=s.size()||s[i]!='"')return fail("string expected");i++;
        while(i<s.size()&&s[i]!='"'){unsigned char c=s[i];
            if(c<32)return fail("control character in string");
            if(c=='\\'){i++;if(i>=s.size())return fail("bad escape");char e=s[i];
                if(e=='u'){for(int k=1;k<=4;k++)if(i+k>=s.size()||!isxdigit((unsigned char)s[i+k]))return fail("bad \\u");i+=4;out+='?';}
                else if(strchr("\"\\/bfnrt",e)){out+=e;}else return fail("bad escape");}
            else out+=(char)c;
            i++;}
        if(i>=s.size())return fail("unterminated string");i++;return true;}
    bool val(J& v,int d=0){
        if(d>64)return fail("too deep");ws();if(i>=s.size())return fail("value expected");char c=s[i];
        if(c=='{'){v.t=J::Obj;i++;ws();if(i<s.size()&&s[i]=='}'){i++;return true;}
            for(;;){ws();std::string k;if(!str(k))return false;ws();if(i>=s.size()||s[i]!=':')return fail("':' expected");i++;J x;if(!val(x,d+1))return false;v.o.push_back({k,x});ws();
                if(i<s.size()&&s[i]==','){i++;continue;}if(i<s.size()&&s[i]=='}'){i++;return true;}return fail("',' or '}' expected");}}
        if(c=='['){v.t=J::Arr;i++;ws();if(i<s.size()&&s[i]==']'){i++;return true;}
            for(;;){J x;if(!val(x,d+1))return false;v.a.push_back(x);ws();
                if(i<s.size()&&s[i]==','){i++;continue;}if(i<s.size()&&s[i]==']'){i++;return true;}return fail("',' or ']' expected");}}
        if(c=='"'){v.t=J::Str;return str(v.s);}
        if(c=='t'){v.t=J::Bool;v.b=true;return lit("true");}if(c=='f'){v.t=J::Bool;return lit("false");}if(c=='n')return lit("null");
        if(c=='-'||isdigit((unsigned char)c)){size_t st=i;if(s[i]=='-')i++;if(i>=s.size()||!isdigit((unsigned char)s[i]))return fail("digit expected");
            if(s[i]=='0')i++;else while(i<s.size()&&isdigit((unsigned char)s[i]))i++;
            if(i<s.size()&&s[i]=='.'){i++;if(i>=s.size()||!isdigit((unsigned char)s[i]))return fail("digit after '.'");while(i<s.size()&&isdigit((unsigned char)s[i]))i++;}
            if(i<s.size()&&(s[i]=='e'||s[i]=='E')){i++;if(i<s.size()&&(s[i]=='+'||s[i]=='-'))i++;if(i>=s.size()||!isdigit((unsigned char)s[i]))return fail("exponent digit");while(i<s.size()&&isdigit((unsigned char)s[i]))i++;}
            v.t=J::Num;v.n=atof(s.substr(st,i-st).c_str());return true;}
        return fail("unexpected character");}
    bool doc(J& v){if(!val(v))return false;ws();if(i!=s.size())return fail("data after the value");return true;}
};

static int shape(const std::string& text,const char* what,int* itemCount=nullptr){
    P p(text);J d;if(!p.doc(d)){printf("FAIL %s: %s\n",what,p.err.c_str());bad++;checks++;return 0;}checks++;
    CHECK(d.t==J::Obj);auto pages=d.get("pages");CHECK(pages&&pages->t==J::Arr&&pages->a.size()>=7);if(!pages)return 0;
    std::set<std::string> pageIds;int n=0;
    for(auto& pg:pages->a){auto id=pg.get("id"),lb=pg.get("label"),it=pg.get("items");
        CHECK(id&&id->t==J::Str&&!id->s.empty());CHECK(lb&&lb->t==J::Str&&!lb->s.empty());CHECK(it&&it->t==J::Arr&&!it->a.empty());
        if(id)CHECK(pageIds.insert(id->s).second);if(!it)continue;
        std::set<std::string> ids;
        for(auto& x:it->a){n++;auto ty=x.get("type");CHECK(x.t==J::Obj&&ty&&ty->t==J::Str);if(!ty)continue;const std::string& t=ty->s;
            CHECK(t=="note"||t=="heading"||t=="button"||t=="toggle"||t=="choice"||t=="number");
            if(t=="note"){auto tx=x.get("text");CHECK(tx&&tx->t==J::Str);}
            if(t=="heading"||t=="button"){auto l=x.get("label");CHECK(l&&l->t==J::Str);}
            if(t!="note"&&t!="heading"){auto ii=x.get("id");CHECK(ii&&ii->t==J::Str&&!ii->s.empty());if(ii&&t!="button")CHECK(ids.insert(ii->s).second||id->s=="cam");}
            if(t=="toggle"){auto v=x.get("value");CHECK(v&&v->t==J::Bool);}
            if(t=="choice"){auto v=x.get("value"),o=x.get("options");CHECK(v&&v->t==J::Num&&o&&o->t==J::Arr&&!o->a.empty());
                if(v&&o)CHECK(v->n>=0&&v->n<o->a.size());if(o)for(auto&e:o->a)CHECK(e.t==J::Str);}
            if(t=="number"){auto v=x.get("value"),mn=x.get("min"),mx=x.get("max");CHECK(v&&mn&&mx&&v->t==J::Num);if(v&&mn&&mx)CHECK(v->n>=mn->n-1e-6&&v->n<=mx->n+1e-6);}
        }}
    if(itemCount)*itemCount=n;return n;}

int main(){
    // the description the plugin publishes at start (defaults)
    int n0=0;shape(tune::json(),"defaults",&n0);CHECK(n0>40);
    // regression of alpha.5c: the page "Free flight" once had ",," in front of the camera control choice
    {std::string s=tune::json();CHECK(s.find(",,")==std::string::npos);CHECK(s.find(",]")==std::string::npos);CHECK(s.find("[,")==std::string::npos);}
    // all control schemes and the settings that change which items a page shows
    const char* pages[]={"","follow","jumps","look","free","acro","design","cam"};
    long cases=0;
    for(int scheme=0;scheme<2;scheme++)for(int lay=0;lay<2;lay++)for(int thr=0;thr<3;thr++)for(int pre=0;pre<4;pre++)
    for(int ccm=0;ccm<3;ccm++)for(int fst=0;fst<2;fst++)for(int bh=0;bh<2;bh++)for(int tl=0;tl<2;tl++)for(int bits=0;bits<16;bits++){
        tune::setP("ctrl_scheme",(float)scheme);tune::layout=lay;tune::thrIn=thr;tune::preset=pre;
        tune::setP("cc_manual",(float)ccm);tune::setP("cc_auto",(float)((ccm+1)%3));tune::setP("follow_style",(float)fst);tune::setP("body_heading",(float)bh);
        tune::setP("tl_track_manual",(float)tl);tune::setP("tl_track_auto",(float)(1-tl));tune::setP("tl_move",(float)tl);
        tune::invPitch=bits&1;tune::osdOn=bits&2;tune::altHold=bits&4;tune::airMode=bits&8;tune::turtle=!(bits&1);
        tune::setP("action_gimbal",(float)(bits&2?1:0));
        const char* pg=pages[(cases)%8];tune::ioPage=pg;if(cases%3)tune::setMsg("Exported \"x\" \\ ok\n\t"); else tune::ioMsg.clear();   // status line of the share block on one page
        shape(tune::json(),"combination");cases++;}
    // every number setting at its limits (value text, step, min / max go through snprintf)
    for(int side=0;side<2;side++){for(auto&p:tune::ps)p.v=side?p.mx:p.mn;shape(tune::json(),side?"all at max":"all at min");}
    for(auto&p:tune::ps)p.v=p.def[1];
    // design page choices at their ends
    for(int k=0;k<3;k++){tune::dFrame=k*4;tune::dAccent=k*4;tune::dProps=k*4;tune::dTpu=k*4;tune::dAnt=k;tune::dCam=k;shape(tune::json(),"design choices");}
    printf("json_test: %d checks, %d failed, %ld combinations\n",checks,bad,cases);
    return bad?1:0;}
