#pragma once
// Runtime drone model: a parts list made in MXB FPV Studio (format "mxbfpv1", JSON) that the
// plugin loads and draws instead of the built-in quad. Pure standard C++ (no Windows, no GL):
// it is parsed and checked here, drawn by model.h. Nothing in the file is executed; it only
// holds numbers and a few fixed names, and everything is range checked, so a broken or
// hostile file can at worst give an ugly drone (or is rejected with a message).
// (needs <string> <vector> <cmath> <cstring> <cstdlib> <algorithm> <memory> before it)
//
//  {"fmt":"mxbfpv1","name":"...","S":1.2,
//   "props":{"R":63,"y":25.5,"hubs":[[x,z,dir],...],"color":[r,g,b]},
//   "parts":[{"s":"box|cyl|arm","m":"carbon","c":[r,g,b],"a":[...],"r":[y,z,deg]},...]}
// Units: millimetres. Body axes x = right, y = up, z = forward. "a" per shape (mm):
//   box  cx,cy,cz, halfW,halfH,halfL      cyl  cx,cy,cz(base), r0,r1,h[,segments]
//   arm  x0,z0,x1,z1, w0,w1, y, thickness
// "pk":1 / 2 (with "r"): FPV / action camera part (the action camera is locked to the body: tilt only, no pan) - turns with the live camera tilt (uptilt / atilt, "r" deg = offset) and the pan.
// "pn":1 (with "r"): older files: the part only turns with the pan.
// "r": the part is tilted about the x axis through (0,y,z) by deg (camera / antenna mounts).
#include <memory>
#include "parametric_geometry.h"
namespace rtmodel {
struct Part{char kind;float col[3];float spec,shin;float a[8];int n;bool tilt,pan;int pk;float ty,tz,deg;bool lit,tip;};   // lit: a light (material "light", box), drawn with a glow; pk: 1 FPV camera, 2 action camera (deg is then an offset to the live tilt)
struct Hub{float x,z,dir;float tip[3]{},tipAt=0;};   // tip / tipAt: colour of the blade tips and their distance from the middle (0: none)
struct Model{std::shared_ptr<parametric::Model> param;std::string name;std::vector<Part> parts;std::vector<Hub> hubs;float R=63,py=24.5f,pc[3]={.05f,.05f,.05f};};
static const size_t MAX_BYTES=262144;
static const size_t MAX_PARTS=3000;
// ---- a small JSON reader (objects, arrays, strings, numbers, true/false/null) ----
struct V{char t=0;double n=0;std::string s;std::vector<V> a;std::vector<std::pair<std::string,V>> o;
    const V* get(const char* k)const{for(auto&p:o)if(p.first==k)return &p.second;return nullptr;}};
struct Rd{const std::string& s;size_t i=0;int depth=0;bool bad=false;
    void ws(){while(i<s.size()&&(s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t'))i++;}
    bool eat(char c){ws();if(i<s.size()&&s[i]==c){i++;return true;}return false;}
    std::string str(){std::string r;if(!eat('"')){bad=true;return r;}
        while(i<s.size()&&s[i]!='"'){char c=s[i++];if(c=='\\'){if(i>=s.size()){bad=true;return r;}char e=s[i++];
            if(e=='n')r+='\n';else if(e=='t')r+='\t';else if(e=='u'){i=std::min(i+4,s.size());r+='?';}else r+=e;}
            else r+=c;if(r.size()>200){bad=true;return r;}}
        if(i>=s.size()){bad=true;return r;}i++;return r;}
    V val(){V v;ws();if(bad||i>=s.size()||++depth>8){bad=true;return v;}char c=s[i];
        if(c=='{'){v.t='o';i++;ws();if(eat('}')){depth--;return v;}
            for(;;){ws();std::string k=str();if(bad||!eat(':')){bad=true;break;}V x=val();if(bad)break;v.o.emplace_back(k,std::move(x));
                if(v.o.size()>64){bad=true;break;}if(eat(','))continue;if(eat('}'))break;bad=true;break;}}
        else if(c=='['){v.t='a';i++;ws();if(eat(']')){depth--;return v;}
            for(;;){V x=val();if(bad)break;v.a.push_back(std::move(x));if(v.a.size()>MAX_PARTS+16){bad=true;break;}
                if(eat(','))continue;if(eat(']'))break;bad=true;break;}}
        else if(c=='"'){v.t='s';v.s=str();}
        else if(!strncmp(s.c_str()+i,"true",4)){v.t='b';v.n=1;i+=4;}
        else if(!strncmp(s.c_str()+i,"false",5)){v.t='b';i+=5;}
        else if(!strncmp(s.c_str()+i,"null",4)){v.t='z';i+=4;}
        else{char* e=nullptr;v.n=strtod(s.c_str()+i,&e);if(e==s.c_str()+i||!std::isfinite(v.n)){bad=true;}else{v.t='n';i=e-s.c_str();}}
        depth--;return v;}
};
static bool nums(const V* v,size_t lo,size_t hi,float* out,float mn,float mx){
    if(!v||v->t!='a'||v->a.size()<lo||v->a.size()>hi)return false;
    for(size_t i=0;i<v->a.size();i++){if(v->a[i].t!='n'||v->a[i].n<mn||v->a[i].n>mx)return false;out[i]=float(v->a[i].n);}return true;}
static bool num1(const V* v,float& o,float mn,float mx){if(!v||v->t!='n'||v->n<mn||v->n>mx)return false;o=float(v->n);return true;}
struct Result{bool ok;std::string msg;};
static void material(const std::string& m,float& spec,float& shin){
    struct M{const char* n;float sp,sh;};
    static const M t[]={{"carbon",.22f,28},{"anod",.9f,70},{"tpu",.06f,8},{"prop",.06f,8},{"metal",.9f,90},{"plastic",.45f,60},
        {"rubber",.04f,8},{"glass",.7f,60},{"light",.7f,60},{"pcb",.7f,60},{"silver",.7f,60}};
    spec=.45f;shin=60;for(auto&x:t)if(m==x.n){spec=x.sp;shin=x.sh;return;}}
#include "parametric_parse.h"
// Reads and checks a file's text. On success fills 'out'.
static Result parse(const std::string& text,Model& out){
    if(text.size()>MAX_BYTES)return{false,i18n::tr("The file is too big (more than 256 KB).")};
    Rd r{text};V root=r.val();r.ws();
    if(r.bad||root.t!='o'||r.i!=text.size())return{false,i18n::tr("Not a valid drone file (JSON could not be read).")};
    auto f=root.get("fmt");if(f&&f->t=='s'&&f->s=="mxbfpv2-parametric")return parseParametric(root,out);if(!f||f->t!='s'||f->s!="mxbfpv1")return{false,i18n::tr("Not a Studio drone file (fmt must be mxbfpv1).")};
    Model m;
    if(auto n=root.get("name");n&&n->t=='s'){for(char c:n->s)if((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c==' '||c=='-'||c=='.')m.name+=c;if(m.name.size()>32)m.name.resize(32);}
    auto pr=root.get("props");if(!pr||pr->t!='o')return{false,i18n::tr("The file has no props section.")};
    float v1=0;
    if(!num1(pr->get("R"),m.R,3,150))return{false,i18n::tr("Propeller radius is missing or out of range.")};
    if(!num1(pr->get("y"),v1,0,100))return{false,i18n::tr("Propeller height is missing or out of range.")};
    m.py=std::max(0.f,v1-1.f);
    if(!nums(pr->get("color"),3,3,m.pc,0,1))return{false,i18n::tr("Propeller colour is missing or out of range.")};
    auto hubs=pr->get("hubs");if(!hubs||hubs->t!='a'||hubs->a.empty()||hubs->a.size()>8)return{false,i18n::tr("The file needs 1 to 8 motors.")};
    for(auto&h:hubs->a){float x[3];if(h.t!='a'||h.a.size()!=3){return{false,i18n::tr("A motor entry is not valid.")};}
        for(int i=0;i<3;i++){if(h.a[i].t!='n'||std::fabs(h.a[i].n)>500)return{false,i18n::tr("A motor position is out of range.")};x[i]=float(h.a[i].n);}
        Hub hub;hub.x=x[0];hub.z=x[1];hub.dir=x[2]<0?-1.f:1.f;m.hubs.push_back(hub);}
    auto parts=root.get("parts");if(!parts||parts->t!='a'||parts->a.empty())return{false,i18n::tr("The file has no parts.")};
    if(parts->a.size()>MAX_PARTS)return{false,i18n::tr("Too many parts (limit {0}).",{std::to_string(MAX_PARTS)})};
    long cost=0;
    for(size_t k=0;k<parts->a.size();k++){auto& p=parts->a[k];Part q{};const std::string at=std::to_string(k+1);   // part number: the messages say "(part {0})"
        if(p.t!='o')return{false,i18n::tr("A part is not valid (part {0}).",{at})};
        auto s=p.get("s");if(!s||s->t!='s')return{false,i18n::tr("A part has no shape (part {0}).",{at})};
        size_t lo,hi;if(s->s=="box"){q.kind='b';lo=hi=6;}else if(s->s=="cyl"){q.kind='c';lo=6;hi=7;}else if(s->s=="arm"){q.kind='a';lo=hi=8;}else return{false,i18n::tr("Unknown shape \"{1}\" (part {0}).",{at,s->s.substr(0,12)})};
        if(!nums(p.get("a"),lo,hi,q.a,-500,500))return{false,i18n::tr("Shape values are missing or out of range (part {0}).",{at})};
        q.n=16;if(q.kind=='c'){if(q.a[3]<0||q.a[4]<0||q.a[5]<0)return{false,i18n::tr("A cylinder has a negative size (part {0}).",{at})};
            if(q.a[3]>300||q.a[4]>300)return{false,i18n::tr("A cylinder is too big (part {0}).",{at})};
            if(hi==7&&p.get("a")->a.size()==7){q.n=int(q.a[6]);if(q.n<3||q.n>48)return{false,i18n::tr("A cylinder has an unsupported segment count (part {0}).",{at})};}cost+=q.n*2;}
        else if(q.kind=='b'){for(int i=3;i<6;i++)if(q.a[i]<0)return{false,i18n::tr("A box has a negative size (part {0}).",{at})};cost+=6;}
        else cost+=6;
        if(!nums(p.get("c"),3,3,q.col,0,1))return{false,i18n::tr("Colour is missing or out of range (part {0}).",{at})};
        auto mt=p.get("m");material(mt&&mt->t=='s'?mt->s:std::string(),q.spec,q.shin);q.lit=q.kind=='b'&&mt&&mt->t=='s'&&mt->s=="light";
        if(auto t=p.get("r");t&&t->t=='a'){float tt[3];if(!nums(t,3,3,tt,-500,500)||std::fabs(tt[2])>180)return{false,i18n::tr("A tilt is out of range (part {0}).",{at})};q.tilt=true;if(auto pn=p.get("pn");pn&&pn->t=='n'&&pn->n!=0)q.pan=true;
            if(auto pk=p.get("pk");pk&&pk->t=='n'&&(pk->n==1||pk->n==2)){q.pk=int(pk->n);q.pan=q.pk==1;}q.ty=tt[0];q.tz=tt[1];q.deg=tt[2];}
        // a small flat box at the end of a propeller = its coloured tip (Studio export): drawn with the propeller, it turns
        if(q.kind=='b'&&!q.tilt&&!q.lit&&std::fabs(q.a[1]-m.py)<3&&q.a[4]<1&&std::max(q.a[3],q.a[5])<m.R*.08f)for(auto&h:m.hubs){
            const float d=std::hypot(q.a[0]-h.x,q.a[2]-h.z);if(d<m.R*.9f||d>m.R)continue;q.tip=true;if(h.tipAt<=0){h.tipAt=d;for(int i=0;i<3;i++)h.tip[i]=q.col[i];}break;}
        m.parts.push_back(q);}
    if(cost>40000)return{false,i18n::tr("The model is too detailed to draw.")};
    out=std::move(m);return{true,i18n::tr("{0} parts, {1} motors",{std::to_string(out.parts.size()),std::to_string(out.hubs.size())})};
}
static size_t partCount(const Model&m){if(!m.param)return m.parts.size();size_t count=0;for(const auto&n:m.param->nodes)if(!n.mesh.empty())count++;return count;}
// The model in use (empty = the built-in quad).
static Model cur;static bool active=false;
static std::string curText;static unsigned curStamp=0;   // the file of the model in use (sent to the relay), changes counter
static Result set(const std::string& text){Model m;auto r=parse(text,m);if(r.ok){cur=std::move(m);active=true;curText=text;curStamp++;}return r;}
static void clear(){active=false;cur=Model();curText.clear();curStamp++;}
}
