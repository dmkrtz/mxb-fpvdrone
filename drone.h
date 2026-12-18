#pragma once
#include <Xinput.h>
#include "spatial.h"
#include "ground.h"
#include "chase.h"
#include "acro.h"
#include "fovmem.h"
#include "replaycam.h"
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

static bool landing;static int landPh;static float landPos[3];   // "land here" (Select hold / T) in acro
static float fovK=1;static float fovView[4]={1,1,1,1};   // every view keeps its own zoom
static void nextView(){fovView[view]=fovK;view=(view+1)&3;fovK=fovView[view];thirdPerson=view==1||view==3;fx::note("view: %ls\n",viewName(view));}
static int wpAt;static float wpPos[3],wpHead,wpPitch;
struct Saved{bool set;float p[3],h,pt;};static Saved saved[5];
static float drawn[6],bodyTilt,camEye[3],drawnBody[9];static bool drawnAcro;   // drawn: drone pose of the image on screen (model.h)
static float eye[3],heading,pitch,bank,velocity[3],accel[3],camera[16];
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
static float axis(SHORT value){
    float x=value/32768.f;
    float mag=std::max(0.f,(fabsf(x)-.17f)/.83f);
    return copysignf(mag*(.35f+.65f*mag),x);
}
static float trigger(BYTE value){return std::max(0.f,(int(value)-12)/243.f);}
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
static void toggle(bool on){
    tune::set("pan",0.f,false);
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
    float d[3]={sinf(heading)*cosf(pitch),sinf(pitch),cosf(heading)*cosf(pitch)},o[3]={eye[0],eye[1],eye[2]};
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
    wpPos[0]=p[0];wpPos[1]=p[1]+.65f;wpPos[2]=p[2];wpHead=heading;wpPitch=-.12f;wpOn=true;wpAt=0;freeLand=true;
}
static void controls(HDC dc,bool track){
    static bool held;
    static ULONGLONG scan;static double last;
    // Precise frame time: GetTickCount64 ticks in ~16 ms steps, which made the
    // camera move 0 / 16 / 0 / 16 ms per frame - the stutter and the rider "ghosting".
    LARGE_INTEGER q,f;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&f);
    double now=double(q.QuadPart)/double(f.QuadPart);
    float dt=last>0?std::clamp(float(now-last),0.f,.05f):0.f;last=now;
    bool focused=GetForegroundWindow()==WindowFromDC(dc);
    bool pressed=focused&&down(VK_F6);
    if(pressed&&!held&&track)toggle(!enabled);
    held=pressed;
    if(!enabled)return;
    if(!track||(focused&&down(VK_ESCAPE))){toggle(false);return;}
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
    // Without focus keep flying (follower keeps tracking), but ignore pad and keyboard.
    bool kb=focused;
    if(!focused)state={};
    const bool r3Held=(state.Gamepad.wButtons&XINPUT_GAMEPAD_RIGHT_THUMB)!=0;   // R3 + RB / LB = zoom in / out
    {static bool heldSpace;bool sp=kb&&(down('H')||down(VK_SPACE));if(sp&&!heldSpace&&view!=2)hideHud=!hideHud;heldSpace=sp;}
    // Select / V: first person <-> third person (camera behind a small drone model).
    // Select held 0.6 s / T: land where the camera looks.
    {static bool held,switched;static float t;bool b=(state.Gamepad.wButtons&XINPUT_GAMEPAD_BACK)!=0;selHeld=b&&t>.15f&&!switched;
     if(b){t+=dt;if(t>=.6f&&!switched){landHere();switched=true;}}
     else{if(held&&!switched)nextView();t=0;switched=false;}
     held=b;}
    {static bool held;bool b=kb&&down('V');if(b&&!held)nextView();held=b;}
    {static bool held;bool b=kb&&down('T');if(b&&!held)landHere();held=b;}
    // LB / RB (Z / X) tapped: previous / next flight mode in free flight (LB + RB together
    // is hover in acro and never switches).
    {static bool hl,hr,both;static float tl,tr;const auto& gp=state.Gamepad;
     bool lb=((gp.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)&&!r3Held)||(kb&&down('Z')),rb=((gp.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)&&!r3Held)||(kb&&down('X'));
     if(r3Held&&(gp.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)&&(gp.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER))both=true;   // (both: hover wins, no mode step afterwards)
     if(lb&&!hl)tl=0;if(rb&&!hr)tr=0;if(lb)tl+=dt;if(rb)tr+=dt;if(lb&&rb)both=true;
     if(r3Held)tl=tr=1;   // (R3 held: the shoulders zoom)
     if(chase::mode==0&&!both){if(!lb&&hl&&tl<.4f){tune::stepMode(-1);landing=false;}if(!rb&&hr&&tr<.4f){tune::stepMode(1);landing=false;}}
     if(!lb&&!rb)both=false;hl=lb;hr=rb;}
    // M: drone sound on / off (Ctrl+M is left alone - other plugins use it)
    {static bool held;bool b=kb&&down('M')&&!down(VK_CONTROL);if(b&&!held)tune::toggleSound();held=b;}
    // Ctrl+D: debug values in the HUD and the follow log.
    {static bool held;bool b=kb&&down(VK_CONTROL)&&down('D');if(b&&!held)chase::debug=!chase::debug;held=b;}
    const auto& g=state.Gamepad;
    {static bool heldStart=true;bool st=g.wButtons&XINPUT_GAMEPAD_START;
     if(st&&!heldStart){heldStart=st;toggle(false);return;}heldStart=st;}   // Options/Menu = F6
    float climb=trigger(g.bRightTrigger)-trigger(g.bLeftTrigger)+(!kb?0:down('E')-down('Q'));
    float turn=axis(g.sThumbRX)+(!kb?0:down(VK_RIGHT)-down(VK_LEFT));
    float forward=axis(g.sThumbLY)+(!kb?0:down('W')-down('S'));
    float strafe=axis(g.sThumbLX)+(!kb?0:down('D')-down('A'));
    // D-pad up/down (PageUp/PageDown): field of view, narrower <-> wider (needs loader ABI 4).
    // Acro family: D-pad up / down (Home / End) tilts the FPV camera instead (uptilt,
    // 0-60 deg, saved when released); the FOV then stays on PageUp / PageDown.
    bool camKeys=chase::mode==0&&(view==3||tune::fmode!=0);   // D-pad up / down: camera tilt (acro)
    const char* camId=view==2?"atilt":view==3?"tdh":"uptilt";const float camSpd=view==3?6.f:25.f;
    {static bool was;float c=camKeys?float(bool(g.wButtons&XINPUT_GAMEPAD_DPAD_UP))-float(bool(g.wButtons&XINPUT_GAMEPAD_DPAD_DOWN))+(!kb?0:down(VK_HOME)-down(VK_END)):0.f;
     static const char* wasId;
     if(c!=0){if(wasId&&strcmp(wasId,camId)){tune::set(wasId,roundf(tune::g(wasId)),true);}tune::set(camId,tune::g(camId)+c*camSpd*dt,false);was=true;wasId=camId;}
     else if(was){was=false;tune::set(wasId,roundf(tune::g(wasId)),true);fx::note("%s %.0f\n",wasId,tune::g(wasId));}}
    if(H->abi>=4){bool bothSh=(g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)&&(g.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER);
        float z=(r3Held&&!bothSh)?float(bool(g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER))-float(bool(g.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)):0.f;z+=!kb?0:down(VK_NEXT)-down(VK_PRIOR);   // R3 + RB zoom in, R3 + LB out; PageUp in / PageDown out (not with LB + RB = hover)
        if(z!=0)fovK=std::clamp(fovK*expf(z*.9f*dt),.1f,1.f);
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
    {static bool heldL,heldR;bool l=g.wButtons&XINPUT_GAMEPAD_DPAD_LEFT,r=g.wButtons&XINPUT_GAMEPAD_DPAD_RIGHT;
     l=l||(kb&&down(VK_OEM_COMMA));r=r||(kb&&down(VK_OEM_PERIOD));
     if(!(acro::active&&chase::mode==0)){if(l&&!heldL)chase::cycle=-1;if(r&&!heldR)chase::cycle=1;}   // rider selection (not while flying acro: a stray touch must not start Follow)
     heldL=l;heldR=r;}
    // Cinema drone mode (G / R3 + Y): the FPV camera pans up to 45 deg off the flight direction while the
    // drone flies straight on (never in acro: a racing drone's camera is fixed). Free flight: R3 held + right
    // stick X (rate, stays where it is; J / K on the keyboard); follow / watch / locked on: right stick X
    // (springs back; J / K). The pan is kept when the view changes; only the FPV view shows it.
    {bool cine=tune::g("cinema")>.5f&&!acro::active;
     static float panV;static bool gH;
     {bool k=kb&&down('G');if(k&&!gH){bool on=tune::g("cinema")<=.5f;tune::set("cinema",on?1.f:0.f,true);fx::note("cinema drone mode %s (G)\n",on?"on":"off");}gH=k;}
     float rx=axis(g.sThumbRX),kk=!kb?0.f:float(down('K'))-float(down('J'));
     const float lim=45.f;
     if(cine){
        if(chase::mode){float in=std::clamp(rx+kk,-1.f,1.f);panV+=(in*lim-panV)*(1-expf(-8.f*dt));}
        else{float in=std::clamp((r3Held?rx:0.f)+kk,-1.f,1.f);
            if(fabsf(in)>.05f)panV+=in*90.f*dt;else if(fabsf(panV)<2.f)panV=0;   // magnetic centre
            static bool lat;if(r3Held)lat=true;else if(lat&&fabsf(rx)<.1f)lat=false;
            if(lat)turn-=rx;}   // R3 + RS X pans; after R3 is released the stick must return to centre before it turns the drone
        panV=std::clamp(panV,-lim,lim);}
     else{panV+=(0-panV)*(1-expf(-8.f*dt));if(fabsf(panV)<.05f)panV=0;}
     tune::set("pan",panV,false);
     {static bool rsMoved;if(!r3Held)rsMoved=false;else if(fabsf(rx)>.05f)rsMoved=true;panUsed=rsMoved;}}   // (R3 + RS X: no viewpoint on release)

    // Viewpoints: R3 steps through them (overview over the middle of the track, then
    // the saved ones); keys 0 = overview, 1-4 = fly to a saved point, Ctrl+1-4 = save
    // the current position and view there. Any stick input takes over again.
    {static bool hR,hK[5];bool r3=g.wButtons&XINPUT_GAMEPAD_RIGHT_THUMB;
     auto go=[&](int i){
        if(i==0){float c[3],ext;if(!chase::center(c,ext)){fx::note("viewpoint: no track centre\n");return;}
            wpPos[0]=c[0];wpPos[2]=c[2];wpPos[1]=c[1]+std::clamp(ext*.45f,25.f,90.f);wpHead=heading;wpPitch=-1.35f;}
        else{if(!saved[i].set)return;memcpy(wpPos,saved[i].p,12);wpHead=saved[i].h;wpPitch=saved[i].pt;}
        wpOn=true;wpAt=i;if(chase::mode==2)chase::mode=1;   // keep watching the rider from there
        fx::note("viewpoint %d: fly to %.0f %.0f %.0f\n",i,wpPos[0],wpPos[1],wpPos[2]);};
     static bool zoomed;if(r3&&!hR)zoomed=false;if(panUsed)zoomed=true;if(r3&&(g.wButtons&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER|XINPUT_GAMEPAD_Y)))zoomed=true;
     if(!r3&&hR&&!zoomed&&!acro::active){int n=wpOn?wpAt:-1;for(int k=0;k<5;k++){n=(n+1)%5;if(n==0||saved[n].set)break;}go(n);}hR=r3;   // R3 tap (on release) = next viewpoint
     for(int i=0;i<5;i++){bool k=kb&&down('0'+i);
        if(k&&!hK[i]){if(i>0&&down(VK_CONTROL)){saved[i].set=true;memcpy(saved[i].p,eye,12);saved[i].h=heading;saved[i].pt=pitch;fx::note("viewpoint %d saved\n",i);}
                      else go(i);}
        hK[i]=k;}
     if(wpOn&&fabsf(forward)+fabsf(strafe)+fabsf(climb)>.3f)wpOn=false;}
    if(!wpOn)freeLand=false;
    if(freeLand&&!landDoneT&&fabsf(wpPos[0]-eye[0])+fabsf(wpPos[1]-eye[1])+fabsf(wpPos[2]-eye[2])<.25f)landDoneT=GetTickCount64();   // free flight: arrived
    if(landedMark&&(!acro::active||!acro::resting||chase::mode))landedMark=false;   // took off: the cross goes
    aimOk=chase::mode==0&&selHeld&&aimGround(aimPos);   // only while a landing is being aimed (Select held)
    {auto n=[](SHORT v){return std::clamp(v/32767.f,-1.f,1.f);};acro::stk[0]=n(g.sThumbLX);acro::stk[1]=n(g.sThumbLY);acro::stk[2]=n(g.sThumbRX);acro::stk[3]=n(g.sThumbRY);}   // OSD sticks, every mode
    if(!acro::active){signal=1;crt=0;}   // the video range applies to free acro flight
    if(infoUntil&&(g.wButtons&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_START)))infoUntil=0;   // any button closes the note
    // R3 + Y: Cinema drone mode on / off (the R3 combos do not reach the follower buttons)
    {static bool hy;bool y=r3Held&&(g.wButtons&XINPUT_GAMEPAD_Y);if(y&&!hy){bool on=tune::g("cinema")<=.5f;tune::set("cinema",on?1.f:0.f,true);fx::note("cinema drone mode %s\n",on?"on":"off");}hy=y;}
    if(chase::update(((g.wButtons&XINPUT_GAMEPAD_A)&&!r3Held)||(kb&&down('L')),
        ((g.wButtons&XINPUT_GAMEPAD_Y)&&!r3Held)||(kb&&down('F')),
        ((g.wButtons&XINPUT_GAMEPAD_X)&&!r3Held)||(kb&&down('C')),
        ((g.wButtons&XINPUT_GAMEPAD_B)&&!r3Held)||(kb&&down('R')),
        strafe,forward,climb,dt,camera,lens,eye,velocity,heading,pitch,bank)){memset(accel,0,sizeof accel);ground::land=0;
        // follow / watch flies itself: acro is off (it restarts level when the rider is let go)
        if(acro::active){acro::active=false;bank=0;fx::note("acro: off (rider locked)\n");}
        return;}
    // Acro / Angle: real attitude, Mode 2 sticks (acro.h). Only in free flight;
    // locking a rider hands the camera back to the lock.
    bool wantAcro=tune::fmode!=0&&chase::mode==0;
    if(wantAcro&&!acro::active){acro::begin(heading);memset(accel,0,sizeof accel);wpOn=false;landing=false;}
    if(!wantAcro&&acro::active){acro::active=false;pitch=std::clamp(pitch,-1.43f,1.43f);bank=0;fx::note("acro: off\n");}
    if(acro::active){
        wpOn=false;
        float hv=acro::hoverThr(),thr,yaw,pit,rol;
        if(tune::layout==0){   // Game: like the cinematic flight - LS moves (tilts), RS turns, RT / LT up / down
            pit=acro::stick(g.sThumbLY);rol=acro::stick(g.sThumbLX);yaw=acro::stick(g.sThumbRX);
            thr=hv+(1-hv)*trigger(g.bRightTrigger)-hv*trigger(g.bLeftTrigger);
        }else{                 // Mode 2: LS throttle / yaw, RS pitch / roll
            yaw=acro::stick(g.sThumbLX);pit=acro::stick(g.sThumbRY);rol=acro::stick(g.sThumbRX);
            float ls=acro::stick(g.sThumbLY);
            switch(tune::thrIn){
                case 0:thr=trigger(g.bRightTrigger);break;
                case 1:thr=(ls+1)*.5f;break;
                default:thr=ls<0?hv*(1+ls):hv+(1-hv)*ls;}
        }
        if(view==3&&tune::layout==1){   // Top Down: centre = hold the height, up / down climb / sink
            float ls=acro::stick(g.sThumbLY);thr=ls<0?hv*(1+ls):hv+(1-hv)*ls;thr=std::clamp(thr+(1-hv)*trigger(g.bRightTrigger)-hv*trigger(g.bLeftTrigger),0.f,1.f);}
        acro::forceAngle=acro::holdAlt=view==3;acro::panOn=view==0;
        if(tune::invPitch)pit=-pit;
        // land here: fly over the spot, then sink onto it, level; any stick takes over
        if(landing){bool any=fabsf(acro::stk[0])>.35f||fabsf(acro::stk[2])>.35f||fabsf(acro::stk[3])>.35f||(tune::layout==0&&fabsf(acro::stk[1])>.35f)||trigger(g.bRightTrigger)>.3f||trigger(g.bLeftTrigger)>.3f;
            if(any||acro::resting){landing=false;if(!any){acro::armed=false;landedMark=true;landDoneT=GetTickCount64();}   // down: motors off, throttle up arms again
                fx::note(any?"land: cancelled\n":"land: down, motors off\n");}
            else{pit=rol=yaw=0;acro::leveling=true;float dx=landPos[0]-eye[0],dz=landPos[2]-eye[2];
                if(landPh==0&&hypotf(dx,dz)<.8f){landPh=1;fx::note("land: over the spot, sinking\n");}
                thr=landPh==0?hv:hv*.55f;}}
        yaw+=!kb?0:down(VK_RIGHT)-down(VK_LEFT);pit+=!kb?0:down('W')-down('S');rol+=!kb?0:down('D')-down('A');
        if(pad<0)thr=hv;   // keyboard only: hover unless E / Q / Shift
        if(kb&&(down('E')||down('Q')||down(VK_SHIFT)))thr=down(VK_SHIFT)?1.f:down('E')?std::min(1.f,hv+.4f):0.f;
        bool padL=g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER,padR=g.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER,hov=padL&&padR;   // LB + RB = hover, with priority over zoom / R3
        bool lb=(padL&&(!r3Held||hov))||(kb&&down('Z')),rb=(padR&&(!r3Held||hov))||(kb&&down('X'));
        if(landing)lb=rb=false;
        acro::fly(thr,std::clamp(yaw,-1.f,1.f),std::clamp(pit,-1.f,1.f),std::clamp(rol,-1.f,1.f),lb,rb,dt,velocity);
        if(landing&&landPh==0){float t[3]={landPos[0],landPos[1]+1.2f,landPos[2]},d[3],D=0;for(int i=0;i<3;i++){d[i]=t[i]-eye[i];D+=d[i]*d[i];}D=sqrtf(D);
            float sp=std::min(tune::g("boost")*.6f,D*1.1f),k=1-expf(-3.f*dt);
            for(int i=0;i<3;i++)velocity[i]+=((D>.05f?d[i]/D*sp:0.f)-velocity[i])*k;}
        // heading / pitch / bank of the camera, for everything that still uses them
        // (shadow, lock picking, sound, viewpoints, leaving acro)
        float x[3],y[3],z[3];acro::camera(x,y,z);
        heading=atan2f(z[0],z[2]);pitch=asinf(std::clamp(z[1],-1.f,1.f));
        float c=cosf(heading),sn=sinf(heading),cp=cosf(pitch),sp=sinf(pitch);
        float xl[3]={c,0,-sn},yl[3]={-sn*sp,cp,-c*sp};
        bank=atan2f(acro::dot(x,yl),acro::dot(x,xl));
    }else{
        float tilt=axis(g.sThumbRY)+(!kb?0:down(VK_UP)-down(VK_DOWN));
        const float roll=0;   // (LB / RB switch the flight mode now)
        if(chase::mode)turn=tilt=0;
        // Turning has a little inertia (rates ramp in ~0.1 s), like a real quad's yaw.
        static float yawRate,tiltRate;
        yawRate+=(turn*1.65f-yawRate)*(1-expf(-dt*10.f));tiltRate+=(tilt*1.25f-tiltRate)*(1-expf(-dt*12.f));
        heading+=dt*yawRate;
        pitch=std::clamp(pitch+dt*tiltRate,-1.43f,1.43f);
        float blend=1-expf(-dt*5.f);
        // A gentle lean with the sideways stick only (max ~6 deg, less when locked).
        // Leaning by the measured acceleration rolled the picture 25-30 deg and
        // flipped sides while orbiting a locked rider (the camera turns with him).
        bank+=blend*(.65f*roll-.1f*strafe*(chase::mode?.6f:1.f)-.05f*turn-bank);
        float speed=(g.wButtons&XINPUT_GAMEPAD_LEFT_THUMB)||(kb&&down(VK_SHIFT))?tune::g("boost"):tune::g("manual");
        float target[]={speed*(sinf(heading)*forward+cosf(heading)*strafe),speed*.66f*climb,
                        speed*(cosf(heading)*forward-sinf(heading)*strafe)};
        if(wpOn){float dx=wpPos[0]-eye[0],dy=wpPos[1]-eye[1],dz=wpPos[2]-eye[2],D=sqrtf(dx*dx+dy*dy+dz*dz);
            float sp=std::min(tune::g("boost"),D*1.1f);   // slows down as it arrives
            if(D>.05f){target[0]=dx/D*sp;target[1]=dy/D*sp;target[2]=dz/D*sp;}else target[0]=target[1]=target[2]=0;
            if(chase::mode==0){float k=1-expf(-1.8f*dt);heading+=chase::wrap(wpHead-heading)*k;pitch+=(wpPitch-pitch)*k;}}
        // Momentum: speed follows the sticks as a damped spring (damping 0.82), so a
        // stop or a change of direction overshoots slightly (~1.5 %) and settles, instead of
        // the old exponential that crept to a dead stop. Viewpoint flights stay calm.
        {const float w=wpOn?3.5f:5.5f,z=wpOn?1.f:.82f;
         int n=std::max(1,int(ceilf(dt/.01f)));float h=dt/n;
         for(int k=0;k<n;k++)for(int i=0;i<3;i++){accel[i]+=(w*w*(target[i]-velocity[i])-2*z*w*accel[i])*h;velocity[i]+=accel[i]*h;}}
    }
    // Riders are solid: the drone is pushed out of a 1.6 m bubble around each bike
    // (it flew straight through riders and bikes before).
    for(int i=0;i<chase::frame.count;i++){auto& r=chase::frame.riders[i];if(!chase::valid(r))continue;
        auto q=chase::point(r);float dx=eye[0]-q.x,dz=eye[2]-q.z,dy=eye[1]-q.y,d=hypotf(dx,dz);
        if(d>=1.6f||dy<-1.4f||dy>1.1f)continue;
        if(d<.05f){dx=sinf(heading);dz=cosf(heading);d=1;}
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
// Per frame, from the SwapBuffers hook.
static void frame(HDC dc){
    releaseSpace();
    // Off the track (pit menu, replay, spectate) the game's UI is made invisible by the loader.
    H->frame3d->hideUi=enabled&&*H->stage!=2;
    {static int was=-1;int now=H->frame3d->hideUi*10+*H->stage;if(now!=was){was=now;fx::note("ui hide=%d stage=%d\n",H->frame3d->hideUi,*H->stage);}}
    {static int lastStage=-1;int st=*H->stage;
     if(enabled&&lastStage>=0&&st!=lastStage){fx::note("drone off: session changed (%d -> %d)\n",lastStage,st);toggle(false);}
     lastStage=st;
     // replay from the main menu closed (back to the menu): no riders for 1.5 s
     static ULONGLONG gone;if(enabled&&st==0&&chase::frame.count==0){if(!gone)gone=GetTickCount64();else if(GetTickCount64()-gone>1500){fx::note("drone off: replay closed\n");toggle(false);gone=0;}}else gone=0;}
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
    controls(dc,chase::frame.count>0||world);
    if(!enabled)return;
    if(!H->camera->installed){toggle(false);return;}
    {GLint vp[4];glGetIntegerv(GL_VIEWPORT,vp);memset(lens,0,sizeof lens);
     lens[5]=1.73f;lens[0]=vp[2]>0?lens[5]*vp[3]/vp[2]:lens[5];lens[11]=-1;}
    if(!init){
        if(!H->camera->gameValid)return;
        auto W=H->camera->game;
        eye[0]=W[3];eye[1]=W[7]+2.5f;eye[2]=W[11];
        heading=atan2f(W[2],W[10]);pitch=asinf(std::clamp(W[6],-1.f,1.f));
        if(!(std::isfinite(eye[0])&&std::isfinite(eye[1])&&std::isfinite(eye[2])&&std::isfinite(heading)&&std::isfinite(pitch)))return;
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
    if(!std::isfinite(heading))heading=0;if(!std::isfinite(pitch))pitch=0;if(!std::isfinite(bank))bank=0;
    ground::constrain(eye,velocity);
    // Cinema mode: the camera looks up to 45 deg off the flight direction (pan is 0 in acro)
    float hc=(acro::active||view!=0)?heading:heading+tune::g("pan")*.0174533f;   // only the FPV camera pans
    float c=cosf(hc),s=sinf(hc),cp=cosf(pitch),sp=sinf(pitch);
    float x[]={c,0,-s},y[]={-s*sp,cp,-c*sp},z[]={s*cp,sp,c*cp};
    if(acro::active)acro::camera(x,y,z,view==2?tune::g("atilt"):-1000.f);   // full attitude: upside down, flips
    float cb=acro::active?1.f:cosf(bank),sb=acro::active?0.f:sinf(bank);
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
    if(view==2){   // Action cam: a little higher and further forward than the FPV camera
        const float *up=acro::active?acro::R[1]:y,*fw=acro::active?acro::R[2]:z;
        for(int i=0;i<3;i++)camEye[i]=eye[i]+up[i]*.06f+fw[i]*.03f;}
    if(view==3){   // Top Down: straight above (86 deg down)
        float want=heading;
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
        for(int i=0;i<3;i++)camEye[i]=(rider?(i==0?chase::aim.x:i==1?chase::aim.y:chase::aim.z):eye[i])-z[i]*hgt;   // in follow centred on the rider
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
