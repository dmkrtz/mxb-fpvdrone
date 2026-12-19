#pragma once
// Rider telemetry buffer (alpha.5e): what the follower aims at when the positions of the followed rider arrive in uneven steps (online players,
// a plugin callback that is not every frame). Pure C++, no Windows: chase.h uses it, tools/tele_test.cpp compares it with the alpha.5c code.
// NO network protocol change and no new data: only what the receiver already has - the arrival time and the position of every NEW sample.
//
//   stale samples      a position that did not change is no sample (the caller pushes only changes): the gap grows, nothing is invented.
//   irregular timing   mean gap and mean deviation of the gap are tracked (arrival times, as in 5C); the playback delay is  gap + 3 * deviation + 30 ms  (at
//                      least 100 ms, at most 600 ms): it rises at once when a long gap shows that the buffer would run dry and falls slowly, so a healthy
//                      local feed keeps the 100 ms of 5C. (A "virtual timeline" that re-spaces the samples on the estimated source cadence was tried and
//                      dropped: late packets cannot be told from lost ones by timing alone, and it did worse than 5C on lossy streams - see docs/FOLLOWER.md.)
//   interpolation      cubic Hermite between the two samples around (now - delay), tangents from the neighbours, never leaving the segment's box by more
//                      than 10 % (no overshoot loops after a burst).
//   bounded extrapolation   when the newest sample is older than the playback time: the last velocity (at most 90 m/s) carried for at most 0.25 s worth of
//                      distance (an exponential approach), then the position holds.
//   discontinuities    a jump of more than 6 m AND an implied speed of more than 150 m/s is a warp (respawn, teleport): the buffer restarts there, as before.
//                      A fast rider whose packets were late (7 m in 0.1 s = 70 m/s) is NOT a warp any more (5C: any jump over 6 m was).
//   recovery           after a dry spell the position that arrives is far from the held one: the output may move by at most (rider speed + 40 m/s) per
//                      second towards it - a catch-up over a few frames instead of a jump of the camera target (a warp is not limited).
#include <cmath>
#include <algorithm>
namespace tele{
struct V3{float x=0,y=0,z=0;};
struct Smp{double t=0;V3 p;};
struct Cfg{float minDelay=.1f,maxDelay=.6f,devK=3.f,margin=.03f,warpDist=6.f,warpSpeed=150.f,vMax=90.f,extrapT=.25f,catchUp=40.f;};
struct Buf{
    Smp h[48];int n=0;double gapAvg=.05,gapDev=.01,delay=.1;
    V3 lastOut;bool haveOut=false;
    void reset(){n=0;haveOut=false;}
    // A NEW sample arrived (the position changed). Returns true when it was a warp (the buffer restarted).
    bool push(const Cfg& c,double now,V3 p){
        bool warp=false;
        if(n&&now-h[n-1].t>2.0){n=0;haveOut=false;warp=true;}   // a long silence (released and locked again, a stall): start again, the old place is not a path to catch up from
        if(n){const Smp& l=h[n-1];const float dx=p.x-l.p.x,dy=p.y-l.p.y,dz=p.z-l.p.z;const float d=std::sqrt(dx*dx+dy*dy+dz*dz);const double g=std::max(now-l.t,.5*gapAvg);
            if(d>c.warpDist&&d/g>c.warpSpeed){n=0;haveOut=false;warp=true;}}
        if(n==48){for(int i=1;i<48;i++)h[i-1]=h[i];n=47;}
        if(n){const double gap=std::min(now-h[n-1].t,.5);
            gapAvg+=(gap-gapAvg)*.15;gapDev+=(std::fabs(gap-gapAvg)-gapDev)*.15;
            const double want=std::clamp(gapAvg+c.devK*gapDev+c.margin,double(c.minDelay),double(c.maxDelay));
            delay+=(want-delay)*(want>delay?.5:.02);      // grow at once, shrink slowly (per sample)
            if(gap>delay)delay=std::min<double>(c.maxDelay,gap*1.05);}   // one long gap is absorbed at once
        h[n++]={now,p};
        return warp;
    }
    // The position to aim at, at time `now`; dt: the frame time (for the blend).
    V3 sample(const Cfg& c,double now,float dt,bool* starved=nullptr){
        V3 out;bool dry=false;
        if(n==0){if(starved)*starved=true;return lastOut;}
        const double t=now-delay;
        if(n>=2&&t<=h[n-1].t){
            int i=n-2;while(i>0&&h[i].t>t)--i;
            const Smp&a=h[i],&b=h[i+1];const double span=b.t-a.t;const float u=span>1e-6?float(std::clamp((t-a.t)/span,0.0,1.0)):1.f;
            // tangents (m/s) from the neighbours
            auto tan=[&](int k,float* v){const Smp& q=h[k];const Smp& pr=h[k>0?k-1:k];const Smp& nx=h[k<n-1?k+1:k];const double dtt=std::max(nx.t-pr.t,1e-3);
                v[0]=float((nx.p.x-pr.p.x)/dtt);v[1]=float((nx.p.y-pr.p.y)/dtt);v[2]=float((nx.p.z-pr.p.z)/dtt);(void)q;};
            float va[3],vb[3];tan(i,va);tan(i+1,vb);
            const float u2=u*u,u3=u2*u,h00=2*u3-3*u2+1,h10=u3-2*u2+u,h01=-2*u3+3*u2,h11=u3-u2;const float s=float(span);
            const float A[3]={a.p.x,a.p.y,a.p.z},B[3]={b.p.x,b.p.y,b.p.z};float r[3];
            for(int k=0;k<3;k++){r[k]=h00*A[k]+h10*s*va[k]+h01*B[k]+h11*s*vb[k];
                const float lo=std::min(A[k],B[k]),hi=std::max(A[k],B[k]),m=.1f*(hi-lo)+.02f;r[k]=std::clamp(r[k],lo-m,hi+m);}
            out={r[0],r[1],r[2]};
        }else{   // the newest sample is older than the playback time: bounded extrapolation, then hold
            const Smp& l=h[n-1];out=l.p;dry=true;
            if(n>=2){const Smp& q=h[n-2];const double dtt=std::max(l.t-q.t,1e-3);float v[3]={float((l.p.x-q.p.x)/dtt),float((l.p.y-q.p.y)/dtt),float((l.p.z-q.p.z)/dtt)};
                const float sp=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);if(sp>c.vMax){const float k=c.vMax/sp;for(float& x:v)x*=k;}
                const float over=float(t-l.t),k=c.extrapT*(1-std::exp(-over/c.extrapT));   // 0 .. extrapT seconds of travel
                out.x+=v[0]*k;out.y+=v[1]*k;out.z+=v[2]*k;}
        }
        // catch-up limit (see the header): never a jump of more than (rider speed + 40 m/s) * dt, except right after a warp
        if(haveOut&&dt>0){float vr=0;if(n>=2){const Smp& l=h[n-1];const Smp& q=h[n-2];const double dtt=std::max(l.t-q.t,1e-3);
                const float vx=float((l.p.x-q.p.x)/dtt),vy=float((l.p.y-q.p.y)/dtt),vz=float((l.p.z-q.p.z)/dtt);vr=std::min(std::sqrt(vx*vx+vy*vy+vz*vz),c.vMax);}
            const float maxStep=(vr+c.catchUp)*dt;const V3 d{out.x-lastOut.x,out.y-lastOut.y,out.z-lastOut.z};const float L=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
            if(L>maxStep&&L>1e-6f){const float k=maxStep/L;out={lastOut.x+d.x*k,lastOut.y+d.y*k,lastOut.z+d.z*k};}}
        if(starved)*starved=dry;lastOut=out;haveOut=true;
        return out;
    }
};
}
