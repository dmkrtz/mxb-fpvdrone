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
