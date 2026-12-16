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
// Prop guard (duct): a hollow ring with outer and inner wall and a flat rim on top.
static void duct(float cx,float cy,float cz,float r0,float r1,float h,const float* c,const float* rim){
    const int N=24;
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),z=sinf(t);col(c,.72f+.25f*x);vtx(cx+r1*x,cy,cz+r1*z);vtx(cx+r1*x,cy+h,cz+r1*z);}
    glEnd();
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),z=sinf(t);col(c,.55f-.2f*x);vtx(cx+r0*x,cy,cz+r0*z);vtx(cx+r0*x,cy+h,cz+r0*z);}
    glEnd();
    glBegin(GL_QUAD_STRIP);col(rim,1);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),z=sinf(t);vtx(cx+r0*x,cy+h,cz+r0*z);vtx(cx+r1*x,cy+h,cz+r1*z);}
    glEnd();
    glBegin(GL_QUAD_STRIP);col(c,.45f);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),z=sinf(t);vtx(cx+r0*x,cy,cz+r0*z);vtx(cx+r1*x,cy,cz+r1*z);}
    glEnd();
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
    // Broadcast cinewhoop: four white prop guards, slim grey body, battery slung
    // underneath, an action camera on a tilted mount at the nose, two antennas and a
    // red tally light at the tail.
    static const float carbon[]={.12f,.12f,.13f},motor[]={.30f,.31f,.34f},shell[]={.90f,.91f,.93f},rim[]={.16f,.17f,.19f},body[]={.78f,.79f,.82f},
                       batt[]={.17f,.17f,.19f},camc[]={.13f,.13f,.15f},lens[]={.06f,.16f,.34f},glass[]={.45f,.62f,.85f},
                       tally[]={1,.07f,.05f},accent[]={.05f,.42f,.95f},prop[]={.80f,.83f,.86f};
    const float A=.078f,RI=.064f,RO=.072f;   // motor offset (x and z), guard radii
    for(int i=0;i<4;i++){float x=i&1?A:-A,z=i&2?A:-A;bar(0,0,x,z,.008f,0,.006f,carbon);}
    for(int i=0;i<4;i++){float x=i&1?A:-A,z=i&2?A:-A;
        duct(x,.002f,z,RI,RO,.030f,shell,rim);
        // three struts from the motor to the guard
        for(int k=0;k<3;k++){float t=k*2.0944f+.5f;bar(x,z,x+RI*cosf(t),z+RI*sinf(t),.003f,.003f,.004f,carbon);}
        cyl(x,.004f,z,.012f,.015f,motor);}
    box(0,.016f,-.004f,.024f,.010f,.062f,body);            // body shell
    box(0,.0265f,-.004f,.010f,.0008f,.055f,accent);         // colour stripe along the top
    box(0,-.012f,-.006f,.019f,.012f,.040f,batt);           // battery underneath
    box(0,.030f,.050f,.012f,.006f,.010f,carbon);           // camera mount
    box(0,.052f,.062f,.024f,.017f,.013f,camc);             // action camera
    box(-.008f,.055f,.0765f,.011f,.011f,.002f,lens);       // lens surround
    box(-.008f,.055f,.079f,.007f,.007f,.001f,glass);       // glass
    box(.015f,.063f,.0755f,.003f,.003f,.0008f,tally);      // record light on the camera
    box(0,.029f,-.062f,.010f,.004f,.004f,tally);           // tally light, tail
    glBegin(GL_LINES);col(carbon,1);                       // two antennas, V at the tail
    vtx(-.010f,.026f,-.060f);vtx(-.030f,.075f,-.085f);vtx(.010f,.026f,-.060f);vtx(.030f,.075f,-.085f);glEnd();
    box(-.030f,.077f,-.086f,.003f,.004f,.003f,carbon);box(.030f,.077f,-.086f,.003f,.004f,.003f,carbon);
    // Spinning props: translucent discs with two blurred blades.
    glEnable(GL_BLEND);glDepthMask(GL_FALSE);
    static float spin;spin+=.9f;
    for(int i=0;i<4;i++){float x=i&1?A:-A,z=i&2?A:-A;
        disc(x,.021f,z,.060f,prop,.14f);
        float t=spin*(i==0||i==3?1.f:-1.f)+i;
        glBegin(GL_TRIANGLES);col(prop,1,.30f);
        for(int k=0;k<2;k++){float u=t+k*3.14159f;vtx(x,.0215f,z);vtx(x+.060f*cosf(u-.22f),.0215f,z+.060f*sinf(u-.22f));vtx(x+.060f*cosf(u+.22f),.0215f,z+.060f*sinf(u+.22f));}
        glEnd();}
    glDepthMask(GL_TRUE);glDisable(GL_DEPTH_TEST);
}
}
