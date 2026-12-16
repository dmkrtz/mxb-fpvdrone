#include <windows.h>
#include <Xinput.h>
#include <atomic>
#include <cstring>
#include <cstdlib>
// Keep this module resident: the input thread may be polling during GL reload.
// Only the MX Bikes XInput adapter gets neutral controls, never the system or UI.
namespace {
using Read=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
Read original;
enum Mode{bike,flight,release};
std::atomic<int> mode{bike};
std::atomic<unsigned> suppressed{};
bool quiet(const XINPUT_GAMEPAD& g){
    return !g.wButtons && !g.bLeftTrigger && !g.bRightTrigger &&
        std::abs(int(g.sThumbLX))<6000 && std::abs(int(g.sThumbLY))<6000 &&
        std::abs(int(g.sThumbRX))<6000 && std::abs(int(g.sThumbRY))<6000;
}
void filter(XINPUT_STATE& s){
    int m=mode.load();
    if(m==bike)return;
    if(m==release && quiet(s.Gamepad))mode.compare_exchange_strong(m,bike);
    s.Gamepad={};s.dwPacketNumber^=0x80000000u;
    ++suppressed;
}
DWORD WINAPI bikeRead(DWORD slot,XINPUT_STATE* s){
    DWORD result=original(slot,s);
    if(result==ERROR_SUCCESS && s && slot==0)filter(*s);
    return result;
}
bool attach(){
    auto base=(BYTE*)GetModuleHandleW(L"xinput64.dli");
    auto lib=GetModuleHandleW(L"xinput9_1_0.dll");
    if(!base||!lib)return false;
    auto nt=(IMAGE_NT_HEADERS*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(!dir.VirtualAddress)return false;
    for(auto d=(IMAGE_IMPORT_DESCRIPTOR*)(base+dir.VirtualAddress);d->Name;++d){
        if(!d->OriginalFirstThunk||_stricmp((char*)base+d->Name,"xinput9_1_0.dll"))continue;
        auto t=(IMAGE_THUNK_DATA*)(base+d->OriginalFirstThunk);
        auto slot=(void**)(base+d->FirstThunk);
        for(;t->u1.AddressOfData;++t,++slot){
            if(IMAGE_SNAP_BY_ORDINAL(t->u1.Ordinal))continue;
            auto n=(IMAGE_IMPORT_BY_NAME*)(base+t->u1.AddressOfData);
            if(strcmp((char*)n->Name,"XInputGetState"))continue;
            // Preserve the adapter's existing input chain, including Steam Input.
            auto expected=(Read)*slot;
            if(!expected||expected==bikeRead)return false;
            HMODULE keep;
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&bikeRead,&keep))return false;
            DWORD before,tmp;
            if(!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&before))return false;
            original=expected;
            bool ok=InterlockedCompareExchangePointer(slot,(void*)bikeRead,(void*)expected)==(void*)expected;
            VirtualProtect(slot,sizeof(void*),before,&tmp);
            return ok;
        }
    }
    return false;
}
}
namespace pad{
int route(int enable){
    static const bool ready=attach();
    if(!ready)return -1;
    if(enable){suppressed=0;mode=flight;}
    else {int m=flight;mode.compare_exchange_strong(m,release);}
    return int(suppressed.load());
}
}
#ifdef ROUTE_TEST
int main(){
    XINPUT_STATE s{};s.Gamepad.bRightTrigger=255;s.Gamepad.bLeftTrigger=120;
    s.Gamepad.sThumbLX=-30000;s.Gamepad.sThumbRY=32000;s.Gamepad.wButtons=0x1000;
    auto held=s;
    filter(s);if(memcmp(&s,&held,sizeof s))return 1;
    mode=flight;filter(s);if(!quiet(s.Gamepad)||mode!=flight)return 2;
    mode=release;s=held;filter(s);if(!quiet(s.Gamepad)||mode!=release)return 3;
    s={};filter(s);if(mode!=bike)return 4;
    s=held;filter(s);return memcmp(&s,&held,sizeof s)?5:0;
}
#endif

