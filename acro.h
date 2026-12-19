#pragma once
// Acro and Angle flight: a 5-inch quad with real attitude. Mode 2 sticks: left
// stick throttle / yaw, right stick pitch / roll (throttle can also be the right
// trigger, see tune "thr_in").
// - Acro (rate mode, like Betaflight): a stick sets a rotation rate; let go and the
//   quad keeps its attitude. Flips and rolls go all the way round.
// - Angle (self-level): the stick sets the tilt (up to "maxtilt"), release = level.
// Thrust acts along the quad's own up axis only; gravity, quadratic air drag and a
// little spool-up lag do the rest. The FPV camera is tilted up by "uptilt".
// L1 / R1 tapped: previous / next flight mode; L1 + R1 together levels the quad (also
// turns it upright). (The "roll set" latch and hold-to-roll were removed in 0.9.5.)
namespace acro {
static float R[3][3];          // body axes in world space: [0] right, [1] up (thrust), [2] forward (nose)
static float rate[3];          // body rates rad/s: [0] nose down, [1] yaw right, [2] roll right
static float thrust=9.81f;     // m/s^2 along the up axis (after spool lag)
static float latch;            // L1 / R1 latched roll rate, rad/s
static float thrustG=1;        // thrust in g (for the sound)
static float throttle;         // stick throttle 0..1 (HUD / log)
static bool active,leveling;
static bool panOn;   // FPV / Action view: the camera pans left / right by "pan" about the quad's up axis
static bool forceAngle,holdAlt;   // Top Down view: Angle self-level and altitude hold (set by drone.h every frame)
static bool onGround,resting,armed=true;   // armed: motors running (off after F6 start and after a long L2 on the ground)
static float disarmT;
static float stk[4];   // pad sticks for the OSD: left x / y, right x / y (-1..1)   // touching the floor (set by drone.h after the move); lying / standing still
static float hoverThr(){return powf(1/std::max(1.1f,tune::g("twr")),2/3.f);}   // thrust ~ throttle^1.5
static inline float dot(const float* a,const float* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static inline void cross(const float* a,const float* b,float* o){o[0]=a[1]*b[2]-a[2]*b[1];o[1]=a[2]*b[0]-a[0]*b[2];o[2]=a[0]*b[1]-a[1]*b[0];}
static inline void unit(float* a){float l=sqrtf(dot(a,a));if(l>1e-6f)for(int i=0;i<3;i++)a[i]/=l;}
static void ortho(){unit(R[2]);cross(R[1],R[2],R[0]);unit(R[0]);cross(R[2],R[0],R[1]);unit(R[1]);}
static float rollAngle(){return atan2f(-R[0][1],R[1][1]);}                          // right side down = +
static float pitchAngle(){return asinf(std::clamp(-R[2][1],-1.f,1.f));}             // nose down = +
static void begin(float heading){
    float c=cosf(heading),s=sinf(heading);
    float r[3]={c,0,-s},u[3]={0,1,0},f[3]={s,0,c};
    memcpy(R[0],r,12);memcpy(R[1],u,12);memcpy(R[2],f,12);
    memset(rate,0,sizeof rate);latch=0;leveling=false;resting=false;onGround=false;thrust=9.81f;active=true;armed=true;disarmT=0;
    fx::note("acro: start (%s)\n",tune::fmodeNames[tune::fmode]);
}
static float dead=.05f;     // alpha.5f: the Acro stick dead zone (controller presets / F8 Controller); 1.3.2: 5 %. drone.h sets it once per frame
static float yawSens=1.f;   // alpha.5f: yaw sensitivity (multiplies the yaw rates; 1 = as before)
static float stick(SHORT v){float x=std::clamp(v/32767.f,-1.f,1.f);float m=std::max(0.f,(fabsf(x)-dead)/(dead==.05f?.95f:1.f-dead));return copysignf(m,x);}
// Actual Rates (Betaflight): centre rate for small sticks, max rate at full stick,
// expo bends the curve so small corrections stay fine.
static float curve(float x,float centerDeg,float maxDeg){
    float e=tune::g("expo"),a=fabsf(x),x5=x*x*x*x*x;
    float ex=a*(x5*e+x*(1-e));
    return (centerDeg*x+std::max(0.f,maxDeg-centerDeg)*ex)*.0174533f;
}
static float rollCurve(float x){return curve(x,tune::g("crate"),tune::g("rate"));}
static float yawCurve(float x){return yawSens==1.f?curve(x,tune::g("ycrate"),tune::g("yawrate")):curve(x,tune::g("ycrate")*yawSens,tune::g("yawrate")*yawSens);}
// Throttle mid / expo (Betaflight): flattens the throttle around the mid point.
static float thrCurve(float t){
    float mid=tune::g("thrmid"),ex=tune::g("threxpo"),d=t-mid,y=d>0?1-mid:mid;
    if(y<1e-3f)return t;
    return std::clamp(mid+d*(1-ex+ex*d*d/(y*y)),0.f,1.f);
}
// FPV camera: the body pitched nose-up by the uptilt.
static void camera(float* x,float* y,float* z,float tiltDeg=-1000.f){
    float u=(tiltDeg>-999.f?tiltDeg:tune::g("uptilt"))*.0174533f,cu=cosf(u),su=sinf(u);
    float p=panOn?tune::g("pan")*.0174533f:0.f,cp=cosf(p),sp=sinf(p);
    for(int i=0;i<3;i++){float r=R[0][i]*cp-R[2][i]*sp,f=R[2][i]*cp+R[0][i]*sp;   // turned right by the pan
        x[i]=r;y[i]=R[1][i]*cu-f*su;z[i]=f*cu+R[1][i]*su;}
}
// thr 0..1, yaw / pitch / roll -1..1 (pitch + = stick forward = nose down, roll + = right)
static void fly(float thr,float yaw,float pit,float rol,bool lb,bool rb,float dt,float* vel){
    throttle=thr;
    // L1 / R1
    static bool hl,hr,usedL,usedR;static float tl,tr;
    float maxR=tune::g("rate")*.0174533f;
    if(lb&&!hl){tl=0;usedL=false;}if(rb&&!hr){tr=0;usedR=false;}
    if(lb)tl+=dt;if(rb)tr+=dt;
    if(lb&&rb&&!(usedL&&usedR)){latch=0;leveling=true;usedL=usedR=true;fx::note("acro: level\n");}
    const float hold=0;
    hl=lb;hr=rb;
    float want[3];
    const int fm=forceAngle?2:tune::fmode;   // 1 Acro, 2 Angle, 3 Horizon, 4 Acro Trainer
    float rateW[3]={rollCurve(pit),yawCurve(yaw),rollCurve(rol)+latch+hold*maxR};
    if(fm==2||fm==3){   // Angle: stick = tilt, the quad levels itself
        float mt=(forceAngle?std::min(tune::g("maxtilt"),35.f):tune::g("maxtilt"))*.0174533f;
        float a0=std::clamp(8.f*(pit*mt-pitchAngle()),-maxR,maxR);
        float er=rol*mt-rollAngle();er=atan2f(sinf(er),cosf(er));
        float a2=std::clamp(8.f*er,-maxR,maxR);
        if(fm==2){want[0]=a0;want[2]=a2;}
        else{   // Horizon: self-level near the centre, rate (and flips) towards full stick
            float hz=std::clamp((std::max(fabsf(pit),fabsf(rol))-.3f)/.6f,0.f,1.f);hz=hz*hz*(3-2*hz);
            want[0]=a0*(1-hz)+rateW[0]*hz;want[2]=a2*(1-hz)+rateW[2]*hz;}
        want[1]=rateW[1];
    }else{
        memcpy(want,rateW,sizeof want);
        if(fm==4){   // Acro Trainer: rate mode, but the tilt is held inside the limit
            float lim=tune::g("trainer")*.0174533f,pa=pitchAngle(),ra=rollAngle();
            if(R[1][1]<0){want[0]=std::clamp(-6.f*pa,-4.f,4.f);want[2]=std::clamp(-6.f*ra,-4.f,4.f);}   // never upside down
            else{want[0]=std::min(want[0],8.f*(lim-pa));want[0]=std::max(want[0],8.f*(-lim-pa));
                 want[2]=std::min(want[2],8.f*(lim-ra));want[2]=std::max(want[2],8.f*(-lim-ra));}
        }
    }
    float rawThr=thr;
    if(!tune::altHold&&!holdAlt)thr=thrCurve(thr);
    // On the ground: after a crash (tilted over 60 deg or upside down) or with the
    // throttle under hover the quad lies still - motors idle, it turns itself
    // upright (yaw kept) and stays standing. Throttle above hover takes off again.
    if(onGround&&!resting&&(R[1][1]<.5f||thr<hoverThr()*.85f)){resting=true;latch=0;leveling=false;fx::note("acro: on the ground (%s)\n",R[1][1]<.5f?"crash":"landed");}
    // Disarmed (motors off): lies on the ground until the throttle goes above hover.
    // Armed and lying with the throttle held right down (L2 / low stick) for 1.5 s: motors off.
    if(!armed){resting=true;if(thr>hoverThr()*1.05f&&R[1][1]>.9f){armed=true;fx::note("acro: armed\n");}}
    if(armed&&resting&&thr<hoverThr()*.3f){disarmT+=dt;if(disarmT>1.5f){armed=false;fx::note("acro: disarmed (throttle held down)\n");}}else disarmT=0;
    if(resting){
        if(armed&&thr>hoverThr()*1.05f&&R[1][1]>.9f){resting=false;fx::note("acro: take-off\n");}
        else{float pa=pitchAngle(),ra=rollAngle();
            want[0]=std::clamp(-6.f*pa,-4.f,4.f);want[2]=std::clamp(-6.f*ra,-4.f,4.f);want[1]=0;
            if(R[1][1]<0&&fabsf(ra)<.2f)want[2]=4.f;   // flat on its back: roll over
            if(tune::turtle&&armed&&R[1][1]<.3f){   // Turtle: upside down, the sticks flip it (motors reversed)
                want[0]=pit*3.f;want[2]=rol*3.f;want[1]=0;}
            thr=0;latch=0;}
    }
    // L1 + R1 = hover: levels the quad, brakes it to a stop (tilts against the drift)
    // and holds the height, until pitch / roll / L1 / R1 is used again. The throttle
    // then sets a climb / sink rate (Game layout and Mode 2 with centre = hover).
    bool hovering=false;
    if(leveling){
        if(fabsf(pit)>.25f||fabsf(rol)>.25f||hold!=0||resting)leveling=false;
        else{hovering=true;
            float f[3]={R[2][0],0,R[2][2]},rr[3]={R[0][0],0,R[0][2]};unit(f);unit(rr);
            float af=std::clamp(-1.6f*dot(vel,f),-7.f,7.f),ar=std::clamp(-1.6f*dot(vel,rr),-7.f,7.f);
            float tp=atanf(af/9.81f),tr=atanf(ar/9.81f);   // nose down = forward, right down = right
            float pa=pitchAngle(),ra=rollAngle();
            want[0]=std::clamp(7.f*(tp-pa),-maxR*.7f,maxR*.7f);want[2]=std::clamp(7.f*(tr-ra),-maxR*.7f,maxR*.7f);
            if(R[1][1]<0&&fabsf(ra)<.2f)want[2]=maxR*.7f;}   // upside down: roll over first
    }
    float Tmax=tune::g("twr")*9.81f;
    float T=resting?0.f:Tmax*powf(std::clamp(thr,0.f,1.f),1.5f);
    if((tune::altHold||holdAlt||hovering)&&!resting){
        if(hovering&&tune::layout==1&&tune::thrIn!=2)rawThr=hoverThr();   // trigger / 50 % stick: just hold   // throttle = climb / sink rate (deadband round hover), thrust tilt-compensated
        float hv=hoverThr(),c=rawThr>hv?(rawThr-hv)/std::max(.05f,1-hv):(rawThr-hv)/std::max(.05f,hv);
        c=std::clamp(c,-1.f,1.f);c=fabsf(c)<.08f?0.f:copysignf((fabsf(c)-.08f)/.92f,c);
        float vzWant=c*(c>0?8.f:5.f),sp=sqrtf(dot(vel,vel)),k0=.026f*tune::g("adrag");
        float need=9.81f+4.f*(vzWant-vel[1])+vel[1]*(k0*sp+.08f);
        T=std::clamp(need/std::max(.35f,R[1][1]),0.f,Tmax);}
    // Air Mode off: at (near) zero throttle the motors lose their grip on the attitude.
    float auth=tune::airMode||resting?1.f:std::clamp(thr/.08f,0.f,1.f);
    float k=.026f*tune::g("adrag");
    int n=std::max(1,int(ceilf(dt/.004f)));float h=dt/n;
    float kr=1-expf(-h/.03f),kt=1-expf(-h/.035f);
    for(int s=0;s<n;s++){
        for(int i=0;i<3;i++)rate[i]+=(want[i]-rate[i])*kr*auth;
        thrust+=(T-thrust)*kt;
        float W[3];for(int i=0;i<3;i++)W[i]=R[0][i]*rate[0]+R[1][i]*rate[1]-R[2][i]*rate[2];
        for(int a=0;a<3;a++){float c[3];cross(W,R[a],c);for(int i=0;i<3;i++)R[a][i]+=c[i]*h;}
        ortho();
        float sp=sqrtf(dot(vel,vel));
        for(int i=0;i<3;i++)vel[i]+=(R[1][i]*thrust-(i==1?9.81f:0.f)-vel[i]*(k*sp+.08f))*h;
        if(onGround){float f=expf(-(resting?12.f:5.f)*h);vel[0]*=f;vel[2]*=f;}   // skids to a stop on the ground
    }
    thrustG=thrust/9.81f;
    static ULONGLONG next;if(GetTickCount64()>next){next=GetTickCount64()+3000;
        fx::note("acro: thr %.2f (hover %.2f) thrust %.2f g pitch %.0f roll %.0f latch %.0f deg/s speed %.1f m/s%s\n",thr,hoverThr(),thrustG,
            pitchAngle()*57.3f,rollAngle()*57.3f,latch*57.3f,sqrtf(dot(vel,vel)),leveling?" levelling":"");}
}
}
