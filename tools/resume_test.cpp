// Offline check of the session resume (alpha 6.1c): the drone comes back after a session change of the same event, and only then.   sh tools/resume_test.sh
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
    printf("== alpha 6.1c: session resume ==\n");
    for(double fps:{30.0,60.0,144.0}){
        {Sim s;s.sessionChange(1);s.run(5,fps);CHECK(s.resumed==0&&!s.enabled);   // still between sessions: nothing
         s.stage=2;s.track=true;s.run(.5,fps);CHECK(s.resumed==0);s.run(1,fps);CHECK(s.resumed==1&&s.enabled);}   // on the track for a second: back
        {Sim s;s.sessionChange(1);s.stage=0;s.run(3,fps);s.stage=1;s.run(3,fps);s.stage=2;s.run(2,fps);CHECK(s.resumed==1);}   // 2 -> 1 -> 0 -> 1 -> 2 (Training -> Race with a menu in between)
        {Sim s;s.sessionChange(1);s.k.disarm();s.stage=2;s.run(5,fps);CHECK(s.resumed==0&&!s.enabled);}   // the player switched it off: it stays off
        {Sim s;s.sessionChange(1);s.ev="trackB|srv1";s.stage=2;s.run(5,fps);CHECK(s.resumed==0);}   // another track
        {Sim s;s.sessionChange(1);s.ev="trackA|srv2";s.stage=2;s.run(5,fps);CHECK(s.resumed==0);}   // another server
        {Sim s;s.sessionChange(1);s.run(100,fps);s.stage=2;s.run(5,fps);CHECK(s.resumed==0&&!s.k.armed);}   // the window is over
        {Sim s;s.sessionChange(1);s.stage=2;s.track=false;s.run(10,fps);CHECK(s.resumed==0&&s.k.armed);   // in the pits (no rider on the track): waits
         s.track=true;s.run(1.2,fps);CHECK(s.resumed==1);}
        {Sim s;s.sessionChange(1);s.stage=2;s.run(.6,fps);s.stage=1;s.run(2,fps);s.stage=2;s.run(.6,fps);CHECK(s.resumed==0);s.run(.6,fps);CHECK(s.resumed==1);}   // a flicker restarts the second
        {Sim s;s.sessionChange(1);s.stage=2;s.run(2,fps);CHECK(s.resumed==1);s.run(10,fps);CHECK(s.resumed==1&&s.enabled);}   // once
        {Sim s;s.enabled=false;s.stage=2;s.run(10,fps);CHECK(s.resumed==0);}   // never armed: a drone that is off stays off
        {Sim s;s.sessionChange(1);s.enabled=true;s.run(1,fps);CHECK(!s.k.armed);}   // switched on by hand while waiting
    }
    printf("  resume: back once on the same event after the session change, never after F6 / Esc, another event or the window\n");
    printf("%d checks, %d failed\n",checks,bad);return bad?1:0;}
