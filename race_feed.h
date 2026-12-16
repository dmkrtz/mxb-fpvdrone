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
using Read=bool(*)(Frame*,Segment*,unsigned,int);
}
