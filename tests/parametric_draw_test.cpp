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
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
namespace i18n{static std::string tr(const char*s,const std::vector<std::string>& values={}){return s;}}
#include "../rtmodel.h"
#include "../parametric_lighting.h"
using ULONGLONG=unsigned long long;static ULONGLONG clockMs=100;static ULONGLONG GetTickCount64(){clockMs+=16;return clockMs;}
static bool srgbEnabled=true;static const unsigned char*glGetString(int){return (const unsigned char*)"4.5";}static bool glIsEnabled(int){return srgbEnabled;}
enum{GL_VERSION,GL_EXTENSIONS,GL_DEPTH_TEST,GL_LEQUAL,GL_TEXTURE_2D,GL_CULL_FACE,GL_BLEND,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_TRIANGLES,GL_TRUE,GL_FALSE,GL_ONE,GL_TRIANGLE_FAN};static void glVertex3f(float x,float y,float z){assert(std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z));}
static void glEnable(int e){if(e==0x8DB9)srgbEnabled=true;}static void glDisable(int e){if(e==0x8DB9)srgbEnabled=false;}static void glDepthFunc(int){}static void glDepthMask(int){}static void glColorMask(int,int,int,int){}static void glBlendFunc(int,int){}static void glBegin(int){}static void glEnd(){}static void glColor4f(float r,float g,float b,float a){assert(std::isfinite(r)&&std::isfinite(g)&&std::isfinite(b)&&std::isfinite(a));assert(r>=0&&r<=1&&g>=0&&g<=1&&b>=0&&b<=1&&a>=0&&a<=1);assert(!srgbEnabled);}
namespace tune{static float g(const char*){return 100.f;}}
namespace acro{static bool active=false,armed=true;}
namespace model{static float S=1.2f,alpha=1,camTilt=0,camPan=0,sizeMul=1;static float O[3],U[3][3]={{1,0,0},{0,1,0},{0,0,1}},Vd[3]={0,0,1},nativeEyeWorld[3]={0,.3f,1.f};static size_t submitted=0;
static void mat(float,float,float,float,float){}static void nrm(float x,float y,float z){assert(std::abs(std::sqrt(x*x+y*y+z*z)-1)<1e-4);}
static void vtx(float x,float y,float z){assert(std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z));submitted++;}
#include "../parametric_draw.h"
}
// Coloured blade tips belong to the rotor: they turn with it, and one of them per rotor carries the band drawn at speed.
static void checkTips(const std::string& file,const parametric::Model& m){
    size_t inFile=0,tips=0;for(size_t at=0;(at=file.find("\"tip\"",at))!=std::string::npos;at++){size_t k=file.find_last_not_of(" \t\r\n",at-1);if(file[k]==':'&&k>=6&&file.compare(k-6,6,"\"role\"")==0)inFile++;}
    const auto still=parametric::matrices(m),turned=parametric::matrices(m,.5);
    for(size_t i=0;i<m.nodes.size();i++){const auto&n=m.nodes[i];if(!n.tip)continue;tips++;
        assert(m.nodes[n.parent].animation==parametric::Node::Rotor);
        const auto hub=still[n.parent].point({0,0,0}),a=still[i].point({0,0,0}),b=turned[i].point({0,0,0});
        const double r=parametric::length(a-hub);assert(std::abs(parametric::length(b-hub)-r)<1e-6);assert(std::abs(parametric::length(b-a)-2*r*std::sin(.25))<.05);
        bool band=false;for(const auto&o:m.nodes)if(o.tip&&o.parent==n.parent&&o.ringOut>0)band=band||(o.ringIn>0&&o.ringIn<r&&o.ringOut>r);assert(band);}
    assert(tips==inFile);if(tips)std::cout<<"     "<<tips<<" blade tips turn\n";
}
int main(int argc,char**argv){for(int i=1;i<argc;i++){std::ifstream f(argv[i]);std::ostringstream s;s<<f.rdbuf();rtmodel::Model m;auto result=rtmodel::parse(s.str(),m);if(!result.ok||!m.param)return 1;checkTips(s.str(),*m.param);model::submitted=0;model::parametricDraw(*m.param);if(!model::submitted||model::S!=1.2f||model::alpha!=1||!srgbEnabled)return 2;for(int frame=0;frame<60;frame++){model::parametricDraw(*m.param);clockMs+=16;}std::cout<<"PASS draw "<<argv[i]<<" vertices="<<model::submitted<<"\n";}return 0;}
