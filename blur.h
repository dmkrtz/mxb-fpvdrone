#pragma once
// Camera motion blur (shutter): the finished 3D picture is copied to a texture and drawn back through a fragment shader that smears it along the
// motion of the camera in the last frame, times the shutter fraction (shutter angle / 360). Symmetric around the frame, so the sign of a motion never matters.
//  - rotation (roll / pan / tilt): the direction of each pixel is turned a little and projected again (exact in the picture, no depth needed)
//  - translation: needs depth; here a guess per pixel (docs/MOTION-BLUR.md): a ray that points down hits the ground (camera height / sine of the angle),
//    every other ray a fixed distance. Streaks on the ground, little on the sky.
// Drawn from overlay() before the drone model and the OSD, so those stay sharp. Off by default (mb_on). Costs one texture copy and one full-screen pass.
#include <cmath>
#include <algorithm>
namespace blur {
typedef GLuint(APIENTRY*CreateShader)(GLenum);typedef void(APIENTRY*ShaderSource)(GLuint,GLsizei,const char* const*,const GLint*);
typedef void(APIENTRY*CompileShader)(GLuint);typedef void(APIENTRY*GetShaderiv)(GLuint,GLenum,GLint*);typedef void(APIENTRY*GetShaderInfoLog)(GLuint,GLsizei,GLsizei*,char*);
typedef GLuint(APIENTRY*CreateProgram)();typedef void(APIENTRY*AttachShader)(GLuint,GLuint);typedef void(APIENTRY*LinkProgram)(GLuint);
typedef void(APIENTRY*GetProgramiv)(GLuint,GLenum,GLint*);typedef GLint(APIENTRY*GetUniformLocation)(GLuint,const char*);
typedef void(APIENTRY*Uniform1f)(GLint,GLfloat);typedef void(APIENTRY*Uniform1i)(GLint,GLint);typedef void(APIENTRY*Uniform2f)(GLint,GLfloat,GLfloat);typedef void(APIENTRY*Uniform3f)(GLint,GLfloat,GLfloat,GLfloat);
static CreateShader createShader;static ShaderSource shaderSource;static CompileShader compileShader;static GetShaderiv getShaderiv;static GetShaderInfoLog getLog;
static CreateProgram createProgram;static AttachShader attachShader;static LinkProgram linkProgram;static GetProgramiv getProgramiv;static GetUniformLocation getLoc;
static Uniform1f u1f;static Uniform1i u1i;static Uniform2f u2f;static Uniform3f u3f;
static GLuint prog,tex;static int texW,texH;static bool failed;static unsigned gen=~0u;
static GLint lTex,lPr,lTh,lTr,lUp,lH,lSub;
static float prevView[16];static bool havePrev;
static double lastT;
static const char* VS="void main(){gl_Position=gl_Vertex;gl_TexCoord[0]=gl_MultiTexCoord0;}";
static const char* FS=
"uniform sampler2D tex;uniform vec2 pr;uniform vec3 th;uniform vec3 tr;uniform vec3 up;uniform float h;uniform vec3 sub;\n"
"void main(){\n"
" vec2 uv=gl_TexCoord[0].xy;vec2 nd=uv*2.0-1.0;\n"
" vec3 p=vec3(nd.x/pr.x,nd.y/pr.y,-1.0);\n"
" float c=-dot(normalize(p),up);\n"
" float d=25.0;if(c>0.03)d=min(h/c,25.0);d=max(d,1.0);\n"
" vec3 dp=cross(th,p)-tr/d;\n"
" if(sub.z>0.0){float m=length(p.xy-sub.xy)*sub.z;dp*=smoothstep(2.5,6.0,m);}\n"
" vec3 sum=vec3(0.0);\n"
" for(int i=0;i<16;i++){\n"
"  float s=(float(i)+0.5)/16.0-0.5;\n"
"  vec3 q=p+s*dp;float z=max(-q.z,0.1);\n"
"  vec2 dn=vec2(q.x*pr.x,q.y*pr.y)/z-nd;float l=length(dn);if(l>0.4)dn*=0.4/l;\n"
"  sum+=texture2D(tex,clamp(uv+dn*0.5,vec2(0.002),vec2(0.998))).rgb;}\n"
" gl_FragColor=vec4(sum/16.0,1.0);}\n";
static bool build(){
    createShader=(CreateShader)wglGetProcAddress("glCreateShader");shaderSource=(ShaderSource)wglGetProcAddress("glShaderSource");compileShader=(CompileShader)wglGetProcAddress("glCompileShader");
    getShaderiv=(GetShaderiv)wglGetProcAddress("glGetShaderiv");getLog=(GetShaderInfoLog)wglGetProcAddress("glGetShaderInfoLog");createProgram=(CreateProgram)wglGetProcAddress("glCreateProgram");
    attachShader=(AttachShader)wglGetProcAddress("glAttachShader");linkProgram=(LinkProgram)wglGetProcAddress("glLinkProgram");getProgramiv=(GetProgramiv)wglGetProcAddress("glGetProgramiv");
    getLoc=(GetUniformLocation)wglGetProcAddress("glGetUniformLocation");u1f=(Uniform1f)wglGetProcAddress("glUniform1f");u1i=(Uniform1i)wglGetProcAddress("glUniform1i");
    u2f=(Uniform2f)wglGetProcAddress("glUniform2f");u3f=(Uniform3f)wglGetProcAddress("glUniform3f");
    if(!createShader||!shaderSource||!compileShader||!getShaderiv||!createProgram||!attachShader||!linkProgram||!getProgramiv||!getLoc||!u1f||!u1i||!u2f||!u3f)return false;
    GLuint v=createShader(0x8B31),f=createShader(0x8B30);GLint ok=0;
    shaderSource(v,1,&VS,nullptr);compileShader(v);getShaderiv(v,0x8B81,&ok);if(!ok){fx::note("blur: vertex shader failed\n");return false;}
    shaderSource(f,1,&FS,nullptr);compileShader(f);getShaderiv(f,0x8B81,&ok);
    if(!ok){char b[512]="";if(getLog)getLog(f,512,nullptr,b);fx::note("blur: fragment shader failed: %s\n",b);return false;}
    prog=createProgram();attachShader(prog,v);attachShader(prog,f);linkProgram(prog);getProgramiv(prog,0x8B82,&ok);if(!ok){fx::note("blur: link failed\n");return false;}
    lTex=getLoc(prog,"tex");lPr=getLoc(prog,"pr");lTh=getLoc(prog,"th");lTr=getLoc(prog,"tr");lUp=getLoc(prog,"up");lH=getLoc(prog,"h");lSub=getLoc(prog,"sub");
    fx::note("blur: shader ready\n");return true;
}
// Call from overlay(), after the GL state is saved and set up (texture unit 0 active, no depth test, no blend change needed). w,h: client size.
static void draw(int w,int h){
    if(failed||tune::g("mb_on")<.5f)return;
    {unsigned g=glctx::gen;if(g!=gen){gen=g;prog=0;tex=0;texW=texH=0;havePrev=false;}}
    // motion of the picture on screen: its view (drone::drawnView) against the one of the frame before
    const float* V=drone::drawnView;float cur[16];memcpy(cur,V,sizeof cur);
    LARGE_INTEGER q,fq;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&fq);double now=double(q.QuadPart)/fq.QuadPart;
    double dtf=now-lastT;bool ok=havePrev&&dtf<.1&&dtf>0;lastT=now;
    float pv[16];memcpy(pv,prevView,sizeof pv);memcpy(prevView,cur,sizeof cur);havePrev=true;
    if(!ok||!H->frame3d->haveProj)return;
    auto R=[](const float* m,int r,int c){return m[c*4+r];};
    float Rr[3][3];   // rotation of the current view against the previous one: Rc * Rp^T
    for(int r=0;r<3;r++)for(int c=0;c<3;c++){float s=0;for(int k=0;k<3;k++)s+=R(cur,r,k)*R(pv,c,k);Rr[r][c]=s;}
    float f=std::clamp(tune::g("mb_shutter"),0.f,720.f)/360.f*std::clamp(tune::g("mb_strength"),0.f,5.f);
    float th[3]={(Rr[2][1]-Rr[1][2])*.5f*f,(Rr[0][2]-Rr[2][0])*.5f*f,(Rr[1][0]-Rr[0][1])*.5f*f};
    float Cc[3],Cp[3];   // camera positions in the world: -R^T t
    for(int k=0;k<3;k++){Cc[k]=-(cur[k*4]*cur[12]+cur[k*4+1]*cur[13]+cur[k*4+2]*cur[14]);Cp[k]=-(pv[k*4]*pv[12]+pv[k*4+1]*pv[13]+pv[k*4+2]*pv[14]);}
    float dC[3]={Cc[0]-Cp[0],Cc[1]-Cp[1],Cc[2]-Cp[2]},tr[3];
    for(int r=0;r<3;r++)tr[r]=(R(cur,r,0)*dC[0]+R(cur,r,1)*dC[1]+R(cur,r,2)*dC[2])*f;
    for(int i=0;i<3;i++)if(!std::isfinite(th[i])||!std::isfinite(tr[i]))return;
    // Smoothing: the motion of one frame is noisy (frame times and camera steps vary), which made the picture flicker. Per-second rates are
    // smoothed over about 50 ms and turned back into a per-frame amount with the smoothed frame time.
    {static float sTh[3],sTr[3],sDt;static bool had;float dt=float(dtf);
     if(!had){had=true;sDt=dt;for(int i=0;i<3;i++){sTh[i]=th[i]/dt;sTr[i]=tr[i]/dt;}}
     float a=1-expf(-dt/.05f),b=1-expf(-dt/.25f);sDt+=(dt-sDt)*b;
     for(int i=0;i<3;i++){sTh[i]+=(th[i]/dt-sTh[i])*a;sTr[i]+=(tr[i]/dt-sTr[i])*a;th[i]=sTh[i]*sDt;tr[i]=sTr[i]*sDt;}}
    const float* P=H->frame3d->proj;
    float mag=fabsf(th[0])*P[5]+fabsf(th[1])*P[0]+fabsf(th[2])+(fabsf(tr[0])+fabsf(tr[1])+fabsf(tr[2]))/25.f;
    if(mag<.002f)return;   // practically still: no copy, no pass
    if(!prog&&!build()){failed=true;return;}
    glGetError();
    if(!tex||texW!=w||texH!=h){
        if(tex)glDeleteTextures(1,&tex);
        glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
        texW=w;texH=h;
    }
    glBindTexture(GL_TEXTURE_2D,tex);glReadBuffer(GL_BACK);
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,w,h);
    if(glGetError()!=GL_NO_ERROR){fx::note("blur: copying the picture failed, motion blur switched off\n");failed=true;return;}
    // world "up" in view space = the Y column of the rotation; the camera's height above the ground
    float up[3]={cur[4],cur[5],cur[6]};float ul=sqrtf(up[0]*up[0]+up[1]*up[1]+up[2]*up[2]);if(ul>1e-3f){for(float& x:up)x/=ul;}
    float fl=ground::floorAt(drone::eye[0],drone::eye[2]);float hh=fl>-1e8f?drone::eye[1]-fl:2.f;hh=std::clamp(hh,.3f,60.f);
    // The rider the drone follows / watches / locks on stays sharp: its surroundings (2.5 m round it, fading out to 6 m: the whole rider and bike) are not smeared, everything else is.
    float sub[3]={0,0,0};
    if(chase::mode)for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==chase::id){
        auto pt=chase::point(chase::frame.riders[i]);float wp[3]={pt.x,pt.y,pt.z},v[3];
        for(int r=0;r<3;r++)v[r]=cur[0*4+r]*wp[0]+cur[1*4+r]*wp[1]+cur[2*4+r]*wp[2]+cur[12+r];
        if(v[2]<-.5f&&std::isfinite(v[0])&&std::isfinite(v[1])){sub[0]=v[0]/-v[2];sub[1]=v[1]/-v[2];sub[2]=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
        break;}
    typedef void(APIENTRY*UseProgram_)(GLuint);static UseProgram_ useP=(UseProgram_)wglGetProcAddress("glUseProgram");
    useP(prog);u1i(lTex,0);u2f(lPr,P[0],P[5]);u3f(lTh,th[0],th[1],th[2]);u3f(lTr,tr[0],tr[1],tr[2]);u3f(lUp,up[0],up[1],up[2]);u1f(lH,hh);u3f(lSub,sub[0],sub[1],sub[2]);
    glDisable(GL_BLEND);glEnable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);glEnd();
    glDisable(GL_TEXTURE_2D);useP(0);glEnable(GL_BLEND);
}
}
