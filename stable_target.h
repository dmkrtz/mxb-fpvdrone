#pragma once
// Stable tracking target (alpha.5c): the point Follow, Watch and manual Target Lock aim at, separated from the raw telemetry.
// Pure C++ (no Windows, no game): tools/follow_test.cpp runs it natively.
//
// What the game gives us per rider is ONE position (the bike's) plus a crashed flag - no rider body, no velocity. While the rider is riding
// the stable target IS the raw position (no smoothing at all: a whip, a scrub or a braking bump must reach the camera as they are, the
// follower's own context-specific filters deal with them). Only in a crash the bike tumbles and rattles, and a camera that looks at it
// shakes; then the target is a VIRTUAL point that follows the bike inside a dead band and stands still while the bike only rattles:
//   Riding         stable = raw
//   CrashDetected  the frame the crashed flag comes up: the virtual target starts at the raw position
//   Sliding        the bike moves (raw speed > 1.5 m/s): the target follows it, trailing by at most the dead band (0.35 m horizontal, 0.20 m vertical);
//                  no look-ahead (0 s): nothing is extrapolated
//   Settled        the bike has been slower than 1.5 m/s for 0.5 s: the target is frozen until the bike leaves the dead band
//   Recovery       the crashed flag has been gone for 0.15 s: the small offset between virtual and raw point fades out in 1.5 s (the target
//                  moves with the bike all the time, it never stays behind), then Riding
//   Respawn        the raw position jumps more than 10 m in one telemetry step (reset on the track, the game puts the rider back): no blend,
//                  Riding at once
// Start values (dead bands, settling, blend) are conservative first values, not confirmed in the game.
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace stable{
enum class Phase:uint8_t{Riding,CrashDetected,Sliding,Settled,Recovery,Respawn};
struct Cfg{float dbH=.35f,dbV=.20f,settle=.5f,look=0.f,recover=1.5f,slideSpeed=1.5f,releaseHold=.15f,respawnJump=10.f;};
struct S{
    Phase ph=Phase::Riding;
    float p[3]={0,0,0};        // the virtual target (follows the bike inside the dead band while crashed)
    float off[3]={0,0,0};      // virtual target minus bike at the start of the recovery (decays to 0: the target blends INTO the bike, it does not stay behind)
    float last[3]={0,0,0};
    bool have=false;
    float speed=0,still=0,up=0,rec=0;   // speed: of the virtual target (a rattling bike inside the dead band does not count as sliding)
    int respawns=0;            // counter for the log / the tests
};
inline void reset(S& s){s=S{};}
inline bool finite3(const float* v){return std::isfinite(v[0])&&std::isfinite(v[1])&&std::isfinite(v[2]);}
// One telemetry step. raw: the bike point; dt: seconds since the previous step (0 < dt <= 0.5, else the caller resets). out: the stable target.
// The raw value is never altered while Riding: out == raw bit for bit.
inline Phase step(S& s,const Cfg& c,const float* raw,bool crashed,float dt,float* out){
    if(!finite3(raw)||!(dt>0)||!std::isfinite(dt)){   // invalid data: hold the last target
        if(s.have){std::copy(s.ph==Phase::Riding||s.ph==Phase::Recovery?s.last:s.p,(s.ph==Phase::Riding||s.ph==Phase::Recovery?s.last:s.p)+3,out);}
        else out[0]=out[1]=out[2]=0;
        return s.ph;}
    if(!s.have){std::copy(raw,raw+3,s.p);std::copy(raw,raw+3,s.last);s.have=true;s.ph=Phase::Riding;}
    const float jump=std::sqrt((raw[0]-s.last[0])*(raw[0]-s.last[0])+(raw[1]-s.last[1])*(raw[1]-s.last[1])+(raw[2]-s.last[2])*(raw[2]-s.last[2]));
    bool respawned=false;
    if(jump>c.respawnJump){   // the game put the rider somewhere else: no blend, no stale state
        std::copy(raw,raw+3,s.p);s.ph=Phase::Riding;s.speed=0;s.still=0;s.up=0;s.rec=0;s.respawns++;respawned=true;}
    std::copy(raw,raw+3,s.last);
    const float pBefore[2]={s.p[0],s.p[2]};
    if(crashed)s.up=0;else s.up+=dt;
    auto vspeed=[&]{const float v=std::min(80.f,std::hypot(s.p[0]-pBefore[0],s.p[2]-pBefore[1])/dt);s.speed+=(v-s.speed)*(1-std::exp(-dt*6.f));};
    auto deadband=[&]{   // the virtual target drags behind the bike by at most the dead band
        const float dx=raw[0]-s.p[0],dz=raw[2]-s.p[2],h=std::hypot(dx,dz);
        if(h>c.dbH){const float k=1.f-c.dbH/h;s.p[0]+=dx*k;s.p[2]+=dz*k;}
        const float dy=raw[1]-s.p[1];if(std::fabs(dy)>c.dbV)s.p[1]+=dy-(dy>0?c.dbV:-c.dbV);};
    switch(s.ph){
    case Phase::Riding:
        std::copy(raw,raw+3,s.p);
        if(crashed){s.ph=Phase::CrashDetected;s.still=0;s.up=0;}
        break;
    case Phase::CrashDetected:
        s.ph=Phase::Sliding;s.still=0;
        [[fallthrough]];
    case Phase::Sliding:
    case Phase::Settled:{
        deadband();vspeed();
        if(s.speed>c.slideSpeed){s.ph=Phase::Sliding;s.still=0;}
        else{s.still+=dt;if(s.still>=c.settle)s.ph=Phase::Settled;}
        if(!crashed&&s.up>=c.releaseHold){for(int i=0;i<3;i++)s.off[i]=s.p[i]-raw[i];s.ph=Phase::Recovery;s.rec=0;}
        break;}
    case Phase::Recovery:{
        if(crashed){for(int i=0;i<3;i++)s.p[i]=raw[i]+s.off[i]*(1.f-std::clamp(s.rec/c.recover,0.f,1.f));s.ph=Phase::Sliding;s.still=0;break;}   // down again: continue from where the output was
        s.rec+=dt;if(s.rec>=c.recover){s.ph=Phase::Riding;std::copy(raw,raw+3,s.p);}
        break;}
    case Phase::Respawn:break;
    }
    (void)respawned;
    switch(s.ph){
    case Phase::Riding:std::copy(raw,raw+3,out);break;
    case Phase::Recovery:{const float u=std::clamp(s.rec/c.recover,0.f,1.f),k=u*u*(3.f-2.f*u);
        for(int i=0;i<3;i++)out[i]=raw[i]+s.off[i]*(1.f-k);break;}
    default:std::copy(s.p,s.p+3,out);break;}
    return s.ph;
}
}
