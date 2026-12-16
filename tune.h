#pragma once
// Tunable camera parameters with presets, shown in MXB-UI's plugin settings (F8).
// Uses Poll() (no callback): the core is hot-reloaded, a callback would pin a stale module.
#include "mxbui_plugin_api.h"
#include <string>
#include <cstdio>
namespace tune {
struct P{const char* id;const char* label;const char* page;float v,mn,mx,st;const char* fmt;float def[3];};
// def: Smooth, Balanced, Aggressive
static P ps[]={
 {"dist","Follow distance","follow",1,.5f,2,.05f,"%.2fx",{1.25f,1.f,.8f}},
 {"height","Follow height","follow",1.4f,.5f,4,.1f,"%.1f m",{1.4f,1.4f,1.4f}},
 {"chase","Catch-up strength","follow",3.6f,1,6,.1f,"%.1f",{3.f,3.6f,4.4f}},
 {"maxspeed","Max speed","follow",70,20,100,5,"%.0f m/s",{60,70,85}},
 {"accel","Acceleration","follow",9,2,14,.5f,"%.1f",{7,9,12}},
 {"anticip","Corner anticipation","follow",1,0,2,.05f,"%.2f",{.8f,1,1.3f}},
 {"swing","Corner swing","follow",.05f,0,.15f,.01f,"%.2f",{.04f,.05f,.06f}},
 {"bank","Share of bike lean","look",.55f,0,1,.05f,"%.2f",{.5f,.55f,.6f}},
 {"lookgain","Look response","look",7,2,20,.5f,"%.1f",{5,7,10}},
 {"lookrate","Max turn rate","look",6,1,12,.5f,"%.1f rad/s",{4.5f,6,8}},
 {"jumpclimb","Climb before jumps","jumps",1.2f,0,4,.1f,"%.1f m",{1.f,1.2f,1.6f}},
 {"jumpback","Hang back before jumps","jumps",2,0,6,.25f,"%.2f m",{2.5f,2,1.5f}},
 {"jumpreact","Jump reaction","jumps",7,1,15,.5f,"%.1f",{5,7,10}},
 {"airfollow","Follow airborne rider","jumps",.8f,0,1.5f,.05f,"%.2f",{.6f,.8f,1.f}},
 {"manual","Free flight speed","free",18,5,60,1,"%.0f m/s",{12,18,25}},
 {"boost","Boost speed","free",45,10,120,5,"%.0f m/s",{35,45,60}},
};
static const char* presetNames[]={"Smooth","Balanced","Aggressive","Custom"};
static int preset=1;
inline float g(const char* id){for(auto&p:ps)if(!strcmp(p.id,id))return p.v;return 0;}
static fs::path file;
static const MXBUI_Api* ui;static int handle;
static void save(){if(auto f=_wfopen(file.c_str(),L"w")){fprintf(f,"preset=%d\n",preset);for(auto&p:ps)fprintf(f,"%s=%g\n",p.id,p.v);fclose(f);}}
static void apply(int k){preset=k;if(k<3)for(auto&p:ps)p.v=p.def[k];}
static void load(const fs::path& root){
    file=root/L"fpvdrone_settings.ini";apply(1);
    if(auto f=_wfopen(file.c_str(),L"r")){char l[128];while(fgets(l,sizeof l,f)){char k[64];float v;
        if(sscanf(l,"%63[^=]=%f",k,&v)==2){if(!strcmp(k,"preset"))preset=int(v);else for(auto&p:ps)if(!strcmp(p.id,k))p.v=std::clamp(v,p.mn,p.mx);}}fclose(f);}
}
static std::string json(){
    std::string s="{\"pages\":[";const char* pg[][2]={{"follow","Follower"},{"jumps","Jumps"},{"look","Camera turn"},{"free","Free flight"}};
    for(int i=0;i<4;i++){
        s+=std::string(i?",":"")+"{\"id\":\""+pg[i][0]+"\",\"label\":\""+pg[i][1]+"\",\"items\":[";bool first=true;
        if(i==0){s+="{\"type\":\"choice\",\"id\":\"preset\",\"label\":\"Preset\",\"style\":\"dropdown\",\"value\":"+std::to_string(preset)+",\"options\":[\"Smooth\",\"Balanced\",\"Aggressive\",\"Custom\"]}";first=false;}
        for(auto&p:ps)if(!strcmp(p.page,pg[i][0])){char t[64],b[512];snprintf(t,64,p.fmt,p.v);
            bool mod=preset<3?false:fabsf(p.v-p.def[1])>1e-4f;
            snprintf(b,512,"%s{\"type\":\"number\",\"id\":\"%s\",\"label\":\"%s\",\"value\":%g,\"min\":%g,\"max\":%g,\"step\":%g,\"text\":\"%s\",\"slider\":true,\"modified\":%s}",
                first?"":",",p.id,p.label,p.v,p.mn,p.mx,p.st,t,mod?"true":"false");s+=b;first=false;}
        s+="]}";
    }
    s+="],\"profiles\":{\"label\":\"Preset\",\"list\":[\"Smooth\",\"Balanced\",\"Aggressive\",\"Custom\"],\"active\":"+std::to_string(preset)+"},";
    s+="\"actions\":[{\"id\":\"reset\",\"label\":\"Reset to preset\"}],\"status\":\"Preset: "+std::string(presetNames[preset])+"\"}";
    return s;
}
static float num(const char* e,const char* key){auto p=strstr(e,key);return p?float(atof(p+strlen(key))):0;}
static void tick(){
    if(!ui){static ULONGLONG next;auto now=GetTickCount64();if(now<next)return;next=now+2000;
        if((ui=MXBUI_Load())){handle=ui->Register("fpvdrone","MXB FPV Drone",FPV_VERSION,"");if(handle<=0){ui=nullptr;return;}ui->Publish(handle,json().c_str());}else return;}
    char e[512];bool changed=false;
    while(ui->Poll(handle,e,sizeof e)>0){
        if(strstr(e,"\"type\":\"set\"")){char id[40]{};if(auto q=strstr(e,"\"id\":\""))sscanf(q+6,"%39[^\"]",id);
            if(!strcmp(id,"preset")){int k=int(num(e,"\"value\":"));if(k>=0&&k<4){apply(k);changed=true;}}
            for(auto&p:ps)if(!strcmp(p.id,id)){p.v=std::clamp(num(e,"\"value\":"),p.mn,p.mx);preset=3;changed=true;}}
        else if(strstr(e,"\"type\":\"profile\"")){int k=int(num(e,"\"index\":"));if(k>=0&&k<4){apply(k);changed=true;}}
        else if(strstr(e,"\"type\":\"action\"")){apply(preset<3?preset:1);changed=true;}
        else if(strstr(e,"\"type\":\"open\"")){ui->Publish(handle,json().c_str());}
    }
    if(changed){save();ui->Publish(handle,json().c_str());}
}
static void shutdown(){if(ui&&handle>0)ui->Unregister(handle);ui=nullptr;handle=0;}
}
