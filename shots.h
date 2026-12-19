#pragma once
// Coordinated Follow presets (alpha.5e): Broadcast and Hybrid FPV. A preset is a list of settings applied at once; nothing else. Pure data,
// no Windows (tools/broadcast_test.cpp and cfg_test use the same table). Values from the alpha 5D-6 brief, section 14; "automatic zoom" and
// "Body Assist" are properties of the code (there is no automatic zoom, the assist is always on in Follow) and need no setting.
#include <cstring>
namespace shots{
struct KV{const char* key;float v;};
enum {CUSTOM=0,BROADCAST=1,HYBRID=2,COUNT=3};
static const char* names[COUNT]={"Custom","Broadcast","Hybrid FPV"};
static const KV broadcast[]={{"follow_style",0},{"cc_auto",2},{"tl_track_auto",0},{"alt_ctrl",0},{"dist",1.5f},{"height",4.f},{"chase",1.f},{"accel",4.f},{"maxspeed",45},
    {"hz_follow",100},{"sw_smooth",1},{"orbit",0},{"vtrack",60},{"ret_follow_free",2},{"ret_follow_lock",2}};
static const KV hybrid[]={{"follow_style",0},{"cc_auto",2},{"tl_track_auto",0},{"alt_ctrl",1},{"dist",1.05f},{"height",1.4f},{"chase",1.8f},{"accel",6.f},{"maxspeed",60},
    {"hz_follow",70},{"sw_smooth",1},{"vtrack",100},{"ret_follow_free",2},{"ret_follow_lock",2}};
inline const KV* table(int k,int& n){if(k==BROADCAST){n=int(sizeof broadcast/sizeof*broadcast);return broadcast;}if(k==HYBRID){n=int(sizeof hybrid/sizeof*hybrid);return hybrid;}n=0;return nullptr;}
// Does a change of this setting leave the shot preset (it becomes Custom)?
inline bool inShot(const char* key){for(int k=1;k<COUNT;k++){int n;auto t=table(k,n);for(int i=0;i<n;i++)if(!strcmp(t[i].key,key))return true;}return false;}
}
