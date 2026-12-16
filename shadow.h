#pragma once
// Simple soft disc shadow of the drone on the track, used only when no ray-traced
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
static const char* why="";
static void draw(){
    {static ULONGLONG n;if(GetTickCount64()>n){n=GetTickCount64()+3000;fx::note("shadow: %s\n",why);}}
    auto& f=*H->frame3d;why=blocked?"blocked":!f.haveProj?"no projection":!drone::init?"no init":"";if(*why)return;
    const float* sun=f.sun;bool haveSun=f.haveSun;
    const float* e=drone::eye;
    float gy;if(!groundAt(e[0],e[2],gy)){why="no ground";return;}
    float h=e[1]-gy;if(h<0||h>12){why="too high";return;}
    // Follow the sun ray down to the ground (only for a sun reasonably high).
    float sx=e[0],sz=e[2];
    if(haveSun&&sun[1]>.25f){sx-=sun[0]/sun[1]*h;sz-=sun[2]/sun[1]*h;
        float g2;if(groundAt(sx,sz,g2)){gy=g2;h=e[1]-gy;if(h<0)return;}}
    {static float sg=gy;sg+=(gy-sg)*.15f;if(fabsf(gy-sg)>2)sg=gy;gy=sg;h=e[1]-gy;}   // 1 m cells: smooth the steps
    float alpha=.35f*std::clamp(1-h/10.f,0.f,1.f);if(alpha<.02f){why="faded";return;}
    why="drawn";
    // Quadcopter silhouette (X frame, body, four rotor discs) lying on the ground:
    // every vertex sits on the surface under it, so slopes don't bury it. Softer
    // and larger the higher the drone flies.
    float soft=.04f+.03f*h;
    float fy=sinf(drone::heading),fz=cosf(drone::heading);           // forward
    float base=gy;
    // Ground as one smoothed, tilted plane (1 m depth cells are too coarse to drape on).
    static float sgx,sgz;{float a,b,c,d;
        float gx=(groundAt(sx+1,sz,a)&&groundAt(sx-1,sz,b))?(a-b)*.5f:0,gz=(groundAt(sx,sz+1,c)&&groundAt(sx,sz-1,d))?(c-d)*.5f:0;
        gx=std::clamp(gx,-1.f,1.f);gz=std::clamp(gz,-1.f,1.f);sgx+=(gx-sgx)*.1f;sgz+=(gz-sgz)*.1f;}
    static int pass;   // 0: solid cores (write depth), 1: soft fringes
    auto put=[&](float lx,float lz,float a){
        float wx=sx+lx*fz+lz*fy,wz=sz-lx*fy+lz*fz;
        glColor4f(0,0,0,a);glVertex3f(wx,base+sgx*(wx-sx)+sgz*(wz-sz)+.12f,wz);};
    auto disc=[&](float cx,float cz,float r){
        if(pass==0){glBegin(GL_TRIANGLE_FAN);put(cx,cz,alpha);
        for(int i=0;i<=16;i++){float t=i*6.2831853f/16;put(cx+r*cosf(t),cz+r*sinf(t),alpha);}glEnd();return;}
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=16;i++){float t=i*6.2831853f/16,c=cosf(t),sn=sinf(t);put(cx+r*c,cz+r*sn,alpha*.55f);put(cx+(r+soft)*c,cz+(r+soft)*sn,0);}glEnd();};
    auto arm=[&](float ax,float az){                                  // thin bar from centre to (ax,az)
        float L=hypotf(ax,az),nx=-az/L*.025f,nz=ax/L*.025f,ox=-az/L*(.025f+soft),oz=ax/L*(.025f+soft);
        glBegin(GL_TRIANGLE_STRIP);
        if(pass==0){put(nx,nz,alpha);put(ax+nx,az+nz,alpha);put(-nx,-nz,alpha);put(ax-nx,az-nz,alpha);}
        else{put(ox,oz,0);put(ax+ox,az+oz,0);put(nx,nz,alpha);put(ax+nx,az+nz,alpha);glEnd();glBegin(GL_TRIANGLE_STRIP);
             put(-nx,-nz,alpha);put(ax-nx,az-nz,alpha);put(-ox,-oz,0);put(ax-ox,az-oz,0);}
        glEnd();};
    glMatrixMode(GL_PROJECTION);glLoadMatrixf(f.proj);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixf(drone::drawnView);
    // Overlaps must not darken twice: the cores write depth and later fragments at the
    // same depth fail GL_LESS (one uniform shadow).
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-4,-16);
    const float A=.17f;
    for(pass=0;pass<2;pass++){
        for(int i=0;i<4;i++){float x=(i&1?A:-A),z=(i&2?A:-A);arm(x,z);}
        disc(0,0,.07f);
        for(int i=0;i<4;i++){float x=(i&1?A:-A),z=(i&2?A:-A);disc(x,z,.11f);}
    }
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_DEPTH_TEST);
}
}
