#pragma once
// Third-person view: a small FPV quad drawn where the drone really is, the camera
// sits a little behind and above it - as if we were flying it over the track.
namespace model {
static float B[4][3];   // origin, right, up, forward (world)
static void vtx(float x,float y,float z){
    glVertex3f(B[0][0]+B[1][0]*x+B[2][0]*y+B[3][0]*z,B[0][1]+B[1][1]*x+B[2][1]*y+B[3][1]*z,B[0][2]+B[1][2]*x+B[2][2]*y+B[3][2]*z);}
// Flat shading by face direction (no GL lighting): top bright, sides medium, bottom dark.
static void col(const float* c,float k,float a=1){glColor4f(c[0]*k,c[1]*k,c[2]*k,a);}
static void box(float cx,float cy,float cz,float sx,float sy,float sz,const float* c){
    float x0=cx-sx,x1=cx+sx,y0=cy-sy,y1=cy+sy,z0=cz-sz,z1=cz+sz;
    glBegin(GL_QUADS);
    col(c,1.f);  vtx(x0,y1,z0);vtx(x1,y1,z0);vtx(x1,y1,z1);vtx(x0,y1,z1);
    col(c,.45f); vtx(x0,y0,z0);vtx(x1,y0,z0);vtx(x1,y0,z1);vtx(x0,y0,z1);
    col(c,.8f);  vtx(x0,y0,z1);vtx(x1,y0,z1);vtx(x1,y1,z1);vtx(x0,y1,z1);
    col(c,.6f);  vtx(x0,y0,z0);vtx(x1,y0,z0);vtx(x1,y1,z0);vtx(x0,y1,z0);
    col(c,.7f);  vtx(x0,y0,z0);vtx(x0,y0,z1);vtx(x0,y1,z1);vtx(x0,y1,z0);
    col(c,.7f);  vtx(x1,y0,z0);vtx(x1,y0,z1);vtx(x1,y1,z1);vtx(x1,y1,z0);
    glEnd();
}
static void cyl(float cx,float cy,float cz,float r,float h,const float* c){
    const int N=12;
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),z=sinf(t);col(c,.6f+.3f*x);vtx(cx+r*x,cy,cz+r*z);vtx(cx+r*x,cy+h,cz+r*z);}
    glEnd();
    glBegin(GL_TRIANGLE_FAN);col(c,1);vtx(cx,cy+h,cz);for(int i=0;i<=N;i++){float t=i*6.2831853f/N;vtx(cx+r*cosf(t),cy+h,cz+r*sinf(t));}glEnd();
}
static void disc(float cx,float cy,float cz,float r,const float* c,float a){
    glBegin(GL_TRIANGLE_FAN);col(c,1,a*.6f);vtx(cx,cy,cz);
    for(int i=0;i<=20;i++){float t=i*6.2831853f/20;col(c,1,a);vtx(cx+r*cosf(t),cy,cz+r*sinf(t));}glEnd();
}
// Bar between two points in the body plane (arms of the X frame).
static void bar(float x0,float z0,float x1,float z1,float w,float y,float t,const float* c){
    float dx=x1-x0,dz=z1-z0,L=hypotf(dx,dz);if(L<1e-5f)return;float nx=-dz/L*w,nz=dx/L*w;
    glBegin(GL_QUADS);
    col(c,1);   vtx(x0+nx,y+t,z0+nz);vtx(x1+nx,y+t,z1+nz);vtx(x1-nx,y+t,z1-nz);vtx(x0-nx,y+t,z0-nz);
    col(c,.45f);vtx(x0+nx,y,z0+nz);vtx(x1+nx,y,z1+nz);vtx(x1-nx,y,z1-nz);vtx(x0-nx,y,z0-nz);
    col(c,.7f); vtx(x0+nx,y,z0+nz);vtx(x1+nx,y,z1+nz);vtx(x1+nx,y+t,z1+nz);vtx(x0+nx,y+t,z0+nz);
    col(c,.7f); vtx(x0-nx,y,z0-nz);vtx(x1-nx,y,z1-nz);vtx(x1-nx,y+t,z1-nz);vtx(x0-nx,y+t,z0-nz);
    glEnd();
}
static void draw(){
    if(!drone::thirdPerson||!drone::init)return;
    auto& f=*H->frame3d;if(!f.haveProj)return;
    const float* d=drone::drawn;   // eye xyz, heading, bank, nose-down tilt - of the image on screen
    float s=sinf(d[3]),c=cosf(d[3]),a=d[5],b=d[4]*1.6f;
    float f0[3]={s,0,c},r0[3]={c,0,-s};
    float fw[3],up[3],rt[3],u2[3];
    for(int i=0;i<3;i++){float u0=i==1?1.f:0.f;fw[i]=f0[i]*cosf(a)-u0*sinf(a);up[i]=u0*cosf(a)+f0[i]*sinf(a);}
    for(int i=0;i<3;i++){rt[i]=r0[i]*cosf(b)+up[i]*sinf(b);u2[i]=up[i]*cosf(b)-r0[i]*sinf(b);}
    const float S=1.5f;   // a 5-inch quad, slightly enlarged to read on screen
    for(int i=0;i<3;i++){B[0][i]=d[i];B[1][i]=rt[i]*S;B[2][i]=u2[i]*S;B[3][i]=fw[i]*S;}
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(f.proj);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(drone::drawnView);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    static const float carbon[]={.10f,.10f,.11f},motor[]={.55f,.56f,.6f},batt[]={.95f,.55f,.08f},camc[]={.2f,.2f,.22f},lens[]={.05f,.2f,.5f},
                       led[]={1,.08f,.05f},strap[]={.85f,.85f,.85f},prop[]={.75f,.78f,.8f};
    const float A=.085f;   // motor offset (x and z)
    for(int i=0;i<4;i++){float x=i&1?A:-A,z=i&2?A:-A;bar(0,0,x,z,.011f,-.004f,.008f,carbon);}
    box(0,.012f,0,.022f,.012f,.075f,carbon);              // body stack
    box(0,.040f,-.012f,.019f,.014f,.045f,batt);           // battery on top
    box(0,.040f,-.012f,.0205f,.0145f,.006f,strap);        // battery strap
    box(0,.020f,.085f,.016f,.016f,.012f,camc);            // camera pod, nose
    box(0,.022f,.099f,.008f,.008f,.003f,lens);
    box(0,.012f,-.080f,.016f,.004f,.003f,led);            // tail LED
    {float y0=.024f,y1=.075f,z=-.070f;glBegin(GL_LINES);col(carbon,1);vtx(0,y0,z);vtx(0,y1,z-.01f);glEnd();}   // antenna
    for(int i=0;i<4;i++){float x=i&1?A:-A,z=i&2?A:-A;cyl(x,.004f,z,.013f,.016f,motor);}
    // Spinning props: translucent discs with two blurred blades.
    glEnable(GL_BLEND);glDepthMask(GL_FALSE);
    static float spin;spin+=.9f;
    for(int i=0;i<4;i++){float x=i&1?A:-A,z=i&2?A:-A;
        disc(x,.023f,z,.064f,prop,.16f);
        float t=spin*(i==0||i==3?1.f:-1.f)+i;
        glBegin(GL_TRIANGLES);col(prop,1,.30f);
        for(int k=0;k<2;k++){float u=t+k*3.14159f;vtx(x,.0235f,z);vtx(x+.064f*cosf(u-.22f),.0235f,z+.064f*sinf(u-.22f));vtx(x+.064f*cosf(u+.22f),.0235f,z+.064f*sinf(u+.22f));}
        glEnd();}
    glDepthMask(GL_TRUE);glDisable(GL_DEPTH_TEST);
}
}
