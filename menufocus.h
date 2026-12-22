#pragma once
// alpha.7.2-led.19: the drone button in MXB-UI's main menu bar (plugin API 5, SetMenuButton). Pressed: the menu camera glides to the menu drone, which
// holds still (no drift), and circles it slowly; MXB-UI puts the depth of field on the drone (SetSceneFocus) like on the helmet in the bike selection.
// Pressed again, or the main menu is left: the camera glides back to where the game had it. Without MXB-UI (or an older one) there is no button and
// nothing of this runs. The camera is the loader's camera hook (the same way the drone flies): this file only builds the matrix.
namespace menufocus {
static bool active,closing;
static ULONGLONG t0,t1;                // the glide in started / the glide back started
static float eye0[3],look0[3];         // the game's menu camera when the button was pressed: where it comes from and goes back to
static float a0,r0,h0;                 // that eye around the drone: angle, distance, height
static float p[3],sz=.6f;              // the drone's place and size (showroom.h anchorPose), fixed while the focus lasts
static float yaw,lastA,lastR,lastH,lastLook[3];
static constexpr float GLIDE=1.5f,BACK=.9f,SPIN=.32f;   // seconds in / back, rad/s of the circling
static float smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
static float lerp(float a,float b,float s){return a+(b-a)*s;}
static void norm(float* v){float l=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);if(l>1e-6f)for(int i=0;i<3;i++)v[i]/=l;}
// The camera at eye looking at target, in the game's matrix layout (columns right, up, forward, eye; see drone.h).
static void aim(const float* e,const float* t){
    float f[3]={t[0]-e[0],t[1]-e[1],t[2]-e[2]};norm(f);
    float r[3]={f[2],0,-f[0]};if(fabsf(r[0])+fabsf(r[2])<1e-5f){r[0]=1;r[2]=0;}norm(r);
    float u[3]={f[1]*r[2]-f[2]*r[1],f[2]*r[0]-f[0]*r[2],f[0]*r[1]-f[1]*r[0]};
    auto& w=H->camera->world;
    for(int i=0;i<3;i++){w[i*4]=r[i];w[i*4+1]=u[i];w[i*4+2]=f[i];w[i*4+3]=e[i];}
    w[12]=w[13]=w[14]=0;w[15]=1;H->camera->override_=true;
}
static void setFocus(bool on){
    if(tune::ui&&tune::ui->version>=5)tune::ui->SetSceneFocus(tune::handle,on?1:0,p[0],p[1],p[2]);
    tune::barFocus=on;
}
static void stop(){
    if(active||closing){H->camera->override_=false;setFocus(false);}
    active=closing=false;showroom::hold=false;
}
// the drone is shown in the main menu scene: with the focus on it is drawn from the focus camera (showroom.h)
static bool on(){return active||closing;}
static void begin(){
    if(!showroom::anchorOk()||!H->camera->gameValid)return;
    const float* W=H->camera->game;
    for(float x:{W[3],W[7],W[11],W[2],W[6],W[10]})if(!std::isfinite(x))return;
    showroom::anchorPose(p,sz);
    eye0[0]=W[3];eye0[1]=W[7];eye0[2]=W[11];
    const float d=std::clamp((p[0]-eye0[0])*W[2]+(p[1]-eye0[1])*W[6]+(p[2]-eye0[2])*W[10],.5f,12.f);   // the point on the view axis at the drone's distance
    for(int i=0;i<3;i++)look0[i]=eye0[i]+W[i*4+2]*d;
    a0=atan2f(eye0[0]-p[0],eye0[2]-p[2]);r0=hypotf(eye0[0]-p[0],eye0[2]-p[2]);h0=eye0[1]-p[1];
    yaw=atan2f(eye0[0]-p[0],eye0[2]-p[2]);   // the drone faces the player's view when pressed, then holds still
    lastA=a0;lastR=r0;lastH=h0;memcpy(lastLook,look0,sizeof lastLook);
    t0=GetTickCount64();active=true;closing=false;showroom::hold=true;showroom::holdYaw=yaw;
    fx::note("menufocus: on, drone %.2f %.2f %.2f size %.0f%%, camera from %.2f %.2f %.2f\n",p[0],p[1],p[2],sz*100,eye0[0],eye0[1],eye0[2]);
}
static void end(){if(!active)return;active=false;closing=true;t1=GetTickCount64();setFocus(false);fx::note("menufocus: off\n");}
// every frame (core.cpp frameInner, before the game draws the next picture)
static void tick(){
    const int press=tune::barPress;if(press){tune::barPress=0;if(active)end();else if(!closing)begin();}
    if(!active&&!closing)return;
    // away: another screen, the drone flies, the camera hook is gone, or MXB-UI says the main menu's bar is gone (a pop-up, another menu)
    if(*H->stage!=0||drone::enabled||!H->camera->installed||tune::barMenu==0||!showroom::menuOn()){stop();return;}
    const ULONGLONG now=GetTickCount64();
    float e[3],look[3];
    if(active){
        const float tt=float(now-t0)/1000.f,s=smooth(tt/GLIDE);
        const float R=1.5f*sz,Hh=.18f*sz;   // close and slightly above: the drone fills the middle of the picture
        lastA=a0+SPIN*tt;lastR=lerp(r0,R,s);lastH=lerp(h0,Hh,s);
        e[0]=p[0]+sinf(lastA)*lastR;e[1]=p[1]+lastH;e[2]=p[2]+cosf(lastA)*lastR;
        for(int i=0;i<3;i++)look[i]=lerp(look0[i],p[i],s);
        memcpy(lastLook,look,sizeof look);
        setFocus(true);   // (every frame, cheap: MXB-UI ends it with our stop, or when this plugin is gone)
    }else{
        const float s=smooth(float(now-t1)/1000.f/BACK);
        if(s>=1.f){stop();return;}
        const float cx=p[0]+sinf(lastA)*lastR,cy=p[1]+lastH,cz=p[2]+cosf(lastA)*lastR;
        e[0]=lerp(cx,eye0[0],s);e[1]=lerp(cy,eye0[1],s);e[2]=lerp(cz,eye0[2],s);
        for(int i=0;i<3;i++)look[i]=lerp(lastLook[i],look0[i],s);
    }
    aim(e,look);
}
}
