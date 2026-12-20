// Offline check of the drone sound synth (buzz.h): renders a flight profile to a WAV
// and reports peak / NaN / render cost. Build: see tools/buzz_test.ps1
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace fx{static void note(const char*,...){}}
namespace tune{static bool soundOn=true;static float soundVol=.5f;}
namespace acro{static bool active=false,armed=true;static float thrustG=1.f;}
namespace chase{inline float wrap(float a){return a;}}
namespace drone{static bool enabled,init;static float eye[3],camEye[3],bank;struct Body{float yaw;};static Body body;}
#include "../buzz.h"
int main(int argc,char**argv){
    using namespace buzz;
    tables();Synth s;const int secs=14;static float out[BLOCK*2];
    FILE* f=fopen(argc>1?argv[1]:"buzz_test.wav","wb");
    int frames=secs*RATE/BLOCK*BLOCK;int bytes=frames*4;   // 16-bit stereo
    auto w32=[&](unsigned v){fwrite(&v,4,1,f);};auto w16=[&](unsigned short v){fwrite(&v,2,1,f);};
    fwrite("RIFF",1,4,f);w32(36+bytes);fwrite("WAVEfmt ",1,8,f);w32(16);w16(1);w16(2);w32(RATE);w32(RATE*4);w16(4);w16(16);fwrite("data",1,4,f);w32(bytes);
    float peak=0;bool bad=false;LARGE_INTEGER a,b,q;QueryPerformanceFrequency(&q);double busy=0;
    for(int blk=0;blk<frames/BLOCK;blk++){
        float t=blk*float(BLOCK)/RATE;Ctl c{};c.on=true;c.level=.5f;c.width=1;
        // 0-2 s hover, 2-4 punch out, 4-6 cruise, 6-8 chop throttle (drop), 8-10 sink into propwash, 10-12 third person cruise, 12+ off
        float rot=230,wash=0,air=0;
        if(t>=2&&t<4){rot=420;air=(t-2)*12;}else if(t>=4&&t<6){rot=330;air=30;}else if(t>=6&&t<8){rot=95;air=20;}
        else if(t>=8&&t<10){rot=200+40*sinf(t*9);wash=1;air=4;}else if(t>=10&&t<12){rot=300;air=25;c.dist=2.4f;c.width=.3f;}
        if(t>=12)c.on=false;
        const float det[4]={1.f,1.011f,.993f,1.006f};for(int m=0;m<4;m++)c.rot[m]=rot*det[m];c.wash=wash;c.air=air;
        QueryPerformanceCounter(&a);s.block(out,c,true,false);QueryPerformanceCounter(&b);busy+=double(b.QuadPart-a.QuadPart)/q.QuadPart;
        for(int i=0;i<BLOCK*2;i++){if(!std::isfinite(out[i]))bad=true;peak=std::max(peak,fabsf(out[i]));
            short v=short(std::clamp(out[i],-1.f,1.f)*32767);fwrite(&v,2,1,f);}
    }
    fclose(f);
    printf("peak %.3f nan %d cpu %.2f %% of real time, end level %.6f\n",peak,int(bad),busy/secs*100,s.level);
    return bad?1:0;
}
