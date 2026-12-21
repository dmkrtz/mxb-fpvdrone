// MSVC integration test. Compile like core.cpp as a console executable.
// TRACE_ONLY builds against 6.1d as well. A fixed clock gives comparable frame traces.
#include <windows.h>
static LONGLONG micros;
static BOOL WINAPI testCounter(LARGE_INTEGER* t){t->QuadPart=micros;return TRUE;}
static BOOL WINAPI testFrequency(LARGE_INTEGER* t){t->QuadPart=1000000;return TRUE;}
#define QueryPerformanceCounter testCounter
#define QueryPerformanceFrequency testFrequency
#include "../core.cpp"
#undef QueryPerformanceCounter
#undef QueryPerformanceFrequency
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed at %d: %s\n",__LINE__,#x);return 1;}}while(0)

int main(int argc,char** argv){
    using namespace chase;
    Host host{};host.log=[](const char*){};H=&host;
    const int fps=argc>1?atoi(argv[1]):60;
    const int shot=argc>2?atoi(argv[2]):shots::CLASSIC;
    useLine=argc<=3||atoi(argv[3])!=0;
    tune::apply(1);tune::applyShot(shot);
    chase::frame.count=1;chase::frame.segments=1;line[0]={1,125.663706f,20,0,0,0,0};buildPath();
    auto& r=chase::frame.riders[0];r.id=7;
    float eye[3]={0,2,-6},vel[3]={},proj[16]={},yaw=0,pitch=0,roll=0;
    float camera[16]={};camera[0]=camera[5]=camera[10]=camera[15]=1;
    proj[0]=.818f;proj[5]=1.455f;
    auto tick=[&](bool a=false,bool y=false){
        micros+=1000000/fps;chase::frame.stamp=micros/1000;
        return update(a,y,false,false,0,0,0,1.f/fps,camera,proj,eye,vel,0,yaw,yaw,pitch,roll);
    };
    preferId=r.id;
    for(int i=0;i<fps*12;i++){
        float t=float(i)/fps;
        r.progress=fmodf(t*12/total,1.f);V pt=at(r.progress*total);
        r.x=pt.x;r.z=pt.z;r.y=std::max(0.f,3.f-5.f*(t-4)*(t-4));
        tick(i==0,i==6*fps||i==9*fps);
        CHECK(mode==((i>=6*fps&&i<9*fps)?1:2));
        for(float x:{eye[0],eye[1],eye[2],vel[0],vel[1],vel[2],yaw,pitch,roll,orbitA}){
            CHECK(std::isfinite(x));printf("%a ",double(x));
        }
        puts("");
    }
#ifndef TRACE_ONLY
    // Check the displayed keys against the actual action mapping in each mode.
    for(bool modern:{false,true})for(int m:{0,1,2}){
        mode=m;
        const auto h=hud::keyboardHints(modern);
        CHECK(!wcscmp(h[1].key,L"L")&&!wcscmp(h[2].key,L"F"));
        CHECK(h[1].label==((m==2||(!modern&&m==1))?L"Release":L"Follow"));
        CHECK(h[2].label==(m==1?(modern?L"Release":L"Follow"):L"Watch"));
    }
    mode=2;
    // Invalid line after a valid corner: discard its ramp and decay curvature.
    useLine=true;r.progress=-1;antTurn14=2;rampAhead=.4f;tick();
    CHECK(!dbgOk&&rampAhead==0&&antTurn14<2);
    r.crashed=1;tick();CHECK(crashR>0);
    chase::frame.riders[1]=r;chase::frame.riders[1].id=9;chase::frame.riders[1].x+=20;chase::frame.count=2;
    pickId=9;tick();CHECK(id==9&&crashR>10);
    man.ang=1;switchT=10;tick(true);CHECK(!mode);tick();
    preferId=9;tick(true);CHECK(mode==2&&man.ang==0&&switchT==0);
    // A brief empty packet keeps the lock. A sustained empty field releases it.
    chase::frame.count=0;
    for(int i=0;i<fps/4;i++)tick();
    CHECK(mode==2);
    for(int i=0;i<fps/2;i++)tick();
    CHECK(!mode&&vel[0]==0&&vel[1]==0&&vel[2]==0);
    tune::applyShot(shots::CLASSIC);tune::resetPreset();
    CHECK(tune::g("dist")==1.3f&&tune::g("swing")==60);
    tune::applyShot(shots::BROADCAST);tune::resetPreset();
    CHECK(tune::g("dist")==2.6f&&tune::g("height")==4);
    tune::setP("ctrl_scheme",1);tune::setP("rate",1000);tune::setP("key_menu",45);
    tune::resetAcroPage();
    CHECK(tune::g("rate")==670&&tune::g("ctrl_scheme")==1&&tune::g("key_menu")==45);
    CHECK(tune::g("shot_preset")==shots::BROADCAST&&tune::g("dist")==2.6f);
    tune::apply(1);CHECK(tune::g("shot_preset")==0);
    // Stand in for a slow worker with an unsignalled waitable handle. No network.
    HANDLE done=CreateEventW(nullptr,TRUE,FALSE,nullptr);CHECK(done);
    online::netThread=done;online::running=1;online::quit=0;
    CHECK(!online::stop(0)&&online::running&&online::quit);
    online::start();CHECK(online::netThread==done&&online::quit);
    CHECK(SetEvent(done));
    CHECK(online::stop(0)&&!online::running&&!online::netThread);
#endif
}
