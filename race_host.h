#pragma once
#include <map>
#include <string>
#include "race_feed.h"
namespace race {
static std::mutex guard;
static Segment line[8192];
static Frame data;
static Rider local;
static ULONGLONG localTime;
static void reset(bool track){
    std::lock_guard lock(guard);
    data.count=0;localTime=data.stamp=0;
    if(track){++data.revision;data.segments=0;ground::seen.clear();}
}
}
API void TrackCenterline(int n,race::Segment* segments,void*){
    std::lock_guard lock(race::guard);
    race::data.segments=segments && n>0 && n<=8192?n:0;
    if(race::data.segments)memcpy(race::line,segments,n*sizeof(*segments));
    ++race::data.revision;
}
API void RaceTrackPosition(int n,void* array,int stride){
    std::lock_guard lock(race::guard);
    auto& d=race::data;
    d.count=array && n>0 && n<=128 && stride>=int(sizeof(race::Rider)) && stride<=4096?n:0;
    for(int i=0;i<d.count;i++)memcpy(d.riders+i,(char*)array+i*stride,sizeof(race::Rider));
    d.stamp=GetTickCount64();
}
API void RunTelemetry(void* p,int bytes,float,float progress){
    if(!p||bytes<100)return;
    float xyz[3],yaw;
    memcpy(xyz,(char*)p+24,12);memcpy(&yaw,(char*)p+96,4);
    std::lock_guard lock(race::guard);
    race::local={-100001,xyz[0],xyz[1],xyz[2],yaw,progress,0};
    race::localTime=GetTickCount64();
}
// Official API: SPluginsRaceAddEntry_t {int m_iRaceNum; char m_szName[100]; ...}
namespace race{static std::map<int,std::string> names;}
API void RaceAddEntry(void* p,int bytes){
    if(!p||bytes<104)return;
    char n[101]={};memcpy(n,(char*)p+4,100);
    std::lock_guard lock(race::guard);race::names[*(int*)p]=n;
}
API void RaceRemoveEntry(int num){std::lock_guard lock(race::guard);race::names.erase(num);}
static int riderName(int num,char* out,int cap){
    std::lock_guard lock(race::guard);
    auto it=race::names.find(num);if(it==race::names.end()||!out||cap<2)return 0;
    snprintf(out,cap,"%s",it->second.c_str());return 1;
}
API void RaceDeinit(){race::names.clear();race::reset(true);}
static bool readRace(race::Frame* out,race::Segment* dst,unsigned rev,int capacity){
    std::lock_guard lock(race::guard);
    *out=race::data;
    if(out->revision!=rev && out->segments){
        if(!dst||capacity<out->segments)return false;
        memcpy(dst,race::line,out->segments*sizeof(*dst));
    }
    auto now=GetTickCount64();
    if(now-out->stamp>700)out->count=0;
    if(!out->count && race::localTime && now-race::localTime<700){
        out->count=1;out->riders[0]=race::local;out->stamp=race::localTime;
    }
    return true;
}
