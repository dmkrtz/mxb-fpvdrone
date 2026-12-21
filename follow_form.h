#pragma once
// Follow formation policy (alpha.5c): WHERE the follower wants to be relative to the rider - distance, side, orbit angle, climb - as pure
// functions with no Windows and no game. chase.h applies the result with the unchanged physical follower (spring towards the goal, speed
// limits, braking distance, terrain protection, collision bubble); tools/follow_test.cpp runs the very same functions.
//
// Two styles (setting follow_style):
//   Dynamic     the cinematic behaviour of 1.3.2 / alpha.4: distance grows with the speed, opens before a jump (g2), swings 55 deg to one side
//               before a jump and by the corner angle in a corner (fly-by orbit), climbs before a jump.
//   Consistent  (default) the formation the pilot chose: horizontal distance = base * "Distance" * offFar, side = offSide, height = height
//               setting + offUp. Nothing a jump, a ramp, a corner or the speed does changes the horizontal distance or the lateral position.
//               Terrain protection, collision avoidance, braking and the airborne height clamp are not part of the policy and stay as they are.
#include <cmath>
#include <algorithm>
namespace form{
enum class Style{Consistent=0,Dynamic=1};

// Distance behind the rider (m). Dynamic: grows with the speed (as before). Consistent: the chosen distance only.
inline float gap(Style s,bool useLine,float pace,float dist,float farK){
    const float base=useLine?4.3f:4.8f,cap=useLine?5.2f:5.8f;
    return (s==Style::Dynamic?std::min(base+.03f*pace,cap):4.6f)*dist*farK;   // Consistent: 4.6 = the divisor of the lock (offFar = distance / (4.6 * dist)), so the distance the pilot had is the distance it keeps
}
// The base of a new lock (a Follow started from free flight, Watch -> Follow). Dynamic (1.3.2 / alpha.4): the distance and height the pilot has at that moment
// become the base (offFar = horizontal distance / (4.6 * Distance), offUp = height - setting). Consistent (alpha.6.1): the base IS the preset - 1.0 x the
// Distance setting, the Height setting, centred behind; where the drone happens to be (an approach from 20 m, a side view) is never taken over. The drone flies there.
inline void lockBase(bool dynamic,float horizDist,float dy,float distSetting,float heightSetting,float& offFar,float& offUp,float& offSide){
    offSide=0;
    if(dynamic){offFar=std::clamp(horizDist/(4.6f*std::max(.3f,distSetting)),.45f,6.f);offUp=std::clamp(dy-heightSetting,-1.8f,18.f);}
    else{offFar=1.f;offUp=0.f;}
}
// A standing rider (idleT = seconds below 1.5 m/s): does the drone leave the formation and fly round him? Dynamic: always after 1.5 s (1.3.2, a slow reveal orbit).
// Consistent (alpha.6.1): only while the pilot moves the stick, and it stays where he left it until the rider rides again.
inline bool idleOrbit(bool dynamic,float idleT,bool stick,bool hold){return idleT>1.5f&&(dynamic||stick||hold);}
struct Form{float orbitA=0,orbitRate=0,jumpPrep=0,flipT=0,want=0;};
struct In{
    Style style=Style::Consistent;bool useLine=true;
    float gap=4.8f,dist=1.f,farK=1.f;           // gap from form::gap(); the "Distance" setting; the pilot's distance factor
    float rampAhead=0,air=0;bool crashed=false; // environment: slope of the ramp ahead (> 0.18 = a jump is coming), height above the ground (m), crash state
    float antTurn14=0;                          // upcoming corner (rad, + = to the rider's right)
    float maxOrbitDeg=55.f;                     // tune "orbit"
    float jumpclimb=1.2f;                       // tune "jumpclimb" (m)
    float dt=.016f;
    float swing=0;                              // alpha.6.1 (Consistent only): strength 0..1 of the corner swing-out (0 = straight behind as in alpha.6; Dynamic ignores it)
};
struct Out{float g2=0,radius=0,climb=0,want=0,corner=0;};
// One frame. Updates F (jumpPrep, orbit angle and rate) and returns what the follower needs. Dynamic reproduces the alpha.4 code exactly
// (tools/follow_test.cpp compares both over random sequences).
inline Out step(Form& F,const In& in){
    Out o;const float dt=in.dt;const bool dyn=in.style==Style::Dynamic;
    // jump preparation (kept as a signal in both styles: the debug line shows it)
    F.jumpPrep+=(((in.rampAhead>.18f)||in.air>0?1.f:0.f)-F.jumpPrep)*(1-std::exp(-dt/(in.rampAhead>.18f||in.air>0?.12f:.5f)));
    // opened distance before a jump (Dynamic only)
    o.g2=dyn?in.gap+(std::max((in.useLine?5.0f:5.6f)*in.dist*in.farK,in.gap)-in.gap)*F.jumpPrep:in.gap;
    // wanted orbit angle: the corner (progressive: 10 deg -> 0, 20 -> .15, 30 -> .35, 40 -> .65, 50 -> .9, 60+ -> 1) and the jump
    float tA=std::fabs(in.antTurn14)*57.3f,of=0;
    {static const float X[]={10,20,30,40,50,60},Y[]={0,.15f,.35f,.65f,.9f,1};
     if(tA>=60)of=1;else for(int i=0;i<5;i++)if(tA>=X[i]&&tA<X[i+1])of=Y[i]+(Y[i+1]-Y[i])*(tA-X[i])/10.f;}
    const float turnDir=(in.antTurn14>0?1.f:-1.f)*of;
    float maxOrbit=in.maxOrbitDeg;
    if(tA>120.f)maxOrbit=std::min(maxOrbit,maxOrbit+(40.f-maxOrbit)*std::clamp((tA-120.f)/50.f,0.f,1.f));
    float wantOrbit=-turnDir*maxOrbit*.01745f;
    {const bool opposite=wantOrbit*F.orbitA<0&&std::fabs(F.orbitA)>.05f&&std::fabs(wantOrbit)>.05f;   // a change of side only after 0.30 s of a stable opposite corner
     F.flipT=opposite?F.flipT+dt:0;if(opposite&&F.flipT<.3f)wantOrbit=0;}
    const float cornerOrbit=wantOrbit;         // (the corner part alone: Consistent may use it, scaled by `swing`)
    if(F.jumpPrep>.01f){const float side=F.orbitA!=0?(F.orbitA>0?1.f:-1.f):(turnDir>0?-1.f:1.f);
        wantOrbit=wantOrbit+(side*.96f-wantOrbit)*F.jumpPrep*(std::fabs(turnDir)<.5f?1.f:0.f);}
    if(!dyn)wantOrbit=cornerOrbit*std::clamp(in.swing,0.f,1.f);   // Consistent: straight behind, the jump decides nothing; the corner swings the drone out to the outside by `swing` (alpha.6.1; 0 = alpha.6)
    F.want=wantOrbit;o.want=wantOrbit;
    // the orbit angle: in 0.75 s / out 0.95 s, at most 55 deg/s and 110 deg/s^2; frozen in the air and while the rider is crashed
    if(in.air<=1.f&&!in.crashed){const float tau=std::fabs(wantOrbit)>std::fabs(F.orbitA)?.75f:.95f;
        const float wr=std::clamp((wantOrbit-F.orbitA)/tau*2.2f,-.96f,.96f);
        F.orbitRate+=std::clamp(wr-F.orbitRate,-1.92f*dt,1.92f*dt);
        F.orbitA+=F.orbitRate*dt;}
    else F.orbitRate=0;
    o.radius=dyn?o.g2+((in.useLine?4.5f:5.0f)*in.dist*in.farK-o.g2)*std::clamp(std::fabs(F.orbitA)/1.2f,0.f,1.f):in.gap;   // Consistent: the chosen distance, also while it swings out
    o.corner=std::clamp(std::fabs(F.orbitA)/std::max(.2f,in.maxOrbitDeg*.01745f),0.f,1.f);
    o.climb=dyn?in.jumpclimb*F.jumpPrep:(in.swing>0?.6f*in.jumpclimb*F.jumpPrep:0.f);    // Consistent: the height offset of the pilot; with the alpha.6.1 shape (swing > 0) a small climb before a jump (height only, never the distance)
    return o;
}
}
