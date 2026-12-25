// Native check of the rider-switch camera pan (rig::panDecay / panTurnLimit): g++ -std=c++17 -I. tools/pan_test.cpp -o pan_test
#include <cstdio>
#include <algorithm>
#include <cmath>
#include "rig.h"
int main(){for(int fps:{30,60,144})for(float errDeg:{60.f,120.f,170.f}){
 const float dt=1.f/fps,half=.6f;rig::AimState A;float want=errDeg*.0174533f;float pan=1,held=0,mx=0,t=0,tArr=-1;
 for(;t<8;t+=dt){float base=.06f,tau=base+(.9f-base)*pan*pan*(3-2*pan);
  pan=rig::panDecay(pan,rig::wrap(want-A.hS),half,held,dt);float h0=A.hS;
  rig::aimStep(A,want,0,tau,half,pan<.05f,rig::panTurnLimit(pan),dt);
  mx=std::max(mx,std::fabs(rig::wrap(A.hS-h0))/dt);
  if(tArr<0&&std::fabs(rig::wrap(want-A.hS))<.05f)tArr=t;}
 printf("fps %d err %.0f: max %.0f deg/s, arrived %.2f s\n",fps,errDeg,mx*57.3f,tArr);}}
