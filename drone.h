#pragma once
#include "qmenu.h"
#include "resume.h"
#include "handover.h"
#include "input.h"
#include "spatial.h"
#include "ground.h"
#include "chase.h"
#include "acro.h"
#include "fovmem.h"
#include "replaycam.h"
#include "state.h"
#include "rig.h"
// Free flight, lock and follower. The game renders the main pass from the drone
// through camhook; this file only moves the drone and builds its camera matrix.
namespace drone {
static float lens[16];
static bool enabled,init,hideHud,thirdPerson,wpOn;
// Views: 0 FPV, 1 3rd (chase camera behind the quad), 2 Action (a bit higher, own tilt, no OSD),
// 3 Top Down (from above, for landing: Angle self-level + altitude hold). thirdPerson = the quad is drawn (views 1 and 3).
static int view;static bool tdHad,panUsed;static ULONGLONG infoUntil;static bool infoPending;   // infoUntil: show the "controls changed" note until then
static const wchar_t* viewShort(int v){static const wchar_t* n[]={L"1ST",L"3RD",L"ACT",L"TOP"};return n[v&3];}
static const wchar_t* viewName(int v){static const wchar_t* n[]={L"FPV",L"3rd person",L"Action cam",L"Top down"};return n[v&3];}
// alpha.6.1: the name the pilot reads: an Action camera without its own gimbal is fixed to the body (a GoPro), say so
static const wchar_t* viewLabel(int v){return (v&3)==2&&tune::g("action_gimbal")<=.5f?L"Action (body fixed)":viewName(v);}

static bool landing;static int landPh;static float landPos[3];   // "land here" (Select hold / T) in acro
static float fovK=1;static float fovView[4]={1,1,1,1};   // every view keeps its own zoom
static int nextViewId(int v){static const int order[]={0,2,1,3};for(int i=0;i<4;i++)if(order[i]==(v&3))return order[(i+1)&3];return 0;}   // FPV -> Action -> 3rd person -> Top Down (alpha.4 playtest)
static void nextView(){fovView[view]=fovK;view=nextViewId(view);fovK=fovView[view];thirdPerson=view==1||view==3;fx::note("view: %ls\n",viewName(view));}
static int wpAt;static float wpPos[3],wpHead,wpPitch;
struct Saved{bool set;float p[3],h,pt;};static Saved saved[5];
static float drawn[6],drawnCam[2],bodyTilt,camEye[3],drawnBody[9];static bool drawnAcro;   // drawn: drone pose of the image on screen (model.h); drawnCam: FPV part pan / tilt relative to the body (deg)
static float eye[3],pitch,bank,velocity[3],accel[3],camera[16];
// 1.4 alpha.3 (rig.h): the old `heading` is split. ref = the direction the stick moves the drone in, body = where the quad
// points (model, shadow, sound, relay, 3rd / Action / Top Down), gim = the FPV camera relative to the body. pitch is the look
// pitch of the camera (Stabilized), unchanged.
// alpha.4: cam = the FPV camera (gimbal, look pitch, assist, framing), act = the optional independent Action camera gimbal.
static rig::Ref ref;static rig::Body body;static rig::CamState cam,act;static rig::Gimbal& gim=cam.g;
static rig::Subj subj;static float tlDx,tlDz,tlSpeed,tlPx,tlPz;static bool tlPOk;   // Subject Relative: drone-to-rider (horizontal), the rider's smoothed speed
static rig::Tracker trk;static int tlId=-1;static float tlLost;static bool tlHave;   // Target Lock in manual flight: the tracked rider, the time he has been gone, tracker valid
static rig::Body fbase;static float watchHome;static int modePrev;   // Follow: preferred body heading (movement direction); Watch: the heading it started with
static float drawnAct[2];static bool drawnActOn;   // the Action camera part on the drawn model: gimbal pan / tilt (deg), gimbal on
static rig::Align aln;static bool alignOn,alignAble,zoomEase;   // alpha.5d: body offset from the reference (align to the target), an alignment is running, it can be started now (Modern, manual Target Lock, Subject Relative), Reset Shot eases the zoom back
static float turnIdle=1e9f;   // seconds since the last explicit turn (Movement Direction rests HOLD_AFTER after it)
static bool mdActive;         // Movement Direction steers the body this frame (Stabilized, manual, Free Look)
static float camYaw(){return acro::active?body.yaw:rig::wrap(body.yaw+gim.pan);}   // world yaw of the FPV camera
static void resetCams(float yaw){cam=rig::CamState{};act=rig::CamState{};rig::resetGimbal(cam.g,yaw);rig::resetGimbal(act.g,yaw);rig::resetTracker(trk);rig::resetSubj(subj);tlPOk=false;tlSpeed=0;tlId=-1;tlLost=0;tlHave=false;rig::resetBody(fbase,yaw);watchHome=yaw;modePrev=0;drawnAct[0]=drawnAct[1]=0;aln=rig::Align{};alignOn=false;zoomEase=false;}
static void resetRig(float yaw){rig::resetRef(ref,yaw);rig::resetBody(body,yaw);resetCams(yaw);turnIdle=1e9f;mdActive=false;}
static float agl=-1;static bool aglEst;
// Video link: full inside the track area, fading over "range" metres outside it;
// at zero the picture breaks up (osd.h draws the static) and the drone mode ends.
static float signal=1,crt;static ULONGLONG crtEnd;   // height over the ground for the OSD (-1 unknown; aglEst: from the last known ground)
// camera[] is in the game's convention (row 2 = forward). OpenGL looks down -z:
// glView = camera with row 2 negated - for unprojecting the depth buffer and for
// drawing our own things (shadow) into the game's 3D view.
static float glView[16],drawnView[16];   // drawnView: the view the current image was drawn with
static HMODULE input;
using Read=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
static Read readPad;
static int pad=-1;
static bool down(int key){return (GetAsyncKeyState(key)&0x8000)!=0;}
static float axis(SHORT value){return input::axis(value);}   // (the curve lives in the input layer)
static float trigger(BYTE value){return input::triggerC(value,input::g_cal.safe().dzT);}   // (alpha.5f: the trigger dead zone of the settings; default = 1.3.2)
static state::State st;   // separate state axes (state.h), derived every frame from the variables below; informational in alpha.2
static input::Layer inp;   // the input layer (input_core.h): bindings + detectors; everything below reads its Frame
// Replays / spectating: the game's replay overlay is hidden with Space; do that
// for the player when the drone starts there, and bring it back on exit.
static bool hidReplayUi;
// The game polls the keyboard once per frame, so hold the key for ~100 ms.
static ULONGLONG spaceUp;
static void sendSpace(bool up){
    INPUT i={};i.type=INPUT_KEYBOARD;i.ki.wScan=0x39;i.ki.dwFlags=KEYEVENTF_SCANCODE|(up?KEYEVENTF_KEYUP:0);
    SendInput(1,&i,sizeof i);
}
static void tapSpace(){sendSpace(false);spaceUp=GetTickCount64()+100;}
static void releaseSpace(){if(spaceUp&&GetTickCount64()>=spaceUp){sendSpace(true);spaceUp=0;}}
static bool menuReplay(){return *H->stage==0&&chase::frame.count>0;}
// alpha.6: Quick Menu state (the menu itself is below, before controls())
static qm::Menu menu;static std::vector<qm::Page> menuView;   // menuView: the pages as of the last menu frame (what osd.h draws)
static input::HintDevice hintDevice;
static bool menuHold,menuByPad,menuHintPad;                      // menuHold: Acro manual - Emergency Hover is held while the menu is open and until the throttle is back to neutral
static ho::Duo hoS;static int hoFrame;   // alpha.6.1c: leaving Watch / Follow: the view stays, the body turns to it (handover.h)
static resume::Guard guardK;static resume::Keeper resumeK;   // alpha.6.1c: a drone that a session change switched off comes back by itself (resume.h)
static std::string eventKey(){if(H&&H->abi>=7&&H->event){char b[300];snprintf(b,sizeof b,"%s|%s|%s",H->event->trackId,H->event->track,H->event->server);return b;}return "";}
static std::string menuMsg;static float menuMsgT;    // a short message at the foot of the menu (a handoff that did not happen, ...)
static int menuPick=-1,menuPref=-1,menuHand;static float menuHandT;   // a rider chosen in the menu; a pending MXB-UI hand-off (1 asked, 2 ok)
static struct{int buttons=0,delay=0;bool target=false;}menuBtn;   // chase buttons to issue (bit0 lock = Follow / release, bit1 follow = Watch / switch), after the settings took effect
static bool mShot,mVp,mRecenter,mZero,mLine;          // one-frame requests of menu items (Reset Shot, next viewpoint, recenter camera, reset follow offset, centerline)
static void toggle(bool on){
    tune::set("pan",0.f,false);resetCams(body.yaw);inp.resetToggles();
    menu.closeMenu();menuHold=false;menuBtn=decltype(menuBtn){};menuPick=menuPref=-1;menuHand=0;   // (a toggled Boost does not survive a switch off / on)
    if(on&&tune::infoSeen<131)infoPending=true;   // shown (8 s) and marked as seen when the HUD really draws it
    // Replay / spectate overlay: the game toggles it with Space. Until the loader's
    // UI hiding catches the overlay, press Space for it (as before).
    auto replayUi=[&](bool on_){
        if(on_&&(*H->stage==1||menuReplay())&&GetForegroundWindow()){tapSpace();hidReplayUi=true;fx::note("drone in replay/spectate: Space for the replay UI\n");}
        else if(!on_&&hidReplayUi){tapSpace();hidReplayUi=false;}};
    // Stage 0 is the menu - but a replay opened from the main menu also runs without
    // an event (no EventInit): riders in the race feed tell it apart.
    if(on&&*H->stage==0&&!menuReplay()){fx::note("drone: no event loaded (menu) - not started\n");return;}
    if(on&&menuReplay())fx::note("drone: replay from the main menu\n");
    int polls=H->padRoute(on);
    if(on && polls<0){fx::note("drone disabled: XInput routing unavailable\n");return;}
    // Camera mode exe+0x3df798: 0 static onboard, 1 helmet, 2 external.
    // Onboard modes skip body, helmet, swingarm, chain and rear wheel, so force external.
    {int& savedMode=H->persist->savedMode;auto mode=(int*)((BYTE*)GetModuleHandleW(nullptr)+0x3df798);
     if(on&&savedMode<0&&*mode>=0&&*mode<=2){savedMode=*mode;*mode=2;fx::note("drone camera mode %d -> 2\n",savedMode);}
     else if(!on&&savedMode>=0){*mode=savedMode;fx::note("drone camera mode restored %d\n",savedMode);savedMode=-1;}}
    if(on){replaycam::reset();replaycam::start(*H->stage==1||menuReplay());}   // before Space hides the replay UI
    if(!on){replaycam::restore();fovmem::restore();spatial::restore();H->camera->override_=false;}
    else if(!H->camInstall()){H->padRoute(0);fx::note("drone disabled: camera hook unavailable\n");return;}
    chase::reset();chase::autoStart=on;chase::autoWait=0;acro::active=false;enabled=on;if(tune::uiSwitch())tune::hideUi(on);else replayUi(on);init=false;bank=0;memset(velocity,0,sizeof velocity);memset(accel,0,sizeof accel);
    fx::note("drone on=%d suppressed=%d\n",int(on),polls);
}
static void shutdown(){
    if(enabled)toggle(false);
    if(input)FreeLibrary(input);
}
// Select hold / T: land where the camera looks - the first ground along the view ray
// (up to 300 m). Free flight flies there as a viewpoint and settles just above it,
// acro flies over the spot level and sinks onto it (acro.h hover).
// The ground point along the view ray (2 m steps to 300 m, then halved 6 times).
// Along the camera on screen (view, pan, tilt and camera origin included). Third person: from the chase camera through the
// middle of the picture (the drone's own camera mostly looks up there - no ground).
static bool aimGround(float* p){
    const float hy=camYaw();float d[3]={sinf(hy)*cosf(pitch),sinf(pitch),cosf(hy)*cosf(pitch)},o[3]={eye[0],eye[1],eye[2]};
    {float z[3]={camera[2],camera[6],camera[10]},l=sqrtf(z[0]*z[0]+z[1]*z[1]+z[2]*z[2]);   // the camera that is on screen (any view, with pan / tilt / its own origin)
        if(l>.5f)for(int i=0;i<3;i++){d[i]=z[i]/l;o[i]=camEye[i];}}
    auto below=[&](float t,float* q){for(int i=0;i<3;i++)q[i]=o[i]+d[i]*t;float fl=ground::floorAt(q[0],q[2])-.3f;return fl>-1e8f&&q[1]<=fl;};   // (floorAt is the drone's floor, 0.3 m up)
    float q[3],t0=2;for(float t=3;t<300;t+=2){if(below(t,q)){float a=t0,b=t;for(int k=0;k<6;k++){float m=(a+b)/2;if(below(m,q))b=m;else a=m;}
        below(b,p);p[1]=ground::floorAt(p[0],p[2])-.3f;return true;}t0=t;}
    return false;
}
// aimPos: where the camera looks on the ground (3D cross, model.h). selHeld: Select down
// (aiming a landing). freeLand: free-flight landing under way. landedMark: acro landed
// by "land here" - the cross stays until take-off.
static bool aimOk,selHeld,freeLand,landedMark;static float aimPos[3];static ULONGLONG landDoneT;   // landDoneT: touch-down (the cross fades 1 s later)
static void landHere(){
    if(chase::mode){fx::note("land: let the rider go first\n");return;}
    float p[3];if(!aimGround(p)){fx::note("land: no ground in view\n");return;}
    landDoneT=0;memcpy(landPos,p,12);fx::note("land here: %.0f %.0f %.0f (%.0f m)\n",p[0],p[1],p[2],sqrtf((p[0]-eye[0])*(p[0]-eye[0])+(p[2]-eye[2])*(p[2]-eye[2])));
    if(acro::active){landing=true;landPh=0;return;}
    wpPos[0]=p[0];wpPos[1]=p[1]+.65f;wpPos[2]=p[2];wpHead=camYaw();wpPitch=-.12f;wpOn=true;wpAt=0;freeLand=true;
}
static void syncState(){
    state::Legacy l;l.chaseMode=chase::mode;l.landing=landing;l.freeLand=freeLand;l.acroActive=acro::active;l.fmode=tune::fmode;l.view=view;l.layout=tune::layout;l.cinema=tune::g("cinema")>.5f;
    state::Settings s;s.ccManual=int(tune::g("cc_manual"));s.ccAuto=int(tune::g("cc_auto"));s.bodyHeading=int(tune::g("body_heading"));s.returnManual=int(tune::g("return_manual"));s.returnAuto=int(tune::g("return_auto"));s.actionGimbal=tune::g("action_gimbal")>.5f;
    auto n=state::derive(l,s);
    if(memcmp(&n,&st,sizeof n)){   // log a change, at most 4 lines a second (a flapping state must not flood the log)
        static ULONGLONG nextLog;static int quiet;auto now=GetTickCount64();st=n;
        if(now>=nextLog){nextLog=now+250;fx::note("state: fm %d ap %d cc %d view %d%s%s\n",int(st.fm),int(st.ap),int(st.cc),int(st.cv),state::valid(st,acro::active)?"":" INVALID",quiet?" (more changes skipped)":"");quiet=0;}
        else quiet=1;}
}
// Camera control (alpha.4): the live control of the FPV camera. Acro is rigid on the frame (Fixed). Follow / Watch: cc_auto.
static rig::CC ccNow(){if(acro::active)return rig::CC::Fixed;return rig::CC(std::clamp(int(tune::g(chase::mode?"cc_auto":"cc_manual")+.5f),0,2));}
static rig::Ret retNow(rig::CC c){
    const bool lock=c==rig::CC::TargetLock;
    const char* id=chase::mode==0?(lock?"ret_stab_lock":"ret_stab_free"):chase::mode==1?(lock?"ret_watch_lock":"ret_watch_free"):(lock?"ret_follow_lock":"ret_follow_free");
    return rig::Ret(std::clamp(int(tune::g(id)+.5f),0,2));}
// Horizon stabilization (0-100 %) of what is on screen: the Action view has its own value, acro and the three Stabilized states too.
static float hzPct(){return tune::g(view==2?"hz_action":acro::active?"hz_acro":chase::mode==2?"hz_follow":chase::mode==1?"hz_watch":"hz_stab");}
// Manual Target Lock without a rider: the OSD says so (osd.h).
static bool noTarget(){return enabled&&chase::mode==0&&!acro::active&&ccNow()==rig::CC::TargetLock&&!tlHave;}
static int ccBeforeTL;   // the manual camera control before Target Lock was switched on (Modern B goes back to it)
static bool panLimitOn;   // the picture shows PAN LIMIT (the rider needs more than the limit; the body turns in Follow / Watch)
// ======================= alpha.6: Quick Menu ========================================================================================================
// A feature of the drone: it works with MXB-UI absent, old or broken (the model is qmenu.h, the settings are tune.h, the drawing osd.h). MXB-UI, when it is
// there and offers API 4, only adds the optional "Open the settings window" entry and tells the drone when it owns the keyboard / pad (tune::uiCapture).
static std::string wide2utf8(const wchar_t* w){std::string o;for(;*w;w++)o+=*w<128?char(*w):'?';return o;}
static std::string riderText(int id,int pos){
    char n[128]{};std::string t;if(pos>0)t="P"+std::to_string(pos)+"  ";t+="#"+std::to_string(id);
    if(H&&H->riderName&&H->riderName(id,n,sizeof n)&&n[0]){t+=" ";t+=n;}return t;}
static bool riderOk(int id){if(id<0)return false;for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==id&&chase::valid(chase::frame.riders[i]))return true;return false;}
static int nearestRider(){float best=1e30f;int id=-1;for(int i=0;i<chase::frame.count;i++){auto& r=chase::frame.riders[i];if(!chase::valid(r))continue;auto q=chase::point(r);float dx=q.x-eye[0],dy=q.y-eye[1],dz=q.z-eye[2],d=dx*dx+dy*dy+dz*dz;if(d<best){best=d;id=r.id;}}return id;}
static qm::Env menuEnv(){
    qm::Env e;
    for(auto& p:tune::ps){e.v[p.id]=p.v;if(p.mx>p.mn&&strcmp(p.page,"hidden")){qm::Meta m;m.label=p.label;m.fmt=p.fmt;m.mn=p.mn;m.mx=p.mx;m.st=p.st;e.meta[p.id]=m;}}
    {qm::Meta m;m.label="Volume";m.fmt="%.0f %%";m.mn=0;m.mx=100;m.st=5;e.meta["sound_vol"]=m;}
    e.v["osd"]=tune::osdOn;e.v["sound_on"]=tune::soundOn;e.v["sound_vol"]=std::round(tune::soundVol*100);e.v["fmode"]=float(tune::fmode);e.v["layout"]=float(tune::layout);e.v["thr_in"]=float(tune::thrIn);
    e.v["inv_pitch"]=tune::invPitch;e.v["air_mode"]=tune::airMode;e.v["alt_hold"]=tune::altHold;e.v["turtle"]=tune::turtle;e.v["hud_visible"]=!hideHud;
    {static const int vk[]={0,0x2D,0x2E,0x09,0x79,0x7A,0x7B};int k=int(tune::g("key_menu")+.5f),ix=0;for(int i=0;i<7;i++)if(vk[i]==k)ix=i;e.v["menu_key"]=float(ix);}
    e.v["online"]=tune::onlineOn;e.v["preset"]=float(tune::preset);e.v["pilot"]=float(tune::pilot);
    for(auto& o:tune::dopts)e.v[o.id]=float(*o.v);
    e.onlineStatus=tune::statusText(tune::onlineMsg);e.modelActive=rtmodel::active;if(rtmodel::active)e.modelName=rtmodel::cur.name;
    e.chase=chase::mode;e.acro=acro::active;e.haveCustom=tune::haveCustom;e.customOn=tune::customOn;
    e.modern=inp.scheme==input::Scheme::Modern||input::g_cal.single;
    e.viewName=wide2utf8(viewLabel(view));
    e.uiHandoff=tune::uiCanOpen();e.uiKey=tune::uiSettingsKey();
    e.rider=chase::mode?chase::id:chase::preferId;
    if(menu.pageId()=="riders"){
        std::vector<int> order;for(int i=0;i<chase::frame.count;i++)if(chase::valid(chase::frame.riders[i]))order.push_back(i);
        std::sort(order.begin(),order.end(),[](int a,int b){return chase::raceDist(chase::frame.riders[a])>chase::raceDist(chase::frame.riders[b]);});
        int pos=0;for(int i:order){pos++;qm::RiderE r;r.id=chase::frame.riders[i].id;r.label=riderText(r.id,pos);e.riders.push_back(r);}}
    else if(e.rider>=0){qm::RiderE r;r.id=e.rider;r.label=riderText(e.rider,0);e.riders.push_back(r);}
    if(menu.pageId()=="controls")e.controls=qm::controlsLines(e.modern,input::g_cal.single,acro::active&&chase::mode==0,chase::mode,true,true);
    return e;
}
static void menuOpen(bool byPad){
    if(!enabled||!init||menu.open)return;
    menu.openMenu();menuByPad=byPad;menuHintPad=byPad;menuMsg.clear();menuHold=acro::active&&chase::mode==0;inp.cancel(true,true);fx::note("quick menu opened\n");
}
static void menuClose(){
    if(!menu.open)return;menu.closeMenu();menuView.clear();menuHand=0;menuMsgT=0;inp.cancel(true,true);fx::note("quick menu closed\n");   // whatever is held must be let go before it counts again
}
static void menuModePlan(qm::Op want){
    const qm::Plan pl=qm::plan(want,chase::mode);if(!pl.ok)return;
    int pick=-1;
    if(pl.needTarget&&chase::mode==0&&!riderOk(chase::preferId)){pick=nearestRider();if(pick<0){menuMsg="No rider to follow yet";return;}}   // no target: nothing is changed
    if(pl.custom){if(!tune::menuCustom())menuMsg="No custom set-up saved yet";}
    else{
        if(pl.fmode>=0)tune::menuMode(pl.fmode);
        if(pl.ccManual==2){const int b=int(tune::g("cc_manual")+.5f);if(b!=2)ccBeforeTL=b;}
        if(pl.ccManual>=0)tune::menuSet("cc_manual",float(pl.ccManual));
        if(pl.shot>=0)tune::menuSet("shot_preset",float(pl.shot));
    }
    menuBtn.buttons=pl.buttons;menuBtn.delay=2;menuBtn.target=pl.needTarget;
    if(pick>=0){menuPick=pick;menuPref=pick;}
}
static void menuExec(const std::vector<qm::Cmd>& cmds){
    for(auto& c:cmds){
        if(c.t==qm::Cmd::CLOSE){menuClose();return;}
        if(c.t==qm::Cmd::OPEN_UI){
            if(tune::uiOpen()){menuHand=1;menuHandT=0;}else{menuMsg="MXB-UI cannot open its window now: use these pages";}
            continue;}
        if(c.t==qm::Cmd::SET){
            if(c.id=="hud_visible"){hideHud=!(c.v>.5f);continue;}
            if(c.id=="fmode"){const int v=int(c.v+.5f);if(v>0&&chase::mode!=0)menuModePlan(v==1?qm::OP_ACRO:v==2?qm::OP_ANGLE:v==3?qm::OP_HORIZON:qm::OP_TRAINER);else tune::menuMode(v);continue;}
            if(c.id=="cc_manual"&&int(c.v+.5f)==2){const int b=int(tune::g("cc_manual")+.5f);if(b!=2)ccBeforeTL=b;}   // B (release Target Lock) goes back to what it was
            if(!tune::menuSet(c.id.c_str(),c.v))fx::note("quick menu: unknown setting %s\n",c.id.c_str());
            continue;}
        const std::string& id=c.id;
        if(tune::menuPress(id.c_str())){menuMsg=tune::ioMsg;menuMsgT=0;continue;}   // (Settings: share codes, Studio drone, reset to preset)
        if(id.rfind("op:",0)==0){menuModePlan(qm::Op(atoi(id.c_str()+3)));}
        else if(id.rfind("pick:",0)==0){menuPick=atoi(id.c_str()+5);menuPref=menuPick;}
        else if(id=="reset_shot")mShot=true;
        else if(id=="vp_next")mVp=true;
        else if(id=="view")nextView();
        else if(id=="recenter")mRecenter=true;
        else if(id=="reset_zoom"){fovView[view]=1.f;zoomEase=true;}
        else if(id=="reset_follow")mZero=true;
        else if(id=="line")mLine=true;
        else if(id=="land"){menuClose();landHere();return;}
    }
}
// One frame of the menu: its own input (the layer is not read meanwhile), the MXB-UI hand-off, the emergency hover handover.
static void menuFrame(const input::Raw& raw,float dt,const input::Layer::Global& gl){
    if(!menuMsg.empty()&&menuMsgT<=0)menuMsgT=4.f;                  // a message stays for 4 s
    if(menuMsgT>0&&(menuMsgT-=dt)<=0)menuMsg.clear();
    if(menuHand==1){   // verify a hand-off: the host's window must really be open on the drone's page, else the drone's pages stay and say so
        menuHandT+=dt;bool mine=false;
        if(tune::uiWindow(&mine)&&mine){menuHand=2;menuClose();}
        else if(menuHandT>1.5f){menuHand=0;menuMsg="MXB-UI did not open its window: use these pages";}}
    if(menuHand==2){bool mine=false;if(!tune::uiWindow(&mine)||!mine)menuHand=0;}   // the host's window closed again: back to normal
    if(!menu.open)return;
    if(!raw.focused||(menuByPad&&!raw.padOk)){menuClose();return;}   // focus loss / controller gone: the menu closes, flight is the player's again (held buttons must be let go)
    if(gl.toggle||gl.f6Hold){menuClose();return;}                  // F6 (tap or hold) closes it
    input::Raw r=raw;
    qm::Held h;
    h.up=(r.buttons&input::P_UP)||r.key[input::K_UP];h.down=(r.buttons&input::P_DOWN)||r.key[input::K_DOWN];
    h.left=(r.buttons&input::P_LEFT)||r.key[input::K_LEFT];h.right=(r.buttons&input::P_RIGHT)||r.key[input::K_RIGHT];
    h.confirm=(r.buttons&input::P_A)||r.key[input::K_ENTER];h.back=(r.buttons&input::P_B)||r.key[input::K_ESC]||r.key[input::K_BACK];   // alpha.6.1: Backspace = one level back (closes at the first level)
    h.close=(r.buttons&(input::P_BACK|input::P_START))||r.keyMenu;
    {   // alpha.6.1: the footer shows the keys of the device used last
        static uint16_t pb;static bool pk[input::K_COUNT];static int16_t ps[4];bool padAct=r.buttons!=pb||std::abs(int(r.lx)-ps[0])>9000||std::abs(int(r.ly)-ps[1])>9000||std::abs(int(r.rx)-ps[2])>9000||std::abs(int(r.ry)-ps[3])>9000,keyAct=false;
        for(int k=0;k<input::K_COUNT;k++){if(r.key[k]&&!pk[k])keyAct=true;pk[k]=r.key[k];}
        pb=r.buttons;ps[0]=r.lx;ps[1]=r.ly;ps[2]=r.rx;ps[3]=r.ry;
        if(keyAct)menuHintPad=false;else if(padAct&&r.padOk)menuHintPad=true;}
    const qm::Env e=menuEnv();
    menuView=qm::pages(e);
    menuExec(menu.update(h,dt,e));
}
static void controls(HDC dc,bool track){
    static ULONGLONG scan;
    const float dt=input::tick();   // QPC frame time (input.h), clamped like 1.3.2
    input::Raw raw;raw.focused=GetForegroundWindow()==WindowFromDC(dc);
    input::sampleKeys(raw,false);   // F6 and Esc only until the drone flies
    // alpha.6: MXB-UI (API 4) says when it has the keyboard / pad (its window, the chat): the drone's own input - also F6 and Esc - waits meanwhile. Without a host: 0.
    const int cap=tune::uiCapture();
    if(cap&MXBUI_CAPTURE_KEYS){raw.key[input::K_F6]=raw.key[input::K_ESC]=false;}
    // F6: inactive = on at the press; active = a tap switches off on release, a hold (0.5 s) opens the Quick Menu once (and never toggles on release)
    const auto gl0=inp.globalActive(raw,dt,enabled&&init&&!menu.open);
    static bool escBlock;if(menu.open&&gl0.esc)escBlock=true;else if(!gl0.esc)escBlock=false;   // Esc that closed the menu must not also switch the drone off
    input::Layer::Global gl=gl0;gl.esc=gl0.esc&&!escBlock&&!menu.open;
    if(!enabled&&(gl.esc||gl.toggle))resumeK.disarm();
    if(gl.toggle&&track&&!menu.open){toggle(!enabled);resumeK.disarm();}   // (the player's own switch: no automatic return after it)
    if(!enabled)return;
    if(!track||gl.esc){toggle(false);if(gl.esc)resumeK.disarm();return;}
    if(!input){
        input=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(input)readPad=(Read)GetProcAddress(input,"XInputGetState");
    }
    XINPUT_STATE state{};
    if(readPad && (pad>=0||GetTickCount64()>=scan)){
        if(pad<0){
            scan=GetTickCount64()+1500;
            if(readPad(0,&state)==ERROR_SUCCESS){pad=0;fx::note("drone XInput slot=%d\n",pad);}
        }else if(readPad(pad,&state)!=ERROR_SUCCESS){pad=-1;state={};}
    }
    if(!init)return;
    // Without focus keep flying (follower keeps tracking), but ignore pad and keyboard (the layer zeroes both).
    input::sampleKeys(raw,true,int(tune::g("key_menu")+.5f));input::samplePad(raw,state.Gamepad);raw.padOk=pad>=0;
    {static int capWas;if(cap!=capWas){inp.cancel(true,true);capWas=cap;}   // MXB-UI took or gave back the input: nothing held counts until it is let go
     if(cap&MXBUI_CAPTURE_PAD)raw.padOk=false;
     if(cap&MXBUI_CAPTURE_KEYS){for(auto& k:raw.key)k=false;raw.keyMenu=false;}
     if(menu.open&&cap)menuClose();}
    if(!cap)hintDevice.sample(raw,raw.focused&&(input::keyDown(VK_LBUTTON)||input::keyDown(VK_RBUTTON)));
    // Control scheme (alpha.5a): Modern (default) or Classic (the 1.3.2 / alpha.4 controls). A change cancels the detectors (setScheme).
    inp.setScheme(tune::g("ctrl_scheme")>.5f?input::Scheme::Classic:input::Scheme::Modern);
    // alpha.5f: calibration and accessibility (F8 Controller, Quick Menu): one struct for the layer, the sticks of Acro and the zoom / hold behaviour
    {input::Cal c;c.dzL=tune::g("dz_l")/100.f;c.dzR=tune::g("dz_r")/100.f;c.dzT=int(tune::g("dz_t")+.5f);c.sens=tune::g("in_sens")/100.f;c.quad=tune::g("in_curve")/100.f;
     c.acDz=tune::g("ac_dz")/100.f;c.holdK=tune::g("hold_k")/100.f;c.toggleBoost=tune::g("man_toggle")>.5f;c.stepZoom=tune::g("step_zoom")>.5f;
     c.swapSticks=tune::g("swap_sticks")>.5f;c.single=tune::g("ctrl_profile")>.5f;c.menuTap=tune::g("menu_tap")>.5f;c.classicChord=true;input::g_cal=c;
     acro::dead=input::g_cal.safe().acDz;acro::yawSens=std::clamp(tune::g("yaw_sens")/100.f,.2f,2.5f);}
    const bool modern=inp.scheme==input::Scheme::Modern||input::g_cal.single;   // (Single Stick runs on the Modern layer, the stored scheme stays)
    // The flight state or the camera control changed owner: what is held must be let go before it counts again (no accidental press carries over)
    {static input::Ctx last;static int lastCc=-1;const input::Ctx now{chase::mode,acro::active};const int ccK=int(ccNow());
     if(modern&&lastCc>=0&&(!(now==last)||ccK!=lastCc))inp.contextChanged(true);   // (Classic keeps the alpha.4 behaviour: nothing is cancelled here)
     last=now;lastCc=ccK;}
    input::Ctx ictx{chase::mode,acro::active};ictx.align=alignAble;   // alignAble: from the previous frame (the tracker state of this frame is not known yet)
    const bool menuWas=menu.open;
    if(menuWas)menuFrame(raw,dt,gl);
    else if(gl.f6Hold)menuOpen(false);
    input::Frame fr;fr.dt=dt;fr.kb=raw.focused;   // (an empty frame while the menu owns the input: the flight sees no stick, no button)
    if(!menu.open)fr=inp.frame(raw,dt,ictx);
    if(!menu.open&&!menuWas&&fr.quick){menuOpen(raw.padOk&&!raw.keyMenu);if(menu.open){fr=input::Frame{};fr.dt=dt;fr.kb=raw.focused;}}   // Select hold / tap, R3 + Select (Classic), the player's own key
    // chase buttons and one-frame requests of the menu (after the settings took effect a frame or two earlier)
    if(menuBtn.buttons){if(menuBtn.delay>0)menuBtn.delay--;else{if(menuBtn.buttons&1)fr.lock=true;if(menuBtn.buttons&2)fr.follow=true;menuBtn.buttons=0;
        if(chase::mode==0&&menuPref>=0&&riderOk(menuPref))chase::pickId=menuPref;}}   // the rider chosen in the menu is the one who gets followed (also with Classic, where the crosshair would choose)
    if(mShot){fr.resetShot=true;mShot=false;}if(mVp){fr.vpNext=true;mVp=false;}if(mRecenter){fr.recenter=true;mRecenter=false;}if(mZero){fr.zero=true;mZero=false;}if(mLine){fr.line=true;mLine=false;}
    // Acro manual: Emergency Hover while the menu is open, and after it closes until the throttle is back to neutral (no throttle spike, no flight mode change)
    if(menuHold&&!menu.open){
        const bool sticks=std::abs(int(raw.lx))<7000&&std::abs(int(raw.ly))<7000&&std::abs(int(raw.rx))<7000&&std::abs(int(raw.ry))<7000;
        const bool thr=tune::layout==1&&tune::thrIn==0?std::fabs(input::triggerC(raw.rt,input::g_cal.safe().dzT)-acro::hoverThr())<.12f:(raw.lt<25&&raw.rt<25);
        if(!raw.padOk||(sticks&&thr))menuHold=false;}
    if(menu.open&&acro::active&&chase::mode==0)menuHold=true;   // also when acro was switched on from inside the menu
    if(menuHold){fr.hovL=fr.hovR=true;}
    if(chase::mode&&menuPick>=0){chase::pickId=menuPick;menuPick=-1;}
    const input::Frame f=fr;
    input::g_diag=inp.diag;   // (the controller preview on the OSD, osd.h)
    const bool r3Held=f.r3;   // Classic: R3 + RB / LB = zoom in / out
    if(f.hideHud&&view!=2)hideHud=!hideHud;
    // Select / V: first person <-> third person (camera behind a small drone model).
    // Select held 0.6 s / T: land where the camera looks.
    selHeld=f.selAim;
    if(f.selHold)landHere();   // (Classic; Modern: Select hold is reserved for the Quick Menu, Land Here = Select + A or T)
    if(f.gimbal){const bool on=tune::g("action_gimbal")<=.5f;tune::set("action_gimbal",on?1.f:0.f,true);fx::note("action camera gimbal %s\n",on?"on":"off");}
    if(f.selTap)nextView();
    if(f.viewKey)nextView();
    if(f.landKey)landHere();
    // LB / RB (Z / X) tapped: previous / next flight mode in free flight (LB + RB together
    // is hover in acro and never switches).
    if(chase::mode==0){if(f.stepPrev){tune::stepMode(-1);landing=false;}if(f.stepNext){tune::stepMode(1);landing=false;}}
    // M: drone sound on / off (Ctrl+M is left alone - other plugins use it)
    if(f.sound)tune::toggleSound();
    // Ctrl+D: debug values in the HUD and the follow log.
    if(f.debug)chase::debug=!chase::debug;
    if(f.exitPad){toggle(false);resumeK.disarm();return;}   // Options/Menu = F6
    float climb=f.climb,turn=f.turn,forward=f.forward,strafe=f.strafe;
    // D-pad up/down (PageUp/PageDown): field of view, narrower <-> wider (needs loader ABI 4).
    // Acro family: D-pad up / down (Home / End) tilts the FPV camera instead (uptilt,
    // 0-60 deg, saved when released); the FOV then stays on PageUp / PageDown.
    bool camKeys=chase::mode==0&&(view==3||tune::fmode!=0);   // D-pad up / down: camera tilt (acro); Modern: elsewhere it tilts the camera like RS Y (camStep)
    const char* camId=view==2?"atilt":view==3?"tdh":"uptilt";const float camSpd=view==3?6.f:25.f;
    {static bool was;float c=camKeys?f.camTilt:0.f;
     static const char* wasId;
     if(c!=0){if(wasId&&strcmp(wasId,camId)){tune::set(wasId,roundf(tune::g(wasId)),true);}tune::set(camId,tune::g(camId)+c*camSpd*dt,false);was=true;wasId=camId;}
     else if(was){was=false;tune::set(wasId,roundf(tune::g(wasId)),true);fx::note("%s %.0f\n",wasId,tune::g(wasId));}}
    if(H->abi>=4){float z=f.zoom;   // R3 + RB zoom in, R3 + LB out; PageUp in / PageDown out (not with LB + RB = hover)
        if(f.zoomStep){fovK=std::clamp(f.zoomStep>0?fovK/.8f:fovK*.8f,.1f,1.f);zoomEase=false;}   // alpha.5f: step zoom, 8 steps from 1.0x to 0.17x
        if(z!=0){fovK=std::clamp(fovK*expf(z*.9f*dt),.1f,1.f);zoomEase=false;}
        else if(zoomEase){fovK+=(1.f-fovK)*(1-expf(-7.f*dt));if(fabsf(fovK-1.f)<.003f){fovK=1.f;zoomEase=false;}}   // Reset Shot: the zoom eases back to 1x
        // Prefer the game's own FOV value (shadows, culling and LOD then fit the
        // wider view); frustum scaling only until it is found or if it is not.
        auto& F=*H->frame3d;float used=F.fovScale>.2f?F.fovScale:1.f;
        if(F.haveProj&&F.proj[0]!=0)fovmem::search(F.proj[5]*used,F.proj[5]/F.proj[0]);
        fovmem::settle();
        if(fovmem::ok()){fovmem::apply(fovK);F.fovScale=1;}else F.fovScale=fovK;
        // check: the main projection must not jump between frames at a steady zoom
        {static float lp,lk;static int flips,frames;static ULONGLONG next;
         if(F.haveProj&&lp>0&&fabsf(fovK-lk)<1e-4f&&fabsf(F.proj[5]-lp)>lp*.02f)flips++;
         lp=F.proj[5];lk=fovK;frames++;
         if(GetTickCount64()>next){if(next)fx::note("fov check: %d jumps in %d frames, proj5 %.3f, zoom %.2f\n",flips,frames,lp,fovK);flips=frames=0;next=GetTickCount64()+5000;}}}
    // Camera control (G / R3 + Y): Fixed / Free Look / Target Lock; the live value is cc_manual (free flight) or cc_auto (Follow / Watch)
    if(f.cinemaKey||f.cinemaPad){const int before=int(tune::g("cc_manual")+.5f);int c=tune::stepCc(chase::mode!=0);if(chase::mode==0&&c==2)ccBeforeTL=before==2?1:before;fx::note("camera control %s%s\n",tune::ccNames[c],chase::mode?" (Follow / Watch)":"");}
    const rig::CC cc=ccNow();
    // Reset Shot (alpha.5d): a usable default shot for the current mode - temporary zoom, pan, framing and a running viewpoint flight go;
    // the rider, flight mode, saved settings, control scheme and model stay; nothing is teleported (the follower flies back to its formation)
    if(f.recenter&&modern&&chase::mode==2&&!acro::active)chase::resetForm=true;   // alpha.6.1: R3 tap in Follow also returns softly to the preset's rear position (saved values stay)
    if(f.resetShot){
        fovView[view]=1.f;zoomEase=true;
        if(!acro::active){wpOn=false;if(chase::mode==2)chase::resetForm=true;}
        for(float* q:{&pitch})if(!std::isfinite(*q))*q=0;
        fx::note("shot reset (%s)\n",acro::active?"zoom only: acro":chase::mode==2?"follow: camera, zoom, formation":chase::mode==1?"watch: camera, zoom":"camera, zoom");
    }
    const bool manualTL=chase::mode==0&&!acro::active&&cc==rig::CC::TargetLock;
    // Subject Relative movement (alpha.5b): Modern, manual Target Lock with a tracked rider, unless the alpha.4 reference (tl_move) is chosen
    const bool subjActive=modern&&manualTL&&tlHave&&tune::g("tl_move")<.5f;
    alignAble=subjActive;   // alpha.5d: the body can be aligned to the target (R3 hold, Select + LB, key B)
    // rider selection (not while flying acro: a stray touch must not start Follow); in manual Target Lock it picks the tracked rider
    // Modern: in manual flight the d-pad only SELECTS a rider (manualTarget below); it never starts Follow or Watch and never falls back to the leader.
    if(modern?chase::mode!=0:(!(acro::active&&chase::mode==0)&&!manualTL)){if(f.riderPrev)chase::cycle=-1;if(f.riderNext)chase::cycle=1;}
    // Camera control (concept 5): Fixed = the camera is rigid on the body; Free Look = it pans up to "pan_limit" off the body (free flight:
    // R3 held + right stick X as a rate, J / K; follow / watch: right stick X); Target Lock = it tracks a rider, the stick only moves the
    // framing. Never in acro (a racing drone's camera is fixed). The pan is kept when the view changes; only the FPV view shows it
    // (and the Action view when its gimbal is on).
    // 1.4 alpha.3: the pan is the FPV gimbal relative to the body (rig::Gimbal). Free flight holds the camera's world direction
    // (Free Look), so the picture does not turn when the body turns by itself (Movement Direction). camStep runs after the body.
    const bool cine=cc!=rig::CC::Fixed;float panIn=0;
    {float rx=f.padRX,kk=f.cineKeys;
     if(modern){   // Modern: no R3 modifier. Free Look / Target Lock: RS X is the camera (pan / framing) and never turns the drone; Fixed: RS X turns the body
        if(cine){panIn=std::clamp(rx+kk,-1.f,1.f);if(fabsf(panIn)<.05f&&chase::mode==0)panIn=0;turn=float(f.keyYaw);}   // (the arrow keys still turn)
        panUsed=false;
     }else{
     if(cine){
        if(chase::mode)panIn=std::clamp(rx+kk,-1.f,1.f);
        else{float in=std::clamp((r3Held?rx:0.f)+kk,-1.f,1.f);panIn=fabsf(in)>.05f?in:0.f;
            static bool lat;if(r3Held)lat=true;else if(lat&&fabsf(rx)<.1f)lat=false;
            if(lat)turn-=rx;}}   // R3 + RS X pans; after R3 is released the stick must return to centre before it turns the drone
     {static bool rsMoved;if(!r3Held)rsMoved=false;else if(fabsf(rx)>.05f)rsMoved=true;panUsed=rsMoved;}}}   // (R3 + RS X: no viewpoint on release)
    float lookYaw=camYaw(),lookPitch=pitch;   // the tracked world direction (Follow / Watch: from chase.h, set by chase::update below)
    // One camera step for the frame (after the body of the frame): the FPV camera, then the optional Action gimbal. base = the
    // preferred body heading (free flight: the body itself; Follow: its movement direction; Watch: the heading it started with).
    auto camStep=[&](bool ap,float base){
        const bool aOn=tune::g("action_gimbal")>.5f&&!acro::active,toAct=aOn&&view==2;
        rig::CamIn in;in.cc=cc;in.autopilot=ap;in.assist=ap;in.base=base;
        in.target=ap||tlHave;in.lookYaw=ap?lookYaw:trk.yaw;in.lookPitch=ap?lookPitch:trk.pitch;
        in.limFree=tune::g("pan_limit")*rig::DEG;in.limLock=tune::g("lock_limit")*rig::DEG;
        in.ret=retNow(cc);in.delay=tune::g("return_delay");in.retSpeed=tune::g("return_speed")*rig::DEG;in.panSpeed=tune::g("pan_speed")*rig::DEG;
        in.tiltRate=ap?tune::g("tilt_speed")*rig::DEG:1.25f;
        {const float cs=std::clamp(tune::g("cam_sens")/100.f,.2f,2.5f);in.panSpeed*=cs;in.tiltRate*=cs;}   // alpha.5f: camera sensitivity
        in.fxLim=atanf(.7f/std::max(lens[0],.1f));in.fyLim=atanf(.7f/std::max(lens[5],.1f));   // the framing stays inside the picture
        in.centre=!ap&&!mdActive;
        in.trackVert=ap?tune::g("tl_track_auto")<.5f:(modern?tune::g("tl_track_manual")<.5f:true);   // Target Lock: Full Tracking / Horizontal Only (Classic keeps the alpha.4 behaviour)
        const bool rcAny=f.recenter||f.resetShot;   // Reset Shot includes a recentre
        in.recenter=rcAny&&!acro::active&&!toAct;
        const float tin=acro::active?0.f:std::clamp(f.tilt+((modern&&!camKeys)?f.camTilt:0.f),-1.f,1.f);   // (Modern: D-pad up / down is a camera tilt nudge where it has no other job)
        rig::CamOut o;
        if(rcAny&&!acro::active){   // Modern R3 / Reset Shot: recentre the camera that is being steered / reset its framing
            auto& C=toAct?act:cam;C.fx=C.fy=0;C.axFx=C.axFy=rig::Axis{};
            if(cc!=rig::CC::TargetLock){rig::setPan(C.g,body.yaw,0.f);(toAct?act.pitch:pitch)=0.f;}
            fx::note("camera recentred\n");}
        // FPV camera
        in.panIn=toAct?0.f:panIn;in.tiltIn=toAct?0.f:tin;cam.pitch=pitch;
        rig::cameraStep(cam,in,dt,o);
        body.yaw=o.body;if(!acro::active)pitch=o.pitch;
        // Action camera on its own gimbal: it has its own state, framing and return; the body belongs to the FPV camera
        static bool actWas;
        if(aOn){
            if(!actWas){act=rig::CamState{};act.pitch=pitch;rig::resetGimbal(act.g,body.yaw);actWas=true;}
            rig::CamIn a=in;a.assist=false;a.base=body.yaw;a.limFree=a.limLock=90.f*rig::DEG;
            a.panIn=toAct?panIn:0.f;a.tiltIn=toAct?tin:0.f;a.recenter=rcAny&&toAct&&!acro::active;
            rig::CamOut oa;rig::cameraStep(act,a,dt,oa);
        }else actWas=false;
        tune::set("pan",(toAct?act.g.pan:cam.g.pan)/rig::DEG,false);
        panLimitOn=(toAct?act.panLimit:cam.panLimit)&&in.cc==rig::CC::TargetLock;
    };
    // Manual Target Lock: the tracked rider (the one under the crosshair when it is switched on; the d-pad picks another; lost for more than
    // 4 s = no rider, the crosshair picks again). The tracker is the follower's look spring without the follower.
    auto manualTarget=[&]{
        auto find=[&](int id)->const race::Rider*{for(int i=0;i<chase::frame.count;i++){auto& r=chase::frame.riders[i];if(r.id==id&&chase::valid(r))return &r;}return nullptr;};
        auto reset=[&]{tlId=-1;tlHave=false;tlLost=0;rig::resetTracker(trk);rig::resetSubj(subj);tlPOk=false;tlSpeed=0;};
        if(menuPick>=0&&chase::mode==0){   // a rider picked in the Quick Menu (no MRP3 needed): he is the selected / tracked one
            if(find(menuPick)){tlId=menuPick;tlLost=0;tlPOk=false;cam.fx=cam.fy=act.fx=act.fy=0;fx::note("rider selected %d (menu)\n",tlId);}menuPick=-1;}
        auto rel=[&](auto q){tlDx=q.x-eye[0];tlDz=q.z-eye[2];   // (the rider's own speed from his position: for the distance hold of a standing rider only)
            if(tlPOk&&dt>1e-4f){float sp=hypotf(q.x-tlPx,q.z-tlPz)/dt;if(sp>150.f)sp=0;tlSpeed+=(sp-tlSpeed)*(1-expf(-dt*4.f));}else tlSpeed=0;
            tlPx=q.x;tlPz=q.z;tlPOk=true;};
        auto order=[&]{std::vector<int> ord;for(int i=0;i<chase::frame.count;i++)if(chase::valid(chase::frame.riders[i]))ord.push_back(i);
            std::sort(ord.begin(),ord.end(),[](int a,int b){return chase::raceDist(chase::frame.riders[a])>chase::raceDist(chase::frame.riders[b]);});return ord;};
        if(chase::mode!=0){chase::preferId=-1;if(tlHave||tlId>=0)reset();return;}
        if(modern){
            // Selecting a rider (d-pad) is independent from Follow / Watch / Target Lock and never takes the drone over. Nothing selected: the rider
            // under the crosshair, else the nearest one - never the leader.
            const int dir=f.riderNext?1:f.riderPrev?-1:0;
            if(dir){
                auto ord=order();
                if(!ord.empty()){int n=int(ord.size()),cur=-1;for(int k=0;k<n;k++)if(chase::frame.riders[ord[k]].id==tlId)cur=k;int to=-1;
                    if(cur>=0)to=((cur+dir)%n+n)%n;
                    else{for(int k=0;k<n;k++)if(chase::frame.riders[ord[k]].id==chase::aimId)to=k;
                        if(to<0){float best=1e30f;for(int k=0;k<n;k++){auto q=chase::point(chase::frame.riders[ord[k]]);float dx=q.x-eye[0],dy=q.y-eye[1],dz=q.z-eye[2],d=dx*dx+dy*dy+dz*dz;if(d<best){best=d;to=k;}}}}
                    tlId=chase::frame.riders[ord[to]].id;tlLost=0;tlPOk=false;cam.fx=cam.fy=act.fx=act.fy=0;fx::note("rider selected %d\n",tlId);}
            }
            if(f.cancelManual){   // B: let the target go and return to the manual camera control from before Target Lock
                if(manualTL){const int back=std::clamp(ccBeforeTL,0,1);tune::set("cc_manual",float(back),false);tune::set("cinema",back>0?1.f:0.f,true);fx::note("target lock released\n");}
                reset();cam.fx=cam.fy=act.fx=act.fy=0;}
            if(tlId>=0&&!find(tlId)){if((tlLost+=dt)>4.f){fx::note("rider selection: gone\n");reset();}}else tlLost=0;
            chase::preferId=find(tlId)?tlId:-1;
            if(!manualTL){tlHave=false;return;}
            if(tlId<0&&chase::aimId>=0&&find(chase::aimId)){tlId=chase::aimId;tlLost=0;tlPOk=false;rig::resetTracker(trk);cam.fx=cam.fy=act.fx=act.fy=0;fx::note("target lock: rider %d\n",tlId);}
            if(tlId<0){tlHave=false;return;}
            if(auto r=find(tlId)){auto q=chase::point(*r);
                rig::trackerStep(trk,q.x-eye[0],q.y-eye[1],q.z-eye[2],std::max(.04f,tune::g("locksmooth")),dt);tlHave=true;rel(q);}
            return;
        }
        chase::preferId=-1;
        if(!manualTL){if(tlHave||tlId>=0)reset();return;}
        const int dir=f.riderNext?1:f.riderPrev?-1:0;
        if(dir){
            auto ord=order();
            if(!ord.empty()){int cur=-1,n=int(ord.size());for(int k=0;k<n;k++)if(chase::frame.riders[ord[k]].id==tlId)cur=k;
                const int to=cur<0?(dir>0?0:n-1):((cur+dir)%n+n)%n;tlId=chase::frame.riders[ord[to]].id;tlLost=0;tlPOk=false;cam.fx=cam.fy=act.fx=act.fy=0;
                fx::note("target lock: rider %d\n",tlId);}
        }
        if(tlId<0&&chase::aimId>=0&&find(chase::aimId)){tlId=chase::aimId;tlLost=0;tlPOk=false;rig::resetTracker(trk);cam.fx=cam.fy=act.fx=act.fy=0;fx::note("target lock: rider %d\n",tlId);}
        if(tlId<0){tlHave=false;return;}
        if(auto r=find(tlId)){tlLost=0;auto q=chase::point(*r);
            rig::trackerStep(trk,q.x-eye[0],q.y-eye[1],q.z-eye[2],std::max(.04f,tune::g("locksmooth")),dt);tlHave=true;}
        else if((tlLost+=dt)>4.f){reset();fx::note("target lock: rider gone\n");}   // (until then the camera stays where it was)
    };

    // Viewpoints: R3 steps through them (overview over the middle of the track, then
    // the saved ones); keys 0 = overview, 1-4 = fly to a saved point, Ctrl+1-4 = save
    // the current position and view there. Any stick input takes over again.
    {
     auto go=[&](int i){
        if(i==0){float c[3],ext;if(!chase::center(c,ext)){fx::note("viewpoint: no track centre\n");return;}
            wpPos[0]=c[0];wpPos[2]=c[2];wpPos[1]=c[1]+std::clamp(ext*.45f,25.f,90.f);wpHead=camYaw();wpPitch=-1.35f;}
        else{if(!saved[i].set)return;memcpy(wpPos,saved[i].p,12);wpHead=saved[i].h;wpPitch=saved[i].pt;}
        wpOn=true;wpAt=i;if(chase::mode==2)chase::mode=1;   // keep watching the rider from there
        fx::note("viewpoint %d: fly to %.0f %.0f %.0f\n",i,wpPos[0],wpPos[1],wpPos[2]);};
     if((modern?f.vpNext:(inp.r3Tap(panUsed)||f.vpNext))&&!acro::active){int n=wpOn?wpAt:-1;for(int k=0;k<5;k++){n=(n+1)%5;if(n==0||saved[n].set)break;}go(n);}   // R3 tap (on release) = next viewpoint
     for(int i=0;i<5;i++){
        if(f.vp[i]){if(i>0&&f.ctrl){saved[i].set=true;memcpy(saved[i].p,eye,12);saved[i].h=camYaw();saved[i].pt=pitch;fx::note("viewpoint %d saved\n",i);}
                      else go(i);}}
     if(wpOn&&fabsf(forward)+fabsf(strafe)+fabsf(climb)>.3f)wpOn=false;}
    if(!wpOn)freeLand=false;
    if(freeLand&&!landDoneT&&fabsf(wpPos[0]-eye[0])+fabsf(wpPos[1]-eye[1])+fabsf(wpPos[2]-eye[2])<.25f)landDoneT=GetTickCount64();   // free flight: arrived
    if(landedMark&&(!acro::active||!acro::resting||chase::mode))landedMark=false;   // took off: the cross goes
    aimOk=chase::mode==0&&selHeld&&aimGround(aimPos);   // only while a landing is being aimed (Select held)
    {auto n=[](SHORT v){return std::clamp(v/32767.f,-1.f,1.f);};acro::stk[0]=n(f.lx);acro::stk[1]=n(f.ly);acro::stk[2]=n(f.rx);acro::stk[3]=n(f.ry);}   // OSD sticks, every mode
    if(!acro::active){signal=1;crt=0;}   // the video range applies to free acro flight
    if(infoUntil&&f.anyFace)infoUntil=0;   // any button closes the note
    chase::manBoost=f.boost;   // alpha.5e / 5f: L3 boosts the manual repositioning (hold, or press to switch on / off: the layer toggles f.boost, input_core.h)
    const bool apFollow=chase::update(f.lock,f.follow,f.line,f.zero,
        strafe,forward,climb,dt,camera,lens,eye,velocity,body.yaw,camYaw(),lookYaw,lookPitch,bank);
    // Follow / Watch starts, ends or switches: the body keeps its heading and the camera its direction (the assist starts at 0, the
    // preferred heading is the body of this moment)
    if(chase::mode!=modePrev){
        // alpha.6.1c: Watch / Follow -> free flight (B, or the automatic release): the picture must not snap to where the body points. The view direction of this
        // moment stays; the body turns to it (handover.h). Target Lock keeps tracking by itself, acro starts level: no hand-over there.
        // (`cc` above is still the Watch / Follow camera control in this very frame: the manual one decides.)
        const rig::CC ccM=rig::CC(std::clamp(int(tune::g("cc_manual")+.5f),0,2));
        const bool mdM=ccM!=rig::CC::Fixed&&tune::g("body_heading")<.5f;   // Free Look with Movement Direction: the body steers itself, the camera is world-held anyway
        if(modePrev!=0&&chase::mode==0&&!acro::active&&ccM!=rig::CC::TargetLock&&!mdM&&tune::fmode==0){
            const bool aOn=tune::g("action_gimbal")>.5f;const bool actPrimary=aOn&&view==2;
            const float camW=camYaw(),actW=rig::wrap(body.yaw+act.g.pan);
            hoS.begin(body.yaw,actPrimary?actW:camW,actPrimary||aOn,actPrimary?camW:actW);hoFrame=0;   // (the Action gimbal is only there when it is switched on)
            fx::note("hand-over: view stays (%.0f deg), the body turns to it from %.0f deg off (%s camera)\n",(actPrimary?actW:camW)/rig::DEG,rig::wrap((actPrimary?actW:camW)-body.yaw)/rig::DEG,actPrimary?"Action":"FPV");}
        else hoS.cancel();
        modePrev=chase::mode;cam.as=rig::Assist{};act.as=rig::Assist{};watchHome=body.yaw;rig::resetBody(fbase,body.yaw);}
    if(apFollow){memset(accel,0,sizeof accel);ground::land=0;
        // follow flies itself: acro is off (it restarts level when the rider is let go)
        if(acro::active){acro::active=false;bank=0;fx::note("acro: off (rider locked)\n");}
        // Autopilot: the follower's camera looks at the rider; the body turns only as far as the camera limit needs (O3), else it
        // points in the movement direction. The reference is the body, so handing back to manual flight goes on from there (15.4).
        rig::followBase(fbase,velocity[0],velocity[2],lookYaw,true,dt);
        mdActive=false;camStep(true,fbase.yaw);rig::resetRef(ref,body.yaw);
        return;}
    manualTarget();
    // Acro / Angle: real attitude, Mode 2 sticks (acro.h). Only in free flight;
    // locking a rider hands the camera back to the lock.
    bool wantAcro=tune::fmode!=0&&chase::mode==0;
    if(wantAcro&&!acro::active){acro::begin(body.yaw);memset(accel,0,sizeof accel);wpOn=false;landing=false;}
    if(!wantAcro&&acro::active){acro::active=false;pitch=std::clamp(pitch,-1.43f,1.43f);bank=0;fx::note("acro: off\n");}
    if(acro::active){
        wpOn=false;
        float hv=acro::hoverThr(),thr,yaw,pit,rol;
        if(tune::layout==0){   // Game: like the cinematic flight - LS moves (tilts), RS turns, RT / LT up / down
            pit=acro::stick(f.ly);rol=acro::stick(f.lx);yaw=acro::stick(f.rx);
            thr=hv+(1-hv)*trigger(f.rt)-hv*trigger(f.lt);
        }else{                 // Mode 2: LS throttle / yaw, RS pitch / roll
            yaw=acro::stick(f.lx);pit=acro::stick(f.ry);rol=acro::stick(f.rx);
            float ls=acro::stick(f.ly);
            switch(tune::thrIn){
                case 0:thr=trigger(f.rt);break;
                case 1:thr=(ls+1)*.5f;break;
                default:thr=ls<0?hv*(1+ls):hv+(1-hv)*ls;}
        }
        if(view==3&&tune::layout==1){   // Top Down: centre = hold the height, up / down climb / sink
            float ls=acro::stick(f.ly);thr=ls<0?hv*(1+ls):hv+(1-hv)*ls;thr=std::clamp(thr+(1-hv)*trigger(f.rt)-hv*trigger(f.lt),0.f,1.f);}
        acro::forceAngle=acro::holdAlt=view==3;acro::panOn=view==0;
        if(tune::invPitch)pit=-pit;
        // land here: fly over the spot, then sink onto it, level; any stick takes over
        if(landing){bool any=fabsf(acro::stk[0])>.35f||fabsf(acro::stk[2])>.35f||fabsf(acro::stk[3])>.35f||(tune::layout==0&&fabsf(acro::stk[1])>.35f)||trigger(f.rt)>.3f||trigger(f.lt)>.3f;
            if(any||acro::resting){landing=false;if(!any){acro::armed=false;landedMark=true;landDoneT=GetTickCount64();}   // down: motors off, throttle up arms again
                fx::note(any?"land: cancelled\n":"land: down, motors off\n");}
            else{pit=rol=yaw=0;acro::leveling=true;float dx=landPos[0]-eye[0],dz=landPos[2]-eye[2];
                if(landPh==0&&hypotf(dx,dz)<.8f){landPh=1;fx::note("land: over the spot, sinking\n");}
                thr=landPh==0?hv:hv*.55f;}}
        yaw+=f.keyYaw;pit+=f.keyPit;rol+=f.keyRol;
        if(pad<0)thr=hv;   // keyboard only: hover unless E / Q / Shift
        if(f.keyE||f.keyQ||f.keyShift)thr=f.keyShift?1.f:f.keyE?std::min(1.f,hv+.4f):0.f;
        bool lb=f.hovL,rb=f.hovR;   // LB + RB = hover, with priority over zoom / R3
        if(landing)lb=rb=false;
        acro::fly(thr,std::clamp(yaw,-1.f,1.f),std::clamp(pit,-1.f,1.f),std::clamp(rol,-1.f,1.f),lb,rb,dt,velocity);
        if(landing&&landPh==0){float t[3]={landPos[0],landPos[1]+1.2f,landPos[2]},d[3],D=0;for(int i=0;i<3;i++){d[i]=t[i]-eye[i];D+=d[i]*d[i];}D=sqrtf(D);
            float sp=std::min(tune::g("boost")*.6f,D*1.1f),k=1-expf(-3.f*dt);
            for(int i=0;i<3;i++)velocity[i]+=((D>.05f?d[i]/D*sp:0.f)-velocity[i])*k;}
        // Body yaw from the frame's nose (the belly when the nose points straight up / down), pitch / bank of the camera:
        // shadow, model, sound, relay, viewpoints and leaving acro read them. The camera itself is rigid on the frame (O4).
        mdActive=false;{const float keep=pitch;camStep(false,body.yaw);pitch=keep;}   // (the camera is rigid on the frame: only the pan eases back to 0)
        float x[3],y[3],z[3];acro::camera(x,y,z);
        {float hx=acro::R[2][0],hz=acro::R[2][2];if(hx*hx+hz*hz<.09f){hx=-acro::R[1][0];hz=-acro::R[1][2];}
         if(hx*hx+hz*hz>1e-6f)body.yaw=atan2f(hx,hz);}
        rig::resetRef(ref,body.yaw);
        const float hy=atan2f(z[0],z[2]);pitch=asinf(std::clamp(z[1],-1.f,1.f));
        float c=cosf(hy),sn=sinf(hy),cp=cosf(pitch),sp=sinf(pitch);
        float xl[3]={c,0,-sn},yl[3]={-sn*sp,cp,-c*sp};
        bank=atan2f(acro::dot(x,yl),acro::dot(x,xl));
    }else{
        const float roll=0;   // (LB / RB switch the flight mode now)
        if(chase::mode)turn=0;   // (the right stick tilts the camera in every state: cameraStep)
        // Turning has a little inertia (rates ramp in ~0.1 s), like a real quad's yaw.
        static float yawRate;
        yawRate+=(turn*1.65f-yawRate)*(1-expf(-dt*10.f));
        // Explicit turn (RS X / arrow keys): turns the whole drone - reference, body and the camera's held direction.
        const float dTurn=dt*yawRate;
        turnIdle=(fabsf(turn)>.05f||fabsf(yawRate)>.02f)?0.f:std::min(turnIdle+dt,1e9f);
        // Movement Direction (concept 6.1) only in Stabilized manual flight with Free Look (cinema); Fixed and Heading Lock keep
        // body = reference. Leaving it: the reference takes the body (the camera does not jump, concept 4.3).
        {const bool md=chase::mode==0&&cine&&tune::g("body_heading")<.5f&&!subjActive;
         if(mdActive&&!md)rig::resetRef(ref,body.yaw);
         if(md!=mdActive)fx::note("body heading: movement direction %s\n",md?"on":"off");
         mdActive=md;}
        // Reference (concept 4.3, O2): in Movement Direction the stick latches it onto the camera on screen when it leaves the
        // neutral zone; otherwise it is the body. Watch: the follower's look (1.3.2).
        {float cy=camYaw();
         if(view!=0){float zx=camera[2],zz=camera[10];if(zx*zx+zz*zz>1e-4f)cy=atan2f(zx,zz);}   // 3rd / Action / Top Down: that camera
         if(chase::mode)rig::resetRef(ref,cc==rig::CC::Fixed?body.yaw:camYaw());   // Watch: forward is where the picture looks
         else rig::updateRef(ref,hypotf(forward,strafe),dTurn,mdActive,cy,dt);}
        if(chase::mode==0){if(mdActive)body.yaw=rig::wrap(body.yaw+dTurn);else body.yaw=ref.yaw;rig::turnRig(gim,dTurn);}
        // Body alignment (alpha.5d, rig::alignStep): Modern manual Target Lock, Subject Relative. body = reference + offset; the gimbal compensates in cameraStep.
        if(chase::mode==0){
            const int ev=rig::alignStep(aln,f.align,subjActive,turnIdle<.02f,mdActive,trk.yaw,ref.yaw,dt);
            if(ev==rig::AL_START)fx::note("body alignment: started (%.0f deg to go)\n",rig::wrap(trk.yaw-ref.yaw-aln.off)/rig::DEG);
            else if(ev==rig::AL_END_TURN)fx::note("body alignment: ended by a turn\n");else if(ev==rig::AL_END_LEFT)fx::note("body alignment: ended (target lock left)\n");else if(ev==rig::AL_DONE)fx::note("body alignment: done\n");
            alignOn=aln.on;if(aln.off!=0&&!mdActive)body.yaw=rig::wrap(ref.yaw+aln.off);
        }
        float blend=1-expf(-dt*5.f);
        // A gentle lean with the sideways stick only (max ~6 deg, less when locked).
        // Leaning by the measured acceleration rolled the picture 25-30 deg and
        // flipped sides while orbiting a locked rider (the camera turns with him).
        bank+=blend*(.65f*roll-.1f*strafe*(chase::mode?.6f:1.f)-.05f*turn-bank);
        float speed=f.boost?tune::g("boost"):tune::g("manual");
        float target[3];{float h[2];
            if(subjActive)rig::subjectIntent(subj,tlDx,tlDz,velocity[0],velocity[2],tlSpeed,forward,strafe,speed,dt,h);   // Subject Relative (5B)
            else{rig::intent(ref.yaw,forward,strafe,speed,h);if(manualTL&&modern)rig::resetSubj(subj);}
            target[0]=h[0];target[1]=speed*.66f*climb;target[2]=h[1];}
        if(wpOn){float dx=wpPos[0]-eye[0],dy=wpPos[1]-eye[1],dz=wpPos[2]-eye[2],D=sqrtf(dx*dx+dy*dy+dz*dz);
            float sp=std::min(tune::g("boost"),D*1.1f);   // slows down as it arrives
            if(D>.05f){target[0]=dx/D*sp;target[1]=dy/D*sp;target[2]=dz/D*sp;}else target[0]=target[1]=target[2]=0;
            // the camera turns to the saved direction (the body by as much, keeping the pan)
            if(chase::mode==0){float k=1-expf(-1.8f*dt),d=rig::wrap(wpHead-camYaw())*k;
                body.yaw=rig::wrap(body.yaw+d);ref.yaw=rig::wrap(ref.yaw+d);rig::turnRig(gim,d);pitch+=(wpPitch-pitch)*k;}}
        // Momentum: speed follows the sticks as a damped spring (damping 0.82), so a
        // stop or a change of direction overshoots slightly (~1.5 %) and settles, instead of
        // the old exponential that crept to a dead stop. Viewpoint flights stay calm.
        rig::momentum(velocity,accel,target,wpOn,dt);
        // Body (concept 6.1): faces the stick's intent while the stick is out, else the real movement. Never feeds back into
        // the reference, so "stick right" stays a straight line.
        if(mdActive){const bool in=ref.engaged&&!wpOn;
            rig::movementDirection(body,in?target[0]:velocity[0],in?target[2]:velocity[2],dt,wpOn||turnIdle<rig::HOLD_AFTER);}
        camStep(chase::mode!=0,chase::mode==0?body.yaw:watchHome);
        // alpha.6.1c hand-over: after the camera step of the frame the view is put back where it was and the body is turned towards it (bounded rate)
        if(hoS.on()){
            const bool first=hoFrame++==0;   // (the first frame still runs with the Watch / Follow camera control: only the inputs count then)
            if(wpOn||acro::active||wantAcro||chase::mode!=0||fabsf(turn)>.05f||fabsf(panIn)>.05f||f.recenter||f.resetShot||(!first&&(mdActive||cc==rig::CC::TargetLock))){hoS.cancel();}   // (the player takes over: nothing is held any more)
            else{
                const bool aOn=tune::g("action_gimbal")>.5f&&!acro::active,actPrimary=aOn&&view==2;
                float b,pp,po;hoS.step(dt,b,pp,po);body.yaw=b;ref.yaw=b;
                if(actPrimary){rig::setPan(act.g,b,pp);rig::setPan(cam.g,b,po);}else{rig::setPan(cam.g,b,pp);if(aOn)rig::setPan(act.g,b,po);}
                tune::set("pan",(actPrimary?act.g.pan:cam.g.pan)/rig::DEG,false);}}
    }
    syncState();
    // Riders are solid: the drone is pushed out of a 1.6 m bubble around each bike
    // (it flew straight through riders and bikes before).
    for(int i=0;i<chase::frame.count;i++){auto& r=chase::frame.riders[i];if(!chase::valid(r))continue;
        auto q=chase::rawPoint(r);float dx=eye[0]-q.x,dz=eye[2]-q.z,dy=eye[1]-q.y,d=hypotf(dx,dz);
        if(d>=1.6f||dy<-1.4f||dy>1.1f)continue;
        if(d<.05f){dx=sinf(body.yaw);dz=cosf(body.yaw);d=1;}
        float push=(1.6f-d)/1.6f,nx=dx/d,nz=dz/d;
        float vin=velocity[0]*nx+velocity[2]*nz;if(vin<0){velocity[0]-=vin*nx*.9f;velocity[2]-=vin*nz*.9f;}   // no closing speed
        velocity[0]+=nx*push*25.f*dt;velocity[2]+=nz*push*25.f*dt;
        if(d<.9f){eye[0]=q.x+nx*.9f;eye[2]=q.z+nz*.9f;}}
    {float hv=hypotf(velocity[0],velocity[2]),want=std::clamp((3.f-hv)/1.5f,0.f,1.f);   // landing allowed below 1.5 m/s, gone at 3
     ground::land+=(want-ground::land)*(1-expf(-dt*(want>ground::land?3.f:8.f)));}
    ground::move(eye,velocity,dt);
    if(acro::active){
        {static ULONGLONG nb;static float bc[3],bext;static bool hb;static float lostT;
         if(GetTickCount64()>nb){nb=GetTickCount64()+1000;hb=chase::center(bc,bext);}
         if(hb){float out=std::max(fabsf(eye[0]-bc[0]),fabsf(eye[2]-bc[2]))-bext-40.f;   // 40 m grace: pits, paddock, run-offs
            out=std::max(out,eye[1]-(bc[1]+250.f));
            signal=std::clamp(1-out/std::max(10.f,tune::g("range")),0.f,1.f);}else signal=1;
         crt=signal<.4f?(.4f-signal)/.4f*.7f:0;
         if(signal<=0){crt=1;lostT+=dt;if(lostT>1.2f){lostT=0;crtEnd=GetTickCount64();fx::note("drone: video signal lost (left the track area) - drone off\n");toggle(false);return;}}else lostT=0;}
        float fl=ground::floorFor(eye);acro::onGround=fl>-1e8f&&eye[1]<fl+.3f;{static float lastFl=-1e9f;if(fl>-1e8f){lastFl=fl;aglEst=false;agl=std::max(0.f,eye[1]-fl);}else if(lastFl>-1e8f){aglEst=true;agl=std::max(0.f,eye[1]-lastFl);}else agl=-1;}
        if(acro::resting&&acro::onGround&&velocity[1]<0)velocity[1]=0;}   // lying: no bouncing
}
// alpha.5d: the game may change its own camera mode when another rider is selected (standings, MRP3). The drone needs the external one: onboard
// modes skip the rider's body and carry the (wider) onboard field of view of the game - a candidate for the "fisheye" seen after an MRP3 click.
static void holdExternalCamera(){
    auto& saved=H->persist->savedMode;if(!enabled||saved<0)return;
    auto mode=(int*)((BYTE*)GetModuleHandleW(nullptr)+0x3df798);
    if(*mode!=2){static ULONGLONG nextNote;const ULONGLONG now=GetTickCount64();
        if(now>=nextNote){nextNote=now+2000;fx::note("camera mode: the game switched it to %d (rider selected?) - set back to external (2)\n",*mode);}
        *mode=2;}
}
// Diagnostics for the unresolved wide-picture report (Follow after an MRP3 click, zoom shown 1.0x): one line at every change of target, flight
// state, game camera mode or spectate selection, then twice a second for 10 s. requested = what the drone asks (fovK), measured = what the
// game's main projection says.
static void fovDiag(){
    if(!enabled||H->abi<4)return;
    auto& F=*H->frame3d;auto& C=*H->camera;
    const float p5=F.proj[5],p0=F.proj[0];
    const float fovy=p5>.1f?2*atanf(1/(p5*(F.fovScale>.2f?1.f:1.f)))*57.29578f:0.f,fovx=p0>.1f?2*atanf(1/p0)*57.29578f:0.f;
    static int lastId=-2,lastMode=-2,lastCam=-99;static long lastSpec;static ULONGLONG watch,nextL;
    const int cam=*(const int*)((const BYTE*)GetModuleHandleW(nullptr)+0x3df798);
    const char* ev=nullptr;
    if(chase::mode&&chase::id!=lastId)ev="target";else if(chase::mode!=lastMode)ev="state";else if(cam!=lastCam)ev="game camera mode";
    if(H->abi>=6&&H->spectate&&H->spectate->stamp!=lastSpec){lastSpec=H->spectate->stamp;ev="spectate selection";}
    lastId=chase::mode?chase::id:-1;lastMode=chase::mode;lastCam=cam;
    const ULONGLONG now=GetTickCount64();if(ev)watch=now+10000;
    if(!ev&&!(now<watch&&now>=nextL))return;
    nextL=now+500;
    float dist=-1;for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==(chase::mode?chase::id:tlId)){auto q=chase::point(chase::frame.riders[i]);dist=hypotf(q.x-eye[0],hypotf(q.y-eye[1],q.z-eye[2]));}
    const float spd=sqrtf(velocity[0]*velocity[0]+velocity[1]*velocity[1]+velocity[2]*velocity[2])*3.6f;
    fx::note("fovdiag: %s | target %d chase %d | game camera mode %d | measured fovy %.1f fovx %.1f (proj5 %.3f proj0 %.3f) | requested zoom %.2fx fovK %.3f frustum scale %.2f | fov field %s base %g written %g | drone %.0f km/h, rider %.1f m, view %d\n",
        ev?ev:"watch",chase::id,chase::mode,cam,fovy,fovx,p5,p0,1/std::max(.05f,fovK),fovK,F.fovScale,fovmem::ok()?"yes":"no",C.fovBase,C.fovValue,spd,dist,view);
}
// Per frame, from the SwapBuffers hook.
static void frame(HDC dc){
    releaseSpace();
    // Off the track (pit menu, replay, spectate) the game's UI is made invisible by the loader.
    H->frame3d->hideUi=enabled&&*H->stage!=2;
    {static int was=-1;int now=H->frame3d->hideUi*10+*H->stage;if(now!=was){was=now;fx::note("ui hide=%d stage=%d\n",H->frame3d->hideUi,*H->stage);}}
    static int lastStage=-1;
    static std::string lastKey;
    const int stage=*H->stage;
    const auto key=eventKey();
    if(enabled&&lastStage>=0&&stage!=lastStage){
        fx::note("drone: stage %d -> %d, waiting for same event\n",lastStage,stage);
        toggle(false);
        if(!lastKey.empty()&&lastKey!="||")resumeK.arm(lastKey);
        else resumeK.disarm();
    }
    lastStage=stage;lastKey=key;
    // Another track or server (event info, ABI 7): the learned ground of the old one must not stay (the race feed's revision does the same; this also covers a switch that keeps the feed)
    if(H->abi>=7&&H->event){char b[300];snprintf(b,sizeof b,"%s|%s|%s",H->event->trackId,H->event->track,H->event->server);
        static char last[300];if(strcmp(b,last)){if(last[0]){zbuf::forget();ground::seen.clear();fx::note("event changed (%s): learned ground cleared\n",b);}snprintf(last,sizeof last,"%s",b);}}
    // Drone off: the race feed is only needed to know whether a race runs - twice a second.
    {static ULONGLONG ns;if(enabled||GetTickCount64()>=ns){ns=GetTickCount64()+500;chase::sample();}}
    // On track the race feed runs; in replays it may not, so a rendered 3D scene
    // (main camera pass seen in the last second) is enough for free flight.
    replaycam::tick(*H->stage==1||menuReplay(),enabled);
    static ULONGLONG scene;auto now=GetTickCount64();
    // The camera hook stays installed (observe only while off): each main pass sets gameValid.
    if(!H->camera->installed)H->camInstall();
    if(enabled||H->camera->gameValid){scene=now;if(!enabled)H->camera->gameValid=false;}
    bool world=now-scene<1000;
    {static int lastState=-1;int st=(chase::frame.count>0)*2+world;
     if(st!=lastState){lastState=st;fx::note("scene state: race feed=%d riders, 3d scene=%d\n",chase::frame.count,int(world));}}
    static ULONGLONG rt,lastPass;
    static long pass;
    const double elapsed=rt?std::min(1.0,double(now-rt)/1000.0):0;rt=now;
    // Unlike "world", a live pass cannot be inferred merely from enabled.
    if(H->abi>=5&&pass!=H->camera->rawStamp){pass=H->camera->rawStamp;lastPass=now;}
    const bool live=H->abi>=5?(lastPass&&now-lastPass<1000):world;
    static resume::EmptyScene empty;
    if(!enabled)empty={};
    else if(empty.closed(stage,chase::frame.count,chase::frame.stamp!=0,live,elapsed)){
        fx::note("drone off: spectator scene closed\n");toggle(false);
    }
    if(resumeK.update(enabled,stage,live&&H->camera->installed,key,elapsed)){
        fx::note("drone: same event resumed, stage %d\n",stage);toggle(true);
        if(!chase::frame.count)chase::autoStart=false;
    }
    controls(dc,chase::frame.count>0||world);
    if(!enabled)return;
    if(!H->camera->installed){toggle(false);return;}
    {static ULONGLONG gt;static bool was;const ULONGLONG t=GetTickCount64();const double dt=gt?std::min(1.0,double(t-gt)/1000.0):0;gt=t;
     const bool hands=guardK.update(chase::frame.count,*H->stage,dt);
     if(hands!=was){was=hands;fx::note(hands?"drone: the race feed fell to 0 outside the track (event ending?) - hands off the game camera for 3 s\n":"drone: hands-off period over\n");}
     if(hands||empty.absent>0){H->camera->override_=false;return;}}
    holdExternalCamera();fovDiag();
    {GLint vp[4];glGetIntegerv(GL_VIEWPORT,vp);memset(lens,0,sizeof lens);
     lens[5]=1.73f;lens[0]=vp[2]>0?lens[5]*vp[3]/vp[2]:lens[5];lens[11]=-1;}
    if(!init){
        if(!H->camera->gameValid)return;
        auto W=H->camera->game;
        eye[0]=W[3];eye[1]=W[7]+2.5f;eye[2]=W[11];
        const float heading=atan2f(W[2],W[10]);pitch=asinf(std::clamp(W[6],-1.f,1.f));
        if(!(std::isfinite(eye[0])&&std::isfinite(eye[1])&&std::isfinite(eye[2])&&std::isfinite(heading)&&std::isfinite(pitch)))return;
        resetRig(heading);
        init=true;fx::note("drone start at game camera %.1f %.1f %.1f\n",eye[0],eye[1],eye[2]);
        // Acro / Angle: start standing on the ground next to the own rider (the one
        // the game camera follows), motors off. Throttle above hover arms it.
        if(tune::fmode!=0){
            int best=-1;float bd=12*12;
            for(int i=0;i<chase::frame.count;i++){auto& r=chase::frame.riders[i];if(!chase::valid(r))continue;
                float dx=r.x-W[3],dz=r.z-W[11],d=dx*dx+dz*dz;if(d<bd){bd=d;best=i;}}
            float px=W[3],pz=W[11],c=cosf(heading),s=sinf(heading);
            if(best>=0){auto& r=chase::frame.riders[best];px=r.x+c*1.6f+s*.4f;pz=r.z-s*1.6f+c*.4f;}   // 1.6 m right of the rider, a bit ahead
            float p[3]={px,eye[1],pz},fl=ground::floorFor(p);
            if(fl>-1e8f){eye[0]=px;eye[2]=pz;eye[1]=fl+.02f;}
            pitch=0;acro::begin(heading);acro::armed=false;acro::resting=acro::onGround=true;acro::thrust=0;
            fx::note("acro: start on the ground %s rider, motors off (%.1f %.1f %.1f)\n",best>=0?"next to the":"without a",eye[0],eye[1],eye[2]);
        }
    }
    // Never hand the game a broken camera.
    for(int i=0;i<3;i++)if(!std::isfinite(eye[i])||!std::isfinite(velocity[i])||!std::isfinite(accel[i])){
        fx::note("drone state invalid, reset to game camera\n");init=false;memset(velocity,0,sizeof velocity);memset(accel,0,sizeof accel);chase::reset();return;}
    if(!std::isfinite(body.yaw)||!std::isfinite(ref.yaw)||!std::isfinite(cam.g.pan)||!std::isfinite(cam.g.panWorld)||!std::isfinite(act.g.pan)||!std::isfinite(act.pitch)||!std::isfinite(trk.yaw))resetRig(0);if(!std::isfinite(pitch))pitch=0;if(!std::isfinite(bank))bank=0;
    ground::constrain(eye,velocity);
    // Camera rig (alpha.3): the FPV camera = body yaw + gimbal pan, look pitch; 3rd person, Action and Top Down sit on the body
    // (the Action camera is physically fixed to it, concept 5.4). Acro: rigid on the frame (acro::camera below).
    // 1.4: the 3rd person camera hangs behind the FPV camera's direction in Target Lock (the rider stays in the picture), else behind the body.
    // The Action camera with its own gimbal looks where its gimbal points (act), else like the body (1.3.2).
    const bool actGimbal=view==2&&!acro::active&&tune::g("action_gimbal")>.5f;
    float hc=view==0||(view==1&&ccNow()==rig::CC::TargetLock)?camYaw():actGimbal?rig::wrap(body.yaw+act.g.pan):body.yaw;
    const float lookP=actGimbal?act.pitch:pitch;
    float c=cosf(hc),s=sinf(hc),cp=cosf(lookP),sp=sinf(lookP);
    float x[]={c,0,-s},y[]={-s*sp,cp,-c*sp},z[]={s*cp,sp,c*cp};
    if(acro::active)acro::camera(x,y,z,view==2?tune::g("atilt"):-1000.f);   // full attitude: upside down, flips
    float cb=1,sb=0;   // (the roll of the picture: horizon stabilization below)
    memset(camera,0,sizeof camera);camera[15]=1;
    // Third person: the camera hangs 1.5 m behind and 0.5 m above the drone (blended in),
    // never under the ground; everything else (physics, audio, follow) stays at the drone.
    {static float tp;float dtp=ground::stepDt;tp+=((view==1?1.f:0.f)-tp)*(1-expf(-6.f*dtp));
     for(int i=0;i<3;i++)camEye[i]=eye[i]-z[i]*2.3f*tp+y[i]*.55f*tp;
     // Acro in third person: not rigidly on the tilted quad (that showed sky while
     // hovering with the uptilt, spun the whole picture in flips and looked straight
     // down in fast flight) but a chase camera - behind and above the quad along its
     // direction of travel / its nose, horizon level, always looking at it, following
     // with a little lag.
     if(acro::active&&tp>.01f){
        static double last;LARGE_INTEGER q,f;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&f);
        double now=double(q.QuadPart)/f.QuadPart;float fdt=last>0?std::clamp(float(now-last),0.f,.05f):0.f;last=now;
        static float cy,cpos[3];static bool have;
        float hx=acro::R[2][0],hz=acro::R[2][2];
        if(hx*hx+hz*hz<.09f){hx=acro::R[1][0]*-1;hz=acro::R[1][2]*-1;}   // nose straight up / down: use the belly direction
        float want=atan2f(hx,hz),hv=hypotf(velocity[0],velocity[2]);
        if(hv>4){float vy=atan2f(velocity[0],velocity[2]),w=std::clamp((hv-4)/8,0.f,1.f);want+=chase::wrap(vy-want)*w;}
        if(!have){cy=want;}
        cy+=chase::wrap(want-cy)*(1-expf(-fdt*3.f));
        // Left mouse button held + drag: orbit the camera around the quad (to look at
        // it standing on the ground). The view stays there until the quad flies off
        // faster than 1.5 m/s, then swings back behind it.
        static float oyaw,opit;static POINT lp;static bool drag;
        {DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
         bool lmb=pid==GetCurrentProcessId()&&down(VK_LBUTTON);POINT p;GetCursorPos(&p);
         if(lmb&&drag){oyaw+=(p.x-lp.x)*.008f;opit=std::clamp(opit+(p.y-lp.y)*.006f,-.25f,1.25f);}
         drag=lmb;lp=p;
         float sp=sqrtf(velocity[0]*velocity[0]+velocity[1]*velocity[1]+velocity[2]*velocity[2]);
         if(!lmb&&sp>1.5f){float k=expf(-fdt*1.5f);oyaw=chase::wrap(oyaw)*k;opit*=k;}}
        float el=.295f+opit,oy=cy+oyaw;
        float tgt[3]={eye[0]-sinf(oy)*cosf(el)*2.4f,eye[1]+sinf(el)*2.4f,eye[2]-cosf(oy)*cosf(el)*2.4f};
        float d2=0;for(int i=0;i<3;i++)d2+=(tgt[i]-cpos[i])*(tgt[i]-cpos[i]);
        if(!have||d2>15*15)memcpy(cpos,tgt,12);have=true;
        for(int i=0;i<3;i++)cpos[i]+=(tgt[i]-cpos[i])*(1-expf(-fdt*12.f));
        // a camera arm, not a rope: 1.8-3.2 m from the quad whatever the speed
        // (following by lag alone left it 10-20 m behind in fast flight)
        {float v[3]={cpos[0]-eye[0],cpos[1]-eye[1],cpos[2]-eye[2]},l=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
         float lc=std::clamp(l,1.8f,3.2f);if(l>1e-3f&&lc!=l)for(int i=0;i<3;i++)cpos[i]=eye[i]+v[i]*(lc/l);}
        for(int i=0;i<3;i++)camEye[i]=camEye[i]+(cpos[i]-camEye[i])*tp;
        if(tp>.5f){   // level camera looking at the quad (slightly above it)
            float d[3]={eye[0]-camEye[0],eye[1]+.25f-camEye[1],eye[2]-camEye[2]};
            float hh=atan2f(d[0],d[2]),pp=atan2f(d[1],hypotf(d[0],d[2]));
            float c2=cosf(hh),s2=sinf(hh),cp2=cosf(pp),sp2=sinf(pp);
            float X[]={c2,0,-s2},Y[]={-s2*sp2,cp2,-c2*sp2},Z[]={s2*cp2,sp2,c2*cp2};
            memcpy(x,X,12);memcpy(y,Y,12);memcpy(z,Z,12);}
     }
     if(tp>.01f){float fl=ground::floorAt(camEye[0],camEye[2]);if(fl>-1e8f)camEye[1]=std::max(camEye[1],fl+.25f);}
     float hv=hypotf(velocity[0],velocity[2]);bodyTilt+=(std::clamp(hv*.018f,0.f,.6f)-bodyTilt)*(1-expf(-4.f*dtp));}
    // Horizon stabilization (0-100 %, concept 5.3): takes that share of the roll out of the picture (Stabilized: the small lean; acro: the
    // attitude of the frame). The flight, the body and the movement are never touched. After the 3rd person block (its camera is level).
    {const float pct=hzPct();
     if(acro::active)rig::stabilizeAttitude(x,z,pct,cb,sb);
     else{const float b=rig::stabilizedBank(bank,pct);cb=cosf(b);sb=sinf(b);}}
    if(view==2){   // Action cam: a little higher and further forward than the FPV camera
        const float *up=acro::active?acro::R[1]:y,*fw=acro::active?acro::R[2]:z;
        for(int i=0;i<3;i++)camEye[i]=eye[i]+up[i]*.06f+fw[i]*.03f;}
    if(view==3){   // Top Down: straight above (86 deg down)
        float want=body.yaw;
        if(acro::active){float hx=acro::R[2][0],hz=acro::R[2][2];if(hx*hx+hz*hz<.09f){hx=-acro::R[1][0];hz=-acro::R[1][2];}want=atan2f(hx,hz);}
        static float ty,tvx,tvz,hold,revT;static float lx,lz;static bool haveL;
        const bool rider=chase::mode!=0;
        if(!tdHad){ty=want;tvx=tvz=0;hold=revT=0;haveL=false;}
        float fdt=std::max(ground::stepDt,1e-3f);
        if(rider){   // Rider Up: the rider's smoothed horizontal movement direction, not the bike's instant rotation
            const float px=chase::aim.x,pz=chase::aim.z;
            if(haveL){float dx=px-lx,dz=pz-lz;if(hypotf(dx,dz)>12.f){hold=1.f;tvx=tvz=0;}   // respawn / warp: keep the heading
                else{float k=1-expf(-3.f*fdt);tvx+=(dx/fdt-tvx)*k;tvz+=(dz/fdt-tvz)*k;}}
            lx=px;lz=pz;haveL=true;
            if(hold>0)hold-=fdt;
            float sp=hypotf(tvx,tvz);
            if(sp>3.f&&hold<=0&&!chase::riderCrashed){   // low speed / crash: keep the last stable heading
                float diff=chase::wrap(atan2f(tvx,tvz)-ty);
                if(fabsf(diff)>2.1f){revT+=fdt;if(revT<1.f)diff=0;}else revT=0;   // a reversal must last 1 s (no sudden 180)
                float step=diff*(1-expf(-2.5f*fdt));step=std::clamp(step,-1.6f*fdt,1.6f*fdt);ty+=step;}
            else revT=0;
        }else ty+=chase::wrap(want-ty)*(1-expf(-fdt*8.f));
        tdHad=true;
        const float pt=-1.5f,ct=cosf(pt),st=sinf(pt),cy2=cosf(ty),sy2=sinf(ty);
        float X[]={cy2,0,-sy2},Y[]={-sy2*st,ct,-cy2*st},Z[]={sy2*ct,st,cy2*ct};
        memcpy(x,X,12);memcpy(y,Y,12);memcpy(z,Z,12);cb=1;sb=0;
        float hgt=tune::g("tdh");
        for(int i=0;i<3;i++)camEye[i]=eye[i]-z[i]*hgt;   // always straight above the DRONE (alpha.4 playtest; 1.3.1 centred it on the rider in follow / watch); the heading stays Rider Up
        }
    else tdHad=false;
    for(int i=0;i<3;i++){
        camera[i*4]=x[i]*cb+y[i]*sb;
        camera[i*4+1]=y[i]*cb-x[i]*sb;
        camera[i*4+2]=z[i];
        for(int j=0;j<3;j++)camera[12+j]-=camera[i*4+j]*camEye[i];
    }
    memcpy(glView,camera,sizeof glView);for(int c2=0;c2<4;c2++)glView[c2*4+2]=-camera[c2*4+2];
    auto& w=H->camera->world;
    for(int r=0;r<3;r++){for(int c2=0;c2<3;c2++)w[r*4+c2]=camera[r*4+c2];w[r*4+3]=camEye[r];}
    w[12]=w[13]=w[14]=0;w[15]=1;H->camera->override_=true;
    spatial::fly(eye,camera,velocity);
}
}
