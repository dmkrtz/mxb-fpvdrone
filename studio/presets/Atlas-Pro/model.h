#pragma once
// Third-person view: a small FPV quad drawn where the drone really is, the camera
// sits a little behind and above it - as if we were flying it over the track.
// A slim black 5-inch camera quad. No textures: every vertex is lit in software
// (sun diffuse + sky/ground ambient + specular highlight + rim), with a material
// per part - matte carbon, glossy plastic, anodised metal, glass.
namespace model {
static float O[3],U[3][3],S=1;      // origin; unit right / up / forward (world); scale
static float Ld[3],Vd[3],Hd[3];     // to the sun, to the camera, half vector (world)
static float base[3],specK,shin,alpha=1;
static void mat(float r,float g,float b,float spec,float shininess){base[0]=r;base[1]=g;base[2]=b;specK=spec;shin=shininess;}
static void vtx(float x,float y,float z){
    glVertex3f(O[0]+(U[0][0]*x+U[1][0]*y+U[2][0]*z)*S,O[1]+(U[0][1]*x+U[1][1]*y+U[2][1]*z)*S,O[2]+(U[0][2]*x+U[1][2]*y+U[2][2]*z)*S);}
// Normal in body axes -> colour of the following vertices.
static void nrm(float x,float y,float z){
    float n[3];for(int i=0;i<3;i++)n[i]=U[0][i]*x+U[1][i]*y+U[2][i]*z;
    float l=sqrtf(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);if(l<1e-6f)l=1;for(int i=0;i<3;i++)n[i]/=l;
    float ndl=std::max(0.f,n[0]*Ld[0]+n[1]*Ld[1]+n[2]*Ld[2]);
    float ndh=std::max(0.f,n[0]*Hd[0]+n[1]*Hd[1]+n[2]*Hd[2]);
    float ndv=std::max(0.f,n[0]*Vd[0]+n[1]*Vd[1]+n[2]*Vd[2]);
    float h=n[1]*.5f+.5f;                                   // 0 facing the ground, 1 facing the sky
    static const float sky[3]={.55f,.66f,.82f},gnd[3]={.42f,.33f,.24f},sun[3]={1.f,.95f,.86f};
    float sp=specK*powf(ndh,shin)*(ndl>0?1.f:0.f),rim=powf(1-ndv,3.f)*(.05f+.25f*specK);
    float c[3];for(int i=0;i<3;i++){float amb=(gnd[i]+(sky[i]-gnd[i])*h)*.62f;
        c[i]=std::min(1.f,base[i]*(amb+sun[i]*ndl*.95f)+sun[i]*sp+sky[i]*rim);}
    glColor4f(c[0],c[1],c[2],alpha);
}
static void box(float cx,float cy,float cz,float sx,float sy,float sz){
    float x0=cx-sx,x1=cx+sx,y0=cy-sy,y1=cy+sy,z0=cz-sz,z1=cz+sz;
    glBegin(GL_QUADS);
    nrm(0,1,0); vtx(x0,y1,z0);vtx(x1,y1,z0);vtx(x1,y1,z1);vtx(x0,y1,z1);
    nrm(0,-1,0);vtx(x0,y0,z0);vtx(x1,y0,z0);vtx(x1,y0,z1);vtx(x0,y0,z1);
    nrm(0,0,1); vtx(x0,y0,z1);vtx(x1,y0,z1);vtx(x1,y1,z1);vtx(x0,y1,z1);
    nrm(0,0,-1);vtx(x0,y0,z0);vtx(x1,y0,z0);vtx(x1,y1,z0);vtx(x0,y1,z0);
    nrm(-1,0,0);vtx(x0,y0,z0);vtx(x0,y0,z1);vtx(x0,y1,z1);vtx(x0,y1,z0);
    nrm(1,0,0); vtx(x1,y0,z0);vtx(x1,y0,z1);vtx(x1,y1,z1);vtx(x1,y1,z0);
    glEnd();
}
// Upright cylinder / cone frustum (r0 at the bottom, r1 at the top), smooth shaded.
static void cyl(float cx,float cy,float cz,float r0,float r1,float h,int N=16){
    float sl=(r0-r1)/std::max(h,1e-5f);
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),z=sinf(t);nrm(x,sl,z);vtx(cx+r0*x,cy,cz+r0*z);vtx(cx+r1*x,cy+h,cz+r1*z);}
    glEnd();
    glBegin(GL_TRIANGLE_FAN);nrm(0,1,0);vtx(cx,cy+h,cz);for(int i=0;i<=N;i++){float t=i*6.2831853f/N;vtx(cx+r1*cosf(t),cy+h,cz+r1*sinf(t));}glEnd();
    glBegin(GL_TRIANGLE_FAN);nrm(0,-1,0);vtx(cx,cy,cz);for(int i=0;i<=N;i++){float t=i*6.2831853f/N;vtx(cx+r0*cosf(t),cy,cz+r0*sinf(t));}glEnd();
}
// Cylinder lying along the forward axis (lens barrel).
static void barrel(float cx,float cy,float cz,float r,float len,int N=14){
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=N;i++){float t=i*6.2831853f/N,x=cosf(t),y=sinf(t);nrm(x,y,0);vtx(cx+r*x,cy+r*y,cz);vtx(cx+r*x,cy+r*y,cz+len);}
    glEnd();
    glBegin(GL_TRIANGLE_FAN);nrm(0,0,1);vtx(cx,cy,cz+len);for(int i=0;i<=N;i++){float t=i*6.2831853f/N;vtx(cx+r*cosf(t),cy+r*sinf(t),cz+len);}glEnd();
}
// Tapered arm between two points in the body plane.
static void arm(float x0,float z0,float x1,float z1,float w0,float w1,float y,float t){
    float dx=x1-x0,dz=z1-z0,L=hypotf(dx,dz);if(L<1e-5f)return;float nx=-dz/L,nz=dx/L;
    float ax=x0+nx*w0,az=z0+nz*w0,bx=x1+nx*w1,bz=z1+nz*w1,cx=x1-nx*w1,cz=z1-nz*w1,ex=x0-nx*w0,ez=z0-nz*w0;
    glBegin(GL_QUADS);
    nrm(0,1,0);  vtx(ax,y+t,az);vtx(bx,y+t,bz);vtx(cx,y+t,cz);vtx(ex,y+t,ez);
    nrm(0,-1,0); vtx(ax,y,az);vtx(bx,y,bz);vtx(cx,y,cz);vtx(ex,y,ez);
    nrm(nx,0,nz);vtx(ax,y,az);vtx(bx,y,bz);vtx(bx,y+t,bz);vtx(ax,y+t,az);
    nrm(-nx,0,-nz);vtx(ex,y,ez);vtx(cx,y,cz);vtx(cx,y+t,cz);vtx(ex,y+t,ez);
    glEnd();
}
static void parts();
static void draw(){
    if(!drone::thirdPerson||!drone::init)return;
    auto& f=*H->frame3d;if(!f.haveProj)return;
    const float* d=drone::drawn;   // eye xyz, heading, bank, nose-down tilt - of the image on screen
    float s=sinf(d[3]),c=cosf(d[3]),a=d[5],b=d[4]*1.6f;
    float f0[3]={s,0,c},r0[3]={c,0,-s};
    float fw[3],up[3];
    for(int i=0;i<3;i++){float u0=i==1?1.f:0.f;fw[i]=f0[i]*cosf(a)-u0*sinf(a);up[i]=u0*cosf(a)+f0[i]*sinf(a);}
    for(int i=0;i<3;i++){U[0][i]=r0[i]*cosf(b)+up[i]*sinf(b);U[1][i]=up[i]*cosf(b)-r0[i]*sinf(b);U[2][i]=fw[i];O[i]=d[i];}
    if(drone::drawnAcro)for(int a=0;a<3;a++)for(int i=0;i<3;i++)U[a][i]=drone::drawnBody[a*3+i];   // acro: the real attitude
    S=1.2f;   // a 5-inch quad, slightly enlarged to read on screen
    // Light: the game's sun if known, else a high sun from the front left.
    {float L[3]={.35f,.85f,.4f};if(shadow::sunOk)for(int i=0;i<3;i++)L[i]=shadow::sunW[i];
     if(L[1]<.15f)L[1]=.15f;
     float l=sqrtf(L[0]*L[0]+L[1]*L[1]+L[2]*L[2]);for(int i=0;i<3;i++)Ld[i]=L[i]/l;
     float v[3];for(int i=0;i<3;i++)v[i]=drone::camEye[i]-d[i];
     l=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);if(l<1e-4f){v[1]=1;l=1;}for(int i=0;i<3;i++)Vd[i]=v[i]/l;
     float h[3];for(int i=0;i<3;i++)h[i]=Ld[i]+Vd[i];
     l=sqrtf(h[0]*h[0]+h[1]*h[1]+h[2]*h[2]);if(l<1e-4f){h[1]=1;l=1;}for(int i=0;i<3;i++)Hd[i]=h[i]/l;}
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(f.proj);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(drone::drawnView);
    parts();
}
// A small orange cross lying on the ground where the camera looks (the "land here"
// target; while landing it marks the spot and pulses). Grows with distance a little so
// it stays readable; depth-tested against the game, lifted 4 cm.
static void aimCross(){
    if(!drone::enabled||chase::mode||drone::hideHud)return;
    auto& f=*H->frame3d;if(!f.haveProj)return;
    // only with a landing planned: Select held (aiming), or a landing under way; after
    // touch-down it stays 1 s and fades out
    float fade=1;
    if(drone::landDoneT&&(drone::landedMark||drone::freeLand)&&!drone::selHeld){float t=(GetTickCount64()-drone::landDoneT)/1000.f;if(t>=1.3f)return;fade=std::clamp((1.3f-t)/.3f,0.f,1.f);}
    const float* p=drone::aimOk?drone::aimPos:(drone::landing||drone::freeLand||drone::landedMark)?drone::landPos:nullptr;if(!p)return;
    float dist=sqrtf((p[0]-drone::camEye[0])*(p[0]-drone::camEye[0])+(p[1]-drone::camEye[1])*(p[1]-drone::camEye[1])+(p[2]-drone::camEye[2])*(p[2]-drone::camEye[2]));
    float puls=(drone::landing||drone::freeLand)?1+.25f*sinf(GetTickCount64()*.012f):1.f;
    float L=std::clamp(.25f+dist*.018f,.3f,3.5f)*puls,W=L*.22f,y=p[1]+.04f;
    float h=drone::heading,c=cosf(h),s=sinf(h),ax[2]={c,-s},az[2]={s,c};   // arms along and across the view
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(f.proj);glMatrixMode(GL_MODELVIEW);glLoadMatrixf(drone::drawnView);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-2,-2);
    auto bar=[&](const float* a,const float* b,float len,float wid,float r,float g,float bl,float al){
        glColor4f(r,g,bl,al);glBegin(GL_QUADS);
        glVertex3f(p[0]-a[0]*len-b[0]*wid,y,p[2]-a[1]*len-b[1]*wid);glVertex3f(p[0]+a[0]*len-b[0]*wid,y,p[2]+a[1]*len-b[1]*wid);
        glVertex3f(p[0]+a[0]*len+b[0]*wid,y,p[2]+a[1]*len+b[1]*wid);glVertex3f(p[0]-a[0]*len+b[0]*wid,y,p[2]-a[1]*len+b[1]*wid);glEnd();};
    float o=W*.45f;   // dark outline, then the orange cross
    bar(ax,az,L+o,W/2+o,0,0,0,.55f*fade);bar(az,ax,L+o,W/2+o,0,0,0,.55f*fade);
    bar(ax,az,L,W/2,1,.45f,.05f,.95f*fade);bar(az,ax,L,W/2,1,.45f,.05f,.95f*fade);
    glDisable(GL_POLYGON_OFFSET_FILL);glDepthMask(GL_TRUE);
}
// The quad itself (O, U, S, light set by the caller).
static void parts(){
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);
    alpha=1;
    // Colours from the drone design (F8 "Drone design")
    auto pal=[](int i){return tune::palette[std::clamp(i,0,9)];};
    auto carbon=[&]{auto c=pal(tune::dFrame);mat(c[0],c[1],c[2],.22f,28);};      // frame
    auto plastic=[]{mat(.03f,.03f,.035f,.45f,60);};      // glossy black plastic
    auto rubber=[]{mat(.05f,.05f,.055f,.04f,8);};        // matte (TPU, battery wrap)
    auto metal=[]{mat(.20f,.21f,.23f,.9f,90);};          // gunmetal
    auto anod=[&]{auto c=pal(tune::dAccent);mat(c[0],c[1],c[2],.9f,70);};      // anodised accents
    auto tpu=[&]{auto c=pal(tune::dTpu);mat(c[0],c[1],c[2],.06f,8);};          // printed TPU parts
    // Atlas Pro | F8: dFrame,dAccent,dProps,dTpu = 9,2,9,2 | dCam,dAnt = 1,3 | uptilt = 20
    carbon(); arm(-0.010000f,-0.028080f,-0.096000f,-0.092000f,0.013000f,0.006000f,-0.003000f,0.005000f);
    anod(); arm(-0.010000f,-0.028080f,-0.096000f,-0.092000f,0.002400f,0.001300f,0.002000f,0.000750f);
    plastic(); arm(-0.046980f,-0.055566f,-0.048980f,-0.056666f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(-0.053860f,-0.060679f,-0.055860f,-0.061779f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(-0.060740f,-0.065793f,-0.062740f,-0.066893f,0.011180f,0.006000f,0.002800f,0.001000f);
    tpu(); cyl(-0.096000f,-0.005000f,-0.092000f,0.012000f,0.014000f,0.004000f,16);
    carbon(); cyl(-0.096000f,-0.001000f,-0.092000f,0.014000f,0.014000f,0.004000f,16);
    plastic(); cyl(-0.096000f,0.003000f,-0.092000f,0.012000f,0.012000f,0.004000f,16);
    anod(); cyl(-0.096000f,0.007000f,-0.092000f,0.012400f,0.012400f,0.002000f,16);
    metal(); cyl(-0.096000f,0.009000f,-0.092000f,0.012400f,0.011800f,0.009000f,16);
    anod(); cyl(-0.096000f,0.018000f,-0.092000f,0.012000f,0.007000f,0.003000f,16);
    plastic(); cyl(-0.096000f,0.021000f,-0.092000f,0.007000f,0.007000f,0.005000f,16);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(-0.096000f,0.026000f,-0.092000f,0.004000f,0.003800f,0.004000f,6);
    plastic(); cyl(-0.096000f,0.030000f,-0.092000f,0.002000f,0.002000f,0.000500f,8);
    rubber(); cyl(-0.087000f,0.019600f,-0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.089636f,0.019600f,-0.085636f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.096000f,0.019600f,-0.083000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.102364f,0.019600f,-0.085636f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.105000f,0.019600f,-0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.102364f,0.019600f,-0.098364f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.096000f,0.019600f,-0.101000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.089636f,0.019600f,-0.098364f,0.001350f,0.001350f,0.000800f,6);
    carbon(); arm(0.010000f,-0.028080f,0.096000f,-0.092000f,0.013000f,0.006000f,-0.003000f,0.005000f);
    anod(); arm(0.010000f,-0.028080f,0.096000f,-0.092000f,0.002400f,0.001300f,0.002000f,0.000750f);
    plastic(); arm(0.046980f,-0.055566f,0.048980f,-0.056666f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(0.053860f,-0.060679f,0.055860f,-0.061779f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(0.060740f,-0.065793f,0.062740f,-0.066893f,0.011180f,0.006000f,0.002800f,0.001000f);
    tpu(); cyl(0.096000f,-0.005000f,-0.092000f,0.012000f,0.014000f,0.004000f,16);
    carbon(); cyl(0.096000f,-0.001000f,-0.092000f,0.014000f,0.014000f,0.004000f,16);
    plastic(); cyl(0.096000f,0.003000f,-0.092000f,0.012000f,0.012000f,0.004000f,16);
    anod(); cyl(0.096000f,0.007000f,-0.092000f,0.012400f,0.012400f,0.002000f,16);
    metal(); cyl(0.096000f,0.009000f,-0.092000f,0.012400f,0.011800f,0.009000f,16);
    anod(); cyl(0.096000f,0.018000f,-0.092000f,0.012000f,0.007000f,0.003000f,16);
    plastic(); cyl(0.096000f,0.021000f,-0.092000f,0.007000f,0.007000f,0.005000f,16);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(0.096000f,0.026000f,-0.092000f,0.004000f,0.003800f,0.004000f,6);
    plastic(); cyl(0.096000f,0.030000f,-0.092000f,0.002000f,0.002000f,0.000500f,8);
    rubber(); cyl(0.105000f,0.019600f,-0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.102364f,0.019600f,-0.085636f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.096000f,0.019600f,-0.083000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.089636f,0.019600f,-0.085636f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.087000f,0.019600f,-0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.089636f,0.019600f,-0.098364f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.096000f,0.019600f,-0.101000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.102364f,0.019600f,-0.098364f,0.001350f,0.001350f,0.000800f,6);
    carbon(); arm(-0.010000f,0.063180f,-0.116000f,0.092000f,0.013000f,0.006000f,-0.003000f,0.005000f);
    anod(); arm(-0.010000f,0.063180f,-0.116000f,0.092000f,0.002400f,0.001300f,0.002000f,0.000750f);
    plastic(); arm(-0.055580f,0.075573f,-0.057580f,0.076673f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(-0.064060f,0.077878f,-0.066060f,0.078978f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(-0.072540f,0.080184f,-0.074540f,0.081284f,0.011180f,0.006000f,0.002800f,0.001000f);
    tpu(); cyl(-0.116000f,-0.005000f,0.092000f,0.012000f,0.014000f,0.004000f,16);
    carbon(); cyl(-0.116000f,-0.001000f,0.092000f,0.014000f,0.014000f,0.004000f,16);
    plastic(); cyl(-0.116000f,0.003000f,0.092000f,0.012000f,0.012000f,0.004000f,16);
    anod(); cyl(-0.116000f,0.007000f,0.092000f,0.012400f,0.012400f,0.002000f,16);
    metal(); cyl(-0.116000f,0.009000f,0.092000f,0.012400f,0.011800f,0.009000f,16);
    anod(); cyl(-0.116000f,0.018000f,0.092000f,0.012000f,0.007000f,0.003000f,16);
    plastic(); cyl(-0.116000f,0.021000f,0.092000f,0.007000f,0.007000f,0.005000f,16);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(-0.116000f,0.026000f,0.092000f,0.004000f,0.003800f,0.004000f,6);
    plastic(); cyl(-0.116000f,0.030000f,0.092000f,0.002000f,0.002000f,0.000500f,8);
    rubber(); cyl(-0.107000f,0.019600f,0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.109636f,0.019600f,0.098364f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.116000f,0.019600f,0.101000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.122364f,0.019600f,0.098364f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.125000f,0.019600f,0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.122364f,0.019600f,0.085636f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.116000f,0.019600f,0.083000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(-0.109636f,0.019600f,0.085636f,0.001350f,0.001350f,0.000800f,6);
    carbon(); arm(0.010000f,0.063180f,0.116000f,0.092000f,0.013000f,0.006000f,-0.003000f,0.005000f);
    anod(); arm(0.010000f,0.063180f,0.116000f,0.092000f,0.002400f,0.001300f,0.002000f,0.000750f);
    plastic(); arm(0.055580f,0.075573f,0.057580f,0.076673f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(0.064060f,0.077878f,0.066060f,0.078978f,0.011180f,0.006000f,0.002800f,0.001000f);
    plastic(); arm(0.072540f,0.080184f,0.074540f,0.081284f,0.011180f,0.006000f,0.002800f,0.001000f);
    tpu(); cyl(0.116000f,-0.005000f,0.092000f,0.012000f,0.014000f,0.004000f,16);
    carbon(); cyl(0.116000f,-0.001000f,0.092000f,0.014000f,0.014000f,0.004000f,16);
    plastic(); cyl(0.116000f,0.003000f,0.092000f,0.012000f,0.012000f,0.004000f,16);
    anod(); cyl(0.116000f,0.007000f,0.092000f,0.012400f,0.012400f,0.002000f,16);
    metal(); cyl(0.116000f,0.009000f,0.092000f,0.012400f,0.011800f,0.009000f,16);
    anod(); cyl(0.116000f,0.018000f,0.092000f,0.012000f,0.007000f,0.003000f,16);
    plastic(); cyl(0.116000f,0.021000f,0.092000f,0.007000f,0.007000f,0.005000f,16);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(0.116000f,0.026000f,0.092000f,0.004000f,0.003800f,0.004000f,6);
    plastic(); cyl(0.116000f,0.030000f,0.092000f,0.002000f,0.002000f,0.000500f,8);
    rubber(); cyl(0.125000f,0.019600f,0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.122364f,0.019600f,0.098364f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.116000f,0.019600f,0.101000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.109636f,0.019600f,0.098364f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.107000f,0.019600f,0.092000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.109636f,0.019600f,0.085636f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.116000f,0.019600f,0.083000f,0.001350f,0.001350f,0.000800f,6);
    rubber(); cyl(0.122364f,0.019600f,0.085636f,0.001350f,0.001350f,0.000800f,6);
    carbon(); box(0.000000f,0.002000f,0.000000f,0.016000f,0.001500f,0.078000f);
    carbon(); box(0.000000f,0.030000f,0.000000f,0.015000f,0.001200f,0.077000f);
    tpu(); arm(-0.015000f,-0.075000f,-0.015000f,0.076000f,0.001400f,0.001000f,0.029000f,0.002600f);
    anod(); cyl(-0.013000f,0.003000f,-0.073000f,0.002200f,0.002200f,0.027000f,8);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(-0.013000f,0.031200f,-0.073000f,0.002600f,0.002600f,0.001000f,8);
    rubber(); cyl(-0.013000f,0.032200f,-0.073000f,0.001300f,0.001300f,0.000300f,6);
    anod(); cyl(-0.013000f,0.003000f,0.000000f,0.002200f,0.002200f,0.027000f,8);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(-0.013000f,0.031200f,0.000000f,0.002600f,0.002600f,0.001000f,8);
    rubber(); cyl(-0.013000f,0.032200f,0.000000f,0.001300f,0.001300f,0.000300f,6);
    anod(); cyl(-0.013000f,0.003000f,0.073000f,0.002200f,0.002200f,0.027000f,8);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(-0.013000f,0.031200f,0.073000f,0.002600f,0.002600f,0.001000f,8);
    rubber(); cyl(-0.013000f,0.032200f,0.073000f,0.001300f,0.001300f,0.000300f,6);
    tpu(); box(-0.013000f,0.016000f,0.074000f,0.002000f,0.009000f,0.010000f);
    rubber(); box(-0.008000f,-0.013000f,-0.002000f,0.007900f,0.010000f,0.042900f);
    tpu(); box(-0.008000f,-0.013000f,-0.024180f,0.008500f,0.010600f,0.003000f);
    tpu(); box(-0.008000f,-0.013000f,0.024180f,0.008500f,0.010600f,0.003000f);
    tpu(); arm(0.015000f,-0.075000f,0.015000f,0.076000f,0.001400f,0.001000f,0.029000f,0.002600f);
    anod(); cyl(0.013000f,0.003000f,-0.073000f,0.002200f,0.002200f,0.027000f,8);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(0.013000f,0.031200f,-0.073000f,0.002600f,0.002600f,0.001000f,8);
    rubber(); cyl(0.013000f,0.032200f,-0.073000f,0.001300f,0.001300f,0.000300f,6);
    anod(); cyl(0.013000f,0.003000f,0.000000f,0.002200f,0.002200f,0.027000f,8);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(0.013000f,0.031200f,0.000000f,0.002600f,0.002600f,0.001000f,8);
    rubber(); cyl(0.013000f,0.032200f,0.000000f,0.001300f,0.001300f,0.000300f,6);
    anod(); cyl(0.013000f,0.003000f,0.073000f,0.002200f,0.002200f,0.027000f,8);
    mat(0.530f,0.570f,0.600f,.7f,60); cyl(0.013000f,0.031200f,0.073000f,0.002600f,0.002600f,0.001000f,8);
    rubber(); cyl(0.013000f,0.032200f,0.073000f,0.001300f,0.001300f,0.000300f,6);
    tpu(); box(0.013000f,0.016000f,0.074000f,0.002000f,0.009000f,0.010000f);
    rubber(); box(0.008000f,-0.013000f,-0.002000f,0.007900f,0.010000f,0.042900f);
    tpu(); box(0.008000f,-0.013000f,-0.024180f,0.008500f,0.010600f,0.003000f);
    tpu(); box(0.008000f,-0.013000f,0.024180f,0.008500f,0.010600f,0.003000f);
    mat(0.025f,0.180f,0.140f,.7f,60); box(0.000000f,0.005000f,0.000000f,0.011000f,0.001000f,0.014000f);
    plastic(); box(0.000000f,0.007000f,0.000000f,0.006000f,0.001000f,0.007000f);
    mat(0.025f,0.180f,0.140f,.7f,60); box(0.000000f,0.010000f,0.000000f,0.011000f,0.001000f,0.014000f);
    plastic(); box(0.000000f,0.012000f,0.000000f,0.006000f,0.001000f,0.007000f);
    mat(0.025f,0.180f,0.140f,.7f,60); box(0.000000f,0.015000f,0.000000f,0.011000f,0.001000f,0.014000f);
    plastic(); box(0.000000f,0.017000f,0.000000f,0.006000f,0.001000f,0.007000f);
    metal(); box(0.000000f,0.010000f,-0.043680f,0.010000f,0.006000f,0.010000f);
    plastic(); box(0.000000f,0.012000f,-0.078000f,0.012000f,0.005000f,0.003000f);
    mat(1.000f,0.060f,0.025f,.7f,60); box(0.000000f,0.012000f,-0.081000f,0.009000f,0.002000f,0.001000f);
    metal(); box(0.000000f,0.031350f,-0.065000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.059000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.053000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.047000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.041000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.035000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.029000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.023000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.017000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.011000f,0.009000f,0.000350f,0.001250f);
    metal(); box(0.000000f,0.031350f,-0.005000f,0.009000f,0.000350f,0.001250f);
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(tune::g("uptilt"))*.017453293f,pn=tune::g("pan")*.017453293f,cq=cosf(pn),sq=sinf(pn);for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.016000f+B[2][j]*0.078000f);float r=B[0][j]*cq-B[2][j]*sq,f=B[2][j]*cq+B[0][j]*sq;U[0][j]=r;U[1][j]=B[1][j]*cosf(t)-f*sinf(t);U[2][j]=f*cosf(t)+B[1][j]*sinf(t);}
    plastic(); box(0.000000f,0.000000f,0.000000f,0.009000f,0.008000f,0.007000f);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(tune::g("uptilt")-90)*.017453293f,pn=tune::g("pan")*.017453293f,cq=cosf(pn),sq=sinf(pn);for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.016000f+B[2][j]*0.078000f);float r=B[0][j]*cq-B[2][j]*sq,f=B[2][j]*cq+B[0][j]*sq;U[0][j]=r;U[1][j]=B[1][j]*cosf(t)-f*sinf(t);U[2][j]=f*cosf(t)+B[1][j]*sinf(t);}
    metal(); cyl(0.000000f,0.006000f,0.000000f,0.007000f,0.007000f,0.006000f,16);
    anod(); cyl(0.000000f,0.012000f,0.000000f,0.007000f,0.006600f,0.001000f,16);
    mat(0.030f,0.150f,0.380f,.7f,60); cyl(0.000000f,0.013000f,0.000000f,0.005700f,0.004700f,0.001700f,16);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
if(tune::dCam==1){
    tpu(); box(0.000000f,0.034000f,0.058000f,0.013000f,0.003000f,0.011000f);
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(tune::g("atilt"))*.017453293f,pn=tune::g("pan")*.017453293f,cq=cosf(pn),sq=sinf(pn);for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.036000f+B[2][j]*0.058000f);float r=B[0][j]*cq-B[2][j]*sq,f=B[2][j]*cq+B[0][j]*sq;U[0][j]=r;U[1][j]=B[1][j]*cosf(t)-f*sinf(t);U[2][j]=f*cosf(t)+B[1][j]*sinf(t);}
    tpu(); box(0.000000f,0.002000f,0.000000f,0.014000f,0.003000f,0.010000f);
    plastic(); box(0.000000f,0.019000f,0.000000f,0.021000f,0.015000f,0.010000f);
    metal(); box(0.010000f,0.020000f,0.010000f,0.007000f,0.006000f,0.000500f);
    mat(1.000f,0.060f,0.025f,.7f,60); box(0.015000f,0.031000f,0.010000f,0.001000f,0.001000f,0.001000f);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(tune::g("atilt")-90)*.017453293f,pn=tune::g("pan")*.017453293f,cq=cosf(pn),sq=sinf(pn);for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.036000f+B[2][j]*0.058000f);float r=B[0][j]*cq-B[2][j]*sq,f=B[2][j]*cq+B[0][j]*sq;U[0][j]=r;U[1][j]=B[1][j]*cosf(t)-f*sinf(t);U[2][j]=f*cosf(t)+B[1][j]*sinf(t);}
    metal(); cyl(-0.009000f,0.010000f,-0.022000f,0.009000f,0.009000f,0.004000f,16);
    mat(0.030f,0.150f,0.380f,.7f,60); cyl(-0.009000f,0.014000f,-0.022000f,0.007000f,0.006000f,0.001000f,16);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
}
if(tune::dCam==2){
    tpu(); box(0.000000f,0.034000f,0.058000f,0.013000f,0.003000f,0.011000f);
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(tune::g("atilt"))*.017453293f,pn=tune::g("pan")*.017453293f,cq=cosf(pn),sq=sinf(pn);for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.036000f+B[2][j]*0.058000f);float r=B[0][j]*cq-B[2][j]*sq,f=B[2][j]*cq+B[0][j]*sq;U[0][j]=r;U[1][j]=B[1][j]*cosf(t)-f*sinf(t);U[2][j]=f*cosf(t)+B[1][j]*sinf(t);}
    tpu(); box(0.000000f,0.002000f,0.000000f,0.014000f,0.003000f,0.010000f);
    plastic(); box(0.000000f,0.014500f,0.000000f,0.014700f,0.010500f,0.007000f);
    metal(); box(0.007000f,0.015200f,0.007000f,0.004900f,0.004200f,0.000500f);
    mat(1.000f,0.060f,0.025f,.7f,60); box(0.010500f,0.022900f,0.007000f,0.001000f,0.001000f,0.001000f);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(tune::g("atilt")-90)*.017453293f,pn=tune::g("pan")*.017453293f,cq=cosf(pn),sq=sinf(pn);for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.036000f+B[2][j]*0.058000f);float r=B[0][j]*cq-B[2][j]*sq,f=B[2][j]*cq+B[0][j]*sq;U[0][j]=r;U[1][j]=B[1][j]*cosf(t)-f*sinf(t);U[2][j]=f*cosf(t)+B[1][j]*sinf(t);}
    metal(); cyl(-0.006300f,0.007000f,-0.016600f,0.006300f,0.006300f,0.004000f,16);
    mat(0.030f,0.150f,0.380f,.7f,60); cyl(-0.006300f,0.011000f,-0.016600f,0.004900f,0.004200f,0.001000f,16);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
}
if(tune::dAnt==1){
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(30)*.017453293f;for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.030000f+B[2][j]*-0.073000f);U[1][j]=B[1][j]*cosf(t)-B[2][j]*sinf(t);U[2][j]=B[2][j]*cosf(t)+B[1][j]*sinf(t);}
    rubber(); cyl(0.000000f,-0.002000f,0.000000f,0.001600f,0.001400f,0.041000f,8);
    tpu(); cyl(0.000000f,0.039000f,0.000000f,0.004000f,0.003800f,0.009000f,10);
    plastic(); cyl(0.000000f,0.048000f,0.000000f,0.003800f,0.002000f,0.002000f,10);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
}
if(tune::dAnt==2){
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(30)*.017453293f;for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.030000f+B[2][j]*-0.073000f);U[1][j]=B[1][j]*cosf(t)-B[2][j]*sinf(t);U[2][j]=B[2][j]*cosf(t)+B[1][j]*sinf(t);}
    rubber(); cyl(-0.010000f,-0.002000f,0.000000f,0.001600f,0.001400f,0.041000f,8);
    tpu(); cyl(-0.010000f,0.039000f,0.000000f,0.004000f,0.003800f,0.009000f,10);
    plastic(); cyl(-0.010000f,0.048000f,0.000000f,0.003800f,0.002000f,0.002000f,10);
    rubber(); cyl(0.010000f,-0.002000f,0.000000f,0.001600f,0.001400f,0.041000f,8);
    tpu(); cyl(0.010000f,0.039000f,0.000000f,0.004000f,0.003800f,0.009000f,10);
    plastic(); cyl(0.010000f,0.048000f,0.000000f,0.003800f,0.002000f,0.002000f,10);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
}
if(tune::dAnt==3){
{float B[3][3],P[3];memcpy(B,U,sizeof U);memcpy(P,O,sizeof O);float t=(30)*.017453293f;for(int j=0;j<3;j++){O[j]+=S*(B[1][j]*0.030000f+B[2][j]*-0.073000f);U[1][j]=B[1][j]*cosf(t)-B[2][j]*sinf(t);U[2][j]=B[2][j]*cosf(t)+B[1][j]*sinf(t);}
    rubber(); cyl(-0.010000f,-0.002000f,0.000000f,0.001600f,0.001400f,0.075000f,8);
    tpu(); cyl(-0.010000f,0.073000f,0.000000f,0.004000f,0.003800f,0.009000f,10);
    plastic(); cyl(-0.010000f,0.082000f,0.000000f,0.003800f,0.002000f,0.002000f,10);
    rubber(); cyl(0.010000f,-0.002000f,0.000000f,0.001600f,0.001400f,0.075000f,8);
    tpu(); cyl(0.010000f,0.073000f,0.000000f,0.004000f,0.003800f,0.009000f,10);
    plastic(); cyl(0.010000f,0.082000f,0.000000f,0.003800f,0.002000f,0.002000f,10);
memcpy(U,B,sizeof U);memcpy(O,P,sizeof O);}
}
    tpu(); box(-0.022000f,-0.018500f,-0.046800f,0.003000f,0.018500f,0.004000f);
    rubber(); box(-0.022000f,-0.037000f,-0.046800f,0.007000f,0.002000f,0.007000f);
    tpu(); box(-0.022000f,-0.018500f,0.046800f,0.003000f,0.018500f,0.004000f);
    rubber(); box(-0.022000f,-0.037000f,0.046800f,0.007000f,0.002000f,0.007000f);
    carbon(); box(-0.022000f,-0.037000f,0.000000f,0.004000f,0.002000f,0.062400f);
    tpu(); box(0.022000f,-0.018500f,-0.046800f,0.003000f,0.018500f,0.004000f);
    rubber(); box(0.022000f,-0.037000f,-0.046800f,0.007000f,0.002000f,0.007000f);
    tpu(); box(0.022000f,-0.018500f,0.046800f,0.003000f,0.018500f,0.004000f);
    rubber(); box(0.022000f,-0.037000f,0.046800f,0.007000f,0.002000f,0.007000f);
    carbon(); box(0.022000f,-0.037000f,0.000000f,0.004000f,0.002000f,0.062400f);
    tpu(); box(0.000000f,0.035000f,-0.063000f,0.010000f,0.004000f,0.010000f);
    mat(0.530f,0.570f,0.600f,.7f,60); box(0.000000f,0.040000f,-0.063000f,0.008000f,0.001000f,0.008000f);
    mat(0.025f,0.180f,0.140f,.7f,60); box(0.000000f,0.041500f,-0.063000f,0.005000f,0.000500f,0.005000f);
    tpu(); cyl(-0.096000f,-0.008000f,-0.092000f,0.016000f,0.016000f,0.003000f,16);
    tpu(); box(-0.096000f,-0.003000f,-0.092000f,0.016000f,0.005000f,0.004000f);
    tpu(); cyl(0.096000f,-0.008000f,-0.092000f,0.016000f,0.016000f,0.003000f,16);
    tpu(); box(0.096000f,-0.003000f,-0.092000f,0.016000f,0.005000f,0.004000f);
    tpu(); cyl(-0.116000f,-0.008000f,0.092000f,0.016000f,0.016000f,0.003000f,16);
    tpu(); box(-0.116000f,-0.003000f,0.092000f,0.016000f,0.005000f,0.004000f);
    tpu(); cyl(0.116000f,-0.008000f,0.092000f,0.016000f,0.016000f,0.003000f,16);
    tpu(); box(0.116000f,-0.003000f,0.092000f,0.016000f,0.005000f,0.004000f);
    tpu(); box(-0.018000f,-0.012000f,0.000000f,0.002000f,0.012000f,0.050700f);
    tpu(); box(0.018000f,-0.012000f,0.000000f,0.002000f,0.012000f,0.050700f);
    metal(); box(0.000000f,0.003000f,0.082000f,0.015000f,0.004000f,0.003000f);
    mat(0.530f,0.570f,0.600f,.7f,60); box(-0.010000f,0.003000f,0.085000f,0.001800f,0.002000f,0.001000f);
    mat(0.530f,0.570f,0.600f,.7f,60); box(-0.005000f,0.003000f,0.085000f,0.001800f,0.002000f,0.001000f);
    mat(0.530f,0.570f,0.600f,.7f,60); box(0.000000f,0.003000f,0.085000f,0.001800f,0.002000f,0.001000f);
    mat(0.530f,0.570f,0.600f,.7f,60); box(0.005000f,0.003000f,0.085000f,0.001800f,0.002000f,0.001000f);
    mat(0.530f,0.570f,0.600f,.7f,60); box(0.010000f,0.003000f,0.085000f,0.001800f,0.002000f,0.001000f);

    static float spin=0,rpm=.9f;
    rpm+=((acro::active&&!acro::armed?0.f:.9f)-rpm)*.025f;
    spin=fmodf(spin+rpm,6.2831853f);
    float blur=std::clamp(rpm/.5f,0.f,1.f);
    const float hubs[][2]={{-0.09600f,-0.09200f},{0.09600f,-0.09200f},{-0.11600f,0.09200f},{0.11600f,0.09200f}};
    const float blade[][3]={{0.065000f,0.035000f,-0.035000f},{0.280000f,0.095000f,-0.074000f},{0.570000f,0.108000f,-0.113000f},{0.820000f,0.044000f,-0.160000f},{0.976000f,-0.095000f,-0.190000f},{0.980000f,-0.158000f,-0.170000f}};
    const float R=0.065000f;
    auto pc=pal(tune::dProps);
    glEnable(GL_BLEND);glDepthMask(GL_FALSE);
    for(int i=0;i<4;i++){
        float x=hubs[i][0],z=hubs[i][1],dir=(i==0||i==3)?1.f:-1.f;
        if(blur>.01f){
            glBegin(GL_TRIANGLE_FAN);glColor4f(pc[0],pc[1],pc[2],.03f*blur);vtx(x,.0245f,z);
            for(int j=0;j<=36;j++){float u=j*.17453293f;glColor4f(pc[0],pc[1],pc[2],.17f*blur);vtx(x+R*cosf(u),.0245f,z+R*sinf(u));}glEnd();
        }
        for(int k=0;k<3;k++){
            float a=dir*spin+i*.7f+k*2.0943951f,c=cosf(a),s=sinf(a);
            glBegin(GL_QUAD_STRIP);
            for(auto &b:blade)for(int j=1;j<=2;j++){
                float r=b[0]*R,w=b[j]*R*dir;
                float light=j==1?1.18f:.78f;
                glColor4f(pc[0]*light,pc[1]*light,pc[2]*light,1.f-.82f*blur);
                vtx(x+r*c-w*s,j==1?.0255f:.0235f,z+r*s+w*c);
            }
            glEnd();
        }
    }
    glDepthMask(GL_TRUE);glDisable(GL_DEPTH_TEST);
}
// Live preview for the F8 design page: the quad turning slowly in a box (screen px,
// top-left origin), lit from the upper left, seen a little from above.
static void preview(int x,int y,int w,int h,int Hh){
    glEnable(GL_SCISSOR_TEST);glViewport(x,Hh-y-h,w,h);glScissor(x,Hh-y-h,w,h);
    glDepthMask(GL_TRUE);glClear(GL_DEPTH_BUFFER_BIT);
    float a=.05f*tanf(.2618f),asp=float(w)/h;
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-a*asp,a*asp,-a,a,.05,5);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    float t=float(GetTickCount64()%12000)/12000*6.2831853f,p=.5f,cp=cosf(p),sp=sinf(p);
    float B[3][3]={{cosf(t),0,-sinf(t)},{0,1,0},{sinf(t),0,cosf(t)}};
    for(int k=0;k<3;k++){U[k][0]=B[k][0];U[k][1]=B[k][1]*cp-B[k][2]*sp;U[k][2]=B[k][1]*sp+B[k][2]*cp;}
    O[0]=0;O[1]=-.005f;O[2]=-.88f;S=1.2f;
    float L[3]={-.4f,.8f,.45f},l=sqrtf(L[0]*L[0]+L[1]*L[1]+L[2]*L[2]);for(int i=0;i<3;i++)Ld[i]=L[i]/l;
    Vd[0]=0;Vd[1]=0;Vd[2]=1;float hh[3]={Ld[0],Ld[1],Ld[2]+1};l=sqrtf(hh[0]*hh[0]+hh[1]*hh[1]+hh[2]*hh[2]);for(int i=0;i<3;i++)Hd[i]=hh[i]/l;
    parts();
    glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glEnable(GL_BLEND);
}
}
