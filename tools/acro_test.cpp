// Offline check of acro.h: hover, backflip, barrel roll latch, level.
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace fx{static void note(const char*,...){}}
namespace tune{static int fmode=1;static const char* fmodeNames[]={"Cinematic","Acro","Angle"};
 static float g(const char* id){if(!strcmp(id,"twr"))return 5;if(!strcmp(id,"rate"))return 670;if(!strcmp(id,"yawrate"))return 450;if(!strcmp(id,"expo"))return .35f;
  if(!strcmp(id,"uptilt"))return 25;if(!strcmp(id,"adrag"))return 1;if(!strcmp(id,"latch"))return 120;if(!strcmp(id,"maxtilt"))return 55;return 0;}}
#include "../acro.h"
int main(){
    using namespace acro;float v[3]={0,0,0};const float dt=1/120.f;int bad=0;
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
    // latch: 3 taps R1 -> steady roll 360 deg/s
    for(int k=0;k<3;k++){for(int i=0;i<5;i++)fly(hv,0,0,0,false,true,dt,v);for(int i=0;i<5;i++)fly(hv,0,0,0,false,false,dt,v);}
    printf("latch %.0f deg/s, rate %.0f deg/s\n",latch*57.3f,rate[2]*57.3f);if(fabsf(latch*57.3f-360)>1)bad++;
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
    printf(bad?"FAILED %d\n":"ok\n",bad);return bad;
}
