// MXB FPV Drone loader (mxb_fpvdrone.dlo). Resident part: plugin interface,
// race data, GL import hooks, the camera code hook and controller routing.
// The drone itself lives in mxb_fpvdrone/fpvdrone_core.dll and is reloaded
// while the game runs whenever that file changes.
#include <windows.h>
#include <gl/GL.h>
#include <filesystem>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cctype>
#include <cwchar>
#include <mutex>
#include <string>
namespace fs=std::filesystem;
#define API extern "C" __declspec(dllexport)
#include "version.h"
static const char* VERSION=FPV_VERSION;
// MXB-UI reads this text (the plugin's version) from every loaded module - often BEFORE our core is loaded (the
// core is only swapped in by the first frames, and core updates never replace this .dlo). So the version in it must
// not be the loader's own but the one of the core file next to it, found at load time (static init, before anyone can
// ask): the core exports the tag "FPVCORE-VERSION:x.y.z;" (core.cpp). Not found = the loader's own version.
extern "C" __declspec(dllexport) char MXBUI_UpdateInfo[sizeof(FPV_UPDATE_INFO)+32]=FPV_UPDATE_INFO;
static struct UpdateInfoPatch{UpdateInfoPatch(){
    HMODULE self=nullptr;wchar_t p[MAX_PATH]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)MXBUI_UpdateInfo,&self)||!GetModuleFileNameW(self,p,MAX_PATH))return;
    wchar_t* slash=wcsrchr(p,L'\\');if(!slash||slash-p+34>MAX_PATH)return;
    wcscpy_s(slash+1,p+MAX_PATH-slash-1,L"mxb_fpvdrone\\fpvdrone_core.dll");
    HANDLE f=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(f==INVALID_HANDLE_VALUE)return;
    DWORD size=GetFileSize(f,nullptr);std::string data;
    if(size>0&&size<16u*1024*1024){data.resize(size);DWORD got=0;if(!ReadFile(f,&data[0],size,&got,nullptr)||got!=size)data.clear();}
    CloseHandle(f);
    static const char tag[]="FPVCORE-VERSION:";auto at=data.find(tag);if(at==std::string::npos)return;
    at+=sizeof tag-1;std::string v;while(at<data.size()&&v.size()<16&&(isdigit((unsigned char)data[at])||data[at]=='.'))v+=data[at++];
    if(v.empty()||at>=data.size()||data[at]!=';')return;
    std::string info=FPV_UPDATE_INFO;static const char key[]="\"version\":\"";auto k=info.find(key);if(k==std::string::npos)return;
    k+=sizeof key-1;auto e=info.find('"',k);if(e==std::string::npos)return;
    info.replace(k,e-k,v);if(info.size()<sizeof MXBUI_UpdateInfo)memcpy(MXBUI_UpdateInfo,info.c_str(),info.size()+1);
}} updateInfoPatch;
static fs::path root;   // plugins\mxb_fpvdrone
namespace fx {
static std::mutex logLock;
static void write(const char* text){
    std::lock_guard lock(logLock);
    if(root.empty())return;
    if(FILE* f=_wfopen((root/L"fpvdrone.log").c_str(),L"a")){fputs(text,f);fclose(f);}
}
static void note(const char* format,...){
    char b[1024];va_list a;va_start(a,format);vsnprintf(b,sizeof b,format,a);va_end(a);write(b);
}
}
#include "core_api.h"
#include "race_host.h"
#include "camhook.h"
#include "netwatch.h"
namespace pad { int route(int enable); }

// ---- GL imports of the game executable ----------------------------------
using Swap=BOOL(WINAPI*)(HDC);
using LoadMatrix=void(WINAPI*)(const GLfloat*);
using MatrixMode=void(WINAPI*)(GLenum);
using Lightfv=void(WINAPI*)(GLenum,GLenum,const GLfloat*);
using Ortho=void(WINAPI*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);static Ortho ortho;static bool uiMasked,sawFrustum;static char seq[64];static int seqN;
static void mark(char c){if(seqN<62)seq[seqN++]=c;}
using Frustum=void(WINAPI*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);static Frustum frustum;
static Swap present;static LoadMatrix loadMatrix;static MatrixMode matrixMode;static Lightfv lightfv;
static GLenum mode=GL_MODELVIEW;
static std::atomic<bool> live;
static float aspect=16.f/9;
static bool frameProj,frameSun;
static Frame3D frame3d;
static Persist persist;
static const Core* core;
static volatile int stage;

static bool want(){return live&&core&&core->enabled();}
static void WINAPI onMatrixMode(GLenum m){mode=m;matrixMode(m);}
static void WINAPI onLoadMatrix(const GLfloat* m){
    loadMatrix(m);
    if(mode==GL_PROJECTION&&m){
        if(m[11]==0&&m[15]==1){mark('o');if(frame3d.hideUi&&sawFrustum&&!uiMasked&&want()){glColorMask(0,0,0,0);uiMasked=true;mark('m');}}
        else if(m[11]==-1){if(uiMasked){glColorMask(1,1,1,1);uiMasked=false;}sawFrustum=true;mark('P');}
    }
    // First perspective projection of the frame with the screen aspect = main pass.
    if(!frameProj&&mode==GL_PROJECTION&&m&&m[11]==-1&&m[15]==0&&m[0]!=0&&fabsf(m[5]/m[0]-aspect)<.05f){
        memcpy(frame3d.proj,m,sizeof frame3d.proj);frame3d.haveProj=frameProj=true;
    }
}
// MX Bikes builds its 3D projection with glFrustum: first one of the frame with the
// screen aspect = main view (the core needs it for the depth-buffer collision).
// Hide the game's UI (pit menu, replay overlay) in drone mode: the UI is drawn with
// glOrtho after the 3D view; from the first glOrtho after the main frustum, color
// writes are switched off until the next frustum or the end of the frame. The game
// itself never calls glColorMask, so nothing turns it back on in between.
static void WINAPI onOrtho(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){
    ortho(l,r,b,t,n,f);mark('O');
    if(frame3d.hideUi&&sawFrustum&&!uiMasked&&want()){glColorMask(0,0,0,0);uiMasked=true;mark('m');}
}
static void WINAPI onFrustum(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){
    if(uiMasked){glColorMask(1,1,1,1);uiMasked=false;}
    // Drone FOV: scale the views with the screen aspect (main view and its rider pass).
    {float k=frame3d.fovScale;if(k>.2f&&k<4.f&&k!=1.f&&want()&&t!=b&&fabs((r-l)/(t-b)-aspect)<.05){l*=k;r*=k;b*=k;t*=k;}}
    frustum(l,r,b,t,n,f);sawFrustum=true;mark('F');
    if(frameProj||t==b||r==l||f<=n||fabs((r-l)/(t-b)-aspect)>.05)return;
    float* m=frame3d.proj;memset(m,0,sizeof frame3d.proj);
    m[0]=float(2*n/(r-l));m[5]=float(2*n/(t-b));m[8]=float((r+l)/(r-l));m[9]=float((t+b)/(t-b));
    m[10]=float(-(f+n)/(f-n));m[11]=-1;m[14]=float(-2*f*n/(f-n));
    frame3d.haveProj=frameProj=true;
}
static void WINAPI onLightfv(GLenum light,GLenum name,const GLfloat* p){
    lightfv(light,name,p);
    if(!frameSun&&light==GL_LIGHT0&&name==GL_POSITION&&p&&p[3]==0&&want()){
        float v[16];glGetFloatv(GL_MODELVIEW_MATRIX,v);
        float w[3];for(int c=0;c<3;c++)w[c]=v[c*4]*p[0]+v[c*4+1]*p[1]+v[c*4+2]*p[2];
        float l=sqrtf(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);
        if(l>1e-4f&&std::isfinite(l)){for(int c=0;c<3;c++)frame3d.sun[c]=w[c]/l;frame3d.haveSun=frameSun=true;}
    }
}

// ---- Core loading / hot reload -------------------------------------------
static HMODULE coreModule;
static fs::file_time_type coreStamp;
static unsigned generation;
static const Host host={
    CORE_ABI,nullptr,fx::write,readRace,riderName,pad::route,camhook::install,camhook::remove,
    &camhook::cam,&frame3d,&persist,&stage,&race::spectate,&race::event,&netwatch::data,netwatch::start
};
static Host hostCopy;
static void unloadCore(bool keepFlying){
    if(!core)return;
    try{if(keepFlying)core->detach();else core->shutdown();}catch(...){}
    core=nullptr;
    FreeLibrary(coreModule);coreModule=nullptr;
}
static void loadCore(){
    std::error_code ec;
    auto source=root/L"fpvdrone_core.dll";
    auto stamp=fs::last_write_time(source,ec);
    if(ec||(core&&stamp==coreStamp))return;
    // Load a private copy so the build can overwrite the original at any time.
    auto copy=root/(L"core-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(++generation)+L".dll");
    if(!CopyFileW(source.c_str(),copy.c_str(),FALSE))return;
    auto module=LoadLibraryW(copy.c_str());
    auto get=module?(GetCoreFn)GetProcAddress(module,"GetCore"):nullptr;
    const Core* next=get?get(&hostCopy):nullptr;
    if(!next||next->abi!=CORE_ABI){
        fx::note("core %d rejected (abi %u)\n",generation,next?next->abi:0);
        if(module)FreeLibrary(module);
        coreStamp=stamp;return;
    }
    bool reload=core!=nullptr;
    unloadCore(true);
    core=next;coreModule=module;coreStamp=stamp;
    fx::note("core %d %s\n",generation,reload?"reloaded":"loaded");
    // Old private copies of earlier sessions/generations.
    for(auto& e:fs::directory_iterator(root,ec)){
        auto n=e.path().filename().wstring();
        if(n.rfind(L"core-",0)==0&&e.path()!=copy)fs::remove(e.path(),ec);
    }
}
static BOOL WINAPI onSwap(HDC dc){
    if(live){
        try{
            static ULONGLONG next;auto now=GetTickCount64();
            if(now>=next){next=now+1000;loadCore();}
            RECT rc{};if(GetClientRect(WindowFromDC(dc),&rc)&&rc.bottom>0)aspect=float(rc.right)/rc.bottom;
            // Our own overlay sets its color mask itself (and restores it).
            if(core)core->frame(dc);
            // Plugins further down the SwapBuffers chain draw their layers now
            // (MXB-UI draws its HTML interface over the finished frame here):
            // keep color writes off through them while the UI is hidden.
            if(frame3d.hideUi&&want()&&!uiMasked){glColorMask(0,0,0,0);uiMasked=true;}
        }catch(...){}
        frameProj=frameSun=false;sawFrustum=false;
        {static ULONGLONG nl;if(frame3d.hideUi&&GetTickCount64()>nl){nl=GetTickCount64()+3000;seq[seqN]=0;char b[128];sprintf_s(b,"loader: frame calls %s\n",seq);fx::write(b);}}
        seqN=0;
    }
    BOOL ok=present(dc);
    if(uiMasked){glColorMask(1,1,1,1);uiMasked=false;}
    return ok;
}

struct Import{const char* lib;const char* name;void* hook;void** original;void** slot;};
static Import imports[]={
    {"gdi32.dll","SwapBuffers",(void*)onSwap,(void**)&present},
    {"opengl32.dll","glLoadMatrixf",(void*)onLoadMatrix,(void**)&loadMatrix},
    {"opengl32.dll","glMatrixMode",(void*)onMatrixMode,(void**)&matrixMode},
    {"opengl32.dll","glOrtho",(void*)onOrtho,(void**)&ortho},
    {"opengl32.dll","glFrustum",(void*)onFrustum,(void**)&frustum},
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
        static std::wstring rootText=root.wstring();
        hostCopy=host;hostCopy.root=rootText.c_str();
        persist.savedMode=-1;
        bool ok=attach();
        fx::note("MXB FPV Drone loader %s hooks=%d\n",VERSION,int(ok));
        live=ok;
    }catch(...){}
    return 3;    // 10 Hz telemetry: local rider position when no race feed
}
API void Shutdown(){
    if(!live.exchange(false))return;
    unloadCore(false);
    camhook::remove();
    netwatch::stop();
    for(auto& i:imports)if(i.slot)replace(i.slot,i.hook,*i.original);
}
API void EventInit(void* p,int size){netwatch::reset();eventInit(p,size);stage=1;
    {auto& e=race::event;fx::note("EventInit: size=%d rider='%s' trackId='%s' track='%s' server='%s' guid=%s%s\n",size,e.rider,e.trackId,e.track,e.server,e.guid[0]?"ok":"none",size>=720+19?"":" (struct short)");}}
API void EventDeinit(){fx::note("EventDeinit\n");race::reset(true);eventDeinit();stage=0;}
API void RunInit(void*,int){}
API void RunDeinit(){stage=1;}
API void RunStart(){stage=2;}
API void RunStop(){race::reset(false);stage=1;}
API void RunLap(void*,int){}
API void RunSplit(void*,int){}
// MXB-UI calls this after it replaced our files. The core reloads itself when
// fpvdrone_core.dll changes; a new loader (.dlo) needs a restart, which MXB-UI
// already announces for a loaded file it had to rename.
API int MXBUI_UpdateApplied(const char*){return 0;}
