#pragma once
// Controller response presets (alpha.5f). Pure data (tools/ctl_test.cpp checks them against the real curves).
// The values are the proposals of the specification, kept as TEST INPUTS; they apply to what the Acro family and the camera gimbal use:
//   Acro stick dead zone (acro.h: stick()), Acro expo (key "expo", acro.h curve()), Angle / Horizon tilt limit (key "maxtilt"),
//   Acro yaw sensitivity (multiplies ycrate / yawrate), camera sensitivity (pan / tilt speed of the gimbal).
// "Standard" is what the plugin has always done (5 % / 0.35 / 55 deg / 100 % / 100 %). The flight stick dead zones (17 %) and the stick curve
// of Stabilized / Follow / Watch are NOT part of a preset: they belong to the individual accessibility settings, so a preset never changes them.
// A dead zone and an expo are applied exactly once: the flight sticks use input::axisC, the Acro sticks acro::stick + acro::curve.
namespace ctlp{
struct KV{const char* key;float v;};
enum {PRECISE=0,STANDARD=1,AGGRESSIVE=2,CUSTOM=3,COUNT=4};
static const KV precise[]   ={{"ac_dz",12},{"expo",.40f},{"maxtilt",20},{"yaw_sens",55},{"cam_sens",60}};
static const KV standard[]  ={{"ac_dz",5}, {"expo",.35f},{"maxtilt",55},{"yaw_sens",100},{"cam_sens",100}};
static const KV aggressive[]={{"ac_dz",5}, {"expo",.10f},{"maxtilt",55},{"yaw_sens",130},{"cam_sens",120}};
static const char* names[]={"Precise","Standard","Aggressive","Custom"};
inline const KV* table(int k,int& n){n=5;return k==PRECISE?precise:k==STANDARD?standard:k==AGGRESSIVE?aggressive:nullptr;}
// A hand change of one of these leaves the preset (the others stay as they are): Custom.
inline bool inPreset(const char* id){for(const KV* t:{precise,standard,aggressive})for(int i=0;i<5;i++){const char* a=t[i].key;const char* b=id;while(*a&&*a==*b){a++;b++;}if(!*a&&!*b)return true;}return false;}
}
