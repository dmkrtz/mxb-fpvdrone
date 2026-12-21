#include <string>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <memory>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iomanip>
namespace i18n{static std::string tr(const char*s,const std::vector<std::string>& values={}){return s;}}
#include "../rtmodel.h"
int main(int argc,char**argv){int errors=0;
{parametric::Model rig;parametric::Node pivot;pivot.shape="group";pivot.animation=parametric::Node::Gimbal;pivot.minimum=-30;pivot.maximum=20;parametric::Node child;child.parent=0;child.position={0,0,2};rig.nodes={pivot,child};auto matrices=parametric::matrices(rig,0,200,0);auto point=matrices[1].point({0,0,0});if(std::abs(point.y-1)>1e-8||std::abs(point.z-std::sqrt(3.))>1e-8){std::cerr<<"Gimbal hierarchy regression\n";return 3;}}
for(int a=1;a<argc;a++){std::ifstream f(argv[a]);std::ostringstream s;s<<f.rdbuf();rtmodel::Model m;auto r=rtmodel::parse(s.str(),m);if(!r.ok){std::cerr<<"FAIL "<<argv[a]<<" "<<r.msg<<"\n";errors++;continue;}size_t triangles=0;parametric::Vec lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};double sum[6]={};if(m.param){auto matrices=parametric::matrices(*m.param);for(size_t i=0;i<m.param->nodes.size();i++){const auto&n=m.param->nodes[i];triangles+=n.mesh.size()/3;for(const auto&v:n.mesh){auto p=matrices[i].point(v.p);auto normal=matrices[i].normal(v.n);if(std::abs(parametric::length(normal)-1)>1e-8)errors++;lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};sum[0]+=v.p.x;sum[1]+=v.p.y;sum[2]+=v.p.z;sum[3]+=v.n.x;sum[4]+=v.n.y;sum[5]+=v.n.z;}}}std::cout<<std::setprecision(14)<<argv[a]<<" "<<(m.param?"parametric":"legacy")<<" "<<triangles<<" "<<lo.x<<" "<<lo.y<<" "<<lo.z<<" "<<hi.x<<" "<<hi.y<<" "<<hi.z;for(double v:sum)std::cout<<" "<<v;std::cout<<"\n";}return errors?1:0;}
