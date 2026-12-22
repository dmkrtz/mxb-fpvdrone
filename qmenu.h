#pragma once
// Quick Menu of the drone (alpha.6): the model, the navigation and the operating-mode plans. Pure logic - no Windows, no game, no MXB-UI: the
// menu is a feature of the drone, it works with MXB-UI absent, disabled, old or broken, and tools/qmenu_test.cpp checks it natively.
//   Env   what the menu shows (a snapshot of the settings and the flight state, built by drone.h)
//   Menu  pages, cursor, scrolling, held-key repeat; returns Cmds - it changes nothing itself
//   Cmd   what the caller must do (drone.h executes it through ONE dispatcher; the settings go through the one settings store of tune.h)
// One menu, one navigation, one render path (osd.h quickMenuDraw). MXB-UI, when it is there and new enough, only adds a shortcut item.
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include "input_core.h"
namespace qm{
enum Kind{ACTION,CHOICE,NUM,TOGGLE,PAGE,INFO};
struct Item{Kind k=INFO;std::string id,label,value,page,desc;int sel=0;std::vector<std::string> opts;float v=0,mn=0,mx=1,st=1;bool on=false,enabled=true,current=false;};
struct Page{std::string id,title;std::vector<Item> items;};
struct Meta{std::string label,fmt;float mn=0,mx=1,st=1;};
struct RiderE{int id=-1;std::string label;};
struct Env{
    std::map<std::string,float> v;              // settings and a few state values by key (see drone.h menuEnv)
    std::map<std::string,Meta> meta;            // label / range / format of the numeric settings (from tune.h)
    int chase=0;                                // 0 manual, 1 Watch, 2 Follow
    bool acro=false,haveCustom=false,customOn=false;
    bool modern=true;                           // control scheme of the layer in use
    bool uiHandoff=false;                       // MXB-UI API 4: OpenWindow is usable (a verified capability, never assumed)
    std::string uiKey;                          // the host's settings key by name ("F8"), empty = unknown: no shortcut hint is shown
    std::string viewName="FPV";
    std::vector<RiderE> riders;int rider=-1;    // riders to pick (race order) and the followed / selected one
    std::vector<std::string> controls;          // the controls overview (derived from the bindings, controlsLines)
    std::string onlineStatus;                   // alpha.6.1c: the status line of Online (online.h), the same text as the F8 page
    bool modelActive=false;std::string modelName;   // a Studio drone replaces the built-in quad
    float f(const char* k,float d=0)const{auto i=v.find(k);return i==v.end()?d:i->second;}
};
struct Cmd{enum T{SET,ACT,CLOSE,OPEN_UI}t=ACT;std::string id;float v=0;};

// ---- operating modes (the direct presets) ----
enum Op{OP_WATCH,OP_CLASSIC,OP_FOLLOW,OP_BROADCAST,OP_HYBRID,OP_FREE,OP_TL,OP_ACRO,OP_ANGLE,OP_HORIZON,OP_TRAINER,OP_CUSTOM,OP_COUNT};
static const char* opName[]={"Watch","Follow - Classic Chase","Follow (my settings)","Broadcast","Hybrid FPV","Free Flight","Target Lock","FPV Acro","Angle","Horizon","Acro Trainer","Custom"};
static const char* opNote[]={"Observe the rider from a point you can move","Recommended: 6 m behind, 1.8 m up","Follow with the values you set","Calm tracking, 12 m behind, stable height","FPV-style chase, terrain following","Stabilized manual flight",
    "Manual flight, the camera tracks a rider","Manual acro flight","FPV assisted: self-levelling","FPV assisted: levels near the centre","FPV assisted: tilt-limited acro","Your own saved set-up"};
// What the drone does now (from the live state; Broadcast = Follow with the Broadcast preset).
inline Op current(const Env& e){
    if(e.customOn)return OP_CUSTOM;
    if(e.chase==1)return OP_WATCH;
    if(e.chase==2){const int sp=int(e.f("shot_preset"));return sp==1?OP_BROADCAST:sp==2?OP_HYBRID:sp==3?OP_CLASSIC:OP_FOLLOW;}
    const int fm=int(e.f("fmode"));
    if(fm==1)return OP_ACRO;if(fm==2)return OP_ANGLE;if(fm==3)return OP_HORIZON;if(fm==4)return OP_TRAINER;
    return int(e.f("cc_manual"))==2?OP_TL:OP_FREE;
}
// The plan for choosing a mode: settings to set now, and the chase buttons (the 1.3.2 A / Y semantics of chase::update: `lock` starts Follow / releases,
// `follow` starts Watch from manual and toggles Watch <-> Follow). The caller issues them after the settings took effect (a frame later).
struct Plan{int fmode=-1,ccManual=-1,shot=-1;bool custom=false,needTarget=false;int buttons=0;/*bit0 lock, bit1 follow*/bool ok=true;};
inline Plan plan(Op want,int chase){
    Plan p;
    switch(want){
    case OP_WATCH:p.fmode=0;p.needTarget=true;p.buttons=chase==1?0:2;break;                       // manual: Y; Follow: Y toggles to Watch
    case OP_CLASSIC:p.fmode=0;p.needTarget=true;p.shot=3;p.buttons=chase==2?0:chase==1?2:1;break;
    case OP_FOLLOW:p.fmode=0;p.needTarget=true;p.shot=-1;p.buttons=chase==2?0:chase==1?2:1;break;   // (your own values stay)   // manual: A; Watch: Y toggles to Follow
    case OP_BROADCAST:p.fmode=0;p.needTarget=true;p.shot=1;p.buttons=chase==2?0:chase==1?2:1;break;
    case OP_HYBRID:p.fmode=0;p.needTarget=true;p.shot=2;p.buttons=chase==2?0:chase==1?2:1;break;
    case OP_FREE:p.fmode=0;p.ccManual=0;p.buttons=chase?1:0;break;
    case OP_TL:p.fmode=0;p.ccManual=2;p.buttons=chase?1:0;break;
    case OP_ACRO:p.fmode=1;p.buttons=chase?1:0;break;
    case OP_ANGLE:p.fmode=2;p.buttons=chase?1:0;break;
    case OP_HORIZON:p.fmode=3;p.buttons=chase?1:0;break;
    case OP_TRAINER:p.fmode=4;p.buttons=chase?1:0;break;
    case OP_CUSTOM:p.custom=true;p.buttons=chase?1:0;break;
    default:p.ok=false;}
    return p;
}
// The 1.3.2 chase mode machine, as chase::update applies the buttons (for the test; drone.h calls the real one).
inline int applyButtons(int chase,int buttons,bool target){
    const bool lock=buttons&1,follow=buttons&2;
    if(lock&&chase)return 0;
    if(!chase&&(lock||follow)){if(!target)return 0;return lock?2:1;}
    if(chase&&follow)return chase==1?2:1;
    return chase;
}

// ---- helpers for the pages ----
inline std::string fmtNum(const Meta& m,float v){char b[64];snprintf(b,sizeof b,m.fmt.empty()?"%g":m.fmt.c_str(),v);return b;}
struct ChoiceDef{const char* id;const char* label;std::vector<const char*> opts;};
inline std::vector<const char*> colorOpts(){return {"Carbon black","White","Red","Orange","Yellow","Green","Blue","Purple","Pink","Gunmetal"};}
inline const std::vector<ChoiceDef>& choices(){static const std::vector<ChoiceDef> c={
    {"cc_manual","Camera control",{"Fixed","Free Look","Target Lock"}},{"cc_auto","Camera control (Follow / Watch)",{"Fixed","Free Look","Target Lock"}},
    {"follow_style","Follow style",{"Consistent","Dynamic"}},{"alt_ctrl","Altitude control",{"Stable","Terrain Follow","Dynamic"}},
    {"shot_preset","Follow preset",{"Custom","Broadcast","Hybrid FPV","Classic Chase"}},{"ctrl_scheme","Control scheme",{"Modern","Classic"}},
    {"ctrl_profile","Accessibility profile",{"Standard","Single Stick Broadcasting"}},{"ctl_preset","Controller response",{"Precise","Standard","Aggressive","Custom"}},
    {"fmode","Flight mode",{"Stabilized","Acro","Angle","Horizon","Acro Trainer"}},{"hint_mode","Control hints",{"Compact","Full","Full + list","Off"}},{"show_motion","Menu drone: motion",{"Hover","Still","Tricks"}},
    {"tl_track_manual","Tracking (free flight)",{"Full","Horizontal only"}},{"tl_track_auto","Tracking (Follow / Watch)",{"Full","Horizontal only"}},
    {"tl_move","Stick reference (free flight)",{"Subject relative","Camera direction"}},{"body_heading","Body heading",{"Movement direction","Heading lock"}},
    {"layout","Pad layout (Acro)",{"Game","Mode 2"}},{"thr_in","Mode 2 throttle",{"Right trigger","Left stick 50 %","Left stick hover"}},
    {"ret_stab_free","Return: free flight, Free Look",{"Hold","Spring","Smooth"}},{"ret_stab_lock","Return: free flight, Target Lock",{"Hold","Spring","Smooth"}},
    {"ret_follow_free","Return: Follow, Free Look",{"Hold","Spring","Smooth"}},{"ret_follow_lock","Return: Follow, Target Lock",{"Hold","Spring","Smooth"}},
    {"ret_watch_free","Return: Watch, Free Look",{"Hold","Spring","Smooth"}},{"ret_watch_lock","Return: Watch, Target Lock",{"Hold","Spring","Smooth"}},
    {"preset","Preset",{"Smooth","Balanced","Aggressive","Custom"}},{"pilot","Pilot level",{"1 Beginner","2 Learner","3 Intermediate","4 Advanced","5 Freestyle pro","Custom"}},
    {"d_frame","Frame (arms, plates)",colorOpts()},{"d_accent","Accents (standoffs, motor caps)",colorOpts()},{"d_props","Props",colorOpts()},{"d_tpu","TPU parts (mounts, antenna caps, strap)",colorOpts()},
    {"d_ant","Antenna",{"None","One","Two (V)","Two long whips"}},{"d_cam","Action camera",{"None","GoPro","Naked GoPro (small)"}},
    {"menu_key","Quick Menu key",{"None","Insert","Delete","Tab","F10","F11","F12"}},
};return c;}
inline const ChoiceDef* choiceDef(const std::string& id){for(auto& c:choices())if(id==c.id)return &c;return nullptr;}
struct B{Env* e;};
inline Item tgl(const Env& e,const char* id,const char* label){Item i;i.k=TOGGLE;i.id=id;i.label=label;i.on=e.f(id)>.5f;i.value=i.on?"On":"Off";return i;}
inline Item chs(const Env& e,const char* id,const char* label=nullptr){Item i;i.k=CHOICE;i.id=id;const ChoiceDef* d=choiceDef(id);if(!d){i.enabled=false;return i;}
    i.label=label?label:d->label;for(auto o:d->opts)i.opts.push_back(o);i.sel=std::clamp(int(std::lround(e.f(id))),0,int(i.opts.size())-1);i.value=i.opts[i.sel];return i;}
inline bool hasNum(const Env& e,const char* id){return e.meta.count(id)>0;}
inline Item num(const Env& e,const char* id){Item i;i.k=NUM;i.id=id;auto m=e.meta.find(id);if(m==e.meta.end()){i.enabled=false;return i;}
    i.label=m->second.label;i.mn=m->second.mn;i.mx=m->second.mx;i.st=m->second.st;i.v=std::clamp(e.f(id),i.mn,i.mx);i.value=fmtNum(m->second,i.v);return i;}
inline Item act(const char* id,const char* label,const std::string& value=""){Item i;i.k=ACTION;i.id=id;i.label=label;i.value=value;return i;}
inline Item pg(const char* page,const char* label,const std::string& value=""){Item i;i.k=PAGE;i.id=std::string("page:")+page;i.page=page;i.label=label;i.value=value;return i;}
inline Item info(const std::string& t){Item i;i.k=INFO;i.label=t;return i;}
inline void add(Page& p,const Item& i){if(i.k==CHOICE||i.k==NUM){if(!i.enabled)return;}p.items.push_back(i);}

inline std::string riderName(const Env& e){for(auto& r:e.riders)if(r.id==e.rider)return r.label;return e.rider>=0?"#"+std::to_string(e.rider):"none";}
// alpha.6.1: the full description of a row (the highlighted one is shown in full at the bottom of the menu; nothing is cut off there).
inline std::string describe(const Item& i){
    static const std::pair<const char*,const char*> t[]={
        {"page:modes","Operating mode: Classic Chase, Follow with your own settings, Broadcast, Hybrid FPV, Watch, Free flight, Target Lock or Acro."},
        {"cc_manual","Camera control in free flight: Fixed keeps the view, Free Look pans with the right stick, Target Lock keeps a rider in the picture."},
        {"cc_auto","Camera control in Follow / Watch: Fixed, Free Look or Target Lock. Target Lock keeps the rider in the picture while the view changes."},
        {"view","Camera view: first person, Action camera, third person or top down. Select tap does the same once."},
        {"page:riders","Choose which rider to follow or watch. Follow keeps your choice until you change it."},
        {"shot_preset","Preset for the Follow distance, height and calm. Classic Chase: 6 m behind, 1.8 m up. Broadcast: 12 m behind, 4 m up, calmer. Custom keeps your own values."},
        {"reset_shot","Back to the preset's shot behind the rider: the drone returns softly to its rear position, zoom and pan reset. Your saved values stay."},
        {"vp_next","Fly to the next fixed viewpoint on the track and look at the rider from there."},
        {"page:osd","Drone HUD: master switch, telemetry, rider information, control hints and the controller preview."},
        {"page:controls","The buttons that work right now, for the controller or keyboard you use."},
        {"page:more","Flight mode, control scheme, controller response, sound and Land Here."},
        {"page:adv","All remaining settings, and the way to the MXB-UI settings window when it is installed."},
        {"osd","Master switch for everything the drone draws on the screen. Off hides telemetry, rider information and hints together."},
        {"osd_telem","The height, speed and distance cells of the panel at the bottom."},
        {"osd_rider","The rider plate (position, number, name, ping). It hides only this plate."},
        {"hint_mode","Compact: the 3 most important hints. Full: up to 6 and the way to the rest. Full + list: all hints in an extra column. Off: no hints."},
        {"in_diag","Shows the sticks live on the panel, to see drift or a wrong dead zone."},
        {"hud_visible","The same as Space / H: hides the whole overlay for a moment. Your HUD selection stays exactly as it is."},
        {"follow_style","Consistent keeps a fixed gap behind the rider. Dynamic widens and narrows the gap with speed."},
        {"alt_ctrl","How the height is held: Stable (smoothed terrain), Terrain Follow (close to the ground), Dynamic."},
        {"swing","How far the drone swings to the outside of a corner (Consistent style). 0 keeps it straight behind the rider."},
        {"dist","Follow distance. 1.3 is about 6 m behind the rider, 2.6 about 12 m."},
        {"height","Follow height above the ground under the rider, in metres."},
        {"reset_follow","The drone flies back to its place behind the rider (preset position). Nothing jumps."},
        {"ctrl_scheme","Modern (default): Select taps and chords. Classic: the 1.3.2 buttons - R3 + Select opens this menu there."},
        {"ctrl_profile","Single Stick Broadcasting: one stick does it all, for players who cannot use both sticks."},
        {"fmode","Flight mode for free flying: Stabilized, Acro, Angle, Horizon or Acro Trainer."},
        {"action_gimbal","Action camera on a gimbal (keeps the rider framed) or fixed to the body like a GoPro."},
        {"page:adv","Settings: every setting of the drone, with or without MXB-UI. The Quick Menu stays short; the details live here."},
        {"page:online","Online: other players on the same server see your drone and you see theirs. Off until you switch it on."},
        {"online","Online is off until you switch it on. On: other players on the same server see your drone and you see theirs. Works with or without MXB-UI."},
        {"online_info","While Online is on: to servers.mxb-mods.com goes your rider name, Steam ID, race number, server, its address and track (for a room ticket, like TrackTalk). To fpv.mxb-mods.com go the ticket, your rider name, your drone's position about 20 times a second while it flies, and your Studio drone if you loaded one. Only players on the same server get it. Nothing is stored except the drone files (deleted after 7 days without use); no IP addresses are passed on. Other drones are cached in the drone folder and only shown at that player."},
        {"page:adv_look","The colours and parts of the built-in quad, and loading a drone made in MXB FPV Studio."},
        {"page:adv_prof","Preset (Smooth, Balanced, Aggressive, Custom) for the follower and flight values, and the pilot level for Acro."},
        {"page:adv_share","Copy a settings page as a short text code, or load such a code from the clipboard. Values are checked and limited to the allowed range."},
        {"mdl_imp","Loads a Studio drone from the clipboard (copy the file text from MXB FPV Studio first)."},
        {"mdl_clear","Back to the built-in quad."},
        {"show_menu","Shows your drone next to the bike in the main menu of the game."},
        {"show_ride","Shows your drone beside your own bike while you ride with the game camera. Display only, it does not fly."},
        {"glow_size","Size of the glow around lit LEDs of Studio drones. 0 switches it off."},
        {"glow_str","Strength of the glow around lit LEDs of Studio drones. 0 switches it off."},
        {"mdl_open","Opens the drone folder in Explorer."},
        {"reset_preset","Sets all follower and flight values back to the chosen preset. Your controls and HUD choices stay."},
        {"close","Closes the menu. Flying goes on exactly where you left it."}};
    const std::string key=i.k==PAGE?i.id:i.id;
    for(auto& x:t)if(key==x.first)return x.second;
    if(i.k==INFO)return i.label;
    return "";
}
// All pages for this state. Relevant controls only (no camera or Follow entries while flying acro); a page that has no content is not offered.
inline std::vector<Page> pages(const Env& e){
    std::vector<Page> P;const Op op=current(e);const bool acro=e.acro&&e.chase==0;
    auto mk=[&](const char* id,const char* title){P.push_back(Page{id,title,{}});return &P.back();};
    {Page* p=mk("main","Quick Menu");   // alpha.6.1c: quick = mode, view, rider, Reset Shot, HUD, Controls. Everything else is under Settings.
     {Item i=pg("modes","Operating mode",opName[op]);add(*p,i);}
     {Item i=act("view","Camera view",e.viewName);add(*p,i);}
     add(*p,pg("riders","Rider",riderName(e)));
     add(*p,act("reset_shot","Reset Shot"));
     add(*p,pg("osd","HUD",e.f("osd")>.5f?"On":"Off"));
     add(*p,pg("controls","Controls"));
     add(*p,pg("adv","Settings"));
     add(*p,act("close","Close menu"));}
    {Page* p=mk("modes","Operating mode");
     for(int o:{OP_WATCH,OP_CLASSIC,OP_FOLLOW,OP_BROADCAST,OP_HYBRID,OP_FREE,OP_TL,OP_ACRO}){Item i=act((std::string("op:")+std::to_string(o)).c_str(),opName[o]);i.value=opNote[o];i.current=op==o;add(*p,i);}
     {Item i=pg("assist","FPV Assisted",op==OP_ANGLE||op==OP_HORIZON||op==OP_TRAINER?opName[op]:"Angle / Horizon / Trainer");i.current=op==OP_ANGLE||op==OP_HORIZON||op==OP_TRAINER;add(*p,i);}
     if(e.haveCustom){Item i=act((std::string("op:")+std::to_string(OP_CUSTOM)).c_str(),"Custom","Your own saved set-up");i.current=op==OP_CUSTOM;add(*p,i);}}
    {Page* p=mk("assist","FPV Assisted");
     for(int o:{OP_ANGLE,OP_HORIZON,OP_TRAINER}){Item i=act((std::string("op:")+std::to_string(o)).c_str(),opName[o]);i.value=opNote[o];i.current=op==o;add(*p,i);}}
    {Page* p=mk("riders","Rider");
     if(e.riders.empty())add(*p,info("No rider on the track yet"));
     for(auto& r:e.riders){Item i=act((std::string("pick:")+std::to_string(r.id)).c_str(),"");i.label=r.label;i.current=r.id==e.rider;add(*p,i);}}
    {Page* p=mk("camera","Camera");
     if(!acro)add(*p,chs(e,e.chase?"cc_auto":"cc_manual","Camera control"));
     if(!acro)add(*p,chs(e,e.chase?"tl_track_auto":"tl_track_manual","Tracking"));
     add(*p,tgl(e,"action_gimbal","Action camera gimbal"));
     {const char* hz=e.chase==2?"hz_follow":e.chase==1?"hz_watch":"hz_stab";if(hasNum(e,hz)){Item i=num(e,hz);i.label="Horizon stabilization";add(*p,i);}}
     add(*p,act("recenter","Recenter camera"));add(*p,act("reset_zoom","Reset zoom"));if(!acro)add(*p,act("vp_next","Next viewpoint"));}
    {Page* p=mk("follow","Follow");
     add(*p,chs(e,"follow_style"));add(*p,chs(e,"alt_ctrl"));add(*p,chs(e,"shot_preset"));
     if(hasNum(e,"dist"))add(*p,num(e,"dist"));if(hasNum(e,"height"))add(*p,num(e,"height"));if(hasNum(e,"swing"))add(*p,num(e,"swing"));
     add(*p,act("reset_follow","Reset follow position"));add(*p,act("line","Centerline"));}
    {Page* p=mk("more","Flight and controls");
     add(*p,chs(e,"fmode"));add(*p,chs(e,"ctrl_scheme"));add(*p,chs(e,"ctrl_profile"));add(*p,chs(e,"ctl_preset"));
     add(*p,tgl(e,"man_toggle","Boost: press to switch on / off"));add(*p,tgl(e,"step_zoom","Zoom in steps"));
     add(*p,tgl(e,"sound_on","Drone sound"));
     if(!acro||true)add(*p,act("land","Land here"));
     }
    {Page* p=mk("osd","HUD");
     add(*p,tgl(e,"osd","Drone HUD"));add(*p,tgl(e,"osd_telem","Telemetry"));add(*p,tgl(e,"osd_rider","Rider information"));add(*p,chs(e,"hint_mode"));add(*p,tgl(e,"in_diag","Controller preview"));
     add(*p,tgl(e,"hud_visible","Overlay shown now (Space / H)"));
     add(*p,info("Drone HUD is the master switch. Space / H hides everything for a moment and brings back exactly this selection."));}
    {Page* p=mk("online","Online");
     add(*p,tgl(e,"online","Share my drone, see other drones"));
     add(*p,info("Status: "+(e.onlineStatus.empty()?std::string("Off."):e.onlineStatus)));
     {Item i=info("What is sent while Online is on (select to read)");i.id="online_info";add(*p,i);}}
    {Page* p=mk("controls","Controls overview");
     if(e.controls.empty())add(*p,info("No controls to show"));for(auto& l:e.controls)add(*p,info(l));}
    {Page* p=mk("adv","Settings");   // everything the drone has, drone-owned: the same settings model and the same file as the MXB-UI page
     if(e.uiHandoff){Item i=act("open_ui","Open the MXB-UI settings window",e.uiKey.empty()?"MXB-UI":e.uiKey);add(*p,i);}
     else if(!e.uiKey.empty())add(*p,info("MXB-UI settings window: "+e.uiKey));
     add(*p,pg("online","Online",e.f("online")>.5f?"On":"Off"));
     add(*p,pg("camera","Camera"));add(*p,pg("follow","Follow"));add(*p,pg("more","Flight and controls"));
     add(*p,pg("adv_follow","Follow and jumps"));add(*p,pg("adv_man","Moving the camera drone"));add(*p,pg("adv_camera","Camera control"));add(*p,pg("adv_free","Free flight"));
     add(*p,pg("adv_acro","Acro and Angle"));add(*p,pg("adv_ctl","Controller and accessibility"));add(*p,pg("adv_sound","Sound and menu"));
     add(*p,pg("adv_prof","Presets and pilot level"));add(*p,pg("adv_look","Drone design"));add(*p,pg("adv_share","Share settings"));}
    auto numList=[&](Page* p,std::initializer_list<const char*> ids){for(auto id:ids)if(hasNum(e,id))add(*p,num(e,id));};
    {Page* p=mk("adv_follow","Follow and jumps");
     add(*p,chs(e,"follow_style"));add(*p,chs(e,"alt_ctrl"));add(*p,chs(e,"shot_preset"));
     numList(p,{"dist","height","chase","accel","maxspeed","anticip","orbit","airh","jumpclimb","jumpreact","lookresp","locksmooth","bank","vtrack"});}
    {Page* p=mk("adv_man","Moving the camera drone");add(*p,tgl(e,"man_indep","Independent repositioning"));add(*p,tgl(e,"man_toggle","Boost: press to switch on / off"));
     numList(p,{"man_orbit","man_orbit_acc","man_dist","man_up","man_boost"});}
    {Page* p=mk("adv_camera","Camera control");
     add(*p,chs(e,"cc_manual"));add(*p,chs(e,"cc_auto"));add(*p,chs(e,"tl_track_manual"));add(*p,chs(e,"tl_track_auto"));add(*p,chs(e,"tl_move"));add(*p,tgl(e,"action_gimbal","Action camera gimbal"));
     for(auto id:{"ret_stab_free","ret_stab_lock","ret_follow_free","ret_follow_lock","ret_watch_free","ret_watch_lock"})add(*p,chs(e,id));
     numList(p,{"pan_limit","lock_limit","return_delay","return_speed","pan_speed","tilt_speed","hz_stab","hz_follow","hz_watch","hz_action","hz_acro"});}
    {Page* p=mk("adv_free","Free flight");
     add(*p,chs(e,"ctrl_scheme"));add(*p,chs(e,"body_heading"));numList(p,{"manual","boost","pan_limit"});}
    {Page* p=mk("adv_acro","Acro and Angle");
     add(*p,chs(e,"fmode"));add(*p,chs(e,"layout"));if(e.f("layout")>.5f)add(*p,chs(e,"thr_in"));
     add(*p,tgl(e,"inv_pitch","Invert pitch"));add(*p,tgl(e,"air_mode","Air mode"));add(*p,tgl(e,"alt_hold","Altitude hold"));add(*p,tgl(e,"turtle","Turtle mode"));
     numList(p,{"crate","rate","ycrate","yawrate","expo","thrmid","threxpo","uptilt","atilt","tdh","twr","adrag","maxtilt","trainer","range","landh"});}
    {Page* p=mk("adv_ctl","Controller and accessibility");
     add(*p,chs(e,"ctl_preset"));add(*p,chs(e,"ctrl_profile"));
     numList(p,{"dz_l","dz_r","dz_t","in_sens","in_curve","cam_sens","ac_dz","yaw_sens","hold_k"});
     add(*p,tgl(e,"man_toggle","Boost: press to switch on / off"));add(*p,tgl(e,"step_zoom","Zoom in steps"));add(*p,tgl(e,"swap_sticks","Swap left and right stick"));
     add(*p,tgl(e,"menu_tap","Select tap opens this menu"));add(*p,tgl(e,"in_diag","Controller preview"));add(*p,chs(e,"menu_key"));}
    {Page* p=mk("adv_prof","Presets and pilot level");
     add(*p,chs(e,"preset"));add(*p,chs(e,"pilot"));add(*p,act("reset_preset","Reset to preset"));}
    {Page* p=mk("adv_look","Drone design");
     if(e.modelActive)add(*p,info("Studio drone: "+(e.modelName.empty()?std::string("active"):e.modelName)+" (its colours come from Studio)"));
     for(auto id:{"d_frame","d_accent","d_props","d_tpu","d_ant","d_cam"})add(*p,chs(e,id));
     add(*p,act("mdl_imp","Load drone from clipboard"));if(e.modelActive)add(*p,act("mdl_clear","Back to the built-in quad"));add(*p,act("mdl_open","Open the drone folder"));
     add(*p,tgl(e,"show_menu","Show the drone in the main menu"));add(*p,tgl(e,"show_ride","Show the drone beside my rider"));add(*p,chs(e,"show_motion"));numList(p,{"show_x","show_z","show_y","glow_size","glow_str"});}
    {Page* p=mk("adv_share","Share settings");
     static const std::pair<const char*,const char*> sp[]={{"follow","Follower"},{"jumps","Jumps"},{"look","Camera turn"},{"free","Free flight"},{"acro","Acro / FPV"},{"design","Drone design"},{"sound","Sound"}};
     for(auto& x:sp)add(*p,act((std::string("exp_")+x.first).c_str(),(std::string("Copy code: ")+x.second).c_str()));
     for(auto& x:sp)add(*p,act((std::string("imp_")+x.first).c_str(),(std::string("Load code from clipboard: ")+x.second).c_str()));}
    {Page* p=mk("adv_sound","Sound and menu");add(*p,tgl(e,"sound_on","Drone sound"));
     if(hasNum(e,"sound_vol")){Item i=num(e,"sound_vol");add(*p,i);}add(*p,tgl(e,"osd","Pilot OSD"));add(*p,chs(e,"hint_mode"));}
    for(auto& p:P)for(auto& i:p.items)if(i.desc.empty()){i.desc=describe(i);if(i.desc.empty()&&i.k!=INFO)i.desc=i.label+(i.value.empty()?"":": "+i.value);}   // (no text of its own: the full label and value, nothing cut off)
    return P;
}
inline const Page* findPage(const std::vector<Page>& P,const std::string& id){for(auto& p:P)if(p.id==id)return &p;return nullptr;}

// ---- navigation ----
struct Held{bool up=false,down=false,left=false,right=false,confirm=false,back=false,close=false;};
class Menu{
public:
    bool open=false;
    std::vector<std::string> stack{"main"};std::vector<int> cur{0},top{0};
    int visibleRows=10;                         // set by the renderer's layout (scrolling)
    void openMenu(){open=true;stack={"main"};cur={0};top={0};hold={};rep={};prev=Held{};armed=false;}
    void closeMenu(){open=false;}
    const std::string& pageId()const{return stack.back();}
    int cursor()const{return cur.back();}
    // One frame of input. Everything held when the menu opened must be let go first (armed): nothing leaks into the menu or out of it.
    std::vector<Cmd> update(const Held& h,float dt,const Env& e){
        std::vector<Cmd> out;if(!open)return out;
        if(!armed){if(!h.up&&!h.down&&!h.left&&!h.right&&!h.confirm&&!h.back&&!h.close){armed=true;prev=h;}return out;}
        auto P=pages(e);const Page* pg=findPage(P,pageId());if(!pg){pop(out);return out;}
        const int n=int(pg->items.size());
        if(n==0){if(h.back||h.close){prev=h;if(!pop(out)){}}return out;}
        cur.back()=std::clamp(cur.back(),0,n-1);
        auto fire=[&](bool lvl,int k,bool& edge){   // edge + repeat (first 0.45 s, then every 0.12 s)
            bool r=false;edge=false;if(lvl){if(!rep.on[k]){rep.on[k]=true;rep.t[k]=0;r=true;}else{rep.t[k]+=dt;if(rep.t[k]>=.45f){rep.t[k]-=.12f;r=true;}}}else rep.on[k]=false;return r;};
        bool e0;
        const bool up=fire(h.up,0,e0),dn=fire(h.down,1,e0),lf=fire(h.left,2,e0),rt=fire(h.right,3,e0);
        const bool ok=h.confirm&&!prev.confirm,bk=h.back&&!prev.back,cl=h.close&&!prev.close;
        prev=h;
        if(cl){close(out);return out;}
        if(bk){pop(out);return out;}
        if(up)move(-1,n);if(dn)move(1,n);
        Item it=pg->items[cur.back()];
        if(lf||rt){const int d=rt?1:-1;
            if(it.k==CHOICE&&!it.opts.empty()){const int s=(it.sel+d+int(it.opts.size()))%int(it.opts.size());out.push_back({Cmd::SET,it.id,float(s)});}
            else if(it.k==TOGGLE)out.push_back({Cmd::SET,it.id,it.on?0.f:1.f});
            else if(it.k==NUM){const float v=std::clamp(it.v+d*it.st,it.mn,it.mx);if(v!=it.v)out.push_back({Cmd::SET,it.id,v});}}
        if(ok){
            if(it.k==PAGE){stack.push_back(it.page);cur.push_back(0);top.push_back(0);}
            else if(it.k==CHOICE&&!it.opts.empty())out.push_back({Cmd::SET,it.id,float((it.sel+1)%int(it.opts.size()))});
            else if(it.k==TOGGLE)out.push_back({Cmd::SET,it.id,it.on?0.f:1.f});
            else if(it.k==ACTION){if(it.id=="close")close(out);else if(it.id=="open_ui")out.push_back({Cmd::OPEN_UI,it.id,0});else out.push_back({Cmd::ACT,it.id,0});}}
        // keep the cursor row on screen
        if(cur.back()<top.back())top.back()=cur.back();if(cur.back()>=top.back()+visibleRows)top.back()=cur.back()-visibleRows+1;
        return out;
    }
    // A click on row `row` of the visible rows (mouse / touch where the host provides a pointer): moves the cursor and confirms.
    void click(int row){if(!open)return;cur.back()=std::max(0,top.back()+row);}
private:
    struct Rep{bool on[4]={};float t[4]={};}rep;struct HoldS{}hold;Held prev;bool armed=false;
    void move(int d,int n){cur.back()=((cur.back()+d)%n+n)%n;}
    bool pop(std::vector<Cmd>& out){if(stack.size()>1){stack.pop_back();cur.pop_back();top.pop_back();return true;}close(out);return false;}
    void close(std::vector<Cmd>& out){open=false;out.push_back({Cmd::CLOSE,"close",0});}
};

// ---- the controls overview, from the real binding tables (input_core.h) ----
inline const char* actName(int a){static const char* n[input::A_COUNT]={"Drone on / off (key)","Exit (key)","Exit (pad)","Select","Hide HUD","View (key)","Land here (key)","Flight mode - (shoulder)","Flight mode + (shoulder)",
    "Sound","Debug","Camera control (key)","Camera control (pad)","Previous rider","Next rider","Follow","Watch","Centerline","Reset follow offset","Boost","Cancel / release","Recenter camera","Action gimbal (key)"};return n[a];}
inline std::string padName(uint16_t c){using namespace input;switch(c){case P_A:return "A";case P_B:return "B";case P_X:return "X";case P_Y:return "Y";case P_LB:return "LB";case P_RB:return "RB";case P_L3:return "L3";case P_R3:return "R3";
    case P_BACK:return "Select";case P_START:return "Start";case P_UP:return "D-pad up";case P_DOWN:return "D-pad down";case P_LEFT:return "D-pad left";case P_RIGHT:return "D-pad right";}return "?";}
inline std::string keyName(int k){static const char* n[input::K_COUNT]={"F6","Esc","H","Space","V","T","Z","X","M","Ctrl","D","G","J","K","L","F","C","R","W","A","S","E","Q","Shift","Left","Right","Up","Down","Home","End","PgUp","PgDn",",",".","0","1","2","3","4","N","Backspace","B","Y","Enter"};return k>=0&&k<input::K_COUNT?n[k]:"?";}
inline std::string describe(const input::Bind& b){
    std::string s;if(b.dev==input::D_PAD){s=padName(b.code);if(b.padWith)s=padName(b.padWith)+" + "+s;}
    else{s=keyName(b.code);if(b.keyWith!=input::K_NONE)s=keyName(b.keyWith)+" + "+s;}
    return s;}
// One line per action that has a binding of the device kind(s) and applies in this state. Classic is read from the Classic table, Modern from the Modern table.
inline std::vector<std::string> controlsLines(bool modern,bool single,bool acro,int chase,bool pad,bool keys){
    using namespace input;std::vector<std::string> L;const Bindings B=modern||single?Bindings::modern():Bindings::defaults();
    auto join=[&](Act a){std::string s;for(auto& b:B.b[a]){if((b.dev==D_PAD&&!pad)||(b.dev==D_KEY&&!keys))continue;if(!s.empty())s+=" / ";s+=describe(b);}return s;};
    auto line=[&](Act a,const char* name){std::string s=join(a);if(!s.empty())L.push_back(std::string(name)+":  "+s);};
    if(modern||single){
        L.push_back(single?"Single Stick Broadcasting: left stick moves, no right stick, no two buttons at once":"Modern controls");
        if(pad){L.push_back("Quick Menu:  "+std::string(single?"Select":"Select hold")+" / F6 hold");
            if(!acro){if(chase==0){L.push_back("A: Follow   Y: Watch   B: release target");}else if(chase==2){L.push_back("A / B: release   Y: Watch");}else{L.push_back("A: Follow   Y / B: release");}}
            L.push_back(single?"X: Reset Shot   LB / RB: zoom   LT / RT: height   L3: boost":"X: camera control   R3 tap: recenter   LB / RB: zoom   L3: boost");
            L.push_back("D-pad left / right: rider");if(!single)L.push_back("Select + R3: Reset Shot   Select + LB: align body");}
        if(keys){L.push_back("Keys: L follow, F watch, Y reset shot, G camera control, N action gimbal");}
    }else{
        L.push_back("Classic controls (1.3.2)");
        line(A_LOCK,"Follow");line(A_FOLLOW,"Watch");line(A_LINE,"Centerline");line(A_ZERO,"Reset follow offset");line(A_BOOST,"Boost");line(A_RIDER_PREV,"Previous rider");line(A_RIDER_NEXT,"Next rider");
        line(A_CINEMA_PAD,"Camera control");line(A_SELECT,"Select (tap view, hold land here)");
        if(pad)L.push_back("Quick Menu:  R3 + Select / F6 hold");
    }
    if(keys)L.push_back("Quick Menu:  F6 hold or your own key (More > Controller)");
    if(pad)L.push_back("Emergency hover: LB + RB (acro)");
    return L;
}

// ---- layout (the renderer uses this; tools/qmenu_test.cpp checks it for many sizes) ----
struct Layout{float x=0,y=0,w=0,h=0,row=0,font=0,pad=0;int rows=0;};
inline Layout layout(float W,float H,float scale=1.f){
    Layout L;const float u=H/1080.f*scale;L.font=std::clamp(24*u,13.f,64.f);L.row=L.font*1.55f;L.pad=14*u;
    L.w=std::clamp(460*u,260.f,W*.46f);L.x=24*u;L.h=H*.76f;L.y=H*.12f;
    L.rows=std::max(3,int((L.h-L.pad*2-L.row*5.3f)/L.row));   // (alpha.6.1: two more lines at the bottom for the full description of the highlighted row)
    return L;}
// cut a label to a width, "..." at the end (width callback: pixels of a string)
template<class W>inline std::string fit(const std::string& s,float maxW,W width){if(width(s)<=maxW)return s;std::string t=s;while(!t.empty()&&width(t+"...")>maxW)t.pop_back();return t+"...";}
}
