#pragma once
// Alpha 6.1c: the drone across session changes. When a session ends or changes under a running drone (stage leaves 2: Training -> Race, a restart,
// the pits), the drone switches off - the game's camera and the rider feed start over. That used to be final: the player sat in the new session
// with no drone and had to press F6 again. Now the drone remembers that it was running ("armed") and comes back by itself once the same event
// (track + server) has a rider on the track again, for at most `window` seconds. Everything else stays as it was:
//   - the player's own F6 / Esc (or any other switch-on) disarms it - a drone the player switched off never returns by itself
//   - another track or server never resumes (the key differs)
//   - the window ends: no surprise minutes later
// Pure logic (no Windows): tools/resume_test.cpp checks it natively.
#include <string>
#include <algorithm>
namespace resume{
struct Keeper{
    bool armed=false;std::string key;double t=0;double onTrack=0;
    double window=90.0;      // seconds the drone waits for the session to come back
    double settle=1.0;       // seconds on the track (stage 2 with riders) before it comes back
    // The drone went off BECAUSE of a session change (not by the player).
    void arm(const std::string& eventKey){armed=true;key=eventKey;t=0;onTrack=0;}
    // The player switched the drone off or on: it never returns by itself after that.
    void disarm(){armed=false;t=onTrack=0;}
    // One frame. Returns true once: switch the drone on now (the caller does toggle(true)).
    bool update(bool enabled,int stage,bool track,const std::string& eventKey,double dt){
        if(enabled){disarm();return false;}
        if(!armed)return false;
        t+=dt;
        if(t>window){disarm();return false;}
        if(stage==2&&track&&eventKey==key)onTrack+=dt;else onTrack=0;
        if(onTrack>=settle){disarm();return true;}
        return false;}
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
