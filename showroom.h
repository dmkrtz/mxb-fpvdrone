#pragma once
// alpha.7.2-led.2: the own drone hovering beside the own rider while riding with the game's camera (drone off), to see the model and its
// lights in the real scene. Setting show_ride (F8 > Drone design > Showroom). Display only: nothing here moves or controls anything.
// Same drawing path as another player's drone (model::drawRemote), the game's own camera as the view.
namespace showroom {
static bool rideOn(){return tune::g("show_ride")>.5f&&*H->stage==2&&!drone::enabled&&online::sceneSeen&&H->abi>=8&&H->event;}
static void drawRide(){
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
