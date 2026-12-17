#pragma once
// Replay / spectate: put the game's replay camera on "Free Roam" while the drone flies, so the
// game does not switch cameras under it - and put the previous camera back afterwards.
// The selected replay camera is one global int in the game (the index of the camera dropdown:
// 0 Auto, then the bike cameras, Orbit, Free, Free Roam = the last entry). Writing a too large
// value (99) makes the game clamp it to the last entry = Free Roam, effective at once, also with
// the replay bar hidden, independent of the game language and of MXB-UI. Found by the byte pattern
// of the code that reads it (RIP-relative MOV R9D,[global]); the pattern must match exactly once,
// otherwise the feature stays off. Analysis by the MXB-UI project (Ghidra, offline replay).
// Standalone beta21g: exe+0x4CA04C, Steam: exe+0x4CA2A0. Logged as "replaycam: ...".
namespace replaycam {
static uintptr_t addr;
static bool tried,ready;
static int saved=-1,freeVal=-1,fixes;    // camera before the drone; the value the game settles on; re-asserts this flight
static ULONGLONG next;
template<class T> static bool rd(uintptr_t a,T& v){__try{v=*(const T*)a;return true;}__except(1){return false;}}
static bool wr(uintptr_t a,int v){__try{*(int*)a=v;return true;}__except(1){return false;}}
static int parse(const char* pat,int* b){int n=0;for(const char* s=pat;*s&&n<96;){while(*s==' ')s++;if(!*s)break;if(s[0]=='?'){b[n++]=-1;s+=(s[1]=='?')?2:1;continue;}
        auto hx=[](char c){return c<='9'?c-'0':(c|0x20)-'a'+10;};b[n++]=hx(s[0])*16+hx(s[1]);s+=2;}return n;}
static int scan(uintptr_t start,size_t size,const char* pat,uintptr_t& at){
    int b[96];int n=parse(pat,b);int hits=0;const unsigned char* m=(const unsigned char*)start;
    for(size_t i=0;i+n<=size;i++){if(m[i]!=b[0])continue;int k=1;for(;k<n;k++)if(b[k]>=0&&m[i+k]!=b[k])break;if(k==n){hits++;at=start+i;}}
    return hits;}
static bool init(){
    uintptr_t base=(uintptr_t)GetModuleHandleW(nullptr);
    auto dos=(const IMAGE_DOS_HEADER*)base;auto nt=(const IMAGE_NT_HEADERS64*)(base+dos->e_lfanew);auto sec=IMAGE_FIRST_SECTION(nt);
    uintptr_t ts=0;size_t tsz=0;for(int i=0;i<nt->FileHeader.NumberOfSections;i++)if(!memcmp(sec[i].Name,".text",5)){ts=base+sec[i].VirtualAddress;tsz=sec[i].Misc.VirtualSize;}
    if(!ts){fx::note("replaycam: no .text\n");return false;}
    // Steam: MOV EDX,[rsp+70]; Standalone: MOV EDX,[rsp+90] - the rest is the same
    uintptr_t a=0,b=0;
    int h=scan(ts,tsz,"44 8B 0D ?? ?? ?? ?? 8B 54 24 70 48 8D 84 24 A0 00 00 00 4C 8D 84 24 10 0D 00 00 B9 ?? ?? 00 00 48 89 44 24 20 FF 15",a)
         +scan(ts,tsz,"44 8B 0D ?? ?? ?? ?? 8B 94 24 90 00 00 00 48 8D 84 24 A0 00 00 00 4C 8D 84 24 10 0D 00 00 B9 ?? ?? 00 00 48 89 44 24 20 FF 15",b);
    if(h!=1){fx::note("replaycam: replay camera variable: %d pattern matches (need 1) - off\n",h);return false;}
    uintptr_t hit=a?a:b;addr=hit+7+*(const int32_t*)(hit+3);
    int v=0;if(addr<base||addr>=base+nt->OptionalHeader.SizeOfImage||!rd(addr,v)||v<0||v>200){fx::note("replaycam: replay camera variable at exe+%llx not plausible - off\n",(unsigned long long)(addr-base));return false;}
    fx::note("replaycam: replay camera variable at exe+%llx (now %d)\n",(unsigned long long)(addr-base),v);return true;}
static void reset(){saved=-1;freeVal=-1;fixes=0;next=0;}
// Drone starts in a replay / spectate session.
static void start(bool replay){
    if(!replay)return;
    if(!tried){tried=true;ready=init();}
    int v=0;if(!ready||!rd(addr,v))return;
    saved=v;wr(addr,99);fx::note("replaycam: camera %d -> Free Roam\n",v);}
// Per frame: the game clamps 99 to the last entry; if something else changes the camera, set it again.
static void tick(bool replay,bool droneOn){
    if(!droneOn||!replay||!ready||saved<0)return;
    ULONGLONG now=GetTickCount64();if(now<next)return;next=now+300;
    int v=0;if(!rd(addr,v))return;
    if(v==99)return;
    if(freeVal<0){freeVal=v;fx::note("replaycam: Free Roam is entry %d\n",v);return;}
    if(v!=freeVal&&fixes<12){fixes++;wr(addr,99);fx::note("replaycam: camera was changed to %d, Free Roam again\n",v);}}
// Drone ended: the camera that was selected before.
static void restore(){
    if(ready&&saved>=0&&wr(addr,saved))fx::note("replaycam: camera back to %d\n",saved);
    saved=-1;freeVal=-1;fixes=0;}
}
