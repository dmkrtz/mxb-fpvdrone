#pragma once
// Independent manual repositioning of the Follow formation (alpha.5e). Pure functions, no Windows, no game: chase.h applies the result,
// tools/broadcast_test.cpp runs the very same code.
//
// WHY (external tester, alpha.5c): "Catch-up 1.0 / Acceleration 4.0 make automatic Follow calm, but moving around the rider with the stick
// feels slow". In 5C the stick only moved the GOAL (offSide 7 m/s, offUp 5 m/s, offFar x0.9/s) and the drone caught up through the same
// position spring as the automatic tracking: with catch-up 1.0 a goal that runs away at 7 m/s is followed with a lag of 7 s * (1/1.0) = 7 m.
// The two jobs have different needs - the rider's own motion is followed by the lead speed (no lag, whatever the catch-up), the pilot's stick
// is a velocity command - so the manual part is now its own controller with its own limits and a FEED-FORWARD of the goal velocity into the
// desired velocity of the follower. The automatic part (spring, catch-up, acceleration, terrain, collision, braking) is untouched.
//
// Orbit: the manual position is an ANGLE around the rider (not a sideways offset), so the distance stays the pilot's distance while orbiting.
// Angular speed is limited by the tangential speed (orbit speed x radius would be 45 m/s at 30 m) and by the lateral acceleration
// (angular acceleration = lateral acceleration / radius, angular speed <= sqrt(lateral acceleration / radius): a circle needs w^2 R of centripetal acceleration), so a big orbit gets slower in degrees per second, not faster in metres.
#include <cmath>
#include <algorithm>
namespace mform{
struct Cfg{
    float orbitSpeed=1.5708f;     // rad/s at full stick (Manual Orbit Speed, 90 deg/s)
    float orbitAcc=4.7124f;       // rad/s^2 (Orbit Acceleration, 270 deg/s^2)
    float distSpeed=8.f;          // m/s radial at full stick (Distance Speed)
    float upSpeed=6.f;            // m/s vertical at full stick (Height Speed)
    float boost=2.f;              // Manual Repositioning Boost (L3)
    float maxTangent=22.f;        // m/s: tangential speed limit of the formation (x boost, never above the follower's own max speed / 2)
    float maxLateral=14.f;        // m/s^2: limit of the tangential acceleration AND of the centripetal acceleration w^2 R of the formation (boost raises it by half the boost factor)
    float rampTime=.30f;          // s: radial / vertical speed reaches full in this time
    float expo=.35f;              // 0 linear .. 1 cubic: a small stick moves slowly and precisely
    float brake=1.6f;             // braking is this much stronger than accelerating: the formation stops where the pilot let go
    float lagFree=2.5f,lagFull=7.5f; // m: when the drone trails its goal by more than lagFree the commands fade out (no wound-up rubber band), 0 at lagFull
};
struct S{float ang=0,angV=0,radV=0,upV=0;float lagK=1;};
struct In{float side=0,closer=0,climb=0;bool boost=false;float radius=5.f;float lag=0;float follMax=100.f;float dt=.016f;};
struct Out{float dAng=0,angVel=0,radVel=0,upVel=0;};   // angVel rad/s, radVel m/s (+ outwards), upVel m/s: what the pilot moved this step and the velocity of the goal it caused (the feed-forward)
inline float shape(float s,float expo){const float a=std::fabs(s);const float k=(1-expo)+expo*a*a;return s*k;}   // 1.0 stays 1.0
inline float toward(float v,float target,float maxStep){const float d=target-v;return v+std::clamp(d,-maxStep,maxStep);}
inline Out step(S& s,const Cfg& c,const In& in){
    Out o;const float dt=std::max(in.dt,1e-4f);
    const float bk=in.boost?std::max(c.boost,1.f):1.f;
    // the drone trails the goal: fade the commands out smoothly (the formation never runs more than ~7 m ahead of the drone)
    const float lagK=std::clamp(1-(in.lag-c.lagFree)/(c.lagFull-c.lagFree),0.f,1.f);
    s.lagK=lagK;
    // --- orbit ---
    const float R=std::max(in.radius,2.f);
    const float vt=std::min(c.maxTangent*bk,in.follMax*.5f);
    const float L=c.maxLateral*(1+(bk-1)*.5f);
    const float wMax=std::min({c.orbitSpeed*bk,vt/R,std::sqrt(L/R)});   // sqrt(L / R): the centripetal acceleration w^2 R of a circle stays within L
    const float aMax=std::min(c.orbitAcc*bk,L/R);
    const float wT=shape(std::clamp(in.side,-1.f,1.f),c.expo)*wMax*lagK;
    const bool braking=std::fabs(wT)<std::fabs(s.angV)||wT*s.angV<0;
    const float w0=s.angV;
    s.angV=toward(s.angV,wT,aMax*(braking?c.brake:1.f)*dt);
    o.dAng=.5f*(w0+s.angV)*dt;s.ang+=o.dAng;o.angVel=s.angV;   // (trapezoid: the angle does not depend on the frame rate to first order)
    // --- distance (radial): + = outwards ---
    const float rT=-shape(std::clamp(in.closer,-1.f,1.f),c.expo)*c.distSpeed*bk*lagK;
    const float rAcc=c.distSpeed*bk/c.rampTime;
    s.radV=toward(s.radV,rT,rAcc*(std::fabs(rT)<std::fabs(s.radV)?c.brake:1.f)*dt);
    o.radVel=s.radV;
    // --- height ---
    const float uT=shape(std::clamp(in.climb,-1.f,1.f),c.expo)*c.upSpeed*bk*lagK;
    const float uAcc=c.upSpeed*bk/c.rampTime;
    s.upV=toward(s.upV,uT,uAcc*(std::fabs(uT)<std::fabs(s.upV)?c.brake:1.f)*dt);
    o.upVel=s.upV;
    return o;
}
// WHY THE ACCELERATION TOO (alpha.5e): the follower is  x'' = accel * (lead + catch-up * (goal - x) + ff - x')  (chase.h). With the velocity feed-forward alone
// the manual part of the goal is tracked by a transfer function with a zero at -catch-up, which OVERSHOOTS when the goal stops (a tester setting of
// catch-up 1.0 / accel 4.0: up to 8 % of the travelled way). Adding the acceleration of the goal to the force makes the manual part follow EXACTLY
// (the error obeys the homogeneous equation of the automatic tracking): no lag, no overshoot, whatever Catch-up strength and Acceleration are.
// Velocity of the goal caused by the manual command, in the horizontal plane. `a` = total orbit angle (auto + manual), the goal is
// p + (back * -cos a + right * sin a) * radius (chase.h); returns d(goal)/dt of the MANUAL part: angular + radial.
inline void feedForward(float a,float radius,float angVel,float radVel,float backX,float backZ,float rightX,float rightZ,float& vx,float& vz){
    const float c=std::cos(a),s=std::sin(a);
    const float tx=backX*s+rightX*c,tz=backZ*s+rightZ*c;          // d/da of (back*-cos a + right*sin a)
    const float ux=-backX*c+rightX*s,uz=-backZ*c+rightZ*s;        // the unit direction rider -> goal
    vx=tx*radius*angVel+ux*radVel;vz=tz*radius*angVel+uz*radVel;
}
}
