#pragma once
#include <vector>
#include <unordered_map>
#include "depth.h"
namespace ground {
static std::vector<unsigned short> heights;
static int dim;
static float width,depth,scale;
// Grid origin in world space (0 for tracks that start at the origin, negative for others).
static float ox,oz,oy;
// Without a heightmap: surface learned from where riders have been (lowest height
// per 2 m cell; riders on the ground trace the track) plus the centerline.
static std::unordered_map<long long,float> seen;
static bool (*lineHeight)(float,float,float,float&);
static long long cell(int x,int z){return (long long)(x+1000000)*2000003+(z+1000000);}
static void learn(float x,float y,float z){
    if(seen.size()>400000)return;
    // Riders are only airborne over jumps and crashes: a height far above the
    // centerline is a jump or a flying rider, not ground (it lifted the drone over
    // jumps and kept it up after crashes).
    float l;if(lineHeight&&lineHeight(x,z,6.f,l)&&y>l+1.2f)return;
    auto k=cell(int(floorf(x*.5f)),int(floorf(z*.5f)));
    auto it=seen.find(k);if(it==seen.end())seen[k]=y;else if(y<it->second)it->second=y;
}
static float learnedAt(float x,float z){
    int cx=int(floorf(x*.5f)),cz=int(floorf(z*.5f));float h=-1e9f;
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){auto it=seen.find(cell(cx+i,cz+j));if(it!=seen.end())h=std::max(h,it->second);}
    float l;if(lineHeight&&lineHeight(x,z,6.f,l))h=std::max(h,l);
    return h<-1e8f?h:h+.15f;
}
static float heightAt(int x,int z){
    return heights[size_t(std::clamp(z,0,dim-1))*dim+std::clamp(x,0,dim-1)]*scale+oy;
}
// Landing (0..1, set by drone.h): with little horizontal movement the drone may
// come right down onto the ground instead of keeping its flying clearance
// (0.3-0.7 m, the highest of the neighbouring cells, against slopes while moving).
static float land;
static float floorAt(float x,float z){
    if(!std::isfinite(x)||!std::isfinite(z))return -1e9f;
    {float s;if(zbuf::at(x,z,s))return s+.3f-(.17f-tune::g("landh")*.01f)*land;}         // what the game really drew
    if(heights.empty())return learnedAt(x,z)-.1f*land;
    float u=std::clamp((x-ox)/width,0.f,1.f)*(dim-1),v=std::clamp((z-oz)/depth,0.f,1.f)*(dim-1);
    int ix=int(u),iz=int(v);
    float h=-1e9f;
    for(int j=iz-1;j<=iz+1;j++)for(int i=ix-1;i<=ix+1;i++)h=std::max(h,heightAt(i,j));
    if(land>0){float fu=u-ix,fv=v-iz;   // the ground right below (bilinear) instead of the neighbourhood's highest
        float b=(heightAt(ix,iz)*(1-fu)+heightAt(ix+1,iz)*fu)*(1-fv)+(heightAt(ix,iz+1)*(1-fu)+heightAt(ix+1,iz+1)*fu)*fv;
        return (h+.48f)*(1-land)+(b+.1f)*land;}
    return h+.48f;
}
// Floor contact without jumps: below the floor the drone gets an upward speed
// that grows with the depth (a spring); only 0.5 m below it is held hard.
static float stepDt=.016f;
static void soft(float* pos,float* vel,float y){
    if(y<-1e8f||pos[1]>=y)return;
    float depth=y-pos[1];
    vel[1]=std::max(vel[1],std::min(depth*6.f,4.f));   // gentle: never a launch
    if(depth>.5f)pos[1]=y-.5f;
}
static unsigned overhangs;   // log: cells corrected because the drone flew under them
static void constrain(float* pos,float* vel){
    {float f;if(zbuf::overhang(pos[0],pos[2],pos[1],f))overhangs++;}
    if(heights.empty()){
        float y=floorAt(pos[0],pos[2]);if(y>-1e8f)y+=.2f*(1-land);
        soft(pos,vel,y);
        return;
    }
    pos[0]=std::clamp(pos[0],ox+.1f,ox+width-.1f);
    pos[2]=std::clamp(pos[2],oz+.1f,oz+depth-.1f);
    soft(pos,vel,floorAt(pos[0],pos[2]));
}
// The floor height constrain() holds the drone above (for ground contact).
static float floorFor(const float* pos){
    float y=floorAt(pos[0],pos[2]);
    if(heights.empty()&&y>-1e8f)y+=.2f*(1-land);
    return y;
}
static void move(float* pos,float* vel,float dt){
    int steps=std::max(1,int(ceilf(dt*std::max(fabsf(vel[0]),fabsf(vel[2]))/.075f)));
    stepDt=dt/steps;
    for(int k=0;k<steps;k++){
        for(int i=0;i<3;i++)pos[i]+=vel[i]*dt/steps;
        constrain(pos,vel);
    }
}
}
