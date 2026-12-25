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

// ---------------------------------------------------------------- Subject Relative movement (alpha.5b, manual Target Lock, Modern)
// The left stick is relative to the tracked rider, not to the body: forward = towards him, back = away, right / left = round him towards screen
// right / left (the camera looks at him, so "screen right" is the tangent). The horizontal basis comes from the drone-to-rider direction;
// the drone never turns, follows or changes height by itself - this only decides where the stick points.
//  * diagonals are normalized (|stick| <= 1)
//  * round him with the forward stick neutral: the drone's own radial speed is taken out of the command, and - while the rider is (almost)
//    standing - the distance latched at the start of the orbit is held, so the path is a circle and not a spiral
//  * rider within 1 m (above / below / next to the drone): the basis is frozen at the last valid direction; no flip, no NaN
struct Subj{float yaw=0,r0=0,ib=0;bool valid=false,orb=false;float d=0;};
inline void resetSubj(Subj& s){s=Subj{};}
constexpr float SUBJ_D_MIN=1.0f,SUBJ_ORBIT_D=2.0f,SUBJ_RADIAL_GAIN=1.2f,SUBJ_HOLD_GAIN=4.0f,SUBJ_HOLD_I=6.0f;
// dx, dz: drone -> rider (horizontal). vx, vz: the drone's own horizontal velocity. tv: rider's horizontal speed (m/s, for the distance hold).
// out2: the world velocity (x, z) the stick asks for; `speed` m/s at full deflection.
inline void subjectIntent(Subj& s,float dx,float dz,float vx,float vz,float tv,float fwd,float strafe,float speed,float dt,float* out2){
    if(!std::isfinite(dx)||!std::isfinite(dz)||!std::isfinite(vx)||!std::isfinite(vz)){s.valid=false;}
    else{s.d=std::hypot(dx,dz);if(s.d>=SUBJ_D_MIN){s.yaw=std::atan2(dx,dz);s.valid=true;}}
    float m=std::hypot(fwd,strafe);if(m>1.f){fwd/=m;strafe/=m;}
    if(!s.valid){out2[0]=out2[1]=0;return;}   // (nothing to be relative to yet: the stick does nothing, the caller keeps the old reference)
    const bool orbit=std::fabs(fwd)<.1f&&std::fabs(strafe)>.05f&&s.d>=SUBJ_ORBIT_D&&s.d>=SUBJ_D_MIN;
    if(!orbit||!s.orb){s.r0=s.d;s.ib=0;}   // (the distance of the moment the orbit starts)
    s.orb=orbit;
    if(orbit){
        const float sn=std::sin(s.yaw),cs=std::cos(s.yaw);
        const float vrad=vx*sn+vz*cs;                       // towards the rider (+)
        float corr=-vrad*SUBJ_RADIAL_GAIN/std::max(speed,1.f);
        const float still=std::clamp(1.f-tv/1.5f,0.f,1.f);   // a moving rider is not held: that would be Follow
        const float e=(s.d-s.r0)*still;   // (PI: the velocity filter of the flight leaves a steady inward lean in a circle; the integral takes it out)
        s.ib=std::clamp(s.ib+e*SUBJ_HOLD_I*dt,-.4f*speed,.4f*speed)*(still>0?1.f:std::exp(-dt*3.f));
        corr+=(e*SUBJ_HOLD_GAIN+s.ib)/std::max(speed,1.f);
        fwd+=std::clamp(corr,-.5f,.5f);
    }
    intent(s.yaw,fwd,strafe,speed,out2);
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

// ---------------------------------------------------------------- the camera turn of the follower / lock (alpha.6 review)
// One frame of chase.h's look block, as a function (tools/switch_test.cpp runs exactly this): both angles on a critically damped spring, then - after the
// slow phase of a rider switch - the picture's hard limit (the aim stays within 90 % of the half field of view; the pitch within 80 %), then a bound on the
// yaw turned in ONE frame (maxTurn rad/s; 0 = off, the behaviour before). Why the bound: when the drone passes the rider on (almost) the same line, the direction
// to him flips by 180 deg between two frames (`solve`: the horizontal distance goes through 0 within a frame; the "steep" gate holds the pan only below 0.3 m),
// and the hard limit then pulled the view by (180 deg - limit) = ~149 deg in ONE frame. The spring alone turns at most w * error / e (about 2200 deg/s at tau 0.06).
struct AimState{float hS=0,pS=0,hV=0,pV=0;};
constexpr float MAX_TURN=6.2832f;   // rad/s (360 deg/s): far above every deliberate camera motion of the follower (< 120 deg/s in the simulations), far below a flip
inline void aimStep(AimState& a,float wantYaw,float wantPitch,float tau,float half,bool limits,float maxTurn,float dt){
    const float h0=a.hS;const float w=2/tau;
    spring(a.hS,a.hV,wantYaw,w,dt,true);spring(a.pS,a.pV,wantPitch,w,dt,false);
    if(limits){
        const float lim=half*.9f;float off=wrap(wantYaw-a.hS);if(std::fabs(off)>lim){a.hS=wrap(wantYaw-std::copysign(lim,off));a.hV*=.5f;}
        if(a.pS<wantPitch-half*.8f)a.pS=wantPitch-half*.8f;if(a.pS>wantPitch+half*.8f)a.pS=wantPitch+half*.8f;}
    if(maxTurn>0&&dt>0){const float dy=wrap(a.hS-h0),m=maxTurn*dt;if(std::fabs(dy)>m){a.hS=wrap(h0+std::copysign(m,dy));a.hV=std::clamp(a.hV,-maxTurn,maxTurn);}}
}

// Slow phase after a rider switch / follow start (fix: the view whipped round). `pan` (1 -> 0) shortens the spring time and used to run out after ~1.25 s no matter
// where the view was: the drone is still braking / turning then, the new rider is often > 90 deg off, and the hard limit of aimStep snapped the view onto him
// (the "swing out before the flight"). Now the phase only runs out once the new rider is inside the picture (err < 60 % of the half field of view), at most
// PAN_HOLD_MAX seconds, and the turn rate is capped during it (PAN_TURN, easing up to MAX_TURN as `pan` falls).
constexpr float PAN_TURN=2.1f,PAN_HOLD_MAX=6.f;   // rad/s (120 deg/s)
inline float panDecay(float pan,float yawErr,float half,float& held,float dt){
    if(pan<=0)return 0.f;
    if(std::fabs(yawErr)>half*.6f&&held<PAN_HOLD_MAX){held+=dt;return pan;}
    return std::max(0.f,pan-dt*.8f);}
inline float panTurnLimit(float pan){const float k=std::clamp(pan,0.f,1.f);const float s=k*k*(3-2*k);return MAX_TURN+(PAN_TURN-MAX_TURN)*s;}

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

// ================================================================ alpha.4: Camera Control (concept 5, 6; decisions O3, O12)
// Fixed / Free Look / Target Lock of the FPV camera (and, optionally, of the Action camera), body assist for Follow and Watch,
// return behaviour, horizon stabilization. Pure maths like everything above: tools/cam_test.cpp runs it natively, drone.h calls the
// same functions.
enum class CC{Fixed=0,FreeLook=1,TargetLock=2};
enum class Ret{Hold=0,Spring=1,Smooth=2};

// ---------------------------------------------------------------- Target tracker (manual flight)
// The world direction to a target, smoothed like the follower's look (critically damped spring, `tau` = look time). Used for Target
// Lock in manual flight; Follow / Watch take the same direction from chase.h (which has its own spring, unchanged since 1.3.2).
struct Tracker{float yaw=0,pitch=0,vy=0,vp=0,lastPan=0;bool init=false;};
inline void resetTracker(Tracker& t){t=Tracker{};}
inline void trackerStep(Tracker& t,float dx,float dy,float dz,float tau,float dt){
    Aim a=solve(dx,dy,dz,0.f,t.lastPan);t.lastPan=a.pan;
    if(!t.init){t.yaw=a.pan;t.pitch=a.elev;t.vy=t.vp=0;t.init=true;return;}
    const float w=2.f/std::max(.02f,tau);
    spring(t.yaw,t.vy,a.pan,w,dt,true);spring(t.pitch,t.vp,a.elev,w,dt,false);
}

// ---------------------------------------------------------------- Preferred body heading in Follow (concept 6.3)
// Moving: the movement direction (6.1). Standing (below 0.8 m/s): towards the target, so the camera is not left at the limit.
inline void followBase(Body& b,float vx,float vz,float lookYaw,bool haveLook,float dt){
    movementDirection(b,vx,vz,dt,false);
    if(!b.moving&&haveLook&&dt>0){float e=wrap(lookYaw-b.yaw),lim=MAX_RATE*dt;b.yaw=wrap(b.yaw+std::clamp(e*(1-std::exp(-K*dt)),-lim,lim));}
}

// ---------------------------------------------------------------- Body assist (decision O3)
// The body points where the preferred heading says (`base`: Follow = movement direction, Watch = the heading it started with). The
// camera turns on its gimbal up to `lim`. Only when the needed camera angle is bigger than the limit, the body turns - by the excess:
//   needed 60 -> assist 0, camera 60 | 90 -> 0, 90 | 120 -> 30, 90 | 150 -> 60, 90      (limit 90)
// body = base + a. The needed angle is counted continuously (r: it follows the camera, never jumps at +-180), so a target that passes
// behind the drone is followed in the same sense of rotation, and the camera never flips. a follows the excess with a critically
// damped spring plus the target's speed as feed-forward (a moving target does not leave the picture) and at most MAX_ASSIST rad/s;
// it goes back to the preferred heading by itself when the excess is gone. The preferred heading is the nearest whole turn of the
// body: the choice changes only when another turn is nearer by ASSIST_HYS, so a target wobbling around "directly behind" cannot make
// the body change its direction of turning.
constexpr float ASSIST_W=8.f,ASSIST_HYS=60.f*DEG,MAX_ASSIST=120.f*DEG,PAN_SLEW=TAU,PAN_CAPTURE=PI;   // rad/s
struct Assist{float a=0,v=0,tdot=0,lastT=0;int hk=0;bool have=false;float r=0;};   // r: the needed angle, counted continuously (log / tests)
inline void resetAssist(Assist& s){s=Assist{};}
// cam: where the camera is now relative to `base`, unwrapped (a + pan). Returns the target of `a`.
inline float assistTarget(Assist& s,float req,float cam,float lim){
    const float r=cam+wrap(req-cam);s.r=r;
    auto cost=[&](int k){float h=TAU*k,T=std::clamp(h,r-lim,r+lim);return std::fabs(T-h);};
    int kc=int(std::lround(r/TAU)),best=kc;float bc=cost(kc);
    for(int k=kc-2;k<=kc+2;k++){float c=cost(k);if(c<bc){bc=c;best=k;}}
    if(best!=s.hk&&bc+ASSIST_HYS<cost(s.hk))s.hk=best;
    return std::clamp(TAU*s.hk,r-lim,r+lim);
}
// exact: the whole turn is the body's (Fixed camera in Follow / Watch = 1.3.2: the body looks at the target).
inline void assistSpring(Assist& s,float T,float dt,bool exact){
    if(exact){s.a=T;s.v=s.tdot=0;s.lastT=T;s.have=true;}
    else{
        if(!s.have){s.lastT=T;s.have=true;}
        if(dt>0){float d=std::clamp((T-s.lastT)/dt,-3.f,3.f);s.tdot+=(d-s.tdot)*(1-std::exp(-20.f*dt));}
        s.lastT=T;
        int n=substeps(dt);if(n){float h=dt/n;
            for(int k=0;k<n;k++){s.v+=(ASSIST_W*ASSIST_W*(T-s.a)-2*ASSIST_W*(s.v-s.tdot))*h;s.v=std::clamp(s.v,-MAX_ASSIST,MAX_ASSIST);s.a+=s.v*h;}}
    }
    int n=int(std::lround(s.a/TAU));if(n){s.a-=n*TAU;s.hk-=n;s.lastT-=n*TAU;s.r-=n*TAU;}   // whole turns are only counted (the numbers stay small)
}

// ---------------------------------------------------------------- Return behaviour (decision O12)
// One axis (pan, tilt, framing offset). Hold: the stick is a rate, the value stays. Spring: the stick is the angle up to the limit
// and the value springs back. Smooth Return: a rate, and after `delay` s without input it eases back to 0 (at most `speed`).
constexpr float RET_K=4.f,SPRING_K=8.f;
inline float easeToZero(float x,float speed,float dt){
    float m=std::fabs(x);if(m<1e-6f)return 0;
    float step=std::min(speed*dt,m*(1-std::exp(-RET_K*dt)));m-=step;if(m<.05f*DEG)m=0;return x<0?-m:m;}
struct Axis{float idle=0;};
// Adds dt to the idle time; returns how much of this frame lies behind the delay (so the return starts at the exact moment, at any frame rate).
inline float afterDelay(float& idle,float delay,float dt){idle=std::min(idle+dt,1e6f);return idle>=delay?std::min(dt,idle-delay):0.f;}
inline void axisStep(float& x,Axis& ax,Ret r,float in,float rate,float lim,float delay,float speed,float dt){
    const bool active=std::fabs(in)>.05f;
    if(r==Ret::Spring){x+=((active?in:0.f)*lim-x)*(1-std::exp(-SPRING_K*dt));ax.idle=0;}
    else{if(active){x=std::clamp(x+in*rate*dt,-lim,lim);ax.idle=0;}
         else{float rd=afterDelay(ax.idle,delay,dt);if(r==Ret::Smooth&&rd>0)x=easeToZero(x,speed,rd);}}
}

// ---------------------------------------------------------------- the camera of one gimbal, one frame
struct CamState{
    Gimbal g;Assist as;Axis axPan,axTilt,axFx,axFy;
    float pitch=0,tr=0;          // look pitch (rad), smoothed tilt rate
    float fx=0,fy=0;             // framing offset in Target Lock: the camera turns right / up by it (rad)
    float panOut=0;bool havePan=false,captured=false;
    float overT=0,underT=0;bool panLimit=false;float rcT=0;
};
struct CamIn{
    CC cc=CC::Fixed;
    bool autopilot=false;        // Follow / Watch: Fixed takes the tracked tilt
    bool assist=false;           // body assist allowed (Follow / Watch, O3); manual Stabilized never
    bool target=false;float lookYaw=0,lookPitch=0;   // the tracked world direction (Target Lock; Fixed in Follow / Watch)
    float base=0;                // preferred body heading
    float panIn=0,tiltIn=0;      // -1..1
    float limFree=45*DEG,limLock=90*DEG;
    Ret ret=Ret::Hold;float delay=1.f,retSpeed=60*DEG,panSpeed=90*DEG,tiltRate=1.25f,tiltLim=1.43f;
    float fxLim=.6f,fyLim=.38f;
    bool centre=false;           // magnetic centre of Free Look (only where the body does not turn by itself)
    bool trackVert=true;         // Target Lock: Full Tracking (the tracked elevation) / false = Horizontal Only (the stick tilts, nothing overwrites it)
    bool recenter=false;         // R3 this frame (Horizontal Only: the tilt eases back to level; Full: the caller clears the framing)
};
struct CamOut{float body=0,pan=0,pitch=0,need=0;bool panLimit=false;};
// st.g.pan is the camera relative to the BODY of this frame (out.body); the caller hands out.body to everything that draws.
inline void cameraStep(CamState& s,const CamIn& in,float dt,CamOut& o){
    const bool lock=in.cc==CC::TargetLock,free_=in.cc==CC::FreeLook;
    // --- framing offset (Target Lock): the stick moves it, the return behaviour brings it back; it never touches the tracking
    if(lock){
        axisStep(s.fx,s.axFx,in.ret,in.panIn,in.panSpeed,in.fxLim,in.delay,in.retSpeed,dt);
        if(in.trackVert)axisStep(s.fy,s.axFy,in.ret,in.tiltIn,in.panSpeed,in.fyLim,in.delay,in.retSpeed,dt);else{s.fy=0;s.axFy=Axis{};}
    }else{s.fx=s.fy=0;s.axFx=s.axFy=Axis{};}
    // --- body = preferred heading + assist
    const bool tracking=in.target&&(lock||(in.autopilot&&in.cc==CC::Fixed));
    float need=0;
    if(tracking){
        const float lim=in.cc==CC::Fixed?0.f:in.limLock;
        const float req=wrap(in.lookYaw+(lock?s.fx:0.f)-in.base);
        const float T=assistTarget(s.as,req,s.as.a+s.g.pan,lim);
        need=s.as.r-s.as.a;
        if(in.assist)assistSpring(s.as,T,dt,in.cc==CC::Fixed);else assistSpring(s.as,0.f,dt,false);
    }else assistSpring(s.as,0.f,dt,false);   // not tracking: the assist goes back to the preferred heading
    o.body=wrap(in.base+s.as.a);
    // --- pan
    if(lock&&in.target){
        need=s.as.r-s.as.a;   // (after the assist step of this frame)
        const float want=std::clamp(need,-in.limLock,in.limLock);
        if(!s.havePan){s.panOut=s.g.pan;s.havePan=true;s.captured=false;}
        if(!s.captured&&std::fabs(want-s.panOut)<2*DEG)s.captured=true;   // first approach to the target slower (180 deg/s), then only a flip is limited (360 deg/s)
        const float slew=(s.captured?PAN_SLEW:PAN_CAPTURE)*dt;
        s.panOut+=std::clamp(want-s.panOut,-slew,slew);
        setPan(s.g,o.body,s.panOut);o.need=need;
        // PAN LIMIT: the needed pan is over the limit by > 2 deg for 0.25 s; gone once it is 2 deg inside
        if(std::fabs(need)>in.limLock+2*DEG){s.overT+=dt;s.underT=0;if(s.overT>=.25f)s.panLimit=true;}
        else if(std::fabs(need)<in.limLock-2*DEG){s.overT=0;s.underT+=dt;if(s.underT>=.25f)s.panLimit=false;}
        else s.overT=0;
    }else{
        s.havePan=false;s.overT=0;s.panLimit=false;o.need=0;
        if(free_&&in.ret==Ret::Spring)setPan(s.g,o.body,s.g.pan+(in.panIn*in.limFree-s.g.pan)*(1-std::exp(-SPRING_K*dt)));
        else if(free_||lock){   // (Target Lock without a target: the camera stays where it is)
            freeLook(s.g,o.body,free_?in.panIn*in.panSpeed:0.f,in.limFree,dt,in.centre&&free_);
            if(free_&&in.ret==Ret::Smooth){
                if(std::fabs(in.panIn)>.05f)s.axPan.idle=0;
                else{float rd=afterDelay(s.axPan.idle,in.delay,dt);if(rd>0)setPan(s.g,o.body,easeToZero(s.g.pan,in.retSpeed,rd));}}
        }else{float p=s.g.pan*std::exp(-8.f*dt);if(std::fabs(p)<.05f*DEG)p=0;setPan(s.g,o.body,p);}   // Fixed: back to 0 (1.3.2)
        s.panOut=s.g.pan;
    }
    o.pan=s.g.pan;
    // --- tilt
    if(in.recenter)s.rcT=.8f;else if(s.rcT>0)s.rcT=std::max(0.f,s.rcT-dt);
    if(lock&&in.trackVert&&in.target)s.pitch=std::clamp(in.lookPitch+s.fy,-in.tiltLim,in.tiltLim);
    else if(in.autopilot&&in.cc==CC::Fixed&&in.target)s.pitch=std::clamp(in.lookPitch,-in.tiltLim,in.tiltLim);
    else if(lock&&in.trackVert){/* no target: stays */}
    else if(free_&&in.ret==Ret::Spring)s.pitch+=(in.tiltIn*in.tiltLim-s.pitch)*(1-std::exp(-SPRING_K*dt));
    else{   // Fixed (manual) and Free Look: the stick tilts the camera (1.3.2: rate 1.25 rad/s with a 12/s response)
        s.tr+=(in.tiltIn*in.tiltRate-s.tr)*(1-std::exp(-12.f*dt));
        s.pitch=std::clamp(s.pitch+dt*s.tr,-in.tiltLim,in.tiltLim);
        if(lock&&s.rcT>0&&std::fabs(in.tiltIn)<.05f){s.pitch*=std::exp(-9.f*dt);if(std::fabs(s.pitch)<.3f*DEG)s.pitch=0;}   // Horizontal Only: R3 levels the camera (a moving stick wins)
        if(free_&&in.ret==Ret::Smooth){
            if(std::fabs(in.tiltIn)>.05f)s.axTilt.idle=0;else{float rd=afterDelay(s.axTilt.idle,in.delay,dt);if(rd>0)s.pitch=easeToZero(s.pitch,in.retSpeed,rd);}}
    }
    o.pitch=s.pitch;o.panLimit=s.panLimit;
}

// ---------------------------------------------------------------- body alignment (alpha.5d)
// Modern manual Target Lock (Subject Relative): the body turns towards the target (at most 90 deg/s) while cameraStep keeps the camera on it
// (the pan compensates: the target is the world direction, the body only the base); the reference (stick directions, flight path) never
// changes: body = reference + off. An explicit turn or leaving Target Lock ends a running alignment; the offset then eases back (<= 90 deg/s).
struct Align{float off=0;bool on=false;};
enum AlignEv{AL_NONE=0,AL_START=1,AL_END_TURN=2,AL_END_LEFT=3,AL_DONE=4};
constexpr float ALIGN_RATE=90.f*DEG,ALIGN_TOL=.5f*DEG;
inline int alignStep(Align& a,bool request,bool able,bool explicitTurn,bool mdActive,float trkYaw,float refYaw,float dt){
    int ev=AL_NONE;
    if(request&&able&&!a.on){a.on=true;ev=AL_START;}
    if(a.on&&(!able||explicitTurn)){a.on=false;ev=able?AL_END_TURN:AL_END_LEFT;}
    const float step=ALIGN_RATE*dt;
    if(a.on){const float want=wrap(trkYaw-refYaw),d=wrap(want-a.off);
        a.off=wrap(a.off+std::clamp(d*(1-std::exp(-6.f*dt)),-step,step));
        if(std::fabs(wrap(want-a.off))<ALIGN_TOL){a.on=false;ev=AL_DONE;}}
    else if(a.off!=0&&(!able||mdActive)){
        if(mdActive)a.off=0;else{a.off+=std::clamp(-a.off*(1-std::exp(-4.f*dt)),-step,step);if(std::fabs(a.off)<.05f*DEG)a.off=0;}}
    return ev;
}

// ---------------------------------------------------------------- Horizon stabilization (concept 5.3, decision of 18.12.)
// 0 = the camera keeps the roll it has today (Stabilized: the small lean `bank`; acro: the attitude of the frame), 100 = fully level.
// Never touches flight, body or movement. Near vertical the roll against the horizon is undefined: the correction fades out
// between 64 and 82 degrees of look pitch, so a camera pointing straight up / down never flips.
inline float stabWeight(float zy){float a=std::fabs(zy);if(a<=.90f)return 1.f;if(a>=.99f)return 0.f;float t=(.99f-a)/.09f;return t*t*(3-2*t);}
// Stabilized: the roll left over after the stabilization (rad). pct 0..100.
inline float stabilizedBank(float bank,float pct){return bank*(1.f-std::clamp(pct,0.f,100.f)*.01f);}
// Roll of a camera basis against the horizon (x right, z forward; rad, + = right side up). 0 for a vertical z.
inline float rollOf(const float* x,const float* z){
    float h=std::hypot(z[0],z[2]);if(h<1e-4f)return 0;
    float r[3]={z[2]/h,0,-z[0]/h},u[3]={z[1]*r[2],z[2]*r[0]-z[0]*r[2],-z[1]*r[0]};
    return std::atan2(x[0]*u[0]+x[1]*u[1]+x[2]*u[2],x[0]*r[0]+x[1]*r[1]+x[2]*r[2]);}
// Acro (a camera with a full attitude): cb / sb for `camera[i*4]=x*cb+y*sb; camera[i*4+1]=y*cb-x*sb` that take pct % of the roll
// out. pct 0 gives cb 1, sb 0 (the matrix of today).
inline void stabilizeAttitude(const float* x,const float* z,float pct,float& cb,float& sb){
    float p=std::clamp(pct,0.f,100.f)*.01f*stabWeight(z[1]);
    if(p<=0){cb=1;sb=0;return;}
    float a=-p*rollOf(x,z);cb=std::cos(a);sb=std::sin(a);}
}
