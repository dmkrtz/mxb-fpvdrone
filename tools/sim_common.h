#pragma once
// Shared by the offline simulations (tools/broadcast_test.cpp, tools/switch_test.cpp): scripted rider paths. SIMPLIFIED MODEL, not the game.
// Copied from tools/follow_test.cpp (alpha.5c) so that the Follow test stays as it was.
#include <cmath>
#include <vector>
#include <string>
#include <functional>
#include <algorithm>
static float wrap(float a){return std::atan2(std::sin(a),std::cos(a));}
struct V3{float x=0,y=0,z=0;};
struct RiderState{float x,y,z,vx,vz,heading,ramp,air,turn14;bool crashed;float groundY;};
struct Path{   // scripted rider path, integrated at 1 ms, sampled by time
    std::string name;float T=0,tMetric=2.f;std::vector<RiderState> s;
    RiderState at(float t)const{float u=std::clamp(t,0.f,T)*1000.f;size_t i=std::min(size_t(u),s.size()-2);float k=u-i;RiderState a=s[i],b=s[i+1],r=a;
        r.x=a.x+(b.x-a.x)*k;r.y=a.y+(b.y-a.y)*k;r.z=a.z+(b.z-a.z)*k;r.vx=a.vx+(b.vx-a.vx)*k;r.vz=a.vz+(b.vz-a.vz)*k;r.heading=a.heading;r.ramp=a.ramp;r.air=a.air+(b.air-a.air)*k;r.turn14=a.turn14;return r;}
};
struct Spec{
    std::string name;float T;
    std::function<float(float)> speed;           // m/s
    std::function<float(float)> yawRate;         // rad/s
    std::vector<float> jumps;                    // take-off times
    std::function<float(float)> groundH;         // terrain height under the rider (m)
    std::function<float(float)> bumps=nullptr;   // extra vertical noise (rough ground)
    float crashAt=-1,crashEnd=-1;                // crashed flag window
    float tMetric=2.f;                           // metrics start (after the transient of the scenario)
    std::function<void(float,RiderState&)> post=nullptr;   // anything else (a slide, a respawn)
};
static Path build(const Spec& sp){
    Path p;p.name=sp.name;p.T=sp.T;p.tMetric=sp.tMetric;int n=int(sp.T*1000)+2;p.s.resize(n);
    float x=0,z=0,h=0;
    std::vector<float> head(n);
    for(int i=0;i<n;i++){float t=i*.001f;head[i]=h;float v=sp.speed(t);h+=sp.yawRate(t)*.001f;x+=std::sin(h)*v*.001f;z+=std::cos(h)*v*.001f;
        RiderState r{};r.x=x;r.z=z;r.heading=h;r.vx=std::sin(h)*v;r.vz=std::cos(h)*v;r.groundY=sp.groundH(t);r.y=r.groundY;r.crashed=t>=sp.crashAt&&t<sp.crashEnd&&sp.crashAt>=0;
        float air=0;for(float j:sp.jumps){float u=t-j;if(u>0&&u<1.3f){float y=6.f*u-4.9f*u*u;air=std::max(air,y);}}
        r.y+=air;r.air=std::max(0.f,air-.6f);if(sp.bumps)r.y+=sp.bumps(t);if(sp.post)sp.post(t,r);p.s[i]=r;}
    for(int i=0;i<n;i++){float t=i*.001f;auto& r=p.s[i];float v=std::hypot(r.vx,r.vz);
        // simplified look-ahead: upcoming corner (heading 22 m ahead against 0.3 s ago) and the ramp (a take-off within 14..24 m)
        float tau=22.f/std::max(v,4.f);int j=std::min(n-1,i+int(tau*1000));int k=std::max(0,i-300);r.turn14=wrap(head[j]-head[k]);
        float reach=std::clamp(v*1.4f,14.f,24.f)/std::max(v,1.f);r.ramp=0;for(float jt:sp.jumps)if(jt>t&&jt-t<reach)r.ramp=.4f;}
    return p;
}
