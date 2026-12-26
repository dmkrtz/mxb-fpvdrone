#pragma once
// alpha.7.2-led.2: the own drone hovering beside the own rider while riding with the game's camera (drone off), to see the model and its
// lights in the real scene. Setting show_ride (F8 > Drone design > Showroom). Display only: nothing here moves or controls anything.
// Same drawing path as another player's drone (model::drawRemote), the game's own camera as the view.
namespace showroom {
// Development aid: plugins\mxb_fpvdrone\fpvdrone_showroom.txt "x y z" (world metres; a 4th number is ignored) replaces the F8 sliders and the anchor; re-read twice a second.
static bool devPose(float* o){
    static ULONGLONG at;static bool have;static float v[4];
    if(GetTickCount64()>at){at=GetTickCount64()+500;have=false;
        FILE* f=nullptr;if(!_wfopen_s(&f,(root/L"fpvdrone_showroom.txt").c_str(),L"r")&&f){have=fscanf(f,"%f %f %f %f",v,v+1,v+2,v+3)==4;fclose(f);}}
    if(have)memcpy(o,v,sizeof v);return have;}
static bool rideOn(){return tune::g("show_ride")>.5f&&*H->stage==2&&!drone::enabled&&online::sceneSeen&&H->abi>=8&&H->event;}
// Main menu: the game draws its own 3D scene there (the bike); when the camera hook saw it (sceneSeen), the drone hovers in that scene,
// above and beside the middle of the picture, turned toward the viewer. Otherwise osd.h draws the turntable panel.
// menufocus.h: while MXB-UI circles the drone with the menu camera, it holds still: fixed heading, no drift
static bool hold;static float holdYaw;
static float now[4];static ULONGLONG nowAt;   // where the menu drone was drawn last (x y z, heading), and when: menufocus.h keeps the camera on it
// (main menu only: MXB-UI, when there, says which menu shows - in the bike selection the drone would hang in front of the rider)
static bool menuOn(){return tune::g("show_menu")>.5f&&*H->stage==0&&tune::barPage!=0&&!drone::enabled&&chase::frame.count==0&&H->frame3d->haveProj;}
static bool anchorOk(){return menuOn()&&online::sceneSeen;}
// The scene is only trusted once it has been there for a while: while the game loads / fades the menu in, the camera hook already sees a scene,
// but the bike is not drawn yet - the drone would hang alone in the dark (and a button press would fight MXB-UI's opening camera move).
static bool settled(){static ULONGLONG since=0;if(!anchorOk()){since=0;return false;}const ULONGLONG n=GetTickCount64();if(!since)since=n;static bool again=false;if(n-since>(again?900:2500)){again=true;return true;}return false;}   // (back from another screen: shorter - the first time the scene still fades in)
static bool menuScene(){return settled();}
// The drone's fixed place in the menu scene (world metres) and its size: the sliders of F8 > Drone design > Showroom, or the dev pose file.
static void anchorPose(float* p,float& sz){
    float dev[4];sz=1.f;   // always the model's true size (1:1, same metres as in drone mode)
    p[0]=-.2f+tune::g("show_x")*.01f;p[1]=1.55f+tune::g("show_y")*.01f;p[2]=.6f+tune::g("show_z")*.01f;
    if(devPose(dev)){p[0]=dev[0];p[1]=dev[1];p[2]=dev[2];}
}
static void drawMenu(){
    static ULONGLONG logAt;
    if(tune::g("show_menu")>.5f&&*H->stage==0&&GetTickCount64()>logAt){logAt=GetTickCount64()+4000;
        const float* W=H->camera->game;fx::note("showroom: menu scene=%d proj=%d cam %.2f %.2f %.2f fwd %.2f %.2f %.2f\n",online::sceneSeen,H->frame3d->haveProj,W[3],W[7],W[11],W[2],W[6],W[10]);}
    if(!menuScene())return;
    const float* W=H->camera->game;
    float eye[3]={W[3],W[7],W[11]};for(float x:eye)if(!std::isfinite(x))return;
    // World-fixed: the menu bike stands at the world origin and the menu camera orbits it (show mode, home camera, zoom). The point is above and behind the
    // rear wheel on the side the standard menu view shows at the left (taken from that view: camera -1.30 1.03 -1.93, 2.6 m ahead, 0.7 left, 0.45 up).
    float p[6]={0,0,0,0,0,0},sz=.6f;anchorPose(p,sz);
    p[3]=atan2f(-p[0],-p[2]);p[4]=0;p[5]=.2f;   // nose toward the bike (world origin), whatever the camera does
    // Motion (setting show_motion): 0 hover (default), 1 still, 2 tricks. Own clock tm: it stops while the menu focus holds the drone, but a trick that has
    // started is finished first, so a flip never freezes upside down.
    static float tm=0;static ULONGLONG last=0;
    const int motion=std::clamp(int(tune::g("show_motion")+.5f),0,2);
    const float cyc=9.f,trickStart=6.f,trickLen=2.2f;
    bool inTrick=false;
    if(motion==2){float c=std::fmod(tm,cyc);inTrick=c>=trickStart&&c<trickStart+trickLen;}
    {ULONGLONG nowMs=GetTickCount64();float dt=last?std::min(.1f,float(nowMs-last)*.001f):0.f;last=nowMs;
     if(!hold||inTrick)tm+=dt;
     if(motion==2&&!hold&&!inTrick){float c=std::fmod(tm,cyc);inTrick=c>=trickStart&&c<trickStart+trickLen;}}
    {static bool was=false;if(inTrick!=was){was=inTrick;static const char* const nm[3]={"roll","backflip","loop"};fx::note("showroom: trick %s %s%s\n",nm[int((inTrick?tm:std::max(0.f,tm-trickLen))/cyc)%3],inTrick?"starts":"ends",hold?" (menu focus)":"");}}
    float t=tm;
    if(motion==1){p[4]=0;p[5]=.14f;}   // still: a fixed pose, nose toward the bike
    else{
        // hovering like a real quad on a gentle breeze: slow, uneven drift (two sines each, unrelated periods), small bank / tilt changes, a small yaw wander
        float dx=.05f*sinf(t*.61f)+.03f*sinf(t*1.37f+1.f),dz=.05f*sinf(t*.47f+2.f)+.03f*sinf(t*1.13f),dy=.035f*sinf(t*1.21f)+.02f*sinf(t*2.3f+.5f);
        p[0]+=dx;p[2]+=dz;   // (world axes: the drift does not turn with the camera)
        p[1]+=dy;p[3]+=.18f*sinf(t*.31f)+.07f*sinf(t*.83f);p[4]=.07f*sinf(t*.71f+.3f)+.03f*sinf(t*1.7f);p[5]=.14f+.05f*sinf(t*.9f)+.02f*sinf(t*2.1f);
        if(motion==2){   // tricks: roll, backflip, loop in turn, each a smooth 360 degrees in ~2 s, around its own spot (loop radius 0.22 m, nose toward the bike)
            const float c=std::fmod(t,cyc),u=std::clamp((c-trickStart)/trickLen,0.f,1.f),e=u*u*(3.f-2.f*u),TAU=6.2831853f;
            const int k=int(t/cyc)%3;
            if(inTrick||(c>=trickStart&&u<1.f)){
                if(k==0)p[4]+=-TAU/1.6f*e;                       // roll (the model scales the bank by 1.6)
                else if(k==1)p[5]+=-TAU*e;                       // backflip
                else{const float th=TAU*e,R=.22f;p[5]+=-th;      // loop: along the nose direction and up
                    const float fx=sinf(p[3]),fz=cosf(p[3]);p[0]+=fx*R*sinf(th);p[2]+=fz*R*sinf(th);p[1]+=R*(1.f-cosf(th));}
            }
        }
    }
    // menufocus.h: still, the camera moves. It settles into the held pose (and out of it again) within 0.7 s instead of jumping there.
    {static float held=0;static ULONGLONG at=0;const ULONGLONG n=GetTickCount64();const float dt=at?std::min(.1f,float(n-at)*.001f):0.f;at=n;
     held=std::clamp(held+(hold&&!inTrick?dt:-dt)/.7f,0.f,1.f);
     if(held>0){const float k=held*held*(3.f-2.f*held);float a[3],z;anchorPose(a,z);for(int i=0;i<3;i++)p[i]+=(a[i]-p[i])*k;
      p[3]+=std::remainder(holdYaw-p[3],6.2831853f)*k;p[4]-=p[4]*k;p[5]+=(.14f-p[5])*k;}}
    float view[16];memset(view,0,sizeof view);view[15]=1;
    for(int a=0;a<3;a++)for(int c=0;c<3;c++)view[a*4+c]=W[a*4+c];
    for(int j=0;j<3;j++)for(int i=0;i<3;i++)view[12+j]-=view[i*4+j]*eye[i];
    for(int c=0;c<4;c++)view[c*4+2]=-view[c*4+2];
    float cam[2]={0.f,tune::g("uptilt")};
    {static ULONGLONG at;if(GetTickCount64()>at){at=GetTickCount64()+4000;   // where it lands on the screen (ndc x y, w): -1..1 is inside the picture
        const float* P=H->frame3d->proj;float v[4],c[4];
        for(int i=0;i<4;i++)v[i]=view[i]*p[0]+view[4+i]*p[1]+view[8+i]*p[2]+view[12+i];
        for(int i=0;i<4;i++)c[i]=P[i]*v[0]+P[4+i]*v[1]+P[8+i]*v[2]+P[12+i]*v[3];
        fx::note("showroom: drone at %.2f %.2f %.2f, view z %.2f, ndc %.2f %.2f w %.2f\n",p[0],p[1],p[2],v[2],c[3]!=0?c[0]/c[3]:0.f,c[3]!=0?c[1]/c[3]:0.f,c[3]);}}
    if(hold)model::lensSkip=.12f;   // (up close on purpose)
    model::boundsWanted=hold;model::bandDepth=true;
    memcpy(now,p,4*sizeof(float));nowAt=GetTickCount64();
    model::drawRemote(p,rtmodel::active?&rtmodel::cur:nullptr,view,eye,cam);
    model::lensSkip=.5f;model::boundsWanted=false;model::bandDepth=false;
}
static void drawRide(){
    drawMenu();
    if(!rideOn()||!H->frame3d->haveProj)return;
    const race::Rider* me=nullptr;int num=H->event->ownNum;
    for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==num){me=&chase::frame.riders[i];break;}
    if(!me)return;
    const float* W=H->camera->game;
    float eye[3]={W[3],W[7],W[11]};for(float x:eye)if(!std::isfinite(x))return;
    // The camera's horizontal view direction and its side: the drone floats 1.7 m to the side, 0.9 m above the bike, nose along the view.
    float fx=W[2],fz=W[10],l=hypotf(fx,fz);if(l<1e-4f)return;fx/=l;fz/=l;
    float rx=fz,rz=-fx;
    float t=float(GetTickCount64()%100000)/1000.f;
    float p[6]={me->x+rx*1.7f,me->y+1.9f+.06f*sinf(t*1.7f),me->z+rz*1.7f,atan2f(fx,fz),.05f*sinf(t*1.1f),.03f*sinf(t*1.3f)};
    float view[16];memset(view,0,sizeof view);view[15]=1;
    for(int r=0;r<3;r++)for(int c=0;c<3;c++)view[r*4+c]=W[r*4+c];
    for(int j=0;j<3;j++)for(int i=0;i<3;i++)view[12+j]-=view[i*4+j]*eye[i];
    for(int c=0;c<4;c++)view[c*4+2]=-view[c*4+2];
    float cam[2]={0.f,tune::g("uptilt")};
    model::drawRemote(p,rtmodel::active?&rtmodel::cur:nullptr,view,eye,cam);
}
}
