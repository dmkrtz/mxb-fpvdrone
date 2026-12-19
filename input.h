#pragma once
// Windows side of the input layer (1.4 alpha.1): samples keyboard and pad into input::Raw and keeps the QPC clock.
// The logic (bindings, detectors) is in input_core.h.
#include <Xinput.h>
#include "input_core.h"
namespace input {
static_assert(P_UP==XINPUT_GAMEPAD_DPAD_UP&&P_DOWN==XINPUT_GAMEPAD_DPAD_DOWN&&P_LEFT==XINPUT_GAMEPAD_DPAD_LEFT&&P_RIGHT==XINPUT_GAMEPAD_DPAD_RIGHT&&
    P_START==XINPUT_GAMEPAD_START&&P_BACK==XINPUT_GAMEPAD_BACK&&P_L3==XINPUT_GAMEPAD_LEFT_THUMB&&P_R3==XINPUT_GAMEPAD_RIGHT_THUMB&&
    P_LB==XINPUT_GAMEPAD_LEFT_SHOULDER&&P_RB==XINPUT_GAMEPAD_RIGHT_SHOULDER&&P_A==XINPUT_GAMEPAD_A&&P_B==XINPUT_GAMEPAD_B&&
    P_X==XINPUT_GAMEPAD_X&&P_Y==XINPUT_GAMEPAD_Y,"pad button values differ from XInput");
static const int vk[K_COUNT]={VK_F6,VK_ESCAPE,'H',VK_SPACE,'V','T','Z','X','M',VK_CONTROL,'D','G','J','K','L','F','C','R','W','A','S','E','Q',
    VK_SHIFT,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_HOME,VK_END,VK_PRIOR,VK_NEXT,VK_OEM_COMMA,VK_OEM_PERIOD,'0','1','2','3','4','N',VK_BACK,'B','Y',VK_RETURN};
static bool keyDown(int v){return (GetAsyncKeyState(v)&0x8000)!=0;}
// Frame time from QPC, clamped like 1.3.2 (frameDt). Precise: GetTickCount64 ticks in ~16 ms steps.
static float tick(){
    static double last;LARGE_INTEGER q,f;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&f);
    return frameDt(last,double(q.QuadPart)/double(f.QuadPart));
}
// Keys: only F6 and Esc (drone off or not yet running) or all of them.
static void sampleKeys(Raw& r,bool all,int menuVk=0){
    r.key[K_F6]=keyDown(vk[K_F6]);r.key[K_ESC]=keyDown(vk[K_ESC]);
    if(all)for(int k=0;k<K_COUNT;k++)if(k!=K_F6&&k!=K_ESC)r.key[k]=keyDown(vk[k]);
    r.keyMenu=all&&menuVk>0&&keyDown(menuVk);   // alpha.6: the player's own Quick Menu key (a settings value, a Windows key code)
}
static void samplePad(Raw& r,const XINPUT_GAMEPAD& g){r.buttons=g.wButtons;r.lx=g.sThumbLX;r.ly=g.sThumbLY;r.rx=g.sThumbRX;r.ry=g.sThumbRY;r.lt=g.bLeftTrigger;r.rt=g.bRightTrigger;}
}
