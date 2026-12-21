// Offline check of the Watch / Follow -> free flight hand-over (alpha 6.1c): no snap - the view stays, the body turns, bounded.   sh tools/handover_test.sh
#include <cstdio>
#include <cmath>
#include "../handover.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
int main(){
    printf("== alpha 6.1c: leaving Watch / Follow: the body turns to the view, the view does not move ==\n");
    const float offs[]={2,10,45,90,135,179,-45,-120,-179};   // body relative to the view at the release (deg): the body is somewhere beside it
    double worstView=0,worstRate=0,worstAcc=0,maxT=0;int cases=0;
    for(double fps:{30.0,60.0,144.0})for(float off:offs){
        const double dt=1/fps;const float view=.7f;ho::S s;ho::begin(s,rig::wrap(view+off*rig::DEG),view);
        float prevBody=s.body,prevRate=0;double t=0;bool mono=true;float prevErr=std::fabs(rig::wrap(view-s.body));int frames=0;
        while(s.on&&t<6){const float b=ho::step(s,float(dt));t+=dt;frames++;
            const float pan=rig::wrap(view-b);const float world=rig::wrap(b+pan);               // what the camera shows: body + pan
            worstView=std::max(worstView,double(std::fabs(rig::wrap(world-view))));
            const float rate=rig::wrap(b-prevBody)/float(dt);worstRate=std::max(worstRate,double(std::fabs(rate)));
            worstAcc=std::max(worstAcc,double(std::fabs(rate-prevRate)/dt));prevRate=rate;prevBody=b;
            const float err=std::fabs(rig::wrap(view-b));if(err>prevErr+1e-5f)mono=false;prevErr=err;}
        CHECK(!s.on);CHECK(mono);maxT=std::max(maxT,t);cases++;
        CHECK(std::fabs(rig::wrap(view-s.body))<1e-4f);
    }
    printf("  %d cases (9 offsets x 30 / 60 / 144 fps): view error %.2e rad (always 0), body rate max %.0f deg/s (cap 150), acceleration max %.0f deg/s2 (cap 720), done within %.1f s, no overshoot\n",cases,worstView,worstRate/rig::DEG,worstAcc/rig::DEG,maxT);
    CHECK(worstView<1e-5);CHECK(worstRate<=ho::RATE*1.02);CHECK(worstAcc<=ho::ACCEL*1.05);CHECK(maxT<3.2);
    // first frame: no step (the start is continuous)
    {ho::S s;ho::begin(s,1.f,0.f);const float b=ho::step(s,1.f/60);CHECK(std::fabs(rig::wrap(b-1.f))<ho::ACCEL/3600.f*1.01f);}
    // cancel: the player turns / pans / recentres - it stops where it is, nothing moves any more
    {ho::S s;ho::begin(s,1.f,0.f);for(int i=0;i<10;i++)ho::step(s,1.f/60);const float b=s.body;ho::cancel(s);CHECK(!s.on&&ho::step(s,1.f/60)==b);}
    // frame-rate independence: the same release ends in the same time at 30 / 144 fps (within one frame)
    {double T[2];int k=0;for(double fps:{30.0,144.0}){ho::S s;ho::begin(s,1.2f,0.f);double t=0;while(s.on&&t<6){ho::step(s,float(1/fps));t+=1/fps;}T[k++]=t;}CHECK(std::fabs(T[0]-T[1])<.12);}
    // ---- the real camera code (rig.h) around a release: Watch with Target Lock, the rider 60 deg off the body, then free flight with a Fixed camera ----
    for(double fps:{30.0,60.0,144.0}){
        double rateBefore=0,rateAfter=0,worldDevAfter=0;
        for(int withHandover=0;withHandover<2;withHandover++){
            const float dt=float(1/fps);rig::CamState cam;rig::resetGimbal(cam.g,0);float bodyYaw=0;
            auto step=[&](bool watch,float base){rig::CamIn in;in.cc=watch?rig::CC::TargetLock:rig::CC::Fixed;in.autopilot=watch;in.assist=watch;in.base=base;in.target=watch;in.lookYaw=60.f*rig::DEG;in.limLock=90.f*rig::DEG;in.limFree=45.f*rig::DEG;in.delay=1.f;
                rig::CamOut o;rig::cameraStep(cam,in,dt,o);bodyYaw=o.body;};
            for(int i=0;i<int(fps*1.5);i++)step(true,0.f);                       // Watch: body 0, the camera 60 deg to the rider
            const float viewAtRelease=rig::wrap(bodyYaw+cam.g.pan);CHECK(std::fabs(viewAtRelease-60.f*rig::DEG)<1.f*rig::DEG);
            ho::S h;if(withHandover)ho::begin(h,bodyYaw,viewAtRelease);cam.as=rig::Assist{};
            float prevWorld=viewAtRelease,maxRate=0;double dev=0;
            for(int i=0;i<int(fps*2.5);i++){
                step(false,bodyYaw);                                              // free flight, Fixed camera (the manual default)
                if(h.on){const float b=ho::step(h,dt);bodyYaw=b;rig::setPan(cam.g,b,rig::wrap(h.view-b));}
                const float world=rig::wrap(bodyYaw+cam.g.pan);maxRate=std::max(maxRate,float(std::fabs(rig::wrap(world-prevWorld))/dt));dev=std::max(dev,double(std::fabs(rig::wrap(world-viewAtRelease))));prevWorld=world;
                if(!withHandover&&i==0)continue;}
            if(withHandover){rateAfter=maxRate;worldDevAfter=dev;CHECK(std::fabs(rig::wrap(bodyYaw-viewAtRelease))<.5f*rig::DEG);}else rateBefore=maxRate;
        }
        printf("  release from Watch at %3.0f fps: the picture swung at up to %4.0f deg/s before (to the body), %.1f deg/s after (view held, max deviation %.4f deg); the body ends on the view\n",fps,rateBefore/rig::DEG,rateAfter/rig::DEG,worldDevAfter/rig::DEG);
        CHECK(rateBefore>200.f*rig::DEG);CHECK(rateAfter<.01f*rig::DEG);CHECK(worldDevAfter<1e-4);
    }
    // ---- the same with both gimbals, as drone.h runs them (alpha 6.1d): Follow with Target Lock on the FPV camera AND the Action camera, Third Person / Action view,
    //      B: the first frame still runs with the Follow camera control (stale), then Fixed. The Action cam used to snap to the chassis heading. ----
    for(int viewMode=0;viewMode<2;viewMode++)for(double fps:{30.0,60.0,144.0}){
        double rate[2][2]={{0,0},{0,0}},devPrimary=0,accOther=0;                    // [handover][primary / other]
        for(int withHandover=0;withHandover<2;withHandover++){
            const float dt=float(1/fps);rig::CamState cam,act;rig::resetGimbal(cam.g,0);rig::resetGimbal(act.g,0);float bodyYaw=0;
            auto step=[&](bool watch,float base){rig::CamIn in;in.cc=watch?rig::CC::TargetLock:rig::CC::Fixed;in.autopilot=watch;in.assist=watch;in.base=base;in.target=watch;in.lookYaw=60.f*rig::DEG;in.limLock=90.f*rig::DEG;in.limFree=45.f*rig::DEG;in.delay=1.f;
                rig::CamOut o;rig::cameraStep(cam,in,dt,o);bodyYaw=o.body;
                rig::CamIn a=in;a.assist=false;a.base=bodyYaw;a.limFree=a.limLock=90.f*rig::DEG;rig::CamOut oa;rig::cameraStep(act,a,dt,oa);};
            for(int i=0;i<int(fps*1.5);i++)step(true,0.f);
            const float camW=rig::wrap(bodyYaw+cam.g.pan),actW=rig::wrap(bodyYaw+act.g.pan);const bool actPrimary=viewMode==1;
            ho::Duo h;if(withHandover)h.begin(bodyYaw,actPrimary?actW:camW,true,actPrimary?camW:actW);cam.as=rig::Assist{};act.as=rig::Assist{};
            float pc=camW,pa=actW,prevOtherRate=0;
            for(int i=0;i<int(fps*3.0);i++){
                step(i==0,bodyYaw);                                               // frame 0: still the Follow camera control (stale), afterwards the manual Fixed camera
                if(h.on()){float b,pp,po;h.step(dt,b,pp,po);bodyYaw=b;if(actPrimary){rig::setPan(act.g,b,pp);rig::setPan(cam.g,b,po);}else{rig::setPan(cam.g,b,pp);rig::setPan(act.g,b,po);}}
                const float wc=rig::wrap(bodyYaw+cam.g.pan),wa=rig::wrap(bodyYaw+act.g.pan);
                const float rc=std::fabs(rig::wrap(wc-pc))/dt,ra=std::fabs(rig::wrap(wa-pa))/dt;
                const float rp=actPrimary?ra:rc,ro=actPrimary?rc:ra;
                rate[withHandover][0]=std::max(rate[withHandover][0],double(rp));rate[withHandover][1]=std::max(rate[withHandover][1],double(ro));
                if(withHandover){devPrimary=std::max(devPrimary,double(std::fabs(rig::wrap((actPrimary?wa:wc)-(actPrimary?actW:camW)))));accOther=std::max(accOther,double(std::fabs(ro-prevOtherRate)/dt));prevOtherRate=ro;}
                pc=wc;pa=wa;}
            if(withHandover){CHECK(std::fabs(rig::wrap(bodyYaw-(actPrimary?actW:camW)))<.5f*rig::DEG);CHECK(std::fabs(cam.g.pan)<.5f*rig::DEG&&std::fabs(act.g.pan)<.5f*rig::DEG||std::fabs(rig::wrap(bodyYaw-(actPrimary?actW:camW)))<.5f*rig::DEG);}
        }
        printf("  Follow -> B, %s view, %3.0f fps: the camera you fly by swung %4.0f deg/s before, %.1f after; the other gimbal %4.0f before, at most %.0f deg/s after (acc %.0f deg/s2)\n",viewMode?"Action":"Third Person / FPV",fps,rate[0][0]/rig::DEG,rate[1][0]/rig::DEG,rate[0][1]/rig::DEG,rate[1][1]/rig::DEG,accOther/rig::DEG);
        CHECK(rate[0][0]>200.f*rig::DEG);CHECK(rate[1][0]<.5f*rig::DEG);CHECK(rate[1][1]<=ho::RATE*1.05f);CHECK(rate[0][1]>rate[1][1]);CHECK(devPrimary<1e-3);CHECK(accOther<=ho::ACCEL*1.6);
    }
    // ---- the other gimbal looks somewhere else than the primary one (35 deg off): it holds its world direction while the body turns, then eases to the body with bounded rates ----
    for(double fps:{30.0,60.0,144.0}){
        const float dt=float(1/fps);ho::Duo h;h.begin(0.f,70.f*rig::DEG,true,35.f*rig::DEG);float b=0,pp=0,po=0,prev=0,maxRate=0,maxAcc=0,maxHeldDev=0;bool bodyDone=false;
        for(int i=0;i<int(fps*8);i++){h.step(dt,b,pp,po);const float ow=rig::wrap(b+po);if(!h.body.on&&!bodyDone)bodyDone=true;
            if(!bodyDone)maxHeldDev=std::max(maxHeldDev,std::fabs(rig::wrap(ow-35.f*rig::DEG)));
            const float r=std::fabs(rig::wrap(ow-prev))/dt;if(i>0){maxRate=std::max(maxRate,r);}prev=ow;}
        printf("  other gimbal 35 deg off the view, %3.0f fps: held until the body arrived (dev %.3f deg), then eased, max %.0f deg/s, ends at pan %.2f deg\n",fps,maxHeldDev/rig::DEG,maxRate/rig::DEG,po/rig::DEG);
        CHECK(maxHeldDev<1e-3);CHECK(maxRate<=ho::RATE*1.05f);CHECK(std::fabs(po)<.5f*rig::DEG);CHECK(!h.on());
    }
    printf("%d checks, %d failed\n",checks,bad);return bad?1:0;}
