#pragma once
// Code hook on the game's per-pass view setup (exe+0x249790, "setupView(ctx)").
// ctx+0x30 -> camera; camera+0x60 = camera world matrix (row-major 4x4: rotation
// rows = GL view columns, column 3 = eye). The function derives view (+0x20),
// projection and the culling frustum from it, so replacing the world matrix here
// makes the game itself render, cull and LOD from the drone.
// Installed only while needed; removed before the renderer DLL unloads.
namespace camhook {
static constexpr uintptr_t RVA=0x249790,RESUME=RVA+16;
static const BYTE prologue[16]={0x48,0x8b,0xc4,0x41,0x55,0x48,0x81,0xec,0xa0,0x00,0x00,0x00,0x83,0x79,0x10,0x00};
using Fn=uintptr_t(*)(uintptr_t,uintptr_t,uintptr_t,uintptr_t);
static Fn tramp;
static BYTE* site;
static bool installed;
// Shared with the render code (same thread).
static bool overrideOn;          // write drone world into the main camera
static float world[16],gameWorld[16];   // drone / last game camera (main pass)
static bool gameValid;          // drone world matrix, game layout
static uintptr_t mainCam;        // camera object of the main pass (detection)
static uintptr_t mainGap=0xE8;   // ctx - camera of the main pass
static bool observe;             // log passes
static ULONGLONG observeUntil;
static struct Seen{uintptr_t ctx,cam;int type;float eye[3];}seen[16];static int seenN;
static void record(uintptr_t ctx,uintptr_t cam){
    for(int i=0;i<seenN;i++)if(seen[i].ctx==ctx&&seen[i].cam==cam)return;
    if(seenN>=16)return;
    auto w=(const float*)(cam+0x60);
    seen[seenN++]={ctx,cam,*(int*)(ctx+0xc0),{w[3],w[7],w[11]}};
}
static uintptr_t hookFn(uintptr_t ctx,uintptr_t b,uintptr_t c,uintptr_t d){
    __try{
        uintptr_t cam=*(uintptr_t*)(ctx+0x30);
        if(observe)record(ctx,cam);
        // The main pass keeps its camera 0xE8 below the context (rider/shadow passes use 0xF0).
        // Its stack address moves between frames, so match the layout, not the pointer.
        if(ctx-cam==mainGap){
            if(overrideOn)memcpy((void*)(cam+0x60),world,sizeof world);
            else{memcpy(gameWorld,(void*)(cam+0x60),sizeof gameWorld);gameValid=true;}
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    return tramp(ctx,b,c,d);
}
static void writeJump(BYTE* at,void* to){
    BYTE j[14]={0xFF,0x25,0,0,0,0};memcpy(j+6,&to,8);memcpy(at,j,14);
}
static bool install(){
    if(installed)return true;
    site=(BYTE*)GetModuleHandleW(nullptr)+RVA;
    if(memcmp(site,prologue,16)){fx::note("camhook: prologue mismatch, not installed\n");return false;}
    auto t=(BYTE*)VirtualAlloc(nullptr,64,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
    if(!t)return false;
    memcpy(t,prologue,16);writeJump(t+16,site+16);
    tramp=(Fn)t;
    DWORD old;VirtualProtect(site,16,PAGE_EXECUTE_READWRITE,&old);
    BYTE patch[16];writeJump(patch,(void*)hookFn);patch[14]=patch[15]=0x90;
    memcpy(site,patch,16);
    VirtualProtect(site,16,old,&old);FlushInstructionCache(GetCurrentProcess(),site,16);
    installed=true;fx::note("camhook installed\n");return true;
}
static void remove(){
    if(!installed)return;
    DWORD old;VirtualProtect(site,16,PAGE_EXECUTE_READWRITE,&old);
    memcpy(site,prologue,16);
    VirtualProtect(site,16,old,&old);FlushInstructionCache(GetCurrentProcess(),site,16);
    // Trampoline is leaked on purpose: a pass may still be returning through it.
    installed=false;overrideOn=false;fx::note("camhook removed\n");
}
// Developer observe mode via camhook.flag: log passes for 2 s.
static void tick(){
    static ULONGLONG next;auto now=GetTickCount64();if(now<next)return;next=now+250;
    bool flag=GetFileAttributesW((root/L"camhook.flag").c_str())!=INVALID_FILE_ATTRIBUTES;
    if(flag&&!observe&&!observeUntil){if(install()){seenN=0;observe=true;observeUntil=now+2000;}}
    if(observe&&now>observeUntil){
        observe=false;
        for(int i=0;i<seenN;i++)fx::note("camhook pass ctx=%p cam=%p type=%d eye=%.2f %.2f %.2f\n",(void*)seen[i].ctx,(void*)seen[i].cam,seen[i].type,seen[i].eye[0],seen[i].eye[1],seen[i].eye[2]);
        fx::note("camhook observed %d passes\n",seenN);
    }
    if(!flag)observeUntil=0;
}
}
