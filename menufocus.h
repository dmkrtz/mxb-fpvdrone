#pragma once
// alpha.7.2-led.20: the drone button in MXB-UI's main menu bar (plugin API 5, SetMenuButton). Pressed: MXB-UI (SetSceneFocus) swings the menu camera in on the
// menu drone, circles it slowly and puts the depth of field on it, like the smart camera on the helmet in the bike selection; the drone itself holds still
// (no drift, fixed heading). Pressed again, or the main menu is left: MXB-UI glides the camera back. The camera is MXB-UI's (it drives the game's own menu
// camera values); this plugin only says where to look. Without MXB-UI (or an older one) there is no button and nothing of this runs.
namespace menufocus {
static bool active;
static float p[3],sz=1.f;
// Where the camera looks and from how far: the middle of the model as it is drawn (its real size, model.h), so far away that the whole drone fits and
// fills up to about half of the picture - a small quad comes closer than a big one.
static void aim(float* q,float& dist){
    float c[3]={0,0,0},rad=170.f,scale=1.2f*sz;   // mm; built-in quad (drawn 1.2 times its size, as in flight)
    if(rtmodel::active){const auto& m=rtmodel::cur;
        if(m.param){c[0]=float(m.param->center.x);c[1]=float(m.param->center.y);c[2]=float(m.param->center.z);rad=float(m.param->radius);scale=sz;}   // (parametric: real millimetres)
        else if(!m.hubs.empty()){rad=0;for(auto& h:m.hubs)rad=std::max(rad,hypotf(h.x,h.z)+m.R);}}
    const float s=sinf(showroom::holdYaw),k=cosf(showroom::holdYaw),mm=.001f*scale;
    q[0]=p[0]+(k*c[0]+s*c[2])*mm;q[1]=p[1]+c[1]*mm;q[2]=p[2]+(-s*c[0]+k*c[2])*mm;
    rad*=mm;
    const float* P=H->frame3d->proj;const float px=std::clamp(fabsf(P[0]),.3f,4.f),py=std::clamp(fabsf(P[5]),.5f,6.f);
    dist=std::clamp(std::max(rad*px/.46f,rad*py/.8f),.3f,6.f);
}
static void send(bool on){
    float q[3]={p[0],p[1],p[2]},dist=1;if(on)aim(q,dist);
    if(tune::ui&&tune::ui->version>=5)tune::ui->SetSceneFocus(tune::handle,on?1:0,q[0],q[1],q[2],dist);
    if(on&&!tune::barFocus)fx::note("menufocus: looks at %.2f %.2f %.2f from %.2f m\n",q[0],q[1],q[2],dist);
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
    send(true);   // (every frame, cheap: the point may change with the position sliders; MXB-UI ends it when we stop or this plugin is gone)
}
}
