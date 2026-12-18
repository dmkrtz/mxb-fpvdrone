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
                    K_SHIFT,K_LEFT,K_RIGHT,K_UP,K_DOWN,K_HOME,K_END,K_PGUP,K_PGDN,K_COMMA,K_PERIOD,K_0,K_1,K_2,K_3,K_4,K_COUNT,K_NONE=255};

// One sampled instant of all devices.
struct Raw{
    bool focused=false;             // the game window has the focus: without it keyboard and pad are ignored (the drone keeps flying)
    uint16_t buttons=0;int16_t lx=0,ly=0,rx=0,ry=0;uint8_t lt=0,rt=0;
    bool key[K_COUNT]={};
};

// Logical actions that have a binding. Axes (sticks, direction keys) are not actions: they are combined in Frame.
enum Act : uint8_t {A_TOGGLE,A_EXIT_KEY,A_EXIT_PAD,A_SELECT,A_HIDE_HUD,A_VIEW_KEY,A_LAND_KEY,A_SHOULDER_L,A_SHOULDER_R,A_SOUND,A_DEBUG,
                    A_CINEMA_KEY,A_CINEMA_PAD,A_RIDER_PREV,A_RIDER_NEXT,A_LOCK,A_FOLLOW,A_LINE,A_ZERO,A_BOOST,A_COUNT};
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
        return s;
    }
};

// Stick curve and trigger dead zone of 1.3.2 (17 % radial-ish, 12/255 for triggers). Unchanged; the dead zones are a later milestone.
inline float axis(int16_t value){
    float x=value/32768.f;
    float mag=std::max(0.f,(std::fabs(x)-.17f)/.83f);
    return std::copysign(mag*(.35f+.65f*mag),x);
}
inline float trigger(uint8_t value){return std::max(0.f,(int(value)-12)/243.f);}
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

// What the drone reads each frame. Events are true for one frame, levels while held.
struct Frame{
    float dt=0;
    bool kb=false;                                   // keyboard accepted (window focused)
    uint16_t btn=0;int16_t lx=0,ly=0,rx=0,ry=0;uint8_t lt=0,rt=0;   // pad, zero without focus
    bool r3=false,ctrl=false;
    // events
    bool exitPad=false,hideHud=false,selHold=false,selTap=false,viewKey=false,landKey=false,stepPrev=false,stepNext=false,
         sound=false,debug=false,cinemaKey=false,cinemaPad=false,riderPrev=false,riderNext=false;
    bool vp[5]={};                                   // keys 0..4 pressed
    // levels
    bool selAim=false,lock=false,follow=false,line=false,zero=false,boost=false,hovL=false,hovR=false,anyFace=false;
    // axes (sticks with the 1.3.2 curve plus direction keys)
    float climb=0,turn=0,forward=0,strafe=0,tilt=0;
    float zoom=0;                                    // R3 + LB / RB and PageUp / PageDown, > 0 = in the direction of 1.3.2's z
    float camTilt=0;                                 // D-pad up / down, Home / End
    float padRX=0,cineKeys=0;                        // right stick X with the curve; K - J
    int keyYaw=0,keyPit=0,keyRol=0;                  // acro keys: right - left, W - S, D - A
    bool keyE=false,keyQ=false,keyShift=false;
};

class Layer{
public:
    Bindings B=Bindings::defaults();
    struct Global{bool toggle=false,esc=false;};
    // Always (also with the drone off): F6 edge and Esc. Needs only the F6 / Esc keys and the focus.
    Global global(const Raw& r){
        Global g;bool pressed=r.focused&&held(A_TOGGLE,r);
        g.toggle=pressed&&!f6;f6=pressed;
        g.esc=r.focused&&held(A_EXIT_KEY,r);
        return g;
    }
    // Flying: one call per frame, from the point where 1.3.2 started reading the pad.
    Frame frame(const Raw& in,float dt){
        Frame f;f.dt=dt;f.kb=in.focused;
        Raw r=in;if(!in.focused){r.buttons=0;r.lx=r.ly=r.rx=r.ry=0;r.lt=r.rt=0;for(auto& k:r.key)k=false;}
        f.btn=r.buttons;f.lx=r.lx;f.ly=r.ly;f.rx=r.rx;f.ry=r.ry;f.lt=r.lt;f.rt=r.rt;
        const bool kb=f.kb;auto K=[&](Key k){return int(r.key[k]);};auto P=[&](uint16_t m){return (r.buttons&m)!=0;};
        const bool r3=f.r3=P(P_R3);f.ctrl=r.key[K_CTRL];
        f.hideHud=eHud.rise(held(A_HIDE_HUD,r));
        {auto s=sel.step(held(A_SELECT,r),dt);f.selAim=s.aim;f.selHold=s.hold;f.selTap=s.tap;}
        f.viewKey=eView.rise(held(A_VIEW_KEY,r));f.landKey=eLand.rise(held(A_LAND_KEY,r));
        {bool lb=held(A_SHOULDER_L,r),rb=held(A_SHOULDER_R,r);
         auto s=sh.step(lb,rb,r3&&P(P_LB)&&P(P_RB),r3,dt);f.stepPrev=s.prev;f.stepNext=s.next;}
        f.sound=eSound.rise(held(A_SOUND,r));f.debug=eDebug.rise(held(A_DEBUG,r));
        f.exitPad=held(A_EXIT_PAD,r)&&!startHeld;startHeld=held(A_EXIT_PAD,r);
        f.climb=trigger(r.rt)-trigger(r.lt)+(!kb?0:K(K_E)-K(K_Q));
        f.turn=axis(r.rx)+(!kb?0:K(K_RIGHT)-K(K_LEFT));
        f.forward=axis(r.ly)+(!kb?0:K(K_W)-K(K_S));
        f.strafe=axis(r.lx)+(!kb?0:K(K_D)-K(K_A));
        f.camTilt=float(P(P_UP))-float(P(P_DOWN))+(!kb?0:K(K_HOME)-K(K_END));
        {bool bothSh=P(P_LB)&&P(P_RB);
         float z=(r3&&!bothSh)?float(P(P_LB))-float(P(P_RB)):0.f;z+=!kb?0:K(K_PGDN)-K(K_PGUP);f.zoom=z;}
        f.riderPrev=eRp.rise(held(A_RIDER_PREV,r));f.riderNext=eRn.rise(held(A_RIDER_NEXT,r));
        f.cinemaKey=eCk.rise(held(A_CINEMA_KEY,r));
        f.padRX=axis(r.rx);f.cineKeys=!kb?0.f:float(K(K_K))-float(K(K_J));
        f.cinemaPad=eCp.rise(held(A_CINEMA_PAD,r));
        for(int i=0;i<5;i++)f.vp[i]=eVp[i].rise(kb&&r.key[K_0+i]);
        f.anyFace=(r.buttons&(P_A|P_B|P_X|P_Y|P_START))!=0;
        f.lock=held(A_LOCK,r);f.follow=held(A_FOLLOW,r);f.line=held(A_LINE,r);f.zero=held(A_ZERO,r);
        f.tilt=axis(r.ry)+(!kb?0:K(K_UP)-K(K_DOWN));
        f.boost=held(A_BOOST,r);
        {bool padL=P(P_LB),padR=P(P_RB),hov=padL&&padR;   // LB + RB = hover, with priority over zoom / R3
         f.hovL=(padL&&(!r3||hov))||(kb&&r.key[K_Z]);f.hovR=(padR&&(!r3||hov))||(kb&&r.key[K_X]);}
        f.keyYaw=!kb?0:K(K_RIGHT)-K(K_LEFT);f.keyPit=!kb?0:K(K_W)-K(K_S);f.keyRol=!kb?0:K(K_D)-K(K_A);
        f.keyE=kb&&r.key[K_E];f.keyQ=kb&&r.key[K_Q];f.keyShift=kb&&r.key[K_SHIFT];
        lastR3=r3;lastBtn=r.buttons;
        return f;
    }
    // R3 tapped (on release) = next viewpoint, unless R3 was used as a modifier (panned, zoomed, Y): the caller passes
    // whether the cinema pan was used. The caller decides whether it applies (not in acro).
    bool r3Tap(bool panUsed){
        bool r3=lastR3;
        if(r3&&!hR3)zoomed=false;if(panUsed)zoomed=true;if(r3&&(lastBtn&(P_LB|P_RB|P_Y)))zoomed=true;
        bool tap=!r3&&hR3&&!zoomed;hR3=r3;return tap;
    }
private:
    // true if any binding of the action is active in this snapshot (keys only count with the focus; the caller zeroed them)
    bool held(Act a,const Raw& r) const{
        for(const auto& x:B.b[a]){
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
    TapHold sel;ShoulderTap sh;
};
}
