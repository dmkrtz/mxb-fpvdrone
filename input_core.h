#pragma once
// Central input layer of the drone (1.4 alpha.1). Pure logic: no Windows, no game, no globals,
// so tools/input_test.cpp compiles it natively and compares it with the 1.3.2 evaluation.
//
//   device snapshot (Raw) -> bindings -> detectors (edge, tap / hold, shoulder chord) -> Frame
//
// Frame holds logical actions and axes; drone.h only reads Frame, never a device. alpha.1 binds exactly
// what 1.3.2 had (Bindings::defaults), so nothing changes for the player. Later milestones change the
// binding table and the detectors' callers, not the code that flies the drone.
// Times are the frame time summed up (dt, from QPC in input.h), never GetTickCount64 (A14).
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <vector>
namespace input {

// Pad buttons: the XInput values (input.h asserts that), so a snapshot can be copied straight from XINPUT_GAMEPAD.
enum Pad : uint16_t {P_UP=0x1,P_DOWN=0x2,P_LEFT=0x4,P_RIGHT=0x8,P_START=0x10,P_BACK=0x20,P_L3=0x40,P_R3=0x80,
                     P_LB=0x100,P_RB=0x200,P_A=0x1000,P_B=0x2000,P_X=0x4000,P_Y=0x8000};
enum Key : uint8_t {K_F6,K_ESC,K_H,K_SPACE,K_V,K_T,K_Z,K_X,K_M,K_CTRL,K_D,K_G,K_J,K_K,K_L,K_F,K_C,K_R,K_W,K_A,K_S,K_E,K_Q,
                    K_SHIFT,K_LEFT,K_RIGHT,K_UP,K_DOWN,K_HOME,K_END,K_PGUP,K_PGDN,K_COMMA,K_PERIOD,K_0,K_1,K_2,K_3,K_4,
                    K_N,K_BACK,   // alpha.5: N = Action gimbal on / off, Backspace = cancel / release (Modern B)
                    K_B,K_Y,      // alpha.5d: B = align the body to the target (Modern, manual Target Lock), Y = Reset Shot
                    K_ENTER,      // alpha.6: confirm in the Quick Menu
                    K_COUNT,K_NONE=255};

// One sampled instant of all devices.
struct Raw{
    bool focused=false;             // the game window has the focus: without it keyboard and pad are ignored (the drone keeps flying)
    bool padOk=true;                // a controller is connected (alpha.5: a disconnect cancels the detectors like a focus loss)
    uint16_t buttons=0;int16_t lx=0,ly=0,rx=0,ry=0;uint8_t lt=0,rt=0;
    bool key[K_COUNT]={};
    bool keyMenu=false;             // alpha.6: the player's own Quick Menu key (a Windows key code in the settings, sampled by input.h); false = none
};

// Presentation only. Edges switch hints, a held stick or trigger cannot steal them back.
struct HintDevice {
    bool pad=false,analog=false,mouse=false;
    Raw prev{};
    void sample(const Raw& r,bool clicked=false){
        if(!r.focused){prev=r;mouse=clicked;return;}
        bool keys=(clicked&&!mouse)||(r.keyMenu&&!prev.keyMenu);
        for(int i=0;i<K_COUNT;++i)keys|=r.key[i]&&!prev.key[i];
        const int peak=std::max({std::abs(int(r.lx)),std::abs(int(r.ly)),std::abs(int(r.rx)),std::abs(int(r.ry)),
                                 int(r.lt)*128,int(r.rt)*128});
        const bool strong=r.padOk&&peak>9830;
        if(!r.padOk||keys)pad=false;
        else if((r.buttons&~prev.buttons)||(strong&&!analog))pad=true;
        analog=strong||(r.padOk&&analog&&peak>6553);
        prev=r;mouse=clicked;
    }
};

// Logical actions that have a binding. Axes (sticks, direction keys) are not actions: they are combined in Frame.
enum Act : uint8_t {A_TOGGLE,A_EXIT_KEY,A_EXIT_PAD,A_SELECT,A_HIDE_HUD,A_VIEW_KEY,A_LAND_KEY,A_SHOULDER_L,A_SHOULDER_R,A_SOUND,A_DEBUG,
                    A_CINEMA_KEY,A_CINEMA_PAD,A_RIDER_PREV,A_RIDER_NEXT,A_LOCK,A_FOLLOW,A_LINE,A_ZERO,A_BOOST,
                    A_CANCEL,A_RECENTER,A_GIMBAL_KEY,A_COUNT};   // (alpha.5: the last three exist in Modern only)
enum Dev : uint8_t {D_PAD,D_KEY};
// One way to trigger an action. pad: code is a button; key: code is a Key. The modifiers say which pad buttons /
// keys must (not) be held at the same time ("A without R3", "D with Ctrl").
struct Bind{Dev dev;uint16_t code;uint16_t padWith=0,padWithout=0;uint8_t keyWith=K_NONE,keyWithout=K_NONE;};
struct Bindings{
    std::vector<Bind> b[A_COUNT];
    void add(Act a,Bind x){b[a].push_back(x);}
    // 1.3.2 layout, unchanged.
    static Bindings defaults(){
        Bindings s;
        auto pad=[&](Act a,uint16_t c,uint16_t with=0,uint16_t without=0){Bind x{D_PAD,c};x.padWith=with;x.padWithout=without;s.add(a,x);};
        auto key=[&](Act a,Key c,uint8_t with=K_NONE,uint8_t without=K_NONE){Bind x{D_KEY,c};x.keyWith=with;x.keyWithout=without;s.add(a,x);};
        key(A_TOGGLE,K_F6);key(A_EXIT_KEY,K_ESC);pad(A_EXIT_PAD,P_START);pad(A_SELECT,P_BACK);
        key(A_HIDE_HUD,K_H);key(A_HIDE_HUD,K_SPACE);key(A_VIEW_KEY,K_V);key(A_LAND_KEY,K_T);
        pad(A_SHOULDER_L,P_LB,0,P_R3);key(A_SHOULDER_L,K_Z);pad(A_SHOULDER_R,P_RB,0,P_R3);key(A_SHOULDER_R,K_X);   // (R3 held: the shoulders zoom)
        key(A_SOUND,K_M,K_NONE,K_CTRL);key(A_DEBUG,K_D,K_CTRL);   // Ctrl+M is left to other plugins
        key(A_CINEMA_KEY,K_G);pad(A_CINEMA_PAD,P_Y,P_R3);
        pad(A_RIDER_PREV,P_LEFT);key(A_RIDER_PREV,K_COMMA);pad(A_RIDER_NEXT,P_RIGHT);key(A_RIDER_NEXT,K_PERIOD);
        pad(A_LOCK,P_A,0,P_R3);key(A_LOCK,K_L);pad(A_FOLLOW,P_Y,0,P_R3);key(A_FOLLOW,K_F);
        pad(A_LINE,P_X,0,P_R3);key(A_LINE,K_C);pad(A_ZERO,P_B,0,P_R3);key(A_ZERO,K_R);
        pad(A_BOOST,P_L3);key(A_BOOST,K_SHIFT);
        key(A_GIMBAL_KEY,K_N);   // (both schemes: the Action gimbal on the keyboard)
        return s;
    }
    // Modern (alpha.5a): no R3 modifier. The pad buttons below only count without Select (Select is a chord layer until the Quick Menu of alpha.6).
    static Bindings modern(){
        Bindings s;
        auto pad=[&](Act a,uint16_t c,uint16_t without=P_BACK){Bind x{D_PAD,c};x.padWithout=without;s.add(a,x);};
        auto key=[&](Act a,Key c,uint8_t with=K_NONE,uint8_t without=K_NONE){Bind x{D_KEY,c};x.keyWith=with;x.keyWithout=without;s.add(a,x);};
        key(A_TOGGLE,K_F6);key(A_EXIT_KEY,K_ESC);pad(A_EXIT_PAD,P_START,0);pad(A_SELECT,P_BACK,0);
        key(A_HIDE_HUD,K_H);key(A_HIDE_HUD,K_SPACE);key(A_VIEW_KEY,K_V);key(A_LAND_KEY,K_T);
        key(A_SHOULDER_L,K_Z);key(A_SHOULDER_R,K_X);   // keyboard Z / X: flight mode - / + (the pad shoulders zoom)
        key(A_SOUND,K_M,K_NONE,K_CTRL);key(A_DEBUG,K_D,K_CTRL);
        key(A_CINEMA_KEY,K_G);pad(A_CINEMA_PAD,P_X);
        pad(A_RIDER_PREV,P_LEFT);key(A_RIDER_PREV,K_COMMA);pad(A_RIDER_NEXT,P_RIGHT);key(A_RIDER_NEXT,K_PERIOD);
        pad(A_LOCK,P_A);key(A_LOCK,K_L);pad(A_FOLLOW,P_Y);key(A_FOLLOW,K_F);
        key(A_LINE,K_C);key(A_ZERO,K_R);
        pad(A_BOOST,P_L3,0);key(A_BOOST,K_SHIFT);
        pad(A_CANCEL,P_B);key(A_CANCEL,K_BACK);pad(A_RECENTER,P_R3);
        key(A_GIMBAL_KEY,K_N);
        return s;
    }
};
enum class Scheme{Modern=0,Classic=1};
// What the detectors need to know about the flight state (alpha.5). Only Modern reads it (A / Y / B and the shoulders depend on it).
struct Ctx{int chase=0;bool acro=false;bool align=false;   // align (alpha.5d): the body can be aligned to the target now (Modern, manual Target Lock); not part of the comparison
    bool operator==(const Ctx& o)const{return chase==o.chase&&acro==o.acro;}};

// Stick curve and trigger dead zone of 1.3.2 (17 % radial-ish, 12/255 for triggers). Unchanged; the dead zones are a later milestone.
inline float axis(int16_t value){
    float x=value/32768.f;
    float mag=std::max(0.f,(std::fabs(x)-.17f)/.83f);
    return std::copysign(mag*(.35f+.65f*mag),x);
}
inline float trigger(uint8_t value){return std::max(0.f,(int(value)-12)/243.f);}   // (the 1.3.2 function; triggerC below takes the dead zone)
// ---- alpha.5f: calibration and accessibility ("Cal") ----
// One struct, one place. The DEFAULT values are exactly the 1.3.2 behaviour (bit-equal: tools/input_test.sh runs with them); the F8 page "Controller"
// and the drone's own Quick Menu change them through tune.h. Dead zones are applied ONCE, here (flight sticks); Acro keeps its own stick function
// (acro.h, dead zone `acDz`, expo and rates there) and never sees the flight dead zone twice. Nothing here is ever "learned" from the sticks:
// the rest-position meter (Diag) only shows what it measures.
struct Cal{
    float dzL=.17f,dzR=.17f;          // flight stick dead zones (fraction of full deflection), left / right
    int   dzT=12;                      // trigger dead zone, raw units of 255 (1.3.2: 12)
    float sens=1.f;                    // flight stick sensitivity (multiplies the curve output, full stick is reached earlier above 1; clamped to +-1)
    float quad=.65f;                   // share of the quadratic part of the curve (1.3.2: .35 linear + .65 quadratic)
    float acDz=.05f;                   // Acro stick dead zone (acro.h reads it; presets set it)
    float holdK=1.f;                   // hold durations (Select 0.6 s, R3 0.5 s, F6 0.5 s) times this
    bool  toggleBoost=false;           // L3 / Shift switch Boost on and off instead of holding it
    bool  stepZoom=false;              // LB / RB: one zoom step per press instead of a continuous zoom
    bool  swapSticks=false;            // left and right stick swapped (not in Acro)
    bool  single=false;                // Single Stick Broadcasting profile (Modern layer, no right stick, no chords for ordinary operation)
    bool  menuTap=false;               // Select tap opens the Quick Menu (alpha.6) instead of the next view
    bool  classicChord=false;          // alpha.6: Classic: R3 + Select opens the Quick Menu (drone.h sets it; off = the 1.3.2 evaluation, bit-equal)
    bool operator==(const Cal& o)const{return dzL==o.dzL&&dzR==o.dzR&&dzT==o.dzT&&sens==o.sens&&quad==o.quad&&acDz==o.acDz&&holdK==o.holdK&&toggleBoost==o.toggleBoost&&stepZoom==o.stepZoom&&swapSticks==o.swapSticks&&single==o.single&&menuTap==o.menuTap&&classicChord==o.classicChord;}
    // Out-of-range or non-finite values (a hand-edited file, a failed import) fall back to the nearest safe value, NaN to the default.
    static float fin(float v,float lo,float hi,float def){return std::isfinite(v)?std::clamp(v,lo,hi):def;}
    Cal safe()const{Cal c=*this;c.dzL=fin(dzL,0.f,.6f,.17f);c.dzR=fin(dzR,0.f,.6f,.17f);c.dzT=std::clamp(dzT,0,100);c.sens=fin(sens,.25f,2.5f,1.f);
        c.quad=fin(quad,0.f,.95f,.65f);c.acDz=fin(acDz,0.f,.5f,.05f);c.holdK=fin(holdK,.4f,3.f,1.f);return c;}
};
inline Cal g_cal;   // written by drone.h once per frame from the settings; read by the layer and by trigger()
// The stick curve of 1.3.2 with an adjustable dead zone, curve and sensitivity. At the defaults every operation is the one of axis() below.
inline float axisC(int16_t value,float dead,float quad,float sens){
    const float x=value/32768.f;
    const float den=dead==.17f?.83f:1.f-dead;
    const float mag=std::max(0.f,(std::fabs(x)-dead)/den);
    const float lin=quad==.65f?.35f:1.f-quad;
    const float y=std::copysign(mag*(lin+quad*mag),x);
    return sens==1.f?y:std::clamp(y*sens,-1.f,1.f);
}
inline float triggerC(uint8_t value,int dead){return std::max(0.f,(int(value)-dead)/(255.f-dead));}
// Frame time from two QPC readings (seconds): same clamp as 1.3.2 (a stall must not jump the flight; the first call gives 0).
inline float frameDt(double& last,double now){float dt=last>0?std::clamp(float(now-last),0.f,.05f):0.f;last=now;return dt;}

// ---- detectors (each one keeps its own latch, so a consumed press never fires a second action) ----
struct Edge{bool h=false;bool rise(bool b){bool r=b&&!h;h=b;return r;}};
// Tap / hold on one button. Exactly one outcome per press: hold fires once at holdAt seconds, a tap fires on
// release if the hold did not. aim: held long enough (0.15 s) to start aiming, until the hold fired.
struct TapHold{
    float t=0;bool held=false,switched=false;
    struct R{bool aim=false,tap=false,hold=false;};
    R step(bool b,float dt,float holdAt=.6f,float aimAt=.15f){
        R r;r.aim=b&&t>aimAt&&!switched;
        if(b){t+=dt;if(t>=holdAt&&!switched){r.hold=true;switched=true;}}
        else{if(held&&!switched)r.tap=true;t=0;switched=false;}
        held=b;return r;
    }
};
// LB / RB tapped (shorter than tapMax): previous / next flight mode. Both shoulders together (or R3 plus both)
// never step, also not when they are let go one after the other. The caller decides whether a step applies.
struct ShoulderTap{
    bool hl=false,hr=false,both=false;float tl=0,tr=0;
    struct R{bool prev=false,next=false;};
    R step(bool lb,bool rb,bool r3AndBothPad,bool r3,float dt,float tapMax=.4f){
        R o;
        if(r3AndBothPad)both=true;
        if(lb&&!hl)tl=0;if(rb&&!hr)tr=0;if(lb)tl+=dt;if(rb)tr+=dt;if(lb&&rb)both=true;
        if(r3)tl=tr=1;   // (R3 held: the shoulders zoom)
        if(!both){if(!lb&&hl&&tl<tapMax)o.prev=true;if(!rb&&hr&&tr<tapMax)o.next=true;}
        if(!lb&&!rb)both=false;hl=lb;hr=rb;return o;
    }
};

// Modern shoulders (alpha.5a): LB zooms out, RB zooms in. In manual Acro a single shoulder starts after 120 ms (the second one may follow it
// as Hover without the zoom having moved); the second shoulder is Hover at once and interrupts a running zoom. Letting go of the pair
// never triggers anything: all shoulder actions stay off until BOTH are up. Elsewhere there is no delay (and both together do nothing).
struct ZoomPad{
    bool hl=false,hr=false,suppress=false;float tl=0,tr=0;
    struct R{float zoom=0;bool hover=false;};   // zoom > 0: out (the 1.3.2 sign), hover: both held (only reported where Hover exists)
    R step(bool lb,bool rb,bool manualAcro,float dt){
        R o;const float delay=manualAcro?.12f:0.f;
        if(lb&&!hl)tl=0;if(rb&&!hr)tr=0;if(lb)tl+=dt;if(rb)tr+=dt;
        if(lb&&rb)suppress=true;
        if(suppress)o.hover=lb&&rb&&manualAcro;
        else{if(lb&&tl>=delay)o.zoom+=1.f;if(rb&&tr>=delay)o.zoom-=1.f;}
        if(!lb&&!rb)suppress=false;
        hl=lb;hr=rb;return o;
    }
};

// What the drone reads each frame. Events are true for one frame, levels while held.
struct Frame{
    float dt=0;
    bool kb=false;                                   // keyboard accepted (window focused)
    uint16_t btn=0;int16_t lx=0,ly=0,rx=0,ry=0;uint8_t lt=0,rt=0;   // pad, zero without focus
    bool r3=false,ctrl=false;                        // r3: the modifier (Classic only; Modern has no R3 modifier)
    // events
    bool exitPad=false,hideHud=false,selHold=false,selTap=false,viewKey=false,landKey=false,stepPrev=false,stepNext=false,
         sound=false,debug=false,cinemaKey=false,cinemaPad=false,riderPrev=false,riderNext=false;
    bool resetShot=false,align=false;                // alpha.5d: Reset Shot (Modern Select + R3, key Y; Classic: key Y and the Quick Menu - the R3 / Select layers of 1.3.2 stay untouched); align the body to the target (R3 held 0.5 s, Select + LB, key B)
    bool recenter=false,vpNext=false,gimbal=false,quick=false,cancelManual=false;   // alpha.5 (Modern): R3, Select+Y, Select+RB, Select hold (reserved), B in manual flight
    bool vp[5]={};                                   // keys 0..4 pressed
    // levels
    bool selAim=false,lock=false,follow=false,line=false,zero=false,boost=false,hovL=false,hovR=false,anyFace=false;
    // axes (sticks with the 1.3.2 curve plus direction keys)
    float climb=0,turn=0,forward=0,strafe=0,tilt=0;
    int zoomStep=0;                                  // alpha.5f: step zoom (one step per press; > 0 = out); zoom (continuous) is then keys only
    float zoom=0;                                    // Classic: R3 + LB / RB and PageUp / PageDown; Modern: LB / RB and PageUp / PageDown. > 0 = out (the direction of 1.3.2's z)
    float camTilt=0;                                 // D-pad up / down, Home / End
    float padRX=0,cineKeys=0;                        // right stick X with the curve; K - J
    int keyYaw=0,keyPit=0,keyRol=0;                  // acro keys: right - left, W - S, D - A
    bool keyE=false,keyQ=false,keyShift=false;
    bool modern=false;
};

// Raw and processed stick positions and the measured rest offset (alpha.5f, for the preview on the OSD). Display only: nothing here changes the
// neutral position, the dead zone or any binding, and it never learns during flight.
struct Diag{
    float raw[6]={};                 // lx ly rx ry (-1..1, physical sticks), lt rt (0..1), before any dead zone
    float out[4]={};                 // the flight stick output after dead zone, curve and sensitivity: left x / y, right x / y
    bool  inDead[2]={true,true};     // left / right stick inside its dead zone (flight, or Acro: acDz)
    float rest[4]={};                // measured rest position lx ly rx ry (EMA while a stick has been still and near the centre for 0.75 s)
    float calm[2]={};                // seconds the stick has been still near the centre
    bool  restValid[2]={};
    float prev[4]={};
    // the dead zone that would hide the measured drift with 20 % margin (0 when unknown)
    float suggest(int stick)const{if(!restValid[stick])return 0.f;const float m=std::sqrt(rest[stick*2]*rest[stick*2]+rest[stick*2+1]*rest[stick*2+1]);return std::min(.6f,m*1.2f+.02f);}
    void update(const Raw& r,const float o[4],bool acro,const Cal& c,float dt){
        const float v[6]={r.lx/32768.f,r.ly/32768.f,r.rx/32768.f,r.ry/32768.f,r.lt/255.f,r.rt/255.f};
        for(int i=0;i<6;i++)raw[i]=v[i];for(int i=0;i<4;i++)out[i]=o[i];
        for(int s=0;s<2;s++){
            const float x=v[s*2],y=v[s*2+1],m=std::sqrt(x*x+y*y);
            const float dz=acro?c.acDz:(s?c.dzR:c.dzL);inDead[s]=m<=dz;
            const bool still=std::fabs(x-prev[s*2])<.004f&&std::fabs(y-prev[s*2+1])<.004f;
            if(!r.focused||!r.padOk){calm[s]=0;}
            else if(m<.35f&&still)calm[s]+=dt;else calm[s]=0;
            if(calm[s]>=.75f){const float k=1-std::exp(-dt/1.5f);if(!restValid[s]){rest[s*2]=x;rest[s*2+1]=y;restValid[s]=true;}else{rest[s*2]+=(x-rest[s*2])*k;rest[s*2+1]+=(y-rest[s*2+1])*k;}}
            prev[s*2]=x;prev[s*2+1]=y;
        }
    }
};

inline Diag g_diag;   // a copy of Layer::diag for the OSD (drone.h, once per frame)
class Layer{
public:
    Bindings B=Bindings::defaults(),BM=Bindings::modern();
    Cal cal;                                           // the calibration of THIS frame (a copy of g_cal, made safe)
    Diag diag;                                       // what the sticks do (for the controller preview); read only
    Scheme scheme=Scheme::Classic;                   // the caller sets it (drone.h: from the setting); Classic is the 1.3.2 evaluation the tests compare with
    struct Global{bool toggle=false,esc=false,f6Hold=false;};
    // Always (also with the drone off): F6 edge and Esc. Needs only the F6 / Esc keys and the focus. f6Hold (alpha.5, reserved for the Quick Menu): held 0.5 s.
    Global global(const Raw& r,float dt=0){
        Global g;bool pressed=r.focused&&held(A_TOGGLE,r);
        g.toggle=pressed&&!f6;f6=pressed;
        if(pressed){f6T+=dt;if(f6T>=.5f*cal.holdK&&!f6Fired){g.f6Hold=true;f6Fired=true;}}else{f6T=0;f6Fired=false;}
        g.esc=r.focused&&held(A_EXIT_KEY,r);
        return g;
    }
    // alpha.6: F6 with the drone ACTIVE: a tap (released within hold time) switches the drone off ON RELEASE, a hold (0.5 s x holdK) opens the Quick Menu once and
    // the release then does nothing. Inactive: the press switches it on at once, and holding that same press never opens the menu (the key must be released first).
    Global globalActive(const Raw& r,float dt,bool active){
        Global g;if(!r.focused){fDown=false;fFired=false;fBlock=false;fT=0;return g;}   // focus lost: nothing fires, nothing is half-pressed
        const bool pressed=held(A_TOGGLE,r);
        if(pressed&&!fDown){fDown=true;fT=0;fFired=false;fBlock=!active;if(!active)g.toggle=true;}
        else if(pressed){fT+=dt;if(!fBlock&&!fFired&&fT>=.5f*cal.holdK){g.f6Hold=true;fFired=true;}}
        else if(fDown){if(!fBlock&&!fFired&&active)g.toggle=true;fDown=false;fT=0;fFired=false;fBlock=false;}   // (a tap while active acts on release)
        g.esc=r.focused&&held(A_EXIT_KEY,r);
        return g;
    }
    // ---- cancellation (alpha.5a) ----
    // Every detector forgets what it was doing and the buttons that are down right now (and, when the meaning of the right stick changes, the right
    // stick) must come back to neutral before they count again. Nothing is "released" on the way: no event is made up.
    void cancel(bool axes=true,bool shoulders=true){
        if(shoulders){boostLatch=false;zoomSign=0;}
        eHud=eView=eLand=eSound=eDebug=eRp=eRn=eCk=eCp=Edge{};for(auto& e:eVp)e=Edge{};
        eA=eB=eX=eY=eU=eD=eL=eR=eR3=eLB=eRB=eCan=eRec=eShotK=eAlignK=eShotC=Edge{};r3h=TapHold{};
        sel=TapHold{};sh=ShoulderTap{};if(shoulders)zp=ZoomPad{};
        selWas=false;selChord=false;selFired=false;selT=0;selBlock=0;prevPb=0;keepSel=false;hR3=false;zoomed=false;chordLatch=false;
        pendingBlock=true;blockAxes=blockAxes||axes;blockShoulders=shoulders;
    }
    void setScheme(Scheme s){if(s!=scheme){scheme=s;cancel(true,true);}}
    // The flight state changed owner (acro on / off, Follow / Watch / manual, camera control): buttons must be let go before they count again,
    // the right stick too when `axes` (its job changed). The shoulders keep zooming (continuous), L3 keeps boosting.
    // alpha.6.1: a flight mode step (Select + D-pad) changes the context while Select is still down. Select must stay a layer (the next tap counts at
    // once); the button that made the step stays blocked until it is let go, everything else is cancelled as before.
    void contextChanged(bool axes){
        const bool keep=selWas&&(scheme==Scheme::Modern||cal.single);
        cancel(axes,false);
        if(keep){selWas=true;selChord=true;selFired=true;keepSel=true;}
    }
    // Flying: one call per frame, from the point where 1.3.2 started reading the pad.
    Frame frame(const Raw& in,float dt,const Ctx& c=Ctx{}){
        cal=g_cal.safe();
        if(cal.single!=wasSingle){wasSingle=cal.single;cancel(true,true);}   // the profile changed: nothing held counts until it is let go
        Raw r=gate(in);
        const Raw phys=r;
        if(!c.acro){
            if(cal.swapSticks){std::swap(r.lx,r.rx);std::swap(r.ly,r.ry);}
            if(cal.single)r.rx=r.ry=0;                                       // Single Stick: the right stick does nothing (drift cannot disturb the shot)
        }
        Frame f=(scheme==Scheme::Modern||cal.single)?modern(r,dt,c):classic(r,dt);
        if(eQm.rise(r.keyMenu))f.quick=true;                              // alpha.6: the player's own Quick Menu key (a direct single press)
        // toggle Boost: a press (L3 / Shift) switches it; focus loss, pad loss, scheme / profile change and cancel() switch it off
        {const bool hb=f.boost;if(cal.toggleBoost||cal.single){if(hb&&!boostHeld)boostLatch=!boostLatch;boostHeld=hb;f.boost=boostLatch;}else{boostLatch=false;boostHeld=hb;}}
        {float o[4]={f.strafe,f.forward,f.turn,f.tilt};
         if(r.focused){const float kx=f.kb?float(r.key[K_D])-float(r.key[K_A]):0.f,ky=f.kb?float(r.key[K_W])-float(r.key[K_S]):0.f,kt=f.kb?float(r.key[K_RIGHT])-float(r.key[K_LEFT]):0.f,ku=f.kb?float(r.key[K_UP])-float(r.key[K_DOWN]):0.f;o[0]-=kx;o[1]-=ky;o[2]-=kt;o[3]-=ku;}
         diag.update(phys,o,c.acro,cal,dt);}
        return f;
    }
    // Drop the toggled Boost (the drone was switched off / on).
    void resetToggles(){boostLatch=false;boostHeld=false;zoomSign=0;}
    // R3 tapped (on release) = next viewpoint, unless R3 was used as a modifier (panned, zoomed, Y): the caller passes
    // whether the cinema pan was used. The caller decides whether it applies (not in acro). Classic only.
    bool r3Tap(bool panUsed){
        bool r3=lastR3;
        if(r3&&!hR3)zoomed=false;if(panUsed)zoomed=true;if(r3&&(lastBtn&(P_LB|P_RB|P_Y)))zoomed=true;if(chordLatch)zoomed=true;
        bool tap=!r3&&hR3&&!zoomed;hR3=r3;return tap;
    }
private:
    float axisL(int16_t v)const{return axisC(v,cal.dzL,cal.quad,cal.sens);}
    float axisR(int16_t v)const{return axisC(v,cal.dzR,cal.quad,cal.sens);}
    // step zoom: the sign of a continuous zoom input becomes ONE step per press (a changed sign); letting go re-arms it
    int zoomEdge(float z){const int sg=z>0?1:z<0?-1:0;const int r=(sg!=0&&sg!=zoomSign)?sg:0;zoomSign=sg;return r;}
    const Bindings& cur()const{return (scheme==Scheme::Modern||cal.single)?BM:B;}
    // focus / controller transitions, neutral gate
    Raw gate(const Raw& in){
        if(!in.focused||!in.padOk){   // the part that is gone: detectors forget; when it is back, whatever is held must be let go first
            if(wasFocus&&!in.focused){cancel(true,true);}
            if(wasPad&&!in.padOk){cancel(true,true);}
        }
        if(in.focused&&!wasFocus)pendingBlock=true,blockAxes=true,blockShoulders=true;
        if(in.padOk&&!wasPad)pendingBlock=true,blockAxes=true,blockShoulders=true;
        wasFocus=in.focused;wasPad=in.padOk;
        Raw r=in;
        if(!in.focused){r.buttons=0;r.lx=r.ly=r.rx=r.ry=0;r.lt=r.rt=0;for(auto& k:r.key)k=false;r.keyMenu=false;}
        if(!in.padOk){r.buttons=0;r.lx=r.ly=r.rx=r.ry=0;r.lt=r.rt=0;}
        if(pendingBlock&&in.focused&&in.padOk){   // take what is held right now
            blockBtn=r.buttons;if(!blockShoulders)blockBtn&=uint16_t(~(P_LB|P_RB|P_L3));if(keepSel)blockBtn&=uint16_t(~P_BACK);keepSel=false;
            for(int k=0;k<K_COUNT;k++)blockKey[k]=r.key[k]&&k!=K_F6&&k!=K_ESC;
            pendingBlock=false;
        }
        // (the first frame after the construction takes what is held too: a button still down from the F6 / Options press)
        if(first){first=false;if(in.focused&&in.padOk){blockBtn|=r.buttons;blockAxes=true;}}
        blockBtn&=in.padOk&&in.focused?in.buttons:uint16_t(0);
        r.buttons&=uint16_t(~blockBtn);
        for(int k=0;k<K_COUNT;k++){if(blockKey[k]&&!in.key[k])blockKey[k]=false;if(blockKey[k])r.key[k]=false;}
        if(blockAxes){bool still=std::abs(int(in.rx))>=NEUTRAL||std::abs(int(in.ry))>=NEUTRAL;
            if(still||!(in.focused&&in.padOk))r.rx=r.ry=0;else blockAxes=false;
            if(!in.focused||!in.padOk)blockAxes=true;}
        return r;
    }
    static constexpr int NEUTRAL=7000;   // raw stick units (~0.21): "neutral again" for a reassigned stick
    bool wasFocus=true,wasPad=true,first=true,pendingBlock=false,blockAxes=false,blockShoulders=true;uint16_t blockBtn=0;bool blockKey[K_COUNT]={};
    float f6T=0;bool f6Fired=false;float fT=0;bool fDown=false,fFired=false,fBlock=false,chordLatch=false;Edge eQm;bool wasSingle=false,boostLatch=false,boostHeld=false;int zoomSign=0;
    Frame classic(const Raw& r,float dt){
        Frame f;f.dt=dt;f.kb=r.focused;
        f.btn=r.buttons;f.lx=r.lx;f.ly=r.ly;f.rx=r.rx;f.ry=r.ry;f.lt=r.lt;f.rt=r.rt;
        const bool kb=f.kb;auto K=[&](Key k){return int(r.key[k]);};auto P=[&](uint16_t m){return (r.buttons&m)!=0;};
        const bool r3=f.r3=P(P_R3);f.ctrl=r.key[K_CTRL];
        f.hideHud=eHud.rise(held(A_HIDE_HUD,r));
        {bool selNow=held(A_SELECT,r);
         if(cal.classicChord){   // alpha.6: R3 + Select = Quick Menu; the chord is consumed (no Land Here, no view change, no viewpoint on the R3 release)
            if(selNow&&r3&&!chordLatch){chordLatch=true;f.quick=true;sel=TapHold{};}
            if(chordLatch){if(!selNow&&!r3)chordLatch=false;else selNow=false;}}
         auto s=sel.step(selNow,dt,.6f*cal.holdK);f.selAim=s.aim;f.selHold=s.hold;f.selTap=s.tap;}
        f.viewKey=eView.rise(held(A_VIEW_KEY,r));f.landKey=eLand.rise(held(A_LAND_KEY,r));
        {bool lb=held(A_SHOULDER_L,r),rb=held(A_SHOULDER_R,r);
         auto s=sh.step(lb,rb,r3&&P(P_LB)&&P(P_RB),r3,dt);f.stepPrev=s.prev;f.stepNext=s.next;}
        f.sound=eSound.rise(held(A_SOUND,r));f.debug=eDebug.rise(held(A_DEBUG,r));
        f.exitPad=held(A_EXIT_PAD,r)&&!startHeld;startHeld=held(A_EXIT_PAD,r);
        f.climb=triggerC(r.rt,cal.dzT)-triggerC(r.lt,cal.dzT)+(!kb?0:K(K_E)-K(K_Q));
        f.turn=axisR(r.rx)+(!kb?0:K(K_RIGHT)-K(K_LEFT));
        f.forward=axisL(r.ly)+(!kb?0:K(K_W)-K(K_S));
        f.strafe=axisL(r.lx)+(!kb?0:K(K_D)-K(K_A));
        f.camTilt=float(P(P_UP))-float(P(P_DOWN))+(!kb?0:K(K_HOME)-K(K_END));
        {bool bothSh=P(P_LB)&&P(P_RB);
         float z=(r3&&!bothSh)?float(P(P_LB))-float(P(P_RB)):0.f;
         if(cal.stepZoom){f.zoomStep=zoomEdge(z);z=0;}
         z+=!kb?0:K(K_PGDN)-K(K_PGUP);f.zoom=z;}
        f.riderPrev=eRp.rise(held(A_RIDER_PREV,r));f.riderNext=eRn.rise(held(A_RIDER_NEXT,r));
        f.cinemaKey=eCk.rise(held(A_CINEMA_KEY,r));
        f.padRX=axisR(r.rx);f.cineKeys=!kb?0.f:float(K(K_K))-float(K(K_J));
        f.cinemaPad=eCp.rise(held(A_CINEMA_PAD,r));
        for(int i=0;i<5;i++)f.vp[i]=eVp[i].rise(kb&&r.key[K_0+i]);
        f.anyFace=(r.buttons&(P_A|P_B|P_X|P_Y|P_START))!=0;
        f.lock=held(A_LOCK,r);f.follow=held(A_FOLLOW,r);f.line=held(A_LINE,r);f.zero=held(A_ZERO,r);
        f.tilt=axisR(r.ry)+(!kb?0:K(K_UP)-K(K_DOWN));
        f.boost=held(A_BOOST,r);
        {bool padL=P(P_LB),padR=P(P_RB),hov=padL&&padR;   // LB + RB = hover, with priority over zoom / R3
         f.hovL=(padL&&(!r3||hov))||(kb&&r.key[K_Z]);f.hovR=(padR&&(!r3||hov))||(kb&&r.key[K_X]);}
        f.keyYaw=!kb?0:K(K_RIGHT)-K(K_LEFT);f.keyPit=!kb?0:K(K_W)-K(K_S);f.keyRol=!kb?0:K(K_D)-K(K_A);
        f.keyE=kb&&r.key[K_E];f.keyQ=kb&&r.key[K_Q];f.keyShift=kb&&r.key[K_SHIFT];
        if(kb&&eShotK.rise(r.key[K_Y]))f.resetShot=true;else if(!kb)eShotK.rise(false);
        lastR3=r3;lastBtn=r.buttons;
        return f;
    }

    // ---- Modern (alpha.5a) ----
    // No R3 modifier. Select is a chord layer (until the Quick Menu of alpha.6): tap = next view, while held A = Land Here, X = centerline,
    // B = reset follow offset, Y = next viewpoint, D-pad left / right = flight mode - / +, D-pad up = OSD, down = sound, RB = Action gimbal.
    // Select held 0.6 s without a chord is reserved (f.quick) and does nothing yet.
    Frame modern(const Raw& r,float dt,const Ctx& c){
        Frame f;f.dt=dt;f.kb=r.focused;f.modern=true;
        f.btn=r.buttons;f.lx=r.lx;f.ly=r.ly;f.rx=r.rx;f.ry=r.ry;f.lt=r.lt;f.rt=r.rt;
        const bool kb=f.kb;auto K=[&](Key k){return int(r.key[k]);};
        f.ctrl=r.key[K_CTRL];
        const bool manualAcro=c.acro&&c.chase==0;
        const bool s=held(A_SELECT,r);
        // buttons held when Select goes down / up never count as a new press afterwards
        // alpha.6.1: only what was already down BEFORE Select goes down (or is still down when Select is let go) is blocked. A button that went down in the
        // same frame as Select (two fingers "at once", one frame is 33 ms at 30 fps) belongs to the chord. R3 held before Select counts as the chord too.
        const bool r3First=s&&!selWas&&(r.buttons&P_R3)!=0;
        if(s!=selWas)selBlock|=s?uint16_t(r.buttons&prevPb):r.buttons;
        selBlock&=r.buttons;
        if(r3First)selBlock&=uint16_t(~P_R3);
        const uint16_t pb=r.buttons&uint16_t(~selBlock);
        auto P=[&](uint16_t m){return (pb&m)!=0;};
        const bool rA=eA.rise(P(P_A)),rB=eB.rise(P(P_B)),rX=eX.rise(P(P_X)),rY=eY.rise(P(P_Y)),rU=eU.rise(P(P_UP)),rD=eD.rise(P(P_DOWN)),
                   rL=eL.rise(P(P_LEFT)),rR=eR.rise(P(P_RIGHT)),rR3=eR3.rise(P(P_R3)),rLB=eLB.rise(P(P_LB)),rRB=eRB.rise(P(P_RB));
        f.viewKey=eView.rise(held(A_VIEW_KEY,r));
        bool land=eLand.rise(held(A_LAND_KEY,r));
        f.sound=eSound.rise(held(A_SOUND,r));f.debug=eDebug.rise(held(A_DEBUG,r));
        f.hideHud=eHud.rise(held(A_HIDE_HUD,r));
        f.exitPad=held(A_EXIT_PAD,r)&&!startHeld;startHeld=held(A_EXIT_PAD,r);
        // ---- Select layer ----
        if(s){
            if(!selWas){selChord=false;selFired=false;selT=0;}
            selT+=dt;bool used=false;
            if(rA){land=true;used=true;}
            if(rX){f.line=true;used=true;}
            if(rB){f.zero=true;used=true;}
            if(rY){f.vpNext=true;used=true;}
            if(rL){f.stepPrev=true;used=true;}
            if(rR){f.stepNext=true;used=true;}
            if(rU){f.hideHud=true;used=true;}
            if(rD){f.sound=true;used=true;}
            if(rRB){f.gimbal=true;used=true;}
            if(rR3||r3First){if(scheme==Scheme::Classic&&cal.classicChord)f.quick=true;else f.resetShot=true;used=true;}   // alpha.5d: Select + R3 = Reset Shot (either order); Classic scheme + Single Stick: the Quick Menu (alpha.6.1)
            if(rLB){f.align=c.align;used=true;}                         // alpha.5d: Select + LB = align the body (a separate action for players who cannot hold R3)
            if(used)selChord=true;
            if(!selChord&&selT>=.6f*cal.holdK&&!selFired){f.quick=true;selFired=true;}
            f.selAim=!selChord&&selT>.15f;
        }else{
            if(selWas&&!selChord&&!selFired){if(cal.menuTap||cal.single)f.quick=true;else f.selTap=true;}   // alpha.5f: the single-press alternative for the Quick Menu
            selT=0;
        }
        selWas=s;prevPb=r.buttons;
        f.landKey=land;
        // ---- A / Y / B by flight state (the table of concept 15.3): the events reach chase.h as the 1.3.2 buttons ----
        const bool btnA=!s&&(rA||eKA.rise(kb&&r.key[K_L])),btnY=!s&&(rY||eKY.rise(kb&&r.key[K_F])),btnB=!s&&(rB||eKB.rise(kb&&r.key[K_BACK]));
        if(c.chase==0){f.lock=btnA;f.follow=btnY;f.cancelManual=btnB;}              // A starts Follow, Y starts Watch, B cancels the manual target
        else if(c.chase==2){f.lock=btnA||btnB;f.follow=btnY;}                       // Follow: A / B release, Y -> Watch
        else{f.follow=btnA;f.lock=btnY||btnB;}                                      // Watch: A -> Follow, Y / B release
        // centerline / offset reset from the keyboard (C / R); the pad has them on Select
        if(kb&&r.key[K_C])f.line=true;if(kb&&r.key[K_R])f.zero=true;
        f.cinemaKey=eCk.rise(held(A_CINEMA_KEY,r));
        f.cinemaPad=!s&&rX&&!cal.single;
        if(cal.single&&!s&&rX)f.resetShot=true;                       // Single Stick: X = Reset Shot (camera control goes through the Quick Menu)
        // R3 (alpha.5d): a tap recentres the camera (on release), held 0.5 s it aligns the body to the target where that applies (the hold is
        // consumed: no recentre follows); elsewhere the hold recentres after the same 0.5 s. Select cancels a running R3.
        if(s)r3h=TapHold{};
        {auto q=r3h.step(!s&&P(P_R3),dt,.5f*cal.holdK,1e9f);f.recenter=q.tap||(q.hold&&!c.align);if(q.hold&&c.align)f.align=true;}
        if(kb&&eAlignK.rise(r.key[K_B])&&c.align)f.align=true;
        if(kb&&eShotK.rise(r.key[K_Y]))f.resetShot=true;else if(!kb){eShotK.rise(false);eAlignK.rise(false);}
        f.riderPrev=eRp.rise((!s&&P(P_LEFT))||(kb&&r.key[K_COMMA]));f.riderNext=eRn.rise((!s&&P(P_RIGHT))||(kb&&r.key[K_PERIOD]));
        if(kb&&eGim.rise(r.key[K_N]))f.gimbal=true;else if(!kb)eGim.rise(false);
        // ---- shoulders: pad = zoom / hover, keyboard Z / X = flight mode - / + (and hover together) ----
        {auto z=zp.step(!s&&P(P_LB),!s&&P(P_RB),manualAcro,dt);
         if(cal.stepZoom){f.zoomStep=zoomEdge(z.zoom);z.zoom=0;}
         f.zoom=z.zoom+(!kb?0:K(K_PGDN)-K(K_PGUP));
         auto st=sh.step(kb&&r.key[K_Z],kb&&r.key[K_X],false,false,dt);if(st.prev)f.stepPrev=true;if(st.next)f.stepNext=true;
         f.hovL=z.hover||(kb&&r.key[K_Z]);f.hovR=z.hover||(kb&&r.key[K_X]);}
        for(int i=0;i<5;i++)f.vp[i]=eVp[i].rise(kb&&r.key[K_0+i]);
        f.anyFace=(pb&(P_A|P_B|P_X|P_Y|P_START))!=0;
        f.boost=held(A_BOOST,r);
        f.climb=triggerC(r.rt,cal.dzT)-triggerC(r.lt,cal.dzT)+(!kb?0:K(K_E)-K(K_Q));
        f.turn=axisR(r.rx)+(!kb?0:K(K_RIGHT)-K(K_LEFT));
        f.forward=axisL(r.ly)+(!kb?0:K(K_W)-K(K_S));
        f.strafe=axisL(r.lx)+(!kb?0:K(K_D)-K(K_A));
        f.camTilt=s?0.f:float(P(P_UP))-float(P(P_DOWN))+(!kb?0:K(K_HOME)-K(K_END));
        f.padRX=axisR(r.rx);f.cineKeys=!kb?0.f:float(K(K_K))-float(K(K_J));
        f.tilt=axisR(r.ry)+(!kb?0:K(K_UP)-K(K_DOWN));
        f.keyYaw=!kb?0:K(K_RIGHT)-K(K_LEFT);f.keyPit=!kb?0:K(K_W)-K(K_S);f.keyRol=!kb?0:K(K_D)-K(K_A);
        f.keyE=kb&&r.key[K_E];f.keyQ=kb&&r.key[K_Q];f.keyShift=kb&&r.key[K_SHIFT];
        f.r3=false;lastBtn=r.buttons;lastR3=false;
        return f;
    }
    // true if any binding of the action is active in this snapshot (keys only count with the focus; the caller zeroed them)
    bool held(Act a,const Raw& r) const{
        for(const auto& x:cur().b[a]){
            bool on=x.dev==D_PAD?(r.buttons&x.code)!=0:(x.code<K_COUNT&&r.key[x.code]);
            if(!on)continue;
            if((r.buttons&x.padWith)!=x.padWith)continue;
            if(r.buttons&x.padWithout)continue;
            if(x.keyWith!=K_NONE&&!r.key[x.keyWith])continue;
            if(x.keyWithout!=K_NONE&&r.key[x.keyWithout])continue;
            return true;
        }
        return false;
    }
    bool f6=false,startHeld=true,hR3=false,zoomed=false,lastR3=false;uint16_t lastBtn=0;
    Edge eHud,eView,eLand,eSound,eDebug,eRp,eRn,eCk,eCp,eVp[5];
    Edge eA,eB,eX,eY,eU,eD,eL,eR,eR3,eLB,eRB,eCan,eRec,eKA,eKY,eKB,eGim,eShotK,eAlignK,eShotC;
    TapHold sel,r3h;ShoulderTap sh;ZoomPad zp;
    bool selWas=false,selChord=false,selFired=false;float selT=0;uint16_t selBlock=0;
    uint16_t prevPb=0;bool keepSel=false;   // alpha.6.1: buttons of the previous frame (what was down BEFORE Select); Select survives a context change
};
}
