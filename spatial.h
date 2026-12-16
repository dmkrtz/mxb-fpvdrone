#pragma once
namespace spatial {
using Listener=void(*)(int,const float*);
using Query=void(*)(int,float*);
static Listener set;
static Query get;
static void* (*context)();
static void* owner;
static float prior[12],last[12];
static bool moving,owned;
static void (*defer)(),(*commit)();
static char (*queryFlag)(int);
static unsigned overrides,interrupted;
// Focus on near sound sources: on top of OpenAL's distance model, sources further
// from the drone are turned down (near: full, 60 m+: 20 %). The game rewrites a
// source's gain itself at times; we keep its base value and only scale it.
static float base[512],mine[512];
static void focus(bool on){
    auto lib=GetModuleHandleW(L"soft_oal.dll");if(!lib)return;
    static auto isSrc=(char(*)(unsigned))GetProcAddress(lib,"alIsSource");
    static auto getf=(void(*)(unsigned,int,float*))GetProcAddress(lib,"alGetSourcef");
    static auto getfv=(void(*)(unsigned,int,float*))GetProcAddress(lib,"alGetSourcefv");
    static auto geti=(void(*)(unsigned,int,int*))GetProcAddress(lib,"alGetSourcei");
    static auto setf=(void(*)(unsigned,int,float))GetProcAddress(lib,"alSourcef");
    if(!isSrc||!getf||!getfv||!geti||!setf)return;
    int playing=0,scaled=0;
    for(unsigned s=1;s<512;s++){
        if(!isSrc(s))continue;
        float g;getf(s,0x100A,&g);
        if(g!=mine[s]||mine[s]==0)base[s]=g;            // the game set a new gain
        if(!on){if(mine[s]!=0&&g==mine[s])setf(s,0x100A,base[s]);mine[s]=0;continue;}
        int st=0,rel=0;geti(s,0x1010,&st);geti(s,0x202,&rel);
        if(st!=0x1012)continue;playing++;
        float f=1;
        if(!rel){float p[3];getfv(s,0x1004,p);
            float d=sqrtf((p[0]-last[0])*(p[0]-last[0])+(p[1]-last[1])*(p[1]-last[1])+(p[2]-last[2])*(p[2]-last[2]));
            f=std::clamp(1.f-(d-12.f)/48.f*.8f,.2f,1.f);scaled+=f<1;}
        mine[s]=base[s]*f;setf(s,0x100A,mine[s]);
    }
    static ULONGLONG n;if(on&&GetTickCount64()>n){n=GetTickCount64()+5000;fx::note("audio focus: %d playing, %d turned down\n",playing,scaled);}
}
static void flush(){
    if(owned&&commit)commit();
    owned=false;
}
static void apply(const float* v){
    set(0x1004,v);set(0x100F,v+3);set(0x1006,v+9);
}
static void restore(){
    if(moving&&context&&context()==owner && GetModuleHandleW(L"soft_oal.dll")){
        float p[3];get(0x1004,p);
        if(!memcmp(p,last,sizeof p))apply(prior);
        flush();
        focus(false);
        fx::note("audio returned to game, listener rewrites=%u interrupted batches=%u\n",overrides,interrupted);
    }
    moving=owned=false;
}
static void fly(const float* eye,const float* camera,const float* velocity){
    if(!context){
        auto lib=GetModuleHandleW(L"soft_oal.dll");if(!lib)return;
        auto supported=(char(*)(const char*))GetProcAddress(lib,"alIsExtensionPresent");
        if(supported&&supported("AL_SOFT_deferred_updates")){
            defer=(void(*)())GetProcAddress(lib,"alDeferUpdatesSOFT");
            commit=(void(*)())GetProcAddress(lib,"alProcessUpdatesSOFT");
            queryFlag=(char(*)(int))GetProcAddress(lib,"alGetBoolean");
        }
        set=(Listener)GetProcAddress(lib,"alListenerfv");
        get=(Query)GetProcAddress(lib,"alGetListenerfv");
        context=(void*(*)())GetProcAddress(lib,"alcGetCurrentContext");
    }
    static ULONGLONG why;auto say=[&](const char* m){if(GetTickCount64()>why){why=GetTickCount64()+5000;fx::note("audio: %s\n",m);}};
    if(!context||!set||!get){say("soft_oal not found");return;}
    if(!context()){say("no current OpenAL context");return;}
    if(owner!=context()){owner=context();moving=owned=false;}
    if(!defer||!commit||!queryFlag){say("no deferred updates");return;}
    // The game may hold its own batch open (replays do all the time): take over
    // anyway - our pose goes out with the next commit.
    if(!moving&&queryFlag(0xC002))say("game batch open - taking over");
    if(owned&&!queryFlag(0xC002)){owned=false;++interrupted;}
    if(!owned){defer();owned=true;}
    float pos[3];get(0x1004,pos);
    if(!moving||memcmp(pos,last,sizeof pos)){
        if(moving)++overrides;
        memcpy(prior,pos,sizeof pos);get(0x100F,prior+3);get(0x1006,prior+9);
    }
    for(int i=0;i<3;i++){
        float sign=i==2?-1.f:1.f;
        last[i]=sign*eye[i];last[3+i]=sign*camera[i*4+2];
        last[6+i]=sign*camera[i*4+1];last[9+i]=0; // no artificial Doppler while changing camera speeds
    }
    apply(last);
    // The game picks its 32 voices by distance to its own listener position
    // (exe+0x399608, game coordinates); point it at the drone so the followed
    // rider keeps his voice. Plain data write, no hook.
    {float* lp=(float*)((char*)GetModuleHandleW(nullptr)+0x399608);DWORD o;
     if(VirtualProtect(lp,12,PAGE_READWRITE,&o)){lp[0]=eye[0];lp[1]=eye[1];lp[2]=eye[2];}}
    focus(true);
    // Between frames hold the game's listener writes until replaced with
    // one coherent drone pose. Never defer when the rider camera is active.
    flush();defer();owned=true;
    static ULONGLONG next;
    if(GetTickCount64()>=next){
        next=GetTickCount64()+1000;
        float actual[6];get(0x100F,actual);
        fx::note("audio listener direction %.3f %.3f %.3f at %.3f %.3f %.3f\n",actual[0],actual[1],actual[2],last[0],last[1],last[2]);
    }
    if(!moving){
        auto lib=GetModuleHandleW(L"soft_oal.dll");
        auto exists=(char(*)(unsigned))GetProcAddress(lib,"alIsSource");
        auto scalar=(void(*)(unsigned,int,float*))GetProcAddress(lib,"alGetSourcef");
        auto integer=(int(*)(int))GetProcAddress(lib,"alGetInteger");
        if(exists&&scalar&&integer&&exists(1)){
            float gain=0,roll=0,ref=0,maximum=0;
            scalar(1,0x100A,&gain);scalar(1,0x1021,&roll);scalar(1,0x1020,&ref);scalar(1,0x1023,&maximum);
            fx::note("audio distance model=%x gain=%.3g rolloff=%.3g reference=%.3g max=%.3g\n",integer(0xD000),gain,roll,ref,maximum);
        }
        get(0x1004,pos);
        fx::note("audio drone listener %.3f %.3f %.3f old %.3f %.3f %.3f\n",pos[0],pos[1],pos[2],prior[0],prior[1],prior[2]);
    }
    moving=true;
}
}
