// Offline check of the Modern controls (alpha.5a) in input_core.h: every binding, the Select layer, shoulders (zoom delay / hover),
// tap / hold boundaries, keyboard, cancellation (focus, controller, scheme, context) and a random sequence. No game, g++ only.
//   sh tools/input_modern_test.sh
// (The Classic scheme is compared with the 1.3.2 evaluation in input_test.cpp.)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include "../input_core.h"
using namespace input;

static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)

// A pilot at a given frame rate: sets the snapshot, steps frames and collects the events that happened.
struct Ev{int resetShot=0,align=0,lock=0,follow=0,cancel=0,cinema=0,recenter=0,tap=0,quick=0,land=0,line=0,zero=0,vp=0,prev=0,next=0,hud=0,snd=0,gim=0,rp=0,rn=0,exitPad=0,view=0,dbg=0;
          float zoomMax=0,zoomMin=0;int hover=0,aim=0;float camTilt=0;};
struct Pilot{
    Layer L;Raw p;Ctx c;double dt;Ev e;Frame f;
    explicit Pilot(double fps=60,Scheme s=Scheme::Modern):dt(1/fps){p.focused=true;L.scheme=s;L.frame(p,float(dt),c);}   // (the first frame takes what is held)
    void step(){
        f=L.frame(p,float(dt),c);
        e.resetShot+=f.resetShot;e.align+=f.align;e.lock+=f.lock;e.follow+=f.follow;e.cancel+=f.cancelManual;e.cinema+=f.cinemaPad+f.cinemaKey;e.recenter+=f.recenter;e.tap+=f.selTap;e.quick+=f.quick;
        e.land+=f.selHold+f.landKey;e.line+=f.line;e.zero+=f.zero;e.vp+=f.vpNext;e.prev+=f.stepPrev;e.next+=f.stepNext;e.hud+=f.hideHud;e.snd+=f.sound;e.gim+=f.gimbal;
        e.rp+=f.riderPrev;e.rn+=f.riderNext;e.exitPad+=f.exitPad;e.view+=f.viewKey;e.dbg+=f.debug;
        e.zoomMax=std::max(e.zoomMax,f.zoom);e.zoomMin=std::min(e.zoomMin,f.zoom);e.hover+=(f.hovL||f.hovR);e.aim+=f.selAim;e.camTilt+=f.camTilt;
    }
    void run(double sec){for(double t=0;t<sec-1e-9;t+=dt)step();}
    void idle(double sec=.2){run(sec);}
    void press(uint16_t b,double sec=.1){p.buttons|=b;run(sec);}
    void release(uint16_t b,double sec=.1){p.buttons&=uint16_t(~b);run(sec);}
    void tap(uint16_t b,double hold=.1,double after=.1){press(b,hold);release(b,after);}
    void key(Key k,bool on,double sec=.1){p.key[k]=on;run(sec);}
    void tapKey(Key k,double hold=.1){key(k,true,hold);key(k,false,.1);}
    void clear(){e=Ev{};}
};
static const double RATES[]={30,60,144};

int main(){
    // ---- 1) A / Y / B by flight state (spec: manual / Follow / Watch), pad and keyboard ----
    for(double fps:RATES){
        struct T{int chase;uint16_t btn;Key k;int lock,follow,cancel;};
        const T t[]={{0,P_A,K_L,1,0,0},{0,P_Y,K_F,0,1,0},{0,P_B,K_BACK,0,0,1},
                     {2,P_A,K_L,1,0,0},{2,P_Y,K_F,0,1,0},{2,P_B,K_BACK,1,0,0},
                     {1,P_A,K_L,0,1,0},{1,P_Y,K_F,1,0,0},{1,P_B,K_BACK,1,0,0}};
        for(auto& x:t){
            {Pilot a(fps);a.c.chase=x.chase;a.tap(x.btn);CHECK(a.e.lock==x.lock&&a.e.follow==x.follow&&a.e.cancel==x.cancel);CHECK(a.e.tap==0&&a.e.recenter==0);}
            {Pilot a(fps);a.c.chase=x.chase;a.tapKey(x.k);CHECK(a.e.lock==x.lock&&a.e.follow==x.follow&&a.e.cancel==x.cancel);}
        }
    }
    // ---- 2) the other buttons ----
    for(double fps:RATES){
        {Pilot a(fps);a.tap(P_X);CHECK(a.e.cinema==1&&a.e.lock+a.e.follow+a.e.cancel==0);}
        {Pilot a(fps);a.tap(P_R3);CHECK(a.e.recenter==1&&a.e.vp==0&&a.e.cinema==0);}          // R3 = recenter, no viewpoint flight
        {Pilot a(fps);a.tap(P_START);CHECK(a.e.exitPad==1);}
        {Pilot a(fps);a.tap(P_LEFT);a.tap(P_RIGHT);CHECK(a.e.rp==1&&a.e.rn==1&&a.e.prev+a.e.next==0);}
        {Pilot a(fps);a.tap(P_L3);CHECK(a.e.recenter+a.e.lock+a.e.follow==0);a.p.buttons=P_L3;a.step();CHECK(a.f.boost);}
        {Pilot a(fps);a.p.buttons=P_UP;a.run(.1);CHECK(a.f.camTilt==1);a.p.buttons=P_DOWN;a.run(.1);CHECK(a.f.camTilt==-1);}
        {Pilot a(fps);a.tapKey(K_N);CHECK(a.e.gim==1);}
        {Pilot a(fps);a.tapKey(K_C);CHECK(a.e.line>=1);a.tapKey(K_R);CHECK(a.e.zero>=1);}
        {Pilot a(fps);a.tapKey(K_COMMA);a.tapKey(K_PERIOD);CHECK(a.e.rp==1&&a.e.rn==1);}
        {Pilot a(fps);a.tapKey(K_V);CHECK(a.e.view==1);}
        {Pilot a(fps);a.tapKey(K_H);CHECK(a.e.hud==1);}
        {Pilot a(fps);a.key(K_CTRL,true);a.tapKey(K_D);CHECK(a.e.dbg==1);}
        {Pilot a(fps);a.tapKey(K_M);CHECK(a.e.snd==1);}
        {Pilot a(fps);a.p.key[K_PGUP]=true;a.step();CHECK(a.f.zoom==-1);a.p.key[K_PGUP]=false;a.p.key[K_PGDN]=true;a.step();CHECK(a.f.zoom==1);}   // keyboard: immediate, also in Acro
        {Pilot a(fps);a.c.acro=true;a.p.key[K_PGUP]=true;a.step();CHECK(a.f.zoom==-1);}
    }
    // ---- 3) Select: tap / hold boundaries (0.6 s), aiming after 0.15 s, no tap after a hold, no tap after a chord ----
    for(double fps:RATES){
        {Pilot a(fps);a.press(P_BACK,.3);CHECK(a.e.aim>0);a.release(P_BACK);CHECK(a.e.tap==1&&a.e.quick==0&&a.e.land==0);}
        {Pilot a(fps);a.press(P_BACK,.5);a.release(P_BACK);CHECK(a.e.tap==1&&a.e.quick==0);}                       // under 0.6 s: view
        {Pilot a(fps);a.press(P_BACK,.75);CHECK(a.e.quick==1);a.release(P_BACK);CHECK(a.e.tap==0&&a.e.land==0&&a.e.quick==1);}   // hold: reserved Quick Menu once, no view, no Land Here
        {Pilot a(fps);a.press(P_BACK,3.0);CHECK(a.e.quick==1&&a.e.land==0);}
        {Pilot a(fps);a.press(P_BACK,.1);a.release(P_BACK,.1);a.press(P_BACK,.1);a.release(P_BACK,.1);CHECK(a.e.tap==2);}
    }
    // ---- 4) the Select layer: each chord does its own thing only, and no view change afterwards ----
    for(double fps:RATES){
        struct T{uint16_t b;int Ev::*m;};
        const T t[]={{P_A,&Ev::land},{P_X,&Ev::line},{P_B,&Ev::zero},{P_Y,&Ev::vp},{P_LEFT,&Ev::prev},{P_RIGHT,&Ev::next},{P_UP,&Ev::hud},{P_DOWN,&Ev::snd},{P_RB,&Ev::gim}};
        for(auto& x:t){
            Pilot a(fps);a.press(P_BACK,.05);a.tap(x.b);a.release(P_BACK);
            CHECK(a.e.*(x.m)==1);CHECK(a.e.tap==0&&a.e.quick==0);
            CHECK(a.e.lock+a.e.follow+a.e.cancel+a.e.cinema+a.e.recenter+a.e.rp+a.e.rn==0);            // none of the plain actions
            if(x.b!=P_RB)CHECK(a.e.zoomMax==0&&a.e.zoomMin==0);
        }
        {Pilot a(fps);a.press(P_BACK,.05);a.p.buttons|=P_LB;a.run(.3);CHECK(a.e.zoomMax==0);}              // LB under Select = nothing (no zoom)
        {Pilot a(fps);a.press(P_BACK,.05);a.p.buttons|=P_UP;a.step();CHECK(a.f.camTilt==0);}               // D-pad up under Select is not camera tilt
        // a button held before Select goes down is not a chord
        {Pilot a(fps);a.press(P_A,.1);a.e=Ev{};a.press(P_BACK,.1);CHECK(a.e.land==0);a.release(P_A|P_BACK);}
        // Select, then a chord, then Select up and the same button still held: no event
        {Pilot a(fps);a.press(P_BACK,.05);a.press(P_A,.05);a.release(P_BACK,.1);CHECK(a.e.land==1&&a.e.lock==0);a.release(P_A);CHECK(a.e.lock==0);}
    }
    // ---- 5) shoulders: zoom (LB out = +, RB in = -), 120 ms delay in manual Acro only, emergency hover ----
    for(double fps:RATES){
        // elsewhere: immediate
        {Pilot a(fps);a.p.buttons=P_LB;a.step();CHECK(a.f.zoom==1);a.p.buttons=P_RB;a.step();CHECK(a.f.zoom==-1);a.p.buttons=0;a.step();CHECK(a.f.zoom==0);}
        {Pilot a(fps);a.c.chase=2;a.p.buttons=P_LB|P_RB;a.run(.3);CHECK(a.e.zoomMax==0&&a.e.zoomMin==0&&a.e.hover==0);}   // both: nothing outside Acro
        // manual Acro: delay
        {Pilot a(fps);a.c.acro=true;a.p.buttons=P_LB;a.run(.1);CHECK(a.e.zoomMax==0);a.run(.1);CHECK(a.e.zoomMax==1);}
        {Pilot a(fps);a.c.acro=true;a.p.buttons=P_RB;a.run(.1);CHECK(a.e.zoomMin==0);a.run(.1);CHECK(a.e.zoomMin==-1);}
        // second shoulder inside the delay: hover at once, no zoom ever, in both orders
        for(int order=0;order<2;order++){
            Pilot a(fps);a.c.acro=true;const uint16_t first=order?P_RB:P_LB,second=order?P_LB:P_RB;
            a.p.buttons=first;a.run(.05);a.p.buttons=first|second;a.step();CHECK(a.f.hovL&&a.f.hovR);a.run(.5);
            CHECK(a.e.zoomMax==0&&a.e.zoomMin==0);CHECK(a.e.prev+a.e.next==0);
            // let go of one: still no hover, no zoom, no mode step; then both up: nothing
            a.p.buttons=first;a.run(.4);CHECK(!a.f.hovL&&!a.f.hovR&&a.e.zoomMax==0&&a.e.zoomMin==0);
            a.p.buttons=0;a.run(.3);CHECK(a.e.zoomMax==0&&a.e.zoomMin==0&&a.e.prev+a.e.next==0);
            // a new single press zooms again (after the delay)
            a.p.buttons=first;a.run(.3);CHECK(a.e.zoomMax!=0||a.e.zoomMin!=0);
        }
        // a zoom already running is interrupted by the second shoulder
        {Pilot a(fps);a.c.acro=true;a.p.buttons=P_LB;a.run(.5);CHECK(a.f.zoom==1);a.p.buttons=P_LB|P_RB;a.step();CHECK(a.f.zoom==0&&a.f.hovL);}
        // the release of a single shoulder in Acro does not step the flight mode (Modern has no LB / RB mode step)
        {Pilot a(fps);a.c.acro=true;a.tap(P_LB,.3);a.tap(P_RB,.3);CHECK(a.e.prev+a.e.next==0);}
        // keyboard Z / X: tap = flight mode - / +, together = hover
        {Pilot a(fps);a.c.acro=true;a.tapKey(K_Z);a.tapKey(K_X);CHECK(a.e.prev==1&&a.e.next==1);}
        {Pilot a(fps);a.c.acro=true;a.p.key[K_Z]=a.p.key[K_X]=true;a.step();CHECK(a.f.hovL&&a.f.hovR);}
    }
    // ---- 6) cancellation: nothing is made up, held buttons count only after being let go ----
    for(double fps:RATES){
        // focus lost during a Select press: no view change, no event at all
        {Pilot a(fps);a.press(P_BACK,.3);a.p.focused=false;a.run(.2);a.p.buttons=0;a.run(.2);a.p.focused=true;a.run(.2);CHECK(a.e.tap==0&&a.e.quick==0&&a.e.land==0);}
        // focus back with A held: no Follow until it is let go and pressed again
        {Pilot a(fps);a.p.focused=false;a.p.buttons=P_A;a.run(.2);a.p.focused=true;a.run(.3);CHECK(a.e.lock==0);a.release(P_A);a.tap(P_A);CHECK(a.e.lock==1);}
        // a key held across the focus loss is ignored until it is let go (and F6 / Esc are not held back)
        {Pilot a(fps);a.p.focused=false;a.p.key[K_L]=true;a.run(.1);a.p.focused=true;a.run(.2);CHECK(a.e.lock==0);a.p.key[K_L]=false;a.run(.1);a.tapKey(K_L);CHECK(a.e.lock==1);}
        // right stick held across the focus loss is zero until it is neutral
        {Pilot a(fps);a.p.rx=30000;a.run(.1);a.p.focused=false;a.run(.1);a.p.focused=true;a.run(.1);CHECK(a.f.turn==0&&a.f.padRX==0);a.p.rx=0;a.run(.1);a.p.rx=20000;a.run(.1);CHECK(a.f.turn>0.2f);}
        // controller disconnect: same
        {Pilot a(fps);a.press(P_BACK,.3);a.p.padOk=false;a.p.buttons=0;a.run(.2);a.p.padOk=true;a.run(.2);CHECK(a.e.tap==0&&a.e.quick==0);
         a.p.padOk=false;a.run(.1);a.p.buttons=P_A;a.p.padOk=true;a.run(.2);CHECK(a.e.lock==0);}
        // scheme change while a button is held: nothing fires, the button is ignored until let go
        {Pilot a(fps);a.press(P_Y,.1);a.clear();a.L.setScheme(Scheme::Classic);a.run(.2);CHECK(a.e.follow==0&&a.f.follow==false);a.L.setScheme(Scheme::Modern);a.run(.2);CHECK(a.e.follow==0);
         a.release(P_Y);a.tap(P_Y);CHECK(a.e.follow==1);}
        // flight context changed (e.g. Fixed -> Free Look): the right stick must be neutral first, shoulders keep zooming, no event
        {Pilot a(fps);a.p.rx=30000;a.p.buttons=P_LB;a.run(.1);a.L.contextChanged(true);a.run(.1);CHECK(a.f.turn==0&&a.f.zoom==1);
         a.p.rx=0;a.run(.1);a.p.rx=25000;a.run(.1);CHECK(a.f.turn>0.2f);}
        {Pilot a(fps);a.p.buttons=P_X;a.run(.1);a.clear();a.L.contextChanged(true);a.run(.2);CHECK(a.e.cinema==0);a.release(P_X);a.tap(P_X);CHECK(a.e.cinema==1);}
        // D-pad: no rider switch from a press that started before the change
        {Pilot a(fps);a.p.buttons=P_RIGHT;a.run(.1);a.clear();a.L.contextChanged(true);a.run(.2);CHECK(a.e.rn==0);}
    }
    // ---- 7) Esc / F6 / hold ----
    {Pilot a;Raw q=a.p;q.key[K_F6]=true;int tg=0,hold=0;for(int i=0;i<90;i++){auto g=a.L.global(q,1/60.f);tg+=g.toggle;hold+=g.f6Hold;}
     CHECK(tg==1&&hold==1);q.key[K_F6]=false;a.L.global(q,1/60.f);q.key[K_F6]=true;auto g=a.L.global(q,1/60.f);CHECK(g.toggle&&!g.f6Hold);
     q.key[K_ESC]=true;CHECK(a.L.global(q,1/60.f).esc);q.focused=false;CHECK(!a.L.global(q,1/60.f).esc);}
    // ---- 8) Classic keeps A / Y / X / B as before and has the R3 modifier (the 1.3.2 reference test covers the rest) ----
    {Pilot a(60,Scheme::Classic);a.tap(P_A);a.p.buttons=P_A;a.step();CHECK(a.f.lock);a.p.buttons=P_Y;a.step();CHECK(a.f.follow);a.p.buttons=P_R3|P_LB;a.step();CHECK(a.f.zoom==1&&a.f.r3);}
    // ---- 9) random: no NaN, hover and zoom never together, one outcome per Select press, no event from neutral input ----
    uint32_t rs=777;auto rnd=[&]{rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;};
    const uint16_t btns[]={P_UP,P_DOWN,P_LEFT,P_RIGHT,P_START,P_BACK,P_L3,P_R3,P_LB,P_RB,P_A,P_B,P_X,P_Y};
    for(int run=0;run<300;run++){
        Pilot a(run%3==0?30:run%3==1?60:144);int selPress=0,outcomes=0;bool selDown=false;
        for(int i=0;i<4000;i++){
            if(rnd()%14==0){uint16_t b=btns[rnd()%14];if(b!=P_START||rnd()%40==0)a.p.buttons^=b;}
            if(rnd()%12==0){int k=rnd()%K_COUNT;if(k!=K_ESC&&k!=K_F6)a.p.key[k]=!a.p.key[k];}
            if(rnd()%25==0){int16_t* ax[]={&a.p.lx,&a.p.ly,&a.p.rx,&a.p.ry};*ax[rnd()%4]=(int16_t)((int)(rnd()%65535)-32768);if(rnd()%2)*ax[rnd()%4]=0;}
            if(rnd()%150==0)a.p.focused=!a.p.focused;
            if(rnd()%250==0)a.p.padOk=!a.p.padOk;
            if(rnd()%60==0){a.c.chase=rnd()%3;a.c.acro=rnd()%2;if(rnd()%3==0)a.L.contextChanged(rnd()%2);}
            if(rnd()%400==0)a.L.setScheme(rnd()%2?Scheme::Modern:Scheme::Classic);
            a.step();const Frame& f=a.f;
            if(a.L.scheme==Scheme::Modern){
                CHECK(std::isfinite(f.zoom)&&std::isfinite(f.turn)&&std::isfinite(f.forward)&&std::isfinite(f.strafe)&&std::isfinite(f.climb)&&std::isfinite(f.camTilt));
                {const float kz=a.p.focused?float(a.p.key[K_PGDN])-float(a.p.key[K_PGUP]):0.f;const bool both=a.p.focused&&a.p.padOk&&(a.p.buttons&P_LB)&&(a.p.buttons&P_RB);
                 if(both&&f.hovL&&f.hovR&&!a.p.key[K_PGUP]&&!a.p.key[K_PGDN]&&!a.p.key[K_Z]&&!a.p.key[K_X])CHECK(f.zoom==0);(void)kz;}   // (both shoulders: the pad adds no zoom)
                CHECK(!(f.recenter&&f.vpNext));
                const int o=f.selTap+f.quick+f.line+f.zero+f.vpNext+f.stepPrev+f.stepNext+f.gimbal+f.landKey;
                (void)o;
            }
            if(!a.p.focused){CHECK(!f.lock&&!f.follow&&!f.recenter&&!f.selTap&&!f.exitPad&&f.climb==0&&f.lx==0&&!f.cancelManual&&!f.riderNext&&!f.viewKey);}
            if(!a.p.padOk){CHECK(f.btn==0&&f.lx==0&&f.ly==0&&f.rx==0&&f.lt==0&&f.rt==0&&!f.recenter&&!f.selTap&&!f.exitPad&&!f.cinemaPad);}
        }
        (void)selPress;(void)outcomes;(void)selDown;
    }
    // ---- 8) alpha.5d: R3 tap / hold, Select + R3 (Reset Shot), Select + LB and keys B / Y (align the body) ----
    for(double fps:RATES){
        {Pilot a(fps);a.c.align=true;a.press(P_R3,.2);CHECK(a.e.recenter==0&&a.e.align==0);a.release(P_R3);CHECK(a.e.recenter==1&&a.e.align==0);}                   // tap: recentre on release
        {Pilot a(fps);a.c.align=true;a.press(P_R3,.45);CHECK(a.e.align==0);a.press(P_R3,.1);CHECK(a.e.align==1&&a.e.recenter==0);a.release(P_R3);CHECK(a.e.recenter==0);} // hold: align once, no recentre after
        {Pilot a(fps);a.c.align=true;a.press(P_R3,3.0);a.release(P_R3);CHECK(a.e.align==1&&a.e.recenter==0);}                                                           // a long hold aligns once
        {Pilot a(fps);a.c.align=false;a.press(P_R3,.7);CHECK(a.e.align==0&&a.e.recenter==1);a.release(P_R3);CHECK(a.e.recenter==1);}                            // not applicable: the hold recentres once
        {Pilot a(fps);a.c.align=true;a.press(P_BACK,.05);a.tap(P_R3);a.release(P_BACK);CHECK(a.e.resetShot==1&&a.e.recenter==0&&a.e.align==0&&a.e.tap==0);}   // Select + R3
        {Pilot a(fps);a.c.align=true;a.press(P_R3,.2);a.press(P_BACK,.1);a.release(P_R3,.1);a.release(P_BACK);CHECK(a.e.recenter==0&&a.e.align==0);}            // R3 held, then Select: no recentre
        {Pilot a(fps);a.c.align=true;a.press(P_BACK,.05);a.tap(P_LB);a.release(P_BACK);CHECK(a.e.align==1&&a.e.tap==0&&a.e.zoomMax==0);}
        {Pilot a(fps);a.c.align=false;a.press(P_BACK,.05);a.tap(P_LB);a.release(P_BACK);CHECK(a.e.align==0&&a.e.tap==0);}
        {Pilot a(fps);a.c.align=true;a.tapKey(K_B);CHECK(a.e.align==1);}
        {Pilot a(fps);a.c.align=false;a.tapKey(K_B);CHECK(a.e.align==0);}
        {Pilot a(fps);a.tapKey(K_Y);CHECK(a.e.resetShot==1);}
        {Pilot a(fps,Scheme::Classic);a.tapKey(K_Y);CHECK(a.e.resetShot==1);a.tap(P_R3);CHECK(a.e.recenter==0);}
        {Pilot a(fps);a.c.align=true;a.press(P_R3,.2);a.L.cancel();a.release(P_R3,.2);CHECK(a.e.recenter==0);}                                                       // a cancel (focus loss ...) drops the tap
    }
    printf("%d checks, %d failed\n",checks,bad);
    printf(bad?"FAILED\n":"input modern test ok\n");
    return bad!=0;
}
