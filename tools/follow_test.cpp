// Offline check of the Follow formation policy (follow_form.h) and the stable crash target (stable_target.h), alpha.5c.
// No game, no Windows:   sh tools/follow_test.sh [folder for the CSV files]
//
// Three kinds of check, kept apart on purpose:
//  A) PRODUCTION CODE vs the old code: form::step in Dynamic style against a verbatim copy of the alpha.4 formulas (random sequences).
//  B) PRODUCTION CODE: stable::step (phases, dead bands, respawn, invalid data, frame rates).
//  C) SIMPLIFIED MODEL: a point-mass follower (the spring law of chase.h without terrain, bubble or braking rules) driven by the production
//     formation policy and scripted rider paths. It shows what the POLICY does (Dynamic vs Consistent); it is not the game and says nothing
//     about the feel. The environment signals (ramp ahead, air, corner) are derived from the scripted path in a simplified way.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include "../follow_form.h"
#include "../stable_target.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string outDir;
static FILE* openCsv(const char* name,const char* head){if(outDir.empty())return nullptr;FILE* f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);return f;}
static float wrap(float a){return std::atan2(std::sin(a),std::cos(a));}
static uint32_t rs=2024;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}static float frand(){return (rnd()&0xffff)/65535.f;}

// ================= A) Dynamic against the alpha.4 code =================
struct Old{   // chase.h of alpha.4 (eb982f3), the formation part, verbatim apart from the names
    float jumpPrep=0,orbitA=0,orbitRate=0,flipT=0,wantOrbit=0;
    struct R{float gap,g2,radius,climb,want;};
    R step(bool useLine,float pace,float dist,float farK,float rampAhead,float air,bool crashed,float antTurn14,float orbitDeg,float jumpclimb,float dt){
        float gap=(useLine?std::min(4.3f+.03f*pace,5.2f):std::min(4.8f+.03f*pace,5.8f))*dist*farK;
        jumpPrep+=(((rampAhead>.18f)||air>0?1.f:0.f)-jumpPrep)*(1-expf(-dt/(rampAhead>.18f||air>0?.12f:.5f)));
        float g2=gap+(std::max((useLine?5.0f:5.6f)*dist*farK,gap)-gap)*jumpPrep;
        float tA=fabsf(antTurn14)*57.3f,of=0;
        {static const float X[]={10,20,30,40,50,60},Y[]={0,.15f,.35f,.65f,.9f,1};
         if(tA>=60)of=1;else for(int i=0;i<5;i++)if(tA>=X[i]&&tA<X[i+1])of=Y[i]+(Y[i+1]-Y[i])*(tA-X[i])/10.f;}
        float turnDir=(antTurn14>0?1.f:-1.f)*of;
        float maxOrbit=orbitDeg;
        if(tA>120.f)maxOrbit=std::min(maxOrbit,maxOrbit+(40.f-maxOrbit)*std::clamp((tA-120.f)/50.f,0.f,1.f));
        float w=-turnDir*maxOrbit*.01745f;
        {bool opposite=w*orbitA<0&&fabsf(orbitA)>.05f&&fabsf(w)>.05f;flipT=opposite?flipT+dt:0;if(opposite&&flipT<.3f)w=0;}
        if(jumpPrep>.01f){float side=orbitA!=0?(orbitA>0?1.f:-1.f):(turnDir>0?-1.f:1.f);w=w+(side*.96f-w)*jumpPrep*(fabsf(turnDir)<.5f?1.f:0.f);}
        wantOrbit=w;
        if(air<=1.f&&!crashed){float tau=fabsf(w)>fabsf(orbitA)?.75f:.95f;float wr=std::clamp((w-orbitA)/tau*2.2f,-.96f,.96f);
            orbitRate+=std::clamp(wr-orbitRate,-1.92f*dt,1.92f*dt);orbitA+=orbitRate*dt;}
        else orbitRate=0;
        float radius=g2+((useLine?4.5f:5.0f)*dist*farK-g2)*std::clamp(fabsf(orbitA)/1.2f,0.f,1.f);
        return {gap,g2,radius,1.2f*0+jumpclimb*jumpPrep,w};
    }
};

// ================= C) the simplified follower =================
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
struct Metrics{
    float distMean=0,distMax=0,latRms=0,latMax=0,vertRms=0,minSep=1e9f,camMax=0,cam95=0,jitter=0,overshoot=0;int n=0;
    float climbMax=0,orbitMax=0;
};
// the follower: goal from the formation policy, then the spring law of chase.h. Returns the metrics over [t0, T] and optionally a CSV.
static Metrics run(const Path& path,form::Style style,float offFar,float offSide,float offUp,int fps,float t0,FILE* csv,const char* tag,bool stall=false,bool useStable=false){
    form::Form F;float ant=0;
    const float distSet=1.f,height=1.25f,chaseG=3.4f,accelG=10.5f,maxSpeed=75.f,orbitDeg=65.f,jumpclimb=1.2f;
    RiderState r0=path.at(0);V3 pos{r0.x-std::sin(r0.heading)*4.6f*offFar,r0.y+2.f,r0.z-std::cos(r0.heading)*4.6f*offFar},vel{r0.vx,0,r0.vz};
    float bearing=r0.heading,baseY=pos.y,lookY=r0.y+1.f;stable::S stb;stable::Cfg stc;
    std::vector<float> cams,accs;Metrics m;double dSum=0,latSq=0,vSq=0;float prevCam[3]={0,0,0};bool pc=false;float lastAx=0,lastAz=0;float lp=0;double jitSq=0;int jn=0;
    float t=0;int step=0;float aimX=r0.x,aimY=r0.y,aimZ=r0.z;
    while(t<path.T-.002f){
        float dt=stall?((step%90==45)?.05f:1.f/60):1.f/fps;if(stall&&step%90==46)dt=.05f;step++;
        RiderState r=path.at(t);float pace=std::hypot(r.vx,r.vz);   // (the rider of the START of the step: the goal and the lead come from it, as in the game)
        if(useStable){float raw[3]={r.x,r.y+1.f,r.z},o[3];stable::step(stb,stc,raw,r.crashed,dt,o);r.x=o[0];r.y=o[1]-1.f;r.z=o[2];}
        aimX=r.x;aimY=r.y;aimZ=r.z;   // the camera looks at what the follower aims at
        // formation
        ant+=(r.turn14-ant)*(1-std::exp(-6.f*dt));
        float gap=form::gap(style,true,pace,distSet,offFar);
        form::In fi;fi.style=style;fi.useLine=true;fi.gap=gap;fi.dist=distSet;fi.farK=offFar;fi.rampAhead=r.ramp;fi.air=r.air;fi.crashed=r.crashed;fi.antTurn14=ant;fi.maxOrbitDeg=orbitDeg;fi.jumpclimb=jumpclimb;fi.dt=dt;
        form::Out fo=form::step(F,fi);
        float riderHead=pace>1.5f?std::atan2(r.vx,r.vz):bearing;
        bearing+=std::clamp(wrap(riderHead-bearing)*(1-std::exp(-10.f*dt)),-5.f*dt,5.f*dt);
        V3 back{std::sin(bearing),0,std::cos(bearing)},right{back.z,0,-back.x};
        float c=std::cos(F.orbitA),s=std::sin(F.orbitA);
        V3 goal{r.x+(back.x*-c+right.x*s)*fo.radius+right.x*offSide,0,r.z+(back.z*-c+right.z*s)*fo.radius+right.z*offSide};
        float hBase=height+(.85f-height)*std::clamp((pace-12.f)/18.f,0.f,1.f);
        float hWant=std::max(.5f,hBase+(2.1f-hBase)*fo.corner+offUp);
        float ground=r.groundY;float target=ground+hWant+fo.climb;
        if(r.air>0)target=std::min(std::max(target,r.y),r.y+3.f);
        baseY+=(target-baseY)*(1-std::exp(-(target>baseY?6.f:(baseY-target>1.5f?6.f:3.5f))*dt));
        goal.y=baseY;
        // the spring law of the follower (chase.h)
        V3 lead{r.vx,0,r.vz};V3 des{lead.x+(goal.x-pos.x)*chaseG,lead.y+(goal.y-pos.y)*chaseG,lead.z+(goal.z-pos.z)*chaseG};
        float dl=std::sqrt(des.x*des.x+des.y*des.y+des.z*des.z);if(dl>maxSpeed){float k=maxSpeed/dl;des.x*=k;des.y*=k;des.z*=k;}
        des.y=std::clamp(des.y,-9.f,9.f);
        V3 fr{(des.x-vel.x)*accelG,(des.y-vel.y)*accelG,(des.z-vel.z)*accelG};float fl=std::sqrt(fr.x*fr.x+fr.y*fr.y+fr.z*fr.z),fm=accelG*5.7f;if(fl>fm){float k=fm/fl;fr.x*=k;fr.y*=k;fr.z*=k;}
        V3 nv{vel.x+fr.x*dt,vel.y+fr.y*dt,vel.z+fr.z*dt};
        // the collision bubble: never closer than 3 m to the rider (the production rule is a braking distance + bubble; this is the plain part)
        {float dx=pos.x-r.x,dz=pos.z-r.z,dy=pos.y-(r.y+1.f),D=std::sqrt(dx*dx+dy*dy+dz*dz);if(D<3.f&&D>1e-3f){float in=-((nv.x-r.vx)*dx+(nv.y)*dy+(nv.z-r.vz)*dz)/D;if(in>0){nv.x+=dx/D*in;nv.y+=dy/D*in;nv.z+=dz/D*in;}}}
        float ax=(nv.x-vel.x)/dt,az=(nv.z-vel.z)/dt;vel=nv;pos.x+=vel.x*dt;pos.y+=vel.y*dt;pos.z+=vel.z*dt;
        t+=dt;
        {RiderState rn=path.at(t);if(useStable){float raw[3]={rn.x,rn.y+1.f,rn.z};(void)raw;}   // metrics: against where the rider is NOW (the drone has moved on by dt)
         const float ly=(useStable?aimY:rn.y)+1.f;lookY+=(ly-lookY)*(1-std::exp(-(rn.air>0||ly>lookY+.5f?25.f:8.f)*dt));   // the look height is filtered like in chase.h
         if(!useStable){aimX=rn.x;aimY=rn.y;aimZ=rn.z;}
         r.x=rn.x;r.y=rn.y;r.z=rn.z;r.vx=rn.vx;r.vz=rn.vz;r.air=rn.air;r.groundY=rn.groundY;}
        if(t<t0)continue;
        // metrics in the rider's frame: distance behind (along his heading), lateral (+ right of him), height above the wanted
        float dx=pos.x-r.x,dz=pos.z-r.z;float hx=std::sin(riderHead),hz=std::cos(riderHead);
        float behind=-(dx*hx+dz*hz),lat=dx*hz-dz*hx;   // right of heading = (hz,-hx)
        float want=4.6f*distSet*offFar;
        float dist=std::hypot(dx,dz);
        dSum+=std::fabs(behind-want);m.distMax=std::max(m.distMax,std::fabs(behind-want));
        latSq+=(lat-offSide)*(lat-offSide);m.latMax=std::max(m.latMax,std::fabs(lat-offSide));
        float ve=pos.y-(ground+hWant);vSq+=ve*ve;
        m.minSep=std::min(m.minSep,std::sqrt(dx*dx+(pos.y-(r.y+1.f))*(pos.y-(r.y+1.f))+dz*dz));
        m.overshoot=std::max(m.overshoot,want-behind);
        m.climbMax=std::max(m.climbMax,fo.climb);m.orbitMax=std::max(m.orbitMax,std::fabs(F.orbitA));
        // camera: direction drone -> rider
        float cd[3]={aimX-pos.x,lookY-pos.y,aimZ-pos.z};float cl=std::sqrt(cd[0]*cd[0]+cd[1]*cd[1]+cd[2]*cd[2]);if(cl>1e-3f){for(int i=0;i<3;i++)cd[i]/=cl;
            if(pc){float dot=std::clamp(cd[0]*prevCam[0]+cd[1]*prevCam[1]+cd[2]*prevCam[2],-1.f,1.f);cams.push_back(std::acos(dot)/dt);}
            for(int i=0;i<3;i++)prevCam[i]=cd[i];pc=true;}
        // jitter: acceleration minus its 0.5 s average
        {float a=std::hypot(ax,az);lp+=(a-lp)*(1-std::exp(-dt/.5f));jitSq+=(a-lp)*(a-lp);jn++;}
        (void)lastAx;(void)lastAz;(void)accs;
        m.n++;
        if(csv&&(step%std::max(1,fps/30))==0)fprintf(csv,"%s,%d,%.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f,%.3f\n",tag,fps,t,behind,lat,pos.y-r.y,dist,r.x,r.z,F.orbitA*57.3f,F.jumpPrep,fo.climb);
    }
    m.distMean=float(dSum/std::max(1,m.n));m.latRms=float(std::sqrt(latSq/std::max(1,m.n)));m.vertRms=float(std::sqrt(vSq/std::max(1,m.n)));
    m.jitter=float(std::sqrt(jitSq/std::max(1,jn)));
    if(!cams.empty()){std::sort(cams.begin(),cams.end());m.camMax=cams.back();m.cam95=cams[size_t(cams.size()*.95)];}
    return m;
}

int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    // ---------------- A) ----------------
    printf("== A) form::step (Dynamic) against the alpha.4 code ==\n");
    {double worst=0;long frames=0;
     for(int run=0;run<300;run++){Old o;form::Form F;float base=1/(run%3==0?30.f:run%3==1?60.f:144.f);
        bool useLine=run%2;float dist=.6f+frand()*1.3f,farK=.5f+frand()*3,pace=0,ramp=0,air=0,t14=0;bool crashed=false;
        for(int i=0;i<4000;i++){float dt=rnd()%150==0?.05f:base*(.8f+.4f*frand());
            if(rnd()%90==0)ramp=frand()<.5?.4f:0;if(rnd()%140==0)air=frand()<.4?frand()*3:0;if(rnd()%100==0)t14=(frand()-.5f)*3.4f;if(rnd()%400==0)crashed=!crashed;if(rnd()%60==0)pace=frand()*40;
            if(rnd()%2000==0)useLine=!useLine;
            auto a=o.step(useLine,pace,dist,farK,ramp,air,crashed,t14,65.f,1.2f,dt);
            form::In in;in.style=form::Style::Dynamic;in.useLine=useLine;in.gap=form::gap(form::Style::Dynamic,useLine,pace,dist,farK);in.dist=dist;in.farK=farK;in.rampAhead=ramp;in.air=air;in.crashed=crashed;in.antTurn14=t14;in.maxOrbitDeg=65.f;in.jumpclimb=1.2f;in.dt=dt;
            auto b=form::step(F,in);
            double d=std::max({std::fabs(a.gap-in.gap),std::fabs(a.g2-b.g2),std::fabs(a.radius-b.radius),std::fabs(a.climb-b.climb),std::fabs(a.want-b.want),std::fabs(o.orbitA-F.orbitA),std::fabs(o.jumpPrep-F.jumpPrep)});
            worst=std::max(worst,d);frames++;}}
     printf("  %ld frames, 300 random sequences: largest difference %.3e (gap, g2, radius, climb, wanted orbit, orbit angle, jump preparation)\n",frames,worst);CHECK(worst<1e-4);}
    // Consistent is a different formation: its distance is the pilot's, whatever the speed
    for(float sp:{0.f,10.f,25.f,40.f})CHECK(std::fabs(form::gap(form::Style::Consistent,true,sp,1.f,1.f)-4.6f)<1e-6f&&std::fabs(form::gap(form::Style::Consistent,false,sp,1.3f,1.5f)-4.6f*1.3f*1.5f)<1e-5f);
    {form::Form F;form::In in;in.style=form::Style::Consistent;in.gap=4.6f;in.rampAhead=.4f;in.antTurn14=1.5f;in.air=2.f;float rmax=0,climb=0,g2=0;
     for(int i=0;i<600;i++){auto o=form::step(F,in);rmax=std::max(rmax,std::fabs(F.orbitA));climb=std::max(climb,o.climb);g2=std::max(g2,std::fabs(o.g2-4.6f));}
     printf("  Consistent with a jump ahead, a 86 deg corner and airborne: orbit %.3f rad, climb %.2f m, extra distance %.3f m\n",rmax,climb,g2);CHECK(rmax==0&&climb==0&&g2==0);}

    // ---------------- B) ----------------
    printf("== B) stable target (stable_target.h) ==\n");
    stable::Cfg C;FILE* cs=openCsv("stable_target.csv","scenario,fps,t,phase,raw_x,raw_y,raw_z,out_x,out_y,out_z");
    // riding: the output is the raw point, bit for bit, over a random ride with whips, bumps and braking
    {stable::S s;float raw[3]={0,1,0},o[3];int diff=0;for(int i=0;i<20000;i++){raw[0]+=frand()*1.2f-.4f;raw[1]=1+.5f*std::sin(i*.9f)*frand();raw[2]+=frand()*1.5f;
        stable::step(s,C,raw,false,.016f,o);if(o[0]!=raw[0]||o[1]!=raw[1]||o[2]!=raw[2])diff++;}
     printf("  riding, 20000 steps with vertical noise and whips: %d differences from the raw point (must be 0)\n",diff);CHECK(diff==0&&s.ph==stable::Phase::Riding);}
    // scenarios at several telemetry rates
    for(int hz:{20,60}){
        float dt=1.f/hz;
        // stationary crashed bike, rattling 0.3 m / 0.15 m
        {stable::S s;float raw[3]={10,1,10},o[3];for(int i=0;i<hz*2;i++){raw[2]+=.8f*dt*0;stable::step(s,C,raw,false,dt,o);}   // riding at standstill
         float lo[3]={1e9f,1e9f,1e9f},hi[3]={-1e9f,-1e9f,-1e9f};float rawLo=1e9f,rawHi=-1e9f;
         for(int i=0;i<hz*6;i++){float t=i*dt;raw[0]=10+.30f*std::sin(t*47.f);raw[2]=10+.25f*std::sin(t*31.f+1);raw[1]=1+.15f*std::sin(t*53.f);
             auto ph=stable::step(s,C,raw,true,dt,o);if(t>1.f){for(int k=0;k<3;k++){lo[k]=std::min(lo[k],o[k]);hi[k]=std::max(hi[k],o[k]);}rawLo=std::min(rawLo,raw[0]);rawHi=std::max(rawHi,raw[0]);}
             if(cs&&i%std::max(1,hz/20)==0)fprintf(cs,"rattle,%d,%.3f,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",hz,t,int(ph),raw[0],raw[1],raw[2],o[0],o[1],o[2]);}
         float spread=std::max({hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]});
         printf("  %d Hz stationary crashed bike rattling +-0.30 m: raw spread %.2f m, stable spread %.3f m, phase %d\n",hz,rawHi-rawLo,spread,int(s.ph));
         CHECK(spread<.12f&&s.ph==stable::Phase::Settled);}
        // sliding crash: 12 m/s decaying over 2.5 s, the target stays within the dead band of the bike all the time
        {stable::S s;float raw[3]={0,1,0},o[3];float maxErr=0,maxErrV=0;float v=12;int settledAt=-1;
         for(int i=0;i<hz*6;i++){float t=i*dt;v=std::max(0.f,12.f-4.8f*t);raw[2]+=v*dt;raw[1]=1+.2f*std::sin(t*20.f)*(v>0.5f?1:0);
             auto ph=stable::step(s,C,raw,true,dt,o);float e=std::hypot(o[0]-raw[0],o[2]-raw[2]);maxErr=std::max(maxErr,e);maxErrV=std::max(maxErrV,std::fabs(o[1]-raw[1]));
             if(ph==stable::Phase::Settled&&settledAt<0)settledAt=i;
             if(cs&&i%std::max(1,hz/20)==0)fprintf(cs,"slide,%d,%.3f,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",hz,t,int(ph),raw[0],raw[1],raw[2],o[0],o[1],o[2]);}
         printf("  %d Hz sliding crash 12 m/s -> 0 in 2.5 s: largest distance target-bike %.3f m (dead band 0.35), vertical %.3f m (0.20), settled after %.2f s\n",hz,maxErr,maxErrV,settledAt<0?-1.f:settledAt*dt);
         CHECK(maxErr<=.35f+.01f&&maxErrV<=.20f+.01f&&settledAt>=0&&settledAt*dt>2.4f&&settledAt*dt<3.4f);}
        // crash -> rider up -> recovery: continuous output, back to the raw point after 1.5 s
        {stable::S s;float raw[3]={0,1,0},o[3],last[3];float maxStep=0;bool haveL=false;int ridingAt=-1;
         for(int i=0;i<hz*8;i++){float t=i*dt;bool crashed=t>=1.f&&t<3.5f;float v=t<1.f?20.f:t<3.5f?std::max(0.f,15.f-6.f*(t-1.f)):0.f;if(t>=3.5f)v=t<4.5f?0.f:8.f*(t-4.5f);raw[2]+=v*dt;
             auto ph=stable::step(s,C,raw,crashed,dt,o);if(haveL){maxStep=std::max(maxStep,std::fabs(o[2]-last[2])-v*dt);}for(int k=0;k<3;k++)last[k]=o[k];haveL=true;
             if(ph==stable::Phase::Riding&&t>3.5f&&ridingAt<0)ridingAt=i;
             if(cs&&i%std::max(1,hz/20)==0)fprintf(cs,"recovery,%d,%.3f,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",hz,t,int(ph),raw[0],raw[1],raw[2],o[0],o[1],o[2]);}
         printf("  %d Hz crash -> up: Riding again %.2f s after the flag went (blend 1.5 s + hold 0.15 s), largest jump of the output beyond the bike's own motion %.3f m\n",hz,ridingAt<0?-1.f:ridingAt*dt-3.5f,maxStep);
         CHECK(ridingAt>=0&&ridingAt*dt-3.5f>1.5f&&ridingAt*dt-3.5f<2.1f&&maxStep<.45f&&s.ph==stable::Phase::Riding);}
        // respawn: the rider is put 200 m away: no blend, no stale state
        {stable::S s;float raw[3]={0,1,0},o[3];for(int i=0;i<hz;i++)stable::step(s,C,raw,false,dt,o);
         for(int i=0;i<hz;i++){raw[2]+=.5f*dt;stable::step(s,C,raw,true,dt,o);}
         raw[0]=200;raw[2]=-300;auto ph=stable::step(s,C,raw,false,dt,o);CHECK(o[0]==200&&o[2]==-300&&s.respawns==1&&ph==stable::Phase::Riding);
         raw[0]=-500;auto ph2=stable::step(s,C,raw,true,dt,o);CHECK(o[0]==-500&&s.respawns==2&&ph2==stable::Phase::CrashDetected);}
        // invalid / missing data: nothing explodes, the last good target is held
        {stable::S s;float raw[3]={1,2,3},o[3];stable::step(s,C,raw,false,dt,o);float bad1[3]={NAN,0,0};stable::step(s,C,bad1,true,dt,o);CHECK(std::isfinite(o[0])&&o[0]==1&&o[2]==3);
         float bad2[3]={INFINITY,1,1};stable::step(s,C,bad2,false,dt,o);CHECK(o[0]==1);stable::step(s,C,raw,false,0.f,o);CHECK(std::isfinite(o[0]));stable::step(s,C,raw,false,NAN,o);CHECK(std::isfinite(o[0]));
         stable::S fresh;stable::step(fresh,C,bad1,false,dt,o);CHECK(o[0]==0&&o[1]==0&&o[2]==0);}
    }
    // random crash fuzz: always finite, always within dead band + blend of the bike, never a jump bigger than the bike's own step
    {stable::S s;float raw[3]={0,1,0},o[3];float worst=0;int nonf=0;
     for(int i=0;i<400000;i++){float dt=.01f+frand()*.09f;raw[0]+=(frand()-.5f)*3;raw[1]=1+(frand()-.5f)*1.5f;raw[2]+=(frand()-.4f)*4;if(rnd()%5000==0){raw[0]+=500;}
         bool cr=(i/700)%3==1;auto ph=stable::step(s,C,raw,cr,dt,o);if(!std::isfinite(o[0])||!std::isfinite(o[1])||!std::isfinite(o[2]))nonf++;
         if(ph!=stable::Phase::Riding)worst=std::max(worst,std::hypot(o[0]-raw[0],o[2]-raw[2]));}
     printf("  fuzz (400000 steps, random bike, crash windows, teleports): %d non-finite; largest target-to-bike distance outside Riding %.2f m\n",nonf,worst);CHECK(nonf==0);}
    if(cs)fclose(cs);

    // ---------------- C) ----------------
    printf("== C) formation policy in a simplified follower model (not the game): Dynamic vs Consistent ==\n");
    std::vector<Spec> specs;
    auto flat=[](float){return 0.f;};auto cst=[](float v){return [v](float){return v;};};auto none=[](float){return 0.f;};
    {Spec s;s.name="01 constant speed";s.T=14;s.speed=cst(22);s.yawRate=none;s.groundH=flat;specs.push_back(s);}
    {Spec s;s.name="02 acceleration";s.T=14;s.speed=[](float t){return 6.f+std::min(t,8.f)*3.f;};s.yawRate=none;s.groundH=flat;specs.push_back(s);}
    {Spec s;s.name="03 heavy braking";s.T=14;s.speed=[](float t){return t<6?28.f:std::max(2.f,28.f-14.f*(t-6));};s.yawRate=none;s.groundH=flat;specs.push_back(s);}
    {Spec s;s.name="04 jump approach (ramp ahead, no take-off in the window)";s.T=9;s.speed=cst(24);s.yawRate=none;s.groundH=flat;s.jumps={8.8f};specs.push_back(s);}
    {Spec s;s.name="05 take-off";s.T=10;s.speed=cst(24);s.yawRate=none;s.groundH=flat;s.jumps={6.f};specs.push_back(s);}
    {Spec s;s.name="06 airborne";s.T=10;s.speed=cst(24);s.yawRate=none;s.groundH=flat;s.jumps={6.f};specs.push_back(s);}
    {Spec s;s.name="07 landing";s.T=12;s.speed=cst(24);s.yawRate=none;s.groundH=flat;s.jumps={5.f};specs.push_back(s);}
    {Spec s;s.name="08 consecutive jumps";s.T=18;s.speed=cst(24);s.yawRate=none;s.groundH=flat;s.jumps={5.f,7.2f,9.4f,11.6f};specs.push_back(s);}
    {Spec s;s.name="09 rough ground";s.T=14;s.speed=cst(20);s.yawRate=none;s.groundH=flat;s.bumps=[](float t){return .12f*std::sin(t*61.f)+.08f*std::sin(t*37.f+1);};specs.push_back(s);}
    {Spec s;s.name="10 large elevation changes";s.T=16;s.speed=cst(18);s.yawRate=none;s.groundH=[](float t){return 6.f*std::sin(t*.55f);};specs.push_back(s);}
    {Spec s;s.name="11 flat corner (90 deg)";s.T=14;s.speed=cst(16);s.yawRate=[](float t){return t>5&&t<8?.52f:0.f;};s.groundH=flat;specs.push_back(s);}
    {Spec s;s.name="12 banked corner (90 deg, higher speed)";s.T=14;s.speed=cst(26);s.yawRate=[](float t){return t>5&&t<7.2f?.71f:0.f;};s.groundH=[](float t){return t>5&&t<7.2f?.5f:0.f;};specs.push_back(s);}
    {Spec s;s.name="13 whip / scrub";s.T=10;s.speed=cst(24);s.yawRate=none;s.groundH=flat;s.jumps={5.f};
     s.post=[](float t,RiderState& r){if(t>5&&t<6.3f)r.heading+=1.1f*std::sin((t-5)*4.8f);};specs.push_back(s);}
    {Spec s;s.name="14 stationary crashed bike (oscillation)";s.T=12;s.speed=[](float t){return t<4?20.f:0.f;};s.yawRate=none;s.groundH=flat;s.crashAt=4;s.crashEnd=9;s.tMetric=6.5f;
     s.post=[](float t,RiderState& r){if(t>4&&t<9){r.vx=r.vz=0;r.x+=.3f*std::sin(t*47);r.z+=.25f*std::sin(t*31);r.y+=.15f*std::sin(t*53);}};specs.push_back(s);}
    {Spec s;s.name="15 sliding crash";s.T=12;s.speed=[](float t){return t<4?20.f:std::max(0.f,20.f-8.f*(t-4));};s.yawRate=none;s.groundH=flat;s.crashAt=4;s.crashEnd=9;specs.push_back(s);}
    {Spec s;s.name="16 crash then recovery (rider rides on)";s.T=16;s.speed=[](float t){return t<4?20.f:t<7?std::max(0.f,20.f-8.f*(t-4)):t<8.5f?0.f:std::min(18.f,6.f*(t-8.5f));};s.yawRate=none;s.groundH=flat;s.crashAt=4;s.crashEnd=8.4f;specs.push_back(s);}
    {Spec s;s.name="17 respawn (rider put 80 m back)";s.T=14;s.speed=cst(20);s.yawRate=none;s.groundH=flat;s.crashAt=4;s.crashEnd=5;
     s.post=[](float t,RiderState& r){if(t>=5)r.z-=80.f;};specs.push_back(s);}
    {Spec s;s.name="18 rider switching (new rider 60 m away at 6 s)";s.T=14;s.speed=cst(20);s.yawRate=none;s.groundH=flat;
     s.post=[](float t,RiderState& r){if(t>=6){r.x+=35.f;r.z-=50.f;}};specs.push_back(s);}
    {Spec s;s.name="19 target loss (rider frozen 2 s)";s.T=14;s.speed=cst(20);s.yawRate=none;s.groundH=flat;
     s.post=[](float t,RiderState& r){if(t>6&&t<8){r.vx=r.vz=0;r.z-= (t-6)*20.f;}else if(t>=8){r.z-=40.f;}};specs.push_back(s);}
    {Spec s;s.name="20 frame rates (jump + corner)";s.T=16;s.speed=cst(22);s.yawRate=[](float t){return t>10&&t<12.5f?.62f:0.f;};s.groundH=flat;s.jumps={5.f,6.2f};specs.push_back(s);}

    FILE* cc=openCsv("follow_compare.csv","scenario,style,dist_err_mean_m,dist_err_max_m,lat_rms_m,lat_max_m,vert_rms_m,min_sep_m,cam_rate_max_rad_s,cam_rate_p95_rad_s,jitter_acc_rms,overshoot_m,orbit_max_deg,climb_max_m");
    FILE* tr=openCsv("follow_traces.csv","scenario_style,fps,t,behind_m,lateral_m,height_over_rider_m,distance_m,rider_x,rider_z,orbit_deg,jump_prep,climb_m");
    printf("  (distance error = distance behind the rider's heading vs the pilot's 4.6 m; lateral error vs 0 m; heights vs the wanted height)\n");
    printf("  %-58s %-10s %7s %7s %7s %7s %6s %6s %6s %6s %7s\n","scenario","style","dist~","distMax","latRMS","latMax","minSep","camMax","cam95","jitter","orbit°");
    struct Pair{Metrics d,c;};std::vector<Pair> res;
    for(auto& sp:specs){Path p=build(sp);Pair pr;
        for(int st=0;st<2;st++){auto style=st?form::Style::Dynamic:form::Style::Consistent;char tag[96];snprintf(tag,96,"%s|%s",sp.name.c_str(),st?"dynamic":"consistent");
            Metrics m=run(p,style,1.f,0.f,0.f,60,p.tMetric,tr,tag);(st?pr.d:pr.c)=m;
            printf("  %-58s %-10s %7.2f %7.2f %7.2f %7.2f %6.1f %6.2f %6.2f %6.2f %7.0f\n",sp.name.c_str(),st?"Dynamic":"Consistent",m.distMean,m.distMax,m.latRms,m.latMax,m.minSep,m.camMax,m.cam95,m.jitter,m.orbitMax*57.3f);
            if(cc)fprintf(cc,"%s,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.1f,%.2f\n",sp.name.c_str(),st?"dynamic":"consistent",m.distMean,m.distMax,m.latRms,m.latMax,m.vertRms,m.minSep,m.camMax,m.cam95,m.jitter,m.overshoot,m.orbitMax*57.3f,m.climbMax);
            CHECK(std::isfinite(m.distMax)&&std::isfinite(m.latMax)&&std::isfinite(m.camMax)&&m.n>100);}
        res.push_back(pr);
        // crash scenarios again with the production stable target (stable_target.h) in front of the follower
        if(sp.crashAt>=0&&sp.name.compare(0,2,"17")!=0){
            for(int st=0;st<2;st++){auto style=st?form::Style::Dynamic:form::Style::Consistent;char tag[96];snprintf(tag,96,"%s|%s+stable",sp.name.c_str(),st?"dynamic":"consistent");
                Metrics m=run(p,style,1.f,0.f,0.f,60,p.tMetric,tr,tag,false,true);const Metrics& raw=st?pr.d:pr.c;
                printf("  %-58s %-10s %7.2f %7.2f %7.2f %7.2f %6.1f %6.2f %6.2f %6.2f %7.0f   (with the stable target; raw camera rate %.2f, jitter %.2f)\n",sp.name.c_str(),st?"Dyn+stab":"Cons+stab",m.distMean,m.distMax,m.latRms,m.latMax,m.minSep,m.camMax,m.cam95,m.jitter,m.orbitMax*57.3f,raw.camMax,raw.jitter);
                if(cc)fprintf(cc,"%s,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.1f,%.2f\n",sp.name.c_str(),st?"dynamic+stable":"consistent+stable",m.distMean,m.distMax,m.latRms,m.latMax,m.vertRms,m.minSep,m.camMax,m.cam95,m.jitter,m.overshoot,m.orbitMax*57.3f,m.climbMax);
                if(sp.name.compare(0,2,"14")==0){CHECK(m.camMax<raw.camMax*.6f);CHECK(m.jitter<raw.jitter*.6f);}
                CHECK(std::isfinite(m.camMax));}}}
    // what Consistent promises: no orbit, no extra climb, never a bigger lateral position error than Dynamic (apart from physical lag, which both have)
    for(size_t i=0;i<specs.size();i++){CHECK(res[i].c.orbitMax==0&&res[i].c.climbMax==0);}
    // the scenarios Dynamic changes the formation in (jump, corner): Consistent keeps the lateral position and the distance much closer
    for(int i:{3,4,5,6,7,10,11,12}){const char* n=specs[i].name.c_str();
        printf("  %-52s lateral max %.2f m (Dynamic) -> %.2f m (Consistent), distance error max %.2f -> %.2f m\n",n,res[i].d.latMax,res[i].c.latMax,res[i].d.distMax,res[i].c.distMax);
        CHECK(res[i].c.latMax<=res[i].d.latMax+.05f);}
    CHECK(res[7].c.latMax<res[7].d.latMax*.6f);CHECK(res[10].c.latMax<res[10].d.latMax*.7f);
    // frame-rate independence of the policy: same scenario at 30 / 60 / 144 fps and with stalls, same result within a small margin
    {Path p=build(specs[19]);float lat[4],dist[4];int k=0;const int fp[]={30,60,144,0};
     for(int f:fp){Metrics m=run(p,form::Style::Consistent,1.f,0.f,0.f,f?f:60,2.f,nullptr,"",f==0);lat[k]=m.latMax;dist[k]=m.distMax;k++;}
     printf("  frame rates (Consistent, jump + corner): lateral max %.2f / %.2f / %.2f / stall %.2f m, distance error max %.2f / %.2f / %.2f / stall %.2f m\n",lat[0],lat[1],lat[2],lat[3],dist[0],dist[1],dist[2],dist[3]);
     for(int i=0;i<4;i++){CHECK(std::fabs(lat[i]-lat[1])<.6f);CHECK(std::fabs(dist[i]-dist[1])<.9f);}
     Path q=build(specs[7]);float a=0,b=0;{Metrics m=run(q,form::Style::Dynamic,1.f,0.f,0.f,30,2.f,nullptr,"");a=m.latMax;}{Metrics m=run(q,form::Style::Dynamic,1.f,0.f,0.f,144,2.f,nullptr,"");b=m.latMax;}
     printf("  frame rates (Dynamic, consecutive jumps): lateral max %.2f m at 30 fps, %.2f m at 144 fps\n",a,b);CHECK(std::fabs(a-b)<1.2f);}
    // the pilot's offsets are kept in Consistent: a chosen side offset of 3 m and a distance factor of 1.6
    {Path p=build(specs[7]);Metrics m=run(p,form::Style::Consistent,1.6f,3.f,0.f,60,2.5f,nullptr,"");
     printf("  Consistent with offSide 3 m, distance x1.6 over consecutive jumps: lateral error vs the chosen 3 m: max %.2f m, distance error max %.2f m (wanted %.1f m)\n",m.latMax,m.distMax,4.6f*1.6f);CHECK(m.latMax<1.6f&&m.distMax<2.2f);}
    if(cc)fclose(cc);if(tr)fclose(tr);
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"follow test ok\n");return bad!=0;
}
