#pragma once
// Third-person view: a small FPV quad drawn where the drone really is, the camera
// sits a little behind and above it - as if we were flying it over the track.
// A slim black 5-inch camera quad. No textures: every vertex is lit in software
// (sun diffuse + sky/ground ambient + specular highlight + rim), with a material
// per part - matte carbon, glossy plastic, anodised metal, glass.
#include "parametric_lighting.h"
namespace model {
static float nativeEyeWorld[3];
static float O[3],U[3][3],S=1;      // origin; unit right / up / forward (world); scale
static float Ld[3],Vd[3],Hd[3];     // to the sun, to the camera, half vector (world)
static float base[3],specK,shin,alpha=1;
// FPV camera part relative to the body, of the drone being drawn (deg): the own drone from its camera rig (drone::drawnCam),
// another player's from the relay when it sends it (O14), else the 1.3.2 look (own uptilt, no pan).
static float camPan=0,camTilt=25;
static float sizeMul=1;   // drawRemote: size of this drone relative to the usual (the menu showroom's setting)
static float lensSkip=.5f; // drawRemote: nearer to the eye than this (m) it is not drawn (the menu focus goes closer)
static float actPan=0,actTilt=0;static bool actOn=false;   // the Action camera part on its own gimbal (alpha.4): pan / tilt relative to the body (deg), gimbal on
static void mat(float r,float g,float b,float spec,float shininess){base[0]=r;base[1]=g;base[2]=b;specK=spec;shin=shininess;}
// The extent of the drone as it is drawn (menufocus.h, the camera frames it): while boundsOn, every vertex counts - propellers, antennas and feet too, the LED
// glow not. Kept in body axes (the pose at the start of the drawing), as the reach along up and in 16 directions around it; the newest half to one second.
static bool boundsWanted=false,boundsOn=false;
static float inView[4];static bool inViewOk=false;static float boundsVP[16];   // where all of it was on the screen in the last picture: left right bottom top, -1..1 is the picture (for the log)
struct Reach{float hi[8],lo[8],top,low;bool any;void clear(){for(int i=0;i<8;i++){hi[i]=-1e9f;lo[i]=1e9f;}top=-1e9f;low=1e9f;any=false;}};
static Reach reach[2];static float bO[3],bU[3][3];static ULONGLONG reachAt=0;
static void boundsPoint(const float* w){
    float d[3];for(int k=0;k<3;k++)d[k]=(w[0]-bO[0])*bU[k][0]+(w[1]-bO[1])*bU[k][1]+(w[2]-bO[2])*bU[k][2];
    static const float c[8]={1,.9238795f,.7071068f,.3826834f,0,-.3826834f,-.7071068f,-.9238795f},s[8]={0,.3826834f,.7071068f,.9238795f,1,.9238795f,.7071068f,.3826834f};
    Reach& r=reach[0];for(int i=0;i<8;i++){const float v=d[0]*c[i]+d[2]*s[i];if(v>r.hi[i])r.hi[i]=v;if(v<r.lo[i])r.lo[i]=v;}
    if(d[1]>r.top)r.top=d[1];if(d[1]<r.low)r.low=d[1];r.any=true;
    const float* M=boundsVP;const float cw=M[3]*w[0]+M[7]*w[1]+M[11]*w[2]+M[15];if(cw<1e-3f)return;
    const float x=(M[0]*w[0]+M[4]*w[1]+M[8]*w[2]+M[12])/cw,y=(M[1]*w[0]+M[5]*w[1]+M[9]*w[2]+M[13])/cw;
    inView[0]=std::min(inView[0],x);inView[1]=std::max(inView[1],x);inView[2]=std::min(inView[2],y);inView[3]=std::max(inView[3],y);inViewOk=true;}
static void boundsBegin(const float* proj,const float* view){
    for(int c=0;c<4;c++)for(int r=0;r<4;r++){float v=0;for(int k=0;k<4;k++)v+=proj[k*4+r]*view[c*4+k];boundsVP[c*4+r]=v;}
    inView[0]=inView[2]=1e9f;inView[1]=inView[3]=-1e9f;inViewOk=false;
    const ULONGLONG n=GetTickCount64();if(n-reachAt>1500){reach[0].clear();reach[1].clear();reachAt=n;}else if(n-reachAt>500){reach[1]=reach[0];reach[0].clear();reachAt=n;}
    memcpy(bO,O,sizeof bO);memcpy(bU,U,sizeof bU);boundsOn=true;}
// Its middle (world, in the pose it was drawn in last), the radius around the up axis and half the height (metres). False: not drawn yet.
static bool bounds(float* mid,float& radius,float& half){
    Reach a=reach[0];if(!a.any)a=reach[1];else if(reach[1].any){for(int i=0;i<8;i++){a.hi[i]=std::max(a.hi[i],reach[1].hi[i]);a.lo[i]=std::min(a.lo[i],reach[1].lo[i]);}a.top=std::max(a.top,reach[1].top);a.low=std::min(a.low,reach[1].low);}
    if(!a.any)return false;
    const float x=(a.hi[0]+a.lo[0])*.5f,z=(a.hi[4]+a.lo[4])*.5f,y=(a.top+a.low)*.5f;half=(a.top-a.low)*.5f;radius=0;
    for(int i=0;i<8;i++){const float t=i*.3926991f,m=x*cosf(t)+z*sinf(t);radius=std::max({radius,a.hi[i]-m,m-a.lo[i]});}
    for(int i=0;i<3;i++)mid[i]=bO[i]+bU[0][i]*x+bU[1][i]*y+bU[2][i]*z;
    return std::isfinite(radius+half)&&radius>.005f&&radius<5.f&&half<5.f;}
static void vtx(float x,float y,float z){
    if(boundsOn){const float w[3]={O[0]+(U[0][0]*x+U[1][0]*y+U[2][0]*z)*S,O[1]+(U[0][1]*x+U[1][1]*y+U[2][1]*z)*S,O[2]+(U[0][2]*x+U[1][2]*y+U[2][2]*z)*S};boundsPoint(w);glVertex3f(w[0],w[1],w[2]);return;}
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
    for(int i=0;i<3;i++)nativeEyeWorld[i]=drone::camEye[i];
    const float* d=drone::drawn;   // eye xyz, heading, bank, nose-down tilt - of the image on screen
    float s=sinf(d[3]),c=cosf(d[3]),a=d[5],b=d[4]*1.6f;
    float f0[3]={s,0,c},r0[3]={c,0,-s};
    float fw[3],up[3];
    for(int i=0;i<3;i++){float u0=i==1?1.f:0.f;fw[i]=f0[i]*cosf(a)-u0*sinf(a);up[i]=u0*cosf(a)+f0[i]*sinf(a);}
    for(int i=0;i<3;i++){U[0][i]=r0[i]*cosf(b)+up[i]*sinf(b);U[1][i]=up[i]*cosf(b)-r0[i]*sinf(b);U[2][i]=fw[i];O[i]=d[i];}
    if(drone::drawnAcro)for(int a=0;a<3;a++)for(int i=0;i<3;i++)U[a][i]=drone::drawnBody[a*3+i];   // acro: the real attitude
    camPan=drone::drawnCam[0];camTilt=drone::drawnCam[1];actOn=drone::drawnActOn;actPan=drone::drawnAct[0];actTilt=drone::drawnAct[1];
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
    float h=drone::camYaw(),c=cosf(h),s=sinf(h),ax[2]={c,-s},az[2]={s,c};   // arms along and across the view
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
static bool builtinOnly=false;   // drawRemote: another player without a Studio drone shows the built-in quad
#include "parametric_draw.h"
// A drone from MXB FPV Studio (rtmodel.h): the parts list, then the spinning props.
static void rtDraw(const rtmodel::Model& m){
    if(m.param){parametric::Vec eye;double e[3];for(int k=0;k<3;k++)e[k]=((nativeEyeWorld[0]-O[0])*U[k][0]+(nativeEyeWorld[1]-O[1])*U[k][1]+(nativeEyeWorld[2]-O[2])*U[k][2])*1000.;eye={e[0],e[1],e[2]};parametricDraw(*m.param,eye);return;}
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);
    alpha=1;const float mm=.001f;
    for(auto& p:m.parts){
        if(p.tip)continue;   // (with the propeller below)
        float keepU[3][3],keepO[3];
        if(p.tilt){   // tilt about the x axis through (0,y,z): camera / antenna mounts
            memcpy(keepU,U,sizeof U);memcpy(keepO,O,sizeof O);
            const float live=p.pk==1?camTilt:p.pk==2?(actOn?actTilt:tune::g("atilt")):0.f;
            const float t=(p.deg+live)*.017453293f,ct=cosf(t),st=sinf(t);
            const float pa=p.pk==2?(actOn?actPan:0.f):(p.pan?camPan:0.f);   // (the Action camera pans only on its own gimbal)
            const float pn=pa*.017453293f,cpn=cosf(pn),spn=sinf(pn);
            for(int i=0;i<3;i++){O[i]=keepO[i]+(keepU[1][i]*p.ty+keepU[2][i]*p.tz)*mm*S;
                float r=keepU[0][i]*cpn-keepU[2][i]*spn,f=keepU[2][i]*cpn+keepU[0][i]*spn;
                U[0][i]=r;U[1][i]=keepU[1][i]*ct-f*st;U[2][i]=f*ct+keepU[1][i]*st;}}
        mat(p.col[0],p.col[1],p.col[2],p.spec,p.shin);
        const float* a=p.a;
        if(p.kind=='b')box(a[0]*mm,a[1]*mm,a[2]*mm,a[3]*mm,a[4]*mm,a[5]*mm);
        else if(p.kind=='c')cyl(a[0]*mm,a[1]*mm,a[2]*mm,a[3]*mm,a[4]*mm,a[5]*mm,p.n);
        else arm(a[0]*mm,a[1]*mm,a[2]*mm,a[3]*mm,a[4]*mm,a[5]*mm,a[6]*mm,a[7]*mm);
        if(p.lit)lamp(a[0]*mm,a[1]*mm,a[2]*mm,std::min(.005f,std::max({a[3],a[4],a[5]})*mm),p.col[0],p.col[1],p.col[2]);
        if(p.tilt){memcpy(U,keepU,sizeof U);memcpy(O,keepO,sizeof O);}
    }
    // Spinning props: faint smoked disc, three blurred blades; solid blades as they slow down.
    glEnable(GL_BLEND);glDepthMask(GL_FALSE);
    static float spin,rpm=.9f;rpm+=((acro::active&&!acro::armed?0.f:.9f)-rpm)*.025f;spin+=rpm;
    const float R=m.R*mm,py=m.py*mm;float blur=std::clamp(rpm/.5f,0.f,1.f);const float* pc=m.pc;
    for(size_t i=0;i<m.hubs.size();i++){float x=m.hubs[i].x*mm,z=m.hubs[i].z*mm,dir=m.hubs[i].dir;
        const float* tc=m.hubs[i].tip;const float t0=(m.hubs[i].tipAt-m.R*.0275f)*mm,t1=(m.hubs[i].tipAt+m.R*.0275f)*mm;const bool tips=m.hubs[i].tipAt>0;
        auto band=[&](float a,float b,float y){const float r[4]={t0,t1,t1,t0},w[4]={a,a,b,b};for(int j:{0,1,2,0,2,3})vtx(x+r[j]*cosf(w[j]),y,z+r[j]*sinf(w[j]));};
        if(blur<.999f){float t=i*.7f+spin*dir;
            glBegin(GL_TRIANGLES);
            for(int k=0;k<3;k++){float u=t+k*2.0944f;glColor4f(pc[0],pc[1],pc[2],(1-blur)*.95f);vtx(x,py+.0005f,z);
                vtx(x+R*cosf(u-.07f),py+.0005f,z+R*sinf(u-.07f));vtx(x+R*cosf(u+.09f),py+.0005f,z+R*sinf(u+.09f));
                if(tips){glColor4f(tc[0],tc[1],tc[2],(1-blur)*.95f);band(u-.07f,u+.09f,py+.0008f);}}
            glEnd();
            if(blur<.01f)continue;}
        if(tips){glBegin(GL_TRIANGLES);glColor4f(tc[0],tc[1],tc[2],TIP_RING*blur);for(int k=0;k<48;k++)band(k*6.2831853f/48,(k+1)*6.2831853f/48,py+.0008f);glEnd();}   // the band the coloured tips sweep
        glBegin(GL_TRIANGLE_FAN);glColor4f(pc[0],pc[1],pc[2],.03f*blur);vtx(x,py,z);
        for(int k=0;k<=24;k++){float t=k*6.2831853f/24;glColor4f(pc[0]*1.1f,pc[1]*1.1f,pc[2]*1.1f,.16f*blur);vtx(x+R*cosf(t),py,z+R*sinf(t));}glEnd();
        float t=spin*dir+i;
        glBegin(GL_TRIANGLES);
        for(int k=0;k<3;k++){float u=t+k*2.0944f;glColor4f(pc[0],pc[1],pc[2],.30f*blur);vtx(x,py+.0003f,z);
            glColor4f(pc[0],pc[1],pc[2],.12f*blur);vtx(x+R*cosf(u-.2f),py+.0003f,z+R*sinf(u-.2f));vtx(x+R*cosf(u+.2f),py+.0003f,z+R*sinf(u+.2f));}
        glEnd();}
    lamps();
    if(bandDepth&&blur>.3f){depthOnly(true);
        for(auto& h:m.hubs)if(h.tipAt>0){const float t0=(h.tipAt-m.R*.0275f)*mm,t1=(h.tipAt+m.R*.0275f)*mm;glBegin(GL_TRIANGLES);
            for(int k=0;k<48;k++){const float a=k*6.2831853f/48,b=(k+1)*6.2831853f/48,r[4]={t0,t1,t1,t0},w[4]={a,a,b,b};for(int j:{0,1,2,0,2,3})vtx(h.x*mm+r[j]*cosf(w[j]),py+.0008f,h.z*mm+r[j]*sinf(w[j]));}
            glEnd();}
        depthOnly(false);}
    glDepthMask(GL_TRUE);glDisable(GL_DEPTH_TEST);
}
// The quad itself (O, U, S, light set by the caller).
static void parts(){
    if(rtmodel::active&&!builtinOnly){rtDraw(rtmodel::cur);return;}   // a Studio drone replaces the built-in quad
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
    const float AX=.082f,AZ=.074f;                         // motor positions (slightly wide X)
    // Arms: thin, tapered carbon.
    carbon();
    for(int i=0;i<4;i++){float x=i&1?AX:-AX,z=i&2?AZ:-AZ;arm(x*.12f,z*.25f,x,z,.0085f,.0055f,-.002f,.005f);}
    // Body: two slim carbon plates on standoffs, the stack in between.
    box(0,.0005f,0,.017f,.0012f,.066f);                    // bottom plate
    box(0,.0235f,-.002f,.015f,.0010f,.060f);               // top plate
    anod();
    for(int i=0;i<6;i++){float x=i&1?.0135f:-.0135f,z=(i/2-1)*.050f-.002f;cyl(x,.0017f,z,.0022f,.0022f,.0208f,8);}
    plastic();
    box(0,.010f,-.004f,.011f,.007f,.020f);                 // flight controller stack
    box(0,.009f,-.040f,.009f,.005f,.010f);                 // video transmitter
    rubber();
    box(0,-.012f,-.004f,.015f,.009f,.036f);                // battery slung underneath
    tpu();box(0,-.012f,-.004f,.0155f,.0095f,.004f);   // strap
    // FPV camera between the plates at the nose, tilted up by the camera uptilt.
    {float keepU[3][3],keepO[3];memcpy(keepU,U,sizeof U);memcpy(keepO,O,sizeof O);
     const float t=camTilt*.0174533f,ct=cosf(t),st=sinf(t);
     const float pn=camPan*.0174533f,cpn=cosf(pn),spn=sinf(pn);
     for(int i=0;i<3;i++){O[i]=keepO[i]+(keepU[1][i]*.012f+keepU[2][i]*.060f)*S;
        float r=keepU[0][i]*cpn-keepU[2][i]*spn,f=keepU[2][i]*cpn+keepU[0][i]*spn;   // panned about the up axis, then tilted
        U[0][i]=r;U[1][i]=keepU[1][i]*ct-f*st;U[2][i]=f*ct+keepU[1][i]*st;}
     tpu();box(-.0105f,0,0,.0012f,.008f,.006f);box(.0105f,0,0,.0012f,.008f,.006f);   // side mounts
     plastic();box(0,0,0,.0095f,.0095f,.007f);
     metal();barrel(0,0,.006f,.006f,.006f);
     mat(.04f,.10f,.22f,1.2f,140);barrel(0,0,.0122f,.0045f,.0006f);
     memcpy(U,keepU,sizeof U);memcpy(O,keepO,sizeof O);}
    // Action camera on a tilted mount (25 deg up) on top.
    if(tune::dCam>0){bool naked=tune::dCam==2;float sc=naked?.7f:1.f;
     float keepU[3][3],keepO[3];memcpy(keepU,U,sizeof U);memcpy(keepO,O,sizeof O);
     const float t=(actOn?actTilt:tune::g("atilt"))*.0174533f,ct=cosf(t),st=sinf(t);   // action cam: locked to the body, tilt only (own gimbal: panned about the up axis, then tilted)
     const float pn=(actOn?actPan:0.f)*.0174533f,cpn=cosf(pn),spn=sinf(pn);
     for(int i=0;i<3;i++){O[i]=keepO[i]+(keepU[1][i]*.026f+keepU[2][i]*.040f)*S;
        float r=keepU[0][i]*cpn-keepU[2][i]*spn,f=keepU[2][i]*cpn+keepU[0][i]*spn;
        U[0][i]=r;U[1][i]=keepU[1][i]*ct-f*st;U[2][i]=f*ct+keepU[1][i]*st;}
     tpu();box(0,.003f,0,.013f,.003f,.012f);               // mount
     if(naked){plastic();box(0,.003f+.0155f*sc,0,.021f*sc,.0155f*sc,.0105f*sc);mat(.08f,.3f,.1f,.3f,30);box(0,.003f+.0155f*sc,-.0105f*sc,.02f*sc,.014f*sc,.0006f);}   // bare board
     else{plastic();box(0,.022f,0,.021f,.0155f,.0105f);}  // camera body
     metal();barrel(-.008f*sc,.003f+.022f*sc,.0105f*sc,.0085f*sc,.004f);     // lens ring
     mat(.03f,.07f,.16f,1.4f,160);barrel(-.008f*sc,.003f+.022f*sc,.0105f*sc+.0041f,.0068f*sc,.0006f);   // glass
     if(!naked){mat(1,.05f,.04f,0,1);box(.014f,.033f,.0108f,.0015f,.0015f,.0004f);lamp(.014f,.033f,.0108f,.0022f,1,.10f,.08f);}       // record light
     memcpy(U,keepU,sizeof U);memcpy(O,keepO,sizeof O);}
    // Motors: dark base, metal bell with a red ring, prop nut.
    for(int i=0;i<4;i++){float x=i&1?AX:-AX,z=i&2?AZ:-AZ;
        plastic();cyl(x,.003f,z,.0125f,.0125f,.005f);
        metal();cyl(x,.008f,z,.0128f,.0118f,.010f);
        anod();cyl(x,.018f,z,.0118f,.0060f,.002f);
        metal();cyl(x,.020f,z,.0032f,.0026f,.006f,8);}
    // Tail: antennas (none / one / V pair / long whips), tally light.
    if(tune::dAnt>0){float len=tune::dAnt==3?2.f:1.f;
     auto stalk=[&](float sx){float tx=sx*.014f*(tune::dAnt==1?0:1),ty=.024f+.038f*len,tz=-.058f-.024f*len;
        rubber();arm(sx*.004f,-.058f,sx*.004f+tx,tz,.0012f,.0012f,.024f,.0016f);   // flat stalk seen from above
        glBegin(GL_LINES);nrm(0,1,0);vtx(sx*.004f,.024f,-.058f);vtx(tx,ty,tz);glEnd();
        tpu();cyl(tx,ty-.002f,tz,.0028f,.0028f,.010f,8);};
     if(tune::dAnt==1)stalk(0);else{stalk(-1);stalk(1);}}
    glColor4f(1,.08f,.05f,1);
    glBegin(GL_QUADS);vtx(-.008f,.006f,-.0665f);vtx(.008f,.006f,-.0665f);vtx(.008f,.011f,-.0665f);vtx(-.008f,.011f,-.0665f);glEnd();
    lamp(0,.0085f,-.0665f,.005f,1,.10f,.07f);
    // Spinning props: a faint smoked disc with three blurred blades.
    glEnable(GL_BLEND);glDepthMask(GL_FALSE);
    // Motors off (acro disarmed): the props run down in ~1.5 s and stand still as
    // three solid blades; the blur disc fades with the speed.
    static float spin,rpm=.9f;rpm+=((acro::active&&!acro::armed?0.f:.9f)-rpm)*.025f;spin+=rpm;
    const float R=.063f,py=.0245f;float blur=std::clamp(rpm/.5f,0.f,1.f);
    for(int i=0;i<4;i++){float x=i&1?AX:-AX,z=i&2?AZ:-AZ;
        if(blur<.999f){float t=i*.7f+spin*(i==0||i==3?1.f:-1.f);   // blades, solid as they slow down
            glBegin(GL_TRIANGLES);
            for(int k=0;k<3;k++){float u=t+k*2.0944f;float a=(1-blur)*.95f;
                {auto pc=pal(tune::dProps);glColor4f(pc[0],pc[1],pc[2],a);}vtx(x,py+.0005f,z);
                vtx(x+R*cosf(u-.07f),py+.0005f,z+R*sinf(u-.07f));vtx(x+R*cosf(u+.09f),py+.0005f,z+R*sinf(u+.09f));}
            glEnd();
            if(blur<.01f)continue;}
        auto pc=pal(tune::dProps);
        glBegin(GL_TRIANGLE_FAN);glColor4f(pc[0],pc[1],pc[2],.03f*blur);vtx(x,py,z);
        for(int k=0;k<=24;k++){float t=k*6.2831853f/24;glColor4f(pc[0]*1.1f,pc[1]*1.1f,pc[2]*1.1f,.16f*blur);vtx(x+R*cosf(t),py,z+R*sinf(t));}glEnd();
        float t=spin*(i==0||i==3?1.f:-1.f)+i;
        glBegin(GL_TRIANGLES);
        for(int k=0;k<3;k++){float u=t+k*2.0944f;glColor4f(pc[0],pc[1],pc[2],.30f*blur);vtx(x,py+.0003f,z);
            glColor4f(pc[0],pc[1],pc[2],.12f*blur);vtx(x+R*cosf(u-.2f),py+.0003f,z+R*sinf(u-.2f));vtx(x+R*cosf(u+.2f),py+.0003f,z+R*sinf(u+.2f));}
        glEnd();}
    lamps();
    glDepthMask(GL_TRUE);glDisable(GL_DEPTH_TEST);
}
// Live preview for the F8 design page: the quad turning slowly in a box (screen px,
// top-left origin), lit from the upper left, seen a little from above.
static void preview(int x,int y,int w,int h,int Hh){
    for(int i=0;i<3;i++)nativeEyeWorld[i]=0;
    glEnable(GL_SCISSOR_TEST);glViewport(x,Hh-y-h,w,h);glScissor(x,Hh-y-h,w,h);
    glDepthMask(GL_TRUE);glClear(GL_DEPTH_BUFFER_BIT);
    float a=.05f*tanf(.2618f),asp=float(w)/h;
    glMatrixMode(GL_PROJECTION);glLoadIdentity();double farPlane=rtmodel::active&&rtmodel::cur.param?std::max(5.,rtmodel::cur.param->radius*.01):5.;glFrustum(-a*asp,a*asp,-a,a,.05,farPlane);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    float t=float(GetTickCount64()%12000)/12000*6.2831853f,p=.5f,cp=cosf(p),sp=sinf(p);
    float B[3][3]={{cosf(t),0,-sinf(t)},{0,1,0},{sinf(t),0,cosf(t)}};
    for(int k=0;k<3;k++){U[k][0]=B[k][0];U[k][1]=B[k][1]*cp-B[k][2]*sp;U[k][2]=B[k][1]*sp+B[k][2]*cp;}
    O[0]=0;O[1]=-.005f;O[2]=-.62f;S=1.2f;
    if(rtmodel::active&&rtmodel::cur.param){const auto&m=*rtmodel::cur.param;float distance=std::max(.2f,float(m.radius)*.001f*4.f/std::min(asp,1.f));O[2]=-distance;for(int axis=0;axis<3;axis++)O[axis]-=float(U[0][axis]*m.center.x+U[1][axis]*m.center.y+U[2][axis]*m.center.z)*.001f;}
    actOn=false;camPan=0;camTilt=rtmodel::active&&rtmodel::cur.param?0:tune::g("uptilt");   // native preview matches authored Studio pose
    float L[3]={-.4f,.8f,.45f},l=sqrtf(L[0]*L[0]+L[1]*L[1]+L[2]*L[2]);for(int i=0;i<3;i++)Ld[i]=L[i]/l;
    Vd[0]=0;Vd[1]=0;Vd[2]=1;float hh[3]={Ld[0],Ld[1],Ld[2]+1};l=sqrtf(hh[0]*hh[0]+hh[1]*hh[1]+hh[2]*hh[2]);for(int i=0;i<3;i++)Hd[i]=hh[i]/l;
    parts();
    glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glEnable(GL_BLEND);
}
// Another player's drone (online.h): pose d = xyz, heading, bank, nose-down tilt like drone::drawn; m = their
// Studio drone or nullptr (built-in quad). view / eye: the camera of the image on screen (the own drone's, or the
// game's own camera while riding or spectating).
static void drawRemote(const float* d,const rtmodel::Model* m,const float* view,const float* eye,const float* cam=nullptr){
    for(int i=0;i<3;i++)nativeEyeWorld[i]=eye[i];
    auto& f=*H->frame3d;if(!f.haveProj)return;
    actOn=false;camPan=cam?cam[0]:0.f;camTilt=cam?cam[1]:tune::g("uptilt");   // cam: pan / tilt from the relay (O14), when the sender has it
    {float dx=d[0]-eye[0],dy=d[1]-eye[1],dz=d[2]-eye[2];if(dx*dx+dy*dy+dz*dz<lensSkip*lensSkip)return;}   // right in the lens: skip
    float s=sinf(d[3]),c=cosf(d[3]),a=d[5],b=d[4]*1.6f;
    float f0[3]={s,0,c},r0[3]={c,0,-s};
    float fw[3],up[3];
    for(int i=0;i<3;i++){float u0=i==1?1.f:0.f;fw[i]=f0[i]*cosf(a)-u0*sinf(a);up[i]=u0*cosf(a)+f0[i]*sinf(a);}
    for(int i=0;i<3;i++){U[0][i]=r0[i]*cosf(b)+up[i]*sinf(b);U[1][i]=up[i]*cosf(b)-r0[i]*sinf(b);U[2][i]=fw[i];O[i]=d[i];}
    S=1.2f*sizeMul;
    {float L[3]={.35f,.85f,.4f};if(shadow::sunOk)for(int i=0;i<3;i++)L[i]=shadow::sunW[i];
     if(L[1]<.15f)L[1]=.15f;
     float l=sqrtf(L[0]*L[0]+L[1]*L[1]+L[2]*L[2]);for(int i=0;i<3;i++)Ld[i]=L[i]/l;
     float v[3];for(int i=0;i<3;i++)v[i]=eye[i]-d[i];
     l=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);if(l<1e-4f){v[1]=1;l=1;}for(int i=0;i<3;i++)Vd[i]=v[i]/l;
     float h[3];for(int i=0;i<3;i++)h[i]=Ld[i]+Vd[i];
     l=sqrtf(h[0]*h[0]+h[1]*h[1]+h[2]*h[2]);if(l<1e-4f){h[1]=1;l=1;}for(int i=0;i<3;i++)Hd[i]=h[i]/l;}
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(f.proj);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(view);
    if(boundsWanted)boundsBegin(f.proj,view);
    if(m)rtDraw(*m);else{builtinOnly=true;parts();builtinOnly=false;}
    boundsOn=false;
}
}