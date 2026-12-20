#pragma once
// Keep the event identity from before teardown. Only an unconfirmed menu gap expires.
#include <string>
#include <algorithm>
namespace resume{
struct Keeper{
    bool armed=false;std::string key;double t=0;double onTrack=0;
    double window=90.0;      // seconds allowed without an identified event
    double settle=1.0;       // seconds in a live scene before it comes back
    // The drone went off BECAUSE of a session change (not by the player).
    void arm(const std::string& eventKey){armed=true;key=eventKey;t=0;onTrack=0;}
    // The player switched the drone off or on: it never returns by itself after that.
    void disarm(){armed=false;t=onTrack=0;}
    // One frame. Returns true once: switch the drone on now (the caller does toggle(true)).
    bool update(bool enabled,int stage,bool track,const std::string& eventKey,double dt){
        if(enabled){disarm();return false;}
        if(!armed)return false;
        const bool known=!eventKey.empty()&&eventKey!="||";
        if(stage==0||!known){
            onTrack=0;
            if((t+=dt)>window)disarm();
            return false;
        }
        if(eventKey!=key){disarm();return false;}
        t=0;
        if((stage==1||stage==2)&&track)onTrack+=dt;else onTrack=0;
        if(onTrack>=settle){disarm();return true;}
        return false;}
};
// Server-list spectators and menu replays both use stage 0. RaceDeinit clears
// the feed timestamp. An empty field alone is not evidence that the replay ended.
struct EmptyScene{
    double absent=0;
    bool closed(int stage,int count,bool feed,bool scene,double dt){
        if(stage!=0||count>0||(feed&&scene)){absent=0;return false;}
        absent+=dt;
        return absent>=3.;
    }
};
// Event teardown guard (alpha.6.1c). A spectator log ended 8 lines after the race feed fell from 15 riders to 0 (the audio stopped at the same moment): the game was
// taking the event apart and died while the drone still held the camera. The feed also drops to 0 harmlessly (a session change that goes on), so the guard does not
// switch the drone off: for `hold` seconds after such a drop the drone lets go of the game camera and touches nothing (no camera / FOV writes, no drawing).
struct Guard{
    int peak=0;double left=0;double hold=3.0;int minRiders=3;
    // One frame; true = hands off now. Only outside the player's own riding (stage 2 is a rider who left the track area: not an event teardown).
    bool update(int riders,int stage,double dt){
        if(riders>0)peak=std::max(peak,riders);
        else if(stage==2)peak=0;
        else if(peak>=minRiders){left=hold;peak=0;}
        else peak=0;
        if(left>0){left-=dt;return true;}
        return false;}
};
}
