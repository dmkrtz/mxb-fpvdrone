#pragma once
#include <vector>
namespace ground {
static std::vector<unsigned short> heights;
static int dim;
static float width,depth,scale;
// Grid origin in world space (0 for tracks that start at the origin, negative for others).
static float ox,oz,oy;
static float heightAt(int x,int z){
    return heights[size_t(std::clamp(z,0,dim-1))*dim+std::clamp(x,0,dim-1)]*scale+oy;
}
static float floorAt(float x,float z){
    if(heights.empty()||!std::isfinite(x)||!std::isfinite(z))return -1e9f;   // crashed on maps without ground data
    float u=std::clamp((x-ox)/width,0.f,1.f)*(dim-1),v=std::clamp((z-oz)/depth,0.f,1.f)*(dim-1);
    int ix=int(u),iz=int(v);
    float h=-1e9f;
    for(int j=iz-1;j<=iz+1;j++)for(int i=ix-1;i<=ix+1;i++)h=std::max(h,heightAt(i,j));
    return h+.48f;
}
static void constrain(float* pos,float* vel){
    if(heights.empty())return;
    pos[0]=std::clamp(pos[0],ox+.1f,ox+width-.1f);
    pos[2]=std::clamp(pos[2],oz+.1f,oz+depth-.1f);
    float y=floorAt(pos[0],pos[2]);
    if(pos[1]<y){pos[1]=y;vel[1]=std::max(vel[1],0.f);}
}
static void move(float* pos,float* vel,float dt){
    int steps=std::max(1,int(ceilf(dt*std::max(fabsf(vel[0]),fabsf(vel[2]))/.075f)));
    for(int k=0;k<steps;k++){
        for(int i=0;i<3;i++)pos[i]+=vel[i]*dt/steps;
        constrain(pos,vel);
    }
}
}
