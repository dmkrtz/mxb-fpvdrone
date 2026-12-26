#pragma once
// Soft silhouette shadow (one textured quad) of the drone on the track, used only when no ray-traced
// or shadow-replacing graphics plugin is running. Fades out with height.
namespace shadow {
static bool blocked;                              // RT / overhaul plugin active
// Ground height under (x,z): what the game drew (depth buffer), then the
// centerline, then the nearest rider.
static bool groundAt(float x,float z,float& y){
    if(zbuf::at(x,z,y))return true;
    if(chase::lineHeight(x,z,30.f,y))return true;
    float best=40*40;bool hit=false;
    for(int i=0;i<chase::frame.count;i++){
        auto& r=chase::frame.riders[i];if(!chase::valid(r))continue;
        float dx=r.x-x,dz=r.z-z,d=dx*dx+dz*dz;
        if(d<best){best=d;y=r.y;hit=true;}
    }
    return hit;
}
// The loader reads the sun from glLightfv(GL_POSITION) as M^T * p (M = modelview at
// that moment). Depending on what the game had loaded then, that is not the world
// direction: the shadow and the model's light turned with the camera (orbit view).
// Two readings: A = V * w (light given in world space under the view matrix V),
// B = V^T * w (light given in eye space). The true sun does not move when the
// camera turns: keep the one that stays still.
static float sunW[3]={.35f,.85f,.4f};static bool sunOk;
static void updateSun(){
    auto& f=*H->frame3d;if(!f.haveSun)return;
    const float* m=drone::drawnView;const float* w=f.sun;
    float A[3],B[3];
    for(int i=0;i<3;i++){A[i]=m[0*4+i]*w[0]+m[1*4+i]*w[1]+m[2*4+i]*w[2];B[i]=m[i*4+0]*w[0]+m[i*4+1]*w[1]+m[i*4+2]*w[2];}
    static float pA[3],pB[3],dA,dB;static int pick=-1;static bool have;
    if(have){float a=0,b=0;for(int i=0;i<3;i++){a+=fabsf(A[i]-pA[i]);b+=fabsf(B[i]-pB[i]);}
        dA=dA*.995f+a;dB=dB*.995f+b;
        int np=dA<dB*.5f?0:dB<dA*.5f?1:pick;
        if(np!=pick&&np>=0){pick=np;fx::note("shadow: sun is %s (drift A %.3f B %.3f), world %.2f %.2f %.2f\n",pick?"eye-space":"world-space",dA,dB,pick?B[0]:A[0],pick?B[1]:A[1],pick?B[2]:A[2]);}}
    memcpy(pA,A,12);memcpy(pB,B,12);have=true;
    const float* s=pick==0?A:pick==1?B:nullptr;
    if(s){memcpy(sunW,s,12);sunOk=true;}
}
static const char* why="";
static void draw(){
    {static ULONGLONG n;if(GetTickCount64()>n){n=GetTickCount64()+3000;fx::note("shadow: %s\n",why);}}
    auto& f=*H->frame3d;why=blocked?"blocked":!f.haveProj?"no projection":!drone::init?"no init":"";if(*why)return;
    updateSun();const float* sun=sunW;bool haveSun=sunOk;
    const float* e=drone::eye;
    float gy;if(!groundAt(e[0],e[2],gy)){why="no ground";return;}
    float h=e[1]-gy;if(h<0||h>12){why="too high";return;}
    // Follow the sun ray down to the ground (only for a sun reasonably high).
    float sx=e[0],sz=e[2];
    if(haveSun&&sun[1]>.25f){sx-=sun[0]/sun[1]*h;sz-=sun[2]/sun[1]*h;
        float g2;if(groundAt(sx,sz,g2)){gy=g2;h=e[1]-gy;if(h<0)return;}}
    {static float sg=gy;sg+=(gy-sg)*.15f;if(fabsf(gy-sg)>2)sg=gy;gy=sg;h=e[1]-gy;}   // 1 m cells: smooth the steps
    float alpha=(.35f+.25f*std::clamp(1-h/.5f,0.f,1.f))*std::clamp(1-h/10.f,0.f,1.f);   // darker in contactif(alpha<.02f){why="faded";return;}
    why="drawn";
    // Quadcopter silhouette (X frame, body, four rotor discs) lying on the ground:
    // every vertex sits on the surface under it, so slopes don't bury it. Softer
    // and larger the higher the drone flies.
    float soft=.015f+.03f*h;
    float fy=sinf(drone::body.yaw),fz=cosf(drone::body.yaw);           // forward
    float base=gy;
    // Ground as one smoothed, tilted plane (1 m depth cells are too coarse to drape on).
    static float sgx,sgz;{float a,b,c,d;
        float gx=(groundAt(sx+1,sz,a)&&groundAt(sx-1,sz,b))?(a-b)*.5f:0,gz=(groundAt(sx,sz+1,c)&&groundAt(sx,sz-1,d))?(c-d)*.5f:0;
        gx=std::clamp(gx,-1.f,1.f);gz=std::clamp(gz,-1.f,1.f);sgx+=(gx-sgx)*.1f;sgz+=(gz-sgz)*.1f;}
    // One quad with a precomputed silhouette texture (distance field of the X frame,
    // body and four rotor discs): no overlapping parts, so nothing can darken twice
    // or z-fight. Four textures with growing softness; the higher, the softer.
    // Sizes of the drawn model (model.h, scale 1.2): motors at ~0.1 m, props 0.076 m.
    // Frame, body and motors throw a full shadow, the spinning prop discs a faint one
    // (it was one dark blob 1.7x the size of the quad, very visible standing on the ground).
    const float A=.096f,E=.46f;const int N=128;
    static GLuint tex[4];static const float softs[4]={.015f,.06f,.16f,.30f};
    {static unsigned g=glctx::gen;if(g!=glctx::gen){g=glctx::gen;memset(tex,0,sizeof tex);}}
    if(!tex[0]){
        // Pixel-store state is not covered by glPushAttrib: keep the game's values
        // (it loads its own textures with them) and put them back afterwards.
        GLint ua=4,ur=0,usr=0,usp=0,pbo=0;glGetIntegerv(GL_UNPACK_ALIGNMENT,&ua);glGetIntegerv(GL_UNPACK_ROW_LENGTH,&ur);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&usr);glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&usp);glGetIntegerv(0x88EF,&pbo);   // PIXEL_UNPACK_BUFFER_BINDING
        typedef void (APIENTRY*BindBuf)(GLenum,GLuint);static BindBuf bindBuf=(BindBuf)wglGetProcAddress("glBindBuffer");
        if(pbo&&!bindBuf){why="unpack buffer bound";return;}
        if(pbo)bindBuf(0x88EC,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        std::vector<unsigned char> px(N*N*4);
        for(int k=0;k<4;k++){
            for(int j=0;j<N;j++)for(int i=0;i<N;i++){
                float x=((i+.5f)/N*2-1)*E,z=((j+.5f)/N*2-1)*E;
                float d=std::max(fabsf(x)-.024f,fabsf(z)-.06f),dp=1e9f;   // body
                for(int m=0;m<4;m++){float cx=m&1?A:-A,cz=m&2?A:-A;
                    d=std::min(d,hypotf(x-cx,z-cz)-.02f);              // motor
                    dp=std::min(dp,hypotf(x-cx,z-cz)-.076f);           // prop disc
                    float t=std::clamp((x*cx+z*cz)/(cx*cx+cz*cz),0.f,1.f);
                    d=std::min(d,hypotf(x-cx*t,z-cz*t)-.011f);}        // arm
                auto sm=[&](float dd){float a=std::clamp(.5f-dd/softs[k],0.f,1.f);return a*a*(3-2*a);};
                float al=std::max(sm(d),.3f*sm(dp));
                unsigned char* q=&px[(j*N+i)*4];q[0]=q[1]=q[2]=0;q[3]=(unsigned char)(al*255);}
            glGenTextures(1,&tex[k]);glBindTexture(GL_TEXTURE_2D,tex[k]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);   // CLAMP_TO_EDGE
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,N,N,0,GL_RGBA,GL_UNSIGNED_BYTE,px.data());}
        glPixelStorei(GL_UNPACK_ALIGNMENT,ua);glPixelStorei(GL_UNPACK_ROW_LENGTH,ur);glPixelStorei(GL_UNPACK_SKIP_ROWS,usr);glPixelStorei(GL_UNPACK_SKIP_PIXELS,usp);
        if(pbo)bindBuf(0x88EC,GLuint(pbo));
    }
    int k=0;for(int i=1;i<4;i++)if(fabsf(softs[i]-soft)<fabsf(softs[k]-soft))k=i;
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(f.proj);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(drone::drawnView);
    glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-4,-16);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,tex[k]);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    float lift=std::clamp(h-.06f,.01f,.12f);   // under the quad when it stands on the ground (it lay over the body before)
    auto put=[&](float lx,float lz){
        float wx=sx+lx*fz+lz*fy,wz=sz-lx*fy+lz*fz;
        glTexCoord2f(lx/E*.5f+.5f,lz/E*.5f+.5f);glVertex3f(wx,base+sgx*(wx-sx)+sgz*(wz-sz)+lift,wz);};
    glColor4f(1,1,1,alpha);
    glBegin(GL_TRIANGLE_STRIP);put(-E,-E);put(E,-E);put(-E,E);put(E,E);glEnd();
    glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_TEXTURE);glPopMatrix();glMatrixMode(GL_MODELVIEW);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_DEPTH_TEST);
}
}
