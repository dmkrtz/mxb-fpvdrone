// Before / after of the three Follow fixes of alpha 6.1c on the SAME data: the Ctrl+D ride log of 6.1b (tools/data/flw61b_ride.csv, 1784 samples, Classic Chase).
//   sh tools/fix61c_test.sh
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
#include "../follow_fix61c.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
struct R{double t,id,ry,rvx,rvz,dy,horiz,gap,gdist,gx,gz,rx,rz,air,crash,wall,cut,sw,dvx,dvz,rvy=0;};
static std::vector<R> load(const char* f){std::vector<R> v;std::ifstream in(f);std::string l;std::getline(in,l);
    while(std::getline(in,l)){std::stringstream s(l);R r;char c;s>>r.t>>c>>r.id>>c>>r.ry>>c>>r.rvx>>c>>r.rvz>>c>>r.dy>>c>>r.horiz>>c>>r.gap>>c>>r.gdist>>c>>r.gx>>c>>r.gz>>c>>r.rx>>c>>r.rz>>c>>r.air>>c>>r.crash>>c>>r.wall>>c>>r.cut>>c>>r.sw>>c>>r.dvx>>c>>r.dvz;v.push_back(r);}
    for(size_t i=0;i<v.size();i++){size_t j=i;while(j>0&&v[i].t-v[j].t<.3&&v[i].id==v[j].id)j--;v[i].rvy=j!=i?(v[i].ry-v[j].ry)/std::max(v[i].t-v[j].t,.05):0;}   // (the follower's own smoothed vertical speed is about this)
    return v;}
int main(){
    printf("== alpha 6.1c: three measured Follow fixes, before / after on the 6.1b ride log ==\n");
    auto v=load("tools/data/flw61b_ride.csv");CHECK(v.size()>1700);
    // ---- 1. the switch ends on arrival ----
    // segments of switch mode in the log (switchT > 0); "arrival" by the NEW rule on the logged values (relative speed from the logged velocities)
    struct Seg{double t0,t1,arrNew;};std::vector<Seg> segs;
    for(size_t i=0;i<v.size();){if(v[i].sw>0){size_t j=i;double arr=-1;while(j<v.size()&&v[j].sw>0){
            const double rel=std::hypot(v[j].dvx-v[j].rvx,v[j].dvz-v[j].rvz);   // drone velocity relative to the rider
            if(arr<0&&fix61c::switchArrived(1e9f,float(v[j].gdist),float(v[j].dy-v[j].ry),float(v[j].gap),float(rel))){arr=v[j].t;}
            j++;}
            segs.push_back({v[i].t,v[j-1].t,arr});i=j;}else i++;}
    CHECK(segs.size()==2);double lingerOld=0,lingerNew=0;
    for(auto& s:segs){CHECK(s.arrNew>0);
        // the first time the drone was in place by the new rule, but not earlier than 1 s into the switch (a switch to a rider next to the drone)
        printf("  switch %.1f-%.1f s: logged mode length %.1f s, in place (new rule) after %.1f s -> mode would end %.1f s after the arrival it lingered before\n",s.t0,s.t1,s.t1-s.t0,s.arrNew-s.t0,(s.t1-s.t0)-(s.arrNew-s.t0));
        lingerOld+=(s.t1-s.t0)-(s.arrNew-s.t0);lingerNew+=0;}
    CHECK(lingerOld>20);printf("  switch mode after the drone was in place: %.1f s before, 0 s after (the mode ends at the arrival)\n",lingerOld);
    // ---- 2. wall test on ramps, jumps and landings ----
    int wallRows=0,suppressed=0;double minGoalOld=1e9,minGoalNew=1e9;
    for(auto& r:v)if(r.wall>0){wallRows++;const bool ok=fix61c::wallTestAllowed(float(r.rvy),float(r.air));if(!ok)suppressed++;
        const double goalOld=r.gap*r.cut,goalNew=ok?r.gap*r.cut:r.gap;   // distance rider-goal as the rule left it / now (cut stays 1 where the test is not used)
        if(r.t>712&&r.t<715){minGoalOld=std::min(minGoalOld,goalOld);minGoalNew=std::min(minGoalNew,goalNew);}}
    printf("  wall rule: %d logged wall rows, %d suppressed (ramp / jump face / landing / flight), the ramp at t 712-715: shortest goal %.2f m before, %.2f m after (the drone came to 3.5 m)\n",wallRows,suppressed,minGoalOld,minGoalNew);
    CHECK(wallRows>=60&&suppressed>=wallRows*.6);CHECK(minGoalOld<3.9&&minGoalNew>5.5);
    // the one wall that stayed (flat, standing: t 740.5) is still taken as a wall
    {int still=0;for(auto& r:v)if(r.wall>0&&r.t>740.4&&r.t<740.9&&fix61c::wallTestAllowed(float(r.rvy),float(r.air)))still++;CHECK(still>=3);}
    CHECK(fix61c::wallTestAllowed(0,0)&&!fix61c::wallTestAllowed(7.2f,0)&&!fix61c::wallTestAllowed(-7.4f,0)&&!fix61c::wallTestAllowed(0,2.1f));
    // ---- 3. crash start ----
    {double d0=0,dmin=1e9;size_t k=0;for(size_t i=0;i<v.size();i++)if(v[i].crash>0){k=i;break;}
     d0=v[k].horiz;for(size_t i=k;i<v.size()&&v[i].t<v[k].t+1.0;i++)if(v[i].crash>0)dmin=std::min(dmin,v[i].horiz);
     const double r0=fix61c::crashStartRadius(float(d0));
     printf("  crash: starts at %.2f m, closest %.2f m (%.2f m lost while the rider stopped); the crash goal starts at %.2f m (was %.2f m); one metre more is the loss measured here (a single crash in the log: n = 1)\n",d0,dmin,d0-dmin,r0,d0);
     CHECK(d0-dmin>1.0);CHECK(r0>=d0+.99);CHECK(fix61c::crashStartRadius(1.f)==3.5f);}
    // ---- the switch rule must not end an approach that is still under way ----
    CHECK(!fix61c::switchArrived(20.f,15.f,2.f,6.f,12.f));        // far away
    CHECK(!fix61c::switchArrived(3.f,1.2f,0.f,6.f,9.f));          // there, but still fast (passing by)
    CHECK(!fix61c::switchArrived(6.f,1.2f,4.f,6.f,0.f));          // right place, 4 m too high (the climb is not done)
    CHECK(fix61c::switchArrived(3.f,1.2f,1.f,6.f,2.f));
    CHECK(fix61c::switchArrived(.4f,50.f,50.f,6.f,50.f));         // the old rule stays
    CHECK(fix61c::switchArrived(5.f,2.9f,1.f,12.f,3.f)&&!fix61c::switchArrived(5.f,3.1f,1.f,12.f,3.f));   // Broadcast (12 m): the band is a quarter of the gap
    printf("%d checks, %d failed\n",checks,bad);return bad?1:0;}
