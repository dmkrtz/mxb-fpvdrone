#pragma once
// Smooth physical rider switching (alpha.5e). Pure functions, no Windows: chase.h applies the speed command, tools/switch_test.cpp runs the same code.
//
// The old switch: the approach speed (relative to the new rider) was limited to 0.9 * distance (2 .. 60 m/s) and the drone was pushed up at once by
// up to 9 m/s: a 100 m switch started at 60 m/s with the full force of the follower, and every new selection restarted that. The planner here commands
// the APPROACH SPEED relative to the new rider's velocity:
//   - a ceiling by distance band (< 10 m slow and precise, 10..30 m, 30..100 m, > 100 m), never above 60 % of the follower's own top speed;
//   - a braking curve  v <= sqrt(2 * a_brake * (D - stop)) + v_creep  that arrives without overshoot;
//   - acceleration and deceleration limits and a JERK limit on the command itself, so the follower never sees a step;
//   - the command is a VECTOR (relative velocity, horizontal) with its own acceleration state: a new selection - even in the opposite direction - makes
//     the drone brake through zero within the limits; the target flipping does not flip the command. Its state is the drone's own: it starts from
//     the current relative velocity, is pulled back when the drone cannot follow, and nothing resets to zero or to a cut.
// The new rider's own velocity is NOT part of the command (the follower already adds it as the "lead"), so a fast rider is flown to at the same
// relative speed as a slow one; and the speed is never scaled up with the distance beyond the band ceiling.
#include <cmath>
#include <algorithm>
namespace swp{
struct Cfg{float aUp=4.f,aDown=6.f,jerk=14.f,stop=1.5f,creep=1.0f,capK=.6f,lagMax=6.f,bandK=1.f;};   // bandK: scale of the speed ceiling by distance (responsiveness; 1 = alpha.5e)
struct V2{float x=0,z=0;};
inline float len(V2 a){return std::sqrt(a.x*a.x+a.z*a.z);}
struct S{V2 rc,ra;float vy=0,vyd=0;bool active=false;};   // vy: the climb command, vyd: the vertical speed handed over
inline float band(float D){   // m/s relative to the new rider, by distance (piecewise linear between the bands)
    static const float X[]={0,10,30,100,300},Y[]={3.f,6.f,12.f,26.f,40.f};
    if(D<=X[0])return Y[0];for(int i=0;i<4;i++)if(D<X[i+1])return Y[i]+(Y[i+1]-Y[i])*(D-X[i])/(X[i+1]-X[i]);return Y[4];}
inline float brake(const Cfg& c,float D){return std::sqrt(2.f*c.aDown*.8f*std::max(D-c.stop,0.f))+c.creep;}   // (80 % of the allowed deceleration: a reserve for the follower's own lag)
// Start (or restart: a new selection during a transition) from the drone's current velocity relative to the new rider; the acceleration it has is kept.
inline void begin(S& s,V2 actualRel,float vy=0){s.rc=actualRel;s.vyd=vy;s.active=true;}
inline V2 limit(V2 a,float m){const float l=len(a);return l>m&&l>1e-6f?V2{a.x*m/l,a.z*m/l}:a;}
// One frame. toGoal = goal - position (horizontal), actualRel = the drone's velocity relative to the new rider, followMax = the follower's top speed.
// Returns the commanded relative velocity (m/s). The caller uses it instead of what the follower itself asks for (rel = desired - lead), except where rel is
// smaller AND points the same way (the last metres): a new selection on the other side must brake through zero, not flip the demand.
inline V2 step(S& s,const Cfg& c,V2 toGoal,float followMax,V2 actualRel,float dt){
    const float D=len(toGoal);
    const float vT=std::min({band(D)*c.bandK,brake(c,D),followMax*c.capK});
    const V2 vt=D>1e-4f?V2{toGoal.x/D*vT,toGoal.z/D*vT}:V2{};
    V2 aW{(vt.x-s.rc.x)/.5f,(vt.z-s.rc.z)/.5f};
    const bool braking=(vt.x-s.rc.x)*s.rc.x+(vt.z-s.rc.z)*s.rc.z<0;
    aW=limit(aW,braking?c.aDown:c.aUp);
    V2 dA{aW.x-s.ra.x,aW.z-s.ra.z};dA=limit(dA,c.jerk*(braking?2.f:1.f)*dt);   // (braking may build up faster: safety first, the rise is gentle)
    s.ra.x+=dA.x;s.ra.z+=dA.z;s.ra=limit(s.ra,braking?c.aDown:c.aUp);
    s.rc.x+=s.ra.x*dt;s.rc.z+=s.ra.z*dt;
    // the drone cannot follow (force limit, other rules): the command does not run away from the real velocity
    V2 off{s.rc.x-actualRel.x,s.rc.z-actualRel.z};if(len(off)>c.lagMax){off=limit(off,c.lagMax);s.rc.x=actualRel.x+off.x;s.rc.z=actualRel.z+off.z;}
    return s.rc;
}
// The vertical part: the old rule lifted the drone at up to 9 m/s above the track the moment a far switch started (a step in the vertical speed). Now the climb
// command is slewed (at most 5 m/s2 up, 8 m/s2 back) and capped at 4 m/s; only for far switches (> 10 m). Returns the vertical speed the drone is asked for (>= 0).
inline float riseStep(S& s,float D,float wantY,float y,float dt){
    const float t=D>10.f?std::clamp((wantY-y)*.8f,0.f,4.f):0.f;
    const float rate=(t>s.vy?5.f:8.f)*dt;s.vy+=std::clamp(t-s.vy,-rate,rate);return s.vy;
}
// The vertical speed handed to the follower during a switch: the rise above, the spring of the follower and its 9 m/s cap would otherwise drive the
// drone down at the end with a step (the old behaviour saturated the force there). Slewed (6 m/s2; 10 m/s2 upwards when below the goal) and limited by the braking
// distance to the goal height (5 m/s2).  h = height above the goal (m).
inline float vertical(S& s,float wantVy,float h,float dt){
    const float cap=std::sqrt(2.f*5.f*std::max(std::fabs(h)-.2f,0.f))+.5f;
    if(h>0&&wantVy<-cap)wantVy=-cap;
    if(h<0&&wantVy>cap)wantVy=cap;
    const float rate=(wantVy>s.vyd&&h<0?10.f:6.f)*dt;
    s.vyd+=std::clamp(wantVy-s.vyd,-rate,rate);return s.vyd;
}
}
