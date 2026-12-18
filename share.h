#pragma once
// Share one settings page as a short text code (export) and load such a code (import).
// (needs <string> <vector> <cstring> <cstdlib> <cmath> <algorithm> before it) Pure standard C++ (no Windows): included by tune.h inside namespace tune, after the
// settings tables. Format, one line, readable and tolerant of line breaks / spaces:
//   FPVD1;acro;crate=200;rate=670;expo=0.35;fmode=1;air_mode=1;...
// Import checks everything first: unknown page / keys and bad numbers are skipped,
// values outside the allowed range are clamped, and nothing changes unless at least
// one value is valid. The page of the code must be the page the import was started on.
struct ShareResult{bool ok;std::string msg;};
// Settings outside the ps[] table that belong to a page (fixed-size choice / toggle values).
struct ShareX{const char* id;const char* page;int kind;void* p;int mn,mx;};   // kind: 0 int, 1 bool, 2 float (mn..mx = 0..100 shown as 0..1)
static ShareX shareX[]={
 {"fmode","acro",0,&fmode,0,NMODES-1},{"layout","acro",0,&layout,0,1},{"thr_in","acro",0,&thrIn,0,2},
 {"inv_pitch","acro",1,&invPitch,0,1},{"osd","acro",1,&osdOn,0,1},{"alt_hold","acro",1,&altHold,0,1},
 {"air_mode","acro",1,&airMode,0,1},{"turtle","acro",1,&turtle,0,1},
 {"d_frame","design",0,&dFrame,0,9},{"d_accent","design",0,&dAccent,0,9},{"d_props","design",0,&dProps,0,9},
 {"d_tpu","design",0,&dTpu,0,9},{"d_ant","design",0,&dAnt,0,3},{"d_cam","design",0,&dCam,0,2},
 {"sound_on","sound",1,&soundOn,0,1},{"sound_vol","sound",2,&soundVol,0,100},
};
static bool sharePage(const char* pg){
    static const char* all[]={"follow","jumps","look","free","acro","design","sound"};
    for(auto a:all)if(!strcmp(a,pg))return true;return false;}
// Not shared: the landing-height fine tune (a personal calibration of the set-up).
static bool shareSkip(const P& p){return !strcmp(p.id,"landh");}
static std::string shareExport(const char* page){
    std::string s=std::string("FPVD1;")+page;char b[96];
    for(auto&p:ps)if(!strcmp(p.page,page)&&!shareSkip(p)){snprintf(b,sizeof b,";%s=%g",p.id,p.v);s+=b;}
    for(auto&x:shareX)if(!strcmp(x.page,page)){
        if(x.kind==0)snprintf(b,sizeof b,";%s=%d",x.id,*(int*)x.p);
        else if(x.kind==1)snprintf(b,sizeof b,";%s=%d",x.id,int(*(bool*)x.p));
        else snprintf(b,sizeof b,";%s=%g",x.id,double(roundf(*(float*)x.p*100)));
        s+=b;}
    return s;}
// Returns ok + a message for the page ("12 values loaded, 1 clamped, 2 unknown skipped").
static ShareResult shareImport(const char* page,const std::string& text){
    auto start=text.find("FPVD1");
    if(start==std::string::npos)return{false,i18n::tr("No settings code found (it starts with FPVD1).")};
    std::vector<std::string> tok;std::string cur;
    for(size_t i=start;i<text.size();i++){char c=text[i];
        if(c==';'||c==' '||c=='\r'||c=='\n'||c=='\t'||c==','){if(!cur.empty())tok.push_back(cur);cur.clear();}else cur+=c;}
    if(!cur.empty())tok.push_back(cur);
    if(tok.size()<2||tok[0]!="FPVD1")return{false,i18n::tr("No settings code found (it starts with FPVD1).")};
    if(!sharePage(tok[1].c_str()))return{false,i18n::tr("The code is for an unknown page: {0}",{tok[1]})};
    if(tok[1]!=page)return{false,i18n::tr("This code is for the page \"{0}\" - open that page and import there.",{tok[1]})};
    struct Set{P* p;ShareX* x;float v;};std::vector<Set> sets;int clamped=0,skipped=0;
    for(size_t i=2;i<tok.size();i++){
        auto eq=tok[i].find('=');if(eq==std::string::npos||eq==0){skipped++;continue;}
        std::string k=tok[i].substr(0,eq);char* end=nullptr;double d=strtod(tok[i].c_str()+eq+1,&end);
        if(end==tok[i].c_str()+eq+1||*end||!std::isfinite(d)){skipped++;continue;}
        Set st{nullptr,nullptr,float(d)};
        for(auto&p:ps)if(k==p.id&&!strcmp(p.page,page)&&!shareSkip(p))st.p=&p;
        for(auto&x:shareX)if(k==x.id&&!strcmp(x.page,page))st.x=&x;
        if(!st.p&&!st.x){skipped++;continue;}
        float lo,hi;if(st.p){lo=st.p->mn;hi=st.p->mx;}else{lo=float(st.x->mn);hi=float(st.x->mx);}
        if(st.x&&st.x->kind!=2)st.v=std::round(st.v);
        if(st.v<lo||st.v>hi){st.v=std::clamp(st.v,lo,hi);clamped++;}
        sets.push_back(st);}
    if(sets.empty())return{false,i18n::tr("The code holds no usable values for this page.")};
    for(auto&s:sets){
        if(s.p)s.p->v=s.v;
        else if(s.x->kind==0)*(int*)s.x->p=int(s.v);
        else if(s.x->kind==1)*(bool*)s.x->p=s.v!=0;
        else *(float*)s.x->p=s.v/100.f;}
    std::string m=i18n::tr("{0} values loaded",{std::to_string(sets.size())});
    if(clamped)m+=", "+i18n::tr("{0} outside the allowed range (limited)",{std::to_string(clamped)});
    if(skipped)m+=", "+i18n::tr("{0} not understood (skipped)",{std::to_string(skipped)});
    return{true,m+"."};}
