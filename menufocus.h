#pragma once
// alpha.7.2-led.20: the drone button in MXB-UI's main menu bar (plugin API 5, SetMenuButton). Pressed: MXB-UI (SetSceneFocus) swings the menu camera in on the
// menu drone, circles it slowly and puts the depth of field on it, like the smart camera on the helmet in the bike selection; the drone itself holds still
// (no drift, fixed heading). Pressed again, or the main menu is left: MXB-UI glides the camera back. The camera is MXB-UI's (it drives the game's own menu
// camera values); this plugin only says where to look. Without MXB-UI (or an older one) there is no button and nothing of this runs.
namespace menufocus {
static bool active;
static float p[3],sz=.6f;
static void send(bool on){
    if(tune::ui&&tune::ui->version>=5)tune::ui->SetSceneFocus(tune::handle,on?1:0,p[0],p[1],p[2],std::clamp(1.4f*sz,.8f,2.5f));
    tune::barFocus=on;
}
static void stop(){
    if(active){send(false);fx::note("menufocus: off\n");}
    active=false;showroom::hold=false;
}
static bool on(){return active;}
static void begin(){
    if(!showroom::anchorOk()||!H->camera->gameValid)return;
    const float* W=H->camera->game;
    for(float x:{W[3],W[7],W[11]})if(!std::isfinite(x))return;
    showroom::anchorPose(p,sz);
    showroom::holdYaw=atan2f(W[3]-p[0],W[11]-p[2]);   // the drone faces the player's view when pressed, then holds still
    showroom::hold=true;active=true;
    fx::note("menufocus: on, drone %.2f %.2f %.2f size %.0f%%\n",p[0],p[1],p[2],sz*100);
}
// every frame (core.cpp frameInner)
static void tick(){
    const int press=tune::barPress;if(press){tune::barPress=0;if(active)stop();else begin();}
    if(!active)return;
    // away: another screen, the drone flies, or MXB-UI says the main menu's bar is gone (a pop-up, another menu)
    if(*H->stage!=0||drone::enabled||tune::barMenu==0||!showroom::menuOn()){stop();return;}
    send(true);   // (every frame, cheap: the point may change with the size sliders; MXB-UI ends it when we stop or this plugin is gone)
}
}
