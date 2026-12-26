#pragma once
// Tunable camera parameters with presets, shown in MXB-UI's plugin settings (F8).
// Uses Poll() (no callback): the core is hot-reloaded, a callback would pin a stale module.
#include "mxbui_plugin_api.h"
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <commdlg.h>
#include "i18n.h"      // tr(): the English text is the key of lang\<code>.json (docs/I18N.md)
#include "rtmodel.h"   // global namespace rtmodel (must come before namespace tune)
#include "cfg.h"        // settings file: parse, migration, backup, atomic write
#include "shots.h"      // Broadcast / Hybrid FPV
#include "ctl_presets.h" // Precise / Standard / Aggressive controller response
#include <algorithm>
namespace tune {
struct P{const char* id;const char* label;const char* page;float v,mn,mx,st;const char* fmt;float def[3];bool keep;};   // keep: not part of the presets
// def: Smooth, Balanced, Aggressive
static P ps[]={
 {"dist","Follow distance","follow",1,.5f,3,.05f,"%.2fx",{1.1f,1.f,.95f}},   // x 4.6 m (alpha.6.1: up to 3 for a 12 m Broadcast)
 {"height","Follow height","follow",1.25f,.5f,6,.05f,"%.2f m",{1.3f,1.25f,1.f}},
 {"chase","Catch-up strength","follow",3.4f,1,8,.1f,"%.1f",{2.9f,3.4f,4.2f}},
 {"accel","Acceleration","follow",10.5f,2,20,.5f,"%.1f",{9,10.5f,13}},
 {"maxspeed","Max speed","follow",75,20,100,5,"%.0f m/s",{65,75,85}},
 {"anticip","Corner anticipation (Dynamic)","follow",1,0,2,.05f,"%.2f",{.85f,1,1.2f}},
 {"orbit","Orbit angle in corners (Dynamic)","follow",65,0,120,5,"%.0f deg",{50,65,80}},
 {"swing","Corner swing-out (Consistent)","follow",0,0,100,5,"%.0f %%",{0,0,0}},   // alpha.6.1: how far the drone swings to the outside of a corner in the Consistent style (0 = straight behind; Classic Chase 60 %, Broadcast 40 %)
 {"jumpclimb","Climb before jumps (Dynamic)","jumps",1.2f,0,3,.1f,"%.1f m",{1.4f,1.2f,1.f}},
 {"airh","Airborne height (both styles)","jumps",1.6f,.5f,3,.1f,"%.1f m",{1.8f,1.6f,1.4f}},
 {"jumpreact","Jump reaction (Dynamic)","jumps",.45f,.1f,1.2f,.05f,"%.2f s",{.55f,.45f,.35f}},
 {"lookresp","Look response","look",.06f,.01f,.5f,.01f,"%.2f s",{.08f,.06f,.03f}},
 {"locksmooth","Lock smoothing","look",.22f,.05f,.8f,.01f,"%.2f s",{.32f,.22f,.14f}},
 {"bank","Share of bike lean","look",.20f,0,1,.05f,"%.2f",{.2f,.20f,.35f}},
 {"manual","Free flight speed","free",18,5,60,1,"%.0f m/s",{12,18,25}},
 {"boost","Boost speed","free",45,10,120,5,"%.0f m/s",{35,45,60}},
 // Acro / Angle flight (acro.h): kept as set, not part of the camera presets
 {"crate","Centre rate (small stick)","acro",200,30,500,10,"%.0f deg/s",{200,200,200},true},
 {"rate","Max rate (full stick)","acro",670,200,1500,10,"%.0f deg/s",{670,670,670},true},
 {"ycrate","Yaw centre rate","acro",180,30,500,10,"%.0f deg/s",{180,180,180},true},
 {"yawrate","Yaw max rate","acro",450,100,1000,10,"%.0f deg/s",{450,450,450},true},
 {"expo","Expo (soft centre)","acro",.35f,0,.95f,.05f,"%.2f",{.35f,.35f,.35f},true},
 {"thrmid","Throttle mid","acro",.35f,.1f,.9f,.01f,"%.2f",{.35f,.35f,.35f},true},
 {"threxpo","Throttle expo","acro",0,0,1,.05f,"%.2f",{0,0,0},true},
 {"uptilt","Camera uptilt","acro",25,-30,60,1,"%.0f deg",{25,25,25},true},
 {"pan","Camera pan (calculated, read only)","hidden",0,-120,120,1,"%+.0f deg",{0,0,0},true},
 {"cinema","Cinema drone mode (G / R3 + Y)","hidden",0,0,1,1,"%.0f",{0,0,0},true},
 {"atilt","Action cam tilt","acro",35,-30,60,1,"%.0f deg",{35,35,35},true},
 {"tdh","Top Down height","acro",8,3,40,1,"%.0f m",{8,8,8},true},
 {"twr","Thrust / weight","acro",5,2,10,.5f,"%.1f",{5,5,5},true},
 {"adrag","Air drag","acro",1,.3f,2,.05f,"%.2fx",{1,1,1},true},
 {"maxtilt","Angle / Horizon: max tilt","acro",55,20,80,1,"%.0f deg",{55,55,55},true},
 {"trainer","Acro Trainer: tilt limit","acro",35,10,80,1,"%.0f deg",{35,35,35},true},
 {"range","Range beyond the track (signal lost)","acro",150,30,800,10,"%.0f m",{150,150,150},true},
 {"landh","Landing height (fine tune)","acro",0,-10,15,1,"%+.0f cm",{0,0,0},true},
 // 1.4 (cfg_ver 2): stored now, used by later milestones (no effect yet). cc_manual mirrors "cinema" (1.3.2 stays the live switch).
 {"ctrl_scheme","Control scheme","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // alpha.5: 0 Modern (default), 1 Classic
 {"tl_track_manual","Target Lock tracking, manual flight","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // 1 Horizontal Only (default), 0 Full Tracking
 {"tl_track_auto","Target Lock tracking, Follow / Watch","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // 0 Full Tracking (default), 1 Horizontal Only
 {"tl_move","Movement, manual Target Lock","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // 0 Subject Relative (Modern default), 1 alpha.4 reference
 {"follow_style","Follow style","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // 0 Consistent (default), 1 Dynamic
 {"cc_manual","Camera control, manual flight","hidden",0,0,2,1,"%.0f",{0,0,0},true},
 {"cc_auto","Camera control, Watch / Follow","hidden",2,0,2,1,"%.0f",{2,2,2},true},
 {"body_heading","Body heading","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // 0 Movement Direction, 1 Heading Lock (alpha.3: in use, choice on the Free page)
 {"return_manual","Return behavior, manual (alpha.2, unused)","hidden",0,0,2,1,"%.0f",{0,0,0},true},   // stored by alpha.2 / alpha.3, never in effect; kept so the file round-trips (the six ret_* keys below replace them)
 {"return_auto","Return behavior, autopilot (alpha.2, unused)","hidden",1,0,2,1,"%.0f",{1,1,1},true},
 {"return_delay","Return delay","cam",1,0,5,.1f,"%.1f s",{1,1,1},true},
 {"return_speed","Return speed","cam",60,10,360,5,"%.0f deg/s",{60,60,60},true},
 {"pan_speed","Pan speed","cam",90,10,360,5,"%.0f deg/s",{90,90,90},true},
 {"tilt_speed","Tilt speed (Follow / Watch and framing)","cam",90,10,360,5,"%.0f deg/s",{90,90,90},true},
 {"horizon_lock","Horizon lock (alpha.2, unused)","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // stored by alpha.2 / alpha.3 as an inactive default; the hz_* values below replace it and never read it
 {"action_gimbal","Action camera gimbal","cam",0,0,1,1,"%.0f",{0,0,0},true},
 {"key_menu","Quick Menu key (0 = none)","hidden",0,0,255,1,"%.0f",{0,0,0},true},
 // 1.4 alpha.5e: altitude control, vertical camera tracking, independent manual repositioning, smooth rider switching, coordinated shot presets
 {"alt_ctrl","Altitude control","hidden",1,0,2,1,"%.0f",{1,1,1},true},   // 0 Stable, 1 Terrain Follow (default), 2 Dynamic (the 1.3.2 / alpha.4 height behaviour)
 {"vtrack","Vertical camera tracking","man",100,0,100,5,"%.0f %%",{100,100,100},true},
 {"man_indep","Independent manual repositioning","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // 0 = the alpha.5c sideways offset through the position spring
 {"man_orbit","Manual orbit speed","man",90,10,360,5,"%.0f deg/s",{90,90,90},true},
 {"man_orbit_acc","Orbit acceleration","man",270,30,1000,10,"%.0f deg/s2",{270,270,270},true},
 {"man_dist","Distance speed","man",8,1,30,.5f,"%.1f m/s",{8,8,8},true},
 {"man_up","Height speed","man",6,1,20,.5f,"%.1f m/s",{6,6,6},true},
 {"man_boost","Repositioning boost (L3)","man",2,1,4,.25f,"x%.2f",{2,2,2},true},
 {"man_toggle","Boost: toggle instead of hold","hidden",0,0,1,1,"%.0f",{0,0,0},true},
 {"sw_smooth","Rider switch: smooth physical","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // 1 the drone flies to the new rider with bounded speed / acceleration / jerk (switch_plan.h), 0 the alpha.5c approach
 {"shot_preset","Follow preset","hidden",0,0,3,1,"%.0f",{0,0,0},true},   // 0 Custom, 1 Broadcast, 2 Hybrid FPV, 3 Classic Chase (shots.h)
 // 1.4 alpha.5f: controller calibration, accessibility, presets (input_core.h Cal; all keep, the values below are the 1.3.2 behaviour)
 {"dz_l","Left stick dead zone (flight)","ctl",17,0,60,1,"%.0f %%",{17,17,17},true},
 {"dz_r","Right stick dead zone (flight)","ctl",17,0,60,1,"%.0f %%",{17,17,17},true},
 {"dz_t","Trigger dead zone (of 255)","ctl",12,0,100,1,"%.0f",{12,12,12},true},
 {"in_sens","Stick sensitivity (flight)","ctl",100,25,250,5,"%.0f %%",{100,100,100},true},
 {"in_curve","Stick curve: soft centre (flight)","ctl",65,0,95,5,"%.0f %%",{65,65,65},true},
 {"cam_sens","Camera sensitivity (pan / tilt speed)","ctl",100,20,250,5,"%.0f %%",{100,100,100},true},
 {"ac_dz","Acro stick dead zone","ctl",5,0,50,1,"%.0f %%",{5,5,5},true},
 {"yaw_sens","Acro yaw sensitivity","ctl",100,20,250,5,"%.0f %%",{100,100,100},true},
 {"hold_k","Hold duration (Select / R3 / F6)","ctl",100,40,300,10,"%.0f %%",{100,100,100},true},
 {"step_zoom","Zoom in steps (one step per press)","hidden",0,0,1,1,"%.0f",{0,0,0},true},
 {"swap_sticks","Swap left and right stick (not in Acro)","hidden",0,0,1,1,"%.0f",{0,0,0},true},
 {"ctrl_profile","Control profile","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // 0 Standard (the control scheme), 1 Single Stick Broadcasting (runs on the Modern layer)
 {"menu_tap","Select tap opens the Quick Menu","hidden",0,0,1,1,"%.0f",{0,0,0},true},
 {"in_diag","Controller preview on the OSD","hidden",0,0,1,1,"%.0f",{0,0,0},true},
 {"ctl_preset","Controller response","hidden",1,0,3,1,"%.0f",{1,1,1},true},   // 0 Precise, 1 Standard, 2 Aggressive, 3 Custom
 {"hint_mode","OSD control hints","hidden",1,0,3,1,"%.0f",{1,1,1},true},   // alpha.5d: 0 Minimal, 1 Contextual (default), 2 Extended, 3 Off (alpha.6.1 names: Compact, Full, Full + list, Off - the values keep their meaning)
 {"show_menu","Show the drone in the main menu","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // alpha.7.2-led.2: turntable panel in the main menu (osd.h menuShowroom)
 // page "showroom": sliders of F8 > Drone design (written there by hand) and of the drone's own Settings > Drone design
 {"show_x","Menu drone: left / right","showroom",0,-150,150,5,"%+.0f cm",{0,0,0},true},   // alpha.7.2-led.15: shift of the menu drone in the menu scene (showroom.h): world X, height, world Z
 {"show_y","Menu drone: height","showroom",0,-100,150,5,"%+.0f cm",{0,0,0},true},
 {"show_z","Menu drone: forward / back","showroom",0,-150,150,5,"%+.0f cm",{0,0,0},true},
 {"show_motion","Menu drone: motion","showroom",0,0,2,1,"%.0f",{0,0,0},true},   // 0 Hover, 1 Still, 2 Tricks (showroom.h); the drone is always shown at its true 1:1 size
 {"glow_size","LED glow: size","showroom",100,0,300,10,"%.0f %%",{100,100,100},true},   // alpha.7.2-led.21: halo around lit emissive LEDs (parametric_draw.h), 0 = off
 {"glow_str","LED glow: strength","showroom",100,0,200,10,"%.0f %%",{100,100,100},true},
 {"mb_on","Motion blur","showroom",0,0,1,1,"%.0f",{0,0,0},true},   // camera motion blur (blur.h), off by default
 {"mb_strength","Motion blur: strength","showroom",1,0,5,.1f,"%.1fx",{1,1,1},true},
 {"mb_shutter","Motion blur: shutter angle","showroom",180,0,720,10,"%.0f deg",{180,180,180},true},
 {"show_ride","Show the drone beside my rider","hidden",0,0,1,1,"%.0f",{0,0,0},true},   // alpha.7.2-led.2: hovering next to the own bike while riding with the game camera (showroom.h)
 {"osd_telem","HUD: telemetry","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // alpha.6.1: the value cells of the bottom panel
 {"osd_rider","HUD: rider information","hidden",1,0,1,1,"%.0f",{1,1,1},true},   // alpha.6.1: the rider plate
 // 1.4 alpha.4: camera control. Limits, return behaviour per context (0 Hold, 1 Spring, 2 Smooth Return), horizon stabilization in percent.
 {"pan_limit","Free Look pan limit","cam",45,15,90,5,"+-%.0f deg",{45,45,45},true},
 {"lock_limit","Target Lock pan limit","cam",90,15,120,5,"+-%.0f deg",{90,90,90},true},
 {"ret_stab_free","Return: Stabilized, Free Look","hidden",0,0,2,1,"%.0f",{0,0,0},true},
 {"ret_stab_lock","Return: Stabilized, Target Lock framing","hidden",0,0,2,1,"%.0f",{0,0,0},true},
 {"ret_follow_free","Return: Follow, Free Look","hidden",2,0,2,1,"%.0f",{2,2,2},true},
 {"ret_follow_lock","Return: Follow, Target Lock framing","hidden",2,0,2,1,"%.0f",{2,2,2},true},
 {"ret_watch_free","Return: Watch, Free Look","hidden",0,0,2,1,"%.0f",{0,0,0},true},
 {"ret_watch_lock","Return: Watch, Target Lock framing","hidden",0,0,2,1,"%.0f",{0,0,0},true},
 {"hz_stab","Horizon: Stabilized FPV","cam",50,0,100,5,"%.0f %%",{50,50,50},true},    // defaults of a NEW profile; a settings file without these keys gets 0 (the look it had) in load()
 {"hz_follow","Horizon: Follow FPV","cam",50,0,100,5,"%.0f %%",{50,50,50},true},
 {"hz_watch","Horizon: Watch FPV","cam",100,0,100,5,"%.0f %%",{100,100,100},true},
 {"hz_action","Horizon: Action camera","cam",0,0,100,5,"%.0f %%",{0,0,0},true},
 {"hz_acro","Horizon: Acro FPV","cam",0,0,100,5,"%.0f %%",{0,0,0},true},
};
static const char* presetNames[]={TRK("Smooth"),TRK("Balanced"),TRK("Aggressive"),TRK("Custom")};
static int preset=1;
// Drone sound (buzz.h): outside the presets, kept as set.
static bool soundOn=true;static float soundVol=.35f;
static bool onlineOn=false;static std::string onlineMsg="Off.";static std::string published="Off.";   // Online (online.h): the player's consent, status line
// Flight mode (LB / RB, Z / X): 0 Cinematic (the smooth free flight), 1 Acro, 2 Angle.
// Throttle input for Acro / Angle: 0 right trigger, 1 left stick (centre 50 %), 2 left stick (centre = hover).
static int fmode=0,thrIn=2;static int infoSeen;   // infoSeen: the "controls changed" info was shown up to this version code (131 = 1.3.1)
// Pad layout for Acro / Angle: 0 Game (LS pitch / roll like moving, RS X yaw, RT / LT up / down around hover),
// 1 Mode 2 (FPV radio: LS throttle / yaw, RS pitch / roll). invPitch: stick up = nose up.
static int layout=0;static bool invPitch=false;
// Flight controller modifiers (Acro family): Air Mode (full control at zero throttle),
// Altitude Hold (throttle = climb / sink rate), Turtle (upside down on the ground: the
// sticks flip it, instead of turning upright by itself).
static bool airMode=true,altHold=false,turtle=false;
static bool osdOn=true;   // pilot OSD (osd.h)
// Pilot level: a recommended set-up per experience (flight mode, assists, rates,
// camera); 5 = Custom (anything changed by hand).
static int pilot=5;
// Drone design (model.h; meant to travel with the drone once there is a relay):
// colours from one palette, accessories.
static bool designPage;   // the F8 page "Drone design" is shown: live preview (osd.h)
static bool ctlPage;      // the F8 page "Controller" is shown: live controller preview (osd.h)
static int dFrame=0,dAccent=2,dProps=0,dTpu=0,dAnt=2,dCam=1;
static const char* colNames="[\"Carbon black\",\"White\",\"Red\",\"Orange\",\"Yellow\",\"Green\",\"Blue\",\"Purple\",\"Pink\",\"Gunmetal\"]";
static const float palette[10][3]={{.045f,.045f,.05f},{.78f,.78f,.8f},{.6f,.05f,.04f},{.85f,.3f,.02f},{.85f,.65f,.03f},{.1f,.55f,.08f},{.04f,.18f,.7f},{.35f,.08f,.6f},{.85f,.15f,.45f},{.2f,.21f,.23f}};
struct DOpt{const char* id;int* v;int n;};
static DOpt dopts[]={{"d_frame",&dFrame,10},{"d_accent",&dAccent,10},{"d_props",&dProps,10},{"d_tpu",&dTpu,10},{"d_ant",&dAnt,4},{"d_cam",&dCam,3}};
static const char* pilotNotes[]={
 "Never flown a drone. ANGLE mode with Altitude Hold: the stick tilts the quad and it levels itself when you let go, the height holds by itself, it cannot flip. Camera looks almost straight ahead. Learn: hovering, flying forward, turning, landing.",
 "Can fly Angle. ACRO TRAINER: the stick now turns the quad and it stays tilted when you let go - like real acro - but it cannot tilt further than 35 deg and never goes upside down. You control the height yourself. Learn: holding a tilt, coordinated turns with yaw.",
 "Comfortable with the trainer. HORIZON: levels itself near the centre like Angle, but full stick flips and rolls. Rates are calmer than full acro. Learn: first flips and rolls, following riders.",
 "Real ACRO: nothing levels itself, the stick sets how fast it rotates, everything is possible. Standard racing rates and a 25 deg camera. L1 + R1 still hovers it if you get lost.",
 "ACRO with fast freestyle rates (900 deg/s at full stick) and a 30 deg camera for fast flight. For pilots who already fly acro.",
 "Custom: your own set-up. Pick a level above to load a recommended one."};
static const char* modeNotes[]={
 "Stabilized: the smooth camera drone of this plugin (no real flight physics). Best for filming riders.",
 "Acro: the stick sets the rotation speed; let go and the quad keeps its angle. No self-levelling, flips possible. The real FPV way.",
 "Angle: the stick sets the tilt; let go and it levels itself. No flips. The easiest mode.",
 "Horizon: like Angle near the centre (levels itself), but at full stick it rotates freely and flips.",
 "Acro Trainer: Acro feel, but the tilt is limited and it never goes upside down. The step from Angle to Acro."};
struct Level{int mode;bool alt;float crate,rate,ycrate,yrate,expo,uptilt,maxtilt,trainer;};
static const Level levels[5]={
 {2,true ,120,400,100,250,.40f,10,35,35},
 {4,false,150,450,130,300,.40f,15,45,35},
 {3,false,170,560,150,350,.35f,20,50,40},
 {1,false,200,670,180,450,.35f,25,55,35},
 {1,false,220,900,200,500,.30f,30,55,35}};
static const char* fmodeNames[]={"Stabilized","Acro","Angle","Horizon","Acro Trainer"};   // (log lines only: the F8 texts are in json())
static constexpr int NMODES=5;
// Custom: the pilot's own acro set-up from F8 (mode, assists, rates, camera), kept
// apart so LB / RB can step to the plain modes and back to CUSTOM without losing it.
static bool haveCustom,customOn;static int cMode=1;static bool cAlt,cAir=true;static float cVal[64];
inline float g(const char* id){for(auto&p:ps)if(!strcmp(p.id,id))return p.v;return 0;}
static fs::path file;
static const MXBUI_Api* ui;static int handle;
// alpha.7.2-led.19: the drone button in MXB-UI's main menu bar (API 5): menufocus.h reads what the events left here
static volatile int barPress;static volatile int barMenu=-1,barPage=-1;static bool barFocus;   // barFocus: the button is shown pressed (menufocus.h)
static std::vector<std::string> extraLines;   // keys of a newer plugin version: kept and written back
static bool cfgWriteBlocked;                   // an old-format file could not be backed up: it stays as it is (no save)
static void save(){
    if(cfgWriteBlocked)return;
    std::string o;auto P=[&](const char* fmt,auto... a){char b[640];snprintf(b,sizeof b,fmt,a...);o+=b;};
    P("preset=%d\nsound_on=%d\nsound_vol=%g\nfmode=%d\nthr_in=%d\nlayout=%d\ninv_pitch=%d\nair_mode=%d\nalt_hold=%d\nturtle=%d\nosd=%d\npilot=%d\nd_frame=%d\nd_accent=%d\nd_props=%d\nd_tpu=%d\nd_ant=%d\nd_cam=%d\n",preset,int(soundOn),soundVol,fmode,thrIn,layout,int(invPitch),int(airMode),int(altHold),int(turtle),int(osdOn),pilot,dFrame,dAccent,dProps,dTpu,dAnt,dCam);
    for(auto&p:ps){if(!strcmp(p.id,"cinema"))P("cinema=%d\n",g("cc_manual")>.5f?1:0);else P("%s=%g\n",p.id,p.v);}   // (cc_manual is the live camera control; cinema mirrors it - on for Free Look and Target Lock - for a downgrade to 1.3.2)
    P("online=%d\ninfo_seen=%d\n",int(onlineOn),infoSeen);
    P("c_have=%d\nc_on=%d\nc_fmode=%d\nc_alt=%d\nc_air=%d\n",int(haveCustom),int(customOn),cMode,int(cAlt),int(cAir));
    {int i=0;for(auto&p:ps){if(!strcmp(p.page,"acro")&&i<64)P("c_%s=%g\n",p.id,cVal[i]);i++;}}
    P("cfg_ver=%d\n",cfg::VERSION);
    for(auto& l:extraLines)o+=l+"\n";
    if(!cfg::writeAtomic(file,o)){static ULONGLONG nextNote;auto now=GetTickCount64();   // (read-only file, folder not writable, disk full: say so every 30 s at most; the old file stays)
        if(now>=nextNote){nextNote=now+30000;fx::note("settings: could not write %ls (file read-only or folder not writable?) - the existing file is left as it is\n",file.c_str());}}
}
static void snapCustom(){haveCustom=true;if(fmode>0)cMode=fmode;cAlt=altHold;cAir=airMode;int i=0;for(auto&p:ps){if(i<64)cVal[i]=p.v;i++;}}
static void loadCustom(){fmode=cMode;altHold=cAlt;airMode=cAir;int i=0;for(auto&p:ps){if(!strcmp(p.page,"acro")&&i<64)p.v=std::clamp(cVal[i],p.mn,p.mx);i++;}}
static void setP(const char* id,float v){for(auto&p:ps)if(!strcmp(p.id,id))p.v=std::clamp(v,p.mn,p.mx);}
static void applyPilot(int k){
    pilot=std::clamp(k,0,5);if(pilot>4)return;auto& L=levels[pilot];
    fmode=L.mode;altHold=L.alt;airMode=true;
    setP("crate",L.crate);setP("rate",L.rate);setP("ycrate",L.ycrate);setP("yawrate",L.yrate);setP("expo",L.expo);
    setP("uptilt",L.uptilt);setP("maxtilt",L.maxtilt);setP("trainer",L.trainer);
}
// Both F8 and the drone menu use the same reset policy.
static void applyShot(int k);
static void apply(int k){preset=k;if(k<3){setP("shot_preset",0);for(auto&p:ps)if(!p.keep)p.v=p.def[k];}}
static void resetPreset(){
    const int shot=int(g("shot_preset")+.5f);
    if(shot>0&&shot<shots::COUNT)applyShot(shot);
    else apply(preset<3?preset:1);
}
static void resetAcroPage(){
    for(auto& p:ps)if(!strcmp(p.page,"acro"))p.v=p.def[1];
    pilot=5;
    // Expo and tilt also belong to the controller profile. Keep its label if still accurate.
    int n;const auto* t=ctlp::table(int(g("ctl_preset")),n);
    if(t)for(int i=0;i<n;++i)if(g(t[i].key)!=t[i].v){setP("ctl_preset",ctlp::CUSTOM);break;}
}
static void applyShot(int k){   // alpha.5e: Broadcast / Hybrid FPV (shots.h); everything not listed stays as the pilot set it
    int n;const shots::KV* t=shots::table(k,n);if(!t)return;
    for(int i=0;i<n;i++)setP(t[i].key,t[i].v);
    setP("shot_preset",float(k));preset=3;if(k!=shots::CLASSIC){fmode=0;pilot=5;}}   // (Classic Chase only sets the follower values: the flight mode and the pilot level stay)
static void applyCtl(int k){   // alpha.5f: controller response preset (ctl_presets.h); Custom keeps the values
    int n;const ctlp::KV* t=ctlp::table(k,n);
    if(t){bool diff=false;for(int i=0;i<n;i++){for(auto&p:ps)if(!strcmp(p.id,t[i].key)&&fabsf(p.v-t[i].v)>1e-4f)diff=true;setP(t[i].key,t[i].v);}if(diff)pilot=5;}
    setP("ctl_preset",float(k));}
// Is this key one the plugin handles itself? (everything else in the file belongs to another version and is kept)
static bool knownKey(const char* k){
    static const char* fixed[]={"preset","online","info_seen","sound_on","sound_vol","fmode","air_mode","alt_hold","turtle","osd","pilot","thr_in","layout","inv_pitch",
        "c_have","c_on","c_fmode","c_alt","c_air"};
    for(auto f:fixed)if(!strcmp(k,f))return true;
    for(auto& o:dopts)if(!strcmp(k,o.id))return true;
    for(auto& p:ps){if(!strcmp(p.id,k))return true;if(!strncmp(k,"c_",2)&&!strcmp(p.id,k+2))return true;}
    return false;
}
static void load(const fs::path& root){
    file=root/L"fpvdrone_settings8.ini";apply(1);extraLines.clear();cfgWriteBlocked=false;
    std::string text;
    // The file is only ever written over when it was read completely: a missing file is a new user; a file that exists but cannot be opened /
    // read completely, is too large, or comes from a NEWER plugin is left exactly as it is (defaults for this session, no save).
    const auto rs=cfg::readFile(file,text);bool existed=rs!=cfg::ReadStatus::Missing;
    if(rs!=cfg::ReadStatus::Ok&&rs!=cfg::ReadStatus::Missing){cfgWriteBlocked=true;
        fx::note("settings: %ls exists but could not be read (%s) - defaults for this session, the file is NOT touched\n",file.c_str(),rs==cfg::ReadStatus::TooLarge?"too large":rs==cfg::ReadStatus::ReadFailed?"read error":"cannot open");}
    auto doc=cfg::parse(text);
    auto mig=cfg::migrate(doc,existed);
    if(mig.future){cfgWriteBlocked=true;fx::note("settings: %ls has format %d, newer than %d - read only, not rewritten\n",file.c_str(),mig.from,cfg::VERSION);}
    if(mig.migrated){   // a file of an older format: copy it once before the first write of the new format (1.3.x: .bak_1_3_2, alpha.2-4: .bak_alpha4), then bring it up to date
        bool ok=cfg::backupOnce(file,mig.from<2?".bak_1_3_2":mig.from<3?".bak_alpha4":".bak_alpha5");
        fx::note("settings: migrating %ls from format %d to %d (backup %s)\n",file.c_str(),mig.from,cfg::VERSION,ok?"ok":"FAILED, file left as it is");
        if(!ok)cfgWriteBlocked=true;}
    for(auto& ln:doc.lines){
        const char* k=ln.key.c_str();float v;
        if(!cfg::number(ln.val,v))continue;   // (not a number: ignored, as before)
        {if(!strcmp(k,"preset"))preset=int(v);else if(!strcmp(k,"online"))onlineOn=v!=0;else if(!strcmp(k,"info_seen"))infoSeen=int(v);else if(!strcmp(k,"sound_on"))soundOn=v!=0;else if(!strcmp(k,"sound_vol"))soundVol=std::clamp(v,0.f,1.f);else if(!strcmp(k,"fmode"))fmode=std::clamp(int(v),0,NMODES-1);else if(!strcmp(k,"air_mode"))airMode=v!=0;else if(!strcmp(k,"alt_hold"))altHold=v!=0;else if(!strcmp(k,"turtle"))turtle=v!=0;else if(!strcmp(k,"osd"))osdOn=v!=0;else if(!strcmp(k,"pilot"))pilot=std::clamp(int(v),0,5);else if(!strncmp(k,"d_",2)){for(auto& o:dopts)if(!strcmp(o.id,k))*o.v=std::clamp(int(v),0,o.n-1);}else if(!strcmp(k,"thr_in"))thrIn=std::clamp(int(v),0,2);else if(!strcmp(k,"layout"))layout=std::clamp(int(v),0,1);else if(!strcmp(k,"inv_pitch"))invPitch=v!=0;
            else if(!strcmp(k,"c_have"))haveCustom=v!=0;else if(!strcmp(k,"c_on"))customOn=v!=0;else if(!strcmp(k,"c_fmode"))cMode=std::clamp(int(v),1,NMODES-1);
            else if(!strcmp(k,"c_alt"))cAlt=v!=0;else if(!strcmp(k,"c_air"))cAir=v!=0;
            else if(!strncmp(k,"c_",2)){int i=0;for(auto&p:ps){if(i<64&&!strcmp(p.id,k+2))cVal[i]=v;i++;}}
            else for(auto&p:ps)if(!strcmp(p.id,k))p.v=std::clamp(v,p.mn,p.mx);}}
    // cc_manual is the live camera control (0 Fixed, 1 Free Look, 2 Target Lock); the migration has derived it from a 1.3.2 `cinema` switch. cinema just mirrors it.
    if(!cfg::find(doc,"cc_manual")&&cfg::find(doc,"cinema"))setP("cc_manual",g("cinema")>.5f?1.f:0.f);
    setP("cinema",g("cc_manual")>.5f?1.f:0.f);
    // horizon stabilization (alpha.4): a profile that already exists keeps the look it had (0 %); the suggested values are for new profiles only. The old inactive horizon_lock is never read as a request.
    if(existed)for(auto id:{"hz_stab","hz_follow","hz_watch","hz_action","hz_acro"})if(!cfg::find(doc,id))setP(id,cfg::horizonDefault(true,false,0.f));
    extraLines=cfg::unknown(doc,knownKey);
    if(!existed){infoSeen=131;applyShot(shots::CLASSIC);setP("action_gimbal",1.f);}   // (new profile: the Action camera follows the rider by itself; an existing profile keeps its choice, "Action (body fixed)" shows a fixed GoPro)
      // no settings yet = a new user: F6 starts Follow, Classic Chase (alpha.6.1). An existing profile keeps every value it has
    if(pilot==5&&!haveCustom&&fmode>0){snapCustom();customOn=true;}   // an existing own set-up becomes CUSTOM
}
#include "share.h"
// Export / import of a page: the code goes to the clipboard and to fpvdrone_export_<page>.txt
// (next to the settings); import reads the clipboard, else fpvdrone_import.txt.
static std::string ioMsg,ioPage;static int ioSeq=0;   // ioSeq: counts the messages (the Quick Menu shows a new one)
static void setMsg(std::string m){for(auto&c:m)if(c=='"'||c=='\\'||(unsigned char)c<32)c='\'';if(m.size()>600){size_t n=600;while(n>0&&((unsigned char)m[n]&0xC0)==0x80)n--;m.resize(n);}ioMsg=m;ioSeq++;}   // (whole UTF-8 characters: a translation is longer than the English text)
static bool clipPut(const std::string& s){
    if(!OpenClipboard(nullptr))return false;EmptyClipboard();bool ok=false;
    if(HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,s.size()+1)){if(auto p=(char*)GlobalLock(h)){memcpy(p,s.c_str(),s.size()+1);GlobalUnlock(h);
        if(SetClipboardData(CF_TEXT,h))ok=true;}if(!ok)GlobalFree(h);}
    CloseClipboard();return ok;}
static std::string clipGet(size_t cap=20000){
    std::string s;if(!OpenClipboard(nullptr))return s;
    if(HANDLE h=GetClipboardData(CF_TEXT)){if(auto p=(const char*)GlobalLock(h)){size_t n=GlobalSize(h);s.assign(p,strnlen(p,std::min<size_t>(n,cap)));GlobalUnlock(h);}}
    CloseClipboard();return s;}
static std::string readFile(const fs::path& f,size_t cap=20000){std::string s;if(auto h=_wfopen(f.c_str(),L"rb")){char b[512];size_t n;while(s.size()<cap&&(n=fread(b,1,sizeof b,h))>0)s.append(b,n);fclose(h);}return s;}
// ---- language (docs/I18N.md): MXB-UI tells its interface language ({"type":"lang","code":"de"}); lang\<code>.json next to the
// settings holds { "English text": "translation" }. The code is remembered in fpvdrone_lang.txt, so the OSD is right from the first
// frame of the next session and after a core reload (MXB-UI asks again only when the page loads). No file = English.
static unsigned langSentGen;   // generation of the language whose texts went to MXB-UI with the description (json() sends them once)
static fs::path langDir(){return file.parent_path()/L"lang";}
static fs::path langMemo(){return file.parent_path()/L"fpvdrone_lang.txt";}
static void setLanguage(const std::string& code,bool remember){
    std::string text;
    if(i18n::validCode(code)&&code!="en")text=readFile(langDir()/(std::wstring(code.begin(),code.end())+L".json"),512*1024);
    i18n::set(code,text);langSentGen=0;
    fx::note("language: %s (%u texts)\n",i18n::code().empty()?"en":i18n::code().c_str(),unsigned(i18n::count()));
    if(remember&&i18n::validCode(code)&&readFile(langMemo(),16)!=code){if(auto h=_wfopen(langMemo().c_str(),L"wb")){fwrite(code.data(),1,code.size(),h);fclose(h);}}
}
static void loadLanguage(){   // at start: the language of the last session (MXB-UI confirms or changes it when it connects)
    std::string c=readFile(langMemo(),16);while(!c.empty()&&(unsigned char)c.back()<=32)c.pop_back();
    if(i18n::validCode(c))setLanguage(c,false);
}
static void exportPage(const char* page){
    std::string code=shareExport(page);bool clip=clipPut(code);
    fs::path f=file.parent_path()/(std::wstring(L"fpvdrone_export_")+fs::path(page).wstring()+L".txt");bool wrote=false;
    if(auto h=_wfopen(f.c_str(),L"w")){fputs(code.c_str(),h);fputc('\n',h);fclose(h);wrote=true;}
    ioPage=page;std::string fn="fpvdrone_export_"+std::string(page)+".txt";
    setMsg(clip?(wrote?i18n::tr("Exported: copied to the clipboard; saved to {0} in the drone folder.",{fn}):i18n::tr("Exported: copied to the clipboard; the file could not be written."))
               :(wrote?i18n::tr("Exported: clipboard failed; saved to {0} in the drone folder.",{fn}):i18n::tr("Exported: clipboard failed; the file could not be written.")));}
static bool importPage(const char* page,bool fromFile){
    ShareResult r;
    if(!fromFile)r=shareImport(page,clipGet());
    else{const wchar_t* names[2]={L"fpvdrone_import.txt",nullptr};std::wstring ex=std::wstring(L"fpvdrone_export_")+fs::path(page).wstring()+L".txt";names[1]=ex.c_str();
        std::string t;int k=0;for(;k<2;k++){t=readFile(file.parent_path()/names[k]);if(t.find("FPVD1")!=std::string::npos)break;}
        r=k<2?shareImport(page,t):ShareResult{false,i18n::tr("No file with a code found: put it into the drone folder as fpvdrone_import.txt (Open folder).")};
        if(r.ok)r.msg=i18n::tr(k==0?"{0} (from fpvdrone_import.txt)":"{0} (from the export file)",{r.msg});}
    ioPage=page;setMsg(i18n::tr(r.ok?"Imported: {0}":"Not imported: {0}",{r.msg}));
    if(r.ok){const char* cam[]={"follow","jumps","look","free"};for(auto c:cam)if(!strcmp(c,page))preset=3;
        if(!strcmp(page,"acro"))pilot=5;
        if(pilot==5&&fmode>0)snapCustom();}
    return r.ok;}
// A drone made in MXB FPV Studio (fpv.mxb-mods.com): a parts list (JSON, format mxbfpv1) that replaces the
// built-in quad. The active one is kept as fpvdrone_model.json next to the settings and loaded at start.
static fs::path modelPath(){return file.parent_path()/L"fpvdrone_model.json";}
static void loadModelFile(){auto t=readFile(modelPath(),rtmodel::MAX_BYTES+1);if(t.empty())return;if(!rtmodel::set(t).ok)rtmodel::clear();}
static void applyModelText(const std::string& t,const std::string& src){
    rtmodel::Result r{false,i18n::tr("The file is empty or could not be read.")};
    if(!t.empty()){r=rtmodel::set(t);
        if(r.ok){if(auto h=_wfopen(modelPath().c_str(),L"wb")){fwrite(t.data(),1,t.size(),h);fclose(h);}
            r.msg=i18n::tr("{0}: {1} ({2}).",{rtmodel::cur.name.empty()?i18n::tr("Drone"):rtmodel::cur.name,r.msg,src});}}
    ioPage="design";setMsg(i18n::tr(r.ok?"Drone loaded - {0}":"Not loaded: {0}",{r.msg}));}
static void forgetSrc();static void rememberSrc(const std::wstring& p);
static void importModel(bool fromFile){
    forgetSrc();
    if(!fromFile){auto t=clipGet(rtmodel::MAX_BYTES);
        if(t.empty()){ioPage="design";setMsg(i18n::tr("Not loaded: the clipboard holds no drone file (use Load drone, or copy the file text from MXB FPV Studio)."));return;}
        applyModelText(t,i18n::tr("from the clipboard"));return;}
    applyModelText(readFile(file.parent_path()/L"fpvdrone_import_model.json",rtmodel::MAX_BYTES+1),i18n::tr("from fpvdrone_import_model.json"));}
// File dialogs (Load drone, import / export a settings page): they run on their own short-lived thread (a modal
// dialog on the game thread would freeze the game); tick() takes the result over.
// kind: 0 = open a drone file, 1 = open a settings code file for pickPage, 2 = save the settings code of pickPage.
static bool pendingChanged=false;   // a settings import finished in the dialog thread's result: tick() treats it as a change
static volatile LONG pickState=0;static std::wstring pickPath;static int pickKind=0;static char pickPage[16];
static DWORD WINAPI pickThread(LPVOID){
    wchar_t buf[MAX_PATH]{};OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=GetForegroundWindow();
    o.lpstrFile=buf;o.nMaxFile=MAX_PATH;bool ok;
    if(pickKind==0){o.lpstrFilter=L"MXB FPV Studio drone (*.json)\0*.json\0All files\0*.*\0";o.lpstrTitle=L"Choose a drone file from MXB FPV Studio";}
    else{o.lpstrFilter=L"Settings code (*.txt)\0*.txt\0All files\0*.*\0";o.lpstrTitle=pickKind==1?L"Choose a settings code file":L"Save this settings page as a file";}
    if(pickKind==2){std::wstring n=L"fpvdrone_";for(const char* c=pickPage;*c;c++)n+=wchar_t(*c);n+=L".txt";wcsncpy_s(buf,n.c_str(),_TRUNCATE);
        o.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT|OFN_HIDEREADONLY;o.lpstrDefExt=L"txt";ok=GetSaveFileNameW(&o)!=0;}
    else{o.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;ok=GetOpenFileNameW(&o)!=0;}
    if(ok)pickPath=buf;else pickPath.clear();
    InterlockedExchange(&pickState,2);return 0;}
static void startPick(int kind,const char* page){
    if(InterlockedCompareExchange(&pickState,1,0)!=0){ioPage=page&&*page?page:"design";setMsg(i18n::tr("The file dialog is already open (it may be behind the game window: Alt+Tab)."));return;}
    pickKind=kind;strncpy_s(pickPage,page?page:"",_TRUNCATE);ioPage=kind==0?"design":pickPage;
    HANDLE h=CreateThread(nullptr,0,pickThread,nullptr,0,nullptr);
    if(h)CloseHandle(h);else{InterlockedExchange(&pickState,0);setMsg(i18n::tr("Could not open the file dialog. Use the clipboard buttons instead."));return;}
    setMsg(i18n::tr("Choose the file in the dialog (if you do not see it, it is behind the game window: Alt+Tab)."));}
static bool takePick(){   // true when a result arrived and the page should be refreshed
    if(pickState!=2)return false;InterlockedExchange(&pickState,0);
    ioPage=pickKind==0?"design":pickPage;
    if(pickPath.empty()){setMsg(i18n::tr("No file chosen."));return true;}
    if(pickKind==0){applyModelText(readFile(pickPath,rtmodel::MAX_BYTES+1),i18n::tr("from the chosen file"));if(rtmodel::active&&rtmodel::curText==readFile(pickPath,rtmodel::MAX_BYTES+1))rememberSrc(pickPath);return true;}
    if(pickKind==1){auto r=shareImport(pickPage,readFile(pickPath));setMsg(i18n::tr(r.ok?"Imported: {0}":"Not imported: {0}",{r.msg}));
        if(r.ok){const char* cam[]={"follow","jumps","look","free"};for(auto c:cam)if(!strcmp(c,pickPage))preset=3;
            if(!strcmp(pickPage,"acro"))pilot=5;if(pilot==5&&fmode>0)snapCustom();pendingChanged=true;}
        return true;}
    bool wrote=false;if(auto h=_wfopen(pickPath.c_str(),L"w")){fputs(shareExport(pickPage).c_str(),h);fputc('\n',h);fclose(h);wrote=true;}
    setMsg(i18n::tr(wrote?"Saved the settings page to the chosen file.":"The file could not be written."));return true;}
// Live update: the file chosen with Load drone is remembered (fpvdrone_model.src). Every 2 s the plugin looks at it
// and at newer downloads of the same name next to it ("fpv-viper-5 (1).json" - a browser does not overwrite);
// a newer file with a valid, changed drone replaces the active one. Online then uploads it and the others see it.
static fs::path srcPath(){return file.parent_path()/L"fpvdrone_model.src";}
static bool modelReloaded=false;   // tick() refreshes the page
static std::wstring modelSrc;static FILETIME modelSrcTime{};static bool modelSrcLoaded=false;
static void rememberSrc(const std::wstring& p){
    modelSrc=p;WIN32_FILE_ATTRIBUTE_DATA a{};modelSrcTime=GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a)?a.ftLastWriteTime:FILETIME{};
    if(auto h=_wfopen(srcPath().c_str(),L"wb")){fwrite(p.data(),sizeof(wchar_t),p.size(),h);fclose(h);}}
static void forgetSrc(){modelSrc.clear();_wremove(srcPath().c_str());}
static void watchModel(){
    static ULONGLONG next;auto now=GetTickCount64();if(now<next)return;next=now+2000;
    if(!modelSrcLoaded){modelSrcLoaded=true;
        if(auto h=_wfopen(srcPath().c_str(),L"rb")){wchar_t b[MAX_PATH]{};size_t n=fread(b,sizeof(wchar_t),MAX_PATH-1,h);fclose(h);b[n]=0;
            modelSrc=b;WIN32_FILE_ATTRIBUTE_DATA a{};if(GetFileAttributesExW(b,GetFileExInfoStandard,&a))modelSrcTime=a.ftLastWriteTime;}}
    if(modelSrc.empty()||!rtmodel::active)return;
    fs::path p(modelSrc);std::wstring stem=p.stem().wstring();
    {auto k=stem.rfind(L" (");if(k!=std::wstring::npos&&!stem.empty()&&stem.back()==L')')stem.resize(k);}   // the original name
    std::wstring best;FILETIME bt=modelSrcTime;
    auto consider=[&](const std::wstring& f,const FILETIME& t){if(CompareFileTime(&t,&bt)>0){bt=t;best=f;}};
    WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW((p.parent_path()/(stem+L"*.json")).c_str(),&d);
    if(h!=INVALID_HANDLE_VALUE){do{if(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        std::wstring n=d.cFileName,s2=fs::path(n).stem().wstring();
        bool same=s2==stem||(s2.size()>stem.size()+3&&!s2.compare(0,stem.size(),stem)&&s2.compare(stem.size(),2,L" (")==0&&s2.back()==L')');
        if(same)consider((p.parent_path()/n).wstring(),d.ftLastWriteTime);}while(FindNextFileW(h,&d));FindClose(h);}
    if(best.empty())return;
    // (written just now: wait a moment so a download in progress is complete)
    {FILETIME ft;GetSystemTimeAsFileTime(&ft);ULARGE_INTEGER a,b;a.LowPart=ft.dwLowDateTime;a.HighPart=ft.dwHighDateTime;b.LowPart=bt.dwLowDateTime;b.HighPart=bt.dwHighDateTime;
     if(a.QuadPart>b.QuadPart&&a.QuadPart-b.QuadPart<10000000ULL)return;}
    modelSrcTime=bt;auto t=readFile(best,rtmodel::MAX_BYTES+1);
    if(t.empty()||t==rtmodel::curText)return;
    rtmodel::Model m;auto r=rtmodel::parse(t,m);if(!r.ok)return;   // (not a valid drone: the active one stays)
    {std::wstring fn=fs::path(best).filename().wstring();char u[400]{};WideCharToMultiByte(CP_UTF8,0,fn.c_str(),-1,u,sizeof u-1,nullptr,nullptr);
     applyModelText(t,i18n::tr("updated from {0}",{u}));}rememberSrc(best);
    modelReloaded=true;
    fx::note("design: drone file changed, reloaded\n");}
static void clearModel(){forgetSrc();rtmodel::clear();_wremove(modelPath().c_str());ioPage="design";setMsg(i18n::tr("Built-in quad restored."));}
static void openModelFolder(){
    std::wstring cmd=L"explorer.exe \""+file.parent_path().wstring()+L"\"";
    STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
    if(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
    ioPage="design";setMsg(i18n::tr("Opened the drone folder: put Studio drone files there if you like; Load drone (choose file) can pick them from anywhere."));}
static std::string modelItems(){
    std::string s=",{\"type\":\"heading\",\"label\":\"Studio drone\"}";
    std::string st=rtmodel::active?i18n::tr("Active: {0} ({1} parts). Its colours are set in Studio; the choices above only apply to the built-in quad.",{rtmodel::cur.name.empty()?i18n::tr("Studio drone"):rtmodel::cur.name,std::to_string(rtmodel::partCount(rtmodel::cur))}):i18n::tr("Built-in quad. Build a drone at fpv.mxb-mods.com, press Drone .json, then press Load drone here and choose the file. It replaces the built-in quad.");
    s+=",{\"type\":\"note\",\"text\":\""+st+"\"}";
    if(rtmodel::active&&!modelSrc.empty())s+=",{\"type\":\"note\",\"text\":\"Live: export the drone again from Studio (same name, same folder) and it is reloaded here within seconds.\"}";
    s+=",{\"type\":\"button\",\"id\":\"mdl_pick\",\"label\":\"Load drone (choose file)\"}";
    s+=",{\"type\":\"button\",\"id\":\"mdl_imp\",\"label\":\"Load drone (from clipboard)\"}";
    s+=",{\"type\":\"button\",\"id\":\"mdl_open\",\"label\":\"Open drone folder\"}";
    if(rtmodel::active)s+=",{\"type\":\"button\",\"id\":\"mdl_clear\",\"label\":\"Back to the built-in quad\"}";
    return s;}
// Opens the drone folder in Explorer (the export file selected if it exists).
static void openFolder(const char* page){
    fs::path f=file.parent_path()/(std::wstring(L"fpvdrone_export_")+fs::path(page).wstring()+L".txt");
    std::wstring cmd=fs::exists(f)?L"explorer.exe /select,\""+f.wstring()+L"\"":L"explorer.exe \""+file.parent_path().wstring()+L"\"";
    STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
    if(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
    ioPage=page;setMsg(i18n::tr("Opened the drone folder: fpvdrone_export_{0}.txt is the export, put a received code there as fpvdrone_import.txt.",{page}));}
// The share block at the end of a page: status line and the two buttons.
static std::string shareItems(const char* page,bool lead){
    std::string s=lead?",":"";
    s+="{\"type\":\"heading\",\"label\":\"Share this page\"}";
    if(ioPage==page&&!ioMsg.empty())s+=",{\"type\":\"note\",\"text\":\""+ioMsg+"\"}";
    else s+=",{\"type\":\"note\",\"text\":\"Export copies this page as a short text code (and saves it to a file) that you can send to someone. Import loads such a code from the clipboard or from a file you choose; values are checked and limited to the allowed range.\"}";
    s+=std::string(",{\"type\":\"button\",\"id\":\"exp_")+page+"\",\"label\":\"Export page (copy code)\"}";
    s+=std::string(",{\"type\":\"button\",\"id\":\"imp_")+page+"\",\"label\":\"Import page (from clipboard)\"}";
    s+=std::string(",{\"type\":\"button\",\"id\":\"impf_")+page+"\",\"label\":\"Import page (choose file)\"}";
    s+=std::string(",{\"type\":\"button\",\"id\":\"savf_")+page+"\",\"label\":\"Export page (save as file)\"}";
    s+=std::string(",{\"type\":\"button\",\"id\":\"opn_")+page+"\",\"label\":\"Open folder (export / import file)\"}";
    return s;}
// The online status line: "text" or "text\x1f<argument>" (online.h keeps the English text, the page shows the translation).
static std::string statusText(const std::string& st){auto k=st.find('\x1f');return k==std::string::npos?i18n::tr(st):i18n::tr(st.substr(0,k),{st.substr(k+1)});}
// "Reset this page to default" (F8 button rst_<page>, Quick Menu row rst_<page>): the values a new profile starts with, for one page only.
// ps[].v at start-up is that default (the follower values are the Classic Chase shot, as for a new profile).
static const std::vector<float> psInit=[]{std::vector<float> r;for(auto&p:ps)r.push_back(p.v);return r;}();
static bool resetPageKnown(const char* pg){for(auto k:{"follow","cam","acro","ctl","hud","design","online"})if(!strcmp(pg,k))return true;return false;}
static void resetPage(const char* pg){
    auto init=[&](const char* id){size_t i=0;for(auto&p:ps){if(!strcmp(p.id,id))p.v=psInit[i];i++;}};
    auto group=[&](const char* grp){size_t i=0;for(auto&p:ps){if(!strcmp(p.page,grp))p.v=psInit[i];i++;}};
    if(!strcmp(pg,"follow")){
        std::vector<float> keepV;for(auto&p:ps)keepV.push_back(p.v);const int pr=preset,pl=pilot,fm=fmode;
        apply(1);applyShot(shots::CLASSIC);   // (what a new profile does)
        size_t i=0;for(auto&p:ps){const bool mine=!strcmp(p.page,"follow")||!strcmp(p.page,"jumps")||!strcmp(p.page,"look")||!strcmp(p.page,"man")||!strcmp(p.id,"follow_style")||!strcmp(p.id,"alt_ctrl")||!strcmp(p.id,"shot_preset");
            if(!mine)p.v=keepV[i];i++;}
        init("man_indep");pilot=pl;fmode=fm;(void)pr;preset=3;}
    else if(!strcmp(pg,"cam")){
        group("cam");for(auto id:{"cc_manual","cc_auto","tl_track_manual","tl_track_auto","tl_move","ret_stab_free","ret_stab_lock","ret_follow_free","ret_follow_lock","ret_watch_free","ret_watch_lock","mb_on","mb_strength","mb_shutter"})init(id);
        setP("action_gimbal",1.f);}
    else if(!strcmp(pg,"acro")){resetAcroPage();group("free");init("body_heading");fmode=0;layout=0;thrIn=2;invPitch=false;airMode=true;altHold=false;turtle=false;}
    else if(!strcmp(pg,"ctl")){group("ctl");for(auto id:{"ctrl_scheme","ctrl_profile","man_toggle","step_zoom","swap_sticks","menu_tap","key_menu"})init(id);
        {size_t i=0;int k=1;for(auto&p:ps){if(!strcmp(p.id,"ctl_preset"))k=int(psInit[i]);i++;}applyCtl(k);}}
    else if(!strcmp(pg,"hud")){osdOn=true;for(auto id:{"osd_telem","osd_rider","hint_mode","in_diag"})init(id);soundOn=true;soundVol=.35f;}
    else if(!strcmp(pg,"design")){dFrame=0;dAccent=2;dProps=0;dTpu=0;dAnt=2;dCam=1;
        for(auto id:{"show_menu","show_ride","show_x","show_y","show_z","show_motion","glow_size","glow_str"})init(id);clearModel();}
    else if(!strcmp(pg,"online"))onlineOn=false;
}
static std::string json(){
    std::string s="{\"pages\":[";const char* pg[][2]={{"follow","Follower"},{"jumps","Jumps"},{"look","Camera turn"},{"free","Free flight"},{"acro","Acro / FPV"},{"design","Drone design"}};
    bool first=true;   // 1.4 menu order: the old pages are sections of the new pages (sec(i)); page ids follow / cam / acro / ctl / hud / design / online / share
    auto openPg=[&](const char* id,const char* label,bool comma){s+=std::string(comma?",":"")+"{\"id\":\""+id+"\",\"label\":\""+label+"\",\"items\":[";first=true;};
    auto resetBtn=[&](const char* pg){s+=std::string(first?"":",")+"{\"type\":\"button\",\"id\":\"rst_"+pg+"\",\"label\":\"Reset this page to default\"}";first=false;};
    auto closePg=[&]{s+="]}";};
    auto head=[&](const char* l){s+=std::string(first?"":",")+"{\"type\":\"heading\",\"label\":\""+l+"\"}";first=false;};
    auto sec=[&](int i){
        if(i==5){
            auto ch=[](const char* id,const char* label,int v,const char* opts){return std::string("{\"type\":\"choice\",\"id\":\"")+id+"\",\"label\":\""+label+"\",\"style\":\"dropdown\",\"value\":"+std::to_string(v)+",\"options\":"+opts+"},";};
            s+="{\"type\":\"note\",\"text\":\"Your quad as it shows in the third-person view (V / Select). The FPV camera tilts with the camera uptilt.\"},";
            s+=ch("d_frame","Frame (arms, plates)",dFrame,colNames);
            s+=ch("d_accent","Accents (standoffs, motor caps)",dAccent,colNames);
            s+=ch("d_props","Propellers",dProps,colNames);
            s+=ch("d_tpu","TPU parts (mounts, antenna caps, strap)",dTpu,colNames);
            s+=ch("d_ant","Antenna",dAnt,"[\"None\",\"One\",\"Two (V)\",\"Two long whips\"]");
            std::string last=ch("d_cam","Action camera",dCam,"[\"None\",\"GoPro\",\"Naked GoPro (small)\"]");last.pop_back();s+=last;s+=modelItems();
            s+=std::string(",{\"type\":\"heading\",\"label\":\"Showroom\"},{\"type\":\"toggle\",\"id\":\"show_menu\",\"label\":\"Show the drone in the main menu\",\"value\":")+(g("show_menu")>.5f?"true":"false")+"}";
            s+=std::string(",{\"type\":\"toggle\",\"id\":\"show_ride\",\"label\":\"Show the drone beside my rider (riding, game camera)\",\"value\":")+(g("show_ride")>.5f?"true":"false")+"}";
            {auto sl=[](const char* id){for(auto&p:ps)if(!strcmp(p.id,id)){char tx[64],b[512];snprintf(tx,64,p.fmt,p.v);
                snprintf(b,512,",{\"type\":\"number\",\"id\":\"%s\",\"label\":\"%s\",\"value\":%g,\"min\":%g,\"max\":%g,\"step\":%g,\"text\":\"%s\",\"slider\":true,\"modified\":%s}",
                    p.id,p.label,p.v,p.mn,p.mx,p.st,tx,fabsf(p.v-p.def[1])>1e-4f?"true":"false");return std::string(b);}return std::string();};
             s+=sl("show_x")+sl("show_z")+sl("show_y");
             s+=std::string(",{\"type\":\"choice\",\"id\":\"show_motion\",\"label\":\"Menu drone: motion\",\"style\":\"dropdown\",\"value\":")+std::to_string(int(g("show_motion")+.5f))+",\"options\":[\"Hover\",\"Still\",\"Tricks\"]}";
             s+=std::string(",{\"type\":\"heading\",\"label\":\"LED glow\"}")+sl("glow_size")+sl("glow_str");
            }
            first=false;}
        if(i==4){
            auto B=[](bool b){return std::string(b?"true":"false");};
            auto note=[](const char* t){return std::string("{\"type\":\"note\",\"text\":\"")+t+"\"},";};
            s+=std::string(first?"":",")+"{\"type\":\"choice\",\"id\":\"pilot\",\"label\":\"Pilot level\",\"style\":\"dropdown\",\"value\":"+std::to_string(pilot)+",\"options\":[\"1 Beginner\",\"2 Learner\",\"3 Intermediate\",\"4 Advanced\",\"5 Freestyle pro\",\"Custom\"]},";
            s+=note(pilotNotes[pilot]);
            s+="{\"type\":\"choice\",\"id\":\"fmode\",\"label\":\"Flight mode\",\"value\":"+std::to_string(fmode)+",\"options\":[\"Stabilized\",\"Acro\",\"Angle\",\"Horizon\",\"Acro Trainer\"]},";
            s+=note(modeNotes[fmode]);
            s+="{\"type\":\"choice\",\"id\":\"layout\",\"label\":\"Pad layout\",\"value\":"+std::to_string(layout)+",\"options\":[\"Game (LS move, RS turn, RT/LT up/down)\",\"Mode 2 (FPV radio)\"]},";
            s+=note(layout==0?"Game: like the normal drone. Left stick tilts the quad (up = nose down = forward), right stick turns, RT climbs, LT sinks; nothing pressed = hover thrust. Recommended on a gamepad.":"Mode 2: like a real FPV radio. Left stick = throttle (up / down) and yaw (left / right), right stick = pitch and roll. Choose this if you fly real quads or a simulator.");
            if(layout==1)s+="{\"type\":\"choice\",\"id\":\"thr_in\",\"label\":\"Mode 2 throttle\",\"value\":"+std::to_string(thrIn)+",\"options\":[\"Right trigger\",\"Left stick (centre 50 %)\",\"Left stick (centre = hover)\"]},";
            s+="{\"type\":\"toggle\",\"id\":\"inv_pitch\",\"label\":\"Invert pitch (stick up = nose up)\",\"value\":"+B(invPitch)+"},";
            s+=note("LB + RB: hover. Modern: Select + D-pad left/right changes flight mode, Select + A lands. Classic: tap LB / RB to change flight mode, hold Select to land.");
            s+="{\"type\":\"toggle\",\"id\":\"alt_hold\",\"label\":\"Altitude Hold (throttle = climb / sink)\",\"value\":"+B(altHold)+"},";
            s+="{\"type\":\"toggle\",\"id\":\"air_mode\",\"label\":\"Air Mode (control at zero throttle)\",\"value\":"+B(airMode)+"},";
            s+="{\"type\":\"toggle\",\"id\":\"turtle\",\"label\":\"Turtle mode (flip yourself when upside down)\",\"value\":"+B(turtle)+"},";
            s+=note("Altitude Hold keeps the height by itself: the throttle only asks for climbing or sinking. Air Mode keeps the quad steerable at zero throttle (for dives and flips) - leave it on. Turtle: upside down on the ground you flip it back with the sticks instead of it turning over by itself.");
            s+="{\"type\":\"note\",\"text\":\"Rates and feel (the pilot level sets them; any change here = Custom). Centre rate: how fast it turns with a small stick, max rate: at full stick, expo: softer around the centre. Camera uptilt: the FPV camera points up - more for fast flight, less for slow cinematic flight.\"}";first=false;}
        if(i==0){s+="{\"type\":\"choice\",\"id\":\"preset\",\"label\":\"Preset\",\"style\":\"dropdown\",\"value\":"+std::to_string(preset)+",\"options\":[\"Smooth\",\"Balanced\",\"Aggressive\",\"Custom\"]}";first=false;}
        if(!strcmp(pg[i][0],"follow")){   // alpha.5c: Follow style
            s+=std::string(first?"":",")+"{\"type\":\"choice\",\"id\":\"follow_style\",\"label\":\"Follow style\",\"style\":\"dropdown\",\"value\":"+std::to_string(int(g("follow_style")+.5f))+",\"options\":[\"Consistent\",\"Dynamic\"]},";
            s+="{\"type\":\"note\",\"text\":\"Consistent (default): maintains your selected formation while following the rider. Dynamic: automatically adjusts the drone's position for cinematic shots.\"},";
            s+="{\"type\":\"note\",\"text\":\"Both styles use: Follow distance, Follow height, Catch-up strength, Acceleration, Max speed, Airborne height and the Look settings. Only Dynamic uses: Corner anticipation, Orbit angle, Climb before jumps and Jump reaction. Terrain protection, braking and the collision bubble work in both.\"}";
            s+=",{\"type\":\"choice\",\"id\":\"shot_preset\",\"label\":\"Follow preset (Classic Chase / Broadcast / Hybrid FPV)\",\"style\":\"dropdown\",\"value\":"+std::to_string(int(g("shot_preset")+.5f))+",\"options\":[\"Custom\",\"Broadcast (calm, 12 m behind / 4 m)\",\"Hybrid FPV (terrain follow, 1.05x / 1.4 m)\",\"Classic Chase (default: 6 m behind / 1.8 m)\"]},";
            s+="{\"type\":\"choice\",\"id\":\"alt_ctrl\",\"label\":\"Altitude control\",\"style\":\"dropdown\",\"value\":"+std::to_string(int(g("alt_ctrl")+.5f))+",\"options\":[\"Stable (smoothed terrain, whoops ignored)\",\"Terrain Follow (default)\",\"Dynamic (1.3.2 / alpha 4: lower with speed)\"]},";
            s+="{\"type\":\"note\",\"text\":\"Stable and Terrain Follow keep the chosen Follow height at every speed. Dynamic lowers it to 0.85 m with the speed and lifts it in corners, like 1.3.2 / alpha 4. Terrain protection and the collision bubble work in all three.\"}";
            first=false;}
        for(auto&p:ps)if(!strcmp(p.page,pg[i][0])){char t[64],b[512];snprintf(t,64,p.fmt,p.v);
            bool mod=p.keep?fabsf(p.v-p.def[1])>1e-4f:preset<3?false:fabsf(p.v-p.def[1])>1e-4f;
            snprintf(b,512,"%s{\"type\":\"number\",\"id\":\"%s\",\"label\":\"%s\",\"value\":%g,\"min\":%g,\"max\":%g,\"step\":%g,\"text\":\"%s\",\"slider\":true,\"modified\":%s}",
                first?"":",",p.id,p.label,p.v,p.mn,p.mx,p.st,t,mod?"true":"false");s+=b;first=false;}
        if(!strcmp(pg[i][0],"follow")){   // alpha.5e: manual repositioning of the formation
            s+=std::string(",{\"type\":\"heading\",\"label\":\"Moving the camera drone by hand (Follow)\"},");
            s+="{\"type\":\"note\",\"text\":\"The left stick moves the formation round the rider (orbit, distance, height) on its own speeds. They do not depend on Catch-up strength or Acceleration, which only shape the automatic tracking. Hold L3 for the boost.\"},";
            s+=std::string("{\"type\":\"toggle\",\"id\":\"man_indep\",\"label\":\"Independent manual repositioning\",\"value\":")+(g("man_indep")>.5f?"true":"false")+"}";
            for(auto&p:ps)if(!strcmp(p.page,"man")){char t[64],b[512];snprintf(t,64,p.fmt,p.v);
                snprintf(b,512,",{\"type\":\"number\",\"id\":\"%s\",\"label\":\"%s\",\"value\":%g,\"min\":%g,\"max\":%g,\"step\":%g,\"text\":\"%s\",\"slider\":true,\"modified\":%s}",
                    p.id,p.label,p.v,p.mn,p.mx,p.st,t,fabsf(p.v-p.def[1])>1e-4f?"true":"false");s+=b;}
            first=false;}
        if(!strcmp(pg[i][0],"free")){   // Cinema drone mode (not in acro): a toggle + a note; the pan angle itself is read only (shown on the OSD)
            s+=",{\"type\":\"choice\",\"id\":\"body_heading\",\"label\":\"Body heading (Free Look / Target Lock)\",\"value\":"+std::to_string(int(g("body_heading")))+",\"options\":[\"Movement direction\",\"Heading lock\"]},";
            s+=std::string("{\"type\":\"note\",\"text\":\"")+("Movement direction: the drone turns its body towards where it flies, the camera keeps looking where you pointed it, and the left stick moves relative to the camera direction it had when you pushed the stick. Heading lock: the body only turns when you turn it (as before). With the camera fixed the body always points where you steer.")+"\"}";
            first=false;}
    };
    openPg("follow",TRK("Follow & Watch"),false);sec(0);head(TRK("Jumps"));sec(1);head(TRK("Camera turn"));sec(2);resetBtn("follow");closePg();
    {   // 1.4 alpha.4: camera control (limits, return behaviour, horizon stabilization, Action gimbal)
        auto ch=[](const char* id,const char* label,const char* opts){return std::string("{\"type\":\"choice\",\"id\":\"")+id+"\",\"label\":\""+label+"\",\"style\":\"dropdown\",\"value\":"+std::to_string(int(g(id)))+",\"options\":"+opts+"}";};
        auto num=[](const char* id){for(auto&p:ps)if(!strcmp(p.id,id)){char t[64],b[512];snprintf(t,64,p.fmt,p.v);
            snprintf(b,512,"{\"type\":\"number\",\"id\":\"%s\",\"label\":\"%s\",\"value\":%g,\"min\":%g,\"max\":%g,\"step\":%g,\"text\":\"%s\",\"slider\":true,\"modified\":%s}",
                p.id,p.label,p.v,p.mn,p.mx,p.st,t,fabsf(p.v-p.def[1])>1e-4f?"true":"false");return std::string(b);}return std::string();};
        auto note=[](const char* t){return std::string("{\"type\":\"note\",\"text\":\"")+t+"\"}";};
        const char* R="[\"Hold\",\"Spring\",\"Smooth return\"]",*RL="[\"Hold framing\",\"Spring\",\"Smooth return\"]";
        s+=",{\"id\":\"cam\",\"label\":\"Camera\",\"items\":[";
        s+=ch("cc_manual","Free flight (X / G, Classic: R3 + Y)","[\"Fixed\",\"Free Look\",\"Target Lock\"]")+",";
        s+=ch("cc_auto","Follow / Watch","[\"Fixed\",\"Free Look\",\"Target Lock\"]")+",";
        s+=note("Fixed: camera fixed to the drone. Free Look: you pan and tilt the camera. Target Lock: the camera aims at the rider by itself and the right stick only shifts the framing. In Follow / Watch the drone body may turn by the part of the angle that is over the Target Lock limit (so the rider stays in the picture); everything else the camera does on its gimbal. Free flight never turns the body for the target. G / X (Classic: R3 + Y).")+",";
        s+="{\"type\":\"heading\",\"label\":\"Action camera and its gimbal (also: Select + RB, key N)\"},";
        s+="{\"type\":\"toggle\",\"id\":\"action_gimbal\",\"label\":\"Action camera on its own gimbal\",\"value\":"+std::string(g("action_gimbal")>.5f?"true":"false")+"},";
        s+=note("Off (default): the Action camera is fixed to the drone and looks where the body points (no physical rotation of its own). On: it pans and tilts on its own gimbal (+-90 deg) and follows the camera control like the FPV camera, independent of it. While you look through the Action camera the right stick moves it, otherwise the FPV camera. Not in the acro modes. FPV camera, Action camera, the camera control below and the horizon stabilization are separate things.")+",";
        s+="{\"type\":\"heading\",\"label\":\"Target Lock (Modern)\"},";
        s+=ch("tl_track_manual","Free flight tracking","[\"Full Tracking\",\"Horizontal Only\"]")+","+ch("tl_track_auto","Follow / Watch tracking","[\"Full Tracking\",\"Horizontal Only\"]")+","+ch("tl_move","Free flight stick reference","[\"Subject Relative\",\"Camera direction (alpha 4)\"]")+",";
        s+=note("Full Tracking: the camera follows the rider horizontally and vertically, the right stick shifts the framing (R3 resets it). Horizontal Only: it follows horizontally; the right stick Y tilts the camera by hand and nothing overwrites it (R3 levels it). Subject Relative: the left stick is relative to the rider - forward towards him, back away, left / right round him - the drone never turns or follows by itself. Classic controls keep Full Tracking and the alpha 4 reference.")+",";
        s+="{\"type\":\"heading\",\"label\":\"Limits\"},";
        s+=num("pan_limit")+","+num("lock_limit")+",";
        s+="{\"type\":\"heading\",\"label\":\"Return behaviour\"},";
        s+=note("Hold: the stick moves the camera, it stays where you left it. Spring: the stick is the angle, the camera springs back. Smooth return: it stays, then eases back after the delay. In Target Lock this only moves the framing; the tracking is never interrupted.")+",";
        s+=ch("ret_stab_free","Free flight, Free Look",R)+","+ch("ret_stab_lock","Free flight, Target Lock",RL)+",";
        s+=ch("ret_follow_free","Follow, Free Look",R)+","+ch("ret_follow_lock","Follow, Target Lock",RL)+",";
        s+=ch("ret_watch_free","Watch, Free Look",R)+","+ch("ret_watch_lock","Watch, Target Lock",RL)+",";
        s+=num("return_delay")+","+num("return_speed")+","+num("pan_speed")+","+num("tilt_speed")+",";
        s+="{\"type\":\"heading\",\"label\":\"Horizon stabilization\"},";
        s+=note("0 % keeps the camera roll as it is, 100 % keeps the horizon level. Only the picture is stabilized, never the flight or the drone.")+",";
        s+=num("hz_stab")+","+num("hz_follow")+","+num("hz_watch")+","+num("hz_action")+","+num("hz_acro")+",";
        s+="{\"type\":\"heading\",\"label\":\"Image\"},{\"type\":\"toggle\",\"id\":\"mb_on\",\"label\":\"Camera motion blur (shutter)\",\"value\":"+std::string(g("mb_on")>.5f?"true":"false")+"},"+num("mb_strength")+","+num("mb_shutter");
        resetBtn("cam");closePg();}
    openPg("acro",TRK("Flight"),true);head(TRK("Free flight"));sec(3);head(TRK("Acro / FPV"));sec(4);resetBtn("acro");closePg();
    {   // alpha.5f: controller calibration and accessibility (also in the drone's own Quick Menu: no MXB-UI needed)
        auto tg=[](const char* id,const char* label){return std::string("{\"type\":\"toggle\",\"id\":\"")+id+"\",\"label\":\""+label+"\",\"value\":"+(g(id)>.5f?"true":"false")+"}";};
        auto ch=[](const char* id,const char* label,const char* opts){return std::string("{\"type\":\"choice\",\"id\":\"")+id+"\",\"label\":\""+label+"\",\"style\":\"dropdown\",\"value\":"+std::to_string(int(g(id)+.5f))+",\"options\":"+opts+"}";};
        auto num=[](const char* id){for(auto&p:ps)if(!strcmp(p.id,id)){char t[64],b[512];snprintf(t,64,p.fmt,p.v);
            snprintf(b,512,"{\"type\":\"number\",\"id\":\"%s\",\"label\":\"%s\",\"value\":%g,\"min\":%g,\"max\":%g,\"step\":%g,\"text\":\"%s\",\"slider\":true,\"modified\":%s}",
                p.id,p.label,p.v,p.mn,p.mx,p.st,t,fabsf(p.v-p.def[1])>1e-4f?"true":"false");return std::string(b);}return std::string();};
        auto note=[](const char* t){return std::string("{\"type\":\"note\",\"text\":\"")+t+"\"}";};
        s+=",{\"id\":\"ctl\",\"label\":\"Controller\",\"items\":[";
        s+=note("Everything here also works without MXB-UI (drone Quick Menu: Controller). Dead zones are applied once. Nothing is measured or changed automatically: the preview shows your sticks, you decide.")+",";
        s+=ch("ctrl_scheme","Control scheme","[\"Modern\",\"Classic\"]")+","+note("Modern: A Follow, Y Watch, X camera control, B cancel / release, R3 recentre camera, LB / RB zoom out / in (in acro: 0.12 s delay, both = hover), D-pad left / right rider, up / down camera tilt. Select tap = view; while Select is held: A land here, X centerline, B reset offset, Y next viewpoint, D-pad left / right flight mode, up = OSD, down = sound, RB = Action gimbal. Classic: the controls of 1.3.2 / alpha 4 (R3 combinations, LB / RB flight mode, Select hold = land). Keyboard: N = Action gimbal, Backspace = cancel.")+",";
        s+=ch("ctl_preset","Controller response (Acro family and camera)","[\"Precise\",\"Standard\",\"Aggressive\",\"Custom\"]")+",";
        s+=note("Precise: Acro dead zone 12 %, expo 0.40, Angle limit 20 deg, yaw 55 %, camera 60 %. Standard: as always (5 %, 0.35, 55 deg, 100 %, 100 %). Aggressive: 5 %, expo 0.10, 55 deg, yaw 130 %, camera 120 %. Change any value afterwards: the preset shows Custom and keeps the rest. The flight stick dead zones below are not part of a preset.")+",";
        s+="{\"type\":\"heading\",\"label\":\"Sticks and triggers\"},";
        s+=num("dz_l")+","+num("dz_r")+","+num("dz_t")+","+num("in_sens")+","+num("in_curve")+","+num("cam_sens")+","+num("ac_dz")+","+num("yaw_sens")+",";
        s+=note("Dead zone: how far a stick may move before it counts (set it above your stick's drift). Sensitivity above 100 % reaches full output earlier (limited reach). Curve: how soft the centre is (65 % = as always). Acro keeps its own dead zone and expo (Acro page).")+",";
        s+="{\"type\":\"heading\",\"label\":\"Buttons\"},";
        s+=num("hold_k")+","+tg("man_toggle","Boost: press L3 / Shift to switch it on and off")+","+tg("step_zoom","Zoom in steps (one step per LB / RB press)")+","+tg("swap_sticks","Swap left and right stick (not in Acro)")+","+tg("menu_tap","Select tap opens the Quick Menu (instead of the next view)")+",";
        s+=note("Hold duration scales Select hold (0.6 s), R3 hold (0.5 s) and F6 hold (0.5 s). Every action of Modern also has a single-press way: the Quick Menu (Select hold or Select tap with the option above).")+",";
        s+="{\"type\":\"heading\",\"label\":\"Single Stick Broadcasting\"},";
        s+=ch("ctrl_profile","Control profile","[\"Standard (the control scheme above)\",\"Single Stick Broadcasting\"]")+",";
        s+=note("Single Stick: left stick moves the drone / formation, LB / RB zoom, LT / RT height, D-pad left / right rider, A Follow, Y Watch, B release, X Reset Shot, L3 boost (toggle), Select opens the Quick Menu. No right stick (it is ignored) and no two buttons at once. Camera control, Body heading and everything else through the Quick Menu. It runs on the Modern layer, your stored control scheme and bindings are not changed; Acro uses the normal sticks.")+",";
        s+="{\"type\":\"heading\",\"label\":\"Controller preview\"},";
        s+=tg("in_diag","Show the controller preview on the OSD")+",";
        s+=note("Shows where each stick really is (raw), where it counts after dead zone, curve and sensitivity, the triggers, and the rest position it measured while you let go for a moment. A suggested dead zone appears when it sees drift. It only shows; it never changes your neutral position or settings.");
        resetBtn("ctl");closePg();
    }
    {   // HUD and sound: the HUD switches used to sit on the Acro page, the sound on its own page
        auto B=[](bool b){return std::string(b?"true":"false");};
        openPg("hud",TRK("HUD & Sound"),true);head(TRK("HUD"));
        s+=",{\"type\":\"toggle\",\"id\":\"osd\",\"label\":\"Drone HUD (master switch)\",\"value\":"+B(osdOn)+"}";
        s+=",{\"type\":\"toggle\",\"id\":\"osd_telem\",\"label\":\"HUD: telemetry (height, speed ...)\",\"value\":"+B(g("osd_telem")>.5f)+"}";
        s+=",{\"type\":\"toggle\",\"id\":\"osd_rider\",\"label\":\"HUD: rider information\",\"value\":"+B(g("osd_rider")>.5f)+"}";
        s+=",{\"type\":\"choice\",\"id\":\"hint_mode\",\"label\":\"Control hints on the OSD\",\"style\":\"dropdown\",\"value\":"+std::to_string(int(g("hint_mode")+.5f))+",\"options\":[\"Compact (3)\",\"Full (up to 6, default)\",\"Full + list (all, extra column)\",\"Off\"]}";
        head(TRK("Sound"));
        char b[1024];snprintf(b,1024,",{\"type\":\"toggle\",\"id\":\"sound_on\",\"label\":\"Drone sound\",\"value\":%s},"
            "{\"type\":\"number\",\"id\":\"sound_vol\",\"label\":\"Volume\",\"value\":%g,\"min\":0,\"max\":100,\"step\":5,\"text\":\"%.0f %%\",\"slider\":true},"
            "{\"type\":\"note\",\"text\":\"Four motors with tri-blade 5-inch props, synthesised live. Follows the game's sound volume.\"}",
            soundOn?"true":"false",double(roundf(soundVol*100)),double(soundVol*100));s+=b;
        resetBtn("hud");closePg();}
    openPg("design",TRK("Drone & Menu"),true);sec(5);resetBtn("design");closePg();
    {std::string st=statusText(onlineMsg);for(auto& c:st)if(c=='"'||c=='\\'||(unsigned char)c<32)c='\'';
     s+=",{\"id\":\"online\",\"label\":\"Online\",\"items\":["
        "{\"type\":\"note\",\"text\":\"See the drones of other players on the same server (also while you ride), and let them see yours. Off until you switch it on. When you change your Studio drone, the others get the new one right away.\"},"
        "{\"type\":\"toggle\",\"id\":\"online\",\"label\":\"Yes: other players see my drone and I see theirs\",\"value\":"+std::string(onlineOn?"true":"false")+"},"
        "{\"type\":\"note\",\"text\":\""+i18n::tr("Status: {0}",{st})+"\"},"
        "{\"type\":\"note\",\"text\":\"What is sent while it is on: to servers.mxb-mods.com your rider name, Steam ID, race number, server, its address and track (for a room ticket, like TrackTalk); to fpv.mxb-mods.com the ticket, your rider name, your drone's position about 20 times a second while it flies, and your Studio drone (if you loaded one). Only players on the same server get it. Nothing is stored except the drone files (deleted after 7 days without use); no IP addresses are passed on. Other players' drones are kept in the drone folder (cache) and only ever shown at that player - you cannot use them yourself.\"}"
        ",{\"type\":\"button\",\"id\":\"rst_online\",\"label\":\"Reset this page to default\"}"
        "]}";}
    {   // one place for every export / import code (the codes keep the old section names, so codes already shared still load)
        static const char* sh[][2]={{"follow",TRK("Follower")},{"jumps",TRK("Jumps")},{"look",TRK("Camera turn")},{"free",TRK("Free flight")},{"acro",TRK("Acro / FPV")},{"design",TRK("Drone design")},{"sound",TRK("Sound")}};
        openPg("share",TRK("Share settings"),true);
        s+="{\"type\":\"note\",\"text\":\"Copy the settings of one section as a short text code (it is also saved to a file) and send it to someone, or load such a code. Values are checked and limited to the allowed range.\"}";first=false;
        for(auto& x:sh){head(x[1]);
            if(ioPage==x[0]&&!ioMsg.empty())s+=",{\"type\":\"note\",\"text\":\""+ioMsg+"\"}";
            s+=std::string(",{\"type\":\"button\",\"id\":\"exp_")+x[0]+"\",\"label\":\"Export page (copy code)\"}";
            s+=std::string(",{\"type\":\"button\",\"id\":\"imp_")+x[0]+"\",\"label\":\"Import page (from clipboard)\"}";
            s+=std::string(",{\"type\":\"button\",\"id\":\"impf_")+x[0]+"\",\"label\":\"Import page (choose file)\"}";
            s+=std::string(",{\"type\":\"button\",\"id\":\"savf_")+x[0]+"\",\"label\":\"Export page (save as file)\"}";}
        head(TRK("Files"));
        s+=",{\"type\":\"button\",\"id\":\"opn_follow\",\"label\":\"Open folder (export / import file)\"}";
        closePg();}
    s+="],\"profiles\":{\"label\":\"Preset\",\"list\":[\"Smooth\",\"Balanced\",\"Aggressive\",\"Custom\"],\"active\":"+std::to_string(preset)+"},";
    s+="\"actions\":[{\"id\":\"reset\",\"label\":\"Reset to preset\"}],\"status\":\""+i18n::tr("Preset: {0}",{i18n::tr(presetNames[preset])})+"\"";
    if(!i18n::code().empty()&&langSentGen!=i18n::generation()){langSentGen=i18n::generation();s+=",\"lang\":{\""+i18n::code()+"\":"+i18n::jsonFor()+"}";}   // our translations for MXB-UI, once (it keeps them)
    s+="}";
    return s;
}
static float num(const char* e,const char* key){auto p=strstr(e,key);return p?float(atof(p+strlen(key))):0;}
static void tick(){
    watchModel();   // (also without MXB-UI)
    if(!ui&&takePick()&&pendingChanged){pendingChanged=false;save();}   // alpha.6.1c: a file dialog result (Settings) also without MXB-UI
    if(!ui){static ULONGLONG next;auto now=GetTickCount64();if(now<next)return;next=now+2000;
        if((ui=MXBUI_Load())){handle=ui->Register("fpvdrone","MXB FPV Drone",FPV_VERSION,"");if(handle<=0){ui=nullptr;return;}ui->Publish(handle,json().c_str());}else return;}
    if(ui->version>=5){static int sentLang=-1,sentOn=-1;if(sentLang!=int(i18n::generation())||sentOn!=int(barFocus)){sentLang=int(i18n::generation());sentOn=int(barFocus);   // (again when the language changes: the tooltip)
        ui->SetMenuButton(handle,"focus",i18n::tr("Show my drone up close").c_str(),
            "M11 8a3 3 0 1 1-6 0a3 3 0 0 1 6 0z M27 8a3 3 0 1 1-6 0a3 3 0 0 1 6 0z M11 24a3 3 0 1 1-6 0a3 3 0 0 1 6 0z M27 24a3 3 0 1 1-6 0a3 3 0 0 1 6 0z M10.1 10.1L13.5 13.5 M21.9 10.1L18.5 13.5 M10.1 21.9L13.5 18.5 M21.9 21.9L18.5 18.5 M13.5 13.5h5v5h-5z",barFocus?1:0);}}
    char e[512];bool changed=false;
    if(modelReloaded){modelReloaded=false;ui->Publish(handle,json().c_str());}
    if(takePick()){if(pendingChanged){pendingChanged=false;changed=true;}else ui->Publish(handle,json().c_str());}
    while(ui->Poll(handle,e,sizeof e)>0){
        if(strstr(e,"\"type\":\"button\"")){if(strstr(e,"\"id\":\"focus\""))barPress=1;continue;}   // (API 5: the player pressed the drone button)
        if(strstr(e,"\"type\":\"menubar\"")){barMenu=strstr(e,"\"on\":true")?1:0;barPage=strstr(e,"\"menu\":")?(strstr(e,"\"menu\":true")?1:0):-1;continue;}   // (API 5: the main menu's bar is shown / gone)
        if(strstr(e,"\"type\":\"set\"")){char id[40]{};if(auto q=strstr(e,"\"id\":\""))sscanf(q+6,"%39[^\"]",id);
            if(!strcmp(id,"online")){onlineOn=strstr(e,"\"value\":true")!=nullptr;changed=true;}
            if(!strcmp(id,"sound_on")){soundOn=strstr(e,"\"value\":true")!=nullptr;changed=true;}
            if(!strcmp(id,"sound_vol")){soundVol=std::clamp(num(e,"\"value\":")/100.f,0.f,1.f);changed=true;}
            if(!strcmp(id,"preset")){int k=int(num(e,"\"value\":"));if(k>=0&&k<4){apply(k);changed=true;}}
            for(auto& o:dopts)if(!strcmp(id,o.id)){*o.v=std::clamp(int(num(e,"\"value\":")),0,o.n-1);changed=true;}
            if(!strcmp(id,"pilot")){applyPilot(int(num(e,"\"value\":")));fx::note("pilot level %d\n",pilot+1);changed=true;}
            if(!strcmp(id,"fmode")){fmode=std::clamp(int(num(e,"\"value\":")),0,NMODES-1);pilot=5;changed=true;}
            if(!strcmp(id,"air_mode")){airMode=strstr(e,"\"value\":true")!=nullptr;pilot=5;changed=true;}
            if(!strcmp(id,"alt_hold")){altHold=strstr(e,"\"value\":true")!=nullptr;pilot=5;changed=true;}
            if(!strcmp(id,"osd")){osdOn=strstr(e,"\"value\":true")!=nullptr;changed=true;}
            if(!strcmp(id,"turtle")){turtle=strstr(e,"\"value\":true")!=nullptr;changed=true;}
            if(!strcmp(id,"layout")){layout=std::clamp(int(num(e,"\"value\":")),0,1);changed=true;}
            if(!strcmp(id,"inv_pitch")){invPitch=strstr(e,"\"value\":true")!=nullptr;changed=true;}
            if(!strcmp(id,"thr_in")){thrIn=std::clamp(int(num(e,"\"value\":")),0,2);changed=true;}
            if(!strcmp(id,"shot_preset")){const int k=std::clamp(int(num(e,"\"value\":")+.5f),0,shots::COUNT-1);if(k>0)applyShot(k);else setP("shot_preset",0);changed=true;}
            else if(shots::inShot(id))setP("shot_preset",0);   // a hand change leaves the coordinated preset (the other values stay)
            for(auto&p:ps)if(!strcmp(p.id,id)&&strcmp(id,"shot_preset")&&strcmp(id,"ctl_preset")){p.v=std::clamp(num(e,"\"value\":"),p.mn,p.mx);if(!p.keep)preset=3;if(!strcmp(p.page,"acro")&&strcmp(id,"uptilt")&&strcmp(id,"landh")&&strcmp(id,"atilt")&&strcmp(id,"tdh"))pilot=5;changed=true;}
            if(!strcmp(id,"cc_manual"))setP("cinema",g("cc_manual")>.5f?1.f:0.f);
            if(!strcmp(id,"ctl_preset")){const int k=std::clamp(int(num(e,"\"value\":")+.5f),0,ctlp::COUNT-1);if(k<ctlp::CUSTOM)applyCtl(k);else setP("ctl_preset",3);changed=true;}
            else if(ctlp::inPreset(id))setP("ctl_preset",3);   // a hand change of a preset value = Custom
            if(!strcmp(id,"step_zoom")||!strcmp(id,"swap_sticks")||!strcmp(id,"menu_tap")||!strcmp(id,"in_diag")||!strcmp(id,"show_menu")||!strcmp(id,"show_ride")||!strcmp(id,"mb_on")||!strcmp(id,"osd_telem")||!strcmp(id,"osd_rider")){setP(id,strstr(e,"\"value\":true")?1.f:0.f);changed=true;}
            if(!strcmp(id,"man_indep")||!strcmp(id,"man_toggle")){setP(id,strstr(e,"\"value\":true")?1.f:0.f);changed=true;}
            if(!strcmp(id,"action_gimbal")){setP("action_gimbal",strstr(e,"\"value\":true")?1.f:0.f);changed=true;}
            if(!strcmp(id,"cinema")){setP("cc_manual",strstr(e,"\"value\":true")?1.f:0.f);setP("cinema",g("cc_manual"));changed=true;}}
        else if(strstr(e,"\"type\":\"profile\"")){int k=int(num(e,"\"index\":"));if(k>=0&&k<4){apply(k);changed=true;}}
        else if(strstr(e,"\"type\":\"press\"")){char id[40]{};if(auto q=strstr(e,"\"id\":\""))sscanf(q+6,"%39[^\"]",id);
            if(!strncmp(id,"rst_",4)&&resetPageKnown(id+4)){resetPage(id+4);changed=true;}
            else if(!strncmp(id,"exp_",4)&&sharePage(id+4)){exportPage(id+4);ui->Publish(handle,json().c_str());}
            else if(!strncmp(id,"imp_",4)&&sharePage(id+4)){if(importPage(id+4,false))changed=true;else ui->Publish(handle,json().c_str());}
            else if(!strncmp(id,"impf_",5)&&sharePage(id+5)){startPick(1,id+5);ui->Publish(handle,json().c_str());}
            else if(!strncmp(id,"savf_",5)&&sharePage(id+5)){startPick(2,id+5);ui->Publish(handle,json().c_str());}
            else if(!strncmp(id,"opn_",4)&&sharePage(id+4)){openFolder(id+4);ui->Publish(handle,json().c_str());}
            else if(!strcmp(id,"mdl_imp")){importModel(false);ui->Publish(handle,json().c_str());}
            else if(!strcmp(id,"mdl_pick")){startPick(0,"");ui->Publish(handle,json().c_str());}
            else if(!strcmp(id,"mdl_open")){openModelFolder();ui->Publish(handle,json().c_str());}
            else if(!strcmp(id,"mdl_clear")){clearModel();ui->Publish(handle,json().c_str());}}
        else if(strstr(e,"\"type\":\"action\"")){if(strstr(e,"\"page\":\"acro\""))resetAcroPage();else resetPreset();changed=true;}
        else if(strstr(e,"\"type\":\"lang\"")){std::string c;if(auto q=strstr(e,"\"code\":\"")){for(q+=8;*q>='a'&&*q<='z'&&c.size()<9;q++)c+=*q;}
            if(i18n::validCode(c)){setLanguage(c,true);ui->Publish(handle,json().c_str());}}
        else if(strstr(e,"\"type\":\"open\"")){ui->Publish(handle,json().c_str());}
        if(strstr(e,"\"type\":\"open\"")||strstr(e,"\"type\":\"page\"")||strstr(e,"\"type\":\"preview\""))
            {designPage=strstr(e,"\"page\":\"design\"")&&!strstr(e,"\"on\":false");ctlPage=strstr(e,"\"page\":\"ctl\"")&&!strstr(e,"\"on\":false");}
        if(strstr(e,"\"type\":\"close\""))designPage=ctlPage=false;
    }
    // a hand-made set-up (pilot level Custom) becomes the CUSTOM entry of LB / RB
    if(changed&&pilot==5&&fmode>0){snapCustom();customOn=true;}else if(changed&&pilot<5)customOn=false;
    if(changed){save();published=onlineMsg;ui->Publish(handle,json().c_str());}
    // the Online status line changes on its own (network thread): show it, at most once a second
    else if(onlineMsg!=published){static ULONGLONG nextPub;auto now=GetTickCount64();if(now>=nextPub){nextPub=now+1000;published=onlineMsg;ui->Publish(handle,json().c_str());}}
}
// MXB-UI 1.1.13+ (API 3): its interface switch hides menus, pause, replay bar and
// the riding HUD while the drone flies. Only undone if we were the one hiding it.
// Hide the MXB-UI interface while the drone flies, show it again when it ends.
// The interface always comes back on exit - also after a core reload in flight,
// when this module no longer knows who hid it. Only if it was already hidden
// when the drone was switched on (by the user) it stays hidden.
inline bool uiSwitch(){return ui&&ui->version>=3&&ui->SetUiHidden;}
static int before=-1;   // -1 unknown, 0 visible, 1 hidden before the drone
static void hideUi(bool on){
    if(!uiSwitch())return;
    if(on){before=ui->GetUiHidden()?1:0;if(!before){ui->SetUiHidden(handle>0?handle:0,1);fx::note("MXB-UI interface hidden\n");}}
    else{if(before!=1&&ui->GetUiHidden()){ui->SetUiHidden(handle>0?handle:0,0);fx::note("MXB-UI interface shown\n");}before=-1;}
}
// Sound on / off from the drone's M key: saved and shown in MXB-UI at once.
// LB / RB: step FREE (Cinematic) -> ACRO -> ANGLE -> HORIZON -> TRAINER -> CUSTOM (only
// when there is one) and round. The plain modes change only the mode; CUSTOM loads the
// pilot's own F8 set-up again.
static int modeSlot(){return customOn?5:fmode;}
static void stepMode(int d){int n=haveCustom?6:5,s=(modeSlot()+d+n)%n;
    if(s==5){loadCustom();customOn=true;pilot=5;}else{customOn=false;fmode=s;}
    save();if(ui&&handle>0)ui->Publish(handle,json().c_str());fx::note("flight mode %s (LB/RB)\n",s==5?"Custom":fmodeNames[fmode]);}
// Set a value from a key (camera uptilt on the d-pad): saved and shown when final.
static void set(const char* id,float v,bool final){for(auto&p:ps)if(!strcmp(p.id,id))p.v=std::clamp(v,p.mn,p.mx);if(final){save();if(ui&&handle>0)ui->Publish(handle,json().c_str());}}
// Camera control (alpha.4): G / R3 + Y steps through the three modes. Free flight: Fixed -> Free Look -> Target Lock -> Fixed;
// Follow / Watch: Target Lock -> Free Look -> Fixed -> Target Lock (concept 15.2). Saved and shown in MXB-UI.
static const char* ccNames[]={"Fixed","Free Look","Target Lock"};   // (not shown to the player)
static int stepCc(bool autopilot){
    const char* id=autopilot?"cc_auto":"cc_manual";int c=std::clamp(int(g(id)+.5f),0,2);
    c=autopilot?(c==2?1:c==1?0:2):(c+1)%3;
    setP(id,float(c));if(!autopilot)setP("cinema",c>0?1.f:0.f);
    save();if(ui&&handle>0)ui->Publish(handle,json().c_str());return c;}
static void toggleSound(){soundOn=!soundOn;save();if(ui&&handle>0)ui->Publish(handle,json().c_str());fx::note("sound %s (M)\n",soundOn?"on":"off");}
// ---- alpha.6: MXB-UI API 4, optional. Every function checks api->version (and the pointer) first; without a usable host they answer "not available". ----
inline bool uiApi4(){return ui&&handle>0&&ui->version>=4;}
// What MXB-UI has taken for its own interface (MXBUI_CAPTURE_KEYS | MXBUI_CAPTURE_PAD), 0 without a host.
inline int uiCapture(){return uiApi4()&&ui->GetInputCapture?ui->GetInputCapture():0;}
// The host's settings key by name ("F8"); "" when unknown - then no shortcut is shown (never a made-up one).
inline std::string uiSettingsKey(){char n[24]{};if(uiApi4()&&ui->GetSettingsKey&&ui->GetSettingsKey(n,sizeof n)>0)return n;return "";}
// Is MXB-UI's plugin window open (on any plugin / on the drone's page)?
inline bool uiWindow(bool* mine=nullptr){if(mine)*mine=false;if(!uiApi4()||!ui->GetWindowState)return false;MXBUI_WindowState w{};w.size=sizeof w;if(!ui->GetWindowState(handle,&w))return false;if(mine)*mine=w.mine!=0;return w.open!=0;}
// Where that window is, in pixels of the picture (MXB-UI loader 9). False: closed, or an MXB-UI that does not tell.
inline bool uiWindowRect(int& x,int& y,int& w,int& h){if(!uiApi4()||!ui->GetWindowState)return false;MXBUI_WindowState s{};s.size=sizeof s;if(!ui->GetWindowState(handle,&s)||!s.open||s.w<=0||s.h<=0)return false;x=s.x;y=s.y;w=s.w;h=s.h;return true;}
// The hand-off: open the window on the drone's page NOW. Returns false when it cannot (no host, host older than API 4, HTML layer off): the caller shows the drone's own pages.
inline bool uiOpen(const char* page=""){if(!uiApi4()||!ui->OpenWindow)return false;return ui->OpenWindow(handle,page)==1;}
// Closes it again, only while it shows the drone.
inline bool uiClose(){return uiApi4()&&ui->CloseWindow&&ui->CloseWindow(handle)==1;}
inline bool uiCanOpen(){return uiApi4()&&ui->OpenWindow;}
// alpha.6: the Quick Menu changes a setting the way the F8 page does (one store, one save). Returns false for an id it does not know.
static bool menuSet(const char* id,float v){
    bool done=true,noSnap=false;
    if(!strcmp(id,"osd"))osdOn=v>.5f;
    else if(!strcmp(id,"sound_on"))soundOn=v>.5f;
    else if(!strcmp(id,"sound_vol"))soundVol=std::clamp(v/100.f,0.f,1.f);
    else if(!strcmp(id,"fmode")){fmode=std::clamp(int(v+.5f),0,NMODES-1);customOn=false;noSnap=true;}   // like LB / RB: a plain mode never overwrites the saved Custom set-up
    else if(!strcmp(id,"layout"))layout=std::clamp(int(v+.5f),0,1);
    else if(!strcmp(id,"thr_in"))thrIn=std::clamp(int(v+.5f),0,2);
    else if(!strcmp(id,"inv_pitch"))invPitch=v>.5f;
    else if(!strcmp(id,"air_mode")){airMode=v>.5f;pilot=5;}
    else if(!strcmp(id,"alt_hold")){altHold=v>.5f;pilot=5;}
    else if(!strcmp(id,"turtle"))turtle=v>.5f;
    else if(!strcmp(id,"shot_preset")){const int k=std::clamp(int(v+.5f),0,shots::COUNT-1);if(k>0)applyShot(k);else setP("shot_preset",0);}
    else if(!strcmp(id,"ctl_preset")){const int k=std::clamp(int(v+.5f),0,ctlp::COUNT-1);if(k<ctlp::CUSTOM)applyCtl(k);else setP("ctl_preset",3);}
    else if(!strcmp(id,"cc_manual")){setP(id,v);setP("cinema",g("cc_manual")>.5f?1.f:0.f);}
    else if(!strcmp(id,"online"))onlineOn=v>.5f;   // alpha.6.1c (Settings > Online): the same consent as the F8 toggle
    else if(!strcmp(id,"preset")){const int k=std::clamp(int(v+.5f),0,3);if(k<3)apply(k);else preset=3;}
    else if(!strcmp(id,"pilot"))applyPilot(int(v+.5f));
    else if(!strncmp(id,"d_",2)){done=false;for(auto& o:dopts)if(!strcmp(o.id,id)){*o.v=std::clamp(int(v+.5f),0,o.n-1);done=true;}}
    else if(!strcmp(id,"menu_key")){static const int vk[]={0,0x2D,0x2E,0x09,0x79,0x7A,0x7B};setP("key_menu",float(vk[std::clamp(int(v+.5f),0,6)]));}
    else{done=false;for(auto&p:ps)if(!strcmp(p.id,id)){p.v=std::clamp(v,p.mn,p.mx);done=true;
            if(!p.keep)preset=3;
            if(shots::inShot(id))setP("shot_preset",0);
            if(ctlp::inPreset(id))setP("ctl_preset",3);
            if(!strcmp(p.page,"acro")&&strcmp(id,"uptilt")&&strcmp(id,"landh")&&strcmp(id,"atilt")&&strcmp(id,"tdh"))pilot=5;}}
    if(!done)return false;
    if(!noSnap){if(pilot==5&&fmode>0){snapCustom();customOn=true;}else if(pilot<5)customOn=false;}
    save();if(ui&&handle>0)ui->Publish(handle,json().c_str());return true;
}
// alpha.6.1c: the buttons of the F8 pages that the drone's own Settings pages offer too (share codes via the clipboard, Studio drone, back to the preset).
// Same functions as the F8 handler; returns false for an id it does not know. A result message is in ioMsg (the Quick Menu shows it).
static bool menuPress(const char* id){
    bool ch=false;
    if(!strncmp(id,"exp_",4)&&sharePage(id+4))exportPage(id+4);
    else if(!strncmp(id,"imp_",4)&&sharePage(id+4))ch=importPage(id+4,false);
    else if(!strcmp(id,"mdl_imp"))importModel(false);
    else if(!strcmp(id,"mdl_open"))openModelFolder();
    else if(!strcmp(id,"mdl_clear"))clearModel();
    else if(!strcmp(id,"reset_preset")){resetPreset();ch=true;}
    else if(!strncmp(id,"rst_",4)&&resetPageKnown(id+4)){resetPage(id+4);ch=true;}
    else return false;
    if(ch){if(pilot==5&&fmode>0){snapCustom();customOn=true;}else if(pilot<5)customOn=false;}
    save();if(ui&&handle>0)ui->Publish(handle,json().c_str());return true;
}
// Operating-mode helpers of the Quick Menu (alpha.6): LB / RB semantics - a plain mode does not touch the saved Custom set-up, Custom loads it.
static void menuMode(int fm){customOn=false;fmode=std::clamp(fm,0,NMODES-1);save();if(ui&&handle>0)ui->Publish(handle,json().c_str());}
static bool menuCustom(){if(!haveCustom)return false;loadCustom();customOn=true;pilot=5;save();if(ui&&handle>0)ui->Publish(handle,json().c_str());return true;}
static void shutdown(){hideUi(false);if(ui&&handle>0)ui->Unregister(handle);ui=nullptr;handle=0;}
}
