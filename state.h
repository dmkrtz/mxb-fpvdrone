#pragma once
// State model of 1.4 (concept section 3), alpha.2: the axes of the drone's state as separate values, derived each frame from the
// variables of 1.3.2 (which still fly the drone). Nothing reads it for flying yet; later milestones move one axis after the other
// from the old variables to this model. Pure C++, tools/state_test.cpp runs it natively.
#include <cstdint>
#include <cmath>
namespace state {
enum class FlightMode:uint8_t{Stabilized=0,Acro=1,Angle=2,Horizon=3,AcroTrainer=4};   // = tune::fmode (ints unchanged; Race will be an Acro preset)
enum class Autopilot:uint8_t{Manual,Watch,Follow,Land};
enum class CameraControl:uint8_t{Fixed,FreeLook,TargetLock};
enum class BodyHeading:uint8_t{MovementDirection,HeadingLock};
enum class CameraView:uint8_t{Fpv,Third,Action,TopDown};                              // = drone::view
enum class ControlLayout:uint8_t{Game,Mode2};                                         // = tune::layout
enum class ReturnBehavior:uint8_t{Hold,Spring,SmoothReturn};

// What 1.3.2 keeps in its own variables (filled by drone.h, one call per frame).
struct Legacy{int chaseMode=0;bool landing=false,freeLand=false,acroActive=false;int fmode=0,view=0,layout=0;bool cinema=false;};
// The separate axes. cc / bh / rb are the stored settings (cfg: cc_manual, cc_auto, body_heading, return_*), the rest is live.
struct State{
    FlightMode fm=FlightMode::Stabilized;Autopilot ap=Autopilot::Manual;CameraControl cc=CameraControl::Fixed;BodyHeading bh=BodyHeading::MovementDirection;
    CameraView cv=CameraView::Fpv;ControlLayout cl=ControlLayout::Game;ReturnBehavior rb=ReturnBehavior::Hold;bool actionGimbal=false;
};
// Stored settings of the camera axes (tune parameters, cfg_ver 2). alpha.4: cc_manual / cc_auto are the live camera control (1.3.2's `cinema` only mirrors cc_manual).
struct Settings{int ccManual=0,ccAuto=2,bodyHeading=0,returnManual=0,returnAuto=1;bool actionGimbal=false;};

inline State derive(const Legacy& l,const Settings& s){
    State o;
    o.fm=FlightMode(l.fmode<0?0:l.fmode>4?4:l.fmode);
    // Land: "land here" in acro (landing) or free flight to a spot (freeLand); a locked rider is Follow (1.3.2 mode 2) / Watch (1).
    o.ap=l.chaseMode==2?Autopilot::Follow:l.chaseMode==1?Autopilot::Watch:(l.landing||l.freeLand)?Autopilot::Land:Autopilot::Manual;
    o.cv=CameraView(l.view&3);o.cl=l.layout?ControlLayout::Mode2:ControlLayout::Game;
    o.bh=s.bodyHeading?BodyHeading::HeadingLock:BodyHeading::MovementDirection;
    o.rb=ReturnBehavior(s.returnManual<0?0:s.returnManual>2?2:s.returnManual);
    o.actionGimbal=s.actionGimbal;
    // Camera Control: manual flight = the cinema switch (Free Look) - only in Stabilized, acro cameras are fixed; Watch / Follow = the
    // automatic setting (Target Lock, what the follower's look is today); Land fixed.
    // alpha.4: the stored cc_manual (0 Fixed, 1 Free Look, 2 Target Lock) is the live value (Legacy::cinema is no longer read); acro cameras are fixed
    if(o.ap==Autopilot::Manual){int cm=s.ccManual<0?0:s.ccManual>2?2:s.ccManual;
        o.cc=(!l.acroActive&&o.fm==FlightMode::Stabilized)?CameraControl(cm):CameraControl::Fixed;}
    else if(o.ap==Autopilot::Land)o.cc=CameraControl::Fixed;
    else o.cc=CameraControl(s.ccAuto<0?0:s.ccAuto>2?2:s.ccAuto);
    return o;
}
// Concept 3.2: is the combination allowed? (the checks the later state machine uses; here only for the log / tests)
inline bool valid(const State& s,bool acroActive){
    bool acroFamily=s.fm!=FlightMode::Stabilized;
    if(acroActive&&(s.ap==Autopilot::Watch||s.ap==Autopilot::Follow))return false;   // acro and Watch / Follow never at once (Land in acro is allowed)
    if(s.ap==Autopilot::Land&&s.cc!=CameraControl::Fixed)return false;
    if(acroFamily&&s.ap==Autopilot::Manual&&acroActive&&s.cc!=CameraControl::Fixed)return false;
    return true;
}
}
