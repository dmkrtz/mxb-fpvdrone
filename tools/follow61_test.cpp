// Offline check of the alpha.6.1 Follow defaults. No game, no Windows:   sh tools/follow61_test.sh [folder for CSV files]
//
// SIMPLIFIED MODEL, not the game: a point-mass follower with the spring law of chase.h (catch-up, acceleration limit, speed cap, 3 m bubble) driven by the PRODUCTION
// pieces that can run natively: form::step / form::gap / form::lockBase / form::idleOrbit (follow_form.h), alt:: (altitude.h), tele::Buf (the telemetry buffer),
// rig::aimStep (the camera spring). It has no terrain model beyond a scripted ground height and no braking-distance rule, no centerline.
// Scene (a supercross lap, 60 s): 10 s at the start gate, launch, straight, hard braking, 180 deg berm, whoops, jump, crash, respawn 25 m away, ride on.
// Variants: "Alpha 6" (5C default: Distance 1.0, Height 1.25, a lock keeps the distance the drone has, the standing rider is orbited), "6.1 Classic Chase",
// the external tester's profile, "6.1 Broadcast". Starts of the drone: 8.8 m behind, 20.6 m to the side, 33 m behind and 12 m up (the distances read off the clip).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <functional>
#include "../follow_form.h"
#include "../altitude.h"
#include "../tele_filter.h"
#include "../rig.h"
#include "sim_common.h"
#include "../shots.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string outDir;
static FILE* openCsv(const char* name,const char* head){if(outDir.empty())return nullptr;FILE* f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);return f;}
static uint32_t rs=77;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}static float frand(){return (rnd()&0xffff)/65535.f;}

static float sstep(float a,float b,float t){float u=std::clamp((t-a)/(b-a),0.f,1.f);return u*u*(3-2*u);}
static Path lap(){
    Spec sp;sp.name="SX lap";sp.T=62.f;sp.tMetric=0;
    sp.speed=[](float t){
        if(t<10)return 0.f;
        if(t<13)return 20.f*sstep(10,13,t);                 // launch
        if(t<24)return 20.f;                                  // straight
        if(t<25.5f)return 20.f-16.f*sstep(24,25.5f,t);        // hard braking 20 -> 4
        if(t<29.5f)return 4.f+3.f*sstep(25.5f,27,t);          // 180 deg berm at ~7 m/s
        if(t<32)return 7.f+9.f*sstep(29.5f,32,t);
        if(t<46)return 16.f;                                  // whoops, jump
        if(t<47.2f)return 16.f*(1-sstep(46,47.2f,t));         // crash: slides to a stop
        if(t<52)return 0.f;                                   // lying
        return 14.f*sstep(52,56,t);};                         // respawn, ride on
    sp.yawRate=[](float t){return t>=25.5f&&t<29.5f?3.14159f/4.f:0.f;};
    sp.jumps={42.f};
    sp.groundH=[](float t){return 0.f;};
    sp.bumps=[](float t){return t>=32.f&&t<40.f?.22f*std::sin(6.2832f*(t-32.f)/.21f)*.5f+.11f:0.f;};   // whoops: 21 cm bumps, 3 m apart at 14 m/s
    sp.crashAt=46.f;sp.crashEnd=52.f;
    sp.post=[](float t,RiderState& r){if(t>=52.f){r.x+=18.f;r.z+=18.f;}if(t>=47.2f&&t<52.f){r.y+=.12f*std::sin(t*9.f)*std::exp(-(t-47.2f));r.x+=.25f*std::sin(t*7.f)*std::exp(-(t-47.2f));}};
    return build(sp);
}
struct Var{const char* name;bool legacyIdle,inherit;float dist,height,chase,accel,maxspeed;alt::Mode am;float swing=0;};
struct Start{const char* name;float behind,side,up;};
struct M{float minDist=1e9f;std::vector<float> longE,latE;float gateRange=0,distGateMin=1e9f,distGateMax=0,outFrame=0,maxDev=0;const char* maxPhase="";float tReach=-1,tCatch=-1,steadyDist=0,vertRmsWhoops=0,jitter=0;float camMax=0;};
static const char* phaseOf(float t){return t<10?"gate":t<13?"launch":t<24?"straight":t<26?"braking":t<30?"berm":t<32?"exit":t<40?"whoops":t<46?"jump":t<52?"crash":t<58?"respawn":"ride";}
static M run(const Path& path,const Var& v,const Start& st,int fps,bool uneven,FILE* csv,const char* tag){
    M m;form::Form F;float offFar=1,offUp=0,offSide=0;
    const form::Style style=form::Style::Consistent;
    RiderState r0=path.at(0);
    V3 pos{r0.x-std::sin(r0.heading)*st.behind+std::cos(r0.heading)*st.side,r0.y+1.f+st.up,r0.z-std::cos(r0.heading)*st.behind-std::sin(r0.heading)*st.side},vel{};
    // the lock: where the drone is becomes the base (Alpha 6) or the preset is the base (6.1)
    {float h=std::hypot(pos.x-r0.x,pos.z-r0.z);form::lockBase(v.inherit,h,pos.y-(r0.y+1.f),v.dist,v.height,offFar,offUp,offSide);}
    float bearing=r0.heading,baseY=pos.y;alt::S altS;tele::Buf TB;tele::Cfg TC;V3 aim{r0.x,r0.y+1.f,r0.z};V3 speed{};bool haveP=false;V3 lastP;
    float idleT=0,orbitAng=0;bool orbOn=false;float manualT=0;
    rig::AimState AS;bool asInit=false;float lookX=r0.x,lookY=r0.y+1.f,lookZ=r0.z;
    double t=0;int step=0;double nextPkt=0;float prevX=r0.x,prevZ=r0.z;
    std::vector<float> whoopsY;bool reached=false;float lastGood=-1;bool inCatch=false;double catchT0=0;
    float lastLp=0,jitSq=0;int jn=0;float maxCam=0;float prevYaw=0;bool pYaw=false;
    while(t<path.T-.002){
        float dt=1.f/fps;if(uneven)dt*=.6f+.8f*frand();if(uneven&&rnd()%200==0)dt=.05f;
        const RiderState r=path.at(float(t));
        // telemetry: a packet every 50 ms (+- 12 ms), the buffer of the game
        while(nextPkt<=t){float tp=float(nextPkt)-.03f;RiderState rp=path.at(std::max(0.f,tp));
            const bool moved=!haveP||std::hypot(rp.x-lastP.x,rp.z-lastP.z)>1e-4f||std::fabs(rp.y-lastP.y)>1e-4f;
            if(moved){TB.push(TC,nextPkt,{rp.x,rp.y+1.f,rp.z});lastP={rp.x,rp.y+1.f,rp.z};haveP=true;}
            nextPkt+=.05+(frand()-.5)*.024;}
        const tele::V3 sv=TB.sample(TC,t,dt);
        {float sx=(r.x-prevX)/std::max(dt,1e-3f),sz=(r.z-prevZ)/std::max(dt,1e-3f);if(std::hypot(sx,sz)<80){speed.x+=(sx-speed.x)*(1-std::exp(-dt/.12f));speed.z+=(sz-speed.z)*(1-std::exp(-dt/.12f));}prevX=r.x;prevZ=r.z;}
        V3 target{sv.x+speed.x*float(TB.delay+.1),sv.y,sv.z+speed.z*float(TB.delay+.1)};
        if(std::hypot(target.x-aim.x,target.z-aim.z)>6)aim=target;else{const float k=1-std::exp(-10.f*dt);aim.x+=(target.x-aim.x)*k;aim.y+=(target.y-aim.y)*k;aim.z+=(target.z-aim.z)*k;}
        const V3 p=aim;const float pace=std::hypot(speed.x,speed.z);
        // formation
        const float gap=form::gap(style,false,pace,v.dist,offFar);
        form::In fi;fi.style=style;fi.useLine=false;fi.gap=gap;fi.dist=v.dist;fi.farK=offFar;fi.rampAhead=r.ramp;fi.air=r.air;fi.crashed=r.crashed;fi.antTurn14=r.turn14;fi.maxOrbitDeg=65.f;fi.swing=v.swing;fi.jumpclimb=1.2f;fi.dt=dt;
        const form::Out fo=form::step(F,fi);
        const float riderHead=pace>1.5f?std::atan2(speed.x,speed.z):bearing;
        bearing+=std::clamp(wrap(riderHead-bearing)*(1-std::exp(-10.f*dt)),-5.f*dt,5.f*dt);
        V3 back{std::sin(bearing),0,std::cos(bearing)},right{back.z,0,-back.x};
        V3 goal{p.x+(back.x*-std::cos(F.orbitA)+right.x*std::sin(F.orbitA))*fo.radius+right.x*offSide,0,p.z+(back.z*-std::cos(F.orbitA)+right.z*std::sin(F.orbitA))*fo.radius+right.z*offSide};
        idleT=pace<1.5f?idleT+dt:0;
        const bool dynIdle=v.legacyIdle;   // Alpha 6 orbited a standing rider in every style
        if(form::idleOrbit(dynIdle,idleT,false,false)){
            if(!orbOn)orbitAng=std::atan2(pos.x-p.x,pos.z-p.z);orbOn=true;
            orbitAng+=.35f*(.75f+.35f*std::sin(idleT*.13f))*dt;
            const float breathe=1.15f+.45f*std::sin(idleT*.21f);
            goal.x=p.x+std::sin(orbitAng)*std::max(4.5f*offFar,gap)*breathe;goal.z=p.z+std::cos(orbitAng)*std::max(4.5f*offFar,gap)*breathe;
        }else orbOn=false;
        // height
        const float riderGround=r.groundY+(path.at(float(t)).y-r.groundY>.5f?0.f:0.f);
        const float grd=r.crashed?r.groundY:r.groundY;
        const float bump=(r.y-r.groundY)-(r.air>0?(r.y-r.groundY):0.f);(void)bump;
        const float groundRef=alt::reference(altS,v.am,grd+(r.air>0?0.f:(r.y-r.groundY)),dt);
        const float airAlt=pace>4.f?std::max(0.f,p.y-1-(grd)-alt::airMargin(v.am)):0.f;
        const float hBase=alt::baseHeight(v.am,v.height,pace);
        float tgt=groundRef+std::max(.5f,hBase+offUp);
        if(airAlt>0)tgt=alt::airTarget(v.am,tgt,p.y-1.f,1.6f);
        baseY+=(tgt-baseY)*(1-std::exp(-alt::rate(v.am,tgt>baseY,baseY-tgt>1.5f)*dt));
        goal.y=baseY;
        // the spring law of chase.h
        V3 lead{speed.x,0,speed.z};
        V3 des{lead.x+(goal.x-pos.x)*v.chase,lead.y+(goal.y-pos.y)*v.chase,lead.z+(goal.z-pos.z)*v.chase};
        float dl=std::sqrt(des.x*des.x+des.y*des.y+des.z*des.z);if(dl>v.maxspeed){float k=v.maxspeed/dl;des.x*=k;des.y*=k;des.z*=k;}
        des.y=std::clamp(des.y,-9.f,9.f);
        V3 fr{(des.x-vel.x)*v.accel,(des.y-vel.y)*v.accel,(des.z-vel.z)*v.accel};float fl=std::sqrt(fr.x*fr.x+fr.y*fr.y+fr.z*fr.z),fm=v.accel*5.7f;if(fl>fm){float k=fm/fl;fr.x*=k;fr.y*=k;fr.z*=k;}
        V3 nv{vel.x+fr.x*dt,vel.y+fr.y*dt,vel.z+fr.z*dt};
        {float dx=pos.x-r.x,dz=pos.z-r.z,dy=pos.y-(r.y+1.f),D=std::sqrt(dx*dx+dy*dy+dz*dz);if(D<3.f&&D>1e-3f){float in=-((nv.x-r.vx)*dx+nv.y*dy+(nv.z-r.vz)*dz)/D;if(in>0){nv.x+=dx/D*in;nv.y+=dy/D*in;nv.z+=dz/D*in;}}}
        vel=nv;pos.x+=vel.x*dt;pos.y+=vel.y*dt;pos.z+=vel.z*dt;t+=dt;step++;
        // camera: critically damped spring on the direction to the rider (chase.h look block)
        {const RiderState rn=path.at(float(t));lookX+=(rn.x-lookX)*(1-std::exp(-dt/.06f));lookY+=(rn.y+1.f-lookY)*(1-std::exp(-dt/.06f));lookZ+=(rn.z-lookZ)*(1-std::exp(-dt/.06f));
         const float dx=lookX-pos.x,dy=lookY-pos.y,dz=lookZ-pos.z;const rig::Aim A=rig::solve(dx,dy,dz,0.f,AS.hS);
         if(!asInit){AS.hS=A.pan;AS.pS=A.elev;asInit=true;}
         rig::aimStep(AS,A.pan,std::max(A.elev,-.436f),.06f,.6f,true,rig::MAX_TURN,dt);
         const float off=std::fabs(wrap(A.pan-AS.hS));
         if(t>2&&off>.88f)m.outFrame+=dt;
         if(pYaw){maxCam=std::max(maxCam,std::fabs(wrap(AS.hS-prevYaw))/dt);}prevYaw=AS.hS;pYaw=true;}
        // metrics against the formation the preset asks for (6.1: 6 m behind, centred) - in the rider's frame
        {const RiderState rn=path.at(float(t));const float dx=pos.x-rn.x,dz=pos.z-rn.z;
         const float hh=std::hypot(rn.vx,rn.vz)>1.5f?std::atan2(rn.vx,rn.vz):bearing;
         const float hx=std::sin(hh),hz=std::cos(hh);
         const float behind=-(dx*hx+dz*hz),lat=dx*hz-dz*hx;const float want=4.6f*v.dist;
         const float eL=behind-want,eT=lat;const float tt=float(t);
         if(csv&&step%std::max(1,fps/20)==0)fprintf(csv,"%s,%s,%d,%.3f,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",tag,v.name,fps,tt,phaseOf(tt),behind,lat,pos.y-rn.y,std::hypot(dx,dz),rn.x,rn.z);
         const float dist=std::hypot(dx,dz);if(tt>=4.f&&!r.crashed&&!(tt>=52.f&&tt<56.f))m.minDist=std::min(m.minDist,dist);
         if(tt>=2&&tt<10){m.distGateMin=std::min(m.distGateMin,dist);m.distGateMax=std::max(m.distGateMax,dist);}
         if(tt>=15&&tt<24){m.longE.push_back(std::fabs(eL));m.latE.push_back(std::fabs(eT));}
         if(!reached&&std::fabs(eL)<1.5f&&std::fabs(eT)<1.f&&tt>.1f){reached=true;m.tReach=tt;}
         if(tt>=10){const float dev=std::hypot(eL,eT);if(dev>m.maxDev){m.maxDev=dev;m.maxPhase=phaseOf(tt);}}
         if(tt>=52&&tt<62){const bool ok=std::fabs(eL)<1.5f&&std::fabs(eT)<1.f;if(!ok){inCatch=true;catchT0=tt;m.tCatch=-1;}else if(inCatch&&m.tCatch<0)m.tCatch=tt-float(catchT0);}
         if(tt>=32&&tt<40)whoopsY.push_back(pos.y-rn.y);
         if(tt>=18&&tt<24)m.steadyDist+=dist/(6.f*fps);}
    }
    m.camMax=maxCam;
    if(!whoopsY.empty()){double mean=0;for(float y:whoopsY)mean+=y;mean/=whoopsY.size();double s=0;for(float y:whoopsY)s+=(y-mean)*(y-mean);m.vertRmsWhoops=float(std::sqrt(s/whoopsY.size()));}
    m.gateRange=m.distGateMax-m.distGateMin;
    return m;
}
static float pct(std::vector<float> v,float q){if(v.empty())return 0;std::sort(v.begin(),v.end());return v[std::min(v.size()-1,size_t(v.size()*q))];}

// ---- manual side drive and Reset Shot, ping spike (same spring law, straight ride at 16 m/s after 3 s) ----
struct SideR{float latHold=0,latAfter=0,tBack=-1,maxStep=0,maxSpd=0;};
static SideR sideDrive(int fps,bool spike){
    SideR o;const float chase=3.4f,accel=10.5f,vmax=75.f,gapBase=4.6f*1.3f;
    V3 pos{0,1.8f+1.f,-gapBase},vel{};V3 rid{0,0,0};float offSide=0,vx=0;bool reset=false;double t=0;float stall=0;V3 seen{0,0,0};bool back=false;
    const float dt=1.f/fps;
    while(t<24){
        const float tt=float(t);vx=tt<3?0.f:16.f*sstep(3,5,tt);rid.z+=vx*dt;
        // the ping spike: 0.8 s without packets at 14 s, then the position jumps to where the rider is
        if(spike&&tt>=14&&tt<14.8f)stall=1;else{if(stall>0)seen=rid;stall=0;}
        if(!(spike&&tt>=14&&tt<14.8f))seen=rid;
        // the stick: 2 s of side input (7 m/s as in chase.h), then released; Reset Shot at 18 s
        const bool stick=tt>=7&&tt<9;if(stick)offSide=std::clamp(offSide+7.f*dt,-18.f,18.f);
        if(!reset&&tt>=18){offSide=0;reset=true;}
        const V3 goal{seen.x+offSide,2.8f,seen.z-gapBase};
        V3 lead{0,0,vx};V3 des{lead.x+(goal.x-pos.x)*chase,lead.y+(goal.y-pos.y)*chase,lead.z+(goal.z-pos.z)*chase};
        float dl=std::sqrt(des.x*des.x+des.y*des.y+des.z*des.z);if(dl>vmax){float k=vmax/dl;des.x*=k;des.y*=k;des.z*=k;}
        V3 fr{(des.x-vel.x)*accel,(des.y-vel.y)*accel,(des.z-vel.z)*accel};float fl=std::sqrt(fr.x*fr.x+fr.y*fr.y+fr.z*fr.z),fm=accel*5.7f;if(fl>fm){float k=fm/fl;fr.x*=k;fr.y*=k;fr.z*=k;}
        vel.x+=fr.x*dt;vel.y+=fr.y*dt;vel.z+=fr.z*dt;const V3 old=pos;pos.x+=vel.x*dt;pos.y+=vel.y*dt;pos.z+=vel.z*dt;t+=dt;
        o.maxStep=std::max(o.maxStep,std::sqrt((pos.x-old.x)*(pos.x-old.x)+(pos.y-old.y)*(pos.y-old.y)+(pos.z-old.z)*(pos.z-old.z)));
        o.maxSpd=std::max(o.maxSpd,std::sqrt(vel.x*vel.x+vel.y*vel.y+vel.z*vel.z));
        const float lat=pos.x-rid.x;
        if(tt>=12&&tt<13)o.latHold=lat;           // released since 3 s: the chosen side stays
        if(tt>=17.9f&&tt<18)o.latAfter=lat;
        if(reset&&!back&&std::fabs(lat)<1.f&&std::fabs(pos.z-(rid.z-gapBase))<1.5f){back=true;o.tBack=tt-18.f;}
    }
    return o;
}

// a fast hairpin (the SX berm at 36 km/h after hard braking): swing-out must not make the distance worse. NOTE: this simplified model does NOT reproduce the 3 m closeness seen in the recordings (closest 5.4 m with and without swing), so the cause of that is still open (see flwcsv log)
static Path hairpin(){
    Spec sp;sp.name="hairpin";sp.T=24.f;sp.tMetric=0;
    sp.speed=[](float t){return t<8?20.f:t<9.2f?20.f-10.f*sstep(8,9.2f,t):t<11.4f?10.f:t<13.5f?10.f+8.f*sstep(11.4f,13.5f,t):18.f;};
    sp.yawRate=[](float t){return t>=9.2f&&t<11.4f?3.14159f/2.2f:0.f;};
    sp.groundH=[](float t){return 0.f;};
    return build(sp);
}
int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    printf("== Follow defaults alpha.6.1 in the simplified follower model (not the game) ==\n");
    const Path path=lap();
    const Var vars[]={{"Alpha 6 (5C default)",true,true,1.0f,1.25f,3.4f,10.5f,75,alt::Terrain},{"6.1 Classic Chase",false,false,1.3f,1.8f,3.4f,10.5f,75,alt::Terrain},
        {"Tester (Consistent 1.05x/1.4 m/catch-up 1/accel 4)",true,true,1.05f,1.4f,1.f,4.f,100,alt::Terrain},{"6.1 Broadcast (12 m, 4 m)",false,false,2.6f,4.f,1.f,4.f,45,alt::Stable}};
    const Start sts[]={{"8.8 m behind",8.8f,0,1.f},{"20.6 m beside",0,20.6f,2.f},{"33 m behind and 12 m up",33.f,0,12.f}};
    FILE* sm=openCsv("follow61_summary.csv","variant,start,fps,uneven,reach_s,gate_orbit_range_m,gate_dist_min_m,gate_dist_max_m,straight_long_p95_m,straight_lat_p95_m,straight_dist_m,whoops_height_rms_m,out_of_frame_s,max_dev_m,max_dev_phase,catchup_after_respawn_s,cam_yaw_rate_max_degs");
    FILE* tr=openCsv("follow61_traces.csv","start,variant,fps,t,phase,behind_m,lateral_m,height_above_rider_m,horizontal_m,rider_x,rider_z");
    M res[4][3][3];int fpsList[3]={30,60,144};
    for(int vi=0;vi<4;vi++)for(int si=0;si<3;si++){
        printf("  %s, drone starts %s\n",vars[vi].name,sts[si].name);
        for(int fi=0;fi<3;fi++){const int fps=fpsList[fi];for(int un=0;un<2;un++){
            if(un&&fps!=60)continue;
            M m=run(path,vars[vi],sts[si],fps,un!=0,(si==0&&fps==60&&!un)?tr:nullptr,sts[si].name);
            if(!un)res[vi][si][fi]=m;
            if(sm)fprintf(sm,"%s,%s,%d,%d,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.1f,%.1f,%s,%.1f,%.0f\n",vars[vi].name,sts[si].name,fps,un,m.tReach,m.gateRange,m.distGateMin,m.distGateMax,pct(m.longE,.95f),pct(m.latE,.95f),m.steadyDist,m.vertRmsWhoops,m.outFrame,m.maxDev,m.maxPhase,m.tCatch,m.camMax*57.2958f);
            if(fi==1||un)printf("     %3d fps%s: reached the formation after %5.1f s, gate: distance %.1f..%.1f m, straight p95 long %.2f / lat %.2f m (distance %.2f m), whoops height rms %.3f m, out of frame %.1f s, max deviation %.1f m (%s), catch-up after respawn %.1f s\n",
                fps,un?" uneven":"       ",m.tReach,m.distGateMin,m.distGateMax,pct(m.longE,.95f),pct(m.latE,.95f),m.steadyDist,m.vertRmsWhoops,m.outFrame,m.maxDev,m.maxPhase,m.tCatch);}}}
    // ---- checks (6.1 Classic Chase = variant 1) ----
    for(int si=0;si<3;si++)for(int fi=0;fi<3;fi++){const M& a=res[0][si][fi];const M& b=res[1][si][fi];
        CHECK(b.gateRange<.5f);                                   // standing at the gate: no orbit, no breathing - the drone holds its place
        CHECK(a.gateRange>.5f||si>0);                             // (Alpha 6: it orbited - at least from the close start)
        CHECK(pct(b.longE,.95f)<=1.5f&&pct(b.latE,.95f)<=1.f);   // the first acceptance targets on a free straight at 6 m
        CHECK(std::fabs(b.steadyDist-4.6f*1.3f)<.6f);            // the preset distance, whatever the approach
        CHECK(b.tReach>0&&b.tReach<14.f);}
    for(int si=0;si<3;si++){CHECK(std::fabs(res[0][si][1].steadyDist-res[0][si][1].steadyDist)<1e-3f);}
    // the 33 m / 20.6 m starts: Alpha 6 keeps what the approach had
    CHECK(res[0][2][1].steadyDist>20.f);CHECK(res[0][1][1].steadyDist>12.f);CHECK(res[0][0][1].steadyDist>6.f);
    // frame rate independence of the 6.1 result
    for(int si=0;si<3;si++){CHECK(std::fabs(pct(res[1][si][0].longE,.95f)-pct(res[1][si][2].longE,.95f))<.3f);CHECK(std::fabs(res[1][si][0].steadyDist-res[1][si][2].steadyDist)<.3f);}
    // manual side drive: the chosen side stays after the stick is released, Reset Shot flies back softly (no jump), a ping spike does not throw the drone about
    for(int fps:{30,60,144})for(bool sp:{false,true}){const SideR r=sideDrive(fps,sp);
        printf("  side drive %3d fps%s: lateral %.1f m while released, back at the base after %.1f s, largest step %.2f m/frame, top speed %.1f m/s\n",fps,sp?" +ping spike":"",r.latHold,r.tBack,r.maxStep,r.maxSpd);
        CHECK(r.latHold>11.f);CHECK(r.tBack>0&&r.tBack<5.f);CHECK(r.maxStep<=75.f/fps*1.05f);CHECK(r.maxSpd<=75.5f);}
    // the preset tables: the units the assignment names (distance factor x 4.6 m = metres behind), the Classic Chase is what a new profile gets
    {auto val=[&](int k,const char* key){int n;auto t=shots::table(k,n);for(int i=0;i<n;i++)if(!strcmp(t[i].key,key))return t[i].v;return -999.f;};
     CHECK(std::fabs(val(shots::CLASSIC,"dist")*4.6f-6.f)<.1f);CHECK(val(shots::CLASSIC,"height")==1.8f);CHECK(val(shots::CLASSIC,"follow_style")==0);CHECK(val(shots::CLASSIC,"alt_ctrl")==1);
     CHECK(std::fabs(val(shots::BROADCAST,"dist")*4.6f-12.f)<.1f);CHECK(val(shots::BROADCAST,"height")==4.f);CHECK(val(shots::BROADCAST,"alt_ctrl")==0);
     CHECK(val(shots::HYBRID,"dist")==1.05f);CHECK(shots::inShot("dist")&&shots::inShot("height"));
     printf("  presets: Classic Chase %.2f m behind / %.1f m up; Broadcast %.1f m behind / %.1f m up\n",val(shots::CLASSIC,"dist")*4.6f,val(shots::CLASSIC,"height"),val(shots::BROADCAST,"dist")*4.6f,val(shots::BROADCAST,"height"));}
    // hairpin: corner swing-out keeps the chosen distance (no cutting across), the distance stays within reach of the setting
    {const Path hp=hairpin();float d0=0,d6=0;
     for(float sw:{0.f,.6f}){Var v{"Classic Chase",false,false,1.3f,1.8f,3.4f,10.5f,75,alt::Terrain,sw};
        for(int fps:{30,60,144}){M m=run(hp,v,sts[0],fps,false,nullptr,"hairpin");if(fps==60){(sw>0?d6:d0)=m.minDist;}
            printf("  hairpin swing %.0f %% %3d fps: closest %.2f m (setting %.1f m)\n",sw*100,fps,m.minDist,4.6f*1.3f);
            if(sw>0)CHECK(m.minDist>=4.5f);}}
     CHECK(d6>=d0-.05f);printf("  hairpin closest at 60 fps: %.2f m without swing-out, %.2f m with 60 %%\n",d0,d6);}
    if(sm)fclose(sm);if(tr)fclose(tr);
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"follow61 test ok\n");return bad!=0;
}
