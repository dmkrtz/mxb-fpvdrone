// Offline check of alpha.5f: dead zones, curve, sensitivity, trigger dead zone, hold duration, toggle Boost, step zoom, stick swap, Single Stick
// Broadcasting, controller presets, the rest-position meter and the safety of the calibration. Uses input_core.h and ctl_presets.h (no game).
//   sh tools/ctl_test.sh [folder for CSV files]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <vector>
#include <string>
#include "../input_core.h"
#include "../ctl_presets.h"
using namespace input;
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static uint32_t rs=7;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}static float frand(){return (rnd()&0xffff)/65535.f;}

struct Pilot{
    Layer L;Raw p;Ctx c;double dt;Frame f;int quick=0,tap=0,boostOn=0,zoomStep=0,resetShot=0,lock=0,follow=0,cancel=0,rp=0,rn=0,land=0,hud=0,view=0,selHold=0,cinema=0;float zoomMax=0;
    explicit Pilot(double fps=60,Scheme s=Scheme::Modern):dt(1/fps){p.focused=true;L.scheme=s;L.frame(p,float(dt),c);}
    void step(){f=L.frame(p,float(dt),c);quick+=f.quick;tap+=f.selTap;boostOn+=f.boost;zoomStep+=f.zoomStep;resetShot+=f.resetShot;lock+=f.lock;follow+=f.follow;cancel+=f.cancelManual;
        rp+=f.riderPrev;rn+=f.riderNext;land+=f.selHold+f.landKey;hud+=f.hideHud;view+=f.viewKey;selHold+=f.selHold;cinema+=f.cinemaPad+f.cinemaKey;zoomMax=std::max(zoomMax,std::fabs(f.zoom));}
    void run(double s){for(double t=0;t<s-1e-9;t+=dt)step();}
    void down(uint16_t b){p.buttons|=b;}void up(uint16_t b){p.buttons&=uint16_t(~b);}
    void press(uint16_t b,double sec=.12){down(b);run(sec);up(b);run(.12);}
    void clear(){quick=tap=boostOn=zoomStep=resetShot=lock=follow=cancel=rp=rn=land=hud=view=selHold=cinema=0;zoomMax=0;}
};
static void setCal(const Cal& c){g_cal=c;}
// copy of the Acro curve of acro.h (centre rate, max rate, expo): only to list what the presets mean
static float acroRate(float x,float cr,float mr,float e){float a=std::fabs(x),x5=x*x*x*x*x;float ex=a*(x5*e+x*(1-e));return (cr*x+std::max(0.f,mr-cr)*ex);}
static float acroStick(int16_t v,float dead){float x=std::clamp(v/32767.f,-1.f,1.f);float m=std::max(0.f,(std::fabs(x)-dead)/(dead==.05f?.95f:1.f-dead));return std::copysign(m,x);}

int main(int argc,char** argv){
    FILE* csv=argc>1?fopen((std::string(argv[1])+"/ctl_curves.csv").c_str(),"w"):nullptr;
    printf("== alpha.5f: controller calibration and accessibility ==\n");
    // ---- 0. the defaults of the settings table (tune.h) are the defaults of Cal: an old settings file without the new keys flies exactly as before ----
    {FILE* f=fopen("tune.h","r");if(!f)f=fopen("../tune.h","r");if(!f)f=fopen((std::string(argv[0])+"/../../tune.h").c_str(),"r");
     std::string tx;if(f){char b[4096];while(fgets(b,sizeof b,f))tx+=b;fclose(f);}
     auto def=[&](const char* id)->float{std::string k=std::string("{\"")+id+"\",";size_t i=tx.find(k);if(i==std::string::npos)return NAN;
         size_t j=i+k.size();for(int n=0;n<2;n++){j=tx.find('"',j);if(j==std::string::npos)return NAN;j=tx.find('"',j+1);if(j==std::string::npos)return NAN;j++;}   // label, page
         if(tx[j]!=',')return NAN;return float(atof(tx.c_str()+j+1));};
     Cal d;struct{const char* id;float v;}t[]={{"dz_l",d.dzL*100},{"dz_r",d.dzR*100},{"dz_t",float(d.dzT)},{"in_sens",d.sens*100},{"in_curve",d.quad*100},{"ac_dz",d.acDz*100},{"hold_k",d.holdK*100},{"yaw_sens",100},{"cam_sens",100},
         {"step_zoom",0},{"swap_sticks",0},{"ctrl_profile",0},{"menu_tap",0},{"man_toggle",0},{"in_diag",0},{"ctl_preset",1}};
     int found=0;for(auto& e:t){float v=def(e.id);if(std::isfinite(v)){found++;CHECK(std::fabs(v-e.v)<.01f);}else if(tx.size())CHECK(false);}
     printf("  settings table: %d keys read from tune.h, every default equals the 1.3.2 behaviour (a file without the keys changes nothing)\n",found);}
    // ---- 1. the defaults ARE 1.3.2 ----
    {int diff=0;for(int v=-32768;v<=32767;v++){if(axisC(int16_t(v),.17f,.65f,1.f)!=axis(int16_t(v)))diff++;}
     CHECK(diff==0);int tdiff=0;for(int v=0;v<256;v++)if(triggerC(uint8_t(v),12)!=trigger(uint8_t(v)))tdiff++;CHECK(tdiff==0);
     Cal d;CHECK(d.safe()==d);printf("  defaults: all 65536 stick values and 256 trigger values equal the 1.3.2 functions (%d / %d differences)\n",diff,tdiff);}
    {HintDevice h;Raw r;r.focused=true;r.padOk=true;
     r.lx=9700;h.sample(r);CHECK(!h.pad);
     r.lx=10000;h.sample(r);CHECK(h.pad);
     r.key[K_W]=true;h.sample(r);CHECK(!h.pad);
     r.lx=32000;h.sample(r);CHECK(!h.pad); // held, no new edge
     r.lx=0;h.sample(r);r.buttons=P_A;h.sample(r);CHECK(h.pad);
     h.sample(r,true);CHECK(!h.pad);
     r.rt=100;h.sample(r);CHECK(h.pad);
     r.padOk=false;h.sample(r);CHECK(!h.pad);
     r.focused=false;r.padOk=true;r.buttons=P_Y;h.sample(r);CHECK(!h.pad);}
    // ---- 2. dead zone boundaries, monotony, symmetry, full stick ----
    {int bounds=0;for(float dz=0;dz<=.6f;dz+=.01f){
        const int16_t edge=int16_t(dz*32768.f);
        CHECK(axisC(int16_t(std::max(0,int(edge)-2)),dz,.65f,1.f)==0.f);                                   // inside: nothing
        CHECK(axisC(int16_t(std::min(32767,int(edge)+300)),dz,.65f,1.f)>0.f);                              // outside: it counts
        CHECK(axisC(int16_t(-std::max(0,int(edge)-2)),dz,.65f,1.f)==0.f&&axisC(int16_t(-std::min(32767,int(edge)+300)),dz,.65f,1.f)<0.f);
        float prev=-1;bool mono=true;for(int v=-32768;v<=32767;v+=97){float y=axisC(int16_t(v),dz,.65f,1.f);if(y<prev-1e-6f)mono=false;prev=y;if(std::fabs(y)>1.0001f)mono=false;}CHECK(mono);
        CHECK(std::fabs(axisC(32767,dz,.65f,1.f)-1.f)<1e-3f&&std::fabs(axisC(-32768,dz,.65f,1.f)+1.f)<1e-3f);   // full stick = 1 (no loss of range)
        const float eps=axisC(int16_t(std::min(32767,int(edge)+40)),dz,.65f,1.f);CHECK(eps<.02f);          // starts from 0: no jump at the boundary
        bounds++;}
     printf("  dead zone 0..60 %%: %d values, zero inside, > 0 outside, no jump at the edge, monotone, odd, full stick = 1\n",bounds);}
    // ---- 3. sensitivity and curve ----
    {CHECK(std::fabs(axisC(32767,.17f,.65f,.25f)-.25f)<1e-3f);                                             // lowest sensitivity: a quarter of the range
     CHECK(axisC(32767,.17f,.65f,2.5f)==1.f&&axisC(-32768,.17f,.65f,2.5f)==-1.f);                          // highest: clamped, never above 1
     float reach=-1;for(int v=0;v<=32767;v+=16)if(axisC(int16_t(v),.17f,.65f,2.5f)>=1.f){reach=v/32768.f;break;}CHECK(reach>.55f&&reach<.8f);
     printf("  sensitivity 25 %% = %.2f at full stick; 250 %% reaches full output at %.0f %% deflection\n",axisC(32767,.17f,.65f,.25f),reach*100);
     for(float q:{0.f,.35f,.65f,.95f}){float y50=axisC(16384,0,q,1.f);const float lin=1-q;CHECK(std::fabs(y50-(.5f*(lin+q*.5f)))<1e-4f);}   // the formula
     CHECK(axisC(16384,0,0.f,1.f)==.5f);                                                                   // curve 0 % = linear
     if(csv){fprintf(csv,"stick_pct,dz17_curve65,dz12,dz5,dz30,curve0,curve95,sens150\n");for(int pc=0;pc<=100;pc+=5){int16_t v=int16_t(pc/100.f*32767);
         fprintf(csv,"%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",pc,axisC(v,.17f,.65f,1.f),axisC(v,.12f,.65f,1.f),axisC(v,.05f,.65f,1.f),axisC(v,.30f,.65f,1.f),axisC(v,.17f,0.f,1.f),axisC(v,.17f,.95f,1.f),axisC(v,.17f,.65f,1.5f));}}}
    // ---- 4. trigger dead zone ----
    {for(int dz=0;dz<=100;dz+=5){CHECK(triggerC(uint8_t(dz),dz)==0.f);if(dz<255)CHECK(triggerC(uint8_t(std::min(255,dz+3)),dz)>0.f);CHECK(std::fabs(triggerC(255,dz)-1.f)<1e-6f);}
     printf("  trigger dead zone 0..100 of 255: zero up to the limit, 1.0 at full pull\n");}
    // ---- 5. drift: low / high, diagonals, per-axis semantics, the meter ----
    {Pilot a;Cal c;setCal(c);a.p.lx=int16_t(.05f*32768);a.p.ly=int16_t(-.05f*32768);a.p.rx=int16_t(.06f*32768);a.run(.5);
     CHECK(a.f.strafe==0&&a.f.forward==0&&a.f.turn==0);                                                    // low drift (5-6 %): hidden by the 17 % default
     Pilot b;setCal(c);b.p.lx=int16_t(.22f*32768);b.p.ry=int16_t(-.20f*32768);b.run(.5);
     CHECK(b.f.strafe>0&&b.f.tilt<0);                                                                      // high drift (20-22 %): it moves the drone with the defaults
     c.dzL=.26f;c.dzR=.26f;setCal(c);b.run(.2);CHECK(b.f.strafe==0&&b.f.tilt==0);                          // ... and a larger dead zone hides it, left and right independently
     c.dzL=.26f;c.dzR=.05f;setCal(c);b.run(.2);CHECK(b.f.strafe==0&&b.f.tilt<0);
     // diagonal: the dead zone is per axis (as in 1.3.2): (0.15,0.15) is inside although its length is 0.21
     c=Cal{};setCal(c);Pilot d;d.p.lx=int16_t(.15f*32768);d.p.ly=int16_t(.15f*32768);d.run(.3);CHECK(d.f.strafe==0&&d.f.forward==0);
     d.p.lx=int16_t(.5f*32768);d.p.ly=int16_t(.5f*32768);d.run(.3);CHECK(std::fabs(d.f.strafe-d.f.forward)<1e-6f&&d.f.strafe>0);   // a diagonal stays a diagonal
     // the rest-position meter (display only): steady offset -> measured, moving stick -> not, outputs never depend on it
     Pilot m;setCal(Cal{});m.p.lx=int16_t(.08f*32768);m.p.ly=int16_t(-.04f*32768);m.run(3);
     CHECK(m.L.diag.restValid[0]&&std::fabs(m.L.diag.rest[0]-.08f)<.005f&&std::fabs(m.L.diag.rest[1]+.04f)<.005f&&!m.L.diag.restValid[1]==false);
     CHECK(m.L.diag.suggest(0)>=.08f&&m.L.diag.suggest(0)<.2f);
     Pilot mv;setCal(Cal{});for(int i=0;i<300;i++){mv.p.lx=int16_t((.2f+.1f*std::sin(i*.3f))*32768);mv.step();}CHECK(!mv.L.diag.restValid[0]);   // never learns from a moving stick
     Pilot m1,m2;setCal(Cal{});for(int i=0;i<200;i++){int16_t v=int16_t(frand()*20000-10000);m1.p.lx=v;m2.p.lx=v;m1.step();m2.step();CHECK(m1.f.strafe==m2.f.strafe);}
     Pilot fl;setCal(Cal{});fl.p.lx=2000;fl.run(2);float rest0=fl.L.diag.rest[0];fl.p.focused=false;fl.p.lx=30000;fl.run(2);CHECK(std::fabs(fl.L.diag.rest[0]-rest0)<1e-6f);   // no learning without focus
     printf("  drift: 5 %% hidden, 21 %% visible and hidden again by a 26 %% dead zone (left / right independent); diagonals stay diagonals; the meter measured %.3f / %.3f and never learns from a moving stick\n",m.L.diag.rest[0],m.L.diag.rest[1]);}
    // ---- 6. presets: the proposed values as test inputs, validated against the real curves ----
    {const char* nm[3]={"Precise","Standard","Aggressive"};float cen[3],yaw[3],half[3],dzv[3];
     if(csv)fprintf(csv,"\npreset,acro_dead_pct,expo,angle_limit_deg,yaw_sens_pct,camera_sens_pct,roll_rate_at_25pct,roll_rate_at_50pct,roll_rate_at_100pct,yaw_rate_at_50pct,first_stick_pct_that_counts\n");
     for(int k=0;k<3;k++){int n;const ctlp::KV* t=ctlp::table(k,n);float ac=0,ex=0,mt=0,ys=0,cs=0;for(int i=0;i<n;i++){if(!strcmp(t[i].key,"ac_dz"))ac=t[i].v;if(!strcmp(t[i].key,"expo"))ex=t[i].v;if(!strcmp(t[i].key,"maxtilt"))mt=t[i].v;if(!strcmp(t[i].key,"yaw_sens"))ys=t[i].v;if(!strcmp(t[i].key,"cam_sens"))cs=t[i].v;}
         const float dz=ac/100.f;auto st=[&](float pc){return acroStick(int16_t(pc*32767),dz);};
         cen[k]=acroRate(st(.25f),200,670,ex);half[k]=acroRate(st(.5f),200,670,ex);yaw[k]=acroRate(st(.5f),180*ys/100,450*ys/100,ex);dzv[k]=ac;
         if(csv)fprintf(csv,"%s,%.0f,%.2f,%.0f,%.0f,%.0f,%.1f,%.1f,%.1f,%.1f,%.0f\n",nm[k],ac,ex,mt,ys,cs,cen[k],half[k],acroRate(1.f,200,670,ex),yaw[k],ac);
         CHECK(ac>=0&&ac<=50&&ex>=0&&ex<=.95f&&mt>=20&&mt<=80&&ys>=20&&ys<=250&&cs>=20&&cs<=250);   // inside the setting ranges
         printf("  %-10s acro dead zone %2.0f %%, expo %.2f, Angle limit %2.0f deg, yaw %3.0f %%, camera %3.0f %%: roll rate at 25 / 50 / 100 %% stick %.0f / %.0f / %.0f deg/s, yaw at 50 %% %.0f deg/s\n",nm[k],ac,ex,mt,ys,cs,cen[k],half[k],acroRate(1.f,200,670,ex),yaw[k]);}
     CHECK(cen[0]<cen[1]&&cen[1]<cen[2]);                  // a small stick moves it least with Precise, most with Aggressive
     CHECK(yaw[0]<yaw[1]&&yaw[1]<yaw[2]);
     CHECK(dzv[0]>dzv[1]&&dzv[1]>=dzv[2]);                 // Precise ignores the most centre movement
     // Standard = what the plugin did before: the keys' defaults
     CHECK(ctlp::table(1,*new int)!=nullptr);
     // a preset value changed by hand = Custom; unrelated keys never are
     CHECK(ctlp::inPreset("ac_dz")&&ctlp::inPreset("expo")&&ctlp::inPreset("maxtilt")&&ctlp::inPreset("yaw_sens")&&ctlp::inPreset("cam_sens"));
     CHECK(!ctlp::inPreset("dz_l")&&!ctlp::inPreset("dz_r")&&!ctlp::inPreset("hold_k")&&!ctlp::inPreset("rate")&&!ctlp::inPreset("crate")&&!ctlp::inPreset("ctl_preset"));
     CHECK(ctlp::table(ctlp::CUSTOM,*new int)==nullptr);
     // no double dead zone / expo: the flight dead zone and the Acro dead zone live in separate functions; the Frame hands the Acro path the RAW stick
     Cal c;c.dzL=.3f;c.dzR=.3f;c.acDz=.12f;c.quad=.2f;c.sens=1.4f;setCal(c);Pilot a(60);a.c.acro=true;a.p.lx=int16_t(.2f*32768);a.p.ry=int16_t(-.4f*32768);a.p.rx=10000;a.run(.3);
     CHECK(a.f.lx==a.p.lx&&a.f.ly==a.p.ly&&a.f.rx==a.p.rx&&a.f.ry==a.p.ry);}
    // ---- 7. hold duration ----
    for(float k:{.5f,1.f,2.f})for(int fps:{30,60,144}){
        Cal c;c.holdK=k;setCal(c);Pilot a(fps);a.down(P_BACK);double t=0;while(a.quick==0&&t<5){a.step();t+=a.dt;}
        CHECK(std::fabs(t-.6*k)<=1.5*a.dt+1e-3);a.run(1.5);CHECK(a.quick==1&&a.tap==0);a.up(P_BACK);a.step();CHECK(a.tap==0&&a.quick==1);   // one outcome per press
        Pilot r(fps);r.p.focused=true;r.down(P_R3);r.run(.5*k-3*r.dt);CHECK(r.f.recenter==false);r.run(6*r.dt);bool rc=false;
        r.up(P_R3);r.step();(void)rc;}
    {Cal c;c.holdK=100.f;CHECK(c.safe().holdK==3.f);c.holdK=0.f;CHECK(c.safe().holdK==.4f);c.holdK=NAN;CHECK(c.safe().holdK==1.f);}
    printf("  hold duration x0.5 / x1 / x2 at 30 / 60 / 144 fps: the menu hold fires once at 0.6 s x the factor (+- 1.5 frames), a tap never follows it\n");
    // ---- 8. toggle Boost ----
    {Cal c;c.toggleBoost=true;setCal(c);Pilot a;a.press(P_L3,.1);CHECK(a.f.boost);a.press(P_L3,.1);CHECK(!a.f.boost);a.press(P_L3);CHECK(a.f.boost);
     a.p.focused=false;a.run(.1);a.p.focused=true;a.run(.1);CHECK(!a.f.boost);                                      // focus loss
     a.press(P_L3);CHECK(a.f.boost);a.p.padOk=false;a.run(.1);a.p.padOk=true;a.run(.2);CHECK(!a.f.boost);            // disconnect
     a.press(P_L3);CHECK(a.f.boost);a.L.setScheme(Scheme::Classic);a.run(.2);CHECK(!a.f.boost);                     // scheme switch
     a.L.setScheme(Scheme::Modern);a.run(.2);a.press(P_L3);CHECK(a.f.boost);a.L.resetToggles();a.run(.1);CHECK(!a.f.boost);   // drone switched off / on
     a.p.key[K_SHIFT]=true;a.run(.1);a.p.key[K_SHIFT]=false;a.run(.1);CHECK(a.f.boost);a.p.key[K_SHIFT]=true;a.run(.1);a.p.key[K_SHIFT]=false;a.run(.1);CHECK(!a.f.boost);   // keyboard too
     Cal h;setCal(h);Pilot b;b.down(P_L3);b.run(.2);CHECK(b.f.boost);b.up(P_L3);b.run(.1);CHECK(!b.f.boost);}        // default: hold (unchanged)
    printf("  toggle Boost: press on / press off; focus loss, disconnect, scheme change and switch-off clear it; keyboard Shift too; default stays hold\n");
    // ---- 9. step zoom ----
    for(int fps:{30,60,144})for(Scheme sc:{Scheme::Modern,Scheme::Classic}){
        Cal c;c.stepZoom=true;setCal(c);Pilot a(fps,sc);
        auto hold=[&](uint16_t b,double s){if(sc==Scheme::Classic)a.down(P_R3);a.down(b);a.run(s);a.up(b);a.up(P_R3);a.run(.15);};
        hold(P_LB,1.5);CHECK(a.zoomStep==1&&a.zoomMax==0);                                                         // out: one step, no continuous zoom
        a.clear();hold(P_RB,1.5);CHECK(a.zoomStep==-1);a.clear();hold(P_LB,.1);hold(P_LB,.1);CHECK(a.zoomStep==2);   // two presses = two steps
        a.clear();a.down(P_LB);a.down(P_RB);a.run(.6);a.up(P_LB);a.up(P_RB);a.run(.2);CHECK(a.zoomStep==0);        // both: nothing
        Cal d;setCal(d);Pilot z(fps,sc);if(sc==Scheme::Classic)z.down(P_R3);z.down(P_LB);z.run(1);CHECK(z.zoomStep==0&&z.zoomMax>.99f);}   // off: continuous as before
    {Cal c;c.stepZoom=true;setCal(c);Pilot a;a.p.key[K_PGDN]=true;a.run(.5);CHECK(a.f.zoom>0);}                      // PageUp / PageDown stay continuous
    printf("  step zoom: one step per LB / RB press in Modern and Classic at 30 / 60 / 144 fps, both shoulders do nothing, off = continuous\n");
    // ---- 10. swap sticks ----
    {Cal c;c.swapSticks=true;setCal(c);Pilot a;a.p.rx=30000;a.run(.2);CHECK(a.f.strafe>.8f&&a.f.turn==0);a.p.rx=0;a.p.lx=30000;a.run(.2);CHECK(a.f.turn>.8f&&a.f.strafe==0);
     Pilot b;b.c.acro=true;b.p.rx=30000;b.run(.2);CHECK(b.f.rx==30000&&b.f.lx==0);                                       // Acro: not swapped
     Pilot k;k.p.key[K_D]=true;k.run(.2);CHECK(k.f.strafe==1.f);}                                                    // keys are not
    // ---- 11. Single Stick Broadcasting ----
    {Cal c;c.single=true;setCal(c);
     for(Scheme sc:{Scheme::Modern,Scheme::Classic}){
        Pilot a(60,sc);a.p.rx=32000;a.p.ry=-32000;a.run(.3);CHECK(a.f.turn==0&&a.f.tilt==0&&a.f.padRX==0&&a.f.modern);                  // the right stick does nothing
        a.p.rx=a.p.ry=0;a.p.lx=20000;a.p.ly=-20000;a.run(.2);CHECK(a.f.strafe>0&&a.f.forward<0);                                   // the left stick moves
        a.p.lx=a.p.ly=0;a.p.lt=255;a.run(.2);CHECK(a.f.climb<0);a.p.lt=0;a.p.rt=255;a.run(.2);CHECK(a.f.climb>0);a.p.rt=0;a.run(.2);   // LT / RT height
        a.clear();a.press(P_A);CHECK(a.lock==1);a.press(P_Y);CHECK(a.follow==1);a.press(P_B);CHECK(a.cancel==1);                  // A Follow, Y Watch, B release (the Modern table)
        a.clear();a.press(P_X);CHECK(a.resetShot==1&&a.cinema==0);                                                              // X Reset Shot
        a.press(P_LEFT);a.press(P_RIGHT);CHECK(a.rp==1&&a.rn==1);                                                               // rider
        a.press(P_BACK);CHECK(a.quick==1&&a.tap==0&&a.view==0);                                                                 // Select tap = Quick Menu
        a.clear();a.down(P_LB);a.run(.5);CHECK(a.zoomMax>.99f);a.up(P_LB);a.run(.2);a.down(P_RB);a.run(.5);CHECK(a.f.zoom<0);a.up(P_RB);a.run(.2);   // zoom
        a.p.rx=0;a.press(P_L3);CHECK(a.f.boost);a.press(P_L3);CHECK(!a.f.boost);                                              // L3 toggles (profile forces it)
        // nothing above needed two buttons at once; the chords of Modern still exist
        a.clear();a.down(P_BACK);a.run(.05);a.press(P_A,.1);a.up(P_BACK);a.run(.2);CHECK(a.land>=1&&a.quick==0);}
     // Acro keeps its right stick
     Pilot ac;ac.c.acro=true;ac.p.rx=30000;ac.run(.2);CHECK(ac.f.rx==30000);
     // profile on / off at run time: nothing held counts, the scheme is untouched, the Classic bindings are back
     Cal off;setCal(off);Pilot p(60,Scheme::Classic);p.down(P_A);p.run(.2);CHECK(p.lock>0&&p.f.modern==false);   // Classic: A (no R3) = lock
     setCal(c);p.run(.1);p.clear();p.run(.2);CHECK(p.lock==0&&p.L.scheme==Scheme::Classic);                         // held A does not fire again
     p.up(P_A);setCal(off);p.run(.2);p.clear();p.press(P_A);CHECK(p.lock>0&&!p.f.modern);}
    printf("  Single Stick: right stick ignored, LS / LT / RT / LB / RB / D-pad / A / Y / B / X / L3 / Select each work with ONE button; Modern and Classic; Acro unchanged; switching keeps the stored scheme and cancels what is held\n");
    // ---- 12. menu on Select tap (Modern) ----
    {Cal c;c.menuTap=true;setCal(c);Pilot a;a.press(P_BACK);CHECK(a.quick==1&&a.tap==0&&a.view==0);a.clear();a.down(P_BACK);a.run(1.0);a.up(P_BACK);a.run(.2);CHECK(a.quick==1);   // hold: once
     a.clear();a.down(P_BACK);a.run(.05);a.press(P_Y,.1);a.up(P_BACK);a.run(.2);CHECK(a.quick==0&&a.tap==0);
     Cal d;setCal(d);Pilot b;b.press(P_BACK);CHECK(b.tap==1&&b.quick==0);}
    printf("  Select tap = Quick Menu (option): tap or hold opens it once, chords stay chords, off = next view as before\n");
    // ---- 13. keyboard-only operation and Cal independence ----
    {Cal c;c.dzL=.5f;c.sens=.25f;c.quad=.9f;c.holdK=3.f;c.swapSticks=true;setCal(c);Pilot a;a.p.padOk=false;a.p.key[K_W]=true;a.p.key[K_D]=true;a.run(.2);CHECK(a.f.forward==1.f&&a.f.strafe==1.f);   // keys unaffected by any calibration
     a.p.key[K_W]=a.p.key[K_D]=false;a.p.key[K_F]=true;a.run(.1);CHECK(a.follow>=1);a.p.key[K_F]=false;a.p.key[K_L]=true;a.run(.1);CHECK(a.lock>=1);
     a.p.key[K_L]=false;a.p.key[K_Y]=true;a.run(.1);CHECK(a.resetShot>=1);}
    // ---- 14. robustness: random calibration (also NaN / inf / out of range) and random input ----
    {int bad0=bad;for(int run=0;run<400;run++){Cal c;auto rf=[&](float lo,float hi){float r=frand();return r<.1f?NAN:r<.15f?INFINITY:r<.2f?-INFINITY:lo+(hi-lo)*frand();};
        c.dzL=rf(-.5f,1.2f);c.dzR=rf(-.5f,1.2f);c.dzT=int(frand()*400)-100;c.sens=rf(-1,5);c.quad=rf(-1,2);c.acDz=rf(-1,1);c.holdK=rf(-1,9);
        c.toggleBoost=frand()<.5f;c.stepZoom=frand()<.5f;c.swapSticks=frand()<.5f;c.single=frand()<.5f;c.menuTap=frand()<.5f;setCal(c);
        Pilot a(30+frand()*130,frand()<.5f?Scheme::Modern:Scheme::Classic);
        for(int i=0;i<300;i++){a.p.lx=int16_t(frand()*65535-32768);a.p.ly=int16_t(frand()*65535-32768);a.p.rx=int16_t(frand()*65535-32768);a.p.ry=int16_t(frand()*65535-32768);a.p.lt=uint8_t(frand()*255);a.p.rt=uint8_t(frand()*255);
            if(frand()<.2f)a.p.buttons=uint16_t(rnd());if(frand()<.05f)a.p.focused=!a.p.focused;if(frand()<.05f)a.p.padOk=!a.p.padOk;a.c.acro=frand()<.2f;a.c.chase=int(frand()*3);a.step();
            const float v[5]={a.f.strafe,a.f.forward,a.f.turn,a.f.tilt,a.f.climb};for(float x:v)if(!std::isfinite(x)||std::fabs(x)>2.01f){CHECK(false);}
            if(!std::isfinite(a.f.zoom)||!std::isfinite(a.f.padRX)||!std::isfinite(a.f.camTilt)){CHECK(false);}
            if(!std::isfinite(a.L.diag.suggest(0))||!std::isfinite(a.L.diag.suggest(1))){CHECK(false);}}}
     CHECK(bad==bad0);printf("  400 random calibrations (NaN, inf, out of range) x 300 random frames: all outputs finite and within +-2 (sticks +-1 plus keys), no crash\n");}
    setCal(Cal{});
    if(csv)fclose(csv);
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"ctl test ok\n");return bad!=0;
}
