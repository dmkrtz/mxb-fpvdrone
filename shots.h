#pragma once
// Coordinated Follow presets (alpha.5e): Broadcast and Hybrid FPV. A preset is a list of settings applied at once; nothing else. Pure data,
// no Windows (tools/broadcast_test.cpp and cfg_test use the same table). Values from the alpha 5D-6 brief, section 14; "automatic zoom" and
// "Body Assist" are properties of the code (there is no automatic zoom, the assist is always on in Follow) and need no setting.
#include <cstring>
namespace shots{
struct KV{const char* key;float v;};
enum {CUSTOM=0,BROADCAST=1,HYBRID=2,CLASSIC=3,COUNT=4};
static const char* names[COUNT]={"Custom","Broadcast","Hybrid FPV","Classic Chase"};
// alpha.6.1: Classic Chase = Follow as the default: 6 m behind the rider (Distance 1.3 x 4.6 m = 5.98 m horizontal), 1.8 m above the smoothed ground under him (Terrain Follow),
// Consistent (nothing a corner, jump or standstill does moves the drone), the follower values of 1.3.2 (catch-up 3.4, acceleration 10.5, 75 m/s). Broadcast: 12 m (Distance 2.6), 4 m, stable height.
static const KV classic[]={{"follow_style",0},{"tl_track_auto",0},{"alt_ctrl",1},{"dist",1.3f},{"height",1.8f},{"chase",3.4f},{"accel",10.5f},{"maxspeed",75},
    {"sw_smooth",1},{"vtrack",100},{"swing",60}};
static const KV broadcast[]={{"follow_style",0},{"cc_auto",2},{"tl_track_auto",0},{"alt_ctrl",0},{"dist",2.6f},{"height",4.f},{"chase",1.f},{"accel",4.f},{"maxspeed",45},
    {"hz_follow",100},{"sw_smooth",1},{"orbit",65},{"swing",40},{"vtrack",60},{"ret_follow_free",2},{"ret_follow_lock",2}};
static const KV hybrid[]={{"follow_style",0},{"cc_auto",2},{"tl_track_auto",0},{"alt_ctrl",1},{"dist",1.05f},{"height",1.4f},{"chase",1.8f},{"accel",6.f},{"maxspeed",60},
    {"hz_follow",70},{"sw_smooth",1},{"vtrack",100},{"swing",0},{"ret_follow_free",2},{"ret_follow_lock",2}};
inline const KV* table(int k,int& n){if(k==CLASSIC){n=int(sizeof classic/sizeof*classic);return classic;}if(k==BROADCAST){n=int(sizeof broadcast/sizeof*broadcast);return broadcast;}if(k==HYBRID){n=int(sizeof hybrid/sizeof*hybrid);return hybrid;}n=0;return nullptr;}
// Does a change of this setting leave the shot preset (it becomes Custom)?
inline bool inShot(const char* key){for(int k=1;k<COUNT;k++){int n;auto t=table(k,n);for(int i=0;i<n;i++)if(!strcmp(t[i].key,key))return true;}return false;}
}
