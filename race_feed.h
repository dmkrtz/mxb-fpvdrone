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
using Read=bool(*)(Frame*,Segment*,unsigned,int);
}
