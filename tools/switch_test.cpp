// Offline check of the smooth physical rider switching (switch_plan.h), alpha.5e.   sh tools/switch_test.sh [folder for CSV files]
//  A) PRODUCTION CODE, unit level: swp::band / brake / step.
//  B) SIMPLIFIED MODEL: a point-mass follower (spring law of chase.h: lead + catch-up * error, force = accel * (desired - v), capped at 5.7 * accel) flies from
//     rider A to rider B (scripted, moving); the OLD limit (0.9 * D, 2..60 m/s, climb at up to 9 m/s) against the planner. No terrain, no bubble,
//     no obstacle rules: the minimum separation only shows the distance to rider B and A in the model.
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include "../switch_plan.h"
#include "../rig.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string outDir;
static FILE* openCsv(const char* name,const char* head){if(outDir.empty())return nullptr;FILE* f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);return f;}
struct V{float x=0,y=0,z=0;};
static V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};}static V operator-(V a,V b){return{a.x-b.x,a.y-b.y,a.z-b.z};}static V operator*(V a,float k){return{a.x*k,a.y*k,a.z*k};}
static float len(V a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
struct Rider{V p;V v;};   // moves straight
struct Out{float peakRel=0,peakAcc=0,peakJerk=0,dur=-1,overshoot=0,minSepB=1e9f,minSepA=1e9f,maxSpeed=0,peakRise=0,camRate=0;
    // alpha.6 review (camera path of production, chase.h look block): see Cam below
    float camYawRate=0,camStepDeg=0,dir3d=0,wantJumpDeg=0,minHoriz=1e9f,minDist3=1e9f,acq=-1,camPitchRate=0;};
struct Cfgs{float chase,accel,maxspeed,height;};
static swp::Cfg gSc;static float gPanTau=.9f;
static float gMaxTurn=rig::MAX_TURN,gLat=0;   // the camera turn bound of production (0 = off: the behaviour before the review); a lateral offset of the new rider (m)
// The camera of production (chase.h, "Cinematic framing" block) as a function: the look point is smoothed ("lookresp", snaps when the target jumps > 8 m),
// rig::solve gives the wanted pan / elevation (near-vertical keeps the last pan), a critically damped spring turns the camera (slow for ~1.2 s after a
// switch: `pan`), and after that the picture's hard limit pulls the view back to within 90 % of the half field of view. `half` = half the field of view (rad).
struct Cam{float hS=0,pS=0,hV=0,pV=0,pan=0,lastSw=0,lastWant=0,lastPitchWant=0;V ls;bool have=false,init=true;float wantYaw=0,wantPitch=0;
    void step(V look,V eye,float switchT,float dt,float tauLook,float half,float maxTurn){
        if(switchT>lastSw+1.f)pan=1.f;lastSw=switchT;
        if(!have||len(look-ls)>8)ls=look;have=true;ls=ls+(look-ls)*(1-std::exp(-dt/tauLook));look=ls;
        V d=look-eye;const rig::Aim A=rig::solve(d.x,d.y,d.z,0.f,lastWant);lastWant=A.pan;
        wantYaw=A.pan;float rawPitch=A.elev;wantPitch=std::max(rawPitch,-.436f);wantPitch=std::min(wantPitch,rawPitch+half*.55f);
        if(init){hS=wantYaw;pS=wantPitch;init=false;}
        if(pan>0)pan=std::max(0.f,pan-dt*.8f);
        const float base=std::max(.04f,tauLook);const float tau=base+(std::max(base,gPanTau)-base)*pan*pan*(3-2*pan);
        rig::AimState a{hS,pS,hV,pV};rig::aimStep(a,wantYaw,wantPitch,tau,half,pan<.05f,maxTurn,dt);hS=a.hS;pS=a.pS;hV=a.hV;pV=a.pV;
    }};
// Drone follows rider A (formation: 6 m behind, `height` above); at t = 2 s the pilot picks rider B who is `D` m away. If `again` > 0 a second pick (back to A) follows after `again` s.
static Out run(bool smooth,float D,float vB,float angleDeg,Cfgs C,int fps,float again,FILE* csv,const char* tag,bool toA2=false,bool bubble=false,float half=.6f){
    const float dt=1.f/fps,T=30.f;Rider A{{0,0,0},{0,0,15}},B;const float ang=angleDeg*3.14159f/180.f;
    B.v={0,0,vB};B.p=V{std::sin(ang)*D+gLat,0,std::cos(ang)*D}+A.v*2.f-B.v*2.f;   // D m from rider A at the moment of the pick (t = 2 s), at the angle `ang` from his direction of travel
    V pos=A.p+V{0,C.height,-6},vel=A.v;int target=0;float tSw=-1,tSw2=-1;swp::S sw;swp::Cfg sc=gSc;
    Out o;float t=0;bool arrived=false;V prevV=vel;float prevAcc=0;float switchT=0;V dir0;bool haveDir=false;
    float prevCam=0;bool havePC=false;Cam cam;float pH=0,pP=0,pWant=0;V pDir;bool havePrev=false;bool acqOn=false;
    while(t<T){
        if(t>=2.f&&tSw<0){tSw=t;target=1;switchT=30.f;sw=swp::S{};}
        if(again>0&&tSw>=0&&tSw2<0&&t>=tSw+again){tSw2=t;target=toA2?0:2;switchT=30.f;arrived=false;}
        Rider* R=target==1?&B:&A;if(target==2){static Rider B2;B2=Rider{B.p+V{40,0,0},{0,0,0}};R=&B2;}
        const Rider cur=*R;
        // formation spot: 6 m behind the rider (along his velocity), `height` above
        V dirv=cur.v;float sp=len(dirv);V fw=sp>.5f?dirv*(1/sp):V{0,0,1};
        V goal=cur.p+fw*(-6.f)+V{0,C.height,0};
        V lead=cur.v;lead.y=0;
        V desired=lead+(goal-pos)*C.chase;
        {float dl=len(desired);if(dl>C.maxspeed)desired=desired*(C.maxspeed/dl);}
        float Dg=len(goal-pos);
        if(switchT>0){switchT-=dt;
            if(smooth){V relv=vel-lead;swp::V2 act{relv.x,relv.z};
                if(!sw.active||switchT>=30.f-1.5f*dt)swp::begin(sw,act,vel.y);
                swp::V2 rc=swp::step(sw,sc,{goal.x-pos.x,goal.z-pos.z},C.maxspeed,act,dt);
                V rel=desired-lead;rel.y=0;float rm=len(rel),cm=swp::len(rc);if(!(rm<=cm&&rel.x*rc.x+rel.z*rc.z>=0)){desired.x=lead.x+rc.x;desired.z=lead.z+rc.z;}   // (the follower's own demand only where it is smaller AND points the same way)
                float riseY=swp::riseStep(sw,Dg,std::min(cur.p.y+2.f+Dg*.15f,cur.p.y+12.f),pos.y,dt);if(riseY>0)desired.y=std::max(desired.y,riseY);
                desired.y=swp::vertical(sw,std::clamp(desired.y,-9.f,9.f),pos.y-goal.y,dt);}
            else{if(Dg>10.f)desired.y=std::max(desired.y,(std::min(cur.p.y+2.f+Dg*.15f,cur.p.y+12.f)-pos.y)*2.f);
                V rel=desired-lead;float lim=std::clamp(Dg*.9f,2.f,60.f);if(len(rel)>lim)desired=lead+rel*(lim/len(rel));}
            if(Dg<(smooth?.5f:2.5f))switchT=0;}
        desired.y=std::clamp(desired.y,-9.f,9.f);
        V force=(desired-vel)*C.accel;{float fl=len(force),fm=C.accel*5.7f;if(fl>fm)force=force*(fm/fl);}
        vel=vel+force*dt;pos=pos+vel*dt;
        A.p=A.p+A.v*dt;B.p=B.p+B.v*dt;t+=dt;
        if(bubble){   // production: nobody is closer than 3.0 m (the target) / 2.2 m (other riders) to the eye (chase.h)
            const Rider* rs[2]={&A,&B};for(int k=0;k<2;k++){V q=rs[k]->p+V{0,1,0};float R=(k==(target==1?1:0))?3.0f:2.2f;V dd=pos-q;float L=len(dd);
                if(L<R){if(L<.05f){dd={0,1,0};L=1;}V o=q+dd*(R/L);pos.x=o.x;pos.y=std::max(o.y,pos.y);pos.z=o.z;}}}
        {   // the production camera chain, every frame (it follows rider A before the switch)
            const Rider& tg=target==1?B:(target==2?*R:A);V look=tg.p+V{0,1,0};
            cam.step(look,pos,switchT,dt,.06f,half,gMaxTurn);
            V d=look-pos;float dl=len(d);const float hh=std::hypot(d.x,d.z);
            if(tSw>=0){
                const float dy=std::fabs(rig::wrap(cam.hS-pH)),dp=std::fabs(cam.pS-pP);
                if(havePrev){o.camYawRate=std::max(o.camYawRate,dy/dt);o.camStepDeg=std::max(o.camStepDeg,dy*57.2958f);o.camPitchRate=std::max(o.camPitchRate,dp/dt);
                    o.wantJumpDeg=std::max(o.wantJumpDeg,std::fabs(rig::wrap(cam.wantYaw-pWant))*57.2958f);
                    if(dl>1e-3f){V n=d*(1/dl);float c=std::clamp(n.x*pDir.x+n.y*pDir.y+n.z*pDir.z,-1.f,1.f);o.dir3d=std::max(o.dir3d,std::acos(c)/dt);}}
                if(target==1){o.minHoriz=std::min(o.minHoriz,hh);o.minDist3=std::min(o.minDist3,dl);
                    if(o.acq<0){const float ey=std::fabs(rig::wrap(cam.wantYaw-cam.hS)),ep=std::fabs(cam.wantPitch-cam.pS);if(!acqOn&&(ey>.2f))acqOn=true;if(acqOn&&ey<.0873f&&ep<.0873f)o.acq=t-tSw;}}   // acquisition: the camera within 5 deg of its aim after it was further off
                havePrev=true;}
            pH=cam.hS;pP=cam.pS;pWant=cam.wantYaw;if(dl>1e-3f)pDir=d*(1/dl);
        }
        if(tSw>=0){V relv=vel-lead;relv.y=0;float rv=len(relv);o.peakRel=std::max(o.peakRel,rv);o.maxSpeed=std::max(o.maxSpeed,len(vel));
            float acc=len(force);o.peakAcc=std::max(o.peakAcc,acc);if(t>tSw+dt*2)o.peakJerk=std::max(o.peakJerk,std::fabs(acc-prevAcc)/dt);prevAcc=acc;
            o.peakRise=std::max(o.peakRise,vel.y);
            if(target==1){o.minSepB=std::min(o.minSepB,len(pos-(B.p+V{0,1,0})));}
            o.minSepA=std::min(o.minSepA,len(pos-(A.p+V{0,1,0})));
            // camera: direction to the target rider (rate)
            V d=cur.p+V{0,1,0}-pos;float dl=len(d);if(dl>1e-3f){float yaw=std::atan2(d.x,d.z),pit=std::atan2(d.y,std::hypot(d.x,d.z));float c=std::fabs(std::remainder(yaw-prevCam,6.28318f));(void)pit;if(havePC)o.camRate=std::max(o.camRate,c/dt);prevCam=yaw;havePC=true;}
            if(!arrived&&switchT<=0&&Dg<1.5f&&len(V{vel.x-lead.x,0,vel.z-lead.z})<1.5f){arrived=true;o.dur=t-tSw-(tSw2>=0?(tSw2-tSw):0);}
            if(target==1&&!arrived){V toGoal=goal-pos;toGoal.y=0;}   // (overshoot below)
        }
        if(csv&&tSw>=0&&int(t*1000)%std::max(1,1000/30)<int(1000.f/fps)+1)fprintf(csv,"%s,%s,%.0f,%.0f,%d,%.3f,%.2f,%.2f,%.2f,%.2f,%.2f\n",tag,smooth?"smooth":"old",D,vB,fps,t,pos.y,len(V{vel.x-lead.x,0,vel.z-lead.z}),len(vel),len(goal-pos),len(force));
        if(arrived&&t>tSw+25.f)break;
        // overshoot: how far the drone went PAST the formation spot, along the way it came (in the frame of the spot)
        if(target==1&&t>tSw+dt){if(!haveDir){V g0=goal-pos;g0.y=0;float l=len(g0);if(l>1e-3f){dir0=g0*(1/l);haveDir=true;}}
            else{V off=pos-goal;off.y=0;o.overshoot=std::max(o.overshoot,off.x*dir0.x+off.z*dir0.z);}}
    }
    return o;
}
int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    printf("== A) production code, unit level ==\n");
    CHECK(swp::band(0)==3.f&&swp::band(10)==6.f&&swp::band(30)==12.f&&swp::band(100)==26.f&&swp::band(1000)==40.f);
    {bool mono=true;float p=0;for(float d=0;d<400;d+=.5f){float b=swp::band(d);if(b<p-1e-4f)mono=false;p=b;}CHECK(mono);}
    {swp::Cfg c;CHECK(swp::brake(c,0)==c.creep&&swp::brake(c,50)>swp::brake(c,10));}
    // the command itself: bounded acceleration and jerk, from rest, at 30 / 60 / 144 fps; it arrives
    for(int fps:{30,60,144}){swp::S s;swp::Cfg c;swp::begin(s,{});float vmax=0,amax=0,jmax=0,t=0;float D=200;swp::V2 pa;
        while(D>.5f&&t<60){float dt=1.f/fps;auto v=swp::step(s,c,{0,D},75,s.rc,dt);D-=v.z*dt;t+=dt;vmax=std::max(vmax,swp::len(v));amax=std::max(amax,swp::len(s.ra));if(t>dt*2)jmax=std::max(jmax,swp::len({s.ra.x-pa.x,s.ra.z-pa.z})/dt);pa=s.ra;}
        printf("  200 m at %3d fps: arrived after %.1f s, peak %.1f m/s, acceleration up to %.1f m/s2, jerk up to %.1f m/s3, final distance %.2f m\n",fps,t,vmax,amax,jmax,D);
        CHECK(D<=.55f&&t<40&&vmax<=26.f*1.05f&&amax<=c.aDown+1e-3f&&jmax<=c.jerk*2+1.f);}
    {swp::S s;swp::Cfg c;swp::begin(s,{0,50});swp::V2 v;for(int i=0;i<60*12;i++)v=swp::step(s,c,{0,5},75,s.rc,1.f/60);CHECK(swp::len(v)<=swp::band(5)+.5f);}   // far too fast for a 5 m switch: it brakes (bounded) to the band
    {swp::S s;swp::Cfg c;swp::begin(s,{0,3});swp::V2 v;for(int i=0;i<60*20;i++)v=swp::step(s,c,{0,500},30,s.rc,1.f/60);CHECK(swp::len(v)<=30*c.capK+.01f);}   // never above 60 % of the follower's top speed
    // a reversal (the new rider is on the other side): the command brakes THROUGH zero within the limits, never jumps
    {swp::S s;swp::Cfg c;swp::begin(s,{0,15});float maxStep=0;swp::V2 prev=s.rc;float tZero=-1;for(int i=0;i<60*6;i++){auto v=swp::step(s,c,{0,-40},75,s.rc,1.f/60);maxStep=std::max(maxStep,swp::len({v.x-prev.x,v.z-prev.z}));if(tZero<0&&v.z<=0)tZero=i/60.f;prev=v;}
     printf("  reversal from 15 m/s: through zero after %.1f s, largest step of the command %.3f m/s per frame\n",tZero,maxStep);CHECK(tZero>15.f/c.aDown*.8f&&maxStep<=c.aDown/60.f*1.01f);}
    // the command does not run away from a drone that cannot follow
    {swp::S s;swp::Cfg c;swp::begin(s,{0,0});for(int i=0;i<60*10;i++)swp::step(s,c,{0,200},75,{0,1},1.f/60);CHECK(swp::len(s.rc)<=1.f+c.lagMax+.01f);}
    {swp::S s;float m=0,p=0,dmax=0;for(int i=0;i<600;i++){float v=swp::riseStep(s,50,10,0,1.f/60);m=std::max(m,v);dmax=std::max(dmax,std::fabs(v-p)*60);p=v;}CHECK(m<=4.f+1e-4f&&dmax<=5.f+.01f);swp::S q;CHECK(swp::riseStep(q,5,10,0,.016f)==0);}

    printf("== B) switching in the simplified follower model ==\n");
    FILE* sm=openCsv("switch_compare.csv","setup,limit,distance_m,rider_speed_ms,angle_deg,peak_rel_speed_ms,peak_force_ms2,peak_force_jerk_ms3,duration_s,overshoot_m,min_sep_new_m,min_sep_old_m,peak_climb_ms,yaw_atan2_rate_degs,look_dir3d_rate_degs");
    FILE* tr=openCsv("switch_traces.csv","scenario,limit,distance_m,rider_speed_ms,fps,t,drone_y,rel_speed,speed,dist_to_goal,force");
    struct Su{const char* name;Cfgs c;};Su sus[]={{"5C default",{3.4f,10.5f,75,1.25f}},{"tester",{1.f,4.f,100,1.4f}},{"Broadcast",{1.f,4.f,45,4.f}}};
    for(auto& su:sus){
        printf("  -- %s (catch-up %.1f, acceleration %.1f, max %.0f m/s) --\n  %6s %6s %5s | %-6s %7s %7s %8s %6s %6s %6s %6s %7s\n",su.name,su.c.chase,su.c.accel,su.c.maxspeed,"D m","rider","deg","limit","rel m/s","force","jerk","dur s","over m","sepB","climb","camRt");
        for(float D:{5.f,20.f,60.f,150.f})for(float vB:{0.f,15.f,30.f})for(float ang:{0.f,90.f,180.f}){
            if(ang!=0&&!(vB==15.f))continue;   // the full grid only in a line; the sides and the opposite way once at 15 m/s
            Out a=run(false,D,vB,ang,su.c,60,0,nullptr,"");Out b=run(true,D,vB,ang,su.c,60,0,(D==60&&vB==15&&ang==0)||D==150?tr:nullptr,su.name);
            for(int k=0;k<2;k++){const Out& o=k?b:a;
                printf("  %6.0f %6.0f %5.0f | %-6s %7.1f %7.1f %8.0f %6.1f %6.1f %6.2f %6.1f %7.0f\n",D,vB,ang,k?"smooth":"old",o.peakRel,o.peakAcc,o.peakJerk,o.dur,o.overshoot,o.minSepB,o.peakRise,o.camRate*57.2958f);
                if(sm)fprintf(sm,"%s,%s,%.0f,%.0f,%.0f,%.2f,%.2f,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f\n",su.name,k?"smooth":"old",D,vB,ang,o.peakRel,o.peakAcc,o.peakJerk,o.dur,o.overshoot,o.minSepB,o.minSepA,o.peakRise,o.camRate*57.2958f,o.dir3d*57.2958f);}
            CHECK(std::isfinite(b.peakRel)&&b.dur>0&&b.dur<30);
            CHECK(b.minSepB>2.5f||D<8||ang==180);                 // never inside the safety bubble of the new rider
            CHECK(b.peakRel<=std::max(swp::band(D)+6.f,std::fabs(15.f-vB)+1.f));   // the relative speed stays inside the band (plus the follower's own spring at the end)
            if(D>=60&&vB<=15)CHECK(b.peakRel<a.peakRel*.75f+1);   // a far switch no longer starts at the old 60 m/s ceiling
            CHECK(b.overshoot<std::max(3.f,D*.04f)+1.f);
            CHECK(b.peakRise<=4.5f);}}
    // ---- C) the camera through the transition (alpha.6 review: switch_compare.csv showed cam_rate 10 798 deg/s in the 180 deg cases) ----
    // That column is the yaw of the direction to the rider by atan2, per frame. When the drone passes the new rider on the same line (the rider BEHIND the old
    // one on the same line: he is passed at about 0 m horizontal distance) the yaw changes by 180 deg between two frames = 180 x fps deg/s. Here: the same
    // cases through the production camera chain (Cam above) with the production safety bubble, at 30 / 60 / 144 fps, and the true 3D angle of the look direction.
    {FILE* cm=openCsv("switch_camera.csv","setup,limit,turn_bound,fps,distance_m,rider_speed_ms,angle_deg,duration_s,min_dist3_m,min_horiz_m,want_yaw_jump_deg,cam_yaw_rate_degs,cam_max_frame_step_deg,cam_pitch_rate_degs,dir3d_rate_degs,yaw_geom_rate_degs,acquire_s");
     printf("== C) production camera chain through the switch (3.0 m bubble, half field of view 0.6 rad) ==\n");
     float worstStep[3]={0,0,0};float worstRate[3]={0,0,0};int flips[3]={0,0,0};
     for(auto& su:sus)for(float D:{5.f,20.f,60.f,150.f})for(float vB:{0.f,15.f,30.f})for(float ang:{0.f,90.f,180.f})for(int k=0;k<2;k++)for(int fi=0;fi<3;fi++)for(int bnd=0;bnd<2;bnd++){
        const int fps=fi==0?30:fi==1?60:144;gMaxTurn=bnd?rig::MAX_TURN:0.f;Out o=run(k==1,D,vB,ang,su.c,fps,0,nullptr,"",false,true);gMaxTurn=rig::MAX_TURN;
        if(cm)fprintf(cm,"%s,%s,%s,%d,%.0f,%.0f,%.0f,%.2f,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f\n",su.name,k?"smooth":"old",bnd?"360deg/s":"off",fps,D,vB,ang,o.dur,o.minDist3,o.minHoriz,o.wantJumpDeg,o.camYawRate*57.2958f,o.camStepDeg,o.camPitchRate*57.2958f,o.dir3d*57.2958f,o.camRate*57.2958f,o.acq);
        if(bnd)CHECK(o.camYawRate<=rig::MAX_TURN+1e-3f);
        if(k==1&&bnd==0){worstStep[fi]=std::max(worstStep[fi],o.camStepDeg);worstRate[fi]=std::max(worstRate[fi],o.camYawRate*57.2958f);if(o.camStepDeg>20.f)flips[fi]++;}}
     printf("  smooth switches, all set-ups and cases: largest camera step in ONE frame %.1f / %.1f / %.1f deg, largest camera yaw rate %.0f / %.0f / %.0f deg/s, cases with a step > 20 deg: %d / %d / %d (30 / 60 / 144 fps)\n",worstStep[0],worstStep[1],worstStep[2],worstRate[0],worstRate[1],worstRate[2],flips[0],flips[1],flips[2]);
     // lateral offset of the new rider (a real track is not a line) and the bound on the turn of one frame: before / after, 30 / 60 / 144 fps
     {FILE* lc=openCsv("switch_camera_lateral.csv","fps,lateral_m,turn_bound,duration_s,min_horiz_m,want_yaw_jump_deg,cam_max_frame_step_deg,cam_yaw_rate_degs,acquire_s");
      float stepB=0,stepA=0;bool same=true;
      for(int fps:{30,60,144})for(float lat:{0.f,.5f,1.f,2.f,4.f,8.f})for(int bound=0;bound<2;bound++){
         gLat=lat;gMaxTurn=bound?rig::MAX_TURN:0.f;Out o=run(true,60,15,180,sus[2].c,fps,0,nullptr,"",false,true);
         if(lc)fprintf(lc,"%d,%.1f,%s,%.2f,%.2f,%.1f,%.1f,%.1f,%.2f\n",fps,lat,bound?"360deg/s":"off",o.dur,o.minHoriz,o.wantJumpDeg,o.camStepDeg,o.camYawRate*57.2958f,o.acq);
         if(bound){stepA=std::max(stepA,o.camStepDeg);CHECK(o.camYawRate<=rig::MAX_TURN+1e-3f);}else stepB=std::max(stepB,o.camStepDeg);}
      gLat=0;gMaxTurn=rig::MAX_TURN;if(lc)fclose(lc);
      printf("  Broadcast, 60 m, rider 15 m/s behind on the line, lateral offset 0..8 m: largest camera step in one frame %.1f deg without the bound, %.1f deg with it (largest over 30/60/144 fps; the bound is %.1f / %.1f / %.1f deg per frame)\n",stepB,stepA,360.f/30,360.f/60,360.f/144);
      // the bound changes nothing where the camera never turns faster than the bound: those cases are bit-identical with it (physical motion, duration, acquisition)
      int cmp=0,tot=0,acts=0,hard=0;for(auto& su:sus)for(float D:{5.f,20.f,60.f,150.f})for(float vB:{0.f,15.f,30.f})for(float ang:{0.f,90.f,180.f})for(int fps:{30,60,144}){
         gMaxTurn=0;Out a=run(true,D,vB,ang,su.c,fps,0,nullptr,"",false,true);gMaxTurn=rig::MAX_TURN;Out b=run(true,D,vB,ang,su.c,fps,0,nullptr,"",false,true);
         tot++;if(a.camYawRate<=rig::MAX_TURN){cmp++;if(a.camYawRate!=b.camYawRate||a.dur!=b.dur||a.acq!=b.acq)same=false;}else{acts++;if(a.camStepDeg>=60.f)hard++;}}
      printf("  grid of %d cases (3 set-ups x 36 x 3 frame rates, smooth, bubble): %d never turn faster than 360 deg/s and are identical with and without the bound: %s; the bound acts in %d (of these %d would have stepped >= 60 deg in one frame)\n",tot,cmp,same?"yes":"NO",acts,hard);CHECK(same&&cmp>200);
      CHECK(stepA<=360.f/30+.01f&&stepB>100.f);}
     // ---- D) switching responsiveness (evaluation: Cinematic = today's values) and earlier camera acquisition ----
     {struct Pr{const char* name;swp::Cfg c;};
      swp::Cfg cin,bal,fast;bal.aUp=6.f;bal.aDown=8.f;bal.jerk=24.f;bal.capK=.75f;bal.bandK=1.3f;fast.aUp=9.f;fast.aDown=11.f;fast.jerk=45.f;fast.capK=.9f;fast.bandK=1.7f;
      const Pr prs[]={{"Cinematic",cin},{"Balanced",bal},{"Fast",fast}};
      FILE* pc=openCsv("switch_presets.csv","preset,setup,distance_m,rider_speed_ms,angle_deg,duration_s,peak_rel_speed_ms,peak_force_ms2,peak_force_jerk_ms3,min_sep_new_m,peak_climb_ms,acquire_s,cam_max_frame_step_deg");
      printf("  responsiveness presets (Broadcast and tester set-ups, line cases + 180 deg, bubble on, 60 fps): duration s / peak force m/s2 / jerk m/s3 / acquire s\n");
      for(auto& pr:prs){gSc=pr.c;float dsum=0,dmax=0,fmax=0,jmax=0,asum=0;int n=0,na=0;
         for(int si=1;si<3;si++)for(float D:{20.f,60.f,150.f})for(float vB:{0.f,15.f,30.f})for(float ang:{0.f,180.f}){
            Out o=run(true,D,vB,ang,sus[si].c,60,0,nullptr,"",false,true);
            if(pc)fprintf(pc,"%s,%s,%.0f,%.0f,%.0f,%.2f,%.2f,%.2f,%.1f,%.2f,%.2f,%.2f,%.1f\n",pr.name,sus[si].name,D,vB,ang,o.dur,o.peakRel,o.peakAcc,o.peakJerk,o.minDist3,o.peakRise,o.acq,o.camStepDeg);
            dsum+=o.dur;dmax=std::max(dmax,o.dur);fmax=std::max(fmax,o.peakAcc);jmax=std::max(jmax,o.peakJerk);n++;if(o.acq>=0){asum+=o.acq;na++;}
            CHECK(o.dur>0&&std::isfinite(o.peakAcc)&&o.camYawRate<=rig::MAX_TURN+1e-3f);}
         printf("   %-9s mean duration %.1f s (max %.1f), peak force %.1f, jerk up to %.0f, mean camera acquisition %.2f s\n",pr.name,dsum/n,dmax,fmax,jmax,na?asum/na:-1.f);}
      gSc=swp::Cfg{};
      // earlier camera acquisition while the drone keeps repositioning: the slow phase of the camera after a pick (tau 0.9 s -> shorter)
      FILE* ac=openCsv("switch_acquire.csv","pan_tau_s,distance_m,acquire_s,cam_max_yaw_rate_degs,duration_s");
      for(float pt:{.9f,.6f,.4f,.25f}){gPanTau=pt;float asum=0;int na=0;float rmax=0;
         for(float D:{20.f,60.f,150.f})for(float ang:{90.f,180.f}){const float vB=15.f;Out o=run(true,D,vB,ang,sus[2].c,60,0,nullptr,"",false,true);if(ac)fprintf(ac,"%.2f,%.0f,%.2f,%.0f,%.2f\n",pt,D,o.acq,o.camYawRate*57.2958f,o.dur);if(o.acq>=0){asum+=o.acq;na++;}rmax=std::max(rmax,o.camYawRate*57.2958f);}
         printf("   camera slow phase tau %.2f s: mean acquisition %.2f s (5 deg of the aim), highest camera yaw rate %.0f deg/s, the drone's own duration unchanged\n",pt,na?asum/na:-1.f,rmax);}
      gPanTau=.9f;if(pc)fclose(pc);if(ac)fclose(ac);}
     if(cm)fclose(cm);}
    // a new selection during a transition (back to A after 1.5 s, or to a third rider): starts from the drone's own state, no stall, no jump of the command
    for(float again:{.7f,1.5f,3.f}){Out o=run(true,60,15,0,sus[1].c,60,again,tr,"repeat",true);Out q=run(false,60,15,0,sus[1].c,60,again,nullptr,"",true);
        printf("  second selection %.1f s into a 60 m switch (tester set-up): peak force %.1f (old %.1f) m/s2, jerk %.0f (old %.0f), arrived after %.1f s\n",again,o.peakAcc,q.peakAcc,o.peakJerk,q.peakJerk,o.dur);
        CHECK(std::isfinite(o.peakAcc)&&o.peakAcc<q.peakAcc*.8f&&o.peakJerk/60.f<=.3f*sus[1].c.accel*5.7f&&o.dur>0);}   // the force never saturates and never steps by more than 30 % of its limit in one frame
    // frame rates
    {Out a=run(true,60,15,0,sus[1].c,30,0,nullptr,""),b=run(true,60,15,0,sus[1].c,60,0,nullptr,""),c=run(true,60,15,0,sus[1].c,144,0,nullptr,"");
     printf("  60 m at 30 / 60 / 144 fps: duration %.1f / %.1f / %.1f s, peak relative speed %.1f / %.1f / %.1f m/s\n",a.dur,b.dur,c.dur,a.peakRel,b.peakRel,c.peakRel);
     CHECK(std::fabs(a.dur-b.dur)<1.f&&std::fabs(c.dur-b.dur)<.6f&&std::fabs(a.peakRel-b.peakRel)<2.f);}
    if(sm)fclose(sm);if(tr)fclose(tr);
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"switch test ok\n");return bad!=0;
}
