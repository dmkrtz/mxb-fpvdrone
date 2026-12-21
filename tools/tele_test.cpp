#include <cstdlib>
// Offline check of the rider telemetry buffer (tele_filter.h), alpha.5e.   sh tools/tele_test.sh [folder for CSV files]
// The OLD buffer is a copy of the alpha.5c code of chase.h (hist[32], delay 2.5 x mean gap in 0.1 .. 0.4 s, linear interpolation, hold, 6 m warp).
// Packets are SIMULATED with typical network behaviour (jitter, spikes, loss, bursts); no real network data was measured, so no latency claim is made
// about the game: the numbers are about how the two buffers treat the same packet stream.
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include "../tele_filter.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string outDir;
static FILE* openCsv(const char* name,const char* head){if(outDir.empty())return nullptr;FILE* f=fopen((outDir+"/"+name).c_str(),"w");if(f)fprintf(f,"%s\n",head);return f;}
static uint32_t rs=99;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}static float frand(){return (rnd()&0xffff)/65535.f;}
using tele::V3;
static V3 operator-(V3 a,V3 b){return{a.x-b.x,a.y-b.y,a.z-b.z};}static float len(V3 a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
// ---- the alpha.5c buffer (verbatim logic)
struct Old{
    struct{double t;V3 p;}hist[32];int n=0;double gapAvg=.05,delayNow=.1;
    void push(double now,V3 p){
        if(!n||len(hist[n-1].p-p)>1e-4f){
            if(n&&len(hist[n-1].p-p)>6)n=0;
            if(n==32){memmove(hist,hist+1,sizeof hist[0]*31);n=31;}
            if(n)gapAvg+=(std::min(now-hist[n-1].t,.5)-gapAvg)*.15;
            hist[n++]={now,p};delayNow=std::clamp(2.5*gapAvg,.1,.4);}
    }
    V3 sample(double now){
        const double delay=delayNow;double t=now-delay;V3 at=n?hist[n-1].p:V3{};
        if(n>=2&&t<=hist[n-1].t){int i=n-2;while(i>0&&hist[i].t>t)--i;double a=hist[i].t,b=hist[i+1].t;float u=b>a?float(std::clamp((t-a)/(b-a),0.0,1.0)):1.f;
            at={hist[i].p.x+(hist[i+1].p.x-hist[i].p.x)*u,hist[i].p.y+(hist[i+1].p.y-hist[i].p.y)*u,hist[i].p.z+(hist[i+1].p.z-hist[i].p.z)*u};}
        return at;}
};
// ---- the truth
struct Truth{std::vector<V3> s;float T;float warpAt=-1;V3 warpTo;
    Truth(float T_,float vBase,float vAmp,bool fast=false,float warp=-1):T(T_),warpAt(warp){
        int n=int(T*1000)+2;s.resize(n);float x=0,z=0,h=0;
        for(int i=0;i<n;i++){float t=i*.001f;float v=vBase+vAmp*std::sin(t*.5f);h+=.4f*std::sin(t*.3f)*.001f;x+=std::sin(h)*v*.001f;z+=std::cos(h)*v*.001f;s[i]={x,.2f*std::sin(t*3.f),z};
            if(warp>0&&t>=warp){s[i].x+=80;s[i].z-=60;}}
        (void)fast;}
    V3 at(double t)const{double u=std::clamp(t,0.0,double(T))*1000;size_t i=std::min(size_t(u),s.size()-2);float k=float(u-i);V3 a=s[i],b=s[i+1];return{a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k,a.z+(b.z-a.z)*k};}
};
struct Pkt{double arrive;V3 p;};
// packet streams: source rate, base latency, jitter amplitude, spike probability / size, loss, stale repeats, a periodic gap
struct Net{const char* name;float hz,lat,jit,spikeP,spike,loss;int stale;float gapEvery,gapLen;};
static std::vector<Pkt> stream(const Truth& tr,const Net& n){
    std::vector<Pkt> out;double lastArr=0;V3 last{};bool have=false;int k=0;
    for(double ts=0;ts<tr.T;ts+=1.0/n.hz,k++){
        if(frand()<n.loss)continue;
        double a=ts+n.lat+(frand()*2-1)*n.jit;if(frand()<n.spikeP)a+=n.spike*(.5+frand());
        if(n.gapEvery>0&&std::fmod(ts,n.gapEvery)<n.gapLen)a=std::max(a,std::floor(ts/n.gapEvery)*n.gapEvery+n.gapLen+n.lat);   // a hole: everything inside arrives at the end of it
        a=std::max(a,lastArr+1e-4);lastArr=a;                         // in order, never before the previous one
        V3 p=tr.at(ts);if(n.stale&&k%n.stale==n.stale-1&&have)p=last;   // a repeated position
        last=p;have=true;out.push_back({a,p});}
    return out;
}
struct Res{float rmsFid=0,maxFid=0,snap=0,acc95=0,delayMean=0,recover=0,lagBest=0;};
template<class Sampler>
static Res evaluate(const Truth& tr,const std::vector<Pkt>& pk,int fps,Sampler&& smp,FILE* csv,const char* tag,const char* name,float lat=0){
    // render at `fps`: feed every packet that arrived, take the sample, compare with the truth at the time the packet stream reports (arrival - latency is unknown to the
    // receiver, so the fidelity is measured against the best-fitting delayed truth: the effective latency L is the one with the smallest RMS error)
    const double dt=1.0/fps;std::vector<V3> out;std::vector<double> ts;std::vector<float> dl;size_t ip=0;double dsum=0;int dn=0;
    for(double t=0;t<tr.T-.01;t+=dt){
        while(ip<pk.size()&&pk[ip].arrive<=t){smp.push(t,pk[ip].p);ip++;}
        out.push_back(smp.get(t,dt));ts.push_back(t);dl.push_back(float(smp.curDelay()));dsum+=smp.curDelay();dn++;}
    Res r;r.delayMean=float(dsum/std::max(1,dn));
    // fidelity: against the truth at the time the buffer MEANS to show: now - its own playback delay - the base network latency of the stream (what a receiver
    // that knew the latency would call exact). A longer delay is a longer latency, not an error; jitter that bends the timeline is.
    r.lagBest=float(r.delayMean)+lat;
    {double s=0;int c=0;std::vector<float> acc;float mx=0;
     for(size_t i=size_t(2/dt)+2;i<out.size();i++){V3 q=tr.at(ts[i]-dl[i]-lat);V3 d=out[i]-q;float e=len(d);s+=double(e)*e;c++;mx=std::max(mx,e);
        V3 v1=out[i]-out[i-1],v0=out[i-1]-out[i-2];V3 a=v1-v0;acc.push_back(len(a)/float(dt*dt));
        V3 tv=tr.at(ts[i])-tr.at(ts[i-1]);r.snap=std::max(r.snap,len(v1)-len(tv));}
     r.rmsFid=float(std::sqrt(s/std::max(1,c)));r.maxFid=mx;std::sort(acc.begin(),acc.end());if(!acc.empty())r.acc95=acc[size_t(acc.size()*.95)];}
    const float bestL=r.lagBest;
    if(csv)for(size_t i=0;i<out.size();i+=std::max<size_t>(1,fps/30)){V3 q=tr.at(ts[i]-dl[i]-lat);fprintf(csv,"%s,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",tag,name,ts[i],out[i].x,out[i].z,q.x,q.z,len(out[i]-q),smp.curDelay());}
    return r;
}
struct OldS{Old o;double d=.1;void push(double t,V3 p){o.push(t,p);}V3 get(double t,double){d=o.delayNow;return o.sample(t);}double curDelay(){return d;}};
struct NewS{tele::Buf b;tele::Cfg c;void push(double t,V3 p){if(b.n&&len(b.h[b.n-1].p-p)<=1e-4f)return;b.push(c,t,p);}V3 get(double t,double dt){return b.sample(c,t,float(dt));}double curDelay(){return b.delay;}};
int main(int argc,char** argv){
    if(argc>1)outDir=argv[1];
    printf("== telemetry buffer: alpha.5c code against tele_filter.h, simulated packet streams ==\n");
    FILE* sm=openCsv("tele_compare.csv","stream,buffer,fps,delay_mean_s,effective_lag_s,fidelity_rms_m,fidelity_max_m,snap_m,acc95_ms2");
    FILE* tr=openCsv("tele_traces.csv","stream,buffer,t,out_x,out_z,truth_x,truth_z,error_m,delay_s");
    Truth road(30,16,5);
    Net nets[]={{"local 100 Hz",100,.0f,.0f,0,0,0,0,0,0},{"online 20 Hz +-10 ms",20,.06f,.01f,0,0,0,0,0,0},{"online 20 Hz +-60 ms",20,.1f,.06f,0,0,0,0,0,0},
                {"high ping spikes 10 %",20,.15f,.04f,.10f,.3f,0,0,0,0},{"loss 25 %",20,.08f,.015f,0,0,.25f,0,0,0},{"stale repeats (every 3rd)",20,.06f,.01f,0,0,0,3,0,0},
                {"500 ms hole every 4 s",20,.08f,.01f,0,0,0,0,4,.5f},{"10 Hz jitter +-40 ms",10,.1f,.04f,0,0,0,0,0,0}};
    printf("  %-26s | %-5s %7s %7s %8s %8s %7s %9s\n","stream","buffer","delay","lag","rms m","max m","snap m","acc95");
    Res res[16][2];int k=0;
    for(auto& n:nets){rs=1234+k;auto pk=stream(road,n);
        for(int b=0;b<2;b++){Res r;if(b==0){OldS s;r=evaluate(road,pk,60,s,k==3||k==6?tr:nullptr,n.name,"old",n.lat);}else{NewS s;r=evaluate(road,pk,60,s,k==3||k==6?tr:nullptr,n.name,"new",n.lat);}res[k][b]=r;
            printf("  %-26s | %-5s %7.3f %7.3f %8.3f %8.2f %7.2f %9.1f\n",n.name,b?"new":"old",r.delayMean,r.lagBest,r.rmsFid,r.maxFid,r.snap,r.acc95);
            if(sm)fprintf(sm,"%s,%s,60,%.3f,%.3f,%.4f,%.3f,%.3f,%.2f\n",n.name,b?"new":"old",r.delayMean,r.lagBest,r.rmsFid,r.maxFid,r.snap,r.acc95);}
        k++;}
    // checks
    CHECK(std::fabs(res[0][1].delayMean-.1f)<.011f&&res[0][1].rmsFid<=res[0][0].rmsFid*1.15f+.02f);                  // healthy local feed: the same 100 ms, no worse
    CHECK(res[1][1].delayMean<=res[1][0].delayMean+.04f);                                                              // 20 Hz clean: at most a little more delay
    CHECK(res[2][1].rmsFid<=res[2][0].rmsFid*1.05f+.02f&&res[2][1].snap<=res[2][0].snap+.05f);
    CHECK(res[3][1].snap<res[3][0].snap&&res[3][1].maxFid<res[3][0].maxFid*1.05f);                                     // spikes: smaller steps
    CHECK(res[4][1].rmsFid<=res[4][0].rmsFid*1.05f+.02f);
    CHECK(res[5][1].rmsFid<=res[5][0].rmsFid*1.1f+.02f);
    CHECK(res[6][1].snap<res[6][0].snap&&res[6][1].maxFid<res[6][0].maxFid);                                           // the 500 ms hole: no jump afterwards
    CHECK(res[7][1].rmsFid<=res[7][0].rmsFid*1.1f+.03f);
    // a warp (respawn 100 m away) is followed at once by both: the new buffer restarts there
    {Truth w(20,15,3,false,10.f);Net n{"warp",20,.05f,.005f,0,0,0,0,0,0};rs=5;auto pk=stream(w,n);NewS s;OldS o;double dt=1.0/60;size_t ip=0,io=0;double firstNew=-1,firstOld=-1;
     for(double t=0;t<20;t+=dt){while(ip<pk.size()&&pk[ip].arrive<=t){s.push(t,pk[ip].p);ip++;}while(io<pk.size()&&pk[io].arrive<=t){o.push(t,pk[io].p);io++;}
        V3 a=s.get(t,dt),b=o.get(t,dt);V3 tgt=w.at(t);if(t>10){if(firstNew<0&&len(a-tgt)<8)firstNew=t-10;if(firstOld<0&&len(b-tgt)<8)firstOld=t-10;}}
     printf("  respawn 100 m away at 10 s: the output is within 8 m of the rider after %.2f s (new) / %.2f s (old)\n",firstNew,firstOld);CHECK(firstNew>=0&&firstNew<=firstOld+.1);}
    // a fast rider (70 m/s) on a 10 Hz feed: 7 m per packet - 5C mistook that for a warp (restart, snap), the new buffer does not
    {Truth f(20,70,0);Net n{"fast",10,.08f,.01f,0,0,0,0,0,0};rs=7;auto pk=stream(f,n);OldS o;NewS s;Res a=evaluate(f,pk,60,o,nullptr,"","",n.lat);Res b=evaluate(f,pk,60,s,nullptr,"","",n.lat);
     printf("  70 m/s on a 10 Hz feed (7 m per packet): old fidelity %.2f m (max %.1f), new %.2f m (max %.1f)\n",a.rmsFid,a.maxFid,b.rmsFid,b.maxFid);CHECK(b.rmsFid<a.rmsFid&&b.maxFid<a.maxFid);}
    // frame rates
    {rs=3;auto pk=stream(road,nets[3]);NewS s1,s2,s3;Res a=evaluate(road,pk,30,s1,nullptr,"","",nets[3].lat),b=evaluate(road,pk,60,s2,nullptr,"","",nets[3].lat),c=evaluate(road,pk,144,s3,nullptr,"","",nets[3].lat);
     printf("  high ping stream at 30 / 60 / 144 fps: fidelity %.3f / %.3f / %.3f m, snap %.2f / %.2f / %.2f m\n",a.rmsFid,b.rmsFid,c.rmsFid,a.snap,b.snap,c.snap);CHECK(std::fabs(a.rmsFid-b.rmsFid)<.15f&&std::fabs(c.rmsFid-b.rmsFid)<.1f);}
    // robustness: NaN-free, bounded, with random streams
    {bool fine=true;for(int run=0;run<200;run++){bool dbg=getenv("TELE_DBG")&&run==5;rs=1000+run;Truth t(10,10+frand()*40,frand()*10);int staleN=int(frand()*4);if(staleN==1)staleN=2;Net n{"rnd",5+frand()*95,frand()*.3f,frand()*.1f,frand()*.2f,frand()*.6f,frand()*.5f,staleN,frand()<.3f?3.f:0.f,.4f};auto pk=stream(t,n);NewS s;size_t ip=0;double dt=1.0/(30+frand()*120);
        for(double tt=0;tt<10;tt+=dt){while(ip<pk.size()&&pk[ip].arrive<=tt){s.push(tt,pk[ip].p);ip++;}V3 q=s.get(tt,dt);if(dbg&&tt>3.6&&tt<4.3&&int(tt*200)%2==0)printf("   t %.3f out %.1f %.1f truth %.1f %.1f n %d delay %.3f lastPkt %.3f\n",tt,q.x,q.z,t.at(tt).x,t.at(tt).z,s.b.n,s.b.delay,s.b.n?s.b.h[s.b.n-1].t:0.);if(!std::isfinite(q.x+q.y+q.z)||len(q-t.at(tt))>200){if(fine)printf("  robust: run %d t %.2f err %.1f hz %.1f lat %.2f jit %.2f spP %.2f spk %.2f loss %.2f stale %d gap %.1f delay %.3f\n",run,tt,len(q-t.at(tt)),n.hz,n.lat,n.jit,n.spikeP,n.spike,n.loss,n.stale,n.gapEvery,s.b.delay);fine=false;}if(s.b.delay<.0999||s.b.delay>.601){if(fine)printf("  robust: run %d delay %.4f\n",run,s.b.delay);fine=false;}}}
     CHECK(fine);}
    // re-lock after a long release: the buffer starts again at the new place (review finding: it crawled from the old one)
    {tele::Buf b;tele::Cfg c;double t=0;for(int i=0;i<60;i++){t+=1/60.;b.push(c,t,{10.f+i*.3f,0,0});b.sample(c,t,1/60.f);}
     t+=30;tele::V3 np{500.f,0,0};b.push(c,t,np);tele::V3 q;for(int i=0;i<30;i++){t+=1/60.;q=b.sample(c,t,1/60.f);}
     printf("  re-lock after a 30 s release: aim %.2f m from the new place after 0.5 s (was 121 m off after 9 s without the restart)\n",std::fabs(q.x-500.f));CHECK(std::fabs(q.x-500.f)<1.f&&std::fabs(b.delay-.1)<.2);}
    if(sm)fclose(sm);if(tr)fclose(tr);
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"tele test ok\n");return bad!=0;
}
