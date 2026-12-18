#pragma once
// Drone sound: a 5-inch quad (4 motors, tri-blade props), synthesised in its own
// thread and played through XAudio2 - no sound files, none of the game's 32
// OpenAL voices. The render thread only turns the drone's motion into a few
// target values (motor speeds, propwash, airspeed, level) once per frame;
// everything per sample happens in the audio thread.
//
// Lifetime: the thread exists only while the drone sound is wanted (and while it
// fades out). detach() / shutdown() fade out in ~40 ms and join the thread
// before the core module is unloaded, so a hot reload never leaves code of an
// unloaded module running and never cuts the sound off mid-wave.
#include <xaudio2.h>
#include <atomic>
namespace buzz {
static constexpr int RATE=48000,BLOCK=480,QUEUE=3,NBUF=4,TAB=2048,HARM=24;
struct Ctl{float rot[4];float wash,air,level,dist,width;bool on;};
static SRWLOCK lock=SRWLOCK_INIT;
static Ctl ctl;
static std::atomic<ULONGLONG> stamp;     // last render-thread update (watchdog: frames stop -> fade out)
static std::atomic<int> quit;            // 1: fade out quickly and end the thread
static std::atomic<float> cpu,peak;      // audio thread: share of real time spent, output peak
static std::atomic<int> state;           // 0 none, 1 running, 2 failed
static HANDLE thread;
static double ms;                        // render-thread time, for the perf line

// ---- synthesis (audio thread only) ----
static float hard[TAB+1],soft[TAB+1],sine[TAB+1];
static unsigned seed=0x9E3779B9u;
static inline float noise(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return int(seed)*(1.f/2147483648.f);}
static void tables(){
    float ph[HARM+1];for(int k=1;k<=HARM;k++)ph[k]=(noise()*.5f+.5f)*6.2831853f;
    // Rotation frequency f: harmonic 1 = shaft imbalance, multiples of 3 = blade
    // passing (tri-blade) - the dominant tone; 7 and 14 = electrical (7 pole pairs).
    for(int pass=0;pass<2;pass++){
        float* t=pass?hard:soft;float mx=0;
        for(int i=0;i<TAB;i++){
            double x=6.283185307*i/TAB,s=0;
            for(int k=1;k<=HARM;k++){
                double a=k%3==0?(pass?1/pow(k/3.,1.2):1/pow(k/3.,2.)):(pass?.07/pow(k,.8):.035/k);
                if(k==1)a=pass?.45:.4;if(k==2)a+=.12;if(k==7)a+=pass?.06:.02;
                s+=a*sin(k*x+ph[k]);
            }
            t[i]=float(s);mx=std::max(mx,fabsf(t[i]));
        }
        for(int i=0;i<TAB;i++)t[i]/=mx;t[TAB]=t[0];
    }
    for(int i=0;i<=TAB;i++)sine[i]=float(sin(6.283185307*i/TAB));
}
static inline float look(const float* t,float p){float x=p*TAB;int i=int(x);float f=x-i;return t[i]+(t[i+1]-t[i])*f;}
struct Svf{float lo=0,bp=0;inline float run(float in,float f,float q){lo+=f*bp;float hi=in-lo-q*bp;bp+=f*hi;return bp;}};
struct Synth{
    float rot[4]{},phase[4]{},whine[4]{},wob[4]{},wobT[4]{},jit[4]{},jit2[4]{},amp[4]{1,1,1,1},ampT[4]{1,1,1,1};
    float wash=0,air=0,level=0,dist=0,width=0;
    float rumble1=0,rumble2=0,ramS=0,ramT=0,lpL=0,lpR=0,lpL2=0,lpR2=0,windLo=0;
    Svf aero,wind;int tick=0;
    void block(float* out,const Ctl& c,bool alive,bool leaving){
        const float dt=1.f/RATE;
        float lvT=alive&&c.on?c.level:0;
        // level: spin-up fade-in 120 ms, normal off 150 ms (motors wind down meanwhile), leaving 8 ms
        float kLv=1-expf(-dt/(leaving?.008f:lvT>level?.12f:.15f));
        float kUp=1-expf(-dt/.028f),kDn=1-expf(-dt/.05f),kSlow=1-expf(-dt/.08f);
        float tgt[4];for(int m=0;m<4;m++)tgt[m]=lvT>0?c.rot[m]:35.f;   // off: motors run down
        static const float pan[4]={-1,1,-1,1};
        for(int n=0;n<BLOCK;n++){
            // control-rate noise (every 32 samples): rpm wobble from propwash, amplitude drift
            if((tick++&31)==0){
                for(int m=0;m<4;m++){wobT[m]=noise();if((tick&1023)<32)ampT[m]=.9f+.1f*noise();}
                ramT=noise();
            }
            level+=(lvT-level)*kLv;wash+=(c.wash-wash)*kSlow;air+=(c.air-air)*kSlow;
            dist+=(c.dist-dist)*kSlow;width+=(c.width-width)*kSlow;
            float l=0,r=0,load=0;
            for(int m=0;m<4;m++){
                rot[m]+=(tgt[m]-rot[m])*(tgt[m]>rot[m]?kUp:kDn);
                wob[m]+=(wobT[m]-wob[m])*.004f;amp[m]+=(ampT[m]-amp[m])*.0005f;
                // flight controller corrections: every motor hunts on its own by ~1 %
                // a few times a second - a hovering quad never holds one steady tone
                jit[m]+=(wobT[m]-jit[m])*.0012f;jit2[m]+=(jit[m]-jit2[m])*.0012f;
                float f=rot[m]*(1+wash*.07f*wob[m]+.003f*wob[m]+.03f*jit2[m]);
                float ld=std::clamp((f-80.f)/340.f,0.f,1.f);load+=ld*.25f;
                phase[m]+=f*dt;phase[m]-=floorf(phase[m]);
                float s=look(soft,phase[m])+(look(hard,phase[m])-look(soft,phase[m]))*ld;
                s*=(.12f+.88f*powf(ld,.9f))*amp[m];   // idle (throttle cut) stays in the background
                float p=pan[m]*.35f*width;l+=s*(1-p);r+=s*(1+p);
            }
            float bpf=look(sine,phase[0]*3-floorf(phase[0]*3));
            float fr=rot[0]*3*2.5f;float fa=2*sinf(3.14159f*std::clamp(fr,300.f,7000.f)/RATE);
            float aeroN=aero.run(noise(),fa,1.2f)*.15f*powf(load,1.2f)*(.65f+.35f*bpf);
            // propwash: turbulent low rumble with a fast irregular swell
            ramS+=(ramT-ramS)*.002f;
            rumble1+=(noise()-rumble1)*.05f;rumble2+=(rumble1-rumble2)*.05f;
            float wsh=rumble2*2.2f*wash*(.55f+.45f*ramS);
            // air rushing past the camera
            float wi=wind.run(noise(),.25f,1.6f);windLo+=(wi-windLo)*.3f;
            float am=std::min(1.f,air*air/(35.f*35.f))*.05f*windLo;
            float common=aeroN+wsh+am;
            l=l*.09f+common*.5f;r=r*.09f+common*.5f;
            // distance: quieter and duller (listener at the camera, source at the drone)
            float fc=5500/(1+dist/5),k=1-expf(-6.2831853f*fc/RATE);   // 2-pole: no piercing highs
            lpL+=(l-lpL)*k;lpR+=(r-lpR)*k;lpL2+=(lpL-lpL2)*k;lpR2+=(lpR-lpR2)*k;
            float g=level/(1+dist/4);
            auto clip=[](float x){x=std::clamp(x,-3.f,3.f);return x*(27+x*x)/(27+9*x*x);};
            out[2*n]=clip(lpL2*g);out[2*n+1]=clip(lpR2*g);
        }
    }
};
struct VoiceCb:IXAudio2VoiceCallback{
    HANDLE ev;
    void STDMETHODCALLTYPE OnBufferEnd(void*)override{SetEvent(ev);}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32)override{}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd()override{}
    void STDMETHODCALLTYPE OnStreamEnd()override{}
    void STDMETHODCALLTYPE OnBufferStart(void*)override{}
    void STDMETHODCALLTYPE OnLoopEnd(void*)override{}
    void STDMETHODCALLTYPE OnVoiceError(void*,HRESULT)override{SetEvent(ev);}
};
struct EngineCb:IXAudio2EngineCallback{
    std::atomic<bool> lost{false};HANDLE ev;
    void STDMETHODCALLTYPE OnProcessingPassStart()override{}
    void STDMETHODCALLTYPE OnProcessingPassEnd()override{}
    void STDMETHODCALLTYPE OnCriticalError(HRESULT)override{lost=true;SetEvent(ev);}
};
using Create=HRESULT(WINAPI*)(IXAudio2**,UINT32,XAUDIO2_PROCESSOR);
static DWORD WINAPI run(void*){
    HRESULT co=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    auto lib=LoadLibraryExW(L"xaudio2_9.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);   // stays loaded (tiny, avoids unload races)
    auto create=lib?(Create)GetProcAddress(lib,"XAudio2Create"):nullptr;
    if(!create){state=2;if(SUCCEEDED(co))CoUninitialize();return 1;}
    tables();
    static Synth syn;syn=Synth{};
    static float buf[NBUF][BLOCK*2];
    HANDLE ev=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    VoiceCb vcb;vcb.ev=ev;EngineCb ecb;ecb.ev=ev;
    LARGE_INTEGER qf;QueryPerformanceFrequency(&qf);
    double busy=0,span=0;ULONGLONG quietSince=0;bool done=false;
    while(!done){
        IXAudio2* x=nullptr;IXAudio2MasteringVoice* master=nullptr;IXAudio2SourceVoice* v=nullptr;
        ecb.lost=false;
        WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT,2,RATE,RATE*8,8,32,0};
        bool ok=SUCCEEDED(create(&x,0,XAUDIO2_DEFAULT_PROCESSOR))&&SUCCEEDED(x->RegisterForCallbacks(&ecb))&&
                SUCCEEDED(x->CreateMasteringVoice(&master))&&SUCCEEDED(x->CreateSourceVoice(&v,&f,0,2.f,&vcb))&&SUCCEEDED(v->Start());
        if(!ok){state=2;
            if(v)v->DestroyVoice();if(master)master->DestroyVoice();if(x)x->Release();
            // no device: retry once a second until the drone sound is no longer wanted
            for(int i=0;i<20&&!quit;i++)Sleep(50);
            Ctl c;AcquireSRWLockShared(&lock);c=ctl;ReleaseSRWLockShared(&lock);
            if(quit||!c.on)break;continue;}
        state=1;int slot=0;
        while(!ecb.lost){
            XAUDIO2_VOICE_STATE st;v->GetState(&st,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            while(st.BuffersQueued<QUEUE){
                LARGE_INTEGER a,b;QueryPerformanceCounter(&a);
                Ctl c;AcquireSRWLockShared(&lock);c=ctl;ReleaseSRWLockShared(&lock);
                bool alive=GetTickCount64()-stamp.load()<150;   // frames stopped (loading, hang): fade out
                bool leaving=quit.load()!=0;
                syn.block(buf[slot],c,alive&&!leaving,leaving);
                float pk=0;for(int i=0;i<BLOCK*2;i++)pk=std::max(pk,fabsf(buf[slot][i]));
                peak=std::max(peak.load(),pk);
                XAUDIO2_BUFFER xb{};xb.AudioBytes=BLOCK*8;xb.pAudioData=(const BYTE*)buf[slot];
                v->SubmitSourceBuffer(&xb);slot=(slot+1)%NBUF;st.BuffersQueued++;
                QueryPerformanceCounter(&b);busy+=double(b.QuadPart-a.QuadPart)/qf.QuadPart;span+=double(BLOCK)/RATE;
                if(span>=2){cpu=float(busy/span);busy=span=0;}
                // end: silent and either told to leave or not wanted for 2 s
                bool silent=syn.level<1e-4f&&pk<1e-4f;
                if(!silent)quietSince=0;else if(!quietSince)quietSince=GetTickCount64();
                if(silent&&(leaving||(!c.on&&GetTickCount64()-quietSince>2000)))done=true;
            }
            if(done)break;
            WaitForSingleObject(ev,30);
        }
        if(done){XAUDIO2_VOICE_STATE st;for(int i=0;i<10;i++){v->GetState(&st,XAUDIO2_VOICE_NOSAMPLESPLAYED);if(!st.BuffersQueued)break;Sleep(5);}}
        v->Stop();v->DestroyVoice();master->DestroyVoice();x->UnregisterForCallbacks(&ecb);x->Release();
        if(!done)Sleep(200);   // device lost (headset unplugged): rebuild on the new default device
    }
    CloseHandle(ev);
    state=0;
    if(SUCCEEDED(co))CoUninitialize();
    return 0;
}
static void join(DWORD wait){
    if(!thread)return;
    if(WaitForSingleObject(thread,wait)!=WAIT_OBJECT_0){
        // Should never happen; keep this module mapped rather than unload running code.
        HMODULE self;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&join,&self);
        fx::note("sound: audio thread did not end - core module pinned\n");
    }
    CloseHandle(thread);thread=nullptr;
}
// Before unload (reload or game exit): fade out quickly, end the thread.
static void stop(){
    if(!thread)return;
    quit=1;join(1500);quit=0;
    fx::note("sound: stopped\n");
}

// ---- render thread: drone motion -> motor speeds ----
static float masterGain(){
    static float g=1;static ULONGLONG next;
    if(GetTickCount64()<next)return g;next=GetTickCount64()+500;
    auto lib=GetModuleHandleW(L"soft_oal.dll");if(!lib)return g;
    static auto get=(void(*)(int,float*))GetProcAddress(lib,"alGetListenerf");
    static auto cur=(void*(*)())GetProcAddress(lib,"alcGetCurrentContext");
    if(!get||!cur||!cur())return g;
    float v=-1;get(0x100A,&v);
    if(v>=0&&v<=4){if(fabsf(v-g)>.01f)fx::note("sound: game listener gain %.2f\n",v);g=std::min(v,1.f);}
    return g;
}
static void update(){
    LARGE_INTEGER a,b,qf;QueryPerformanceCounter(&a);QueryPerformanceFrequency(&qf);
    bool want=drone::enabled&&drone::init&&tune::soundOn;
    if(!want&&!thread)return;
    if(thread&&WaitForSingleObject(thread,0)==WAIT_OBJECT_0){CloseHandle(thread);thread=nullptr;if(!want)return;}
    static double last;double now=double(a.QuadPart)/qf.QuadPart;
    float dt=last>0?float(now-last):0;last=now;
    // velocity and acceleration from the drone's actual path (works the same in
    // free flight, follower and viewpoint flights), smoothed against feed steps
    static float prev[3],vel[3],acc[3],head,bank;static bool have;
    float raw[3];bool jump=false;
    if(have&&dt>1e-4f&&dt<.25f){
        for(int i=0;i<3;i++)raw[i]=(drone::eye[i]-prev[i])/dt;
        if(raw[0]*raw[0]+raw[1]*raw[1]+raw[2]*raw[2]>150*150)jump=true;
    }else jump=true;
    if(jump||!drone::enabled){memset(vel,0,12);memset(acc,0,12);head=drone::body.yaw;bank=drone::bank;}
    else{
        float kv=1-expf(-dt/.06f),ka=1-expf(-dt/.09f);
        for(int i=0;i<3;i++){float nv=vel[i]+(raw[i]-vel[i])*kv;acc[i]+=((nv-vel[i])/dt-acc[i])*ka;vel[i]=nv;}
    }
    memcpy(prev,drone::eye,12);have=true;
    float yawRate=dt>1e-4f?chase::wrap(drone::body.yaw-head)/dt:0,rollRate=dt>1e-4f?(drone::bank-bank)/dt:0;
    head=drone::body.yaw;bank=drone::bank;
    // Thrust in g: what the props must deliver for this acceleration against
    // gravity and drag (a 5-inch quad tops out near 45 m/s at full throttle).
    float sp=sqrtf(vel[0]*vel[0]+vel[1]*vel[1]+vel[2]*vel[2]);
    const float drag=.026f;
    float F[3]={acc[0]+drag*sp*vel[0],acc[1]+9.81f+drag*sp*vel[1],acc[2]+drag*sp*vel[2]};
    float T=sqrtf(F[0]*F[0]+F[1]*F[1]+F[2]*F[2])/9.81f;
    if(acc[1]<-9.81f*.7f)T*=.4f;   // dropping: pilot is off the throttle (airmode idle)
    if(acro::active)T=acro::thrustG;   // acro: the real throttle
    // Rotation: hover ~13 800 rpm (230 Hz), thrust ~ rpm^2, idle ~5 400 rpm, max ~33 600 rpm
    float rot=std::clamp(210.f*sqrtf(std::max(T,0.f)),80.f,420.f);
    static const float detune[4]={1.f,1.004f,.997f,1.002f},sx[4]={-1,1,-1,1},spin[4]={1,-1,-1,1};
    float y=std::clamp(yawRate/3.f,-1.f,1.f)*.06f,r=std::clamp(rollRate/2.f,-1.f,1.f)*.05f;
    Ctl c;
    for(int m=0;m<4;m++)c.rot[m]=std::clamp(rot*detune[m]*(1+y*spin[m]+r*sx[m]),70.f,440.f);
    // Propwash: sinking into its own air (slow, descending), or hard manoeuvres.
    float hs=hypotf(vel[0],vel[2]),ah=hypotf(acc[0],acc[2]);
    float washDown=std::clamp((-vel[1]-1.5f)/5.f,0.f,1.f)*std::clamp(1-hs/12.f,0.f,1.f);
    float washTurn=std::clamp((ah-14.f)/26.f,0.f,1.f)*.6f;
    c.wash=std::max(washDown,washTurn);
    c.air=sp;
    float d=0;for(int i=0;i<3;i++)d+=(drone::camEye[i]-drone::eye[i])*(drone::camEye[i]-drone::eye[i]);
    c.dist=sqrtf(d);
    c.width=1/(1+c.dist);            // motors spread left/right only when the camera is on board
    c.level=acro::active&&!acro::armed?0.f:tune::soundVol*masterGain();   // motors off
    c.on=want;
    AcquireSRWLockExclusive(&lock);ctl=c;ReleaseSRWLockExclusive(&lock);
    stamp=GetTickCount64();
    if(want&&!thread){
        quit=0;thread=CreateThread(nullptr,0,run,nullptr,0,nullptr);
        fx::note("sound: start (volume %.0f %%)\n",tune::soundVol*100);
    }
    static ULONGLONG next;
    if(want&&GetTickCount64()>next){next=GetTickCount64()+3000;
        fx::note("sound: rot %.0f Hz (%.0f rpm) thrust %.2f g wash %.2f air %.1f m/s dist %.1f m | audio thread %s cpu %.2f %% peak %.2f\n",
            rot,rot*60,T,c.wash,sp,c.dist,state==1?"ok":state==2?"NO DEVICE":"-",cpu.load()*100,peak.load());peak=0;}
    QueryPerformanceCounter(&b);ms+=double(b.QuadPart-a.QuadPart)*1000/qf.QuadPart;
}
}
