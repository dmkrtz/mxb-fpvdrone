// Alpha 6.1: Classic R3 + Select opens the Quick Menu in every press order and never switches the view (game-test finding).
//   sh tools/classic_menu_test.sh
// Orders: Select first, R3 first, same frame, release Select first / R3 first / together, with and without Single Stick, "Select tap
// opens the menu", 30 / 60 / 144 fps, short and long overlaps. Also: the plain Classic Select tap is still exactly one view change,
// Select hold (0.6 s) still opens the menu without a view change afterwards, and the Modern scheme keeps Select + R3 = Reset Shot.
#include <cstdio>
#include <vector>
#include "../input_core.h"
using namespace input;
static int bad=0,checks=0;
static int gS,gM;static double gF;static int gO;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s  single=%d mt=%d fps=%.0f\n",__LINE__,#c,gS,gM,gF);}}while(0)
struct Cnt{int prev=0,next=0,quick=0,tap=0,hold=0,land=0,reset=0,recenter=0,vp=0;};
struct Rig{
    Layer L;Raw p;Ctx c;double dt;Cnt n;
    Rig(Scheme s,double fps,bool single,bool menuTap,bool chord=true):dt(1/fps){
        Cal k;k.single=single;k.menuTap=menuTap;k.classicChord=chord;g_cal=k;
        p.focused=true;L.scheme=s;L.frame(p,float(dt),c);}
    void step(){Frame f=L.frame(p,float(dt),c);n.quick+=f.quick;n.tap+=f.selTap;n.hold+=f.selHold;n.land+=f.landKey;n.reset+=f.resetShot;n.recenter+=f.recenter;n.vp+=f.vpNext;n.prev+=f.stepPrev;n.next+=f.stepNext;
        // the caller's R3 tap detector (drone.h): a viewpoint flight on the R3 release
        if(L.scheme==Scheme::Classic&&!g_cal.single&&L.r3Tap(false))n.vp++;}
    void run(double s){for(double t=0;t<s-1e-9;t+=dt)step();}
    void down(uint16_t b,double s=.05){p.buttons|=b;run(s);}
    void up(uint16_t b,double s=.05){p.buttons&=uint16_t(~b);run(s);}
};
int main(){
    const double fps[]={30,60,144};
    for(Scheme sc:{Scheme::Classic}) for(bool single:{false,true}) for(bool mt:{false,true}) for(double f:fps){
        gS=single;gM=mt;gF=f;
        const double ov[]={.03,.1,.3,.8,1.5};   // how long both are held together
        for(double o:ov){
            // Select first, then R3 (a gap), release R3 first
            {Rig r(sc,f,single,mt);r.down(P_BACK,.12);r.down(P_R3,o);r.up(P_R3);r.up(P_BACK,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);CHECK(r.n.land==0);}
            // Select first, release Select first
            {Rig r(sc,f,single,mt);r.down(P_BACK,.12);r.down(P_R3,o);r.up(P_BACK);r.up(P_R3,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);}
            // R3 first, then Select
            {Rig r(sc,f,single,mt);r.down(P_R3,.12);r.down(P_BACK,o);r.up(P_BACK);r.up(P_R3,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);}
            {Rig r(sc,f,single,mt);r.down(P_R3,.12);r.down(P_BACK,o);r.up(P_R3);r.up(P_BACK,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);}
            // same frame, released together
            {Rig r(sc,f,single,mt);r.down(P_R3|P_BACK,o);r.up(P_R3|P_BACK,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);}
            // almost the same time: one frame apart, either way
            {Rig r(sc,f,single,mt);r.down(P_BACK,r.dt);r.down(P_R3,o);r.up(P_R3|P_BACK,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);}
            {Rig r(sc,f,single,mt);r.down(P_R3,r.dt);r.down(P_BACK,o);r.up(P_R3|P_BACK,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);CHECK(r.n.vp==0);}
            // a second chord afterwards works again, once
            {Rig r(sc,f,single,mt);r.down(P_BACK,.1);r.down(P_R3,.2);r.up(P_R3|P_BACK,.3);r.down(P_R3,.1);r.down(P_BACK,.2);r.up(P_R3|P_BACK,.3);CHECK(r.n.quick==2);CHECK(r.n.tap==0);}
        }
        // R3 alone (tap) is not a menu; it keeps its Classic job (viewpoint) on the plain layer
        {Rig r(sc,f,single,mt);r.down(P_R3,.1);r.up(P_R3,.3);CHECK(r.n.quick==0);CHECK(r.n.tap==0);}
        // Select tap = exactly one view change, unless the single-press menu option is on
        {Rig r(sc,f,single,mt);r.down(P_BACK,.1);r.up(P_BACK,.4);const bool menuByTap=single;   // (menu_tap belongs to the Modern layer; Classic keeps Select tap = view)
         CHECK(r.n.tap==(menuByTap?0:1));CHECK(r.n.quick==(menuByTap?1:0));}
        // Select hold: the menu once, no view change on the release
        {Rig r(sc,f,single,mt);r.down(P_BACK,1.0);r.up(P_BACK,.4);CHECK(r.n.tap==0);
         if(single){CHECK(r.n.quick==1);}else{CHECK(r.n.quick==0);CHECK(r.n.hold==1);}}   // Classic (1.3.2): hold = Land Here, the menu is R3 + Select
    }
    // without the chord option the Classic Select path is the 1.3.2 one (R3 + Select does not open the menu)
    for(double f:fps){Rig r(Scheme::Classic,f,false,false,false);r.down(P_BACK,.1);r.down(P_R3,.2);r.up(P_R3|P_BACK,.4);CHECK(r.n.quick==0);}
    // Modern: Select + R3 = Reset Shot (no menu, no view change); R3 first then Select does not switch the view either
    for(double f:fps){
        {Rig r(Scheme::Modern,f,false,false);r.down(P_BACK,.1);r.down(P_R3,.1);r.up(P_R3|P_BACK,.4);CHECK(r.n.reset==1);CHECK(r.n.tap==0);CHECK(r.n.quick==0);}
        {Rig r(Scheme::Modern,f,false,false);r.down(P_R3,.1);r.down(P_BACK,.1);r.up(P_R3|P_BACK,.4);CHECK(r.n.tap==0);CHECK(r.n.quick==0);}
        // Modern: Select tap = one view change, hold = menu once
        {Rig r(Scheme::Modern,f,false,false);r.down(P_BACK,.1);r.up(P_BACK,.4);CHECK(r.n.tap==1);}
        {Rig r(Scheme::Modern,f,false,false);r.down(P_BACK,1.0);r.up(P_BACK,.4);CHECK(r.n.quick==1);CHECK(r.n.tap==0);}
    }

    // Select + D-pad left / right (flight mode - / +) must work every time: the D-pad pressed in the same frame as Select, a frame later, or
    // many taps while Select stays down; with the context changing in between (Free <-> Acro family) exactly like drone.h does.
    for(double f:fps){
        gF=f;
        for(int lead:{0,1,2,5}){   // frames between Select and the D-pad press (0 = same frame)
            Rig r(Scheme::Modern,f,false,false);r.p.buttons|=P_BACK;r.step();for(int i=0;i<lead;i++)r.step();   // (lead 0 = Select + D-pad in one snapshot, below)
            r.p.buttons|=P_RIGHT;r.run(.08);r.p.buttons&=uint16_t(~P_RIGHT);r.run(.1);r.up(P_BACK,.2);
            CHECK(r.n.next==1||lead==0);
        }
        {Rig r(Scheme::Modern,f,false,false);r.p.buttons|=P_BACK|P_RIGHT;r.run(.08);r.up(P_RIGHT,.1);r.up(P_BACK,.3);CHECK(r.n.next==1);}   // the same frame
        {Rig r(Scheme::Modern,f,false,false);r.p.buttons|=P_BACK|P_LEFT;r.run(.08);r.up(P_LEFT,.1);r.up(P_BACK,.3);CHECK(r.n.prev==1);}
        {Rig r(Scheme::Modern,f,false,false);r.down(P_BACK,.1);for(int i=0;i<6;i++){r.down(P_RIGHT,.06);r.up(P_RIGHT,.06);}r.up(P_BACK,.3);CHECK(r.n.next==6);CHECK(r.n.tap==0);}
        {Rig r(Scheme::Modern,f,false,false);r.down(P_BACK,.1);for(int i=0;i<6;i++){r.down(i&1?P_LEFT:P_RIGHT,.06);r.up(P_LEFT|P_RIGHT,.06);}r.up(P_BACK,.3);CHECK(r.n.next+r.n.prev==6);}
        {Rig r(Scheme::Modern,f,false,false);   // D-pad held a long time still steps once
            r.down(P_BACK,.1);r.down(P_RIGHT,1.2);r.up(P_RIGHT,.1);r.up(P_BACK,.3);CHECK(r.n.next==1);}
        // flight mode changes the context (acro <-> not) after every step: Select stays held, the next tap must still count
        {Rig r(Scheme::Modern,f,false,false);r.c.acro=true;r.down(P_BACK,.1);int steps=0;
            for(int i=0;i<6;i++){int b=r.n.next;r.down(P_RIGHT,.06);if(r.n.next>b){steps++;r.c.acro=!r.c.acro;r.L.contextChanged(true);}r.up(P_RIGHT,.06);}
            r.up(P_BACK,.3);CHECK(steps==6);}
    }
    printf("classic_menu_test: %d checks, %d failed\n",checks,bad);return bad?1:0;
}
