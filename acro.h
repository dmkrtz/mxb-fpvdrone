#pragma once
// Acro and Angle flight: a 5-inch quad with real attitude. Mode 2 sticks: left
// stick throttle / yaw, right stick pitch / roll (throttle can also be the right
// trigger, see tune "thr_in").
// - Acro (rate mode, like Betaflight): a stick sets a rotation rate; let go and the
//   quad keeps its attitude. Flips and rolls go all the way round.
// - Angle (self-level): the stick sets the tilt (up to "maxtilt"), release = level.
// Thrust acts along the quad's own up axis only; gravity, quadratic air drag and a
// little spool-up lag do the rest. The FPV camera is tilted up by "uptilt".
// L1 / R1: a tap adds a steady roll ("latch", barrel rolls), holding rolls at full
// rate, L1 + R1 together clears it and levels the quad (also turns it upright).
namespace acro {
static float R[3][3];          // body axes in world space: [0] right, [1] up (thrust), [2] forward (nose)
static float rate[3];          // body rates rad/s: [0] nose down, [1] yaw right, [2] roll right
static float thrust=9.81f;     // m/s^2 along the up axis (after spool lag)
static float latch;            // L1 / R1 latched roll rate, rad/s
static float thrustG=1;        // thrust in g (for the sound)
static float throttle;         // stick throttle 0..1 (HUD / log)
static bool active,leveling;
static bool onGround,resting,armed=true;   // armed: motors running (off after F6 start and after a long L2 on the ground)
static float disarmT;   // touching the floor (set by drone.h after the move); lying / standing still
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
static float stick(SHORT v){float x=std::clamp(v/32767.f,-1.f,1.f);float m=std::max(0.f,(fabsf(x)-.05f)/.95f);return copysignf(m,x);}
static float curve(float x,float maxDeg){float e=tune::g("expo");return (x*(1-e)+x*x*x*e)*maxDeg*.0174533f;}
// FPV camera: the body pitched nose-up by the uptilt.
static void camera(float* x,float* y,float* z){
    float u=tune::g("uptilt")*.0174533f,cu=cosf(u),su=sinf(u);
    for(int i=0;i<3;i++){x[i]=R[0][i];y[i]=R[1][i]*cu-R[2][i]*su;z[i]=R[2][i]*cu+R[1][i]*su;}
}
// thr 0..1, yaw / pitch / roll -1..1 (pitch + = stick forward = nose down, roll + = right)
static void fly(float thr,float yaw,float pit,float rol,bool lb,bool rb,float dt,float* vel){
    throttle=thr;
    // L1 / R1
    static bool hl,hr,usedL,usedR;static float tl,tr;
    float step=tune::g("latch")*.0174533f,maxR=tune::g("rate")*.0174533f;
    if(lb&&!hl){tl=0;usedL=false;}if(rb&&!hr){tr=0;usedR=false;}
    if(lb)tl+=dt;if(rb)tr+=dt;
    if(lb&&rb&&!(usedL&&usedR)){latch=0;leveling=true;usedL=usedR=true;fx::note("acro: level\n");}
    if(!lb&&hl&&!usedL&&tl<.25f){latch=std::max(latch-step,-3*step);leveling=false;}
    if(!rb&&hr&&!usedR&&tr<.25f){latch=std::min(latch+step,3*step);leveling=false;}
    float hold=float(rb&&!usedR&&tr>=.25f)-float(lb&&!usedL&&tl>=.25f);
    hl=lb;hr=rb;
    float want[3];
    if(tune::fmode==2){   // Angle: stick = tilt, the quad levels itself
        float mt=tune::g("maxtilt")*.0174533f;
        want[0]=std::clamp(8.f*(pit*mt-pitchAngle()),-maxR,maxR);
        float er=rol*mt-rollAngle();er=atan2f(sinf(er),cosf(er));
        want[2]=std::clamp(8.f*er,-maxR,maxR);
        want[1]=curve(yaw,tune::g("yawrate"));
    }else{
        want[0]=curve(pit,tune::g("rate"));want[1]=curve(yaw,tune::g("yawrate"));
        want[2]=curve(rol,tune::g("rate"))+latch+hold*maxR;
    }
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
            thr=0;latch=0;}
    }
    if(leveling){
        if(fabsf(pit)>.25f||fabsf(rol)>.25f||hold!=0)leveling=false;
        else{float pa=pitchAngle(),ra=rollAngle();
            want[0]=std::clamp(-7.f*pa,-maxR*.7f,maxR*.7f);want[2]=std::clamp(-7.f*ra,-maxR*.7f,maxR*.7f);
            if(fabsf(pa)<.03f&&fabsf(ra)<.03f&&R[1][1]>0)leveling=false;}
    }
    float T=resting?0.f:tune::g("twr")*9.81f*powf(std::clamp(thr,0.f,1.f),1.5f);
    float k=.026f*tune::g("adrag");
    int n=std::max(1,int(ceilf(dt/.004f)));float h=dt/n;
    float kr=1-expf(-h/.03f),kt=1-expf(-h/.035f);
    for(int s=0;s<n;s++){
        for(int i=0;i<3;i++)rate[i]+=(want[i]-rate[i])*kr;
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
