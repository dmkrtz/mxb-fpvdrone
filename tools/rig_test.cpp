// Offline check of the 1.4 alpha.3 rig (rig.h): movement reference, body heading, gimbal, springs, relay bytes.
// No game, no Windows:   sh tools/rig_test.sh [folder for the trajectory CSV files]
// The free-flight loop below (Sim::step) is the Stabilized manual branch of drone.h, statement by statement, calling the same
// rig.h functions (only the game parts - ground, riders, waypoints - are left out). Numbers are printed for the report.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <functional>
#include "../rig.h"
#include "../input_core.h"
using namespace rig;
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static float deg(float r){return r/DEG;}
static float adiff(float a,float b){return std::fabs(wrap(a-b));}
static std::string outDir;

// ---------- drone.h, Stabilized manual flight (alpha.3) ----------
struct Sim{
    Ref ref;Body body;Gimbal gim;bool md=false;float turnIdle=1e9f,yawRate=0;
    float pos[3]={0,0,0},vel[3]={0,0,0},acc[3]={0,0,0};
    bool cine=true;int bh=0;float speed=18;float lim=45*DEG;float rearm=NEUTRAL_MIN;
    bool legacy=false;   // 1.3.2 coupling: the stick moves relative to the body (what 1.4 must never do)
    float maxBodyStep=0,maxCamStep=0;
    void reset(float yaw){resetRef(ref,yaw);resetBody(body,yaw);resetGimbal(gim,yaw);yawRate=0;turnIdle=1e9f;md=false;
        for(int i=0;i<3;i++)pos[i]=vel[i]=acc[i]=0;}
    float camWorld()const{return wrap(body.yaw+gim.pan);}
    void step(float forward,float strafe,float turn,float panIn,float dt){
        float b0=body.yaw,c0=camWorld();
        yawRate+=(turn*1.65f-yawRate)*(1-std::exp(-dt*10.f));
        const float dTurn=dt*yawRate;
        turnIdle=(std::fabs(turn)>.05f||std::fabs(yawRate)>.02f)?0.f:std::min(turnIdle+dt,1e9f);
        {bool m=cine&&bh==0;if(md&&!m)resetRef(ref,body.yaw);md=m;}
        updateRef(ref,std::hypot(forward,strafe),dTurn,md,camWorld(),dt,rearm);
        if(legacy)ref.yaw=body.yaw;
        if(md)body.yaw=wrap(body.yaw+dTurn);else body.yaw=ref.yaw;turnRig(gim,dTurn);
        float target[3];{float h[2];intent(ref.yaw,forward,strafe,speed,h);target[0]=h[0];target[1]=0;target[2]=h[1];}
        momentum(vel,acc,target,false,dt);
        for(int i=0;i<3;i++)pos[i]+=vel[i]*dt;
        if(md){bool in=ref.engaged;movementDirection(body,in?target[0]:vel[0],in?target[2]:vel[2],dt,turnIdle<HOLD_AFTER);}
        gimbalStep(gim,body.yaw,cine?GimbalMode::FreeLook:GimbalMode::Fixed,panIn,lim,dt,!md);
        if(dt>0){maxBodyStep=std::max(maxBodyStep,adiff(body.yaw,b0)/dt);maxCamStep=std::max(maxCamStep,adiff(camWorld(),c0)/dt);}
    }
};
struct Csv{FILE* f=nullptr;Csv(const char* name,const char* head){if(outDir.empty()||!name)return;f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);}
    ~Csv(){if(f)fclose(f);}};
// Frame times: n per second, or 60 fps with one 100 ms stall per second (54 x 1/60 + 0.1 = exactly 1 s).
static std::vector<float> frames(int fps,float seconds){
    std::vector<float> v;int secs=int(std::lround(seconds));
    for(int s=0;s<secs;s++){if(fps>0)for(int i=0;i<fps;i++)v.push_back(1.f/fps);else{for(int i=0;i<54;i++){v.push_back(1.f/60);if(i==20)v.push_back(.1f);}}}
    return v;}
static const char* fpsName(int f){static char b[16];if(f>0)snprintf(b,16,"%d fps",f);else snprintf(b,16,"60+stall");return b;}

int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    printf("rig_test (1.4 alpha.3)\n");
    // ---- 1. wrap: (-pi, pi], crossing +-180
    CHECK(std::fabs(wrap(PI)-PI)<1e-6f);CHECK(std::fabs(wrap(-PI)-PI)<1e-6f);CHECK(std::fabs(wrap(3*PI/2)+PI/2)<1e-5f);
    CHECK(std::fabs(wrap(179*DEG-(-179*DEG))-(-2*DEG))<1e-5f);CHECK(wrap(NAN)==0);

    // ---- 2. reference scenario (concept 2 / 18.2): rider straight on, drone 8 m behind, 5 m right, 3 m up, body forward
    {Aim a=solve(-5,-3,8,0,0);
     printf("  reference: pan %.3f deg (want -32.0), tilt %.3f deg (want -17.6)\n",deg(a.pan),deg(a.elev));
     CHECK(std::fabs(deg(a.pan)+32.005f)<.01f);CHECK(std::fabs(deg(a.elev)+17.641f)<.01f);
     // the same scene turned to any heading (also across +-180): same pan / tilt relative to the body
     float worst=0;
     for(float psi:{37.f,90.f,179.9f,-179.9f,180.f,-90.f,123.4f}){float p=psi*DEG,s=std::sin(p),c=std::cos(p);
        float dx=-5*c+8*s,dz=5*s+8*c;   // d_b = (-5,-3,8) in a frame turned by psi: d_w = r*x + f*z
        Aim b=solve(dx,-3,dz,p,0);worst=std::max(worst,std::max(std::fabs(deg(b.pan-a.pan)),std::fabs(deg(b.elev-a.elev))));}
     printf("  reference turned to 7 headings incl. +-180: worst difference %.5f deg\n",worst);CHECK(worst<.001f);
     // the camera built from it (rig::basis, the matrix drone.h hands the game) looks exactly at the rider
     float x[3],y[3],z[3];basis(0+a.pan,a.elev,x,y,z);float L=std::sqrt(25+9+64.f);
     float dot=(z[0]*-5+z[1]*-3+z[2]*8)/L;printf("  camera axis vs. rider direction: cos = %.7f (angle %.4f deg)\n",dot,deg(std::acos(std::min(1.f,dot))));
     CHECK(dot>.99999f);
     // orthonormal camera at any yaw / near-vertical pitch
     float wo=0;for(float yw=-PI;yw<=PI;yw+=.37f)for(float pt:{-1.43f,-.7f,0.f,.9f,1.43f,1.5707f}){basis(yw,pt,x,y,z);
        auto d=[](float*a,float*b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        wo=std::max({wo,std::fabs(d(x,y)),std::fabs(d(x,z)),std::fabs(d(y,z)),std::fabs(d(x,x)-1),std::fabs(d(y,y)-1),std::fabs(d(z,z)-1)});}
     printf("  camera basis orthonormal (yaw all round, pitch up to 90 deg): worst error %.2e\n",wo);CHECK(wo<1e-5f);}
    // near-vertical: the pan keeps its last value, the tilt runs
    {Aim a=solve(.1f,-10,.1f,0,.5f);CHECK(a.steep&&a.pan==.5f&&std::fabs(deg(a.elev)+89.19f)<.05f);
     Aim b=solve(.0f,10,.0f,1.f,-.3f);CHECK(b.steep&&b.pan==-.3f&&std::fabs(deg(b.elev)-90)<.01f);
     Aim c=solve(0,-10,.31f,0,.5f);CHECK(!c.steep&&std::fabs(c.pan)<1e-6f);
     printf("  near-vertical target: pan held (0.5 rad), tilt %.2f deg; straight above: %.2f deg\n",deg(a.elev),deg(b.elev));}

    // ---- 3. reference scenario flown: parallel to the rider, camera panned around, body and path unaffected
    {Sim s;s.speed=10;s.reset(0);s.pos[0]=5;s.pos[1]=3;s.pos[2]=-8;s.vel[2]=10;
     Csv csv("alpha3_reference.csv","t,drone_x,drone_y,drone_z,rider_z,body_deg,ref_deg,fpv_pan_deg,fpv_tilt_deg,action_yaw_deg,freelook_pan_deg");
     float rz=0,worstPan=0,worstTilt=0,worstX=0,worstBody=0,worstAction=0,t=0;
     const float dt=1/60.f;
     for(int i=0;i<600;i++){t+=dt;
        float panIn=(i>120&&i<240)?1.f:(i>300&&i<420)?-1.f:0.f;   // the pilot pans the Free Look camera right, then left
        s.step(1,0,0,panIn,dt);rz+=10*dt;
        float d[3]={0-s.pos[0],0-s.pos[1],rz-s.pos[2]};Aim a=solve(d[0],d[1],d[2],s.body.yaw,0);
        worstPan=std::max(worstPan,std::fabs(deg(a.pan)+32.005f));worstTilt=std::max(worstTilt,std::fabs(deg(a.elev)+17.641f));
        worstX=std::max(worstX,std::fabs(s.pos[0]-5));worstBody=std::max(worstBody,std::fabs(deg(s.body.yaw)));
        worstAction=std::max(worstAction,std::fabs(deg(s.body.yaw)));   // Action camera = body (fixed mount, concept 5.4)
        if(csv.f)fprintf(csv.f,"%.4f,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",t,s.pos[0],s.pos[1],s.pos[2],rz,deg(s.body.yaw),deg(s.ref.yaw),deg(a.pan),deg(a.elev),deg(s.body.yaw),deg(s.gim.pan));}
     printf("  reference flown 10 s at 10 m/s with Free Look panning +-45 deg: target-lock pan off by <= %.4f deg, tilt <= %.4f deg,\n"
            "    lateral drift %.5f m, body / Action yaw off by <= %.4f deg\n",worstPan,worstTilt,worstX,worstBody);
     CHECK(worstPan<.01f&&worstTilt<.01f&&worstX<1e-3f&&worstBody<1e-3f&&worstAction<1e-3f);}

    // ---- 4. circle test (concept 18.2): LS full right 10 s in Movement Direction = straight line, body turns once and stays
    {struct R{float x,z,lat,body,cam,maxRate;};std::vector<R> res;
     for(int fps:{30,60,144,0}){Sim s;s.reset(0);
        Csv csv(fps==60?"alpha3_circle_md.csv":nullptr,"t,x,z,ref_deg,body_deg,cam_world_deg,pan_deg");
        float t=0,lat=0;for(float dt:frames(fps,10)){t+=dt;s.step(0,1,0,0,dt);lat=std::max(lat,std::fabs(s.pos[2]));
            if(csv.f)fprintf(csv.f,"%.4f,%.4f,%.4f,%.3f,%.3f,%.3f,%.3f\n",t,s.pos[0],s.pos[2],deg(s.ref.yaw),deg(s.body.yaw),deg(s.camWorld()),deg(s.gim.pan));}
        res.push_back({s.pos[0],s.pos[2],lat,deg(s.body.yaw),deg(s.camWorld()),deg(s.maxBodyStep)});
        printf("  circle test %-9s: after 10 s x %.3f m, off the line %.6f m, body %.3f deg, camera %.3f deg, ref %.3f deg, max body rate %.1f deg/s\n",
               fpsName(fps),s.pos[0],lat,deg(s.body.yaw),deg(s.camWorld()),deg(s.ref.yaw),deg(s.maxBodyStep));
        CHECK(lat<1e-4f);CHECK(std::fabs(deg(s.body.yaw)-90)<.5f);CHECK(std::fabs(deg(s.ref.yaw))<1e-4f);CHECK(deg(s.maxBodyStep)<=120.01f);
        CHECK(std::fabs(deg(s.camWorld())-45)<.01f);}   // the camera held its direction until the 45 deg limit dragged it along
     float dx=0,db=0;for(auto& r:res){dx=std::max(dx,std::fabs(r.x-res[1].x));db=std::max(db,std::fabs(r.body-res[1].body));}
     // (the position difference is the 1.3.2 momentum spring, unchanged by decision: its sub-step differs per frame rate, ~0.1 %)
     printf("  circle test 30 / 60 / 144 fps / stalls: position differs by <= %.3f m (of %.1f m = %.2f %%), body by <= %.4f deg\n",dx,res[1].x,dx/res[1].x*100,db);
     CHECK(dx<.3f&&db<.05f);
     // what 1.4 avoids: the stick relative to a body that turns to the movement flies a circle (concept 4.1)
     Sim l;l.legacy=true;l.reset(0);Csv csv("alpha3_circle_legacy_coupling.csv","t,x,z,body_deg");float t=0,mnx=1e9,mxx=-1e9,mnz=1e9,mxz=-1e9,turned=0;
     for(float dt:frames(60,10)){t+=dt;float y0=l.body.yaw;l.step(0,1,0,0,dt);turned+=wrap(l.body.yaw-y0);if(t>3){mnx=std::min(mnx,l.pos[0]);mxx=std::max(mxx,l.pos[0]);mnz=std::min(mnz,l.pos[2]);mxz=std::max(mxz,l.pos[2]);}
        if(csv.f)fprintf(csv.f,"%.4f,%.4f,%.4f,%.3f\n",t,l.pos[0],l.pos[2],deg(l.body.yaw));}
     printf("  for comparison, stick relative to the body (1.3.2 coupling + Movement Direction): turns %.0f deg in 10 s, circle %.1f x %.1f m\n",
            deg(turned),mxx-mnx,mxz-mnz);CHECK(mxx-mnx<20&&mxz-mnz<20);}

    // ---- 5. reverse: short back = no turn, long back > 3 m/s = turns after 1.5 s at the maximum rate, never a 180 in one go
    {for(int fps:{30,60,144,0}){Sim s;s.reset(0);
        for(float dt:frames(fps,3))s.step(1,0,0,0,dt);   // forward 3 s
        float b0=s.body.yaw;
        for(float dt:frames(fps,1))s.step(-1,0,0,0,dt);   // back 1 s (stick reversed: the reference does not re-latch, no neutral)
        float b1=s.body.yaw;
        Csv csv(fps==60?"alpha3_reverse.csv":nullptr,"t,x,z,body_deg,speed");float t=0,first=-1;
        for(float dt:frames(fps,5)){t+=dt;float before=s.body.yaw;s.step(-1,0,0,0,dt);if(first<0&&adiff(s.body.yaw,before)>1e-5f)first=t;
            if(csv.f)fprintf(csv.f,"%.4f,%.4f,%.4f,%.3f,%.3f\n",t,s.pos[0],s.pos[2],deg(s.body.yaw),std::hypot(s.vel[0],s.vel[2]));}
        printf("  reverse %-9s: 1 s back turned %.4f deg; held back: turning starts %.2f s later (incl. the 1 s), ends at %.2f deg, max rate %.1f deg/s\n",
               fpsName(fps),deg(adiff(b1,b0)),first+1.f,deg(s.body.yaw),deg(s.maxBodyStep));
        CHECK(adiff(b1,b0)<1e-5f);CHECK(first+1.f>=1.5f&&first+1.f<1.8f);CHECK(adiff(s.body.yaw,PI)<.5f*DEG);CHECK(deg(s.maxBodyStep)<=120.01f);}}

    // ---- 6. low speed: around 1 m/s no pendulum; hovering no turn
    {Sim s;s.reset(0);s.speed=1;unsigned rnd=12345;auto R=[&]{rnd=rnd*1103515245u+12345u;return ((rnd>>8)&0xffff)/65535.f;};
     for(int i=0;i<6000;i++){float a=R()*TAU,m=.85f+.3f*R();s.step(std::cos(a)*m,std::sin(a)*m,0,0,1/60.f);}   // 0.85-1.15 m/s, any direction
     printf("  low speed 0.85-1.15 m/s, random direction 100 s: body turned %.4f deg\n",deg(adiff(s.body.yaw,0)));CHECK(adiff(s.body.yaw,0)<1e-6f);
     Body b;resetBody(b,1.f);int toggles=0;bool was=false;
     for(int i=0;i<6000;i++){float v=1+.18f*std::sin(i*.05f);movementDirection(b,std::sin(i*.3f)*v,std::cos(i*.3f)*v,1/60.f,false);if(b.moving!=was)toggles++;was=b.moving;}
     printf("  speed swinging 0.82-1.18 m/s, direction spinning, 100 s: moving/standing switched %d times, body %.4f rad (hysteresis 0.8 / 1.2)\n",toggles,b.yaw);
     CHECK(toggles==0&&adiff(b.yaw,1.f)<1e-6f);
     // just moving (1.25 m/s) with the direction jumping randomly +-10 deg every frame (far noisier than stick or momentum): the body follows the mean
     Body j;resetBody(j,0);float lo=1e9f,hi=-1e9f;unsigned q=99;
     for(int i=0;i<6000;i++){q=q*1103515245u+12345u;float a=(((q>>8)&0xffff)/65535.f-.5f)*20*DEG;movementDirection(j,std::sin(a)*1.25f,std::cos(a)*1.25f,1/60.f,false);if(i>600){lo=std::min(lo,j.yaw);hi=std::max(hi,j.yaw);}}
     printf("  1.25 m/s with +-10 deg direction jitter: body wobbles within %.2f deg\n",deg(hi-lo));CHECK(hi-lo<10*DEG);
     Sim h;h.reset(.3f);for(int i=0;i<600;i++)h.step(0,0,0,0,1/60.f);CHECK(h.body.yaw==wrap(.3f));}

    // ---- 7. controller drift: below the input deadzone nothing moves, nothing latches, nothing turns
    {Sim s;s.reset(0);unsigned rnd=7;auto R=[&]{rnd=rnd*1664525u+1013904223u;return int((rnd>>16)%11000)-5500;};
     float mx=0;for(int i=0;i<6000;i++){float lx=input::axis(int16_t(R())),ly=input::axis(int16_t(R()));mx=std::max(mx,std::hypot(lx,ly));s.step(ly,lx,0,0,1/60.f);}
     printf("  drift +-17 %% raw stick for 100 s: stick after deadzone %.3f, moved %.4f m, body %.4f deg, latched %d\n",mx,std::hypot(s.pos[0],s.pos[2]),deg(adiff(s.body.yaw,0)),int(s.ref.engaged));
     CHECK(std::hypot(s.pos[0],s.pos[2])<1e-6f&&s.body.yaw==0&&!s.ref.engaged);
     // just above the deadzone (raw 20 %): crawls, below 1.2 m/s the body does not turn
     Sim c;c.reset(0);for(int i=0;i<6000;i++)c.step(0,input::axis(int16_t(6600)),0,0,1/60.f);
     printf("  raw 20 %% sideways for 100 s: speed %.2f m/s, body %.4f deg\n",std::hypot(c.vel[0],c.vel[2]),deg(c.body.yaw));CHECK(c.body.yaw==0);}

    // ---- 8. reference: re-latch after >= 0.2 s neutral, not after a quick flick; camera panning never moves the path
    {Sim s;s.reset(0);
     for(int i=0;i<120;i++)s.step(0,1,0,0,1/60.f);           // right 2 s: body turns towards +90
     float camAfter=s.camWorld();
     for(int i=0;i<6;i++)s.step(0,0,0,0,1/60.f);             // 0.1 s neutral: too short
     s.step(1,0,0,0,1/60.f);bool quick=!s.ref.latched;float refQuick=s.ref.yaw;
     printf("  flick (0.1 s neutral): reference kept %.2f deg (camera %.2f deg)\n",deg(refQuick),deg(camAfter));
     CHECK(quick&&std::fabs(refQuick)<1e-5f);
     for(int i=0;i<30;i++)s.step(0,0,0,0,1/60.f);            // 0.5 s neutral
     float cam=s.camWorld();s.step(1,0,0,0,1/60.f);
     printf("  after 0.5 s neutral: reference re-latched to the camera %.2f deg (= %.2f deg)\n",deg(s.ref.yaw),deg(cam));
     CHECK(s.ref.latched&&adiff(s.ref.yaw,cam)<1e-5f);
     // pan the camera while flying: reference and path stay
     float r0=s.ref.yaw,z0=s.pos[2],x0=s.pos[0];float worst=0;
     for(int i=0;i<300;i++){s.step(1,0,0,i<150?1.f:-1.f,1/60.f);float dir=std::atan2(s.vel[0],s.vel[2]);if(i>90)worst=std::max(worst,adiff(dir,r0));}
     printf("  panning while flying 5 s: reference moved %.6f deg, flight direction (after the 1.5 s momentum settle) off by <= %.4f deg\n",deg(adiff(s.ref.yaw,r0)),deg(worst));
     CHECK(adiff(s.ref.yaw,r0)<1e-6f&&worst<.05f*DEG);}

    // ---- 9. Free Look holds the world direction while the body turns by itself; Heading Lock / Fixed: body = reference
    {Sim s;s.reset(0);
     for(int i=0;i<60;i++)s.step(0,0,0,1,1/60.f);   // pan right 0.5 s = 45 deg (limit)
     for(int i=0;i<30;i++)s.step(0,0,0,0,1/60.f);
     float c0=s.camWorld(),worst=0;
     for(int i=0;i<90;i++){s.step(.7f,.7f,0,0,1/60.f);worst=std::max(worst,adiff(s.camWorld(),c0));}   // diagonal: body turns +45 by itself
     printf("  Free Look while the body turns %.1f deg by itself: camera moved <= %.5f deg, pan now %.2f deg\n",deg(s.body.yaw),deg(worst),deg(s.gim.pan));
     CHECK(worst<1e-3f*DEG&&s.body.yaw>20*DEG);
     Sim h;h.bh=1;h.reset(0);for(int i=0;i<600;i++)h.step(.7f,.7f,0,0,1/60.f);
     CHECK(h.body.yaw==h.ref.yaw&&h.body.yaw==0);
     Sim f;f.cine=false;f.reset(0);for(int i=0;i<600;i++)f.step(0,1,.5f,0,1/60.f);
     CHECK(f.body.yaw==f.ref.yaw&&f.gim.pan==0);
     printf("  Heading Lock: body = reference = 0 after 10 s diagonal; Fixed: body = reference while turning (%.1f deg)\n",deg(f.body.yaw));
     // explicit turn: body, reference and the held camera turn together, the automatic turn rests 1 s after
     Sim e;e.reset(0);for(int i=0;i<60;i++)e.step(1,0,0,0,1/60.f);float pan0=e.gim.pan;
     for(int i=0;i<60;i++)e.step(1,0,1,0,1/60.f);
     printf("  explicit turn 1 s: body %.2f, reference %.2f, camera %.2f deg, pan unchanged %.4f -> %.4f deg\n",deg(e.body.yaw),deg(e.ref.yaw),deg(e.camWorld()),deg(pan0),deg(e.gim.pan));
     CHECK(adiff(e.body.yaw,e.ref.yaw)<.01f&&adiff(e.camWorld(),e.ref.yaw)<.01f);
     // across +-180: body at 179 deg flies towards -179: turns 2 deg the short way
     Body b;resetBody(b,179*DEG);float mxStep=0;for(int i=0;i<600;i++){float y0=b.yaw;movementDirection(b,std::sin(-179*DEG)*5,std::cos(-179*DEG)*5,1/60.f,false);mxStep=std::max(mxStep,adiff(b.yaw,y0));}
     printf("  across +-180: 179 -> %.3f deg, largest step %.4f deg\n",deg(b.yaw),deg(mxStep));CHECK(adiff(b.yaw,-179*DEG)<.01f*DEG&&mxStep<.1f*DEG);
     Gimbal g;resetGimbal(g,179*DEG);g.panWorld=wrap(-179*DEG);freeLook(g,179*DEG,0,45*DEG,1/60.f,false);CHECK(std::fabs(deg(g.pan)-2)<1e-3f);}

    // ---- 10. springs in sub-steps: same at 30 / 60 / 144 fps and stalls, stable for short look times
    {auto run=[](int fps,float w,bool old){float x=0,v=0,t=0,peak=0;for(float dt:frames(fps,2)){t+=dt;
            if(old){float k=std::min(dt,.05f);float e=wrap(1-x);v+=(w*w*e-2*w*v)*k;x=wrap(x+v*k);}else spring(x,v,1.f,w,dt,true);
            peak=std::max(peak,x);if(t>=.3f-1e-5f&&t<.3f+1.f/fps-1e-5f){}}return std::make_pair(x,peak);};
     auto at=[](int fps,float w,float T){float x=0,v=0,t=0;for(float dt:frames(fps,2)){if(t>=T-1e-6f)break;spring(x,v,1.f,w,dt,true);t+=dt;}return x;};
     for(float w:{5.f,50.f}){float a30=at(30,w,.2f),a60=at(60,w,.2f),a144=at(144,w,.2f);
        auto o30=run(30,w,true),n30=run(30,w,false);
        printf("  spring w=%2.0f/s: after 0.2 s at 30 / 60 / 144 fps %.4f / %.4f / %.4f; overshoot at 30 fps old one-step %.1f %% / sub-steps %.1f %%\n",
               w,a30,a60,a144,(o30.second-1)*100,(n30.second-1)*100);
        CHECK(std::fabs(a30-a144)<.02f&&std::fabs(a60-a144)<.01f);CHECK(n30.second<1.01f);}
     CHECK(substeps(.1f)==10&&substeps(1/144.f)==1&&substeps(1/60.f)==2&&substeps(0)==0);}

    // ---- 11. relay bytes (O14): round trip, limits, and old senders (followed = -1, no flag) are not read as a camera
    {uint8_t b[2];float p,t;packCam(-32.4f,-17.6f,b);CHECK(unpackCam(b,FLAG_CAM|FLAG_ARMED,p,t)&&p==-32&&t==-18);
     packCam(500,-500,b);CHECK(unpackCam(b,FLAG_CAM,p,t)&&p==127&&t==-127);
     packCam(NAN,0,b);CHECK(unpackCam(b,FLAG_CAM,p,t)&&p==0);
     uint8_t old[2]={0xff,0xff};CHECK(!unpackCam(old,1,p,t)&&!unpackCam(old,0,p,t));}

    // ---- 12. modelTilt: Stabilized = look pitch seen from the leaning body, acro = mount angle
    {CHECK(std::fabs(modelTilt(false,25,-17.6f*DEG,.1f)-(-17.6f+.1f/DEG))<1e-3f);CHECK(modelTilt(true,25,-1,1)==25);}


    // ================= additional alpha.3 verification (Dominik 18.12.) =================
    // ---- 13. neutral re-arm delay of the reference: 50 / 100 / 150 / 200 ms (200 ms stays the implementation)
    {printf("\n  re-arm delay comparison (Movement Direction, camera 44 deg off the reference when the stick comes back):\n");
     Csv csv("alpha3_rearm.csv","delay_ms,fps,case,param,relatched,ref_jump_deg");
     auto prime=[](Sim& s,float dt){int n=int(std::lround(2/dt));for(int i=0;i<n;i++)s.step(0,1,0,0,dt);};   // right 2 s: body +90, camera dragged to +44
     for(int dms:{50,100,150,200}){
        printf("   %3d ms:",dms);
        for(int fps:{30,60,144}){float dt=1.f/fps;
            // a) exact neutral gap: shortest gap that re-latches
            int shortest=-1;
            for(int gap=0;gap<=300;gap+=5){Sim s;s.rearm=dms/1000.f;s.reset(0);prime(s,dt);float r0=s.ref.yaw;
                int n=int(std::lround(gap/1000.f/dt));for(int i=0;i<n;i++)s.step(0,0,0,0,dt);s.step(0,-1,0,0,dt);
                bool re=adiff(s.ref.yaw,r0)>1e-4f;if(csv.f)fprintf(csv.f,"%d,%d,gap_ms,%d,%d,%.2f\n",dms,fps,gap,int(re),deg(adiff(s.ref.yaw,r0)));
                if(re&&shortest<0)shortest=int(std::lround(n*dt*1000));}
            printf("  %3d fps: re-latch from %3d ms neutral |",fps,shortest);}
        printf("\n");
        // b) a quick reversal right -> left: stick swept linearly over S ms, |stick| < 0.15 for 15 %% of S
        printf("          reversal sweep (60 fps):");
        for(int S:{100,200,400,800,1200,1500,2000}){Sim s;s.rearm=dms/1000.f;s.reset(0);float dt=1/60.f;prime(s,dt);float r0=s.ref.yaw;
            int n=int(std::lround(S/1000.f/dt));for(int i=0;i<=n;i++){float x=1-2.f*i/n;s.step(0,x,0,0,dt);}for(int i=0;i<30;i++)s.step(0,-1,0,0,dt);
            bool re=adiff(s.ref.yaw,r0)>1e-4f;printf(" %d ms %s",S,re?"RE-LATCH":"kept");if(csv.f)fprintf(csv.f,"%d,60,sweep_ms,%d,%d,%.2f\n",dms,S,int(re),deg(adiff(s.ref.yaw,r0)));}
        printf("\n");
        // c) worn stick: after the deadzone it wanders around 0.08 (below the 0.15 release), plus a real touch > 0.3 every ~7 s
        {Sim s;s.rearm=dms/1000.f;s.reset(0);float dt=1/60.f;unsigned q=4242;int ev=0;float v=.08f;
         for(int i=0;i<3600*10;i++){q=q*1664525u+1013904223u;float u=((q>>9)&0xffff)/65535.f;v+=(.08f-v)*.05f+(u-.5f)*.06f;v=std::clamp(v,0.f,1.f);
            float spike=((q>>3)%400==0)?.3f:0.f;s.step(0,v+spike,0,0,dt);if(s.ref.latched)ev++;}
         printf("          worn stick (mean 0.08) + a touch > 0.3 every ~7 s, 10 min: %d latches = %.1f / min\n",ev,ev/10.f);
         if(csv.f)fprintf(csv.f,"%d,60,worn_stick_latches_10min,0,%d,0\n",dms,ev);}}
     // the implementation: 200 ms
     {Sim s;s.reset(0);CHECK(s.rearm==.2f);float dt=1/60.f;prime(s,dt);float r0=s.ref.yaw;for(int i=0;i<11;i++)s.step(0,0,0,0,dt);s.step(0,-1,0,0,dt);CHECK(adiff(s.ref.yaw,r0)<1e-4f);
      Sim t;t.reset(0);prime(t,dt);for(int i=0;i<12;i++)t.step(0,0,0,0,dt);t.step(0,-1,0,0,dt);CHECK(t.ref.latched);}}

    // ---- 14. camera spring (follower look, chase.h): response metrics of a 90 deg step
    {printf("\n  camera spring, 90 deg step (critically damped, w = 2 / tau); t10 = response, t90, settle = last time outside +-2 %%:\n");
     Csv csv("alpha3_spring_metrics.csv","tau_s,fps,version,t10_ms,t90_ms,settle_ms,overshoot_pct,max_rate_deg_s");
     Csv tr("alpha3_spring_step_tau0.04_30fps.csv","t,new_deg,old_deg");
     for(float tau:{.04f,.06f,.14f,.22f,.32f,.9f}){float w=2/tau;
        // analytic: x = 1 - (1 + w t) e^(-w t)
        printf("   tau %.2f s (analytic t10 %.0f / t90 %.0f / settle %.0f ms, max %.0f deg/s)\n",tau,.5318f/w*1000,3.8897f/w*1000,5.8335f/w*1000,90*w/std::exp(1.f));
        for(int fps:{30,60,144,0})for(int old=0;old<2;old++){
            float x=0,v=0,t=0,t10=-1,t90=-1,settle=0,peak=0,maxr=0;const float T=PI/2;
            std::vector<float> fr=frames(fps,3);
            for(float dt:fr){float x0=x;
                if(old){float k=std::min(dt,.05f);float e=wrap(T-x);v+=(w*w*e-2*w*v)*k;x=wrap(x+v*k);}else spring(x,v,T,w,dt,true);
                t+=dt;float f=x/T;if(t10<0&&f>=.1f)t10=t;if(t90<0&&f>=.9f)t90=t;if(std::fabs(f-1)>.02f)settle=t;peak=std::max(peak,f);
                if(dt>0)maxr=std::max(maxr,std::fabs(x-x0)/dt);
                if(tr.f&&tau==.04f&&fps==30&&!old){}}
            if(csv.f)fprintf(csv.f,"%.2f,%s,%s,%.0f,%.0f,%.0f,%.1f,%.0f\n",tau,fpsName(fps),old?"1.3.2 one step":"alpha.3 sub-steps",t10*1000,t90*1000,settle*1000,(peak-1)*100,deg(maxr));
            if(fps!=0||!old)printf("     %-9s %-17s t10 %4.0f  t90 %4.0f  settle %4.0f ms  overshoot %6.1f %%  max %6.0f deg/s\n",fpsName(fps),old?"1.3.2 one step":"alpha.3 sub-steps",t10*1000,t90*1000,settle*1000,(peak-1)*100,deg(maxr));
            if(!old&&fps>0){CHECK(std::fabs(t90-3.8897f/w)<1.f/fps+.011f);CHECK(peak<1.005f);}}}
     // step trajectory, shortest look time at 30 fps: old vs new
     if(tr.f){float w=2/.04f,xn=0,vn=0,xo=0,vo=0,t=0;for(float dt:frames(30,1)){spring(xn,vn,PI/2,w,dt,true);float k=std::min(dt,.05f),e=wrap(PI/2-xo);vo+=(w*w*e-2*w*vo)*k;xo=wrap(xo+vo*k);t+=dt;
        fprintf(tr.f,"%.4f,%.3f,%.3f\n",t,deg(xn),deg(xo));}}}

    // ---- 15. relay compatibility (O14): 1.3.2 and alpha.3 senders / receivers through the relay
    {printf("\n  relay compatibility:\n");
     static_assert(POSE_LEN==28&&FWD_LEN==30,"pose size unchanged");
     // 1.3.2 sender (online.h at 16087b6), relay.js forwarding, 1.3.2 receiver
     auto send132=[](const float* p,uint8_t fl,uint8_t* b){std::memset(b,0,28);b[0]=1;std::memcpy(b+1,p,24);short f=-1;std::memcpy(b+25,&f,2);b[27]=fl;};
     auto relay=[](const uint8_t* d,size_t n,int id,uint8_t* out)->bool{if(n!=28||d[0]!=1)return false;
        for(int i=0;i<6;i++){float v;std::memcpy(&v,d+1+i*4,4);if(!std::isfinite(v)||std::fabs(v)>1e6f)return false;}
        out[0]=1;out[1]=uint8_t(id&255);out[2]=uint8_t((id>>8)&255);std::memcpy(out+3,d+1,27);return true;};
     auto recv132=[](const uint8_t* b,size_t n,float* p)->bool{if(n!=30||b[0]!=1)return false;std::memcpy(p,b+3,24);for(int i=0;i<6;i++)if(!std::isfinite(p[i])||std::fabs(p[i])>1e6f)return false;return true;};
     const float P[6]={123.5f,-4.25f,-987.f,2.9f,-.1f,.3f};uint8_t a[28],f[30];float p[6],cam[2];int id;bool has;int ok=0,n=0;
     // 1.3.2 -> alpha.3 (armed and not armed): pose read, no camera (bytes 0xFF 0xFF are not taken as -1 deg)
     for(uint8_t fl:{0,1}){send132(P,fl,a);CHECK(relay(a,28,7,f));n++;
        bool r=decodePose(f,30,id,p,cam,has);CHECK(r&&id==7&&!has&&cam[0]==0&&std::memcmp(p,P,24)==0);ok+=r&&!has;}
     printf("    1.3.2 -> alpha.3: pose identical, camera flag absent -> drawn as before (%d/%d)\n",ok,n);
     // alpha.3 -> 1.3.2: same 28 bytes, same floats; the receiver never read bytes 25-27
     {const float C[2]={-32.f,-17.6f};encodePose(P,C,FLAG_ARMED,a);CHECK(a[0]==1&&a[27]==(FLAG_ARMED|FLAG_CAM));CHECK(relay(a,28,300,f));
      bool r=recv132(f,30,p);CHECK(r&&std::memcmp(p,P,24)==0);
      printf("    alpha.3 -> 1.3.2: 28 bytes, accepted by the relay, pose bit-identical for the 1.3.2 receiver (%s)\n",r?"ok":"FAIL");
      // alpha.3 -> alpha.3
      bool r2=decodePose(f,30,id,p,cam,has);CHECK(r2&&id==300&&has&&cam[0]==-32&&cam[1]==-18&&std::memcmp(p,P,24)==0);
      printf("    alpha.3 -> alpha.3: pose identical, camera pan %+.0f / tilt %+.0f deg (sent -32.0 / -17.6), id %d\n",cam[0],cam[1],id);}
     // quantization, signedness, byte range over the whole range
     {float worst=0;for(float v=-127;v<=127;v+=.013f){const float C[2]={v,-v};encodePose(P,C,0,a);relay(a,28,1,f);decodePose(f,30,id,p,cam,has);
        worst=std::max({worst,std::fabs(cam[0]-v),std::fabs(cam[1]+v)});}
      printf("    quantization -127..127 deg: worst error %.3f deg (whole degrees, rounding), signed i8 both ways\n",worst);CHECK(worst<=.5001f);}
     // invalid values
     {const float C[2]={NAN,INFINITY};encodePose(P,C,0,a);relay(a,28,1,f);decodePose(f,30,id,p,cam,has);CHECK(has&&cam[0]==0&&cam[1]==0);
      const float B[2]={900,-900};encodePose(P,B,0,a);relay(a,28,1,f);decodePose(f,30,id,p,cam,has);CHECK(cam[0]==127&&cam[1]==-127);
      float nanP[6];std::memcpy(nanP,P,24);nanP[3]=NAN;encodePose(nanP,B,0,a);CHECK(!relay(a,28,1,f));            // the relay drops it
      std::memcpy(f+3,nanP,24);CHECK(!decodePose(f,30,id,p,cam,has));                                           // and so would the receiver
      uint8_t g[30]={1};CHECK(!decodePose(g,29,id,p,cam,has)&&!decodePose(g,31,id,p,cam,has));g[0]=2;CHECK(!decodePose(g,30,id,p,cam,has));
      uint8_t h[30]={};h[0]=1;h[27]=0x80;h[28]=0x7f;h[29]=FLAG_CAM;CHECK(decodePose(h,30,id,p,cam,has)&&cam[0]==-128&&cam[1]==127);   // a foreign -128: finite, drawn
      printf("    invalid: NaN / inf camera -> 0, beyond +-127 -> clamped, NaN pose dropped by relay and receiver, wrong length / type dropped\n");}
     printf("    size 28 -> 30 bytes and send rate (every 50 ms, online.h) unchanged; the relay (relay.js) is unchanged apart from a comment\n");}

    printf("%s: %d checks, %d failed\n",bad?"FAILED":"ok",checks,bad);
    return bad?1:0;
}
