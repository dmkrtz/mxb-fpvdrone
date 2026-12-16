// MXB FPV Drone: free-flight / lock / follower camera for MX Bikes.
// Standalone plugin. The game renders the main pass from the drone through a
// code hook on its view setup (camhook.h); this plugin only adds input, the HUD
// and a simple drone shadow.
#include <windows.h>
#include <psapi.h>
#include <gl/GL.h>
#include <filesystem>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <mutex>
#include <string>
namespace fs=std::filesystem;
#define API extern "C" __declspec(dllexport)
static const char* VERSION="0.1.0";
static fs::path root;   // plugins\mxb_fpvdrone
namespace fx {
static void note(const char* format,...){
    static std::mutex m;std::lock_guard lock(m);
    if(root.empty())return;
    FILE* f=_wfopen((root/L"fpvdrone.log").c_str(),L"a");if(!f)return;
    va_list a;va_start(a,format);vfprintf(f,format,a);va_end(a);fclose(f);
}
}
#include "drone.h"
#include "hud.h"
#include "shadow.h"

// ---- GL imports of the game executable ----------------------------------
using Swap=BOOL(WINAPI*)(HDC);
using LoadMatrix=void(WINAPI*)(const GLfloat*);
using MatrixMode=void(WINAPI*)(GLenum);
using Lightfv=void(WINAPI*)(GLenum,GLenum,const GLfloat*);
static Swap present;static LoadMatrix loadMatrix;static MatrixMode matrixMode;static Lightfv lightfv;
static GLenum mode=GL_MODELVIEW;
static std::atomic<bool> live;
static float aspect=16.f/9;
static bool frameProj,frameSun;

static void WINAPI onMatrixMode(GLenum m){mode=m;matrixMode(m);}
static void WINAPI onLoadMatrix(const GLfloat* m){
    loadMatrix(m);
    // First perspective projection of the frame with the screen aspect = main pass.
    if(live&&drone::enabled&&!frameProj&&mode==GL_PROJECTION&&m&&m[11]==-1&&m[15]==0&&m[0]!=0&&fabsf(m[5]/m[0]-aspect)<.05f){
        memcpy(shadow::proj,m,sizeof shadow::proj);shadow::haveProj=frameProj=true;
    }
}
static void WINAPI onLightfv(GLenum light,GLenum name,const GLfloat* p){
    lightfv(light,name,p);
    if(live&&drone::enabled&&!frameSun&&light==GL_LIGHT0&&name==GL_POSITION&&p&&p[3]==0){
        float v[16];glGetFloatv(GL_MODELVIEW_MATRIX,v);
        float w[3];for(int c=0;c<3;c++)w[c]=v[c*4]*p[0]+v[c*4+1]*p[1]+v[c*4+2]*p[2];
        float l=sqrtf(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);
        if(l>1e-4f&&std::isfinite(l)){for(int c=0;c<3;c++)shadow::sun[c]=w[c]/l;shadow::haveSun=frameSun=true;}
    }
}

// Another graphics plugin that replaces shadows (ray traced or shadow mapped)?
static void checkBlocked(){
    static ULONGLONG next;auto now=GetTickCount64();if(now<next)return;next=now+3000;
    bool b=false;
    if(auto g=GetModuleHandleW(L"mxb_graphics.dlo"))
        if(auto rt=(int(*)())GetProcAddress(g,"MXBGRtActive"))b=rt()!=0;
    HMODULE mods[512];DWORD bytes=0;
    if(!b&&EnumProcessModules(GetCurrentProcess(),mods,sizeof mods,&bytes)){
        for(DWORD i=0;i<bytes/sizeof(HMODULE)&&!b;i++){
            wchar_t n[MAX_PATH];if(!GetModuleBaseNameW(GetCurrentProcess(),mods[i],n,MAX_PATH))continue;
            _wcslwr_s(n);if(wcsstr(n,L"overhaul")||wcsstr(n,L"dirtworks"))b=true;
        }
    }
    if(!b){
        // Graphics Overhaul writes its log at startup of this game process.
        FILETIME created,x1,x2,x3;WIN32_FILE_ATTRIBUTE_DATA a;
        if(GetProcessTimes(GetCurrentProcess(),&created,&x1,&x2,&x3)&&
           GetFileAttributesExW((root.parent_path()/L"overhaul"/L"overhaul.log").c_str(),GetFileExInfoStandard,&a))
            b=CompareFileTime(&a.ftLastWriteTime,&created)>0;
    }
    if(b!=shadow::blocked)fx::note("simple shadow %s\n",b?"off (graphics plugin with own shadows)":"on");
    shadow::blocked=b;
}

using UseProgram=void(APIENTRY*)(GLuint);using BindFb=void(APIENTRY*)(GLenum,GLuint);
using ActiveTex=void(APIENTRY*)(GLenum);using BindSampler=void(APIENTRY*)(GLuint,GLuint);
static void overlay(HDC dc){
    static UseProgram useProgram=(UseProgram)wglGetProcAddress("glUseProgram");
    static BindFb bindFb=(BindFb)wglGetProcAddress("glBindFramebuffer");
    static ActiveTex activeTex=(ActiveTex)wglGetProcAddress("glActiveTexture");
    static BindSampler bindSampler=(BindSampler)wglGetProcAddress("glBindSampler");
    if(!useProgram||!bindFb||!activeTex)return;
    RECT rc{};if(!GetClientRect(WindowFromDC(dc),&rc)||rc.right<=0||rc.bottom<=0)return;
    GLint vp[4]={0,0,rc.right,rc.bottom};
    GLint prog=0,fb=0,tex=0,sampler=0,unit=0;
    glGetIntegerv(0x8B8D,&prog);glGetIntegerv(0x8CA6,&fb);glGetIntegerv(0x84E0,&unit);
    activeTex(0x84C0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);if(bindSampler)glGetIntegerv(0x8919,&sampler);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glMatrixMode(GL_MODELVIEW);glPushMatrix();
    useProgram(0);bindFb(0x8D40,0);if(bindSampler)bindSampler(0,0);
    glViewport(0,0,rc.right,rc.bottom);
    glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_TEXTURE_2D);
    glDepthMask(0);glColorMask(1,1,1,0);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    try{shadow::draw();}catch(...){}
    if(!drone::hideHud)try{hud::draw(vp);}catch(...){}
    glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glPopAttrib();
    glBindTexture(GL_TEXTURE_2D,tex);if(bindSampler)bindSampler(0,sampler);activeTex(unit);
    bindFb(0x8D40,fb);useProgram(prog);
}
static BOOL WINAPI onSwap(HDC dc){
    if(live){
        try{
            RECT rc{};if(GetClientRect(WindowFromDC(dc),&rc)&&rc.bottom>0)aspect=float(rc.right)/rc.bottom;
            drone::frame(dc);
            if(drone::enabled){checkBlocked();overlay(dc);}
        }catch(...){}
        frameProj=frameSun=false;
    }
    return present(dc);
}

struct Import{const char* lib;const char* name;void* hook;void** original;void** slot;};
static Import imports[]={
    {"gdi32.dll","SwapBuffers",(void*)onSwap,(void**)&present},
    {"opengl32.dll","glLoadMatrixf",(void*)onLoadMatrix,(void**)&loadMatrix},
    {"opengl32.dll","glMatrixMode",(void*)onMatrixMode,(void**)&matrixMode},
    {"opengl32.dll","glLightfv",(void*)onLightfv,(void**)&lightfv},
};
static bool replace(void** slot,void* expected,void* value){
    DWORD old,tmp;
    if(!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&old))return false;
    bool ok=InterlockedCompareExchangePointer(slot,value,expected)==expected;
    VirtualProtect(slot,sizeof(void*),old,&tmp);
    return ok;
}
// Only exchange the game's own import slots (chains with other plugins doing the same).
static bool attach(){
    auto base=(BYTE*)GetModuleHandleW(nullptr);
    auto nt=(IMAGE_NT_HEADERS*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(!dir.VirtualAddress)return false;
    for(auto d=(IMAGE_IMPORT_DESCRIPTOR*)(base+dir.VirtualAddress);d->Name;++d){
        auto lib=(char*)base+d->Name;
        if(!d->OriginalFirstThunk)continue;
        auto t=(IMAGE_THUNK_DATA*)(base+d->OriginalFirstThunk);
        auto slot=(void**)(base+d->FirstThunk);
        for(;t->u1.AddressOfData;++t,++slot)if(!IMAGE_SNAP_BY_ORDINAL(t->u1.Ordinal)){
            auto name=(IMAGE_IMPORT_BY_NAME*)(base+t->u1.AddressOfData);
            for(auto& i:imports)if(!_stricmp(i.lib,lib)&&!strcmp(i.name,(char*)name->Name))i.slot=slot;
        }
    }
    for(auto& i:imports)if(!i.slot)return false;
    for(auto& i:imports){
        *i.original=*i.slot;
        if(!replace(i.slot,*i.original,i.hook)){
            for(auto& j:imports){if(&j==&i)break;replace(j.slot,j.hook,*j.original);}
            return false;
        }
    }
    return true;
}

// ---- MX Bikes plugin interface ------------------------------------------
API char* GetModID(){return (char*)"mxbikes";}
API int GetModDataVersion(){return 8;}
API int GetInterfaceVersion(){return 9;}
API int Startup(char*){
    static bool attempted;if(attempted)return -1;attempted=true;
    HMODULE self;wchar_t path[MAX_PATH]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&Startup,&self))return -1;
    try{
        if(!GetModuleFileNameW(self,path,MAX_PATH))return -1;
        root=fs::path(path).parent_path()/L"mxb_fpvdrone";
        std::error_code ec;fs::create_directories(root,ec);
        if(auto f=_wfopen((root/L"fpvdrone.log").c_str(),L"w"))fclose(f);
        ground::lineHeight=chase::lineHeight;
        bool ok=attach();
        fx::note("MXB FPV Drone %s hooks=%d\n",VERSION,int(ok));
        live=ok;
    }catch(...){}
    return 3;    // 10 Hz telemetry: local rider position when no race feed
}
API void Shutdown(){
    if(!live.exchange(false))return;
    drone::shutdown();
    for(auto& i:imports)if(i.slot)replace(i.slot,i.hook,*i.original);
}
API void EventInit(void*,int){}
API void EventDeinit(){race::reset(true);}
API void RunInit(void*,int){}
API void RunDeinit(){}
API void RunStart(){}
API void RunStop(){race::reset(false);}
API void RunLap(void*,int){}
API void RunSplit(void*,int){}
