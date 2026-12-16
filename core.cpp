// MXB FPV Drone core (mxb_fpvdrone/fpvdrone_core.dll), reloaded by the loader
// while the game runs. Moves the drone, draws HUD and shadow.
#include <windows.h>
#include <psapi.h>
#include <gl/GL.h>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>
namespace fs=std::filesystem;
#include "core_api.h"
#include "version.h"
extern "C" __declspec(dllexport) const char MXBUI_UpdateInfo[]=FPV_UPDATE_INFO;
static const Host* H;
static fs::path root;
namespace fx {
static void note(const char* format,...){
    if(!H)return;
    char b[1024];va_list a;va_start(a,format);vsnprintf(b,sizeof b,format,a);va_end(a);H->log(b);
}
}
#include "drone.h"
#include "hud.h"
#include "shadow.h"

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
// State handed over across a reload.
static bool restorePending;
// The game builds its 3D projection with glFrustum (not glLoadMatrixf), so the
// loader never saw it. The core hooks the exe's glFrustum import itself and
// takes the first frustum of each frame with the screen's aspect = main view.
// Removed again in detach() (the core is replaced on hot reload).
namespace frust {
using Fn=void(APIENTRY*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);
static Fn* slot;static Fn orig;static bool taken,dead;static float aspect=16.f/9;
static void APIENTRY hook(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){
    orig(l,r,b,t,n,f);
    if(dead||taken||!drone::enabled||t==b||r==l||f<=n)return;
    if(fabs((r-l)/(t-b)-aspect)>.05)return;
    float* m=H->frame3d->proj;memset(m,0,64);
    m[0]=float(2*n/(r-l));m[5]=float(2*n/(t-b));m[8]=float((r+l)/(r-l));m[9]=float((t+b)/(t-b));
    m[10]=float(-(f+n)/(f-n));m[11]=-1;m[14]=float(-2*f*n/(f-n));
    H->frame3d->haveProj=true;taken=true;
}
static void install(){
    // Another plugin may hook glFrustum after us and keep calling this function:
    // pin the core so it is never unloaded (a few hundred KB per reload) and turn
    // the hook into a plain pass-through when this core is replaced.
    HMODULE self;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&hook,&self);
    auto base=(BYTE*)GetModuleHandleW(nullptr);
    auto nt=(IMAGE_NT_HEADERS*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for(auto d=(IMAGE_IMPORT_DESCRIPTOR*)(base+dir.VirtualAddress);d->Name;d++){
        if(_stricmp((char*)base+d->Name,"OPENGL32.dll"))continue;
        auto names=(IMAGE_THUNK_DATA*)(base+d->OriginalFirstThunk);auto fns=(IMAGE_THUNK_DATA*)(base+d->FirstThunk);
        for(;names->u1.AddressOfData;names++,fns++){
            if(IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))continue;
            if(strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base+names->u1.AddressOfData))->Name,"glFrustum"))continue;
            slot=(Fn*)&fns->u1.Function;orig=*slot;DWORD o;
            VirtualProtect(slot,8,PAGE_READWRITE,&o);*slot=hook;VirtualProtect(slot,8,o,&o);
            fx::note("core: glFrustum hooked\n");return;
        }
    }
}
static void remove(){dead=true;if(slot&&*slot==hook){DWORD o;VirtualProtect(slot,8,PAGE_READWRITE,&o);*slot=orig;VirtualProtect(slot,8,o,&o);}}
}
static void detach(){
    frust::remove();
    auto& p=*H->persist;
    p.valid=true;p.enabled=drone::enabled;p.hideHud=drone::hideHud;
    memcpy(p.eye,drone::eye,sizeof p.eye);p.heading=drone::heading;p.pitch=drone::pitch;p.bank=drone::bank;
    memcpy(p.velocity,drone::velocity,sizeof p.velocity);
    p.chaseMode=chase::mode;p.chaseId=chase::id;p.useLine=chase::useLine;
    p.offSide=chase::offSide;p.offUp=chase::offUp;p.offFar=chase::offFar;
    if(drone::input)FreeLibrary(drone::input);
}
static void restore(){
    auto& p=*H->persist;
    if(!p.valid)return;
    p.valid=false;
    drone::hideHud=p.hideHud;
    if(!p.enabled||!H->camera->installed)return;
    drone::enabled=drone::init=true;
    memcpy(drone::eye,p.eye,sizeof p.eye);drone::heading=p.heading;drone::pitch=p.pitch;drone::bank=p.bank;
    memcpy(drone::velocity,p.velocity,sizeof p.velocity);
    chase::useLine=p.useLine;chase::offSide=p.offSide;chase::offUp=p.offUp;chase::offFar=p.offFar;
    if(p.chaseMode){
        for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==p.chaseId){
            auto& r=chase::frame.riders[i];
            chase::id=r.id;chase::mode=p.chaseMode;chase::prev=chase::aim=chase::point(r);
            chase::baseY=chase::lookY=chase::aim.y;chase::bearing=drone::heading;chase::stamp=chase::frame.stamp;
        }
    }
    fx::note("core: drone state restored (chase mode %d)\n",chase::mode);
}
static void frame(HDC dc){
    if(restorePending){chase::sample();restore();restorePending=false;}
    // The depth buffer now holds the frame drawn with last frame's drone camera.
    frust::taken=false;
    {RECT r{};if(GetClientRect(WindowFromDC(dc),&r)&&r.bottom>0)frust::aspect=float(r.right)/r.bottom;}
    if(drone::enabled){static ULONGLONG n2;if(GetTickCount64()>n2){n2=GetTickCount64()+5000;
        const float* p=H->frame3d->proj;fx::note("depth: proj=%d p0=%.3f p5=%.3f p10=%.4f p14=%.4f\n",H->frame3d->haveProj,p[0],p[5],p[10],p[14]);}}
    if(drone::enabled&&H->frame3d->haveProj){
        static BindFb bindFb=(BindFb)wglGetProcAddress("glBindFramebuffer");
        RECT rc{};
        if(bindFb&&GetClientRect(WindowFromDC(dc),&rc)){
            GLint fb=0;glGetIntegerv(0x8CA6,&fb);bindFb(0x8CA8,0);   // read from the default framebuffer
            zbuf::nRiders=0;
            for(int i=0;i<chase::frame.count&&zbuf::nRiders<64;i++){auto q=chase::point(chase::frame.riders[i]);
                zbuf::riders[zbuf::nRiders][0]=q.x;zbuf::riders[zbuf::nRiders][1]=q.y;zbuf::riders[zbuf::nRiders][2]=q.z;zbuf::nRiders++;}
            zbuf::sample(drone::camera,H->frame3d->proj,rc.right,rc.bottom,drone::eye);
            bindFb(0x8CA8,fb);
            static ULONGLONG next;if(GetTickCount64()>next){next=GetTickCount64()+5000;
                fx::note("depth: %d/%d hits, %zu cells\n",zbuf::hits,zbuf::samples,zbuf::surf.size());}
        }
    }
    drone::frame(dc);
    if(drone::enabled){checkBlocked();overlay(dc);}
}
static void shutdown(){frust::remove();drone::shutdown();}
static bool enabled(){return drone::enabled;}
static const Core core={CORE_ABI,frame,detach,shutdown,enabled};
extern "C" __declspec(dllexport) const Core* GetCore(const Host* host){
    if(!host||host->abi!=CORE_ABI)return nullptr;
    H=host;root=host->root;restorePending=true;ground::lineHeight=chase::lineHeight;frust::install();
    fx::note("core %s build %s %s\n",FPV_VERSION,__DATE__,__TIME__);
    return &core;
}
