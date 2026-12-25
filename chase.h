#include <unordered_map>
#include <algorithm>
#include <vector>
#pragma once
#include "race_feed.h"
#include "rig.h"
#include "follow_form.h"
#include "follow_fix61c.h"
#include "stable_target.h"
#include "manual_form.h"
#include "altitude.h"
#include "switch_plan.h"
#include "tele_filter.h"
namespace chase {
static race::Segment line[8192];
static race::Frame frame;
static unsigned revision=~0u;
static void buildPath();
static void reset();
static void clearRaceOrder();
static void stableStep();
static void sample(){
    if(!H->readRace(&frame,line,revision,8192)){frame.count=0;return;}
    {static unsigned long long learned;
     if(frame.stamp!=learned){learned=frame.stamp;
        for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];
            if(std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.z)&&fabsf(r.x)<20000&&fabsf(r.z)<20000)ground::learn(r.x,r.y,r.z);}}}
    stableStep();
    static int last=-1;
    if(revision!=frame.revision||last!=frame.count){
        if(revision!=frame.revision){reset();clearRaceOrder();buildPath();ground::seen.clear();zbuf::forget();fx::note("new track: learned ground cleared\n");}
        revision=frame.revision;last=frame.count;
        auto& r=frame.riders[0];
        fx::note("race feed n=%d segments=%d id=%d xyz=%.2f %.2f %.2f yaw=%.2f progress=%.5f\n",last,frame.segments,r.id,r.x,r.y,r.z,r.yaw,r.progress);
        for(int i=0;i<std::min(frame.segments,5);i++){
            auto& g=line[i];
            fx::note("line %d len=%.3f rad=%.3f angle=%.3f x=%.3f z=%.3f h=%.3f\n",i,g.length,g.radius,g.angle,g.x,g.z,g.height);
        }
    }
}
struct V {
    float x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float f)const{return {x*f,y*f,z*f};}
    float len()const{return sqrtf(x*x+y*y+z*z);}
    V cap(float limit)const{return *this*(limit/std::max(limit,len()));}
    V flat()const{return {x,0,z};}
    V unit()const{return *this*(1/std::max(.001f,len()));}
};
static V rawPoint(const race::Rider& r){return {r.x,r.y+1.f,r.z};}   // the bike as the game draws it: collision, braking distance, who is near whom
// The stable tracking target (stable_target.h): the raw point while the rider rides, a virtual point in a crash. Follow, Watch and manual
// Target Lock aim at this one. One state per rider id, advanced once per telemetry step by stableStep() (called from sample()).
static std::unordered_map<int,stable::S> stab;static stable::Cfg stabCfg;static unsigned long long stabStamp;
static V point(const race::Rider& r){
    V raw=rawPoint(r);auto it=stab.find(r.id);
    if(it==stab.end()||it->second.ph==stable::Phase::Riding)return raw;
    const auto& s=it->second;
    if(s.ph==stable::Phase::Recovery){const float u=std::clamp(s.rec/stabCfg.recover,0.f,1.f),k=u*u*(3.f-2.f*u);return {raw.x+s.off[0]*(1-k),raw.y+s.off[1]*(1-k),raw.z+s.off[2]*(1-k)};}
    return {s.p[0],s.p[1],s.p[2]};
}
static void stableStep(){
    // stable tracking target: one step per telemetry stamp (stamp = ms); a gap over 0.5 s or a rider that left = start clean
    if(frame.stamp!=stabStamp){
        const float dt=stabStamp?float(frame.stamp-stabStamp)*.001f:0.f;const bool fresh=!(dt>0&&dt<=.5f);stabStamp=frame.stamp;
        for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];auto& st=stab[r.id];
            if(fresh)stable::reset(st);
            const V raw=rawPoint(r);const float rp[3]={raw.x,raw.y,raw.z};float o[3];
            const auto before=st.ph;const auto after=stable::step(st,stabCfg,rp,r.crashed!=0,fresh?.016f:dt,o);
            if(before!=after&&(after==stable::Phase::CrashDetected||after==stable::Phase::Settled||after==stable::Phase::Recovery||(before==stable::Phase::Recovery&&after==stable::Phase::Riding)))
                fx::note("stable target %d: phase %d -> %d\n",r.id,int(before),int(after));}
        if(stab.size()>frame.count+16){for(auto it=stab.begin();it!=stab.end();){bool in=false;for(int i=0;i<frame.count;i++)if(frame.riders[i].id==it->first)in=true;it=in?std::next(it):stab.erase(it);}}
    }
}
static V dir(float a){return {sinf(a),0,cosf(a)};}
static float wrap(float a){return atan2f(sinf(a),cosf(a));}
static bool valid(const race::Rider& r){
    using namespace ground;
    if(!(fabsf(r.x)<20000&&fabsf(r.z)<20000&&fabsf(r.y)<10000))return false;
    if(heights.empty())return true;   // no ground found (some maps): accept any sane position
    return r.x>=ox-50&&r.z>=oz-50&&r.x<=ox+width+50&&r.z<=oz+depth+50;
}
// Arc length lookup. MXB headings are clockwise from +Z, radii signed.
static std::vector<float> distances;
static float total;
static bool closed;
static V at(float s){
    s=closed?s-total*floorf(s/total):std::clamp(s,0.f,total);
    int i=std::max(0,int(std::upper_bound(distances.begin(),distances.end(),s)-distances.begin())-1);
    auto& a=line[i];float h=a.angle*.017453293f,d=s-distances[i];
    float half=a.type&&fabsf(a.radius)>.01f?.5f*d/a.radius:0;
    return V{a.x,0,a.z}+dir(h+half)*(fabsf(half)<.00001f?d:d*sinf(half)/half);
}
static void buildPath(){
    distances.clear();total=0;closed=false;
    for(int i=0;i<frame.segments;i++){
        auto& a=line[i];
        if(!(a.length>0&&a.length<10000&&fabsf(a.x)<100000&&fabsf(a.z)<100000&&
             fabsf(a.angle)<10000&&std::isfinite(a.radius))){total=0;return;}
        distances.push_back(total);total+=a.length;
    }
    if(total>10)closed=(at(0)-at(total)).len()<4;
}
// Track surface height near (x,z) from the centerline (segment start heights,
// linearly blended). Returns false further than 'reach' metres from the line.
static bool lineHeight(float x,float z,float reach,float& y){
    if(total<=10)return false;
    float best=reach*reach;bool hit=false;
    for(float s=0;s<total;s+=2.f){
        V p=at(s);float dx=p.x-x,dz=p.z-z,d=dx*dx+dz*dz;
        if(d<best){
            best=d;hit=true;
            int i=std::max(0,int(std::upper_bound(distances.begin(),distances.end(),s)-distances.begin())-1);
            int j=(i+1)%frame.segments;float f=line[i].length>0?(s-distances[i])/line[i].length:0;
            y=line[i].height+(line[j].height-line[i].height)*std::clamp(f,0.f,1.f);
        }
    }
    return hit;
}
static V course(const race::Rider& r,V fallback,float gap){
    if(!(total>10&&r.progress>=0&&r.progress<=1))return fallback;
    float s=r.progress*total;
    V pos=point(r).flat();
    float error=(at(s)-pos).len();
    // In the paddock or after a reset, do not steer towards an unrelated lane.
    if(error>16)return fallback;
    V tangent=(at(s+3)-at(s-gap)).unit();
    if(tangent.len()<.9f)return fallback;
    float align=tangent.x*fallback.x+tangent.z*fallback.z;
    float w=std::clamp((16-error)/9,0.f,1.f)*std::clamp(align+.3f,0.f,1.f);
    return (fallback*(1-.78f*w)+tangent*(.78f*w)).unit();
}
// Anticipation from the centerline: what is coming in the next metres -
// signed turn (rad, + = right) and the highest rise of the track (m).
static float lineHead(float s){V t=at(s+1)-at(s-1);return atan2f(t.x,t.z);}
static float lineH(float s){
    s=closed?s-total*floorf(s/total):std::clamp(s,0.f,total);
    int i=std::max(0,int(std::upper_bound(distances.begin(),distances.end(),s)-distances.begin())-1);
    int j=(i+1)%frame.segments;float f=line[i].length>0?(s-distances[i])/line[i].length:0;
    return line[i].height+(line[j].height-line[i].height)*std::clamp(f,0.f,1.f);}
// Middle of the track (centerline, else the riders) and its half extent.
static bool center(float* c,float& ext){
    float mnx=1e9f,mxx=-1e9f,mnz=1e9f,mxz=-1e9f,top=-1e9f;int n=0;
    if(total>10)for(int i=0;i<200;i++){float s=total*i/200.f;V q=at(s);float y=lineH(s);
        mnx=std::min(mnx,q.x);mxx=std::max(mxx,q.x);mnz=std::min(mnz,q.z);mxz=std::max(mxz,q.z);if(std::isfinite(y))top=std::max(top,y);n++;}
    else for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];
        mnx=std::min(mnx,r.x);mxx=std::max(mxx,r.x);mnz=std::min(mnz,r.z);mxz=std::max(mxz,r.z);top=std::max(top,r.y);n++;}
    if(!n)return false;
    c[0]=(mnx+mxx)/2;c[2]=(mnz+mxz)/2;c[1]=top>-1e8f?top:0;ext=std::max(mxx-mnx,mxz-mnz)/2;return true;
}
struct Ahead{float turn,apex,rise,bend,ramp,turn14;bool ok;};
static Ahead lookAhead(const race::Rider& r,float reach,V fwd,float rampReach){
    Ahead a{0,0,0,0,0,0,false};
    if(!(total>10&&r.progress>=0&&r.progress<=1))return a;
    float s=r.progress*total;V pos=point(r).flat();if((at(s)-pos).len()>16)return a;
    // The rider may ride the track against the centerline's direction: walk the
    // line the way HE is going, and measure sides in his own frame.
    V tl=(at(s+2)-at(s-2)).unit();float S=(fwd.len()>.5f&&tl.x*fwd.x+tl.z*fwd.z<0)?-1.f:1.f;
    V f=fwd.len()>.5f?fwd:tl*S,rr{f.z,0,-f.x};
    float y0=lineH(s),best=0;V prevT=f;
    for(float d=3;d<=reach;d+=3){
        V t=(at(s+S*(d+1))-at(s+S*(d-1))).unit();
        float tr=atan2f(t.x*rr.x+t.z*rr.z,t.x*f.x+t.z*f.z);     // + = towards rr
        if(fabsf(tr)>fabsf(a.turn))a.turn=tr;
        float k=fabsf(atan2f(t.x*prevT.z-t.z*prevT.x,t.x*prevT.x+t.z*prevT.z));prevT=t;
        if(k>best){best=k;a.apex=d;}
        a.rise=std::max(a.rise,lineH(s+S*d)-y0-.08f*d);
    }
    {float L=reach;V q=at(s+S*L)-at(s);a.bend=(q.x*rr.x+q.z*rr.z)/L;}
    // Direction change of the track from here to 14 m ahead (+ = to the rider's right).
    {V t0=(at(s-S*5)-at(s-S*7)).unit(),t=(at(s+S*23)-at(s+S*21)).unit();a.turn14=atan2f(t.x*t0.z-t.z*t0.x,t.x*t0.x+t.z*t0.z);}   // >0: bends towards rr (rider's right)
    for(float d=2;d<=rampReach;d+=1){float sl=(lineH(s+S*(d+2))-lineH(s+S*d))/2;a.ramp=std::max(a.ramp,sl);}
    a.ok=true;return a;
}
static float antTurn,antApex=30,antBend,rampAhead,jumpPrep,orbitA,antTurn14;   // smoothed upcoming turn (+right) and distance to its apex
static int mode,id;
static bool heldA,heldY,heldX,heldB;
// Follower options: centerline alignment and a user offset relative to the rider
// (side +right, height, distance factor). Kept across lock/release.
static bool useLine=true;
static float offSide,offUp,offFar=1;
static swp::S swS;static float swPrevT;   // alpha.5e: smooth physical rider switching (switch_plan.h)
static mform::S man;static alt::S altS;static bool manBoost;   // alpha.5e: independent manual repositioning (manual_form.h), altitude control (altitude.h); manBoost: L3 (drone.h)
static float manRadius=5,manLag,manFfX,manFfZ,manFfY,altRef;static bool manActive,manFfValid;static V manFfPrev;   // radius and lag of the previous frame (the controller runs before they are known), feed-forward velocity of the goal
static mform::Cfg manCfg(){mform::Cfg c;c.orbitSpeed=tune::g("man_orbit")*.0174533f;c.orbitAcc=tune::g("man_orbit_acc")*.0174533f;c.distSpeed=tune::g("man_dist");c.upSpeed=tune::g("man_up");c.boost=tune::g("man_boost");return c;}
struct Laps{int n;float last;bool seen;};
static std::unordered_map<int,Laps> laps;
static void clearRaceOrder(){laps.clear();}
static float raceDist(const race::Rider& r){auto it=laps.find(r.id);return (it==laps.end()?0:it->second.n)+r.progress;}
static bool resetForm;   // Reset Shot / Reset Follow Position: back to the configured formation (drone.h)
static bool autoStart;static float autoWait;static long seenSpec;   // autoStart: F6 starts in follow
static int pickId=-1;   // alpha.6: a rider picked in the Quick Menu: switches the followed rider (like a click in the game's list) or becomes the one A / Y take
static int aimId=-1,cycle,preferId=-1;   // preferId (alpha.5, Modern): the rider the pilot selected with the d-pad; A / Y take him instead of the one under the crosshair
static float switchT,dbgAir;static int dbgOk;static bool blocked,dbgCrash,dbgBrake,debug;static float orbitRate,dbgWant,dbgDist;   // rider under the crosshair; d-pad request (-1/+1)
static float idleT,orbitAng,idleSide,manualT,idleUp;
static bool idleHold,orbOn;   // alpha.6.1: a chosen standstill side (Consistent) - Reset Shot / R3 / B end it (the drone returns to the formation behind the rider)
static V prev,speed,aim;static float baseY,lookY;   // aim: smoothed target (network updates arrive in steps)
static float bearing,accel;static bool riderCrashed;   // the followed rider is crashed (drone.h: Top Down keeps its heading)
static double delayNow=.1;
static double missing;static float lastHead,yawRate,cut=1,clr,paceAvg,yawAvg;static V lastLp,vr;static bool haveLp;   // (were function statics: now resettable)
static float formFlipT;static float crashT,jumpAhead,tilt,yawSpeed,crashK,crashR;static V crashDir;   // seconds left of the fly-past after a sudden stop
static ULONGLONG stamp;
static bool springInit=true;   // camera spring starts from the drone's own view
// Everything the follower remembers about the previous rider / state (alpha.5c): a new lock, a rider switch, a new track must start clean.
static bool wasCrashed, freshTelemetry, freshLook;
static float pan,lastSw,panHeld;
static void resetFollowState(){
    // Target-local history. Preserve world pose and live velocity through a switch.
    wasCrashed=riderCrashed=false;crashDir={};
    switchT=swPrevT=lastSw=pan=panHeld=0;swS={};
    freshTelemetry=freshLook=true;
    idleHold=orbOn=false;idleSide=0;
    manActive=false;manLag=0;
    jumpPrep=0;orbitA=orbitRate=0;formFlipT=0;rampAhead=0;antTurn=antBend=antTurn14=0;antApex=30;jumpAhead=0;
    crashT=crashK=0;crashR=0;idleT=manualT=idleUp=0;man.angV=man.radV=man.upV=0;alt::reset(altS);manFfX=manFfY=manFfZ=0;manFfValid=false;manFfPrev={};lastHead=yawRate=0;cut=1;clr=0;paceAvg=yawAvg=0;haveLp=false;vr={};missing=0;blocked=false;
}
static void reset(){
    springInit=true;man={};offFar=1;offUp=offSide=0;
    cycle=0;preferId=pickId=aimId=-1;resetForm=false;
    mode=0;heldA=heldY=true;speed={};stamp=0;accel=0;resetFollowState();stab.clear();stabStamp=0;
}
static int pick(const float* camera,const float* proj){
    float best=.24f;int result=-1;
    for(int i=0;i<frame.count;i++){
        auto& r=frame.riders[i];if(!valid(r))continue;
        V p=point(r);
        auto axis=[&](int k){return p.x*camera[k]+p.y*camera[4+k]+p.z*camera[8+k]+camera[12+k];};
        float depth=axis(2);if(depth<.4f)continue;
        float x=axis(0)*proj[0]/depth+proj[8],y=axis(1)*proj[5]/depth+proj[9];
        float score=hypotf(x*proj[5]/proj[0],y);
        if(score<best){best=score;result=i;}
    }
    return result;
}
static bool update(bool a,bool y,bool x,bool b,float side,float closer,float climb,float dt,const float* camera,const float* proj,
                   float* eye,float* velocity,float heading,float camYaw,float& lookYaw,float& lookPitch,float& bank){   // heading: the body yaw; camYaw / lookPitch in: the drone's own view when the follower takes over; lookYaw / lookPitch out: where the camera looks (1.4: the body no longer has to point there)
    bool lock=a&&!heldA,follow=y&&!heldY,line=x&&!heldX,zero=b&&!heldB;heldA=a;heldY=y;heldX=x;heldB=b;
    if(mode==2){
        if(line){useLine=!useLine;fx::note("chase centerline=%d\n",int(useLine));}
        const bool indep=tune::g("man_indep")>.5f;
        if(zero||resetForm){offSide=offUp=0;offFar=1;manualT=0;idleUp=0;idleHold=false;orbOn=false;man=mform::S{};fx::note("chase offset reset%s\n",resetForm?" (Reset Shot)":"");}   // (the manual orbit of a standing rider ends too; the follower flies back to the formation, nothing jumps)
        idleSide=side;
        if(indep){   // alpha.5e: the stick is a velocity command of its own (orbit angle, distance, height), fed forward into the follower - see manual_form.h
            mform::In mi;mi.side=idleT<=1.5f?side:0.f;mi.closer=closer;mi.climb=climb;mi.boost=manBoost;mi.radius=manRadius;mi.lag=manLag;mi.follMax=tune::g("maxspeed");mi.dt=dt;
            const mform::Out mo=mform::step(man,manCfg(),mi);
            offUp=std::clamp(offUp+mo.upVel*dt,-1.8f,18.f);
            {const float want=offFar*expf(mo.radVel/std::max(manRadius,2.f)*dt);offFar=std::clamp(want,.45f,6.f);if(offFar!=want)man.radV=0;}
            manActive=fabsf(mo.angVel)>1e-4f||fabsf(mo.radVel)>1e-4f||fabsf(mo.upVel)>1e-4f;
            manFfY=mo.upVel;
            if(man.ang>3.f)man.ang=3.f;else if(man.ang<-3.f)man.ang=-3.f;
        }else{
            if(idleT<=1.5f)offSide=std::clamp(offSide+side*7.f*dt,-18.f,18.f);   // idle: the stick orbits instead
            offUp=std::clamp(offUp+climb*5.f*dt,-1.8f,18.f);
            offFar=std::clamp(offFar*expf(-closer*.9f*dt),.45f,6.f);
            manActive=false;manFfX=manFfZ=manFfY=0;man.ang=0;
        }
    }
    resetForm=false;   // (consumed above)
    if(!mode){int i=pick(camera,proj);aimId=i<0?-1:frame.riders[i].id;}
    // Race distance = laps + lap progress (the feed only gives the lap fraction):
    // count a lap when a rider's progress wraps from the end to the start.
    for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];auto& L=laps[r.id];
        if(L.seen&&L.last>.8f&&r.progress<.2f)L.n++;else if(L.seen&&L.last<.2f&&r.progress>.8f)L.n--;
        L.last=r.progress;L.seen=true;}
    // Not locked yet (e.g. started from the pit, nobody to aim at): the d-pad picks
    // straight from the running order - right = the leader, left = the last rider.
    if(!mode&&cycle){
        std::vector<int> order;for(int i=0;i<frame.count;i++)if(valid(frame.riders[i]))order.push_back(i);
        std::sort(order.begin(),order.end(),[](int a,int b){return raceDist(frame.riders[a])>raceDist(frame.riders[b]);});
        if(!order.empty()){man={};offFar=1;offUp=offSide=0;auto& r=frame.riders[cycle>0?order.front():order.back()];
            resetFollowState();id=r.id;prev=point(r);stamp=frame.stamp;speed={};accel=0;bearing=heading;mode=2;aim=prev;baseY=lookY=aim.y;switchT=30.f;
            fx::note("chase picked from the order id=%d\n",id);}
        cycle=0;
    }
    if(mode&&cycle){
        // Next/previous rider in race order (by lap progress).
        std::vector<int> order;for(int i=0;i<frame.count;i++)if(valid(frame.riders[i]))order.push_back(i);
        std::sort(order.begin(),order.end(),[](int a,int b){return raceDist(frame.riders[a])>raceDist(frame.riders[b]);});
        int at=-1;for(int k=0;k<(int)order.size();k++)if(frame.riders[order[k]].id==id)at=k;
        if(order.size()>1){
            int n=(int)order.size(),k=at<0?0:((at-cycle)%n+n)%n;auto& r=frame.riders[order[k]];   // left = the rider behind, right = ahead
            resetFollowState();id=r.id;prev=point(r);aim=prev;lookY=aim.y;speed={};accel=0;
            // Transition: fly over the track to him (no teleport), braked - see switchT.
            switchT=30.f;
            fx::note("chase switched id=%d\n",id);
        }
        cycle=0;
    }
    cycle=0;
    {   // The game's spectate selection (click in its standings / MXB-MRP3) and the F6 start in follow.
        const bool spec=H->abi>=6&&H->spectate;
        long sp=spec?H->spectate->stamp:0;bool clicked=spec&&sp!=seenSpec;seenSpec=sp;
        int want=-1;
        if(pickId>=0){if(mode)want=pickId;else preferId=pickId;pickId=-1;}
        if(clicked&&mode&&H->spectate->num>=0)want=H->spectate->num;
        if(!mode&&autoStart){
            autoWait+=dt;
            if(autoWait>2.f)autoStart=false;   // nobody to follow: free flight as before
            else if(frame.count>0){
                autoStart=false;
                if(spec&&H->spectate->num>=0)want=H->spectate->num;    // the one the game spectates
                if(want<0||[&]{for(int i=0;i<frame.count;i++)if(frame.riders[i].id==want&&valid(frame.riders[i]))return false;return true;}()){
                    float best=1e9f;want=-1;   // else the one nearest to the drone (= the player's own bike)
                    for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];if(!valid(r))continue;
                        V d=point(r)-V{eye[0],eye[1],eye[2]};float l=d.len();if(l<best){best=l;want=r.id;}}}
            }
        }
        if(want>=0)for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];if(r.id!=want||!valid(r))continue;
            bool starting=!mode;
            if(starting){offFar=1;offUp=offSide=0;}   // alpha.6.1: F6 / a new start begins behind the rider with the preset (nothing left over from an earlier flight)
            resetFollowState();id=r.id;prev=point(r);aim=prev;lookY=aim.y;speed={};accel=0;switchT=30.f;
            if(starting){stamp=frame.stamp;bearing=heading;mode=2;baseY=aim.y;}
            fx::note("chase %s id=%d\n",starting?"auto-follow":"selected in the game's list",id);break;}
    }
    if(lock&&mode){mode=0;springInit=true;fx::note("chase released\n");return false;}
    // Free flight: A follows the rider under the crosshair, Y only watches him (aims,
    // the drone stays put). Locked: A lets go, Y switches between follow and watch.
    if(!mode&&(lock||follow)){
        int i=-1;if(preferId>=0)for(int k=0;k<frame.count;k++)if(frame.riders[k].id==preferId&&valid(frame.riders[k])){i=k;break;}
        if(i<0)i=pick(camera,proj);if(i<0){fx::note("chase no target\n");return false;}
        resetFollowState();man={};auto& r=frame.riders[i];id=r.id;prev=point(r);stamp=frame.stamp;
        speed={};accel=0;bearing=heading;mode=lock?2:1;aim=point(r);baseY=lookY=aim.y;
        // The distance the pilot chose is the new base: following keeps it (also in
        // corners, before jumps and while he stands) until B resets it.
        {const V d=V{eye[0],eye[1],eye[2]}-aim;
         form::lockBase(tune::g("follow_style")>.5f,hypotf(d.x,d.z),d.y,tune::g("dist"),tune::g("height"),offFar,offUp,offSide);}   // alpha.6.1: Consistent starts from the preset, not from where the drone happens to be
        fx::note("chase locked id=%d mode=%d progress=%.4f length=%.1f base x%.2f up %.1f\n",id,mode,r.progress,total,offFar,offUp);
        lock=follow=false;
    }
    if(!mode){springInit=true;return false;}
    if(follow){mode=mode==1?2:1;
        if(mode==2){const V d=V{eye[0],eye[1],eye[2]}-aim;   // watch -> follow (Dynamic: from where it is now; Consistent: the preset)
            form::lockBase(tune::g("follow_style")>.5f,hypotf(d.x,d.z),d.y,tune::g("dist"),tune::g("height"),offFar,offUp,offSide);}
        fx::note("chase mode=%d base x%.2f\n",mode,offFar);}
    const race::Rider* rider=nullptr;
    for(int i=0;i<frame.count;i++)if(frame.riders[i].id==id&&valid(frame.riders[i]))rider=&frame.riders[i];
    V pos{eye[0],eye[1],eye[2]},v{velocity[0],velocity[1],velocity[2]};
    // Short dropouts (packet loss, a rider respawning or warping) must not end the
    // chase: coast for up to 4 s, but release to Free after 0.5 s on an empty track. A warp
    // just resets the speed estimate instead of dropping the lock.
        if(!rider){
        missing+=dt;
        if(missing>(frame.count==0?.5f:4.f)){mode=0;springInit=true;missing=0;std::fill_n(velocity,3,0.f);fx::note("chase lost\n");return false;}
        speed=speed*expf(-1.5f*dt);
        prev=prev+speed*dt;
    }else missing=0;
    V p=rider?point(*rider):prev;
    if(rider&&(p-prev).len()>15){speed={};accel=0;prev=p;stamp=frame.stamp;fx::note("chase: rider warped\n");}
    if(rider&&frame.stamp>=stamp+12){
        float t=(frame.stamp-stamp)*.001f;
        V instant=((p-prev)*(1/t)).cap(65);
        float before=speed.flat().len();
        speed=speed+(instant-speed)*(1-expf(-2.5f*t));
        accel+=(std::clamp((speed.flat().len()-before)/t,-12.f,12.f)-accel)*(1-expf(-5*t));
        stamp=frame.stamp;prev=p;
    }
    // Positions arrive in steps (network / plugin callback rate) and with uneven
    // timing. Keep a short history stamped with a precise local clock and play it
    // back 100 ms late, interpolated, like the game does for remote riders; then
    // extrapolate the delay away with the filtered speed.
    {
        static tele::Buf TB;static const tele::Cfg TC;static V lastP;static bool haveP=false;static int lastId=-1;
        LARGE_INTEGER q,f;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&f);
        double now=double(q.QuadPart)/double(f.QuadPart);
        static double lastNow=-1e9;
        if(freshTelemetry||lastId!=id||now-lastNow>.5){freshTelemetry=false;TB.reset();haveP=false;lastId=id;}   // new rider, or released and locked again (the buffer must not hold the old place)
        lastNow=now;
        // alpha.5e: tele_filter.h (arrival-time jitter buffer, bounded extrapolation, catch-up limit). A new sample = the position changed.
        if(!haveP||(lastP-p).len()>1e-4f){TB.push(TC,now,{p.x,p.y,p.z});lastP=p;haveP=true;}
        delayNow=TB.delay;const double delay=delayNow;
        const tele::V3 sv=TB.sample(TC,now,dt);V at{sv.x,sv.y,sv.z};
        V target=at+speed*float(delay+.1);   // +0.1 s: the smoothing below lags by about that
        if((target-aim).len()>6)aim=target;
        else aim=aim+(target-aim)*(1-expf(-10.f*dt));   // only removes residual steps
    }
    p=aim;
    float pace=speed.flat().len();
    const form::Style fstyle=tune::g("follow_style")>.5f?form::Style::Dynamic:form::Style::Consistent;   // alpha.5c: see follow_form.h
    float gap=form::gap(fstyle,useLine,pace,tune::g("dist"),mode==2?offFar:1.f);
    // Heights: the drone flies over the smoothed terrain, not the rider's jumps;
    // the view follows the rider's height only slowly.
    // Surface under the rider (learned / centerline), else the rider's own height.
    float riderGround=ground::floorAt(p.x,p.z);
    if(riderGround<-1e8f||riderGround>p.y)riderGround=p.y-1;
    float air=pace>4.f?std::max(0.f,p.y-1-riderGround-.6f):0.f;   // how far the rider is airborne
    const alt::Mode altMode=alt::Mode(std::clamp(int(tune::g("alt_ctrl")+.5f),0,2));
    const float airAlt=pace>4.f?std::max(0.f,p.y-1-riderGround-alt::airMargin(altMode)):0.f;   // (for the height rule only: Stable / Terrain Follow ignore the hops of whoops)
    const float groundRef=alt::reference(altS,altMode,riderGround,dt);altRef=groundRef;   // alpha.5e: Stable / Terrain Follow / Dynamic (altitude.h)
    lookY+=(p.y-lookY)*(1-expf(-(air>0||p.y>lookY+.5f?25.f:8.f)*dt));   // jumps: keep him in frame vertically
    if(mode==2){
        V base=pace>1.5f?speed.flat().unit():dir(bearing);
        V path=useLine&&rider?course(*rider,base,gap):base;
        // Like a real FPV pilot (MXGP reference): the drone keeps its momentum into a
        // corner instead of copying the rider's line. Its bearing turns later and
        // slower than the rider, so in a corner it swings wide to the OUTSIDE and
        // sees the rider from the side, yawing to keep him in frame; out of the
        // corner it falls back in behind him.
        float riderHead=atan2f(path.x,path.z);
                float dh=wrap(riderHead-lastHead);lastHead=riderHead;
        if(dt>0&&fabsf(dh)<1.f)yawRate+=(dh/dt-yawRate)*(1-expf(-3*dt));
        // The position frame follows his real direction of travel almost at once. A lagging
        // frame put "behind him" on the INSIDE of the corner (behind along the old
        // direction = towards the inside of the turn) and cancelled the outside orbit.
        bearing+=std::clamp(wrap(riderHead-bearing)*(1-expf(-10.f*dt)),-5.f*dt,5.f*dt);
        V back=dir(bearing);
        V right{back.z,0,-back.x};
        // dF/db points to the inside of the turn for a positive yaw rate: go the other way.
        V inside{cosf(riderHead),0,-sinf(riderHead)};
                // Anticipation (centerline): before a corner the pilot already drifts to the
        // OUTSIDE of it, so through the apex he sees the rider from the side
        // instead of chasing him round; before a jump he hangs back and climbs.
        float pre=0;
        Ahead A{};
        if(useLine&&rider)A=lookAhead(*rider,16.f*std::max(tune::g("anticip"),.3f),speed.flat().len()>1?speed.flat().unit():V{},std::clamp(pace*(tune::g("jumpreact")+.4f),14.f,24.f));
        if(A.ok){antTurn14+=(A.turn14-antTurn14)*(1-expf(-6.f*dt));antBend+=(A.bend-antBend)*(1-expf(-4.f*dt));rampAhead=A.ramp;antTurn+=(A.turn-antTurn)*(1-expf(-2.5f*dt));antApex+=(A.apex-antApex)*(1-expf(-2.5f*dt));
                if(A.rise>1.2f)jumpAhead=std::max(jumpAhead,std::clamp((A.rise-1.2f)*.5f,0.f,1.f));}
        else{antTurn*=expf(-2*dt);antBend*=expf(-2*dt);rampAhead=0;
            // Disabled or invalid centerline: take the corner from the
            // rider's own turning (his path over the next ~0.65 s), on the ground only.
            float t=air>0?0.f:std::clamp(yawRate*.65f,-1.2f,1.2f);   // his path over the next ~0.65 s
            antTurn14+=(t-antTurn14)*(1-expf(-5.f*dt));}
        // Outside of the coming curve = against the side the centerline bends to.
        pre=std::clamp(fabsf(antBend)/.25f,0.f,1.f);
        V outside=right*(antBend>0?-1.f:1.f);
        float farK=mode==2?offFar:1.f;   // (the jump preparation, the opened distance and the orbit: follow_form.h, after the crash block)
        // Fly-by orbit (FPV slingshot): the position is an ANGLE around the rider,
        // 0 = straight behind, -90 deg = left of him, +90 = right. Right-hander:
        // swing out left and up to level / slightly ahead of him; left-hander:
        // the right side. Before a jump: +-55 deg to the side and higher. The
        // camera always looks at the bike, so the drone yaws 90+ deg about its
        // own axis by itself. Orbit angle smoothed with 0.35 s.
        // Default: straight behind. Deadzone: track turning < 22 deg over the next
        // 14 m keeps the orbit at 0; real corners scale it up to 65 deg outside.
        // Progressive curve: only marked corners get the full fly-by.
        // track turn (deg): 10 -> 0, 20 -> .15, 30 -> .35, 40 -> .65, 50 -> .9, 60+ -> 1
        // Airborne (whip, scrub): the orbit is frozen - only the track decides it,
        // never the bike's rotation in the air.
        dbgAir=air;dbgOk=A.ok?1:0;
        // Calm, predictable orbit: in 0.75 s / out 0.95 s, at most 55 deg/s and
        // 110 deg/s^2 - no sudden change of perspective.
        // Crash camera: while the game reports him crashed, the orbit freezes, the
        // drone rises slowly to ~2.5 m and backs off to ~6 m on the side it is on,
        // keeping him and the crash site in frame; after he is back up it blends
        // into the normal follower within 1.5 s.
        bool crashed=rider&&rider->crashed!=0;riderCrashed=crashed;
        {if(crashed&&!wasCrashed){V d=pos-p;d.y=0;crashDir=d.len()>.5f?d.unit():back*-1.f;crashR=fix61c::crashStartRadius(d.len());
            fx::note("chase: rider crashed - crash camera\n");}
         if(!crashed&&wasCrashed)fx::note("chase: rider up again - back to the follower\n");wasCrashed=crashed;}
        float g2=gap,radius=gap,formClimb=0;   // (from form::step below)
        if(crashed){crashK+=(1-crashK)*(1-expf(-1.2f*dt));crashR+=(std::max(6.f,gap)-crashR)*(1-expf(-.8f*dt));}
        else crashK=std::max(0.f,crashK-dt/1.5f);
        {form::Form F;F.orbitA=orbitA;F.orbitRate=orbitRate;F.jumpPrep=jumpPrep;F.flipT=formFlipT;
         form::In fi;fi.style=fstyle;fi.useLine=useLine;fi.gap=gap;fi.dist=tune::g("dist");fi.farK=farK;fi.rampAhead=rampAhead;fi.air=air;fi.crashed=crashed;
         fi.antTurn14=antTurn14;fi.swing=tune::g("swing")*.01f;fi.maxOrbitDeg=tune::g("orbit");fi.jumpclimb=tune::g("jumpclimb");fi.dt=dt;
         const form::Out fo=form::step(F,fi);
         orbitA=F.orbitA;orbitRate=F.orbitRate;jumpPrep=F.jumpPrep;formFlipT=F.flipT;dbgWant=fo.want;g2=fo.g2;radius=fo.radius;formClimb=fo.climb;}
        const float manA=tune::g("man_indep")>.5f?man.ang:0.f;   // the pilot's own orbit angle on top of the automatic one
        V goal=p+(back*(-cosf(orbitA+manA))+right*sinf(orbitA+manA))*radius+right*offSide;
        manRadius=radius;
        // The real position angle (lagging bearing + orbit) never more than 75 deg
        // off the line straight behind his direction of travel.
        {V fw=dir(riderHead),rs{fw.z,0,-fw.x};V rel=goal-p;rel.y=0;float L=rel.len();
         if(L>1e-3f){float a=atan2f(rel.x*rs.x+rel.z*rs.z,-(rel.x*fw.x+rel.z*fw.z));
            const float lim=std::min(1.309f+fabsf(manA),3.1f);if(fabsf(a)>lim){a=a>0?lim:-lim;goal=p+(fw*(-cosf(a))+rs*sinf(a))*L;}}}
        // Free line of sight first: if a drawn obstacle (catch fence, wall) stands
        // between the rider and the wanted spot, stay on his side of it - shorten
        // the distance instead of flying behind the fence.
        {V rel=goal-p;rel.y=0;float L=rel.len();
         if(L>3.3f){V n=rel*(1/L);float freeL=L;
            if(fix61c::wallTestAllowed(speed.y,air))   // (alpha.6.1c: a ramp, a jump face or a landing is not a wall)
            for(float s=1.5f;s<=L+1.f;s+=.5f){V q=p+n*s;if(zbuf::wall(q.x,q.z,p.y+.3f)){freeL=s-1.2f;break;}}
            float want=std::clamp(freeL/L,3.3f/L,1.f);
            static float hold;if(want<cut)hold=.6f;else hold=std::max(0.f,hold-dt);   // (1.1.7: no quick in-out: after a pull-in the distance stays 0.6 s)
            cut+=(want-cut)*(1-expf(-(want<cut?4.f:(hold>0?0.f:1.2f))*dt));blocked=cut<.97f;
            goal=p+n*(L*std::min(cut,1.f));}}
        // Standing rider. Dynamic (1.3.2): slowly orbit around him, pull out and up for a reveal. Consistent (alpha.6.1): nothing of the kind - the drone holds the
        // chosen position (behind him); only the stick flies round him, and the side chosen stays until he rides again.
        idleT=pace<1.5f?idleT+dt:0;
        const bool dynIdle=fstyle==form::Style::Dynamic;
        if(idleT<=0)idleHold=false;
        if(form::idleOrbit(dynIdle,idleT,fabsf(idleSide)>.1f,idleHold)){
            if(!orbOn)orbitAng=atan2f(pos.x-p.x,pos.z-p.z);orbOn=true;
            // Stick overrides the idle orbit: left/right flies round him, forward/back
            // changes the distance (offFar), LT/RT the height; Dynamic: auto-orbit resumes 3 s after.
            if(fabsf(idleSide)>.1f){orbitAng-=idleSide*1.3f*dt;manualT=3.f;idleHold=true;}   // (orbitAng is the compass bearing rider -> drone; it grows clockwise seen from above, which is to the LEFT of the picture: stick right = fly round to the right, so it must decrease)
            else if(dynIdle){
                // On its own: no flat circle - the pilot drifts round him, slowly pulls
                // out wide and up for a reveal, then sinks back in close and low.
                if(manualT>0)manualT-=dt;else orbitAng+=.35f*(.75f+.35f*sinf(idleT*.13f))*dt;}
            const float breathe=!dynIdle||manualT>0?1.f:1.15f+.45f*sinf(idleT*.21f);
            idleUp+=((!dynIdle||manualT>0?0.f:1.6f*(.5f-.5f*cosf(idleT*.16f)))-idleUp)*(1-expf(-1.5f*dt));
            goal=p+V{sinf(orbitAng),0,cosf(orbitAng)}*(dynIdle?std::max(4.5f*farK,gap)*breathe:gap);
        }else{orbOn=false;idleUp*=expf(-2.f*dt);}
        if(crashed)idleT=0;   // no idle orbit round a crashed rider
        if(crashK>0){V cg=p+crashDir*crashR;goal.x+=(cg.x-goal.x)*crashK;goal.z+=(cg.z-goal.z)*crashK;}
        // Height: terrain under the drone's own spot (so it drops into dips and
        // climbs hills with the track), plus clearance, plus part of a jump.
        float under=ground::floorAt(goal.x,goal.z);
        float surface=under>-1e8f?std::max(under,riderGround-1.5f):riderGround;   // valleys: follow down
        // Read the track ahead of the rider (where he will be in the next 1.4 s):
        // a jump face or a crest raises the drone in time, before he takes off.
        float ahead=-1e9f;
        for(int i=1;i<=7;i++){float tt=i*.2f;V q=p+V{speed.x,0,speed.z}*tt;
            float fl=ground::floorAt(q.x,q.z);if(fl>-1e8f)ahead=std::max(ahead,fl-.25f*i);}   // nearer counts more
        // A jump coming up: hang back a little and climb, so the whole flight
        // stays in frame instead of chasing him through the air.
        // Dynamic height over the ground under the rider: low (0.85 m) at top speed
        // on straights, up to ~2.1 m in a corner orbit; before a ramp climb by
        // "Climb before jumps" and in the air stay at least bike + 2.4 m.
        float corner=std::clamp(fabsf(orbitA)/std::max(.2f,tune::g("orbit")*.01745f),0.f,1.f);
        float hBase=alt::baseHeight(altMode,tune::g("height"),pace);
        float hWant=std::max(.5f,hBase+(2.1f-hBase)*corner+offUp+idleUp);
        float target=groundRef+hWant+formClimb;   // (Dynamic: climb before a jump; Consistent: 0)
        if(airAlt>0)target=alt::airTarget(altMode,target,p.y-1.f,tune::g("airh"));
        target+=(groundRef+2.5f-target)*crashK;
        baseY+=(target-baseY)*(1-expf(-alt::rate(altMode,target>baseY,baseY-target>1.5f)*dt));   // Dynamic: up quick, down soft - unless he drops away (landing, downhill); Stable / Terrain Follow: smoother (altitude.h)
        const float ffUp=switchT<=0?alt::ffVertical(altMode,altS):0.f;   // alpha.5e (Stable / Terrain Follow): the slope of the smoothed terrain goes into the vertical speed
        goal.y=baseY;
        // Clearance along the way: where the drone itself will be in the next
        // 0.9 s (jump faces, ramps) - climb before it gets there.
        for(int i=0;i<=6;i++){float tt=i*.15f;V q=pos+V{v.x,0,v.z}*tt;
            float fl=ground::floorAt(q.x,q.z);if(fl>-1e8f)goal.y=std::max(goal.y,fl+1.f+.4f*(i>0));}
        // Keep the rider visible over crests, but never climb far above him.
        for(int i=1;i<=10;i++){
            float u=i*.1f;V q=p+(goal-p)*u;
            float clearance=ground::floorAt(q.x,q.z)+.3f;
            if(clearance>-1e8f)goal.y=std::max(goal.y,std::min(p.y+1.5f,p.y+(clearance-p.y)/u));
        }
        // Terrain clearance raised goal.y above the wanted height: damp it, so a berm
        // or wall does not throw the drone up in one step.
        {float raise=goal.y-baseY;clr+=(raise-clr)*(1-expf(-(raise>clr?2.5f:1.5f)*dt));goal.y=baseY+std::min(raise,std::max(clr,0.f));}
        V lead={speed.x,0,speed.z};
        V ff{};
        if(manActive&&idleT<=1.5f&&crashK<.5f){float fx0,fz0;   // alpha.5e: the velocity of the goal the stick causes, fed forward (without it a low catch-up trails the goal by speed / catch-up metres)
            mform::feedForward(orbitA+manA,radius,man.angV,man.radV*(radius/std::max(manRadius,2.f)),back.x,back.z,right.x,right.z,fx0,fz0);
            const float k=1-crashK*2.f;ff={fx0*k,manFfY*k,fz0*k};}
        manFfX=ff.x;manFfZ=ff.z;
        {V gd=goal-pos;gd.y=0;manLag=gd.len();}
        V desired=(lead+(goal-pos)*tune::g("chase")+ff).cap(tune::g("maxspeed"));
        // Never fall far behind: beyond 1.5x the wanted gap the excess is closed
        // with extra speed (he pulls away out of a corner or after a restart).
        if(switchT<=0){V to=p-pos;to.y=0;float D=to.len(),over=D-std::max(gap*1.5f,7.f);
            if(over>0&&D>1e-3f)desired=(desired+to*(1/D)*std::min(over*1.5f,25.f)).cap(tune::g("maxspeed"));}
        // Sudden stop (crash): a real pilot can't stop in time - keep the drone's
        // own momentum, fly past and only then come back.
        // Surprise (slide, spin, crash, sudden stop): a human pilot cannot react
        // in time - the drone keeps its momentum, overshoots and swings past the
        // rider, and only after a reaction time works back to its position.
        {
         paceAvg+=(pace-paceAvg)*(1-expf(-1.5f*dt));
         float yr=fabsf(yawRate);yawAvg+=(yr-yawAvg)*(1-expf(-1.5f*dt));
         bool stop=paceAvg>8.f&&pace<.55f*paceAvg;          // lost speed suddenly
         bool spin=yr>1.8f&&yr>2.5f*yawAvg+.6f;             // turned far quicker than he was turning
         dbgCrash=stop||spin;
         if(false&&(stop||spin)&&crashT<=0&&v.flat().len()>6.f){   // surprise overshoot off for this test
             crashT=stop&&pace<2.5f?1.6f:.9f;
             fx::note("chase: surprise (%s) - overshoot\n",stop?"stop":"spin");}}
        if(crashT>0){crashT-=dt;
            // keep the own momentum (slowly bleeding off) and only slightly bend
            // towards the rider: the drone overshoots and swings round him
            V keep=V{v.x,std::max(v.y,0.f),v.z}*expf(-.8f*dt);
            desired=keep+(desired-keep)*.15f;}
        // No vertical lead from the rider (a jump must not throw the drone up), and
        // climbs / descents are limited like a real quad's.
        {const float vy=std::max(9.f,fabsf(manFfY)+3.f);desired.y=std::clamp(desired.y+ffUp,-vy,vy);}
        // Safety bubble around the target rider: never closer than ~2.8 m. Inside
        // it, the speed towards him is removed and the drone is pushed out (more
        // strongly the deeper it is); the rider's own motion is kept so it does
        // not fall behind.
        {V away=pos-aim;float dist=away.len();const float R=2.5f;
         if(dist<R+1.5f&&dist>1e-3f){V n=away*(1/dist);
            V rel=desired-speed;float in=-(rel.x*n.x+rel.y*n.y+rel.z*n.z);
            if(in>0)desired=desired+n*in*std::clamp((R+1.5f-dist)/1.5f,0.f,1.f);
            if(dist<R)desired=desired+n*(R-dist)*3.f;}}
        // Broadcast rule: never fly in front of the rider. If the drone gets level
        // with him (he braked, crashed), it must not pass across his line - it
        // swings out sideways in a wide arc and keeps the camera on him.
        if(pace>4.f&&fabsf(orbitA)<.4f){V fw=speed.flat().unit(),rs{fw.z,0,-fw.x};V rel=pos-p;
            float ahead=rel.x*fw.x+rel.z*fw.z,side=rel.x*rs.x+rel.z*rs.z;
            if(ahead>-1.5f){float s=side>=0?1.f:-1.f,k=std::clamp((ahead+1.5f)/2.f,0.f,1.f);
                float fwdRel=(desired.x-speed.x)*fw.x+(desired.z-speed.z)*fw.z;
                if(fwdRel>0)desired=desired-fw*fwdRel*k;
                desired=desired+rs*(s*k*6.f);}}
        // After a rider switch: approach speed proportional to the remaining
        // distance (brakes into place, never overshoots).
        // Rider switch: cruise over the track, high above it, with a speed that
        // shrinks with the remaining distance (smooth arrival, no slingshot);
        // ends once the drone is in place.
        if(switchT>0){const bool swNew=switchT>swPrevT+1.f;switchT-=dt;float D=(goal-pos).len();
            if(tune::g("sw_smooth")>.5f){   // alpha.5e: a planned approach: relative speed by distance band, braking curve, acceleration and jerk limits, vector command (switch_plan.h)
                const swp::V2 act{v.x-lead.x,v.z-lead.z};
                if(swNew||!swS.active)swp::begin(swS,act,v.y);   // (a new selection during a transition continues from the drone's own state)
                const V gd=goal-pos;
                const swp::V2 rc=swp::step(swS,swp::Cfg{},{gd.x,gd.z},tune::g("maxspeed"),act,dt);
                const float rx=desired.x-lead.x,rz=desired.z-lead.z;
                if(!(hypotf(rx,rz)<=swp::len(rc)&&rx*rc.x+rz*rc.z>=0)){desired.x=lead.x+rc.x;desired.z=lead.z+rc.z;}   // (the follower's own demand only where it is smaller AND points the same way)
                const float riseY=swp::riseStep(swS,D,std::min(p.y+2.f+D*.15f,p.y+12.f),pos.y,dt);
                if(riseY>0)desired.y=std::max(desired.y,riseY);
                desired.y=swp::vertical(swS,std::clamp(desired.y,-9.f,9.f),pos.y-goal.y,dt);
                if(fix61c::switchArrived(D,hypotf(gd.x,gd.z),gd.y,gap,swp::len(act))){switchT=0;swS.active=false;}   // (alpha.6.1c: in place horizontally = over; it lingered 12-25 s after the arrival)
            }else{   // the alpha.5c approach
                if(D>10.f)desired.y=std::max(desired.y,(std::min(p.y+2.f+D*.15f,p.y+12.f)-pos.y)*2.f);
                V rel=desired-lead;float lim=std::clamp(D*.9f,2.f,60.f);   // 35 m/s made a far switch take 10 s and more
                if(rel.len()>lim)desired=lead+rel*(lim/rel.len());
                if(D<2.f)switchT=0;}}
        else swS.active=false;
        swPrevT=switchT;
        // alpha.6.1: the follow log for measured fixes (Ctrl+D on, 20 lines a second, one comma separated line each; the header comes first). Everything that decides where
        // the drone is relative to the rider: his motion, the drone's state and demand, the formation, the rules that interfere.
        if(debug){static float lc;static bool hdr;lc+=dt;
            if(!hdr){hdr=true;fx::note("flwcsv,t,id,mode,rx,ry,rz,rvx,rvz,dx,dy,dz,dvx,dvy,dvz,horiz,behind,lat,gap,gx,gz,gdist,orbit,air,ramp,crash,crashK,wall,cut,switchT,dvx_cmd,dvz_cmd,baseY,ref,pace,paceAvg,offFar,offUp,offSide,idleT,dt\n");}
            if(lc>=.05f){lc=0;const V hv=speed.flat().len()>1.5f?speed.flat().unit():back*-1.f;const V rel=pos-p;
                fx::note("flwcsv,%.2f,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%.2f,%.2f,%d,%.2f,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.4f\n",
                    float(GetTickCount64()%1000000)*.001f,id,mode,p.x,p.y,p.z,speed.x,speed.z,pos.x,pos.y,pos.z,v.x,v.y,v.z,hypotf(rel.x,rel.z),-(rel.x*hv.x+rel.z*hv.z),rel.x*hv.z-rel.z*hv.x,gap,goal.x,goal.z,hypotf(goal.x-pos.x,goal.z-pos.z),
                    orbitA*57.3f,air,rampAhead,crashed?1:0,crashK,blocked?1:0,cut,switchT,desired.x,desired.z,baseY,groundRef,pace,paceAvg,offFar,offUp,offSide,idleT,dt);}}
        {dbgDist=(pos-p).len();static float lt;lt+=dt;if(debug&&lt>.25f){lt=0;
            fx::note("flw orbit=%+.0f want=%+.0f rate=%+.0f dist=%.1f curv=%+.0f air=%.1f crash=%d wall=%d brake=%d\n",orbitA*57.3f,dbgWant*57.3f,orbitRate*57.3f,dbgDist,antTurn14*57.3f,air,dbgCrash?1:0,blocked?1:0,dbgBrake?1:0);}}
        // alpha.5e: the acceleration of the goal the stick causes goes straight into the force (see manual_form.h: with it the manual part is tracked exactly)
        V ffAcc{};
        if(manActive&&manFfValid&&dt>1e-4f){ffAcc=V{(ff.x-manFfPrev.x)/dt,(ff.y-manFfPrev.y)/dt,(ff.z-manFfPrev.z)/dt};const float al=ffAcc.len();if(al>40.f)ffAcc=ffAcc*(40.f/al);}
        manFfPrev=ff;manFfValid=manActive&&(ff.x!=0||ff.y!=0||ff.z!=0||fabsf(man.angV)+fabsf(man.radV)+fabsf(man.upV)>0);
        V force=((desired-v)*tune::g("accel")).cap(tune::g("accel")*5.7f)+ffAcc;
        v=v+force*dt;
        // Collision safety (hard rules on the drone's real speed and position, after
        // all steering): measured against the bike as the game draws it right now.
        //  - braking distance: never close in on him faster than the drone can stop
        //    before a 3.3 m bubble (10 m/s^2) - he brakes for a jump face or crashes,
        //    the drone stops short instead of flying into / past him;
        //  - nobody is ever closer than 3.0 m (target) / 2.2 m (other riders).
        {V lp=rider?rawPoint(*rider):p;
         if(haveLp&&dt>0&&(lp-lastLp).len()<3.f){V raw=(lp-lastLp)*(1/dt);vr=vr+(raw-vr)*(1-expf(-dt/.1f));}else vr=speed;
         lastLp=lp;haveLp=true;
         V rel=lp-pos;float d=rel.len();
         if(d>1e-3f){V n=rel*(1/d);float closing=(v.x-vr.x)*n.x+(v.y-vr.y)*n.y+(v.z-vr.z)*n.z;
            float allow=sqrtf(2*10.f*std::max(d-3.3f,0.f));
            if(closing>allow){v=v-n*(closing-allow);dbgBrake=true;}else dbgBrake=false;}}
        velocity[0]=v.x;velocity[1]=v.y;velocity[2]=v.z;
        ground::move(eye,velocity,dt);
        for(int i=0;i<frame.count;i++){auto& r=frame.riders[i];if(!valid(r))continue;
            V q=rawPoint(r);float R=r.id==id?3.0f:2.2f;V dd=V{eye[0],eye[1],eye[2]}-q;float L=dd.len();
            if(L<R){if(L<.05f){dd={0,1,0};L=1;}V o=q+dd*(R/L);eye[0]=o.x;eye[1]=std::max(o.y,eye[1]);eye[2]=o.z;}}
        // Acro quad: the frame tilts into its acceleration (thrust only along the body
        // axis). Coordinated turn: roll from the sideways acceleration plus the yaw
        // turn; the nose dips when it speeds up and lifts when it brakes.
        {V f=dir(heading),r{f.z,0,-f.x};
         float aLat=force.x*r.x+force.z*r.z,aFwd=force.x*f.x+force.z*f.z;
         float lean=atanf(pace*yawRate/9.81f);                 // the bike's lean into the turn
         float roll=air>0?0.f:std::clamp(-lean*tune::g("bank"),-.209f,.209f);   // max 12 deg, level in the air
         bank+=(roll-bank)*(1-expf(-(fabsf(roll)<fabsf(bank)?2.5f:4.f)*dt));   // rights itself gently
         tilt+=(std::clamp(-.012f*aFwd,-.09f,.09f)-tilt)*(1-expf(-3.f*dt));}
    }
    // Cinematic framing (MXGP FPV): aim a little ahead of the rider (room to ride
    // into) and keep the camera nearly level - the rider sits in the lower half,
    // the horizon stays in the picture instead of a top-down view.
    // Translation and rotation are decoupled: the position flies its smooth path,
    // the camera turns about its own axes quickly (fast slerp) straight at
    // LookAt = bike + 1.2 m up + 0.25 s of its velocity. Pitch follows the bike's
    // real height, so a jumping rider never leaves the top of the frame.
    V vel3=speed;vel3.y=0;
    {static V lastP;static float vy;if(dt>0){float y=(p.y-lastP.y)/dt;if(fabsf(y)<30)vy+=(y-vy)*(1-expf(-8*dt));}lastP=p;vel3.y=vy;}
    // Aim at where the game DRAWS the bike right now (the live feed position), not
    // at the smoothed/extrapolated follow point - at 3-5 m range a 1-2 m mismatch
    // between the two put the rider at the frame edge.
    V live=rider?point(*rider):p;
    V look=live;
    {const float vk=tune::g("vtrack")*.01f;if(vk<.999f)look.y=alt::lookHeight(altS,vk,live.y,dt);}   // alpha.5e: vertical camera tracking strength (100 % = as before)
    // Lead room in a corner orbit: aim up to 2.2 m ahead of him along his way,
    // so the camera looks into the corner and the rider sits on the far side.
    if(mode==2&&speed.flat().len()>2.f){float of=std::clamp(fabsf(orbitA)/std::max(.2f,tune::g("orbit")*.01745f),0.f,1.f);
        look=look+speed.flat().unit()*((.25f+.4f*std::clamp(speed.flat().len()/25.f,0.f,1.f))*of);}                  // bike + 1.1 m (point() is 1 m up)
    if(switchT>lastSw+1.f){pan=1.f;panHeld=0;}lastSw=switchT;              // rider switch: the camera spring below turns slowly
    {static V ls;static bool have;
     if(freshLook||!have||(look-ls).len()>8)ls=look;have=true;freshLook=false;          // a new rider: the spring does the turn
     float tau=tune::g("lookresp");
     ls=ls+(look-ls)*(1-expf(-dt/tau));look=ls;}   // gimbal-like smoothing against network jitter
    V d=look-V{eye[0],eye[1],eye[2]};
    // No delay, no cap: the camera points straight at the bike every frame
    // (the aim point itself is already smoothed); never steeper than -25 deg.
    // (rig::solve with the world as reference frame: the closed form of concept 2; near-vertical keeps the last yaw)
    static float lastWant;const rig::Aim A=rig::solve(d.x,d.y,d.z,0.f,lastWant);lastWant=A.pan;
    float wantYaw=A.pan,rawPitch=A.elev,wantPitch=std::max(rawPitch,-.436f);
    // ...but the rider always stays in the picture: when the drone hangs high above
    // him (landing, downhill), the limit gives way so that he is never lower than
    // 55 % of the way from the centre to the bottom edge.
    {float half=proj&&proj[5]>.1f?atanf(1/proj[5]):.6f;wantPitch=std::min(wantPitch,rawPitch+half*.55f);}
    // Camera rotation on a critically damped spring: its turn rate never jumps, so
    // orbiting a locked rider, the rider's network steps and a switch to another
    // rider all turn the view smoothly. Locked: "Lock smoothing"; follower: the
    // short "Look response"; after a switch it starts slow (0.6 s) and tightens
    // again over about a second. Taking over from free flight starts from the
    // drone's own view.
    {static rig::AimState AS;
     if(springInit){AS.hS=camYaw;AS.pS=lookPitch;AS.hV=AS.pV=0;springInit=false;}
     const float half=proj&&proj[5]>.1f?atanf(1/proj[5]):.6f;
     pan=rig::panDecay(pan,rig::wrap(wantYaw-AS.hS),half,panHeld,dt);
     float base=mode==1?tune::g("locksmooth"):std::max(.04f,tune::g("lookresp"));
     float tau=base+(std::max(base,.9f)-base)*pan*pan*(3-2*pan);
     // the rider must never leave the picture: hard limits as before
     // (not during a rider switch: the limit snapped the view onto the new, far
     // rider in one frame - the "immediate switch" - instead of the spring turning).
     // rig::aimStep (A13 sub-steps inside) also bounds the yaw turned in ONE frame (360 deg/s): a flyover of the rider on the same line flips the
     // direction by 180 deg between two frames, and the limit above pulled the view ~149 deg in a single frame (alpha.6 review, tools/switch_test.cpp C)
     rig::aimStep(AS,wantYaw,wantPitch,tau,half,pan<.05f,rig::panTurnLimit(pan),dt);
     yawSpeed=AS.hV;
     lookYaw=AS.hS;lookPitch=AS.pS;}
    return mode==2;
}
}
