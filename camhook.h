#pragma once
// Code hook on the game's per-pass view setup (exe+0x249790, "setupView(ctx)").
// ctx+0x30 -> camera; camera+0x60 = camera world matrix (row-major 4x4: rotation
// rows = GL view columns, column 3 = eye). The function derives view, projection
// and the culling frustum from it, so replacing the world matrix here makes the
// game itself render, cull and LOD from the drone. Lives in the resident loader.
namespace camhook {
static constexpr uintptr_t RVA=0x249790;
static const BYTE prologue[16]={0x48,0x8b,0xc4,0x41,0x55,0x48,0x81,0xec,0xa0,0x00,0x00,0x00,0x83,0x79,0x10,0x00};
static constexpr uintptr_t mainGap=0xE8;   // ctx - camera of the main pass (rider/shadow passes: 0xF0)
using Fn=uintptr_t(*)(uintptr_t,uintptr_t,uintptr_t,uintptr_t);
static Fn tramp;
static BYTE* site;
static Camera cam;
static uintptr_t hookFn(uintptr_t ctx,uintptr_t b,uintptr_t c,uintptr_t d){
    __try{
        uintptr_t object=*(uintptr_t*)(ctx+0x30);
        // The camera sits on the stack and moves between frames: match the layout.
        if(ctx-object==mainGap){
            memcpy(cam.raw,(void*)object,sizeof cam.raw);cam.rawStamp++;
            if(cam.override_)memcpy((void*)(object+0x60),cam.world,sizeof cam.world);
            else{memcpy(cam.game,(void*)(object+0x60),sizeof cam.game);cam.gameValid=true;}
        }
        // Drone FOV in the game's own camera (all passes that carry the game's value).
        int off=cam.fovOff;
        if(cam.override_&&off>=4&&off<(int)sizeof cam.raw&&!(off&3)){
            float* f=(float*)(object+off);float b=cam.fovBase;
            if(b!=0&&fabsf(*f-b)<=fabsf(b)*1e-4f)*f=cam.fovValue;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    return tramp(ctx,b,c,d);
}
static void writeJump(BYTE* at,void* to){
    BYTE j[14]={0xFF,0x25,0,0,0,0};memcpy(j+6,&to,8);memcpy(at,j,14);
}
static bool install(){
    if(cam.installed)return true;
    site=(BYTE*)GetModuleHandleW(nullptr)+RVA;
    if(memcmp(site,prologue,16)){fx::note("camhook: prologue mismatch, not installed\n");return false;}
    if(!tramp){
        auto t=(BYTE*)VirtualAlloc(nullptr,64,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
        if(!t)return false;
        memcpy(t,prologue,16);writeJump(t+16,site+16);
        tramp=(Fn)t;
    }
    cam.override_=false;cam.gameValid=false;
    DWORD old;VirtualProtect(site,16,PAGE_EXECUTE_READWRITE,&old);
    BYTE patch[16];writeJump(patch,(void*)hookFn);patch[14]=patch[15]=0x90;
    memcpy(site,patch,16);
    VirtualProtect(site,16,old,&old);FlushInstructionCache(GetCurrentProcess(),site,16);
    cam.installed=true;fx::note("camhook installed\n");return true;
}
static void remove(){
    if(!cam.installed)return;
    DWORD old;VirtualProtect(site,16,PAGE_EXECUTE_READWRITE,&old);
    memcpy(site,prologue,16);
    VirtualProtect(site,16,old,&old);FlushInstructionCache(GetCurrentProcess(),site,16);
    // Trampoline stays allocated: a pass may still be returning through it.
    cam.installed=false;cam.override_=false;fx::note("camhook removed\n");
}
}
