// Offline check of the session resume (alpha 7.1): the drone comes back after a session change of the same event, and only then.   sh tools/resume_test.sh
#include <cstdio>
#include "../resume.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
struct Sim{
    resume::Keeper k;bool enabled=true;int stage=2;bool track=true;std::string ev="trackA|srv1";double now=0;int resumed=0;
    void run(double secs,double fps=60){const double dt=1/fps;for(double t=0;t<secs-1e-9;t+=dt){now+=dt;if(k.update(enabled,stage,track,ev,dt)){resumed++;enabled=true;}}}
    // what drone.h does when the stage changes under a running drone
    void sessionChange(int to){if(enabled){enabled=false;k.arm(ev);}stage=to;}
};
int main(){
    printf("== alpha 7.1: session resume ==\n");
    for(double fps:{30.0,60.0,144.0}){
        {Sim s;s.sessionChange(1);s.track=false;s.run(5,fps);CHECK(s.resumed==0&&!s.enabled);   // still between sessions: nothing
         s.stage=2;s.track=true;s.run(.5,fps);CHECK(s.resumed==0);s.run(1,fps);CHECK(s.resumed==1&&s.enabled);}   // on the track for a second: back
        {Sim s;s.sessionChange(1);s.stage=0;s.run(3,fps);s.stage=1;s.run(3,fps);s.stage=2;s.run(2,fps);CHECK(s.resumed==1);}   // 2 -> 1 -> 0 -> 1 -> 2 (Training -> Race with a menu in between)
        {Sim s;s.sessionChange(1);s.k.disarm();s.stage=2;s.run(5,fps);CHECK(s.resumed==0&&!s.enabled);}   // the player switched it off: it stays off
        {Sim s;s.sessionChange(1);s.ev="trackB|srv1";s.stage=2;s.run(5,fps);CHECK(s.resumed==0);}   // another track
        {Sim s;s.sessionChange(1);s.ev="trackA|srv2";s.stage=2;s.run(5,fps);CHECK(s.resumed==0);}   // another server
        {Sim s;s.sessionChange(0);s.run(100,fps);s.stage=2;s.run(5,fps);CHECK(s.resumed==0&&!s.k.armed);}   // the window is over
        {Sim s;s.sessionChange(1);s.stage=2;s.track=false;s.run(10,fps);CHECK(s.resumed==0&&s.k.armed);   // in the pits (no rider on the track): waits
         s.track=true;s.run(1.2,fps);CHECK(s.resumed==1);}
        {Sim s;s.sessionChange(1);s.stage=2;s.run(.6,fps);s.stage=0;s.run(2,fps);s.stage=2;s.run(.6,fps);CHECK(s.resumed==0);s.run(.6,fps);CHECK(s.resumed==1);}   // a flicker restarts the second
        {Sim s;s.sessionChange(1);s.stage=2;s.run(2,fps);CHECK(s.resumed==1);s.run(10,fps);CHECK(s.resumed==1&&s.enabled);}   // once
        {Sim s;s.enabled=false;s.stage=2;s.run(10,fps);CHECK(s.resumed==0);}   // never armed: a drone that is off stays off
        {Sim s;s.sessionChange(1);s.enabled=true;s.run(1,fps);CHECK(!s.k.armed);}   // switched on by hand while waiting
    }
    for(double fps:{30.,60.,144.}){
        Sim s;s.sessionChange(1);s.track=false;s.run(300,fps);CHECK(s.k.armed);
        s.track=true;s.run(1.2,fps);CHECK(s.enabled&&s.resumed==1);
        Sim a;a.sessionChange(0);a.ev="||";a.run(5,fps);a.ev="trackA|srv1";a.stage=1;a.run(2,fps);CHECK(a.resumed==1);
        Sim b;b.sessionChange(1);b.ev="other";b.run(.1,fps);b.ev="trackA|srv1";b.run(2,fps);CHECK(!b.enabled);
        resume::EmptyScene e;
        bool closed=false;
        for(int i=0;i<fps*120;i++)closed|=e.closed(0,0,true,true,1/fps);
        CHECK(!closed);CHECK(!e.closed(0,0,false,true,2));CHECK(!e.closed(0,1,true,true,.1));
        CHECK(!e.closed(0,0,false,false,2));CHECK(e.closed(0,0,false,false,1.1));
        CHECK(!e.closed(1,0,false,false,10));
    }
    // teardown guard: 15 riders -> 0 outside stage 2 = 3 s hands off, nothing else
    for(double fps:{30.0,60.0,144.0}){const double dt=1/fps;
        {resume::Guard g;bool any=false;for(int i=0;i<int(fps);i++)any|=g.update(15,1,dt);CHECK(!any);   // a normal feed: never
         int n=0;bool first=g.update(0,1,dt);CHECK(first);for(double t=dt;t<5;t+=dt){if(g.update(0,1,dt))n++;}CHECK(n>=int(2.8*fps)&&n<=int(3.1*fps));   // ~3 s, then it ends
         CHECK(!g.update(0,1,dt));}
        {resume::Guard g;g.update(2,1,dt);CHECK(!g.update(0,1,dt));}      // two riders: a quiet spot, not an event
        {resume::Guard g;g.update(15,2,dt);CHECK(!g.update(0,2,dt));}     // own riding (stage 2): no guard
        {resume::Guard g;g.update(15,1,dt);g.update(0,1,dt);bool b=g.update(10,1,dt);CHECK(b);}   // riders back right away: the hold still runs out, nothing breaks
    }
    printf("  guard: 3 s hands off after a feed drop 15 -> 0 outside stage 2, never for a normal feed / stage 2 / small groups\n");
    printf("  resume: back once on the same event after the session change, never after F6 / Esc, another event or the window\n");
    printf("%d checks, %d failed\n",checks,bad);return bad?1:0;}
