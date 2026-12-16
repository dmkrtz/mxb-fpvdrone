#pragma once
// Real collision surface from the game's own depth buffer: every frame a small grid
// of depth samples is turned back into world points with the matrices the frame was
// drawn with. Each 1 m cell keeps the latest surface height seen there, so the drone
// collides with what is really drawn (terrain, fences, banks), not a guess from the
// riders' positions. Seen surfaces stay known after they leave the view.
#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <vector>
namespace zbuf {
static std::unordered_map<long long,float> surf;
static int samples,hits;
static float dbg[3][4];   // diagnostics: raw z, world y, distance for 3 centre samples
static float riders[64][3];static int nRiders;
static long long key(float x,float z){return (long long)(int(floorf(x))+1000000)*2000003+(int(floorf(z))+1000000);}
static bool inv4(const float* m,float* o){
    float i[16];
    i[0]=m[5]*m[10]*m[15]-m[5]*m[11]*m[14]-m[9]*m[6]*m[15]+m[9]*m[7]*m[14]+m[13]*m[6]*m[11]-m[13]*m[7]*m[10];
    i[4]=-m[4]*m[10]*m[15]+m[4]*m[11]*m[14]+m[8]*m[6]*m[15]-m[8]*m[7]*m[14]-m[12]*m[6]*m[11]+m[12]*m[7]*m[10];
    i[8]=m[4]*m[9]*m[15]-m[4]*m[11]*m[13]-m[8]*m[5]*m[15]+m[8]*m[7]*m[13]+m[12]*m[5]*m[11]-m[12]*m[7]*m[9];
    i[12]=-m[4]*m[9]*m[14]+m[4]*m[10]*m[13]+m[8]*m[5]*m[14]-m[8]*m[6]*m[13]-m[12]*m[5]*m[10]+m[12]*m[6]*m[9];
    i[1]=-m[1]*m[10]*m[15]+m[1]*m[11]*m[14]+m[9]*m[2]*m[15]-m[9]*m[3]*m[14]-m[13]*m[2]*m[11]+m[13]*m[3]*m[10];
    i[5]=m[0]*m[10]*m[15]-m[0]*m[11]*m[14]-m[8]*m[2]*m[15]+m[8]*m[3]*m[14]+m[12]*m[2]*m[11]-m[12]*m[3]*m[10];
    i[9]=-m[0]*m[9]*m[15]+m[0]*m[11]*m[13]+m[8]*m[1]*m[15]-m[8]*m[3]*m[13]-m[12]*m[1]*m[11]+m[12]*m[3]*m[9];
    i[13]=m[0]*m[9]*m[14]-m[0]*m[10]*m[13]-m[8]*m[1]*m[14]+m[8]*m[2]*m[13]+m[12]*m[1]*m[10]-m[12]*m[2]*m[9];
    i[2]=m[1]*m[6]*m[15]-m[1]*m[7]*m[14]-m[5]*m[2]*m[15]+m[5]*m[3]*m[14]+m[13]*m[2]*m[7]-m[13]*m[3]*m[6];
    i[6]=-m[0]*m[6]*m[15]+m[0]*m[7]*m[14]+m[4]*m[2]*m[15]-m[4]*m[3]*m[14]-m[12]*m[2]*m[7]+m[12]*m[3]*m[6];
    i[10]=m[0]*m[5]*m[15]-m[0]*m[7]*m[13]-m[4]*m[1]*m[15]+m[4]*m[3]*m[13]+m[12]*m[1]*m[7]-m[12]*m[3]*m[5];
    i[14]=-m[0]*m[5]*m[14]+m[0]*m[6]*m[13]+m[4]*m[1]*m[14]-m[4]*m[2]*m[13]-m[12]*m[1]*m[6]+m[12]*m[2]*m[5];
    i[3]=-m[1]*m[6]*m[11]+m[1]*m[7]*m[10]+m[5]*m[2]*m[11]-m[5]*m[3]*m[10]-m[9]*m[2]*m[7]+m[9]*m[3]*m[6];
    i[7]=m[0]*m[6]*m[11]-m[0]*m[7]*m[10]-m[4]*m[2]*m[11]+m[4]*m[3]*m[10]+m[8]*m[2]*m[7]-m[8]*m[3]*m[6];
    i[11]=-m[0]*m[5]*m[11]+m[0]*m[7]*m[9]+m[4]*m[1]*m[11]-m[4]*m[3]*m[9]-m[8]*m[1]*m[7]+m[8]*m[3]*m[5];
    i[15]=m[0]*m[5]*m[10]-m[0]*m[6]*m[9]-m[4]*m[1]*m[10]+m[4]*m[2]*m[9]+m[8]*m[1]*m[6]-m[8]*m[2]*m[5];
    float d=m[0]*i[0]+m[1]*i[4]+m[2]*i[8]+m[3]*i[12];
    if(fabsf(d)<1e-20f)return false;
    for(int k=0;k<16;k++)o[k]=i[k]/d;
    return true;
}
// view = the GL view matrix the frame was drawn with, proj = its projection
// (both column-major). Call with framebuffer 0 bound, after the scene.
static void sample(const float* view,const float* proj,int w,int h,const float* eye){
    if(w<=0||h<=0||surf.size()>600000)return;
    float vp[16];
    for(int c=0;c<4;c++)for(int r=0;r<4;r++){float s=0;for(int k=0;k<4;k++)s+=proj[k*4+r]*view[c*4+k];vp[c*4+r]=s;}
    float iv[16];if(!inv4(vp,iv))return;
    // One readback per frame (each glReadPixels waits for the GPU): a single
    // screen row, the rows taken in turn.
    const int GX=16,GY=10;samples=hits=0;static int phase;phase=(phase+1)%GY;
    static std::vector<float> row;row.resize(size_t(w));
    int gy=phase;float v=.08f+.72f*(gy+.5f)/GY;int py=int(v*h);
    glReadPixels(0,py,w,1,GL_DEPTH_COMPONENT,GL_FLOAT,row.data());
    for(int gx=0;gx<GX;gx++){
        float u=(gx+.5f)/GX;int px=std::min(w-1,int(u*w));
        float z=row[px];samples++;
        if(!(z>0&&z<.99999f))continue;
        float n[4]={u*2-1,v*2-1,z*2-1,1},p[4]={};
        for(int r=0;r<4;r++)for(int k=0;k<4;k++)p[r]+=iv[k*4+r]*n[k];
        if(fabsf(p[3])<1e-6f)continue;
        float x=p[0]/p[3],y=p[1]/p[3],zz=p[2]/p[3];
        float dx=x-eye[0],dy=y-eye[1],dz=zz-eye[2];
        if(gx==GX/2&&(gy==0||gy==GY/2||gy==GY-1)){int k=gy==0?0:gy==GY/2?1:2;dbg[k][0]=z;dbg[k][1]=y;dbg[k][2]=sqrtf(dx*dx+dy*dy+dz*dz);dbg[k][3]=1;}
        if(!std::isfinite(y)||dx*dx+dy*dy+dz*dz>120*120)continue;   // far: too coarse
        // far above the eye: canopies / roofs seen from below, not a floor
        if(y>eye[1]+3.f)continue;
        // riders and bikes are drawn too: never take them for ground
        bool rider=false;
        for(int i=0;i<nRiders;i++){float ax=x-riders[i][0],az=zz-riders[i][2];if(ax*ax+az*az<3.f*3.f&&y>riders[i][1]-1.5f){rider=true;break;}}
        if(rider)continue;
        // lowest surface seen in the cell: a fence or tyre is hit at its face too,
        // so its cell settles at its foot - only the terrain stays
        auto k=key(x,zz);auto it=surf.find(k);
        if(it==surf.end())surf[k]=y;else if(y<it->second)it->second=y;
        hits++;
    }
}
// Highest known surface in the 1 m cell and its neighbours (the drone has a size).
static bool at(float x,float z,float& y){
    // own cell first (lets the drone get right down to the ground); the
    // neighbours only where the own cell was never seen
    auto own=surf.find(key(x,z));if(own!=surf.end()){y=own->second;return true;}
    bool any=false;float m=-1e9f;
    for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
        auto it=surf.find(key(x+i,z+j));if(it!=surf.end()){m=std::max(m,it->second);any=true;}
    }
    if(any)y=m;
    return any;
}
}
