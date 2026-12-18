#pragma once
// The game server's address for the online room (several servers can share a name), as TrackTalk does it
// (srvaddr.h there): the slot of WS2_32 ordinal 20 (sendto) in mxbikes.exe's import table points to a counter that
// notes each destination and calls on to what was there before. Only the slot is exchanged, never ws2_32 itself
// (MXB-UI hooks that function inline). Whatever already sits in the slot (the real sendto, or TrackTalk's counter)
// is called as before. Plugin order MXB-UI > TrackTalk > FPV Drone: with TrackTalk in the game the drone never
// touches the slot (TrackTalk watches it itself and its API hands the address over), so TrackTalk can never lose
// it - also when it is switched on later. Started only when the core asks (Online on, no TrackTalk);
// Shutdown puts the slot back if it is still ours. Nothing is sent from here. Resident loader only.
namespace netwatch {
typedef int (__stdcall* FnSendTo)(UINT_PTR,const char*,int,int,const void*,int);
static FnSendTo orig;
static FnSendTo* slot;
static race::NetWatch data;
static void count(unsigned ip,unsigned short port){
    long n=data.count<32?data.count:32;
    for(int i=0;i<n;i++)if(data.d[i].ip==ip&&data.d[i].port==port){InterlockedIncrement(&data.d[i].n);return;}
    if(n<32){long k=InterlockedIncrement(&data.count)-1;if(k<32){data.d[k].port=port;data.d[k].n=1;data.d[k].ip=ip;}}
}
static int __stdcall mySendTo(UINT_PTR s,const char* buf,int len,int flags,const void* to,int tolen){
    if(to&&tolen>=16){
        auto a=(const unsigned char*)to;unsigned short fam=*(const unsigned short*)a;
        unsigned short port=(unsigned short)((a[2]<<8)|a[3]);unsigned ip=0;
        if(fam==2)memcpy(&ip,a+4,4);
        else if(fam==23&&tolen>=28){auto b=a+8;bool mapped=b[10]==0xff&&b[11]==0xff;for(int k=0;k<10;k++)if(b[k])mapped=false;if(mapped)memcpy(&ip,b+12,4);}
        if(ip)count(ip,port);
    }
    return orig(s,buf,len,flags,to,tolen);
}
static FnSendTo* findSlot(){
    auto base=(unsigned char*)GetModuleHandleW(nullptr);if(!base)return nullptr;
    auto dos=(const IMAGE_DOS_HEADER*)base;if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return nullptr;
    auto nt=(const IMAGE_NT_HEADERS*)(base+dos->e_lfanew);if(nt->Signature!=IMAGE_NT_SIGNATURE)return nullptr;
    auto& dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];if(!dir.VirtualAddress)return nullptr;
    for(auto d=(const IMAGE_IMPORT_DESCRIPTOR*)(base+dir.VirtualAddress);d->Name;d++){
        if(_stricmp((const char*)(base+d->Name),"ws2_32.dll")||!d->OriginalFirstThunk)continue;
        auto ilt=(const IMAGE_THUNK_DATA*)(base+d->OriginalFirstThunk);auto iat=(IMAGE_THUNK_DATA*)(base+d->FirstThunk);
        for(int i=0;ilt[i].u1.AddressOfData&&i<512;i++){
            bool byOrd=IMAGE_SNAP_BY_ORDINAL(ilt[i].u1.Ordinal);
            if((byOrd&&IMAGE_ORDINAL(ilt[i].u1.Ordinal)==20)||(!byOrd&&!strcmp((const char*)((const IMAGE_IMPORT_BY_NAME*)(base+ilt[i].u1.AddressOfData))->Name,"sendto")))
                return iat[i].u1.Function?(FnSendTo*)&iat[i].u1.Function:nullptr;
        }
    }
    return nullptr;
}
static bool writeSlot(FnSendTo* s,FnSendTo v){DWORD old=0;if(!VirtualProtect(s,sizeof(void*),PAGE_READWRITE,&old))return false;*s=v;VirtualProtect(s,sizeof(void*),old,&old);return true;}
static void start(){   // game thread (core frame)
    if(data.state)return;
    if(GetModuleHandleW(L"mxb_tracktalk.dlo")){data.state=-2;fx::note("net: TrackTalk is installed - its server address is used, the game's packets are left to it\n");return;}
    auto s=findSlot();
    if(!s){data.state=-1;fx::note("net: the game's sendto import was not found - the online room only by the server name\n");return;}
    orig=*s;
    if(writeSlot(s,&mySendTo)){slot=s;data.state=1;fx::note("net: watching the game's UDP destinations (server address for the online room)\n");}
    else data.state=-1;
}
static void stop(){if(slot&&*slot==&mySendTo)writeSlot(slot,orig);slot=nullptr;}   // (replaced after us: left alone, the loader stays loaded)
static void reset(){data.count=0;InterlockedExchange(&data.reset,1);}
}
