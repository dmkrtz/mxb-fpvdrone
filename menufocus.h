#pragma once
// alpha.7.2-led.20: the drone button in MXB-UI's main menu bar (plugin API 5, SetMenuButton). Pressed: MXB-UI (SetSceneFocus) swings the menu camera in on the
// menu drone, circles it slowly and puts the depth of field on it, like the smart camera on the helmet in the bike selection; the drone itself holds still
// (no drift, fixed heading), and its page "Drone design" opens beside it (closed by the player: the focus stays). Pressed again, or the main menu is left: MXB-UI glides the camera back. The camera is MXB-UI's (it drives the game's own menu
// camera values); this plugin only says where to look. Without MXB-UI (or an older one) there is no button and nothing of this runs.
namespace menufocus {
static bool active;
static bool autoOn=false,autoOff=false;   // focus started by opening the page "Drone design" in the main menu; autoOff: the player ended it by hand, not again until the page is closed
static float p[3],sz=1.f;
static bool editor=false;                  // the window with the page "Drone design" was opened by the button: it goes with the focus
static ULONGLONG since;static float seen[4];static bool seenAny;   // for the log: the drone's extent on the screen once the camera has arrived, at its widest
// What the camera has to show: the middle of the drone as it was drawn last, how far it reaches to the sides (all around) and up / down - measured on the
// drawn model itself (model.h bounds), so propellers, antennas, landing feet and every change in the editor count. MXB-UI finds the distance for it.
static bool aim(float* q,float& radius,float& height){
    float half;if(!model::bounds(q,radius,half))return false;
    const float s=sinf(.14f),c=cosf(.14f);   // (held a little nose-down, showroom.h)
    height=half*c+radius*s;radius=radius*c+half*s;return true;
}
static void send(bool on){
    float q[3]={p[0],p[1],p[2]},radius=.2f,height=.1f;
    if(on&&!aim(q,radius,height)&&GetTickCount64()-since<500)return;   // (measured with the next picture)
    if(tune::ui&&tune::ui->version>=5)tune::ui->SetSceneFocus(tune::handle,on?1:0,q[0],q[1],q[2],radius,height);
    if(on){static float was[2];if(!tune::barFocus||fabsf(was[0]-radius)>.01f||fabsf(was[1]-height)>.01f){was[0]=radius;was[1]=height;
        fx::note("menufocus: the drone reaches %.0f mm around and %.0f mm up / down from %.2f %.2f %.2f\n",radius*1000,height*1000,q[0],q[1],q[2]);}
        if(model::inViewOk&&GetTickCount64()-since>2500){for(int i=0;i<4;i++){const float v=model::inView[i];seen[i]=!seenAny?v:i&1?std::max(seen[i],v):std::min(seen[i],v);}seenAny=true;}}
    tune::barFocus=on;
}
static void stop(){
    if(active){send(false);
        if(seenAny)fx::note("menufocus: off, the whole drone was within x %.2f .. %.2f, y %.2f .. %.2f of the picture (-1 .. 1 = edge to edge)\n",seen[0],seen[1],seen[2],seen[3]);else fx::note("menufocus: off\n");
        if(editor)tune::uiClose();editor=false;}
    active=false;autoOn=false;showroom::hold=false;
}
static bool on(){return active;}
static void begin(){
    if(!showroom::menuScene()||!H->camera->gameValid)return;
    const float* W=H->camera->game;
    for(float x:{W[3],W[7],W[11]})if(!std::isfinite(x))return;
    showroom::anchorPose(p,sz);
    showroom::holdYaw=atan2f(-p[0],-p[2]);   // the drone looks at the bike (world origin), then holds still
    showroom::hold=true;active=true;since=GetTickCount64();seenAny=false;
    const bool open=tune::uiWindow();editor=tune::uiOpen("design")&&!open;   // beside it: the drone's own page, changes show on it at once (a window the player had open stays theirs)
    fx::note("menufocus: on, drone %.2f %.2f %.2f, editor %s\n",p[0],p[1],p[2],editor?"opened":open?"was open":"not available");
}
// every frame (core.cpp frameInner)
static void tick(){
    const int press=tune::barPress;if(press){tune::barPress=0;if(active){if(autoOn)autoOff=true;autoOn=false;stop();}else begin();}
    // The page "Drone design" opened in the main menu: the real drone is shown up close, as with the button (no separate preview window there).
    if(!tune::designPage)autoOff=false;
    if(active&&autoOn&&!tune::designPage){autoOn=false;stop();return;}
        if(!active&&tune::designPage&&!autoOff&&showroom::menuScene()&&H->camera->gameValid){begin();if(active)autoOn=true;}
    if(!active)return;
    // ESC leaves the drone view (MXB-UI closes the page window with the same key; the camera used to stay on the drone): edge of the key while the game is in front
    {static bool was=false;const bool down=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
     const bool ours=pid==GetCurrentProcessId();const bool edge=down&&!was&&ours;was=down;
     if(edge){autoOff=true;autoOn=false;   // (autoOff also for the button: the page window is still open this frame, it would start the focus anew)
        fx::note("menufocus: left with ESC\n");stop();return;}}
    // away: another screen, the drone flies, or MXB-UI says the main menu's bar is gone (a pop-up, another menu)
    if(*H->stage!=0||drone::enabled||tune::barMenu==0||!showroom::menuOn()){stop();return;}
    send(true);   // (every frame, cheap: the point may change with the position sliders; MXB-UI ends it when we stop or this plugin is gone)
}
}
