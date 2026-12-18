#pragma once
namespace race {
struct Segment { int type; float length,radius,angle,x,z,height; };
struct Rider { int id; float x,y,z,yaw,progress; int crashed; };
struct Frame {
    unsigned revision;
    int count,segments;
    unsigned long long stamp;
    Rider riders[128];
};
// The rider the game currently spectates (clicked in its standings or in MXB-MRP3): the
// SpectateVehicles callback only reads it. num = race number or -1, stamp counts changes.
struct Spectate { volatile int num; volatile long stamp; };
// ABI 7: what the game tells every plugin about the event (EventInit) plus the own race number
// (the loader finds it: the only entry with the own name, else the rider at the own bike's position).
// Strings are zero-terminated; stamp counts changes. Written by the loader, read by the core.
struct EventInfo { char rider[100],trackId[100],track[100],server[64],guid[20]; volatile int ownNum; volatile long stamp; };
using Read=bool(*)(Frame*,Segment*,unsigned,int);
}
