#pragma once
// Developer tool: hwwatch.flag in plugins/mxb_fpvdrone ("exe+<hex>") logs the code that
// reads/writes that address for 3 s (debug registers on all threads), then removes itself.
// Developer: hardware watchpoint (hwwatch.flag) on the race camera position.
// Logs the code addresses that write (DR0) and read/write (DR1) it, then removes itself.
#include <tlhelp32.h>
namespace hwwatch {
static PVOID veh;static volatile LONG seenCount;
static uintptr_t rips[32];static int kinds[32];
static bool exec;static uintptr_t regs[32][4];static uintptr_t rcxLo,rcxHi;   // execute mode: rcx rdx rbp rsp
static LONG CALLBACK handler(EXCEPTION_POINTERS* e){
    if(e->ExceptionRecord->ExceptionCode!=EXCEPTION_SINGLE_STEP)return EXCEPTION_CONTINUE_SEARCH;
    auto dr6=e->ContextRecord->Dr6;if(!(dr6&3))return EXCEPTION_CONTINUE_SEARCH;
    uintptr_t rip=e->ContextRecord->Rip;int kind=(dr6&1)?0:1;
    LONG n=seenCount;bool known=false;
    if(exec){
        auto c=e->ContextRecord;
        if(rcxLo&&(c->Rcx<rcxLo||c->Rcx>=rcxHi)){c->EFlags|=0x10000;c->Dr6=0;return EXCEPTION_CONTINUE_EXECUTION;}
        if(n<32){rips[n]=rip;kinds[n]=2;regs[n][0]=c->Rcx;regs[n][1]=c->Rdx;regs[n][2]=c->Rbp;regs[n][3]=*(uintptr_t*)c->Rsp;InterlockedIncrement(&seenCount);}
        c->EFlags|=0x10000;  // resume flag: execute the instruction once
        c->Dr6=0;return EXCEPTION_CONTINUE_EXECUTION;
    }
    for(int i=0;i<n&&i<32;i++)if(rips[i]==rip&&kinds[i]==kind)known=true;
    if(!known&&n<32){rips[n]=rip;kinds[n]=kind;InterlockedIncrement(&seenCount);}
    e->ContextRecord->Dr6=0;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static uintptr_t target;
static void arm(bool on){
    uintptr_t a=target;
    auto snap=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);THREADENTRY32 te{sizeof te};
    DWORD self=GetCurrentThreadId();
    for(BOOL ok=Thread32First(snap,&te);ok;ok=Thread32Next(snap,&te)){
        if(te.th32OwnerProcessID!=GetCurrentProcessId())continue;
        bool me=te.th32ThreadID==self;
        HANDLE t=OpenThread(THREAD_GET_CONTEXT|THREAD_SET_CONTEXT|THREAD_SUSPEND_RESUME,FALSE,te.th32ThreadID);if(!t)continue;
        if(!me)SuspendThread(t);
        CONTEXT c{};c.ContextFlags=CONTEXT_DEBUG_REGISTERS;
        DWORD64 dr7=exec?1:((1)|(1<<2)|(0b01u<<16)|(0b11u<<18)|(0b11u<<20)|(0b11u<<22));
        if(me){c.Dr0=on?a:0;c.Dr1=on&&!exec?a:0;c.Dr7=on?dr7:0;SetThreadContext(t,&c);}
        else if(GetThreadContext(t,&c)){
            c.Dr0=on?a:0;c.Dr1=on&&!exec?a:0;
            // DR0: write 4 bytes, DR1: read/write 4 bytes (exec mode: DR0 execute)
            c.Dr7=on?dr7:0;
            SetThreadContext(t,&c);
        }
        if(!me)ResumeThread(t);
        CloseHandle(t);
    }
    CloseHandle(snap);
}
static void tick(){
    static ULONGLONG next,started;static bool armed;
    auto now=GetTickCount64();if(now<next)return;next=now+500;
    bool flag=GetFileAttributesW((root/L"hwwatch.flag").c_str())!=INVALID_FILE_ATTRIBUTES;
    if(flag&&!armed&&!started){
        // Flag content: "exe+<hex>" or an absolute hex address; empty = audio listener.
        char txt[64]{};
        if(auto f=_wfopen((root/L"hwwatch.flag").c_str(),L"r")){fgets(txt,sizeof txt,f);fclose(f);}
        auto exe=uintptr_t(GetModuleHandleW(nullptr));
        exec=txt[0]=='x';char* t=txt;if(exec){t++;while(*t==' ')t++;}
        memmove(txt,t,strlen(t)+1);
        rcxLo=rcxHi=0;
        if(auto sp=strchr(txt,' ')){rcxLo=strtoull(sp+1,nullptr,16);rcxHi=rcxLo+0x200;*sp=0;}
        if(!strncmp(txt,"exe+",4))target=exe+strtoull(txt+4,nullptr,16);
        else target=txt[0]?strtoull(txt,nullptr,16):exe+0xf65060;
        seenCount=0;
        veh=AddVectoredExceptionHandler(1,handler);arm(true);armed=true;started=now;
        fx::note("hwwatch armed %p\n",(void*)target);
    }else if(armed&&(now-started>3000||!flag)){
        arm(false);armed=false;
        auto exe=uintptr_t(GetModuleHandleW(nullptr));
        for(int i=0;i<seenCount&&i<32;i++){
            HMODULE m=nullptr;wchar_t name[MAX_PATH]=L"?";
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)rips[i],&m);
            if(m)GetModuleFileNameW(m,name,MAX_PATH);
            if(kinds[i]==2){fx::note("hwwatch exec rcx=%p rdx=%p rbp=%p ret=exe+0x%llx\n",(void*)regs[i][0],(void*)regs[i][1],(void*)regs[i][2],(unsigned long long)(regs[i][3]-exe));continue;}
            fx::note("hwwatch %s %ls+0x%llx\n",kinds[i]?"access":"write",wcsrchr(name,L'\\')?wcsrchr(name,L'\\')+1:name,(unsigned long long)(rips[i]-uintptr_t(m)));
        }
        fx::note("hwwatch done hits=%ld\n",seenCount);
        RemoveVectoredExceptionHandler(veh);veh=nullptr;
    }
    if(!flag)started=0;
}
}
