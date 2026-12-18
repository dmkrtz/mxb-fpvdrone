#pragma once
// Movement reference, body heading and camera gimbal of 1.4 (alpha.3; concept sections 2, 4, 5.1, 6.1, 6.4, 12).
// Pure C++ (no Windows, no game, no globals): tools/rig_test.cpp runs it natively.
//
// 1.3.2 had one value `heading` that was the body, the camera and the reference of the stick movement at once. If the body
// turns towards the movement by itself (Movement Direction) and the stick stays relative to the body, "left stick right"
// flies a circle (concept 4.1). 1.4 keeps three values apart:
//   refYaw   the direction the stick moves the drone in; changes only by an explicit input (turn, latch), never by itself
//   body     where the quad points (model, shadow, sound, relay); in Movement Direction it follows the movement
//   gimbal   the FPV camera relative to the body (pan) and the world direction it holds in Free Look (panWorld)
// Angles in radians, yaw clockwise from +z (f = (sin, 0, cos), right = (cos, 0, -sin)), positive pan = right.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
namespace rig {
constexpr float PI=3.14159265358979f,TAU=6.28318530717959f,DEG=PI/180.f;
// (-pi, pi]
inline float wrap(float a){if(!std::isfinite(a))return 0;a=std::fmod(a+PI,TAU);if(a<=0)a+=TAU;return a-PI;}

// ---------------------------------------------------------------- refYaw (concept 4.2 / 4.3, decision O2)
// The left stick latches the reference onto the camera's world direction when it leaves the neutral zone after at least
// NEUTRAL_MIN seconds in it; while it stays out the reference does not move (so nothing that turns the camera or the body
// can bend the path). Hysteresis on the stick: out above LS_ON, back in below LS_OFF. A quick release and push again
// (< NEUTRAL_MIN) keeps the old reference: no jump while correcting.
constexpr float LS_ON=.25f,LS_OFF=.15f,NEUTRAL_MIN=.2f;
struct Ref{float yaw=0;bool engaged=false;float neutralT=1e9f;bool latched=false;};   // latched: set by the last engage (for the log)
inline void resetRef(Ref& r,float yaw){r.yaw=wrap(yaw);r.engaged=false;r.neutralT=1e9f;r.latched=false;}
// stick: magnitude of the movement stick (0..1+). turn: explicit yaw this frame (rad). latch: Movement Direction in Free Look /
// Target Lock (else the reference is the body and only `turn` moves it). camYaw: world yaw of the camera on screen.
inline void updateRef(Ref& r,float stick,float turn,bool latch,float camYaw,float dt,float neutralMin=NEUTRAL_MIN){
    r.latched=false;
    if(r.engaged){if(stick<LS_OFF){r.engaged=false;r.neutralT=dt;}}   // (this frame is neutral already)
    else if(stick>LS_ON){r.engaged=true;if(latch&&r.neutralT>=neutralMin-1e-4f){r.yaw=wrap(camYaw);r.latched=true;}}
    else r.neutralT=std::min(r.neutralT+dt,1e9f);
    r.yaw=wrap(r.yaw+turn);
}
// Stick movement in the world (concept 4.2): velIntent = speed * (f(ref) * forward + r(ref) * strafe); y is the climb.
inline void intent(float ref,float forward,float strafe,float speed,float* out2){
    float s=std::sin(ref),c=std::cos(ref);out2[0]=speed*(s*forward+c*strafe);out2[1]=speed*(c*forward-s*strafe);}

// ---------------------------------------------------------------- body heading, Movement Direction (concept 6.1)
// Input: the horizontal velocity the body should face (the stick's intent while it is out, else the real velocity).
//  1. hysteresis on speed: moving above V_ON, standing below V_OFF (1 m/s in the middle); standing keeps the last heading
//  2. error e = wrap(atan2(vx, vz) - yaw)
//  3. backwards (|e| > BACK): no turn; only after BACK_T seconds above BACK_V it turns, at the maximum rate (no sudden 180)
//  4. turn e * (1 - exp(-K * dt)), at most MAX_RATE * dt: the same path at any frame rate
//  5. `pause` (an explicit turn and HOLD_AFTER seconds after it, a viewpoint flight): no automatic turn
constexpr float V_ON=1.2f,V_OFF=.8f,BACK=120.f*DEG,BACK_T=1.5f,BACK_V=3.f,K=2.5f,MAX_RATE=120.f*DEG,HOLD_AFTER=1.f;
struct Body{float yaw=0;bool moving=false;float backT=0;};
inline void resetBody(Body& b,float yaw){b.yaw=wrap(yaw);b.moving=false;b.backT=0;}
inline void movementDirection(Body& b,float vx,float vz,float dt,bool pause){
    float sp=std::hypot(vx,vz);
    if(b.moving){if(sp<V_OFF)b.moving=false;}else if(sp>V_ON)b.moving=true;
    if(!b.moving||pause||dt<=0){b.backT=0;return;}
    float e=wrap(std::atan2(vx,vz)-b.yaw),lim=MAX_RATE*dt,step;
    if(std::fabs(e)>BACK){
        b.backT=sp>BACK_V?b.backT+dt:0.f;
        if(b.backT<BACK_T)return;
        step=std::clamp(e,-lim,lim);
    }else{b.backT=0;step=std::clamp(e*(1-std::exp(-K*dt)),-lim,lim);}
    b.yaw=wrap(b.yaw+step);
}

// ---------------------------------------------------------------- FPV gimbal, horizontal (concept 5.2, Free Look)
// pan: relative to the body (what the model and the OSD show), panWorld: the world direction the camera holds. Free Look holds
// panWorld, so the picture does not turn when the body turns by itself; at the limit panWorld is dragged along. An explicit
// turn of the drone turns panWorld too (turnRig).
struct Gimbal{float pan=0,panWorld=0;};
inline void resetGimbal(Gimbal& g,float bodyYaw){g.pan=0;g.panWorld=wrap(bodyYaw);}
inline void turnRig(Gimbal& g,float d){g.panWorld=wrap(g.panWorld+d);}
// rate: pan input (rad/s, + right). lim: half range (rad). centre: magnetic centre without input (|pan| < 2 deg snaps to 0;
// only where the body does not turn by itself, else the camera would be dragged with it again).
inline void freeLook(Gimbal& g,float bodyYaw,float rate,float lim,float dt,bool centre){
    g.panWorld=wrap(g.panWorld+rate*dt);
    float p=wrap(g.panWorld-bodyYaw);
    if(p>lim){p=lim;g.panWorld=wrap(bodyYaw+lim);}else if(p<-lim){p=-lim;g.panWorld=wrap(bodyYaw-lim);}
    if(centre&&std::fabs(rate)<1e-4f&&std::fabs(p)<2.f*DEG){p=0;g.panWorld=wrap(bodyYaw);}
    g.pan=p;
}
// Pan set relative to the body (Fixed: back to 0; Watch / Follow: the 1.3.2 spring of the cinema pan); keeps panWorld in step.
inline void setPan(Gimbal& g,float bodyYaw,float pan){g.pan=pan;g.panWorld=wrap(bodyYaw+pan);}
// One frame of the FPV gimbal (drone.h gimbalStep). in: -1..1 (pan input; Free Look: rate, 0 below the threshold).
enum class GimbalMode{Fixed,FreeLook,Autopilot};
inline void gimbalStep(Gimbal& g,float bodyYaw,GimbalMode m,float in,float lim,float dt,bool centre){
    if(m==GimbalMode::Autopilot)setPan(g,bodyYaw,g.pan+(in*lim-g.pan)*(1-std::exp(-8.f*dt)));     // watch / follow: springs back (1.3.2)
    else if(m==GimbalMode::FreeLook)freeLook(g,bodyYaw,in*90.f*DEG,lim,dt,centre);                // free flight: rate 90 deg/s, world-held
    else{float p=g.pan*std::exp(-8.f*dt);if(std::fabs(p)<.05f*DEG)p=0;setPan(g,bodyYaw,p);}       // fixed / acro: back to 0 (1.3.2)
}

// ---------------------------------------------------------------- momentum of Stabilized flight (1.3.2, unchanged)
// The velocity follows the stick target as a damped spring (w 5.5, damping 0.82: a stop overshoots ~1.5 % and settles),
// viewpoint flights calm (3.5, 1). Steps of at most 10 ms.
inline void momentum(float* vel,float* acc,const float* target,bool calm,float dt){
    const float w=calm?3.5f:5.5f,z=calm?1.f:.82f;
    int n=std::max(1,int(std::ceil(dt/.01f)));float h=dt/n;
    for(int k=0;k<n;k++)for(int i=0;i<3;i++){acc[i]+=(w*w*(target[i]-vel[i])-2*z*w*acc[i])*h;vel[i]+=acc[i]*h;}
}

// ---------------------------------------------------------------- Target Lock, closed form (concept 2)
// d = target - camera (world). ref: yaw of the reference frame (Stabilized: the body yaw, horizon level).
// d_b = R_ref^T d: x = d.r(ref), z = d.f(ref). pan = atan2(x, z), elev = atan2(y, hypot(x, z)). Target almost straight
// above / below (hypot < 0.3 m): the pan stays at `lastPan`, only the elevation runs.
struct Aim{float pan,elev;bool steep;};
inline Aim solve(float dx,float dy,float dz,float ref,float lastPan){
    float s=std::sin(ref),c=std::cos(ref),bx=dx*c-dz*s,bz=dx*s+dz*c,h=std::hypot(bx,bz);
    Aim a;a.elev=std::atan2(dy,h);a.steep=h<.3f;a.pan=a.steep?lastPan:std::atan2(bx,bz);return a;}

// ---------------------------------------------------------------- springs in sub-steps (A13, concept 12)
// Critically damped spring x'' = w^2 e - 2 w x', semi-implicit Euler in steps of at most 10 ms, so the camera turns the
// same at 30, 60 and 144 fps and stays stable for short look times (w = 50/s at 30 fps was w*dt = 1.7 with one step).
constexpr float SUBSTEP=.01f;
inline int substeps(float dt){return dt>0?std::max(1,int(std::ceil(dt/SUBSTEP-1e-4f))):0;}
inline void spring(float& x,float& v,float target,float w,float dt,bool angle){
    int n=substeps(dt);if(!n)return;float h=dt/n;
    for(int k=0;k<n;k++){float e=angle?wrap(target-x):target-x;v+=(w*w*e-2*w*v)*h;x+=v*h;if(angle)x=wrap(x);}
}

// ---------------------------------------------------------------- camera basis
// Horizon-level camera at yaw / pitch (pitch + = up): x right, y up, z forward (the game's camera rows).
inline void basis(float yaw,float pitch,float* x,float* y,float* z){
    float c=std::cos(yaw),s=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
    x[0]=c;x[1]=0;x[2]=-s;y[0]=-s*sp;y[1]=cp;y[2]=-c*sp;z[0]=s*cp;z[1]=sp;z[2]=c*cp;}
// The FPV camera part of the model, relative to the body (concept 5.1 / 13): Stabilized = what the picture shows, i.e. the
// look pitch seen from the body that leans nose-down by `noseDown`; acro = the mount angle (uptilt), rigid on the frame.
inline float modelTilt(bool acro,float uptiltDeg,float pitch,float noseDown){return acro?uptiltDeg:(pitch+noseDown)/DEG;}

// ---------------------------------------------------------------- relay pose bytes 25-26 (decision O14)
// The 28-byte pose had `followed` (i16, always -1) in bytes 25-26; no client and not the relay read it (1.3.2 copies only
// bytes 1-24, relay.js forwards the 27 bytes unchanged). 1.4 sends the camera there: pan and tilt of the FPV part relative to
// the body in whole degrees (i8 each), and sets flag bit 1 so a receiver knows they are valid. Old senders never set bit 1.
constexpr uint8_t FLAG_ARMED=1,FLAG_CAM=2;
inline void packCam(float panDeg,float tiltDeg,uint8_t* b25){
    auto q=[](float v){if(!std::isfinite(v))v=0;return int8_t(std::lround(std::clamp(v,-127.f,127.f)));};
    b25[0]=uint8_t(q(panDeg));b25[1]=uint8_t(q(tiltDeg));}
inline bool unpackCam(const uint8_t* b25,uint8_t flags,float& panDeg,float& tiltDeg){
    if(!(flags&FLAG_CAM))return false;panDeg=float(int8_t(b25[0]));tiltDeg=float(int8_t(b25[1]));return true;}
// The whole pose as online.h sends it (28 bytes, size unchanged) and as it arrives from the relay (30 bytes: 0x01, sender id
// u16, then bytes 1..27 of the pose). p: x y z, body yaw, bank, nose-down tilt (f32, little endian as on x86).
constexpr int POSE_LEN=28,FWD_LEN=30;
inline void encodePose(const float* p6,const float* cam2,uint8_t flags,uint8_t* out28){
    out28[0]=1;std::memcpy(out28+1,p6,24);packCam(cam2[0],cam2[1],out28+25);out28[27]=uint8_t(flags|FLAG_CAM);}
// false: not a pose, or a value that is not finite / out of the world (the packet is dropped, as in 1.3.2).
inline bool decodePose(const uint8_t* b,size_t n,int& id,float* p6,float* cam2,bool& hasCam){
    if(n!=FWD_LEN||b[0]!=1)return false;
    id=b[1]|(b[2]<<8);std::memcpy(p6,b+3,24);
    for(int i=0;i<6;i++)if(!std::isfinite(p6[i])||std::fabs(p6[i])>1e6f)return false;
    hasCam=unpackCam(b+27,b[29],cam2[0],cam2[1]);if(!hasCam)cam2[0]=cam2[1]=0;return true;}
}
