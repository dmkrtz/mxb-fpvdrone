#pragma once
// Simple soft disc shadow of the drone on the track, used only when no ray-traced
// or shadow-replacing graphics plugin is running. Fades out with height.
namespace shadow {
static float proj[16];static bool haveProj;      // main-pass perspective of this frame
static float sun[3]={.3f,.85f,.3f};static bool haveSun;   // towards the sun, world space
static bool blocked;                              // RT / overhaul plugin active
// Ground height under (x,z): centerline first, then the nearest rider.
static bool groundAt(float x,float z,float& y){
    if(chase::lineHeight(x,z,30.f,y))return true;
    float best=40*40;bool hit=false;
    for(int i=0;i<chase::frame.count;i++){
        auto& r=chase::frame.riders[i];if(!chase::valid(r))continue;
        float dx=r.x-x,dz=r.z-z,d=dx*dx+dz*dz;
        if(d<best){best=d;y=r.y;hit=true;}
    }
    return hit;
}
static void draw(){
    if(blocked||!haveProj||!drone::init)return;
    const float* e=drone::eye;
    float gy;if(!groundAt(e[0],e[2],gy))return;
    float h=e[1]-gy;if(h<0||h>12)return;
    // Follow the sun ray down to the ground (only for a sun reasonably high).
    float sx=e[0],sz=e[2];
    if(haveSun&&sun[1]>.25f){sx-=sun[0]/sun[1]*h;sz-=sun[2]/sun[1]*h;
        float g2;if(groundAt(sx,sz,g2)){gy=g2;h=e[1]-gy;if(h<0)return;}}
    float alpha=.5f*std::clamp(1-h/10.f,0.f,1.f);if(alpha<.02f)return;
    float radius=.32f+.05f*h;
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(drone::camera);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-2,-8);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(0,0,0,alpha);glVertex3f(sx,gy+.06f,sz);
    glColor4f(0,0,0,0);
    for(int i=0;i<=24;i++){float a=i*6.2831853f/24;glVertex3f(sx+radius*cosf(a),gy+.06f,sz+radius*sinf(a));}
    glEnd();
    glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_DEPTH_TEST);
}
}
