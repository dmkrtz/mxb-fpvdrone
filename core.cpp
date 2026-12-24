// MXB FPV Drone core (mxb_fpvdrone/fpvdrone_core.dll), reloaded by the loader
// while the game runs. Moves the drone, draws HUD and shadow.
#include <windows.h>
#include <psapi.h>
#include <wincodec.h>
#undef small   // (rpcndr.h)
#include <vector>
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
// The loader reads this tag from the core file at load time to report the core's version to MXB-UI (loader.cpp).
extern "C" __declspec(dllexport) const char FPVCORE_TAG[]="FPVCORE-VERSION:" FPV_VERSION ";";
static const Host* H;
static fs::path root;
// The game makes a new GL context when the window mode changes (fullscreen <->
// borderless): every texture / buffer name we hold is then gone or, worse, names one of
// the game's own. gen counts contexts; each owner drops its names when it changes.
namespace glctx{static unsigned gen=1;static HGLRC rc;
    static void check(){HGLRC c=wglGetCurrentContext();if(c&&c!=rc){if(rc)gen++;rc=c;}}}
namespace fx {
static void note(const char* format,...){
    if(!H)return;
    char b[1024];va_list a;va_start(a,format);vsnprintf(b,sizeof b,format,a);va_end(a);H->log(b);
}
}
#include "tune.h"
#include "drone.h"
#include "hud.h"
#include "shadow.h"
#include "model.h"
#include "osd.h"
#include "online.h"
#include "blur.h"
#include "showroom.h"
#include "menufocus.h"
#include "buzz.h"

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
    // Texture state the game may leave behind (seen after switching to borderless: text
    // in stripes, glyphs white): other units still texturing, 3D / cube targets winning
    // over 2D, texgen, a texture matrix. All of it is in the pushed attributes / matrix.
    for(int u2=7;u2>=0;u2--){activeTex(0x84C0+u2);glDisable(GL_TEXTURE_1D);glDisable(GL_TEXTURE_2D);glDisable(0x806F);glDisable(0x8513);
        glDisable(GL_TEXTURE_GEN_S);glDisable(GL_TEXTURE_GEN_T);glDisable(GL_TEXTURE_GEN_R);glDisable(GL_TEXTURE_GEN_Q);}
    glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();glMatrixMode(GL_MODELVIEW);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    if(drone::enabled){try{blur::draw(rc.right,rc.bottom);}catch(...){}   // motion blur of the finished picture (mb_on), before the drone and the OSD
    try{shadow::draw();}catch(...){}
    try{model::draw();}catch(...){}
    try{model::aimCross();}catch(...){}}
    try{showroom::drawRide();}catch(...){}   // alpha.7.2-led.2: own drone beside the own rider (show_ride)
    try{online::draw();}catch(...){}   // other players' drones: also while riding / spectating (game camera)
    glEnable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDepthMask(0);
    try{osd::draw(vp);}catch(...){}   // (honours H itself: the signal break-up always shows)
    if(!menufocus::on())try{osd::designPreview(vp);}catch(...){}   // (up close in the menu the drone itself is the preview)
    if(!showroom::menuScene()&&tune::barPage!=0)try{osd::menuShowroom(vp);}catch(...){}
    try{osd::controllerPreview(vp);}catch(...){}
    try{osd::quickMenuDraw(vp);}catch(...){}   // (alpha.6: also with the OSD hidden or the Action view clean; never touches the OSD setting)
    if(!drone::hideHud&&drone::view!=2&&drone::enabled)try{hud::draw(vp);}catch(...){}
    activeTex(0x84C0);glMatrixMode(GL_TEXTURE);glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glPopAttrib();
    glBindTexture(GL_TEXTURE_2D,tex);if(bindSampler)bindSampler(0,sampler);activeTex(unit);
    bindFb(0x8D40,fb);useProgram(prog);
}
// State handed over across a reload.
static bool restorePending;
#include "hwwatch.h"
static void detach(){
    menufocus::stop();
    online::stop();
    buzz::stop();
    fovmem::restore();
    zbuf::release();
    tune::shutdown();
    hwwatch::arm(false);if(hwwatch::veh){RemoveVectoredExceptionHandler(hwwatch::veh);hwwatch::veh=nullptr;}
    auto& p=*H->persist;
    p.valid=true;p.enabled=drone::enabled;p.hideHud=drone::hideHud;
    memcpy(p.eye,drone::eye,sizeof p.eye);p.heading=drone::body.yaw;p.pitch=drone::pitch;p.bank=drone::bank;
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
    memcpy(drone::eye,p.eye,sizeof p.eye);drone::resetRig(p.heading);drone::pitch=p.pitch;drone::bank=p.bank;
    memcpy(drone::velocity,p.velocity,sizeof p.velocity);
    chase::useLine=p.useLine;chase::offSide=p.offSide;chase::offUp=p.offUp;chase::offFar=p.offFar;
    if(p.chaseMode){
        for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==p.chaseId){
            auto& r=chase::frame.riders[i];
            chase::id=r.id;chase::mode=p.chaseMode;chase::prev=chase::aim=chase::point(r);
            chase::baseY=chase::lookY=chase::aim.y;chase::bearing=drone::body.yaw;chase::stamp=chase::frame.stamp;
        }
    }
    fx::note("core: drone state restored (chase mode %d)\n",chase::mode);
}
static void frameInner(HDC dc);
// Frame rate and the time the drone itself takes, every 5 s (also with the drone off).
static void frame(HDC dc){
    {unsigned g0=glctx::gen;glctx::check();if(glctx::gen!=g0)fx::note("gl: new context (window mode changed?) - textures and buffers are made again\n");}
    LARGE_INTEGER a,b,f;QueryPerformanceCounter(&a);
    frameInner(dc);
    hwwatch::tick();
    tune::tick();
    try{online::tick();}catch(...){}
    QueryPerformanceCounter(&b);QueryPerformanceFrequency(&f);
    static double spent,worst,since;static int n;
    double ms=double(b.QuadPart-a.QuadPart)*1000/f.QuadPart;spent+=ms;worst=std::max(worst,ms);n++;
    double now=double(b.QuadPart)/f.QuadPart;if(since==0)since=now;
    if(now-since>=5){fx::note("perf: %.0f fps, drone %s, drone code %.2f ms/frame (worst %.1f), depth %.3f ms/frame (%d reads, %d skipped, %d dropped), sound %.3f ms/frame\n",n/(now-since),drone::enabled?"on":"off",spent/n,worst,zbuf::ms/n,zbuf::reads,zbuf::skipped,zbuf::dropped,buzz::ms/n);
        spent=worst=0;n=0;since=now;zbuf::ms=0;buzz::ms=0;zbuf::reads=zbuf::skipped=zbuf::dropped=0;}
}
static void frameInner(HDC dc){
    if(restorePending){chase::sample();restore();restorePending=false;}
    // The depth buffer now holds the frame drawn with last frame's drone camera.
    if(drone::enabled){static ULONGLONG n3;if(GetTickCount64()>n3){n3=GetTickCount64()+3000;auto& g=H->camera->game;
        fx::note("cams: drone %.3f %.3f %.3f game %.3f %.3f %.3f\n",drone::eye[0],drone::eye[1],drone::eye[2],g[3],g[7],g[11]);
        for(int i=0;i<chase::frame.count&&i<6;i++){auto& r=chase::frame.riders[i];fx::note("rider %d %.4f %.4f %.4f\n",r.id,r.x,r.y,r.z);}}}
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
            // How much depth is needed: nothing new while the view stands still (the surfaces
            // are static), every 4th frame where the centerline already gives the floor,
            // every 2nd frame elsewhere. The readback itself never waits for the GPU.
            static float lastView[16],lastEye[3];
            bool moved=memcmp(lastView,drone::glView,sizeof lastView)!=0||memcmp(lastEye,drone::eye,sizeof lastEye)!=0;
            memcpy(lastView,drone::glView,sizeof lastView);memcpy(lastEye,drone::eye,sizeof lastEye);
            float lh=0;int every=(ground::lineHeight&&ground::lineHeight(drone::eye[0],drone::eye[2],6.f,lh))?4:2;
            zbuf::sample(drone::glView,H->frame3d->proj,rc.right,rc.bottom,drone::eye,moved?every:1000000);   // standing still: only collects what is in flight
            bindFb(0x8CA8,fb);
            static ULONGLONG next;if(GetTickCount64()>next){next=GetTickCount64()+700;
                fx::note("depth: %d/%d hits, %zu cells eye.y=%.2f pitch=%.2f | low z=%.6f y=%.2f d=%.1f | mid z=%.6f y=%.2f d=%.1f | top z=%.6f y=%.2f d=%.1f | floor=%.2f overhangs=%u\n",zbuf::hits,zbuf::samples,zbuf::surf.size(),drone::eye[1],drone::pitch,zbuf::dbg[0][0],zbuf::dbg[0][1],zbuf::dbg[0][2],zbuf::dbg[1][0],zbuf::dbg[1][1],zbuf::dbg[1][2],zbuf::dbg[2][0],zbuf::dbg[2][1],zbuf::dbg[2][2],ground::floorAt(drone::eye[0],drone::eye[2]),ground::overhangs);}
        }
    }
    if(!drone::enabled)zbuf::release();   // drone off: no depth readback, every pixel buffer and fence freed
    memcpy(drone::drawnView,drone::glView,sizeof drone::drawnView);   // what is on screen now
    memcpy(drone::drawn,drone::eye,12);drone::drawn[3]=drone::body.yaw;drone::drawn[4]=drone::bank;drone::drawn[5]=drone::bodyTilt;
    drone::drawnCam[0]=drone::gim.pan/rig::DEG;drone::drawnCam[1]=rig::modelTilt(acro::active,tune::g("uptilt"),drone::pitch,drone::bodyTilt);
    drone::drawnActOn=tune::g("action_gimbal")>.5f&&!acro::active;drone::drawnAct[0]=drone::act.g.pan/rig::DEG;drone::drawnAct[1]=rig::modelTilt(false,0.f,drone::act.pitch,drone::bodyTilt);
    memcpy(drone::drawnBody,acro::R,sizeof drone::drawnBody);drone::drawnAcro=acro::active;
    online::sceneSeen=H->camera->gameValid||drone::enabled||menufocus::on();   // (drone::frame clears gameValid while the drone is off)
    menufocus::tick();   // alpha.7.2-led.19: the drone button of MXB-UI's menu bar (camera glide, circling, depth of field)
    drone::frame(dc);
    buzz::update();
    // (also for 0.7 s after the video signal was lost: the break-up fades out)
    if(drone::enabled){checkBlocked();overlay(dc);}else if((drone::crtEnd&&GetTickCount64()-drone::crtEnd<800)||tune::designPage||online::wantsOverlay()||showroom::rideOn()||showroom::menuScene()||osd::menuShowroomOn())overlay(dc);
}
static void shutdown(){menufocus::stop();online::stop();fovmem::restore();drone::shutdown();buzz::stop();}
static bool enabled(){return drone::enabled;}
static Core core={CORE_ABI,frame,detach,shutdown,enabled};
extern "C" __declspec(dllexport) const Core* GetCore(const Host* host){
    if(!host||(host->abi!=CORE_ABI&&host->abi!=7&&host->abi!=6&&host->abi!=5&&host->abi!=4&&host->abi!=3))return nullptr;
    core.abi=host->abi;   // an older loader keeps working: 7 online without the server address (room by name), 6 without online (no event data), 5 without the spectate selection, 4 without the game FOV (frustum scaling), 3 without FOV control
    H=host;root=host->root;tune::load(root);tune::loadModelFile();tune::loadLanguage();restorePending=true;ground::lineHeight=chase::lineHeight;
    fx::note("core %s (%s) build %s %s\n",FPV_VERSION,FPV_BUILD_LABEL,__DATE__,__TIME__);
    return &core;
}
