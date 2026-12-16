#pragma once
#include <vector>
#include <unordered_map>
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
static float floorAt(float x,float z){
    if(!std::isfinite(x)||!std::isfinite(z))return -1e9f;
    if(heights.empty())return learnedAt(x,z);
    float u=std::clamp((x-ox)/width,0.f,1.f)*(dim-1),v=std::clamp((z-oz)/depth,0.f,1.f)*(dim-1);
    int ix=int(u),iz=int(v);
    float h=-1e9f;
    for(int j=iz-1;j<=iz+1;j++)for(int i=ix-1;i<=ix+1;i++)h=std::max(h,heightAt(i,j));
    return h+.48f;
}
static void constrain(float* pos,float* vel){
    if(heights.empty()){
        float y=learnedAt(pos[0],pos[2])+.45f;
        if(y>-1e8f&&pos[1]<y){pos[1]=y;vel[1]=std::max(vel[1],0.f);}
        return;
    }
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
