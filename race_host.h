#pragma once
#include <map>
#include <string>
#include "race_feed.h"
namespace race {
static std::mutex guard;
static Segment line[8192];
static Frame data;
static Rider local;
static Spectate spectate={-1,0};
static EventInfo event{};
static int ownCand=-1,ownHits=0;   // own number by position: the same rider 10 times in a row
static void setOwn(int n){if(event.ownNum!=n){event.ownNum=n;InterlockedIncrement(&event.stamp);}}
static ULONGLONG localTime;
static void reset(bool track){
    std::lock_guard lock(guard);
    data.count=0;localTime=data.stamp=0;spectate.num=-1;
    if(track){++data.revision;data.segments=0;}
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
    // the own race number by position: the rider at the own bike (< 2 m, the next one > 4 m away), 10 times in a row
    if(race::localTime&&d.stamp-race::localTime<500&&race::event.ownNum<=0){
        int best=-1;float d1=1e9f,d2=1e9f;
        for(int i=0;i<d.count;i++){float dx=d.riders[i].x-race::local.x,dz=d.riders[i].z-race::local.z,q=dx*dx+dz*dz;
            if(q<d1){d2=d1;d1=q;best=d.riders[i].id;}else if(q<d2)d2=q;}
        if(best>0&&d1<4&&d2>16){if(best==race::ownCand)race::ownHits++;else{race::ownCand=best;race::ownHits=1;}
            if(race::ownHits>=10)race::setOwn(best);}
    }
}
API void RunTelemetry(void* p,int bytes,float,float progress){
    if(!p||bytes<100)return;
    float xyz[3],yaw;
    memcpy(xyz,(char*)p+24,12);memcpy(&yaw,(char*)p+96,4);
    std::lock_guard lock(race::guard);
    race::local={-100001,xyz[0],xyz[1],xyz[2],yaw,progress,0};
    race::localTime=GetTickCount64();
}
// Official API: int SpectateVehicles(int n, SPluginsSpectateVehicle_t* v {int raceNum; char name[100]}, int current, int* select).
// The game calls it with the current selection: a click in its standings (or MXB-MRP3 asking for a rider) shows up
// as a new selection. We only read it (return 0 = no change requested).
API int SpectateVehicles(int n,void* v,int cur,int*){
    if(!v||n<=0||n>128||cur<0||cur>=n)return 0;
    int num=*(int*)((char*)v+cur*104);
    if(num!=race::spectate.num){race::spectate.num=num;InterlockedIncrement(&race::spectate.stamp);}
    return 0;
}
// Official API: SPluginsRaceAddEntry_t {int m_iRaceNum; char m_szName[100]; ...}
namespace race{static std::map<int,std::string> names;}
API void RaceAddEntry(void* p,int bytes){
    if(!p||bytes<104)return;
    char n[101]={};memcpy(n,(char*)p+4,100);
    std::lock_guard lock(race::guard);race::names[*(int*)p]=n;
    // the own race number by name: the only entry with the rider name of EventInit
    if(race::event.rider[0]){int hit=-1,k=0;for(auto& e:race::names)if(e.second==race::event.rider){hit=e.first;k++;}if(k==1&&hit>0)race::setOwn(hit);}
}
API void RaceRemoveEntry(int num){std::lock_guard lock(race::guard);race::names.erase(num);if(race::event.ownNum==num)race::setOwn(-1);}
static int riderName(int num,char* out,int cap){
    std::lock_guard lock(race::guard);
    auto it=race::names.find(num);if(it==race::names.end()||!out||cap<2)return 0;
    snprintf(out,cap,"%s",it->second.c_str());return 1;
}
API void RaceDeinit(){race::names.clear();race::reset(true);race::setOwn(-1);race::ownCand=-1;race::ownHits=0;}
// SPluginsEventInit (what TrackTalk reads too): rider name at 0, track id 444, track name 544, server 652, GUID 720.
static void eventInit(const void* p,int size){
    auto& e=race::event;
    auto cp=[&](char* dst,size_t cap,int off,int len){memset(dst,0,cap);if(p&&size>=off+len){memcpy(dst,(const char*)p+off,std::min<size_t>(cap-1,size_t(len)));dst[cap-1]=0;}};
    cp(e.rider,sizeof e.rider,0,100);cp(e.trackId,sizeof e.trackId,444,100);cp(e.track,sizeof e.track,544,100);
    cp(e.server,sizeof e.server,652,64);cp(e.guid,sizeof e.guid,720,19);
    if(strlen(e.guid)!=18||strncmp(e.guid,"FF",2))e.guid[0]=0;
    e.ownNum=-1;race::ownCand=-1;race::ownHits=0;InterlockedIncrement(&e.stamp);
}
static void eventDeinit(){auto& e=race::event;e.rider[0]=e.trackId[0]=e.track[0]=e.server[0]=e.guid[0]=0;e.ownNum=-1;InterlockedIncrement(&e.stamp);}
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
