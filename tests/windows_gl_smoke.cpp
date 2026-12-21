// Optional real WGL smoke render; run in an interactive Windows/Wine graphics session.
#include <windows.h>
#include <GL/gl.h>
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
namespace i18n{static std::string tr(const char*s,const std::vector<std::string>& values={}){return s;}}
#include "../rtmodel.h"
#include "../parametric_lighting.h"
namespace acro{static bool active=true,armed=false;}
namespace model{static float S=1.2f,alpha=1,camTilt=0,camPan=0,base[3];
static void mat(float r,float g,float b,float,float){base[0]=r;base[1]=g;base[2]=b;}
static void nrm(float x,float y,float z){float d=.7f+.7f*std::max(0.f,x*.35f+y*.85f+z*.4f);glColor4f(base[0]*d,base[1]*d,base[2]*d,alpha);}
static void vtx(float x,float y,float z){glVertex3f(x*S,y*S,z*S);}
#include "../parametric_draw.h"
}
#pragma pack(push,1)
struct Bmp{WORD type=0x4d42;DWORD size=54+512*512*3;WORD r1=0,r2=0;DWORD offset=54,header=40;LONG width=512,height=512;WORD planes=1,bits=24;DWORD compression=0,bytes=512*512*3;LONG x=2835,y=2835;DWORD colors=0,important=0;};
#pragma pack(pop)
int main(int argc,char**argv){WNDCLASSA wc{};wc.lpfnWndProc=DefWindowProcA;wc.hInstance=GetModuleHandleA(nullptr);wc.lpszClassName="MXBParametricSmoke";wc.style=CS_OWNDC;RegisterClassA(&wc);HWND window=CreateWindowA(wc.lpszClassName,"Parametric smoke",WS_OVERLAPPEDWINDOW,0,0,540,560,nullptr,nullptr,wc.hInstance,nullptr);HDC dc=GetDC(window);PIXELFORMATDESCRIPTOR pfd{sizeof pfd,1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,24};pfd.cDepthBits=24;int pf=ChoosePixelFormat(dc,&pfd);if(!pf||!SetPixelFormat(dc,pf,&pfd))return 2;HGLRC context=wglCreateContext(dc);if(!context||!wglMakeCurrent(dc,context)){std::cerr<<"No WGL context: "<<GetLastError()<<"\n";return 3;}ShowWindow(window,SW_SHOW);UpdateWindow(window);std::cout<<"GL "<<glGetString(GL_VERSION)<<" / "<<glGetString(GL_RENDERER)<<"\n";
for(int i=1;i<argc;i++){std::ifstream f(argv[i]);std::ostringstream s;s<<f.rdbuf();rtmodel::Model m;auto parsed=rtmodel::parse(s.str(),m);if(!parsed.ok||!m.param)return 4;const auto&model=*m.param;glViewport(0,0,512,512);glClearColor(.12f,.14f,.16f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-.027,.027,-.027,.027,.1,100);glMatrixMode(GL_MODELVIEW);glLoadIdentity();glTranslatef(0,0,-float(model.radius)*.0042f);glRotatef(24,1,0,0);glRotatef(-35,0,1,0);glTranslatef(-float(model.center.x)*.001f,-float(model.center.y)*.001f,-float(model.center.z)*.001f);const double distance=model.radius*4.2;parametric::Vec eye=model.center+parametric::Vec{std::sin(35*parametric::PI/180)*std::cos(24*parametric::PI/180)*distance,std::sin(24*parametric::PI/180)*distance,std::cos(35*parametric::PI/180)*std::cos(24*parametric::PI/180)*distance};model::parametricDraw(model,eye);glFinish();std::vector<unsigned char>pixels(512*512*3);glReadPixels(0,0,512,512,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());auto error=glGetError();size_t drawn=0;for(size_t p=0;p<pixels.size();p+=3){if(std::abs(int(pixels[p])-31)+std::abs(int(pixels[p+1])-36)+std::abs(int(pixels[p+2])-41)>12)drawn++;std::swap(pixels[p],pixels[p+2]);}if(error||drawn<500){std::cerr<<"GL render failed "<<error<<" pixels="<<drawn<<"\n";return 5;}std::string path=argv[i];size_t slash=path.find_last_of("/\\");std::string output=path.substr(slash==std::string::npos?0:slash+1)+".bmp";std::ofstream image(output,std::ios::binary);Bmp header;image.write((char*)&header,sizeof header);image.write((char*)pixels.data(),pixels.size());std::cout<<"PASS WGL "<<path<<" pixels="<<drawn<<" image="<<output<<"\n";}
wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);return 0;}
