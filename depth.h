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
static std::unordered_map<long long,float> surf,top;   // lowest / highest surface seen per 1 m cell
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
// Asynchronous readback: the row is copied into a pixel buffer on the GPU and read
// 3 frames later, when it is long finished - the game never waits for the GPU
// (a direct glReadPixels stalled the whole CPU/GPU pipeline: 50 -> 30 fps).
typedef void (APIENTRY*GenBuf)(GLsizei,GLuint*);typedef void (APIENTRY*BindBuf)(GLenum,GLuint);
typedef void (APIENTRY*BufData)(GLenum,ptrdiff_t,const void*,GLenum);typedef void* (APIENTRY*MapBuf)(GLenum,GLenum);
typedef GLboolean (APIENTRY*UnmapBuf)(GLenum);
typedef void* (APIENTRY*FenceSync)(GLenum,GLbitfield);typedef GLenum (APIENTRY*ClientWait)(void*,GLbitfield,unsigned long long);
typedef void (APIENTRY*DeleteSync)(void*);typedef void (APIENTRY*DelBuf)(GLsizei,const GLuint*);
// One readback in flight: a pixel buffer plus a fence that signals when the GPU has
// finished copying into it. A slot is only mapped once its fence has signalled, so
// the CPU never waits for the GPU; a slot that is not ready is simply tried again
// next frame (or its data dropped when it takes too long).
struct Slot{GLuint pbo;int w,gy;float v,iv[16],eye[3];void* fence;int age;bool busy;};
static const int RING=4;
static Slot ring[RING];
static bool active;                       // buffers exist (released again when the drone is off)
static double ms;static int reads,skipped,dropped;   // for the perf log, reset by the caller
static void process(const float* row,const Slot& s);
static void freeSlot(Slot& s,DeleteSync del){if(s.fence&&del)del(s.fence);s.fence=nullptr;s.busy=false;}
// Drone off or core going away: delete every fence and pixel buffer, nothing keeps
// running. Needs the GL context current (call from the render thread).
static void release(){
    if(!active)return;
    static DeleteSync del=(DeleteSync)wglGetProcAddress("glDeleteSync");static DelBuf delBuf=(DelBuf)wglGetProcAddress("glDeleteBuffers");
    if(wglGetCurrentContext()){
        for(auto& s:ring){freeSlot(s,del);if(s.pbo&&delBuf)delBuf(1,&s.pbo);}
    }
    for(auto& s:ring)s=Slot{};
    active=false;
}
// New event / track (the race feed's revision changed): the learned surface of the old track must go - it keeps the LOWEST height per cell,
// so old low cells let the drone fly below the new terrain.
static void forget(){surf.clear();top.clear();hits=samples=0;}
// every = how many frames lie between two readbacks (1 = every frame)
static void sample(const float* view,const float* proj,int w,int h,const float* eye,int every=2){
    {static unsigned g=glctx::gen;if(g!=glctx::gen){g=glctx::gen;for(auto& s:ring)s=Slot{};active=false;}}   // old context: forget, never delete
    if(w<=0||h<=0||surf.size()>600000)return;
    static GenBuf gen=(GenBuf)wglGetProcAddress("glGenBuffers");static BindBuf bind=(BindBuf)wglGetProcAddress("glBindBuffer");
    static BufData data=(BufData)wglGetProcAddress("glBufferData");static MapBuf map=(MapBuf)wglGetProcAddress("glMapBuffer");
    static UnmapBuf unmap=(UnmapBuf)wglGetProcAddress("glUnmapBuffer");
    static FenceSync fenceSync=(FenceSync)wglGetProcAddress("glFenceSync");static ClientWait clientWait=(ClientWait)wglGetProcAddress("glClientWaitSync");
    static DeleteSync delSync=(DeleteSync)wglGetProcAddress("glDeleteSync");
    if(!gen||!bind||!data||!map||!unmap||!fenceSync||!clientWait||!delSync)return;   // no fences: no depth, the centerline carries
    LARGE_INTEGER t0,t1,fq;QueryPerformanceCounter(&t0);
    const GLenum PACK=0x88EB;
    GLint was=0;glGetIntegerv(0x88ED,&was);   // GL_PIXEL_PACK_BUFFER_BINDING
    active=true;
    // 1. collect finished readbacks (fence timeout 0: never block)
    for(auto& s:ring){
        if(!s.busy)continue;
        GLenum r=clientWait(s.fence,0,0);   // 0x911A already signaled, 0x911C condition satisfied
        if(r==0x911A||r==0x911C){
            bind(PACK,s.pbo);
            if(auto p=(const float*)map(PACK,0x88B8)){process(p,s);unmap(PACK);}   // GL_READ_ONLY
            freeSlot(s,delSync);
        }else if(++s.age>30){freeSlot(s,delSync);dropped++;}   // never finished (e.g. resize): give up
    }
    // 2. queue this frame's row into a free slot, only every 'every'-th frame
    static int tick,phase;const int GY=10;
    if(++tick>=std::max(1,every)){
        tick=0;
        Slot* fr=nullptr;for(auto& s:ring)if(!s.busy){fr=&s;break;}
        float vp[16];
        for(int c=0;c<4;c++)for(int r=0;r<4;r++){float s=0;for(int k=0;k<4;k++)s+=proj[k*4+r]*view[c*4+k];vp[c*4+r]=s;}
        if(fr&&inv4(vp,fr->iv)){
            phase=(phase+1)%GY;
            if(!fr->pbo)gen(1,&fr->pbo);
            bind(PACK,fr->pbo);
            if(fr->w!=w)data(PACK,ptrdiff_t(w)*4,nullptr,0x88E1);   // GL_STREAM_READ
            fr->w=w;fr->gy=phase;fr->v=.08f+.72f*(phase+.5f)/GY;memcpy(fr->eye,eye,12);
            glReadPixels(0,int(fr->v*h),w,1,GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);
            fr->fence=fenceSync(0x9117,0);   // GL_SYNC_GPU_COMMANDS_COMPLETE
            fr->age=0;fr->busy=true;reads++;
        }else skipped++;
    }else skipped++;
    bind(PACK,GLuint(was));
    QueryPerformanceCounter(&t1);QueryPerformanceFrequency(&fq);ms+=double(t1.QuadPart-t0.QuadPart)*1000/fq.QuadPart;
}
static void process(const float* row,const Slot& s){
    // 40 samples per row: the row is read every 2nd/4th frame only, the CPU side is cheap
    const int GX=40,GY=10;samples=hits=0;int w=s.w,gy=s.gy;float v=s.v;const float* iv=s.iv;const float* eye=s.eye;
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
        // highest: fences, walls. Only what is at most 1 m above the eye: roof beams, rafters and
        // lights of a hall are seen from below and are no wall (they made the follower pump in and out)
        if(y<=eye[1]+1.f){auto t=top.find(k);if(t==top.end())top[k]=y;else if(y>t->second)t->second=y;}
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
// A drawn obstacle (fence, wall, bank edge) stands in this cell and reaches up to
// height y: the cell's highest seen point is well above its lowest.
// The drone is in cell (x,z) at height y, far below the surface stored there: what
// was stored is an overhang - a tree canopy or the start gate, seen from above while
// flying high (the ground under a tree is never visible from above). If there is
// ground at the drone's height within 3 m, the drone came in from the side and flies
// under it: the cell is corrected to that ground (the drone is really there, so the
// floor cannot be higher) and true is returned. A cliff or a vertical bank face has no
// lower ground beside the drone and stays a floor.
static bool overhang(float x,float z,float y,float& floor){
    float here;if(!at(x,z,here)||here<y+2.f)return false;   // own cell, or its neighbours where it was never seen
    float low=1e9f;
    for(int j=-3;j<=3;j++)for(int i=-3;i<=3;i++){
        auto it=surf.find(key(x+i,z+j));if(it!=surf.end())low=std::min(low,it->second);}
    if(low>y+.5f)return false;
    surf[key(x,z)]=low;floor=low;
    return true;
}
static bool wall(float x,float z,float y){
    auto k=key(x,z);auto t=top.find(k);if(t==top.end())return false;
    auto b=surf.find(k);if(b==surf.end())return false;
    float h=t->second-b->second;   // a wall stands on the ground: 1.2-6 m, taller is a ceiling or a roof
    return h>1.2f&&h<6.f&&y<t->second+.2f;
}
}
