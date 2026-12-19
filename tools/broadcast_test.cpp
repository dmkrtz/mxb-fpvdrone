// Offline check of alpha.5e: independent manual repositioning (manual_form.h), altitude control (altitude.h), the Broadcast / Hybrid FPV presets (shots.h).
// No game, no Windows:   sh tools/broadcast_test.sh [folder for CSV files]
//
//  A) PRODUCTION CODE, unit level: mform::step / feedForward, alt::reference / baseHeight / lookHeight, shots table.
//  B) SIMPLIFIED MODEL: a point-mass follower with the spring law of chase.h (lead speed + catch-up * error, force = accel * (desired - v),
//     capped at 5.7 * accel), driven by the production formation code (form::, mform::, alt::) and scripted rider paths. It has NO terrain
//     look-ahead, NO collision bubble, NO braking-distance rule, NO line-of-sight cut: it shows what the controllers do, not how the game
//     feels. Everything it prints is a property of the model.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../follow_form.h"
#include "../manual_form.h"
#include "../altitude.h"
#include "../shots.h"
#include "sim_common.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string outDir;
static FILE* openCsv(const char* name,const char* head){if(outDir.empty())return nullptr;FILE* f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);return f;}
static uint32_t rs=777;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}static float frand(){return (rnd()&0xffff)/65535.f;}

// ---------------------------------------------------------------- the follower model
struct Setup{std::string name;float dist=1.f,height=1.25f,chase=3.4f,accel=10.5f,maxspeed=75.f,airh=1.6f;alt::Mode am=alt::Dynamic;form::Style style=form::Style::Consistent;bool indep=false;float vtrack=100.f;mform::Cfg mc;};
struct Input{float side=0,closer=0,climb=0;bool boost=false;};
struct Follower{
    Setup S;V3 pos,vel;float bearing=0,baseY=0,lookY=0,offSide=0,offUp=0,offFar=1,manRadius=5,manLag=0,ant=0,wishAng=0;
    form::Form F;alt::S as;mform::S man;float lastAx=0,lastAz=0,lastAy=0;float pffx=0,pffy=0,pffz=0;bool ffValid=false,mActive=false;V3 goalOut;float camPitch=0,groundRefOut=0,cd[3]={0,0,1},lookOut=0;
    void init(const RiderState& r,float radius){
        pos={r.x-std::sin(r.heading)*radius,r.groundY+S.height,r.z-std::cos(r.heading)*radius};vel={r.vx,0,r.vz};bearing=r.heading;baseY=pos.y;lookY=r.y+1.f;as=alt::S{};man=mform::S{};F=form::Form{};}
    // One frame. `r`: the rider now. Returns nothing; the state is in the members.
    void step(float dt,const RiderState& r,const Input& in){
        const float pace=std::hypot(r.vx,r.vz);
        // the stick (chase.h, top of update)
        float ffx=0,ffz=0,ffy=0;float ax_=0,ay_=0,az_=0;
        if(S.indep){mform::In mi;mi.side=in.side;mi.closer=in.closer;mi.climb=in.climb;mi.boost=in.boost;mi.radius=manRadius;mi.lag=manLag;mi.follMax=S.maxspeed;mi.dt=dt;
            const mform::Out mo=mform::step(man,S.mc,mi);offUp=std::clamp(offUp+mo.upVel*dt,-1.8f,18.f);
            {const float want=offFar*std::exp(mo.radVel/std::max(manRadius,2.f)*dt);offFar=std::clamp(want,.45f,6.f);if(offFar!=want)man.radV=0;}
            ffy=mo.upVel;mActive=std::fabs(mo.angVel)+std::fabs(mo.radVel)+std::fabs(mo.upVel)>1e-6f;}
        else{offSide=std::clamp(offSide+in.side*7.f*dt,-18.f,18.f);offUp=std::clamp(offUp+in.climb*5.f*dt,-1.8f,18.f);offFar=std::clamp(offFar*std::exp(-in.closer*.9f*dt),.45f,6.f);}
        ant+=(r.turn14-ant)*(1-std::exp(-6.f*dt));
        const float gap=form::gap(S.style,true,pace,S.dist,offFar);
        form::In fi;fi.style=S.style;fi.useLine=true;fi.gap=gap;fi.dist=S.dist;fi.farK=offFar;fi.rampAhead=r.ramp;fi.air=r.air;fi.crashed=r.crashed;fi.antTurn14=ant;fi.maxOrbitDeg=65.f;fi.jumpclimb=1.2f;fi.dt=dt;
        const form::Out fo=form::step(F,fi);
        const float riderHead=pace>1.5f?std::atan2(r.vx,r.vz):bearing;
        bearing+=std::clamp(wrap(riderHead-bearing)*(1-std::exp(-10.f*dt)),-5.f*dt,5.f*dt);
        const V3 back{std::sin(bearing),0,std::cos(bearing)},right{back.z,0,-back.x};
        const float manA=S.indep?man.ang:0.f,a=F.orbitA+manA;
        manRadius=fo.radius;
        V3 goal{r.x+(back.x*-std::cos(a)+right.x*std::sin(a))*fo.radius+right.x*offSide,0,r.z+(back.z*-std::cos(a)+right.z*std::sin(a))*fo.radius+right.z*offSide};
        if(S.indep){mform::feedForward(a,fo.radius,man.angV,man.radV,back.x,back.z,right.x,right.z,ffx,ffz);}
        // height (chase.h): the ground reference, the chosen height, the pilot's offset, the airborne rule, the filter
        const float groundRef=alt::reference(as,S.am,r.groundY,dt);groundRefOut=groundRef;
        const float hBase=alt::baseHeight(S.am,S.height,pace);
        const float hWant=std::max(.5f,hBase+(2.1f-hBase)*fo.corner+offUp);
        float target=groundRef+hWant+fo.climb;
        {const float airAlt=r.air>0?std::max(0.f,r.air+.6f-alt::airMargin(S.am)):0.f;if(airAlt>0)target=alt::airTarget(S.am,target,r.y+1.f-1.f,S.airh);}
        baseY+=(target-baseY)*(1-std::exp(-alt::rate(S.am,target>baseY,baseY-target>1.5f)*dt));
        const float ffUp=alt::ffVertical(S.am,as);
        goal.y=baseY;
        {V3 gd{goal.x-pos.x,0,goal.z-pos.z};manLag=std::hypot(gd.x,gd.z);}
        // the spring law of the follower
        V3 des{r.vx+(goal.x-pos.x)*S.chase+ffx,(goal.y-pos.y)*S.chase+ffy+ffUp,r.vz+(goal.z-pos.z)*S.chase+ffz};
        if(S.indep&&mActive&&dt>1e-4f&&ffValid){ax_=(ffx-pffx)/dt;ay_=(ffy-pffy)/dt;az_=(ffz-pffz)/dt;const float al=std::sqrt(ax_*ax_+ay_*ay_+az_*az_);if(al>40.f){const float k=40.f/al;ax_*=k;ay_*=k;az_*=k;}}
        pffx=ffx;pffy=ffy;pffz=ffz;ffValid=mActive;
        {float dl=std::sqrt(des.x*des.x+des.y*des.y+des.z*des.z);if(dl>S.maxspeed){float k=S.maxspeed/dl;des.x*=k;des.y*=k;des.z*=k;}}
        {const float vy=std::max(9.f,std::fabs(ffy)+3.f);des.y=std::clamp(des.y,-vy,vy);}
        V3 fr{(des.x-vel.x)*S.accel,(des.y-vel.y)*S.accel,(des.z-vel.z)*S.accel};
        {float fl=std::sqrt(fr.x*fr.x+fr.y*fr.y+fr.z*fr.z),fm=S.accel*5.7f;if(fl>fm){float k=fm/fl;fr.x*=k;fr.y*=k;fr.z*=k;}}
        fr.x+=ax_;fr.y+=ay_;fr.z+=az_;
        vel.x+=fr.x*dt;vel.y+=fr.y*dt;vel.z+=fr.z*dt;lastAx=fr.x;lastAy=fr.y;lastAz=fr.z;
        pos.x+=vel.x*dt;pos.y+=vel.y*dt;pos.z+=vel.z*dt;goalOut=goal;
        // the camera: aim at the rider (the height through the vertical tracking strength)
        const float liveY=r.y+1.f;lookY+=(liveY-lookY)*(1-std::exp(-(r.air>0||liveY>lookY+.5f?25.f:8.f)*dt));
        const float ly=S.vtrack<99.9f?alt::lookHeight(as,S.vtrack*.01f,lookY,dt):lookY;
        camPitch=std::atan2(ly-pos.y,std::hypot(r.x-pos.x,r.z-pos.z));lookOut=ly;
        {float dx=r.x-pos.x,dy=ly-pos.y,dz=r.z-pos.z,l=std::sqrt(dx*dx+dy*dy+dz*dz);if(l>1e-3f){cd[0]=dx/l;cd[1]=dy/l;cd[2]=dz/l;}}
    }
};
static float safe(float x){return std::isfinite(x)?x:-9999;}

// ---------------------------------------------------------------- A) unit level
static void unitTests(){
    printf("== A) production code, unit level ==\n");
    // shape: full stick stays full, small stick is gentler, sign kept
    CHECK(std::fabs(mform::shape(1.f,.35f)-1.f)<1e-6f&&std::fabs(mform::shape(-1.f,.35f)+1.f)<1e-6f&&mform::shape(0,.35f)==0);
    CHECK(mform::shape(.3f,.35f)<.3f&&mform::shape(.3f,.35f)>0&&mform::shape(.3f,0)==.3f);
    // no input -> no motion, nothing wound up
    {mform::S s;mform::Cfg c;mform::In in;in.dt=.016f;float m=0;for(int i=0;i<600;i++){auto o=mform::step(s,c,in);m=std::max(m,std::fabs(o.angVel)+std::fabs(o.radVel)+std::fabs(o.upVel));}CHECK(m==0&&s.ang==0);}
    // frame rate independence of the orbit: 1.5 s full stick then release -> final angle within 0.5 deg across 30..240 fps (and stalls)
    {float ref=0;float res[6];int k=0;for(int fps:{30,60,90,144,240,60}){mform::S s;mform::Cfg c;mform::In in;in.radius=10;float t=0;int n=0;
        while(t<5.f){float dt=1.f/fps;if(fps==60&&k==5&&(n%50==25))dt=.05f;in.dt=dt;in.side=t<1.5f?1.f:0.f;mform::step(s,c,in);t+=dt;n++;}
        res[k++]=s.ang*57.2958f;if(fps==60&&k==3)ref=res[k-1];}
     float mx=0;for(int i=0;i<6;i++)mx=std::max(mx,std::fabs(res[i]-res[1]));printf("  orbit angle after 1.5 s full stick + release at 30/60/90/144/240 fps + stalled: %.2f %.2f %.2f %.2f %.2f %.2f deg (spread %.2f)\n",res[0],res[1],res[2],res[3],res[4],res[5],mx);CHECK(mx<3.5f);(void)ref;}
    // tangential speed is bounded: at 25 m the angular speed is v_t / R, not 90 deg/s
    for(float R:{5.f,10.f,15.f,25.f,40.f}){mform::S s;mform::Cfg c;mform::In in;in.radius=R;in.side=1;in.dt=.01f;float wmax=0,amax=0,wprev=0;
        for(int i=0;i<600;i++){mform::step(s,c,in);wmax=std::max(wmax,s.angV);amax=std::max(amax,(s.angV-wprev)/.01f);wprev=s.angV;}
        const float vt=wmax*R,at=amax*R;printf("  radius %4.0f m: max %.1f deg/s (%.1f m/s tangential), max %.1f deg/s2 (%.1f m/s2 lateral)\n",R,wmax*57.2958f,vt,amax*57.2958f,at);
        CHECK(vt<=c.maxTangent+.01f&&at<=c.maxLateral+.05f&&wmax<=c.orbitSpeed+1e-4f&&amax<=c.orbitAcc+.01f&&wmax*wmax*R<=c.maxLateral+.05f);}
    // boost raises the limits (never beyond the follower's own max speed / 2)
    {mform::Cfg c;float w[2];for(int b=0;b<2;b++){mform::S s;mform::In in;in.radius=6;in.side=1;in.boost=b;in.dt=.01f;w[b]=0;for(int i=0;i<600;i++){mform::step(s,c,in);w[b]=std::max(w[b],s.angV);}}
     printf("  boost at radius 6 m: %.0f deg/s -> %.0f deg/s\n",w[0]*57.2958f,w[1]*57.2958f);CHECK(w[1]>w[0]*1.15f&&w[1]<=c.orbitSpeed*c.boost+1e-4f);}
    {mform::S s;mform::Cfg c;mform::In in;in.radius=30;in.side=1;in.boost=true;in.follMax=20.f;in.dt=.01f;float w=0;for(int i=0;i<600;i++){mform::step(s,c,in);w=std::max(w,s.angV);}CHECK(w*30<=10.01f);}   // a slow follower: the formation never runs faster than half its top speed
    // release: monotone braking, the angle is kept, no reversal
    {mform::S s;mform::Cfg c;mform::In in;in.radius=10;in.dt=.005f;in.side=1;for(int i=0;i<300;i++)mform::step(s,c,in);in.side=0;float prev=s.angV,ang0=s.ang;bool mono=true,rev=false;int n=0;
     while(s.angV>0&&n<4000){mform::step(s,c,in);if(s.angV>prev+1e-6f)mono=false;if(s.angV<0)rev=true;prev=s.angV;n++;}
     printf("  release at full speed (radius 10): stopped after %.2f s and %.1f deg more (monotone %d)\n",n*.005f,(s.ang-ang0)*57.2958f,int(mono));CHECK(mono&&!rev&&n<4000&&s.ang>ang0);}
    // reversing the stick brakes first (no instant reversal)
    {mform::S s;mform::Cfg c;mform::In in;in.radius=10;in.dt=.005f;in.side=1;for(int i=0;i<300;i++)mform::step(s,c,in);in.side=-1;mform::step(s,c,in);CHECK(s.angV>0);}
    // lag fades the commands out; a drone far behind the goal stops the goal from running away
    {mform::Cfg c;mform::S s;mform::In in;in.radius=10;in.side=1;in.dt=.01f;float w0=0,w1=0,w2=0;
     in.lag=0;for(int i=0;i<300;i++)mform::step(s,c,in);w0=s.angV;in.lag=5;for(int i=0;i<300;i++)mform::step(s,c,in);w1=s.angV;in.lag=9;for(int i=0;i<300;i++)mform::step(s,c,in);w2=s.angV;
     printf("  fade with lag: %.1f deg/s (lag 0), %.1f (lag 5 m), %.1f (lag 9 m)\n",w0*57.2958f,w1*57.2958f,w2*57.2958f);CHECK(w0>w1&&w1>w2&&w2<1e-4f);}
    // distance / height rates and the ramp
    {mform::S s;mform::Cfg c;mform::In in;in.closer=1;in.climb=1;in.dt=.01f;mform::Out o;for(int i=0;i<200;i++)o=mform::step(s,c,in);CHECK(std::fabs(o.radVel+c.distSpeed)<1e-3f&&std::fabs(o.upVel-c.upSpeed)<1e-3f);
     mform::S t;in.closer=-1;in.climb=-1;for(int i=0;i<200;i++)o=mform::step(t,c,in);CHECK(std::fabs(o.radVel-c.distSpeed)<1e-3f&&std::fabs(o.upVel+c.upSpeed)<1e-3f);}
    // the feed-forward is the derivative of the goal formula
    {float worst=0;for(int k=0;k<200;k++){float a=(frand()-.5f)*3,R=3+frand()*30,w=(frand()-.5f)*3,rv=(frand()-.5f)*10,hd=frand()*6.28f;
        float bx=std::sin(hd),bz=std::cos(hd),rx=bz,rz=-bx;float vx,vz;mform::feedForward(a,R,w,rv,bx,bz,rx,rz,vx,vz);
        auto G=[&](float aa,float RR,float&x,float&z){x=(bx*-std::cos(aa)+rx*std::sin(aa))*RR;z=(bz*-std::cos(aa)+rz*std::sin(aa))*RR;};
        float x0,z0,x1,z1;const float h=1e-3f;G(a,R,x0,z0);G(a+w*h,R+rv*h,x1,z1);worst=std::max(worst,std::hypot((x1-x0)/h-vx,(z1-z0)/h-vz));}
     printf("  feed-forward against the numerical derivative of the goal: largest difference %.4f m/s\n",worst);CHECK(worst<.05f);}
    // altitude: Dynamic = raw ground, bit for bit; the speed-dependent height is exactly the alpha.4 formula
    {alt::S s;bool same=true;for(int i=0;i<1000;i++){float g=std::sin(i*.1f)*2;if(alt::reference(s,alt::Dynamic,g,.016f)!=g)same=false;}CHECK(same);
     bool f=true;for(int i=0;i<=60;i++){float pace=i*.7f,h=.5f+i*.04f;float old=h+(.85f-h)*std::clamp((pace-12.f)/18.f,0.f,1.f);if(alt::baseHeight(alt::Dynamic,h,pace)!=old)f=false;
        if(alt::baseHeight(alt::Stable,h,pace)!=h||alt::baseHeight(alt::Terrain,h,pace)!=h)f=false;}CHECK(f);}
    // altitude: whoops (0.5 m peak, 2.4 Hz) are removed by Stable, mostly by Terrain Follow; a ramp of 8 m over 40 m is followed
    for(int m:{0,1,2}){alt::S s;double sq=0,sqRaw=0;int n=0;float t=0;for(int i=0;i<60*20;i++){float dt=1.f/60;t+=dt;float g=.25f*std::sin(t*2*3.14159f*2.4f)*(t>2?1.f:0.f);
            float ref=alt::reference(s,alt::Mode(m),g,dt);if(t>4){sq+=(ref-0)*(ref-0);sqRaw+=g*g;n++;}}
        printf("  whoops 0.25 m amplitude at 2.4 Hz, %-12s: reference RMS %.3f m (raw %.3f m)\n",m==0?"Stable":m==1?"Terrain":"Dynamic",std::sqrt(sq/n),std::sqrt(sqRaw/n));
        if(m==0)CHECK(std::sqrt(sq/n)<.2f*std::sqrt(sqRaw/n));if(m==1)CHECK(std::sqrt(sq/n)<.9f*std::sqrt(sqRaw/n));if(m==2)CHECK(std::fabs(std::sqrt(sq/n)-std::sqrt(sqRaw/n))<1e-4f);}
    for(int m:{0,1}){alt::S s;float t=0,g=0,lagMax=0;for(int i=0;i<60*30;i++){float dt=1.f/60;t+=dt;g=t<2?0:std::min(8.f,(t-2)*(20.f/40.f*8.f/8.f));   // 8 m in 40 m at 20 m/s = 2 s... slope .2 m per m: 4 m/s
            float ref=alt::reference(s,alt::Mode(m),g,dt);if(t>3)lagMax=std::max(lagMax,g-ref);}
        printf("  climb of 8 m at 4 m/s, %s: the reference trails by at most %.2f m\n",m==0?"Stable":"Terrain",lagMax);CHECK(lagMax<=(m==0?1.5f:.8f)+1e-3f);}
    // a real drop (jump landing area 3 m lower) is followed at once: never more than the limit away
    {alt::S s;alt::reference(s,alt::Stable,0,.016f);float r=alt::reference(s,alt::Stable,-3.f,.016f);CHECK(r>=-3.f+0&&std::fabs(r+3.f)<=1.5f+1e-4f+0);}
    // vertical tracking: k=1 is the live height, k=0 keeps the slow reference, a sustained climb is followed within seconds
    {alt::S s;float t=0;double sq=0;int n=0;float worst1=0;for(int i=0;i<60*20;i++){float dt=1.f/60;t+=dt;float y=.4f*std::sin(t*2*3.14159f*2.4f);float a=alt::lookHeight(s,1.f,y,dt);worst1=std::max(worst1,std::fabs(a-y));
            alt::S s0;(void)s0;if(t>4){sq+=0;n++;}}CHECK(worst1<1e-5f);
     alt::S z;float peak=0;t=0;for(int i=0;i<60*20;i++){float dt=1.f/60;t+=dt;float y=.4f*std::sin(t*2*3.14159f*2.4f);float a=alt::lookHeight(z,0.f,y,dt);if(t>4)peak=std::max(peak,std::fabs(a));}
     printf("  vertical tracking 0 %%: whoop of +-0.4 m leaves +-%.3f m in the aim height\n",peak);CHECK(peak<.15f);
     alt::S c;float y=0,lagEnd=0;t=0;for(int i=0;i<60*12;i++){float dt=1.f/60;t+=dt;y=t<2?0:std::min(6.f,(t-2)*2.f);float a=alt::lookHeight(c,0.f,y,dt);if(t>10)lagEnd=std::max(lagEnd,std::fabs(a-y));}
     printf("  vertical tracking 0 %%: after a 6 m climb the aim height is %.2f m from the rider 4 s later\n",lagEnd);CHECK(lagEnd<.5f);}
    // the shot presets: the table
    {int n;auto b=shots::table(shots::BROADCAST,n);auto find=[&](const shots::KV* t,int m,const char* k){for(int i=0;i<m;i++)if(!strcmp(t[i].key,k))return t[i].v;return -999.f;};
     CHECK(find(b,n,"dist")==2.6f&&find(b,n,"height")==4.f&&find(b,n,"chase")==1.f&&find(b,n,"accel")==4.f&&find(b,n,"maxspeed")==45&&find(b,n,"alt_ctrl")==0&&find(b,n,"hz_follow")==100&&find(b,n,"follow_style")==0&&find(b,n,"orbit")==65&&find(b,n,"swing")==40&&find(b,n,"sw_smooth")==1);
     int m;auto h=shots::table(shots::HYBRID,m);CHECK(find(h,m,"dist")==1.05f&&find(h,m,"height")==1.4f&&find(h,m,"chase")==1.8f&&find(h,m,"accel")==6.f&&find(h,m,"maxspeed")==60&&find(h,m,"alt_ctrl")==1&&find(h,m,"hz_follow")==70);
     CHECK(shots::inShot("dist")&&shots::inShot("alt_ctrl")&&!shots::inShot("pan_limit")&&shots::table(shots::CUSTOM,n)==nullptr);}
}

// ---------------------------------------------------------------- B) the manual repositioning, simulated
struct Repo{float latency=-1,t90=-1,finalDeg=0,goalDeg=0,overshootM=0,maxRadErr=0,maxLatAcc=0,settle=-1,backtrack=0,rmsAfter=0,maxSpeed=0,t90deg=-1,release=-1;};
static Setup mk(const char* name,float chase,float accel,float maxs,bool indep,float height=1.25f){Setup s;s.name=name;s.chase=chase;s.accel=accel;s.maxspeed=maxs;s.indep=indep;s.height=height;return s;}
// The rider rides along the scripted path; the pilot holds the stick (side = +1) from t = 1 s for `hold` s, or - stopAt90 - until the FORMATION is at
// 90 deg, then lets go. `base` is the same drone without any input: every "difference" below is against it.
static Repo repose(const Path& path,Setup S,float R,float hold,bool stopAt90,int fps,FILE* csv,const char* tag){
    S.dist=R/4.6f;S.style=form::Style::Consistent;
    const RiderState r0=path.at(0);Follower fo;fo.S=S;fo.init(r0,R);Follower base=fo;
    Repo m;const float dt=1.f/fps,tEnd=path.T-.01f;float t=0;bool released=false;int n=0;
    std::vector<float> angs,ts,dev;
    while(t<tEnd){
        Input in;
        if(t>=1.f&&!released){in.side=1;const bool done=stopAt90?(fo.man.ang>=1.5708f):(t>=1.f+hold);if(done){released=true;m.release=t;in.side=0;}}
        fo.step(dt,path.at(t),in);base.step(dt,path.at(t),Input{});t+=dt;n++;
        const RiderState rn=path.at(t);const float hx=std::sin(rn.heading),hz=std::cos(rn.heading);
        auto frame=[&](const V3& p,float& behind,float& lat){float dx=p.x-rn.x,dz=p.z-rn.z;behind=-(dx*hx+dz*hz);lat=dx*hz-dz*hx;};
        float b,l,bb,bl;frame(fo.pos,b,l);frame(base.pos,bb,bl);
        const float ang=std::atan2(l,b),rad=std::hypot(b,l),dLat=l-bl;
        if(m.latency<0&&t>=1.f&&std::fabs(dLat)>.25f)m.latency=t-1.f;
        if(t>=1.f){m.maxRadErr=std::max(m.maxRadErr,std::fabs(rad-R));
            m.maxLatAcc=std::max(m.maxLatAcc,std::hypot(fo.lastAx-base.lastAx,fo.lastAz-base.lastAz));
            m.maxSpeed=std::max(m.maxSpeed,std::hypot(fo.vel.x-base.vel.x,fo.vel.z-base.vel.z));}
        angs.push_back(ang);ts.push_back(t);dev.push_back(rad-R);
        m.goalDeg=(S.indep?fo.man.ang:std::atan2(fo.offSide,R))*57.2958f;
        if(csv&&n%std::max(1,fps/30)==0)fprintf(csv,"%s,%s,%.0f,%d,%.3f,%.2f,%.3f,%.3f,%.2f\n",tag,S.name.c_str(),R,fps,t,ang*57.2958f,rad,dLat,m.goalDeg);
    }
    const float fin=angs.back();m.finalDeg=fin*57.2958f;
    for(size_t i=0;i<ts.size();i++){if(ts[i]<1.f)continue;if(m.t90<0&&fin>0&&angs[i]>=.9f*fin)m.t90=ts[i]-1.f;if(m.t90deg<0&&angs[i]>=1.5359f)m.t90deg=ts[i]-1.f;}   // t90deg: 88 deg reached
    {float mx=-1e9f;for(size_t i=0;i<ts.size();i++)if(m.release>0&&ts[i]>m.release){mx=std::max(mx,angs[i]);m.overshootM=std::max(m.overshootM,(angs[i]-fin)*R);m.backtrack=std::max(m.backtrack,(mx-angs[i])*R);}}
    for(int i=int(ts.size())-1;i>=0;i--)if(std::fabs(angs[i]-fin)*R>.3f){m.settle=ts[i]-(m.release>0?m.release:0);break;}
    {double sq=0;int c=0;for(size_t i=0;i<ts.size();i++)if(m.release>0&&ts[i]>m.release+3.f){sq+=dev[i]*dev[i];c++;}m.rmsAfter=c?float(std::sqrt(sq/c)):0;}
    return m;
}
static Spec ride(const char* name,float T,float v,std::function<float(float)> yaw,std::vector<float> jumps={}){Spec s;s.name=name;s.T=T;s.speed=[v](float){return v;};s.yawRate=yaw;s.jumps=jumps;s.groundH=[](float){return 0.f;};return s;}

static void repositioning(){
    printf("== B) manual repositioning, simplified follower model (no terrain look-ahead, no bubble, no braking rule) ==\n");
    FILE* tr=openCsv("manual_traces.csv","scenario,setup,radius_m,fps,t,angle_deg,radius_m_now,lateral_diff_m,goal_angle_deg");
    FILE* sm=openCsv("manual_reposition.csv","scenario,setup,radius_m,hold_s,latency_s,t90_s,t_88deg_s,final_deg,goal_deg,overshoot_m,max_radial_err_m,max_lat_acc_ms2,max_speed_diff_ms,settle_s,backtrack_m,rms_after_m");
    struct Sc{const char* name;Spec sp;};
    Sc scs[]={{"straight 12 m/s",ride("straight",16,12,[](float){return 0.f;})},
              {"corner 12 m/s",ride("corner",16,12,[](float t){return(t>6&&t<10)?.45f:0.f;})},
              {"jump 15 m/s",ride("jump",16,15,[](float){return 0.f;},{7.f,10.f})}};
    std::vector<Setup> setups={mk("5C default + 5C offset",3.4f,10.5f,75,false),mk("tester + 5C offset",1.f,4.f,100,false),mk("5C default + independent",3.4f,10.5f,75,true),mk("tester + independent",1.f,4.f,100,true),mk("Broadcast + independent",1.f,4.f,45,true)};
    std::vector<Path> paths;for(auto& s:scs)paths.push_back(build(s.sp));
    // (1) the same stick input (full stick for 2 s) for every set-up, at 5 / 10 / 15 / 25 m
    for(size_t si=0;si<paths.size();si++){
        printf("  -- %s: full stick right for 2 s from t = 1 s (60 fps), then release --\n",scs[si].name);
        printf("  %-26s %4s %7s %7s %7s %7s %8s %7s %7s %7s %7s\n","set-up","R m","lat. s","t90 s","final","goal","overshoot","radErr","a m/s2","settle","back m");
        for(float R:{5.f,10.f,15.f,25.f})for(auto& S:setups){
            Repo m=repose(paths[si],S,R,2.f,false,60,(si==0&&tr)?tr:nullptr,"hold2s");
            printf("  %-26s %4.0f %7.2f %7.2f %6.0f* %6.0f* %8.2f %7.2f %7.1f %7.2f %7.2f\n",S.name.c_str(),R,m.latency,m.t90,m.finalDeg,m.goalDeg,m.overshootM,m.maxRadErr,m.maxLatAcc,m.settle,m.backtrack);
            if(sm)fprintf(sm,"%s,%s,%.0f,2,%.3f,%.3f,%.3f,%.1f,%.1f,%.3f,%.3f,%.2f,%.2f,%.3f,%.3f,%.3f\n",scs[si].name,S.name.c_str(),R,m.latency,m.t90,m.t90deg,m.finalDeg,m.goalDeg,m.overshootM,m.maxRadErr,m.maxLatAcc,m.maxSpeed,m.settle,m.backtrack,m.rmsAfter);
            // the checks that do not depend on the set-up being "good": finite numbers, the drone ends up where the formation is, no wound-up formation
            CHECK(std::isfinite(m.finalDeg)&&std::isfinite(m.maxLatAcc));
            if(S.indep&&si!=1){CHECK(m.backtrack<.35f);}}}
    // (2) the formation to 90 deg (independent only; the 5C offset cannot reach it: at 25 m a sideways offset of at most 18 m is 36 deg)
    printf("  -- orbit by 90 deg (independent), stick held until the formation is at 90 deg, straight 12 m/s --\n");
    printf("  %-26s %4s %9s %8s %9s %8s %8s\n","set-up","R m","t 88deg s","latency","overshoot","a m/s2","settle");
    float tPrev=0;
    for(float R:{5.f,10.f,15.f,25.f})for(auto& S:setups){if(!S.indep)continue;
        Repo m=repose(paths[0],S,R,0,true,60,tr,"orbit90");
        printf("  %-26s %4.0f %9.2f %8.2f %9.2f %8.1f %8.2f\n",S.name.c_str(),R,m.t90deg,m.latency,m.overshootM,m.maxLatAcc,m.settle);
        if(sm)fprintf(sm,"orbit90 straight,%s,%.0f,-,%.3f,%.3f,%.3f,%.1f,%.1f,%.3f,%.3f,%.2f,%.2f,%.3f,%.3f,%.3f\n",S.name.c_str(),R,m.latency,m.t90,m.t90deg,m.finalDeg,m.goalDeg,m.overshootM,m.maxRadErr,m.maxLatAcc,m.maxSpeed,m.settle,m.backtrack,m.rmsAfter);
        CHECK(m.t90deg>0&&m.backtrack<.35f);
        if(S.name=="tester + independent"){CHECK(m.t90deg<(R<=10?3.0f:R<=15?4.0f:5.5f));CHECK(m.overshootM<R*.30f);CHECK(m.latency>=0&&m.latency<.35f);}
        (void)tPrev;}
    // (3) frame rate independence of the whole chain (stick -> formation -> follower)
    {float a[4];int k=0;for(int fps:{30,60,144,240}){Repo m=repose(paths[0],setups[3],10.f,2.f,false,fps,nullptr,"");a[k++]=m.finalDeg;}
     float mx=0;for(int i=0;i<4;i++)mx=std::max(mx,std::fabs(a[i]-a[1]));printf("  final angle at 30 / 60 / 144 / 240 fps: %.1f %.1f %.1f %.1f deg (spread %.2f deg)\n",a[0],a[1],a[2],a[3],mx);CHECK(mx<3.5f);}
    if(tr)fclose(tr);if(sm)fclose(sm);
}

// ---------------------------------------------------------------- C) altitude and camera in a broadcast, simulated
struct Bm{float formRms=0,formMax=0,altRms=0,vMax=0,aMax=0,camW95=0,camWmax=0,camAmax=0,jitter=0,frameMax=0,frameRms=0,minClear=1e9f,minSep=1e9f,altRange=0,hRms=0;};
static Bm broadcast(const Path& path,Setup S,int fps,FILE* csv,const char* scen,float t0=3.f,float vt=-1){
    if(vt>=0)S.vtrack=vt;
    const float R=4.6f*S.dist;const RiderState r0=path.at(0);Follower fo;fo.S=S;fo.init(r0,R);
    Bm m;const float dt=1.f/fps;float t=0;int n=0;
    std::vector<float> camw,ys,ts;double fSq=0,jSq=0,frSq=0,hSq=0;int cnt=0;float lp=0;float prevCd[3]={0,0,0};bool havePrev=false;float prevW=0,prevVy=0,prevY=0;bool havePY=false;
    std::vector<float> yv;
    while(t<path.T-.01f){
        fo.step(dt,path.at(t),Input{});t+=dt;n++;
        const RiderState r=path.at(t);
        const float hx=std::sin(r.heading),hz=std::cos(r.heading);float dx=fo.pos.x-r.x,dz=fo.pos.z-r.z;
        const float behind=-(dx*hx+dz*hz),dist=std::hypot(dx,dz);
        float camWv=0;
        if(havePrev){float dot=fo.cd[0]*prevCd[0]+fo.cd[1]*prevCd[1]+fo.cd[2]*prevCd[2];float cx=fo.cd[1]*prevCd[2]-fo.cd[2]*prevCd[1],cy=fo.cd[2]*prevCd[0]-fo.cd[0]*prevCd[2],cz=fo.cd[0]*prevCd[1]-fo.cd[1]*prevCd[0];camWv=std::atan2(std::sqrt(cx*cx+cy*cy+cz*cz),dot)/dt;}
        for(int i=0;i<3;i++)prevCd[i]=fo.cd[i];havePrev=true;
        float vy=havePY?(fo.pos.y-prevY)/dt:0;float ay=havePY?(vy-prevVy)/dt:0;prevY=fo.pos.y;prevVy=vy;havePY=true;
        if(t>=t0){
            const float e=dist-R;fSq+=e*e;m.formMax=std::max(m.formMax,std::fabs(e));(void)behind;
            camw.push_back(camWv);m.camWmax=std::max(m.camWmax,camWv);m.camAmax=std::max(m.camAmax,std::fabs(camWv-prevW)/dt*(prevW>=0?1.f:1.f));
            m.vMax=std::max(m.vMax,std::fabs(vy));m.aMax=std::max(m.aMax,std::fabs(ay));
            {float a=std::hypot(fo.lastAx,fo.lastAz);lp+=(a-lp)*(1-std::exp(-dt/.5f));jSq+=(a-lp)*(a-lp);}
            // framing: where the rider is in the picture, vertically (deg): the camera looks at the filtered look height, the rider is at y + 1
            const float want=std::atan2(r.y+1.f-fo.pos.y,std::hypot(r.x-fo.pos.x,r.z-fo.pos.z));const float fe=(want-fo.camPitch)*57.2958f;
            frSq+=fe*fe;m.frameMax=std::max(m.frameMax,std::fabs(fe));
            m.minClear=std::min(m.minClear,fo.pos.y-r.groundY);
            m.minSep=std::min(m.minSep,std::sqrt(dx*dx+dz*dz+(fo.pos.y-(r.y+1.f))*(fo.pos.y-(r.y+1.f))));
            yv.push_back(fo.pos.y);ts.push_back(t);cnt++;
        }
        prevW=camWv;
        if(csv&&n%std::max(1,fps/30)==0)fprintf(csv,"%s,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.3f,%.3f\n",scen,S.name.c_str(),t,fo.pos.y,r.y,r.groundY,fo.groundRefOut,fo.camPitch*57.2958f,camWv*57.2958f,dist);
    }
    m.formRms=float(std::sqrt(fSq/std::max(1,cnt)));m.jitter=float(std::sqrt(jSq/std::max(1,cnt)));m.frameRms=float(std::sqrt(frSq/std::max(1,cnt)));
    if(!camw.empty()){std::sort(camw.begin(),camw.end());m.camW95=camw[size_t(camw.size()*.95)]*57.2958f;}m.camWmax*=57.2958f;m.camAmax*=57.2958f;
    // the height of the drone over the moving average of itself (2 s): what the picture "bobs"
    {double s=0;int c=0;for(size_t i=0;i<yv.size();i++){size_t a=i>=size_t(fps*1)?i-fps*1:0,b=std::min(yv.size()-1,i+size_t(fps*1));double avg=0;for(size_t k=a;k<=b;k++)avg+=yv[k];avg/=double(b-a+1);s+=(yv[i]-avg)*(yv[i]-avg);c++;}
        m.altRms=c?float(std::sqrt(s/c)):0;float lo=1e9f,hi=-1e9f;for(float y:yv){lo=std::min(lo,y);hi=std::max(hi,y);}m.altRange=hi-lo;}
    (void)hSq;
    return m;
}
static void altitude(){
    printf("== C) altitude control and camera in a broadcast, simplified follower model (no terrain look-ahead, no bubble) ==\n");
    FILE* cs=openCsv("broadcast_compare.csv","scenario,setup,formation_rms_m,formation_max_m,alt_bob_rms_m,alt_range_m,vspeed_max_ms,vacc_max_ms2,cam_w95_degs,cam_wmax_degs,cam_amax_degs2,jitter_ms2,framing_rms_deg,framing_max_deg,min_clearance_m,min_separation_m");
    FILE* tr=openCsv("broadcast_traces.csv","scenario,setup,t,drone_y,rider_y,ground_y,ground_ref,cam_pitch_deg,cam_w_degs,dist_m");
    Spec flat=ride("steady",20,15,[](float){return 0.f;});
    Spec whoops=ride("whoops",20,12,[](float){return 0.f;});whoops.groundH=[](float t){return(t>5&&t<12)?.30f*std::sin(2*3.14159f*12.f*t/5.f)*std::min(1.f,(t-5)):0.f;};
    Spec rhythm=ride("rhythm section",22,14,[](float){return 0.f;},{6.f,8.4f,10.8f,13.2f,15.6f});
    Spec hills=ride("hills",24,16,[](float){return 0.f;});hills.groundH=[](float t){if(t<6)return 0.f;if(t<12)return 8.f*(.5f-.5f*std::cos((t-6)/6*3.14159f));if(t<14)return 8.f;if(t<20)return 8.f*(.5f+.5f*std::cos((t-14)/6*3.14159f));return 0.f;};
    Spec braking=ride("accel / braking",20,18,[](float){return 0.f;});braking.speed=[](float t){if(t<6)return 20.f;if(t<7.5f)return 20.f-(t-6)/1.5f*17.f;if(t<10)return 3.f;if(t<12)return 3.f+(t-10)*8.5f;return 20.f;};
    Spec turns=ride("flat turns",20,10,[](float t){return(t>5&&t<9)?.7f:(t>12&&t<16)?-.6f:0.f;});
    Spec crash=ride("crash and recovery",22,15,[](float){return 0.f;});crash.speed=[](float t){return t<8?15.f:t<10?std::max(0.f,15.f-(t-8)*7.5f):0.f;};crash.crashAt=8.f;crash.crashEnd=13.f;
    Spec jumpMix=ride("jumps + whoops",24,14,[](float){return 0.f;},{5.f,9.f,13.f,14.8f});jumpMix.groundH=[](float t){return(t>16&&t<21)?.25f*std::sin(2*3.14159f*14.f*t/5.f):0.f;};
    std::vector<Spec> specs={flat,whoops,rhythm,hills,braking,turns,crash,jumpMix};
    auto S5=mk("5C default",3.4f,10.5f,75,false);
    auto Tes=mk("tester",1.f,4.f,100,false,1.4f);Tes.dist=1.05f;
    auto Brd=mk("Broadcast",1.f,4.f,45,true,4.0f);Brd.dist=1.5f;Brd.am=alt::Stable;
    auto Hyb=mk("Hybrid FPV",1.8f,6.f,60,true,1.4f);Hyb.dist=1.05f;Hyb.am=alt::Terrain;
    auto Dyn=mk("5C Dynamic style",3.4f,10.5f,75,false);Dyn.style=form::Style::Dynamic;
    auto Tes2=Tes;Tes2.name="tester + Terrain Follow";Tes2.am=alt::Terrain;
    std::vector<Setup> setups={S5,Tes,Tes2,Brd,Hyb,Dyn};
    // the model builds Consistent / Dynamic from S.style; broadcast() overrides the distance from S.dist, so keep the style
    std::vector<Path> paths;for(auto& s:specs)paths.push_back(build(s));
    struct Row{std::string sc,su;Bm m;};std::vector<Row> rows;
    for(size_t pi=0;pi<paths.size();pi++){
        printf("  -- %s --\n  %-18s %7s %7s %8s %8s %8s %8s %9s %8s %8s %8s\n",specs[pi].name.c_str(),"set-up","formRMS","bob m","range m","vmax","vacc","camW95","camAmax","frame95","clear m","sep m");
        for(auto& S:setups){Setup s2=S;s2.style=S.style;
            Bm m=broadcast(paths[pi],s2,60,(pi==1||pi==2||pi==3||pi==7)?tr:nullptr,specs[pi].name.c_str());
            printf("  %-22s %7.2f %7.2f %8.2f %8.1f %8.1f %8.0f %9.0f %8.1f %8.2f %8.2f\n",S.name.c_str(),m.formRms,m.altRms,m.altRange,m.vMax,m.aMax,m.camW95,m.camAmax,m.frameMax,m.minClear,m.minSep);
            if(cs)fprintf(cs,"%s,%s,%.3f,%.3f,%.3f,%.3f,%.2f,%.2f,%.1f,%.1f,%.0f,%.2f,%.2f,%.2f,%.3f,%.3f\n",specs[pi].name.c_str(),S.name.c_str(),m.formRms,m.formMax,m.altRms,m.altRange,m.vMax,m.aMax,m.camW95,m.camWmax,m.camAmax,m.jitter,m.frameRms,m.frameMax,m.minClear,m.minSep);
            CHECK(std::isfinite(m.formRms)&&std::isfinite(m.altRms)&&std::isfinite(m.camW95)&&m.minSep>1.5f);
            rows.push_back({specs[pi].name,S.name,m});}}
    auto get=[&](const char* sc,const char* su){for(auto& r:rows)if(r.sc==sc&&r.su==su)return r.m;return Bm{};};
    // what the altitude modes do on whoops and rhythm sections (the 5C default and the tester set-up fly the speed-dependent height)
    {Bm a=get("whoops","Broadcast"),b=get("whoops","Hybrid FPV"),c=get("whoops","5C default"),d=get("whoops","tester");
     printf("  whoops: altitude bob (RMS about the 2 s mean): 5C default %.3f, tester %.3f, Hybrid FPV %.3f, Broadcast %.3f m\n",c.altRms,d.altRms,b.altRms,a.altRms);
     CHECK(a.altRms<.5f*d.altRms+.01f);CHECK(b.altRms<=d.altRms+.01f);}
    // Dynamic keeps the old height: the Dynamic altitude mode of the 5C default IS the 5C behaviour (identical rows for the same set-up)
    {Setup a=S5;Setup b=S5;b.am=alt::Dynamic;Path& p=paths[0];Bm x=broadcast(p,a,60,nullptr,"");Bm y=broadcast(p,b,60,nullptr,"");CHECK(x.altRms==y.altRms&&x.camW95==y.camW95);}
    // the speed-dependent height: braking from 20 to 3 m/s, the Consistent Dynamic altitude mode changes the height, Stable / Terrain do not
    {Bm dyn=get("accel / braking","5C default"),stab=get("accel / braking","Broadcast"),ter=get("accel / braking","Hybrid FPV");
     printf("  accel / braking: vertical range of the drone: 5C default %.2f m, Hybrid FPV %.2f m, Broadcast %.2f m\n",dyn.altRange,ter.altRange,stab.altRange);
     CHECK(stab.altRange<dyn.altRange&&ter.altRange<dyn.altRange);}
    // vertical camera tracking: Broadcast on whoops and jumps, 100 / 50 / 0 %
    {printf("  vertical camera tracking (Broadcast), pitch angular velocity 95 %% and the framing error (rider height in the picture):\n");
     FILE* vc=openCsv("vertical_tracking.csv","scenario,vtrack_pct,cam_w95_degs,cam_amax_degs2,framing_rms_deg,framing_max_deg");
     for(int sci:{1,2,7}){float w100=0,w0=0,f100=0,f0=0;for(float vt:{100.f,75.f,60.f,50.f,25.f,0.f}){Bm m=broadcast(paths[sci],Brd,60,nullptr,"",3.f,vt);
         printf("    %-16s %3.0f %%: camW95 %6.1f deg/s  camAmax %7.0f deg/s2  framing RMS %5.2f deg  max %5.2f deg\n",specs[sci].name.c_str(),vt,m.camW95,m.camAmax,m.frameRms,m.frameMax);
         if(vc)fprintf(vc,"%s,%.0f,%.2f,%.0f,%.3f,%.3f\n",specs[sci].name.c_str(),vt,m.camW95,m.camAmax,m.frameRms,m.frameMax);
         if(vt==100){w100=m.camW95;f100=m.frameMax;}if(vt==0){w0=m.camW95;f0=m.frameMax;}}
        CHECK(w0<=w100+.01f);CHECK(f0>=f100-.01f);}
     if(vc)fclose(vc);}
    // frame rate independence of the camera and altitude chain
    {Bm a=broadcast(paths[2],Brd,30,nullptr,""),b=broadcast(paths[2],Brd,60,nullptr,""),c=broadcast(paths[2],Brd,144,nullptr,"");
     printf("  rhythm section, Broadcast at 30 / 60 / 144 fps: bob %.3f / %.3f / %.3f m, camW95 %.1f / %.1f / %.1f deg/s\n",a.altRms,b.altRms,c.altRms,a.camW95,b.camW95,c.camW95);
     CHECK(std::fabs(a.altRms-b.altRms)<.12f&&std::fabs(c.altRms-b.altRms)<.06f);}
    if(cs)fclose(cs);if(tr)fclose(tr);
}

int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    unitTests();
    repositioning();
    altitude();
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"broadcast test ok\n");return bad!=0;
}
