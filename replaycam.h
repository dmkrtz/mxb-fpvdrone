#pragma once
// Replay / spectate: put the game's replay camera on "Free Roam" while the drone flies, so the
// game does not switch cameras under it - and put the previous camera back afterwards.
// Works on its own (no MXB-UI): the game's UI dialog "idd_replay" has a dropdown item
// "id_change_camera"; selecting an entry is what a click does: set the selection and send the
// dropdown event (msg 0x12) to the dialog through the game's own post_event function.
// Structures and byte patterns as documented by MXB-UI (sigs.h, items.h); every pattern must
// match exactly once, every memory read is guarded, any doubt = the feature stays off.
// Logged as "replaycam: ...".
namespace replaycam {
static uintptr_t base;
static bool tried,ready;
static uint32_t rvaDlgPtr,rvaPost,rvaStackCnt,rvaStack;
static int savedSel=-1,picks;       // selection (0-based) before the drone; picks done this flight
static ULONGLONG next;static bool loggedList;
struct Cam{uintptr_t item,sub;int handle,count,cur;};
template<class T> static bool rd(uintptr_t a,T& v){__try{v=*(const T*)a;return true;}__except(1){return false;}}
static bool wr(uintptr_t a,int v){__try{*(int*)a=v;return true;}__except(1){return false;}}
static bool str(uintptr_t a,char* o,int n){__try{for(int i=0;i<n-1;i++){o[i]=*(const char*)(a+i);if(!o[i])return true;}o[n-1]=0;return true;}__except(1){o[0]=0;return false;}}
static bool eqi(const char* a,const char* b){return _stricmp(a,b)==0;}
// pattern: hex bytes, ?? = any
static bool find1(uintptr_t start,size_t size,const char* pat,uintptr_t& at){
    int b[96],n=0;for(const char* s=pat;*s&&n<96;){while(*s==' ')s++;if(!*s)break;if(s[0]=='?'){b[n++]=-1;s+=(s[1]=='?')?2:1;continue;}
        auto hx=[](char c){return c<='9'?c-'0':(c|0x20)-'a'+10;};b[n++]=hx(s[0])*16+hx(s[1]);s+=2;}
    int hits=0;const unsigned char* m=(const unsigned char*)start;
    for(size_t i=0;i+n<=size&&hits<2;i++){if(m[i]!=b[0])continue;int k=1;for(;k<n;k++)if(b[k]>=0&&m[i+k]!=b[k])break;if(k==n){hits++;at=start+i;}}
    return hits==1;}
static uint32_t relOf(uintptr_t instr,int dispOff,int len){return uint32_t(instr+len+*(const int32_t*)(instr+dispOff)-base);}
static bool init(){
    base=(uintptr_t)GetModuleHandleW(nullptr);
    auto dos=(const IMAGE_DOS_HEADER*)base;auto nt=(const IMAGE_NT_HEADERS64*)(base+dos->e_lfanew);auto sec=IMAGE_FIRST_SECTION(nt);
    uintptr_t ts=0;size_t tsz=0;for(int i=0;i<nt->FileHeader.NumberOfSections;i++)if(!memcmp(sec[i].Name,".text",5)){ts=base+sec[i].VirtualAddress;tsz=sec[i].Misc.VirtualSize;}
    if(!ts){fx::note("replaycam: no .text\n");return false;}
    uintptr_t a=0,d=0,p=0;
    if(!find1(ts,tsz,"48 83 EC 38 8B 15 ?? ?? ?? ?? 48 89 5C 24 40 48 89 6C 24 48 48 89 74 24 50 33 ED 48 89 7C 24 30 4C 89 6C 24 20 48 8D 35 ?? ?? ?? ?? 8B FD 85 D2",a)){fx::note("replaycam: dialog stack not found\n");return false;}
    rvaStackCnt=relOf(a+4,2,6);rvaStack=relOf(a+0x25,3,7);
    if(!find1(ts,tsz,"8B C1 C1 F9 0C C1 F8 14 44 0F B6 C1 0F B6 C0 85 C0 74 ?? 84 C9 74 ?? FF C8 4C 8D 0D ?? ?? ?? ?? 41 8D 48 FF 49 8B 04 C1 48 8B 84 C8 ?? ?? ?? ??",d)){fx::note("replaycam: dialog lookup not found\n");return false;}
    rvaDlgPtr=uint32_t(d-base);
    if(!find1(ts,tsz,"48 89 5C 24 08 57 48 83 EC 20 4D 8B D9 41 8B D8 8B F9 E8 ?? ?? ?? ?? 4C 8B D0 83 B8 ?? ?? ?? ?? 00 74",p)){fx::note("replaycam: post_event not found\n");return false;}
    rvaPost=uint32_t(p-base);
    if(relOf(p+0x12,1,5)!=rvaDlgPtr){fx::note("replaycam: post_event does not call the dialog lookup\n");return false;}
    fx::note("replaycam: ready (stack %x, lookup %x, post %x)\n",rvaStack,rvaDlgPtr,rvaPost);return true;}
static uintptr_t dlgOf(int handle){
    __try{return ((uintptr_t(*)(int))(base+rvaDlgPtr))(handle);}__except(1){return 0;}}
static bool post(int handle,int msg,int val,uintptr_t item){
    __try{((int(*)(int,int,int,uintptr_t))(base+rvaPost))(handle,msg,val,item);return true;}__except(1){return false;}}
// The replay dialog's camera dropdown, if the dialog is open.
static bool findCam(Cam& c){
    int n=0;if(!rd(base+rvaStackCnt,n)||n<=0||n>40)return false;
    for(int i=0;i<n;i++){int h=0;if(!rd(base+rvaStack+0x14*i,h)||!h)continue;
        uintptr_t dlg=dlgOf(h);if(!dlg)continue;char nm[48];if(!str(dlg+8,nm,sizeof nm)||!eqi(nm,"idd_replay"))continue;
        for(int k=0;k<100;k++){uintptr_t it=0;if(!rd(dlg+0x40+8*k,it)||!it)continue;char in[56];if(!str(it+4,in,sizeof in)||!eqi(in,"id_change_camera"))continue;
            int type=0,ih=0;uintptr_t sub=0;if(!rd(it+0x38,type)||type!=9||!rd(it,ih)||!rd(it+0x88,sub)||!sub)return false;
            int cnt=0,cur=0;if(!rd(sub+0x4C8,cnt)||!rd(sub+0x4D0,cur)||cnt<=0||cnt>64)return false;
            c={it,sub,ih,cnt,cur};return true;}}
    return false;}
static bool entry(const Cam& c,int v,char* o,int n){uintptr_t buf=0,offs=0;int off=0;
    return rd(c.sub+0x4E0,buf)&&rd(c.sub+0x4F0,offs)&&buf&&offs&&rd(offs+4*v,off)&&off>=0&&off<0x10000&&str(buf+off+4,o,n);}
// "Free Roam" is the last entry of the game's camera list. The names follow the game language
// (German: "... Orbit, Frei, Freiflug"), so known names are matched and the last entry is the fallback.
static int freeIndex(const Cam& c){
    int named=-1;char t[48];
    for(int v=0;v<c.count;v++){if(!entry(c,v,t,sizeof t))continue;if(!loggedList)fx::note("replaycam: camera %d = \"%s\"%s\n",v,t,v==c.cur-1?" (selected)":"");
        if(eqi(t,"Free Roam")||eqi(t,"Freiflug"))named=v;}
    loggedList=true;return named>=0?named:c.count-1;}
// Select entry v like a click on the dropdown (index v, 0-based).
static bool pick(const Cam& c,int v){
    if(v<0||v>=c.count||c.cur==v+1)return true;
    if(!wr(c.sub+4,0)||!wr(c.sub+0x4D0,v+1)||!wr(c.sub+0x4D4,v+1))return false;   // close the dropdown, set the selection
    return post(c.handle,0x12,v,c.item);}
static bool restorePending;static ULONGLONG restoreUntil;
static void reset(){savedSel=-1;picks=0;loggedList=false;next=0;restorePending=false;}
static bool apply(){   // true = done (nothing to do or switched)
    if(!tried){tried=true;ready=init();}
    if(!ready)return true;
    Cam c;if(!findCam(c))return false;
    int fr=freeIndex(c);if(fr<0||fr>=c.count)return true;
    if(c.cur-1==fr)return true;
    if(savedSel<0)savedSel=c.cur-1;
    picks++;fx::note("replaycam: camera %d -> %d (Free Roam)%s\n",c.cur-1,fr,pick(c,fr)?"":" FAILED");return true;}
// Drone starts in a replay: before the Space key hides the replay UI (the dialog is gone after that).
static void start(bool replay){if(replay)apply();}
// Per frame in a replay / spectate session: keep "Free Roam" selected while the drone flies; after it
// ended, put the previous camera back as soon as the replay UI is shown again.
static void tick(bool replay,bool droneOn){
    ULONGLONG now=GetTickCount64();if(now<next)return;next=now+400;
    if(restorePending){
        if(now>restoreUntil||!ready){restorePending=false;savedSel=-1;return;}
        Cam c;if(findCam(c)){if(c.cur-1!=savedSel)fx::note("replaycam: camera back to %d%s\n",savedSel,pick(c,savedSel)?"":" FAILED");restorePending=false;savedSel=-1;}
        return;}
    if(!droneOn||!replay||picks>12)return;
    apply();}
// Drone ended: the camera that was selected before (the replay UI comes back by itself, so retry for a few seconds).
static void restore(){
    if(!ready||savedSel<0){savedSel=-1;return;}
    Cam c;if(findCam(c)){if(c.cur-1!=savedSel)fx::note("replaycam: camera back to %d%s\n",savedSel,pick(c,savedSel)?"":" FAILED");savedSel=-1;return;}
    restorePending=true;restoreUntil=GetTickCount64()+4000;next=0;picks=0;loggedList=false;}
}
