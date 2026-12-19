// Offline check of the 1.4 alpha.4 camera control (rig.h): Target Lock, body assist, return behaviour, horizon stabilization.
// No game, no Windows:   sh tools/cam_test.sh [folder for the trajectory CSV files]
// TSim below is the camera part of drone.h (tracker -> preferred body heading -> cameraStep), calling the same rig.h functions.
// Every scenario prints its numbers; CHECK counts the failures.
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
static float adiff(float a,float b){return std::fabs(wrap(a-b));}
static std::string outDir;
struct Csv{FILE* f=nullptr;Csv(const char* name,const char* head){if(outDir.empty()||!name)return;f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);}
    ~Csv(){if(f)fclose(f);}};
static std::vector<float> frames(int fps,float seconds){   // 0 = 60 fps with one 100 ms stall per second
    std::vector<float> v;int secs=int(std::lround(seconds));
    for(int s=0;s<secs;s++){if(fps>0)for(int i=0;i<fps;i++)v.push_back(1.f/fps);else{for(int i=0;i<54;i++){v.push_back(1.f/60);if(i==20)v.push_back(.1f);}}}
    return v;}
static const char* fpsName(int f){static char b[16];if(f>0)snprintf(b,16,"%d fps",f);else snprintf(b,16,"60+stall");return b;}

// ---------- the camera part of drone.h ----------
struct TSim{
    CamState cs;Tracker tr;Body base;CamIn in;CamOut o;
    bool follow=false;          // Follow: preferred heading = movement direction; else (Watch / manual): fixed
    float tau=.22f;             // Lock smoothing (the default of the Balanced preset)
    float drone[3]={0,0,0},dvel[3]={0,0,0},rider[3]={0,0,0};bool riderOn=true;
    float t=0,body=0;
    // metrics
    float maxBodyRate=0,maxCamRate=0,maxPanRate=0,maxMiss=0,maxPan=0;int turnChanges=0;float lastBodyDir=0;bool first=true;
    float pb=0,pc=0,pp=0,skip=1.5f;   // metrics start after `skip` s (the first approach to the target is no tracking error)
    TSim(){in.cc=CC::TargetLock;in.target=true;}
    void reset(float yaw){resetBody(base,yaw);body=yaw;in.base=yaw;cs=CamState{};tr=Tracker{};first=true;maxMiss=maxBodyRate=maxCamRate=maxPanRate=maxPan=0;turnChanges=0;lastBodyDir=0;}
    float camWorld()const{return wrap(o.body+o.pan);}
    void step(float dt,float panIn=0,float tiltIn=0){
        if(riderOn)trackerStep(tr,rider[0]-drone[0],rider[1]-drone[1],rider[2]-drone[2],tau,dt);
        in.target=tr.init;in.lookYaw=tr.yaw;in.lookPitch=tr.pitch;
        if(follow)followBase(base,dvel[0],dvel[2],tr.yaw,tr.init,dt);
        in.base=base.yaw;in.panIn=panIn;in.tiltIn=tiltIn;
        cameraStep(cs,in,dt,o);
        float nb=o.body,nc=camWorld(),np=o.pan;
        if(!first&&dt>0&&t>=skip){
            maxBodyRate=std::max(maxBodyRate,adiff(nb,pb)/dt);maxCamRate=std::max(maxCamRate,adiff(nc,pc)/dt);maxPanRate=std::max(maxPanRate,std::fabs(np-pp)/dt);
            float d=wrap(nb-pb);if(std::fabs(d)>1e-5f){float s=d>0?1.f:-1.f;if(lastBodyDir!=0&&s!=lastBodyDir&&std::fabs(d)/dt>2*DEG)turnChanges++;if(std::fabs(d)/dt>2*DEG)lastBodyDir=s;}
            // feasible = the target (with framing) is within the limit of the body: then the camera must be on it
            float want=wrap(tr.yaw+cs.fx);if(in.cc==CC::TargetLock&&in.target&&std::fabs(wrap(want-nb))<=in.limLock)maxMiss=std::max(maxMiss,adiff(nc,want));}
        first=false;pb=nb;pc=nc;pp=np;if(t>=skip)maxPan=std::max(maxPan,std::fabs(np));t+=dt;
    }
};

int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    printf("cam_test (1.4 alpha.4)\n");
    const float L90=90*DEG;

    // ---- 1. body assist, the examples of the decision O3 (limit 90): steady state
    {printf("  body assist, limit 90 deg, target held 10 s at needed angle:\n");
     struct E{float need,assist,cam;};const E ex[]={{60,0,60},{90,0,90},{120,30,90},{150,60,90},{-120,-30,-90},{-150,-60,-90}};
     for(auto& e:ex){TSim s;s.reset(0);s.in.assist=true;s.in.autopilot=true;
        s.rider[0]=std::sin(e.need*DEG)*10;s.rider[2]=std::cos(e.need*DEG)*10;
        for(float dt:frames(60,10))s.step(dt);
        printf("    needed %+4.0f: assist %+6.2f deg (want %+.0f), camera pan %+6.2f deg (want %+.0f), body %+.2f\n",e.need,deg(s.cs.as.a),e.assist,deg(s.o.pan),e.cam,deg(s.o.body));
        CHECK(std::fabs(deg(s.cs.as.a)-e.assist)<.05f&&std::fabs(deg(s.o.pan)-e.cam)<.05f&&adiff(s.camWorld(),wrap(e.need*DEG))<.1f*DEG);}
     // other limits: 60 and 120
     for(float lim:{60.f,120.f}){TSim s;s.reset(0);s.in.assist=true;s.in.autopilot=true;s.in.limLock=lim*DEG;s.rider[0]=std::sin(150*DEG)*10;s.rider[2]=std::cos(150*DEG)*10;
        for(float dt:frames(60,10))s.step(dt);CHECK(std::fabs(deg(s.cs.as.a)-(150-lim))<.05f&&std::fabs(deg(s.o.pan)-lim)<.05f);
        printf("    limit %.0f, needed 150: assist %.2f deg, pan %.2f deg\n",lim,deg(s.cs.as.a),deg(s.o.pan));}}

    // ---- 2. reference scenario with an actual tracked target (manual, Stabilized: no assist, no body change)
    {TSim s;s.reset(0);s.in.assist=false;s.drone[0]=5;s.drone[1]=3;s.drone[2]=-8;s.dvel[2]=10;s.rider[2]=0;
     Csv csv("alpha4_reference_tracked.csv","t,drone_x,drone_z,rider_z,body_deg,pan_deg,tilt_deg,cam_world_deg");
     float worstPan=0,worstTilt=0,t=0;
     for(float dt:frames(60,10)){t+=dt;s.drone[2]+=10*dt;s.rider[2]+=10*dt;s.step(dt);
        if(t>1.f){worstPan=std::max(worstPan,std::fabs(deg(s.o.pan)+32.005f));worstTilt=std::max(worstTilt,std::fabs(deg(s.o.pitch)+17.641f));}
        if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",t,s.drone[0],s.drone[2],s.rider[2],deg(s.o.body),deg(s.o.pan),deg(s.o.pitch),deg(s.camWorld()));}
     printf("  reference 8/5/3 tracked 10 s (after the first second): pan %.3f deg (want -32.005, worst diff %.4f), tilt %.3f deg (want -17.641, worst %.4f), body %.4f deg, drone x %.4f\n",
            deg(s.o.pan),worstPan,deg(s.o.pitch),worstTilt,deg(s.o.body),s.drone[0]);
     CHECK(worstPan<.01f&&worstTilt<.01f&&s.o.body==0&&s.drone[0]==5&&!s.o.panLimit);}

    // ---- 3. straight flight, laterally offset rider that is overtaken: the pan goes to the limit, PAN LIMIT shows, the body stays
    {TSim s;s.reset(0);s.in.assist=false;s.drone[1]=2;s.dvel[2]=10;s.rider[0]=5;s.rider[2]=40;s.rider[1]=1;float t=0;bool shown=false;float shownAt=0,gone=0;
     Csv csv("alpha4_overtake.csv","t,rel_z,pan_deg,need_deg,panlimit");
     for(float dt:frames(60,10)){t+=dt;s.drone[2]+=10*dt;s.rider[2]+=4*dt;s.step(dt);
        if(s.o.panLimit&&!shown){shown=true;shownAt=t;}
        if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f,%d\n",t,s.rider[2]-s.drone[2],deg(s.o.pan),deg(s.o.need),int(s.o.panLimit));}
     printf("  overtaking a rider 5 m to the side (drone 10 m/s, rider 4 m/s): max |pan| %.2f deg, max pan rate %.1f deg/s, PAN LIMIT from %.2f s, body %.3f deg\n",
            deg(s.maxPan),deg(s.maxPanRate),shownAt,deg(s.o.body));
     CHECK(s.maxPan<=L90+1e-4f&&s.o.panLimit&&s.o.body==0&&s.maxPanRate<=PAN_SLEW+1e-3f);(void)gone;}

    // ---- 4. rider passes from left to right in front of the drone (Watch): pan sweeps through 0, no assist, no jump
    {for(int fps:{30,60,144,0}){TSim s;s.reset(0);s.in.assist=true;s.in.autopilot=true;s.rider[0]=-25;s.rider[2]=12;float t=0;
        Csv csv(fps==60?"alpha4_pass_front.csv":nullptr,"t,rider_x,pan_deg,body_deg");
        for(float dt:frames(fps,10)){t+=dt;s.rider[0]+=5*dt;s.step(dt);if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f\n",t,s.rider[0],deg(s.o.pan),deg(s.o.body));}
        printf("  rider passing in front %-9s: pan %.1f -> %+.1f deg, max pan rate %.1f deg/s, body moved %.4f deg, camera off the rider by <= %.3f deg\n",
               fpsName(fps),deg(-std::atan2(25.f,12.f)),deg(s.o.pan),deg(s.maxPanRate),deg(adiff(s.o.body,0)),deg(s.maxMiss));
        CHECK(s.cs.as.a==0&&deg(s.maxPanRate)<60.f&&s.maxMiss<.001f);}}

    // ---- 5. rider passes BEHIND the drone (Watch, body assist): continuous, one sense of rotation, no flip of the camera
    {struct R{float fin,body,pan,rate,miss,maxPan;int turns;};std::vector<R> res;
     for(int fps:{30,60,144,0}){TSim s;s.reset(0);s.in.assist=true;s.in.autopilot=true;s.rider[0]=25;s.rider[2]=-10;float t=0;
        Csv csv(fps==60?"alpha4_pass_behind.csv":nullptr,"t,rider_x,rel_bearing_deg,assist_deg,pan_deg,body_deg,cam_world_deg");
        float prevPan=s.o.pan,jump=0;(void)prevPan;
        for(float dt:frames(fps,14)){t+=dt;s.rider[0]-=5*dt;s.step(dt);jump=s.maxPanRate;
            if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",t,s.rider[0],deg(std::atan2(s.rider[0],s.rider[2])),deg(s.cs.as.a),deg(s.o.pan),deg(s.o.body),deg(s.camWorld()));}
        float want=std::atan2(s.rider[0],s.rider[2]);
        res.push_back({deg(adiff(s.camWorld(),want)),deg(s.o.body),deg(s.o.pan),deg(s.maxBodyRate),deg(s.maxMiss),deg(jump),s.turnChanges});
        printf("  rider passing behind %-9s: body %+.1f deg, pan %+.1f deg, camera off the rider by %.3f deg, max body rate %.0f deg/s, max camera rate %.0f deg/s,\n"
               "      max pan rate %.0f deg/s, rotation direction changes %d, camera off the rider by <= %.2f deg while it was inside the limit\n",
               fpsName(fps),deg(s.o.body),deg(s.o.pan),deg(adiff(s.camWorld(),want)),deg(s.maxBodyRate),deg(s.maxCamRate),deg(jump),s.turnChanges,deg(s.maxMiss));
        CHECK(deg(adiff(s.camWorld(),want))<.5f&&s.turnChanges==0&&deg(jump)<=361.f&&deg(s.maxBodyRate)<=120.5f);}}

    // ---- 6. tracking across +-180 and a full circle around the drone (Watch): same sense of rotation all the way, home again at the end
    {for(int dir:{1,-1}){TSim s;s.reset(0);s.in.assist=true;s.in.autopilot=true;float ang=0;float t=0;
        Csv csv(dir==1?"alpha4_circle_cw.csv":nullptr,"t,bearing_deg,assist_deg,pan_deg,body_deg");
        float lastA=0,backward=0,maxA=0;
        for(float dt:frames(60,20)){t+=dt;if(t<12)ang+=dir*30*DEG*dt;s.rider[0]=std::sin(ang)*12;s.rider[2]=std::cos(ang)*12;s.step(dt);
            float a=s.cs.as.a;if(dir*(a-lastA)<-1e-4f&&std::fabs(a-lastA)<PI)backward=std::max(backward,dir*(lastA-a));lastA=a;maxA=std::max(maxA,std::fabs(a));
            if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f,%.3f\n",t,deg(wrap(ang)),deg(s.cs.as.a),deg(s.o.pan),deg(s.o.body));}
        printf("  full circle %s (30 deg/s, 12 s, then 8 s hold): end body %.2f deg, pan %.2f, assist turned back at most %.3f deg, max |assist| %.0f deg, max camera miss %.2f deg, direction changes %d\n",
               dir==1?"clockwise":"counter-clockwise",deg(s.o.body),deg(s.o.pan),deg(backward),deg(maxA),deg(s.maxMiss),s.turnChanges);
        CHECK(adiff(s.o.body,0)<.5f*DEG&&std::fabs(s.o.pan)<.5f*DEG&&backward<2*DEG&&s.turnChanges==0);}}

    // ---- 7. rider directly behind, wobbling around 180 degrees: the body does not change its direction of turning
    {TSim s;s.reset(0);s.in.assist=true;s.in.autopilot=true;float t=0;
     for(float dt:frames(60,20)){t+=dt;float ang=PI+std::sin(t*2.f)*25*DEG;s.rider[0]=std::sin(ang)*10;s.rider[2]=std::cos(ang)*10;s.step(dt);}
     printf("  rider wobbling +-25 deg around directly behind, 20 s: body %+.1f deg (stays on one side: turn choice %d), max body rate %.1f deg/s, max body swing follows the excess only\n",deg(s.o.body),s.cs.as.hk,deg(s.maxBodyRate));
     CHECK(s.cs.as.hk==0&&std::fabs(deg(s.o.pan))<=90.01f&&std::fabs(deg(s.o.body))>=60&&std::fabs(deg(s.o.body))<=120&&deg(s.maxBodyRate)<=120.5f);}

    // ---- 8. Follow: orbit around a rider beyond 90 degrees, continuous transition into and out of body assist
    {for(int fps:{30,60,144,0}){TSim s;s.reset(0);s.follow=true;s.in.assist=true;s.in.autopilot=true;s.in.cc=CC::TargetLock;
        // the drone flies on at 20 m/s (+z); the rider is placed at a bearing that swings 0 -> 150 -> 0 relative to the movement
        float t=0;float orbit=0;Csv csv(fps==60?"alpha4_follow_orbit.csv":nullptr,"t,orbit_deg,assist_deg,pan_deg,body_deg,cam_world_deg");float maxAssist=0,worstMiss=0;
        s.dvel[2]=20;
        for(float dt:frames(fps,24)){t+=dt;float k=t<4?0:t<10?(t-4)/6:t<14?1:t<20?1-(t-14)/6:0;orbit=k*150*DEG;   // 0, ramp up, hold, ramp down
            s.drone[2]+=20*dt;s.rider[0]=s.drone[0]+std::sin(orbit)*10;s.rider[2]=s.drone[2]+std::cos(orbit)*10;s.step(dt);
            maxAssist=std::max(maxAssist,deg(s.cs.as.a));
            if(t>13&&t<14)worstMiss=std::max(worstMiss,deg(adiff(s.camWorld(),std::atan2(s.rider[0]-s.drone[0],s.rider[2]-s.drone[2]))));
            if(csv.f)fprintf(csv.f,"%.4f,%.2f,%.3f,%.3f,%.3f,%.3f\n",t,deg(orbit),deg(s.cs.as.a),deg(s.o.pan),deg(s.o.body),deg(s.camWorld()));}
        printf("  Follow orbit 0 -> 150 -> 0 deg %-9s: max assist %.2f deg (want 60), at 150 held: pan error %.3f deg, end: body %.3f, assist %.4f, pan %.4f deg, max body rate %.1f deg/s, camera off the rider <= %.2f deg\n",
               fpsName(fps),maxAssist,worstMiss,deg(s.o.body),deg(s.cs.as.a),deg(s.o.pan),deg(s.maxBodyRate),deg(s.maxMiss));
        CHECK(std::fabs(maxAssist-60)<1.f&&worstMiss<1.f&&std::fabs(s.cs.as.a)<.01f*DEG&&adiff(s.o.body,0)<.1f*DEG&&deg(s.maxBodyRate)<120.f);}}

    // ---- 9. manual framing in Target Lock: the stick moves the offset, tracking carries on, return behaviours
    {for(int r=0;r<3;r++){TSim s;s.reset(0);s.in.assist=false;s.in.ret=Ret(r);s.in.fxLim=.5f;s.in.fyLim=.3f;s.rider[0]=0;s.rider[2]=10;float t=0;
        Csv csv(r==0?"alpha4_framing_hold.csv":r==1?"alpha4_framing_spring.csv":"alpha4_framing_smooth.csv","t,rider_x,fx_deg,pan_deg,track_deg,cam_world_deg");
        float maxErr=0,atPush=0,after2=0;
        for(float dt:frames(60,10)){t+=dt;s.rider[0]=std::sin(t*.7f)*6;   // the rider moves all the time
            float in=(t>1&&t<2)?1.f:0.f;s.step(dt,in,0);
            maxErr=std::max(maxErr,adiff(s.camWorld(),wrap(s.tr.yaw+s.cs.fx)));if(t>=2&&t<2.02f)atPush=s.cs.fx;if(t>=2.5f&&t<2.52f)after2=s.cs.fx;
            if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f,%.3f,%.3f\n",t,s.rider[0],deg(s.cs.fx),deg(s.o.pan),deg(s.tr.yaw),deg(s.camWorld()));}
        printf("  framing %-13s: offset after the push %.1f deg, 0.5 s later %.1f deg, end %.2f deg; camera = tracking + offset within %.4f deg all the time\n",
               r==0?"Hold Framing":r==1?"Spring":"Smooth Return",deg(atPush),deg(after2),deg(s.cs.fx),deg(maxErr));
        CHECK(maxErr<.01f*DEG);
        if(r==0)CHECK(std::fabs(deg(s.cs.fx)-deg(atPush))<.01f&&atPush>10*DEG);
        if(r==1)CHECK(std::fabs(s.cs.fx)<.5f*DEG&&std::fabs(after2)<1*DEG);
        if(r==2)CHECK(std::fabs(s.cs.fx)<.1f*DEG&&std::fabs(after2)>20*DEG);}}

    // ---- 10. return behaviour in Free Look: Hold / Spring / Smooth Return (delay 1 s, speed 60 deg/s), frame rate independent
    {printf("  Free Look return behaviour, push right 0.5 s (45 deg/s... limit 45), then release:\n");
     for(int r=0;r<3;r++){float at2[4]={0,0,0,0};int k=0;
        for(int fps:{30,60,144,0}){CamState cs;CamIn in;in.cc=CC::FreeLook;in.ret=Ret(r);in.delay=1.f;in.retSpeed=60*DEG;in.centre=true;float t=0;CamOut o;
            float peak=0;
            int fi=0;for(float dt:frames(fps,6)){t+=dt;float p=(fps>0?fi<fps:t<=1.f)?1.f:0.f;fi++;in.panIn=p;cameraStep(cs,in,dt,o);peak=std::max(peak,o.pan);if(t>=2.5f-1e-4f&&t<2.5f-1e-4f+dt)at2[k]=o.pan;}
            if(fps==60)printf("    %-13s: peak pan %.1f deg, at 2.5 s %.2f deg (30 fps %.2f, 144 fps %.2f), at 6 s %.2f deg\n",r==0?"Hold":r==1?"Spring":"Smooth Return",deg(peak),deg(at2[k]),deg(at2[0]),deg(at2[2]>0?at2[2]:at2[k]),deg(o.pan));
            if(r==0)CHECK(std::fabs(deg(o.pan)-45)<.01f);
            if(r==1)CHECK(std::fabs(o.pan)<.1f*DEG);
            if(r==2)CHECK(std::fabs(o.pan)<.1f*DEG);
            k++;}
        CHECK(std::fabs(deg(at2[0])-deg(at2[1]))<.6f&&std::fabs(deg(at2[1])-deg(at2[2]))<.6f);}   // same position at 30 / 60 / 144 fps at 2.5 s (the stall run has other frame times)
     CHECK(easeToZero(0.f,1,.01f)==0);}

    // ---- 11. target loss and reacquisition, crash and respawn (manual Target Lock): the camera never snaps
    {TSim s;s.reset(0);s.in.assist=false;s.rider[0]=10;s.rider[2]=20;float t=0;Csv csv("alpha4_loss_respawn.csv","t,rider_on,rider_x,rider_z,pan_deg,cam_world_deg");
     float lostYaw=0;float maxStepAfter=0,pc=0;bool havePc=false;
     for(float dt:frames(60,16)){t+=dt;
        s.riderOn=!(t>3&&t<5);   // lost 2 s: the camera holds
        if(t>=7&&t<7.02f){s.rider[0]=-40;s.rider[2]=25;}   // crash + respawn: warped about 40 m, to the other side
        s.step(dt);
        if(t>3&&t<3.02f)lostYaw=s.camWorld();
        if(t>4.9&&t<4.92f)CHECK(adiff(s.camWorld(),lostYaw)<.01f*DEG);
        if(havePc&&t>5)maxStepAfter=std::max(maxStepAfter,adiff(s.camWorld(),pc)/dt);pc=s.camWorld();havePc=true;
        if(csv.f)fprintf(csv.f,"%.4f,%d,%.2f,%.2f,%.3f,%.3f\n",t,int(s.riderOn),s.rider[0],s.rider[2],deg(s.o.pan),deg(s.camWorld()));}
     float want=std::atan2(s.rider[0],s.rider[2]);
     printf("  target lost 2 s then back, then warped 40 m to the other side: held within 0.01 deg while lost, end off by %.3f deg, max camera rate after the loss %.0f deg/s (pan slew %.0f), max pan %.1f deg\n",
            deg(adiff(s.camWorld(),want)),deg(maxStepAfter),deg(PAN_SLEW),deg(s.maxPan));
     CHECK(adiff(s.camWorld(),want)<.1f*DEG&&s.maxPan<=L90+1e-4f);}

    // ---- 12. Action camera gimbal independent of the FPV gimbal
    {CamState fpv,act;CamIn a,b;a.cc=CC::FreeLook;b.cc=CC::FreeLook;b.limFree=b.limLock=L90;a.centre=b.centre=true;CamOut oa,ob;float body=0;
     for(int i=0;i<60;i++){a.panIn=1;b.panIn=0;a.base=b.base=body;cameraStep(fpv,a,1/60.f,oa);cameraStep(act,b,1/60.f,ob);}
     float fpvPan=oa.pan,actPan=ob.pan;
     for(int i=0;i<60;i++){a.panIn=0;b.panIn=-1;cameraStep(fpv,a,1/60.f,oa);cameraStep(act,b,1/60.f,ob);}
     printf("  Action gimbal independent: FPV pan %.1f deg kept while the Action camera panned %+.1f -> %+.1f deg\n",deg(oa.pan),deg(actPan),deg(ob.pan));
     CHECK(std::fabs(oa.pan-fpvPan)<1e-6f&&actPan==0&&std::fabs(deg(ob.pan)+90)<.01f);
     // both lock on the same rider with their own framing
     TSim f;f.reset(0);CamState act2;CamIn bi;bi.cc=CC::TargetLock;bi.limLock=L90;bi.target=true;bi.fxLim=.5f;
     f.rider[0]=0;f.rider[2]=10;CamOut o2;
     for(int i=0;i<300;i++){f.step(1/60.f,i<30?1.f:0.f,0);bi.lookYaw=f.tr.yaw;bi.lookPitch=f.tr.pitch;bi.base=f.o.body;bi.panIn=i<30?-1.f:0.f;cameraStep(act2,bi,1/60.f,o2);}
     printf("  both lock on a rider ahead: FPV framing %+.1f deg, Action framing %+.1f deg, pans %+.1f / %+.1f deg\n",deg(f.cs.fx),deg(act2.fx),deg(f.o.pan),deg(o2.pan));
     CHECK(f.cs.fx>10*DEG&&act2.fx<-10*DEG&&std::fabs(f.o.pan-f.cs.fx)<.1f*DEG&&std::fabs(o2.pan-act2.fx)<.1f*DEG);}

    // ---- 13. Horizon stabilization 0 / 50 / 100 %
    {printf("  Stabilized: lean 6 deg ->");for(float p:{0.f,50.f,100.f}){printf(" %.0f%%: %.2f deg;",p,deg(stabilizedBank(6*DEG,p)));}printf("\n");
     CHECK(std::fabs(stabilizedBank(.1f,0)-.1f)<1e-7f&&std::fabs(stabilizedBank(.1f,50)-.05f)<1e-7f&&stabilizedBank(.1f,100)==0);
     // an attitude with 40 deg roll, pitch -20..+20: 0 % gives the matrix of today, 50 % half the roll, 100 % level
     float worst0=0,w50=0,w100=0;
     for(float yaw=-3;yaw<=3;yaw+=.7f)for(float pit:{-.4f,0.f,.3f,.6f}){
        float x[3],y[3],z[3];basis(yaw,pit,x,y,z);float roll=40*DEG,c=std::cos(roll),s=std::sin(roll);
        float xr[3],yr[3];for(int i=0;i<3;i++){xr[i]=x[i]*c+y[i]*s;yr[i]=y[i]*c-x[i]*s;}   // rolled camera (what acro hands over)
        float cb,sb;
        stabilizeAttitude(xr,z,0,cb,sb);worst0=std::max(worst0,std::fabs(cb-1)+std::fabs(sb));
        for(float pct:{50.f,100.f}){stabilizeAttitude(xr,z,pct,cb,sb);float X[3];for(int i=0;i<3;i++)X[i]=xr[i]*cb+yr[i]*sb;
            float res=rollOf(X,z);if(pct==50)w50=std::max(w50,std::fabs(res-20*DEG));else w100=std::max(w100,std::fabs(res));}}
     printf("  acro attitude with 40 deg roll: 0%% matrix unchanged (error %.1e), 50%% leaves 20 deg (worst error %.4f deg), 100%% level (worst %.4f deg)\n",worst0,deg(w50),deg(w100));
     CHECK(worst0==0&&w50<.01f*DEG&&w100<.01f*DEG);
     // near vertical: sweep the pitch through straight up with a steady 30 deg roll: the matrix changes smoothly (no roll flip)
     float maxJump=0,prev[9]={},first=1;
     for(float pit=1.2f;pit<=1.5707f;pit+=.001f){float x[3],y[3],z[3];basis(.3f,pit,x,y,z);float roll=30*DEG,c=std::cos(roll),s=std::sin(roll);
        float xr[3],yr[3];for(int i=0;i<3;i++){xr[i]=x[i]*c+y[i]*s;yr[i]=y[i]*c-x[i]*s;}
        float cb,sb;stabilizeAttitude(xr,z,100,cb,sb);float X[3],Y[3];for(int i=0;i<3;i++){X[i]=xr[i]*cb+yr[i]*sb;Y[i]=yr[i]*cb-xr[i]*sb;}
        float cur[9]={X[0],X[1],X[2],Y[0],Y[1],Y[2],z[0],z[1],z[2]};
        if(!first)for(int i=0;i<9;i++)maxJump=std::max(maxJump,std::fabs(cur[i]-prev[i]));first=0;memcpy(prev,cur,sizeof prev);}
     printf("  pitch sweep to straight up with 30 deg roll, 100%%: largest step of the camera matrix %.5f per 0.001 rad (smooth)\n",maxJump);
     CHECK(maxJump<.01f);
     CHECK(stabWeight(.5f)==1&&stabWeight(1.f)==0&&stabWeight(-1.f)==0&&stabWeight(.95f)>0&&stabWeight(.95f)<1);}

    // ---- 14. frame rate: one scenario at 30 / 60 / 144 fps and 100 ms stalls ends in the same place (Follow orbit: body, pan)
    {float r[4][2];int k=0;
     for(int fps:{30,60,144,0}){TSim s;s.reset(0);s.follow=true;s.in.assist=true;s.in.autopilot=true;s.dvel[2]=20;float t=0,orbit=0;
        for(float dt:frames(fps,12)){t+=dt;orbit=std::min(t,6.f)/6.f*130*DEG;s.drone[2]+=20*dt;s.rider[0]=std::sin(orbit)*10;s.rider[2]=s.drone[2]+std::cos(orbit)*10;s.step(dt);}
        r[k][0]=deg(s.o.body);r[k][1]=deg(s.o.pan);k++;}
     printf("  frame rate: body / pan at the end of a 130 deg orbit: 30 fps %.2f / %.2f, 60 fps %.2f / %.2f, 144 fps %.2f / %.2f, stalls %.2f / %.2f deg\n",r[0][0],r[0][1],r[1][0],r[1][1],r[2][0],r[2][1],r[3][0],r[3][1]);
     float wb=0,wp=0;for(int i=0;i<4;i++){wb=std::max(wb,std::fabs(r[i][0]-r[1][0]));wp=std::max(wp,std::fabs(r[i][1]-r[1][1]));}
     CHECK(wb<.2f&&wp<.2f);}

    // ---- 15. safety: NaN / extreme inputs never produce a non-finite camera
    {CamState cs;CamIn in;in.cc=CC::TargetLock;in.target=true;in.assist=true;in.autopilot=true;CamOut o;bool ok=true;
     for(int i=0;i<2000;i++){in.lookYaw=((i*37)%628-314)/100.f;in.lookPitch=((i*53)%300-150)/100.f;in.base=((i*11)%628-314)/100.f;in.panIn=((i*7)%21-10)/10.f;in.tiltIn=((i*5)%21-10)/10.f;
        cameraStep(cs,in,(i%17==0)?.1f:1/60.f,o);if(!std::isfinite(o.body)||!std::isfinite(o.pan)||!std::isfinite(o.pitch)||std::fabs(o.pan)>L90+1e-4f)ok=false;}
     printf("  2000 random frames (jumping look, base and inputs, 100 ms spikes): camera finite and within the limit: %s\n",ok?"yes":"NO");CHECK(ok);}

    // ---- 16. regression: Free Look (Hold), Free Look (Spring) and Fixed in manual flight are the alpha.3 / 1.3.2 camera, bit for bit
    {unsigned rnd=4242;auto R=[&]{rnd=rnd*1664525u+1013904223u;return ((rnd>>8)&0xffff)/65535.f;};
     int diffs=0;float worstPan=0,worstPitch=0;
     for(int mode=0;mode<3;mode++){   // 0 Free Look Hold, 1 Free Look Spring (= the 1.3.2 autopilot spring), 2 Fixed
        Gimbal g;resetGimbal(g,0.3f);CamState cs;cs.g=g;float pitch=0,tr=0;CamIn in;in.cc=mode==2?CC::Fixed:CC::FreeLook;in.ret=mode==1?Ret::Spring:Ret::Hold;CamOut o;
        for(int i=0;i<6000;i++){float dt=(i%97==0)?.1f:1/60.f;float body=std::sin(i*.01f)*2.f,pin=(R()<.3f)?(R()*2-1):0.f,tin=(R()<.3f)?(R()*2-1):0.f;bool centre=(i/500)%2==0;
            // alpha.3 / 1.3.2
            GimbalMode gm=mode==1?GimbalMode::Autopilot:mode==2?GimbalMode::Fixed:GimbalMode::FreeLook;
            gimbalStep(g,body,gm,pin,45*DEG,dt,centre);
            if(mode!=1){tr+=(tin*1.25f-tr)*(1-std::exp(-dt*12.f));pitch=std::clamp(pitch+dt*tr,-1.43f,1.43f);}
            in.base=body;in.panIn=pin;in.tiltIn=tin;in.centre=centre;in.limFree=45*DEG;in.panSpeed=90*DEG;cameraStep(cs,in,dt,o);
            if(mode!=1){worstPitch=std::max(worstPitch,std::fabs(pitch-o.pitch));}
            worstPan=std::max(worstPan,std::max(std::fabs(g.pan-cs.g.pan),adiff(g.panWorld,cs.g.panWorld)));if(g.pan!=cs.g.pan)diffs++;}}
     printf("  Free Look (Hold, Spring) and Fixed against the alpha.3 gimbal and the 1.3.2 tilt, 3 x 6000 random frames: worst difference pan %.2e rad, tilt %.2e rad, %d frames differ by float rounding only\n",worstPan,worstPitch,diffs);
     CHECK(worstPan<2e-6f&&worstPitch==0);}   // (1e-6 rad = float rounding of wrap(); nothing else differs)

    // ---- 17. Fixed camera in Follow / Watch = 1.3.2: the body looks at the target, pan 0, tilt tracked
    {TSim s;s.reset(0);s.follow=true;s.in.cc=CC::Fixed;s.in.assist=true;s.in.autopilot=true;s.dvel[2]=15;s.skip=0;float worst=0,worstTilt=0,t=0;s.drone[1]=2;s.rider[1]=1;
     for(float dt:frames(60,12)){t+=dt;float a=std::min(t,8.f)/8.f*200*DEG;s.drone[2]+=15*dt;s.rider[0]=std::sin(a)*9;s.rider[2]=s.drone[2]+std::cos(a)*9;s.step(dt);
        worst=std::max(worst,adiff(s.o.body,s.tr.yaw));worstTilt=std::max(worstTilt,std::fabs(s.o.pitch-s.tr.pitch));}
     printf("  Fixed camera in Follow, rider orbiting 200 deg: body = tracked direction within %.2e deg, tilt within %.2e, pan %.4f deg\n",deg(worst),deg(worstTilt),deg(s.o.pan));
     CHECK(worst<1e-4f&&worstTilt<1e-6f&&std::fabs(s.o.pan)<.1f*DEG);}

    // ---- 18. Free Look in Follow: no tracking, no assist: the body keeps its preferred heading
    {TSim s;s.reset(0);s.follow=true;s.in.cc=CC::FreeLook;s.in.assist=true;s.in.autopilot=true;s.in.ret=Ret::Smooth;s.dvel[2]=15;s.in.centre=false;float t=0;
     for(float dt:frames(60,10)){t+=dt;s.drone[2]+=15*dt;s.rider[0]=std::sin(t)*9;s.rider[2]=s.drone[2]+std::cos(t)*9;s.step(dt,t<1?1.f:0.f);}
     printf("  Free Look in Follow (Smooth Return): assist %.3f deg (no tracking), pan back at %.3f deg, body = movement direction %.2f deg\n",deg(s.cs.as.a),deg(s.o.pan),deg(s.o.body));
     CHECK(s.cs.as.a==0&&std::fabs(s.o.pan)<.1f*DEG&&adiff(s.o.body,0)<.1f*DEG);}

    // ---- 19. Follow, rider crash and respawn: warp 60 m behind; body assist and camera stay continuous and finite
    {TSim s;s.reset(0);s.follow=true;s.in.assist=true;s.in.autopilot=true;s.dvel[2]=20;s.skip=2;float t=0;Csv csv("alpha4_follow_respawn.csv","t,rider_x,rider_z,assist_deg,pan_deg,body_deg,cam_world_deg");
     s.drone[2]=-10;s.rider[2]=0;
     for(float dt:frames(60,14)){t+=dt;s.drone[2]+=20*dt;s.rider[2]+=(t<5||t>6)?20*dt:0;if(t>=5&&t<5+dt){s.rider[0]=0;s.rider[2]=s.drone[2]-60;}   // respawned behind the drone
        s.step(dt);if(csv.f)fprintf(csv.f,"%.4f,%.2f,%.2f,%.3f,%.3f,%.3f,%.3f\n",t,s.rider[0],s.rider[2],deg(s.cs.as.a),deg(s.o.pan),deg(s.o.body),deg(s.camWorld()));}
     float want=std::atan2(s.rider[0]-s.drone[0],s.rider[2]-s.drone[2]);
     printf("  Follow, rider warped 60 m behind the drone: max body rate %.0f deg/s, max camera rate %.0f deg/s, direction changes %d, end: camera off the rider by %.3f deg, assist %.2f deg\n",
            deg(s.maxBodyRate),deg(s.maxCamRate),s.turnChanges,deg(adiff(s.camWorld(),want)),deg(s.cs.as.a));
     CHECK(deg(s.maxBodyRate)<=120.5f&&deg(adiff(s.camWorld(),want))<1.f&&std::isfinite(s.o.body));}

    // ---- 7. alpha.5d: body alignment (rig::alignStep) in manual Target Lock: the body turns to the rider, the camera stays on him ----
    for(int fps:{30,60,144,0}){
        TSim s;s.reset(0);s.in.assist=false;s.skip=0;
        const float R=150*DEG;s.rider[0]=std::sin(R)*10;s.rider[2]=std::cos(R)*10;   // the rider is 150 deg to the side, the pan limit is 90
        Align al;float ref=0,bodyY=0,maxRate=0,prevBody=0;bool started=false;float tDone=-1,t=0,maxPanErrAfter=0;int ev1=0,done=0;
        Csv csv(fps==60?"alpha5d_align.csv":nullptr,"t,body_deg,ref_deg,offset_deg,pan_deg,camera_world_deg,target_deg");
        for(float dt:frames(fps,8)){
            const bool req=!started&&t>=2.f;if(req)started=true;
            const int ev=alignStep(al,req,true,false,false,s.tr.yaw,ref,dt);ev1+=ev==AL_START;done+=ev==AL_DONE;if(ev==AL_DONE&&tDone<0)tDone=t;
            bodyY=wrap(ref+al.off);s.base.yaw=bodyY;s.step(dt);
            if(t>0)maxRate=std::max(maxRate,adiff(bodyY,prevBody)/dt);prevBody=bodyY;
            if(tDone>=0&&t>tDone+1.f)maxPanErrAfter=std::max(maxPanErrAfter,adiff(s.camWorld(),wrap(s.tr.yaw)));
            if(csv.f)fprintf(csv.f,"%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",t,deg(bodyY),deg(ref),deg(al.off),deg(s.o.pan),deg(s.camWorld()),deg(s.tr.yaw));
            t+=dt;}
        printf("  align %-9s: started %d, done %d at %.2f s, max body rate %.1f deg/s, end: body %+.2f deg (target %+.2f), pan %+.2f deg, camera off the rider %.3f deg, reference %+.2f\n",
            fpsName(fps),ev1,done,tDone,deg(maxRate),deg(bodyY),deg(s.tr.yaw),deg(s.o.pan),deg(maxPanErrAfter),deg(ref));
        CHECK(ev1==1&&done==1&&tDone>2.f&&tDone<5.5f);CHECK(deg(maxRate)<=90.5f);CHECK(adiff(bodyY,s.tr.yaw)<1.f*DEG);CHECK(ref==0&&adiff(s.camWorld(),s.tr.yaw)<1.f*DEG);
        CHECK(std::fabs(s.o.pan)<2*DEG);   // the pan is back near the middle of the gimbal: PAN LIMIT is gone
        CHECK(!s.cs.panLimit);
    }
    {   // an explicit turn ends it; the offset stays (the new body direction is kept); leaving Target Lock eases it back, never faster than 90 deg/s
        Align al;float ref=0;alignStep(al,true,true,false,false,2.f,ref,.016f);for(int i=0;i<10;i++)alignStep(al,false,true,false,false,2.f,ref,.016f);
        const float mid=al.off;CHECK(al.on&&mid>0);
        const int e=alignStep(al,false,true,true,false,2.f,ref,.016f);CHECK(e==AL_END_TURN&&!al.on&&al.off==mid);
        float prev=al.off,worst=0;for(int i=0;i<600;i++){alignStep(al,false,false,false,false,2.f,ref,.016f);worst=std::max(worst,std::fabs(prev-al.off)/.016f);prev=al.off;}
        CHECK(al.off==0&&deg(worst)<=90.5f);
        Align b;b.off=1.f;alignStep(b,false,false,false,true,0,0,.016f);CHECK(b.off==0);   // Movement Direction takes over: no offset
        Align c;CHECK(alignStep(c,true,false,false,false,1.f,0.f,.016f)==AL_NONE&&!c.on);   // not applicable: the request is ignored
        printf("  align: explicit turn ends it (offset kept %.1f deg), leaving Target Lock eases back at <= %.0f deg/s\n",deg(mid),deg(worst));}
    printf("%s: %d checks, %d failed\n",bad?"FAILED":"ok",checks,bad);
    return bad?1:0;
}
