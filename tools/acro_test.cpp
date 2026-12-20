// Offline check of acro.h: hover, backflip, shoulder tap neutrality, level.
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace fx{static void note(const char*,...){}}
namespace tune{static int fmode=1;static int layout=0,thrIn=2;static bool airMode=true,altHold=false,turtle=false;static const char* fmodeNames[]={"Cinematic","Acro","Angle","Horizon","Acro Trainer"};
 static float g(const char* id){if(!strcmp(id,"twr"))return 5;if(!strcmp(id,"rate"))return 670;if(!strcmp(id,"yawrate"))return 450;if(!strcmp(id,"expo"))return .35f;
  if(!strcmp(id,"uptilt"))return 25;if(!strcmp(id,"adrag"))return 1;if(!strcmp(id,"latch"))return 120;if(!strcmp(id,"maxtilt"))return 55;if(!strcmp(id,"crate"))return 200;if(!strcmp(id,"ycrate"))return 180;if(!strcmp(id,"thrmid"))return .35f;if(!strcmp(id,"threxpo"))return 0;if(!strcmp(id,"trainer"))return 35;return 0;}}
#include "../acro.h"
int main(){
    using namespace acro;float v[3]={0,0,0};const float dt=1/120.f;int bad=0;
    for(float dz:{.03f,.05f,.07f}){
        dead=dz;
        const SHORT edge=SHORT(dz*32767);
        if(stick(edge)!=0||stick(-edge)!=0||stick(edge+1)<=0||stick(-edge-1)>=0||fabsf(stick(32767)-1)>1e-5f)bad++;
    }
    dead=.05f;
    begin(0.3f);float hv=hoverThr();
    for(int i=0;i<240;i++)fly(hv,0,0,0,false,false,dt,v);
    printf("hover 2 s: vy %.2f m/s (thr %.3f)\n",v[1],hv);if(fabsf(v[1])>.3f)bad++;
    // backflip: full pitch back (stick -1) until the nose has gone round once
    float turned=0,lastP=pitchAngle();int n=0;
    for(;n<600;n++){fly(.6f,0,-1,0,false,false,dt,v);}
    printf("pitch back 5 s at full stick: up.y %.2f (rotates freely)\n",R[1][1]);
    // level with L1+R1
    for(int i=0;i<10;i++)fly(hv,0,0,0,true,true,dt,v);
    for(int i=0;i<240;i++)fly(hv,0,0,0,false,false,dt,v);
    printf("after L1+R1: pitch %.1f roll %.1f deg up.y %.3f leveling %d\n",pitchAngle()*57.3f,rollAngle()*57.3f,R[1][1],int(leveling));if(R[1][1]<.99f)bad++;
    // Single shoulder taps must not latch a roll (removed in 0.9.5).
    for(int k=0;k<3;k++){for(int i=0;i<5;i++)fly(hv,0,0,0,false,true,dt,v);for(int i=0;i<5;i++)fly(hv,0,0,0,false,false,dt,v);}
    printf("latch %.0f deg/s, rate %.0f deg/s\n",latch*57.3f,rate[2]*57.3f);if(fabsf(latch)>1e-5f||fabsf(rate[2]*57.3f)>1)bad++;
    float ortho_err=fabsf(dot(R[0],R[1]))+fabsf(dot(R[1],R[2]))+fabsf(dot(R[0],R[2]));printf("orthogonality error %.2e\n",ortho_err);if(ortho_err>1e-4f)bad++;
    for(int i=0;i<10;i++)fly(hv,0,0,0,true,true,dt,v);for(int i=0;i<240;i++)fly(hv,0,0,0,false,false,dt,v);
    printf("levelled again: up.y %.3f latch %.0f\n",R[1][1],latch*57.3f);if(R[1][1]<.99f)bad++;
    // angle mode: full forward = 55 deg nose down, release = level
    tune::fmode=2;for(int i=0;i<120;i++)fly(.5f,0,1,0,false,false,dt,v);float p1=pitchAngle()*57.3f;
    for(int i=0;i<120;i++)fly(.5f,0,0,0,false,false,dt,v);printf("angle: stick fwd %.1f deg, released %.1f deg, speed %.1f m/s\n",p1,pitchAngle()*57.3f,sqrtf(dot(v,v)));
    if(fabsf(p1-55)>3||fabsf(pitchAngle()*57.3f)>2)bad++;
    // crash: upside down on the ground, sliding, throttle at hover -> lies, turns upright, stops
    tune::fmode=1;begin(0.f);for(int i=0;i<3;i++){R[1][i]=-R[1][i];R[0][i]=-R[0][i];}
    float w[3]={8,0,3};onGround=true;
    for(int i=0;i<240;i++){fly(hv,0,0,0,false,false,dt,w);if(w[1]<0)w[1]=0;}
    printf("crash: resting %d up.y %.3f speed %.2f m/s\n",int(resting),R[1][1],sqrtf(dot(w,w)));if(!resting||R[1][1]<.98f||sqrtf(dot(w,w))>.1f)bad++;
    for(int i=0;i<60;i++){fly(.8f,0,0,0,false,false,dt,w);if(i==0)onGround=false;}
    printf("take-off: resting %d vy %.2f\n",int(resting),w[1]);if(resting||w[1]<1)bad++;
    // disarmed start: hover throttle keeps it off, RT arms; L2 held 1.5 s on the ground disarms
    begin(0.f);armed=false;resting=onGround=true;thrust=0;float u[3]={0,0,0};
    for(int i=0;i<60;i++){fly(hv,0,0,0,false,false,dt,u);if(u[1]<0)u[1]=0;}
    printf("disarmed: armed %d thrust %.2f g\n",int(armed),thrustG);if(armed||thrustG>.05f)bad++;
    for(int i=0;i<30;i++)fly(.9f,0,0,0,false,false,dt,u);onGround=false;
    printf("armed: %d vy %.2f\n",int(armed),u[1]);if(!armed||u[1]<1)bad++;
    onGround=true;memset(u,0,12);for(int i=0;i<300;i++){fly(0.f,0,0,0,false,false,dt,u);if(u[1]<0)u[1]=0;}
    printf("L2 held 2.5 s on the ground: armed %d\n",int(armed));if(armed)bad++;
    // Horizon: full stick flips, centre levels
    tune::fmode=3;begin(0.f);onGround=false;resting=false;float w2[3]={0,0,0};
    for(int i=0;i<120;i++)fly(hv,0,1,0,false,false,dt,w2);
    float pmax=R[1][1];for(int i=0;i<240;i++)fly(hv,0,0,0,false,false,dt,w2);
    printf("horizon: up.y after 1 s full stick %.2f, after release %.3f\n",pmax,R[1][1]);if(R[1][1]<.98f)bad++;
    // Acro Trainer: full stick 2 s stays inside 35 deg
    tune::fmode=4;begin(0.f);float mx=0;for(int i=0;i<240;i++){fly(hv,0,1,0,false,false,dt,w2);mx=std::max(mx,pitchAngle()*57.3f);}
    printf("trainer: max pitch %.1f deg (limit 35)\n",mx);if(mx>40||mx<30)bad++;
    // Altitude hold: throttle at hover holds height while tilted
    tune::fmode=1;tune::altHold=true;begin(0.f);float w3[3]={0,0,0};
    for(int i=0;i<60;i++)fly(hv,0,1,0,false,false,dt,w3);   // tilt forward ~
    for(int i=0;i<240;i++)fly(hv,0,0,0,false,false,dt,w3);
    printf("alt hold: vy %.2f m/s after a tilt at mid throttle\n",w3[1]);if(fabsf(w3[1])>1.f)bad++;
    tune::altHold=false;
    // Actual rates: centre 200, max 670 at full stick
    printf("rates: 10%% %.0f, 50%% %.0f, 100%% %.0f deg/s\n",rollCurve(.1f)*57.3f,rollCurve(.5f)*57.3f,rollCurve(1)*57.3f);
    // Hover (L1 + R1): drifting at 12 m/s tilted, brakes to a stop and holds height
    tune::fmode=1;begin(0.f);float w4[3]={12,0,3};
    for(int i=0;i<30;i++)fly(hv,0,.6f,.3f,false,false,dt,w4);
    float y0=0,y=0;fly(hv,0,0,0,true,true,dt,w4);
    for(int i=0;i<600;i++){fly(hv,0,0,0,false,false,dt,w4);y+=w4[1]*dt;}
    printf("hover: after 5 s speed %.2f m/s, height change %.2f m, up.y %.3f\n",sqrtf(w4[0]*w4[0]+w4[1]*w4[1]+w4[2]*w4[2]),y-y0,R[1][1]);
    if(sqrtf(w4[0]*w4[0]+w4[2]*w4[2])>.8f||fabsf(y)>2.f||R[1][1]<.98f)bad++;
    printf(bad?"FAILED %d\n":"ok\n",bad);return bad;
}
