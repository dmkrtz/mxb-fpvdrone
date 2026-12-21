#include "../parametric_lighting.h"
#include <iostream>
#include <iomanip>
int main(){double bx,by,bz,nx,ny,nz,vx,vy,vz,spec,shin;int emissive;while(std::cin>>bx>>by>>bz>>nx>>ny>>nz>>vx>>vy>>vz>>spec>>shin>>emissive){parametric::Material m;m.spec=spec;m.shin=shin;m.emissive=emissive;auto c=parametric::shade({bx,by,bz},{nx,ny,nz},{vx,vy,vz},m);std::cout<<std::setprecision(16)<<c.x<<" "<<c.y<<" "<<c.z<<"\n";}return 0;}
