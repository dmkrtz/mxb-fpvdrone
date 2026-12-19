#pragma once
// Alpha 6.1c: leaving Watch / Follow (B, or the automatic switch to free flight) never snaps the picture. The view direction the player had stays EXACTLY
// as it is (world yaw held); the drone's body turns towards it - smoothly, with a bounded rate and acceleration - and the gimbal pan shrinks by as much as
// the body turns (pan = view - body). Before: the camera followed its own return rule (Fixed: pan back to 0 within ~0.4 s) and the body went back to its
// heading, so the picture swung round to where the body pointed. Pure logic: drone.h applies it, tools/handover_test.cpp checks it (30 / 60 / 144 fps).
#include <cmath>
#include <algorithm>
#include "rig.h"
namespace ho{
constexpr float RATE=150.f*rig::DEG,ACCEL=720.f*rig::DEG,K=4.f,DONE=.02f*rig::DEG;   // body turn: at most 150 deg/s, 720 deg/s^2 (no step at the start), approach K = 4 /s
struct S{bool on=false;float body=0,view=0,v=0;};
inline void begin(S& s,float body,float view){s.on=true;s.body=rig::wrap(body);s.view=rig::wrap(view);s.v=0;}
inline void cancel(S& s){s.on=false;s.v=0;}
// One frame: the body yaw of this frame (pan = wrap(view - body), the caller sets it). Ends by itself when the body is on the view.
inline float step(S& s,float dt){
    if(!s.on)return s.body;
    const float e=rig::wrap(s.view-s.body);
    const float vt=std::clamp(e*K,-RATE,RATE);
    s.v+=std::clamp(vt-s.v,-ACCEL*dt,ACCEL*dt);
    s.body=rig::wrap(s.body+s.v*dt);
    if(std::fabs(rig::wrap(s.view-s.body))<DONE){s.body=s.view;s.on=false;s.v=0;}
    return s.body;
}

// The two gimbals (FPV camera and Action camera) of the drone. The one the player flies by (`primary`: the Action camera in the Action view, else the
// FPV camera) keeps its world direction exactly; the body turns to it. The other one - the Action cam you see on the model in the third-person view -
// holds its world direction while the body turns and only then (if still off the body) eases to it with the same bounded rates: no snap, no wobble.
struct Duo{
    S body,other;bool haveOther=false;
    bool on()const{return body.on||(haveOther&&other.on);}
    void begin(float bodyYaw,float primaryWorld,bool haveOtherGimbal,float otherWorld){
        ho::begin(body,bodyYaw,primaryWorld);haveOther=haveOtherGimbal;if(haveOther)ho::begin(other,otherWorld,bodyYaw);}
    void cancel(){ho::cancel(body);ho::cancel(other);}
    // One frame: the body yaw, the primary gimbal's pan and the other one's pan (both relative to the body). The other gimbal holds ITS world direction while
    // the body turns (usually it looks at the same rider as the primary one: then both arrive at pan 0 together); only if it is still off the body then, it turns to it.
    void step(float dt,float& b,float& panPrimary,float& panOther){
        const bool turning=body.on;
        b=ho::step(body,dt);panPrimary=rig::wrap(body.view-b);
        if(!haveOther){panOther=0;return;}
        if(turning){panOther=rig::wrap(other.body-b);return;}   // (held: its world yaw does not move)
        other.view=b;const float w=ho::step(other,dt);panOther=rig::wrap(w-b);
    }
};
}
