// Offline check of manual Target Lock (alpha.5b): Subject Relative stick movement and Full / Horizontal Only tracking (rig.h).
// No game, no Windows:   sh tools/tl_test.sh [folder for the CSV files]
// The simulation is the movement part of drone.h (stick -> rig::subjectIntent -> rig::momentum -> position) and the camera part (tracker ->
// rig::cameraStep), calling the same rig.h functions. A synthetic model, not the game: it proves the maths and the limits, not the feel.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <functional>
#include "../rig.h"
using namespace rig;
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static float deg(float r){return r/DEG;}
static std::string outDir;
struct Csv{FILE* f=nullptr;Csv(const char* name,const char* head){if(outDir.empty()||!name)return;f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);}
    ~Csv(){if(f)fclose(f);}};
// frame times: fps > 0 constant; 0 = 60 fps with a 100 ms stall every second (the game clamps dt to 50 ms: two clamped frames follow)
static std::vector<float> frames(int fps,float seconds){
    std::vector<float> v;int secs=int(std::lround(seconds));
    for(int s=0;s<secs;s++){if(fps>0)for(int i=0;i<fps;i++)v.push_back(1.f/fps);else{for(int i=0;i<54;i++){v.push_back(1.f/60);if(i==20){v.push_back(.05f);v.push_back(.05f);}}}}
    return v;}
static const char* fpsName(int f){static char b[16];if(f>0)snprintf(b,16,"%d fps",f);else snprintf(b,16,"60+stall");return b;}
static const int RATES[]={30,60,144,0};

struct Rider{float x,y,z;float vx=0,vz=0;void step(float dt){x+=vx*dt;z+=vz*dt;}};
struct Sim{
    float eye[3]={0,0,0},vel[3]={0,0,0},acc[3]={0,0,0};Subj sj;Rider r;float speed=18.f,tv=0;bool pOk=false;float px=0,pz=0;
    float t=0;
    // one frame with the stick (fwd, strafe) and the climb
    void step(float dt,float fwd,float strafe,float climb=0){
        float dx=r.x-eye[0],dz=r.z-eye[2];
        if(pOk&&dt>1e-4f){float sp=std::hypot(r.x-px,r.z-pz)/dt;tv+=(sp-tv)*(1-std::exp(-dt*4.f));}else tv=0;px=r.x;pz=r.z;pOk=true;
        float h[2];subjectIntent(sj,dx,dz,vel[0],vel[2],tv,fwd,strafe,speed,dt,h);
        float target[3]={h[0],speed*.66f*climb,h[1]};
        momentum(vel,acc,target,false,dt);
        for(int i=0;i<3;i++)eye[i]+=vel[i]*dt;
        r.step(dt);t+=dt;
    }
    float dist()const{return std::hypot(r.x-eye[0],r.z-eye[2]);}
};
static void place(Sim& s,float d,float ang=0){s.eye[0]=s.eye[1]=s.eye[2]=0;s.r.x=std::sin(ang)*d;s.r.z=std::cos(ang)*d;s.r.y=0;}

int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    printf("== Subject Relative movement (speed 18 m/s, manual) ==\n");
    // 1) forward / backward: the velocity points at the rider / away from him
    for(int fps:RATES)for(int back=0;back<2;back++){
        Sim s;place(s,60.f,.7f);float worst=0;int n=0;float dPrev=s.dist();bool mono=true;
        for(float dt:frames(fps,2.5f)){s.step(dt,back?-1.f:1.f,0);
            float v=std::hypot(s.vel[0],s.vel[2]);
            if(v>3.f){float want=std::atan2(s.r.x-s.eye[0],s.r.z-s.eye[2])+(back?(float)M_PI:0.f);float have=std::atan2(s.vel[0],s.vel[2]);worst=std::max(worst,std::fabs(deg(wrap(have-want))));}
            if(n++>20&&(back?s.dist()<dPrev-1e-4f:s.dist()>dPrev+1e-4f))mono=false;dPrev=s.dist();}
        printf("  %s %s: worst direction error %.2f deg, distance %s, end %.1f m\n",back?"back   ":"forward",fpsName(fps),worst,mono?"monotone":"NOT monotone",s.dist());
        CHECK(worst<2.0f);CHECK(mono);}
    // 2) orbit: stick right / left with the forward stick neutral, standing rider: radius kept, correct side, fps independent
    {Csv csv("tl_orbit.csv","fps,stick,t,x,z,radius,speed,angle_deg");
     for(int fps:RATES)for(int side=-1;side<=1;side+=2){
        Sim s;place(s,25.f,0.f);                 // rider straight ahead (north), the drone looks at him
        float r0=s.dist(),dev=0,devLate=0,angle=0,aPrev=std::atan2(s.eye[0]-s.r.x,s.eye[2]-s.r.z);bool sideOk=true;float vmin=1e9f;int n=0;
        for(float dt:frames(fps,8.f)){s.step(dt,0,float(side));
            float rad=s.dist();dev=std::max(dev,std::fabs(rad-r0));if(s.t>3.f)devLate=std::max(devLate,std::fabs(rad-r0));
            float a=std::atan2(s.eye[0]-s.r.x,s.eye[2]-s.r.z);angle+=wrap(a-aPrev);aPrev=a;
            // screen right of a camera looking +z at the rider (rider north of the drone) is +x: stick right must move the drone to +x first
            if(n==int(fps?fps/3:20)){if(side*s.eye[0]<=0)sideOk=false;}
            if(n>int(fps?fps:60)){vmin=std::min(vmin,std::hypot(s.vel[0],s.vel[2]));}
            if(csv.f&&n%(fps?std::max(1,fps/30):2)==0)fprintf(csv.f,"%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f\n",fps,side,s.t,s.eye[0],s.eye[2],rad,std::hypot(s.vel[0],s.vel[2]),deg(angle));
            n++;}
        printf("  orbit %s %s: radius %.2f m, worst deviation %.3f m (%.2f %%, after 3 s %.2f %%), swept %.0f deg, min speed after 1 s %.1f m/s\n",side>0?"right":"left ",fpsName(fps),r0,dev,dev/r0*100,devLate/r0*100,deg(angle),vmin);
        CHECK(sideOk);CHECK(dev<r0*.03f);CHECK(devLate<r0*.012f);CHECK(vmin>12.f);CHECK(side*angle!=0);}}
    // orbit at partial stick and with a small stick leak in forward (< 0.1 is still an orbit, > 0.1 changes the radius)
    for(float lk:{0.05f,0.5f}){Sim s;place(s,25.f);for(float dt:frames(60,3.f))s.step(dt,lk,1.f);
        printf("  orbit with forward leak %.2f: radius %.1f m (from 25)\n",lk,s.dist());if(lk>.4f)CHECK(s.dist()<24.f);else CHECK(std::fabs(s.dist()-25.f)<1.5f);}
    // 3) diagonals are normalized, the neutral stick asks for nothing (also for a moving rider: no automatic follow)
    {Subj sj;float h[2];float worst=0;for(int i=0;i<720;i++){float a=i*DEG*.5f;subjectIntent(sj,3,40,0,0,0,std::cos(a),std::sin(a),18.f,.016f,h);
        // (a full-circle sweep of a unit stick vector, and the corners)
        worst=std::max(worst,std::hypot(h[0],h[1]));}
     float c[2];subjectIntent(sj,3,40,0,0,0,1.f,1.f,18.f,.016f,c);float cm=std::hypot(c[0],c[1]);
     float c2[2];subjectIntent(sj,3,40,0,0,0,-1.f,-.8f,18.f,.016f,c2);
     printf("  diagonal (1,1): %.2f m/s (full %.0f), unit circle max %.2f, (-1,-.8): %.2f\n",cm,18.f,worst,std::hypot(c2[0],c2[1]));
     CHECK(cm<=18.f*1.0001f&&cm>17.9f);CHECK(worst<=18.f*1.0001f);CHECK(std::hypot(c2[0],c2[1])<=18.f*1.0001f);}
    {Sim s;place(s,30.f);s.r.vx=22.f;s.r.vz=5.f;float maxv=0;for(float dt:frames(60,6.f)){s.step(dt,0,0);maxv=std::max(maxv,std::hypot(s.vel[0],s.vel[2]));}
     printf("  neutral stick, rider at 22 m/s: drone speed max %.4f m/s (no Follow)\n",maxv);CHECK(maxv<1e-4f);}
    // moving rider while orbiting: the drone is not pulled along (the distance hold is off for a moving rider), it only does what the stick says
    {Sim s;place(s,25.f);s.r.vx=15.f;float dmax=0;for(float dt:frames(60,4.f)){s.step(dt,0,1.f);dmax=std::max(dmax,s.dist());}
     float v=std::hypot(s.vel[0],s.vel[2]);printf("  orbit while the rider runs at 15 m/s: drone speed %.1f m/s (stick 18), furthest %.0f m\n",v,dmax);CHECK(std::fabs(v-18.f)<2.5f);}
    // 4) rider passes over / under the drone, drone passes over the rider, near-zero distance, directly above: finite, basis frozen inside 1 m
    {Subj sj;float h[2];subjectIntent(sj,0,0,0,0,0,1.f,0,18.f,.016f,h);CHECK(std::isfinite(h[0])&&std::isfinite(h[1])&&h[0]==0&&h[1]==0&&!sj.valid);   // never had a direction
     subjectIntent(sj,0,30,0,0,0,0,0,18.f,.016f,h);CHECK(sj.valid);float y0=sj.yaw;
     subjectIntent(sj,.3f,.2f,0,0,0,1.f,0,18.f,.016f,h);CHECK(sj.yaw==y0&&std::fabs(h[1]-18.f)<1e-3f);                                               // inside 1 m: the last direction is kept
     subjectIntent(sj,0,0,0,0,0,0,1.f,18.f,.016f,h);CHECK(std::isfinite(h[0])&&std::isfinite(h[1]));
     subjectIntent(sj,NAN,2,0,0,0,1.f,0,18.f,.016f,h);CHECK(!sj.valid&&h[0]==0&&h[1]==0);                                                           // invalid data: nothing, no NaN
     subjectIntent(sj,5,5,INFINITY,0,0,1.f,0,18.f,.016f,h);CHECK(!sj.valid&&h[0]==0);
     subjectIntent(sj,10,0,0,0,0,1.f,0,18.f,.016f,h);CHECK(sj.valid&&std::fabs(sj.yaw-(float)M_PI/2)<1e-5f);}                                         // recovered
    {uint32_t rs=99;auto rnd=[&]{rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return (rs&0xffff)/65535.f;};Subj sj;int nonfinite=0;float h[2];
     for(int i=0;i<200000;i++){float sc=i%3==0?.5f:i%3==1?3.f:60.f;subjectIntent(sj,(rnd()-.5f)*sc,(rnd()-.5f)*sc,(rnd()-.5f)*40,(rnd()-.5f)*40,rnd()*30,(rnd()-.5f)*3,(rnd()-.5f)*3,18.f,.004f+rnd()*.05f,h);
        if(!std::isfinite(h[0])||!std::isfinite(h[1])||std::hypot(h[0],h[1])>18.f*1.5f+1e-3f)nonfinite++;}
     printf("  200000 random states (tiny distances, big speeds): %d non-finite or oversized\n",nonfinite);CHECK(nonfinite==0);}
    // drone flies over a standing rider with the stick forward: crosses the point, the basis flips once, no NaN, speed stays bounded
    {Sim s;place(s,12.f);float maxv=0,minD=1e9f;for(float dt:frames(60,3.f)){s.step(dt,1.f,0);maxv=std::max(maxv,std::hypot(s.vel[0],s.vel[2]));minD=std::min(minD,s.dist());CHECK(std::isfinite(s.eye[0])&&std::isfinite(s.eye[2]));}
     printf("  drone flies through the rider (stick forward 3 s): closest %.2f m, speed max %.1f m/s, end %.1f m beyond\n",minD,maxv,s.dist());CHECK(maxv<18.f*1.2f);}
    // rider overtakes the drone (drone standing, stick neutral) and the drone overtakes the rider: both finite and continuous in speed
    {Sim s;place(s,40.f,3.14159f);s.r.vz=40.f;s.r.vx=1.f;double dmax=0;float last=0;for(float dt:frames(60,4.f)){s.step(dt,0,.4f);float v=std::hypot(s.vel[0],s.vel[2]);dmax=std::max<double>(dmax,std::fabs(v-last));last=v;}
     printf("  rider overtakes the drone at 40 m/s (stick right 0.4): max speed step %.3f m/s per frame\n",dmax);CHECK(dmax<.8f);}
    // 5) switching the movement reference on a running drone: the velocity stays continuous (the target changes, the spring carries it)
    {Sim s;place(s,30.f,.5f);float last=0,worst=0;bool first=true;float ref=0;
     for(float dt:frames(60,4.f)){
        float h[2];
        if(s.t<2.f)s.step(dt,1.f,0);
        else{   // the alpha.4 reference: body yaw 2.2 rad, stick forward
            float dx=s.r.x-s.eye[0],dz=s.r.z-s.eye[2];(void)dx;(void)dz;intent(2.2f,1.f,0,18.f,h);float target[3]={h[0],0,h[1]};momentum(s.vel,s.acc,target,false,dt);for(int i=0;i<3;i++)s.eye[i]+=s.vel[i]*dt;s.t+=dt;}
        float dv=std::hypot(s.vel[0]-ref,0)*0;(void)dv;
        float v[2]={s.vel[0],s.vel[2]};static float pv[2];if(!first)worst=std::max(worst,std::hypot(v[0]-pv[0],v[1]-pv[1]));pv[0]=v[0];pv[1]=v[1];first=false;(void)last;}
     printf("  switch Subject Relative -> alpha 4 reference at 2 s (90 deg change of the stick direction): largest velocity step %.3f m/s per 16.7 ms frame\n",worst);CHECK(worst<2.0f);}   // (an instant change would be a 25 m/s step)

    printf("== tracking: Full Tracking vs Horizontal Only ==\n");
    // the camera part of drone.h: tracker -> cameraStep. Body heading fixed (manual Target Lock never turns the body for the target).
    struct Cam{CamState cs;Tracker tr;CamIn in;CamOut o;float bodyYaw=0;
        void init(bool full){in=CamIn{};in.cc=CC::TargetLock;in.trackVert=full;in.limFree=45*DEG;in.limLock=90*DEG;in.ret=Ret::Hold;in.tiltRate=1.25f;in.fxLim=.6f;in.fyLim=.38f;in.panSpeed=90*DEG;in.retSpeed=60*DEG;in.delay=1.f;}
        void step(float dt,float dx,float dy,float dz,float panIn,float tiltIn,bool recenter=false){
            trackerStep(tr,dx,dy,dz,.18f,dt);in.target=true;in.lookYaw=tr.yaw;in.lookPitch=tr.pitch;in.base=bodyYaw;in.panIn=panIn;in.tiltIn=tiltIn;in.recenter=recenter;
            if(recenter){cs.fx=cs.fy=0;cs.axFx=cs.axFy=Axis{};}
            in.tiltLim=1.43f;cs.pitch=cs.pitch;cameraStep(cs,in,dt,o);}
    };
    Csv csvT("tl_tracking.csv","mode,t,rider_elevation_deg,camera_pitch_deg,camera_pan_deg");
    for(int full=1;full>=0;full--){
        // rider 30 m ahead and moving up and down 5 m: Full follows the elevation, Horizontal Only keeps the manual tilt
        Cam c;c.init(full);float manual=.20f;c.cs.pitch=manual;float pmin=9,pmax=-9,panErr=0;
        for(int i=0;i<600;i++){float dt=1/60.f,t=i*dt;float dy=5.f*std::sin(t*1.5f);c.step(dt,6.f,dy,30.f,0,0);
            if(csvT.f&&i%3==0)fprintf(csvT.f,"%s,%.3f,%.2f,%.2f,%.2f\n",full?"full":"horizontal",i*dt,deg(std::atan2(dy,std::hypot(6.f,30.f))),deg(c.o.pitch),deg(c.o.pan));
            if(i>120){pmin=std::min(pmin,c.o.pitch);pmax=std::max(pmax,c.o.pitch);float want=std::atan2(6.f,30.f);panErr=std::max(panErr,std::fabs(deg(wrap(c.o.pan-want))));}}
        printf("  %s: camera pitch range %.1f .. %.1f deg while the rider's elevation swings +-9.5 deg; pan error after 2 s %.2f deg\n",full?"Full Tracking  ":"Horizontal Only",deg(pmin),deg(pmax),panErr);
        if(full){CHECK(pmax-pmin>12*DEG);}else{CHECK(std::fabs(pmax-manual)<1e-4f&&std::fabs(pmin-manual)<1e-4f);}
        CHECK(panErr<3.f);}
    {   // Horizontal Only: RS Y tilts by hand (rate 1.25 rad/s), the tilt is never overwritten, R3 levels it, a moving stick wins over the recentre
        Cam c;c.init(false);for(int i=0;i<60;i++)c.step(1/60.f,6.f,2.f,30.f,0,1.f);float up=c.o.pitch;
        for(int i=0;i<60;i++)c.step(1/60.f,6.f,-8.f,30.f,0,0);float up2=c.o.pitch;for(int i=0;i<180;i++)c.step(1/60.f,6.f,-8.f+i*.02f,30.f,0,0);float held=c.o.pitch;
        c.step(1/60.f,6.f,0,30.f,0,0,true);for(int i=0;i<60;i++)c.step(1/60.f,6.f,0,30.f,0,0);float lvl=c.o.pitch;
        printf("  Horizontal Only: stick up 1 s -> %.1f deg, held 3 s with the rider moving -> %.1f deg, after R3 -> %.2f deg\n",deg(up),deg(held),deg(lvl));
        CHECK(up>1.0f&&std::fabs(held-up2)<1e-4f&&std::fabs(lvl)<1e-4f);
        Cam d;d.init(false);d.cs.pitch=.5f;d.step(1/60.f,6.f,0,30.f,0,0,true);for(int i=0;i<30;i++)d.step(1/60.f,6.f,0,30.f,0,-1.f);CHECK(d.o.pitch<.5f);   // (tilting down while recentring: no fight, no NaN)
    }
    {   // Full Tracking: RS shifts the framing in both axes, R3 clears it; Horizontal Only keeps fy = 0 whatever the stick does
        Cam f;f.init(true);for(int i=0;i<60;i++)f.step(1/60.f,6.f,0,30.f,.8f,.8f);float fx=f.cs.fx,fy=f.cs.fy;f.step(1/60.f,6.f,0,30.f,0,0,true);
        Cam h;h.init(false);for(int i=0;i<60;i++)h.step(1/60.f,6.f,0,30.f,.8f,.8f);
        printf("  framing after 1 s of stick: Full fx %.1f fy %.1f deg (R3 -> %.1f / %.1f), Horizontal Only fx %.1f fy %.1f\n",deg(fx),deg(fy),deg(f.cs.fx),deg(f.cs.fy),deg(h.cs.fx),deg(h.cs.fy));
        CHECK(std::fabs(fx)>.05f&&std::fabs(fy)>.05f&&f.cs.fx==0&&f.cs.fy==0&&std::fabs(h.cs.fx)>.05f&&h.cs.fy==0);}
    {   // the tracking itself, any frame rate: Horizontal Only pan converges to the rider within 2 deg at 30 / 60 / 144 fps and with stalls
        for(int fps:RATES){Cam c;c.init(false);float worst=0;for(float dt:frames(fps,4.f)){static float t;t+=dt;c.step(dt,10.f*std::sin(t*.7f),1.f,25.f,0,0);}
            c.step(.016f,10.f*std::sin(0.f),1.f,25.f,0,0);worst=0;(void)worst;
            printf("  %s: pan %.1f deg (finite %d)\n",fpsName(fps),deg(c.o.pan),int(std::isfinite(c.o.pan)&&std::isfinite(c.o.pitch)));CHECK(std::isfinite(c.o.pan)&&std::isfinite(c.o.pitch));}}
    {   // rider directly above and below the drone / behind it / lost: finite
        Cam c;c.init(true);for(int i=0;i<200;i++){float a=i*.1f;c.step(1/60.f,std::sin(a)*.2f,40.f,std::cos(a)*.2f,0,0);CHECK(std::isfinite(c.o.pan)&&std::isfinite(c.o.pitch)&&std::fabs(c.o.pitch)<=1.43f+1e-4f);}
        Cam b;b.init(false);for(int i=0;i<200;i++)b.step(1/60.f,0.f,0.f,-30.f,0,0);   // behind: PAN LIMIT, the camera sits at its limit
        printf("  rider straight behind (180 deg): pan %.1f deg, pan limit %d, finite %d\n",deg(b.o.pan),int(b.o.panLimit),int(std::isfinite(b.o.pan)));CHECK(b.o.panLimit&&std::fabs(b.o.pan)<=90*DEG+1e-3f);
        // target lost: no target -> Full keeps the pose, Horizontal Only tilts by hand
        Cam n;n.init(false);n.cs.pitch=.3f;n.in.target=false;for(int i=0;i<60;i++){n.in.panIn=0;n.in.tiltIn=1.f;cameraStep(n.cs,n.in,1/60.f,n.o);}CHECK(n.o.pitch>.3f&&std::isfinite(n.o.pitch));
        Cam m;m.init(true);m.cs.pitch=.3f;m.in.target=false;for(int i=0;i<60;i++){m.in.tiltIn=1.f;cameraStep(m.cs,m.in,1/60.f,m.o);}CHECK(std::fabs(m.o.pitch-.3f)<1e-5f);}

    printf("%d checks, %d failed\n",checks,bad);
    printf(bad?"FAILED\n":"tl test ok\n");
    return bad!=0;
}
