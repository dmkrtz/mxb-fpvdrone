#pragma once
// Drone FOV through the game's own camera (loader ABI 5).
// Scaling glFrustum in the loader (fovScale) widened only the picture: the game fits
// its sun shadow maps and culls / picks LOD with its own, narrower view, so a wider
// drone FOV showed cut-off shadows and grey, unrendered ground at the edges.
// The loader copies the main-pass camera object (the one setupView derives view,
// projection and culling from) into Camera::raw. Here the field holding the field of
// view is found in it (degrees / radians / half angle / tangent, vertical or
// horizontal), confirmed with a short +10 % test (the main frustum must follow) and
// then written by the loader in every pass that carries the game's value.
// A memory-wide search (0.6.17) took 4 minutes over 10 GB and found nothing.
namespace fovmem {
// kind: 0 fovy deg, 1 fovy rad, 2 half fovy rad, 3 fovx deg, 4 fovx rad, 5 half fovx rad,
//       6 tan(fovy/2), 7 tan(fovx/2), 8 1/tan(fovy/2), 9 fovx deg of a 4:3 screen
// MX Bikes: camera+0x04 = 75 at fovy 59.84 on 16:9 = the horizontal FOV setting for 4:3 (kind 9).
static int off,kind=-1;static bool failed,logged;
static std::vector<std::pair<int,int>> cands;static int at,phase,wait;static float g0;
static float aspect=16.f/9;
static float toFy(float v,int k){
    float a;
    if(k==9)return 2*atanf(tanf(v*.0087266f)*.75f);
    switch(k){case 0:case 3:a=v*.0174533f;break;case 1:case 4:a=v;break;case 2:case 5:a=2*v;break;
        case 6:case 7:a=2*atanf(v);break;default:a=2*atanf(1/v);}
    if(k==3||k==4||k==5||k==7)a=2*atanf(tanf(a*.5f)/aspect);
    return a;
}
static float fromFy(float fy,int k){
    float t=tanf(fy*.5f);
    if(k==9)return 2*atanf(t*4/3.f)*57.29578f;
    if(k==3||k==4||k==5||k==7)t*=aspect;
    float a=2*atanf(t);
    switch(k){case 0:case 3:return a*57.29578f;case 1:case 4:return a;case 2:case 5:return a*.5f;case 6:case 7:return t;default:return 1/t;}
}
static bool ok(){return off>0&&phase==2;}
static bool usable(){return H->abi>=5&&!failed;}
// Per frame while the drone is on. g5: the game's own proj[5] (1/tan(fovy/2)).
static void search(float g5,float asp){
    if(!usable()||ok()||!(g5>.1f&&g5<20))return;
    auto& C=*H->camera;aspect=asp;
    static long seen;if(C.rawStamp==seen)return;seen=C.rawStamp;
    if(phase==0){
        float fy=2*atanf(1/g5);
        for(int i=1;i<128;i++){if(i>=24&&i<40)continue;   // 0x60..0x9F: the world matrix
            float v=C.raw[i];if(!(fabsf(v)>1e-3f&&fabsf(v)<200))continue;
            for(int k=0;k<10;k++){float w=fromFy(fy,k);if(fabsf(v-w)<=fabsf(w)*2e-4f)cands.push_back({i*4,k});}}
        if(!logged){logged=true;
            fx::note("fov: game camera fovy %.3f deg, %zu matches\n",fy*57.29578f,cands.size());
            for(int r=0;r<8;r++){char b[64];std::string t;for(int i=r*16;i<r*16+16;i++){sprintf_s(b," %g",C.raw[i]);t+=b;}
                fx::note("fov: camera+0x%03X:%s\n",r*64,t.c_str());}
            for(auto& c:cands)fx::note("fov: match camera+0x%X kind %d value %g\n",c.first,c.second,C.raw[c.first/4]);}
        if(cands.empty()){failed=true;fx::note("fov: no FOV field in the game camera - frustum scaling\n");return;}
        phase=1;at=0;wait=-1;
    }
    if(phase==1){
        if(wait<-1)return;   // settling (settle() counts up)
        if(wait==-1){   // start a test: +10 % on candidate 'at'
            if(at>=(int)cands.size()){C.fovOff=0;failed=true;fx::note("fov: no candidate moved the view - frustum scaling\n");return;}
            auto c=cands[at];float base=C.raw[c.first/4];
            C.fovBase=base;C.fovValue=fromFy(toFy(base,c.second)*1.1f,c.second);C.fovOff=c.first;
            g0=g5;wait=0;return;}
        if(++wait<4)return;
        bool moved=g5<g0*.97f;
        if(moved){off=cands[at].first;kind=cands[at].second;phase=2;
            fx::note("fov: game FOV field at camera+0x%X (kind %d), frustum %.3f -> %.3f\n",off,kind,g0,g5);return;}
        C.fovOff=0;at++;wait=-3;   // settle, then the next one
        return;
    }
}
static void settle(){if(phase==1&&wait<-1)wait++;}
// k: wanted tan scale (>1 wider), like fovScale.
static void apply(float k){
    if(!ok())return;
    // The copy may already carry our own value (setupView runs more than once on the
    // main camera per frame): never scale that again, or the FOV flips frame to frame
    // (judder, double image). Keep the game's own value.
    static float gameBase,written;
    auto& C=*H->camera;float r=C.raw[off/4];
    if(written!=0&&fabsf(r-written)<=fabsf(written)*1e-4f&&gameBase!=0)r=gameBase;else gameBase=r;
    float fy=toFy(r,kind),want=2*atanf(std::clamp(tanf(fy*.5f)*k,.02f,20.f));
    written=fromFy(want,kind);
    C.fovBase=r;C.fovValue=written;C.fovOff=off;
}
static void restore(){if(H&&H->abi>=5)H->camera->fovOff=0;}
}
