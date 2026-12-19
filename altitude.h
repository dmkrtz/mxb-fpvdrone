#pragma once
// Altitude control of the Follow drone (alpha.5e). Pure functions: chase.h applies them, tools/broadcast_test.cpp runs the same code.
//
// The drone's height is   ground reference + wanted height (+ pilot offset, + Dynamic: corner / jump climb).
// What differs is the ground reference and whether the wanted height shrinks with the speed:
//   Stable       the reference is the terrain under the rider smoothed over ~1.2 s and never more than 1.5 m from it: whoops, kickers' lips
//                and rattle do not move the drone, hills and real drops do. The height is the chosen one at every speed (Broadcast).
//   Terrain      the reference follows the terrain under the rider closely (0.3 s). The height is the chosen one at every speed (Hybrid FPV).
//   Dynamic      the 1.3.2 / alpha.4 behaviour: the raw terrain under the rider, the height drops to 0.85 m with the speed (12..30 m/s).
// Safety (terrain clearance of the drone itself, the airborne rule, the collision bubble) is not part of this file and applies in every mode.
#include <cmath>
#include <algorithm>
namespace alt{
enum Mode{Stable=0,Terrain=1,Dynamic=2};
struct S{float ref=0,look=0,vy=0;bool init=false,lookInit=false;};   // vy: smoothed slope of the reference (m/s)
inline void reset(S& s){s=S{};}
inline float tau(Mode m){return m==Stable?1.2f:m==Terrain?.3f:0.f;}
// the ground the height is measured from
inline float reference(S& s,Mode m,float riderGround,float dt){
    if(m==Dynamic||!s.init){s.ref=riderGround;s.init=true;s.vy=0;return riderGround;}
    const float t=tau(m),r0=s.ref;
    s.ref+=(riderGround-s.ref)*(1-std::exp(-dt/t));
    const float lim=m==Stable?1.5f:.8f;                                  // a real drop or climb is followed at once, whoops are not
    if(riderGround-s.ref>lim)s.ref=riderGround-lim;
    if(s.ref-riderGround>lim)s.ref=riderGround+lim;
    if(dt>1e-4f)s.vy+=((s.ref-r0)/dt-s.vy)*(1-std::exp(-dt/.15f));
    return s.ref;
}
// How fast the drone's wanted height (baseY) follows its target (1/s). Dynamic: as before (up 6, down 3.5, a drop of more than 1.5 m 6). Terrain Follow and
// Stable: a smooth curve of their own - jumps, landings and hops do not throw the drone up and down.
inline float rate(Mode m,bool up,bool bigDrop){
    if(m==Dynamic)return up?6.f:(bigDrop?6.f:3.5f);
    if(m==Terrain)return up?3.5f:(bigDrop?4.f:2.5f);
    return up?2.5f:2.f;
}
// the chosen height; Dynamic lowers it with the speed (as before)
inline float baseHeight(Mode m,float height,float pace){
    return m==Dynamic?height+(.85f-height)*std::clamp((pace-12.f)/18.f,0.f,1.f):height;
}
// A rider counts as airborne (for the height rule below) when he is this far above the ground: Stable and Terrain Follow ignore the hops of whoops.
inline float airMargin(Mode m){return m==Stable?1.2f:m==Terrain?.9f:.6f;}
// The target height while the rider is airborne. Dynamic / Terrain: at least 1 m above the bike and at most `airh` above it (as before). Stable: never lower
// than chosen (no drop with a jump or a landing), higher only when the rider would come closer than 1.5 m.
inline float airTarget(Mode m,float target,float bikeY,float airh){
    if(m==Stable)return std::max(target,bikeY+1.5f);
    return std::min(std::max(target,bikeY+1.f),bikeY+airh);
}
// Vertical velocity feed-forward (m/s): Stable and Terrain Follow track a SMOOTH terrain reference, so its slope goes into the vertical speed and the drone
// does not trail a hill by (slope / catch-up) metres. Only the reference's slope (not jumps, hops or the airborne rule). Dynamic: unchanged.
inline float ffVertical(Mode m,const S& s){return m==Dynamic?0.f:std::clamp(s.vy,-9.f,9.f);}
// Vertical camera tracking (0..1): how far the camera follows the rider's height. 0 = it keeps the slowly moving reference (the horizon
// does not bob), 1 = the live height (as before).
inline float lookHeight(S& s,float k,float liveY,float dt){
    if(!s.lookInit||std::fabs(liveY-s.look)>6.f){s.look=liveY;s.lookInit=true;}
    s.look+=(liveY-s.look)*(1-std::exp(-dt/1.2f));
    k=std::clamp(k,0.f,1.f);
    return s.look+(liveY-s.look)*k;
}
}
