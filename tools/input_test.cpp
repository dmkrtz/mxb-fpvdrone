// Offline check of the input layer (input_core.h) against the 1.3.2 evaluation, no game and no Windows needed.
//   sh tools/input_test.sh
// The reference below is the input handling of drone.h at 1.3.2 (16087b6), statement by statement, with the device reads
// replaced by reads from a Raw snapshot. Both get the same random and hand-made input sequences (pad + keyboard, 30 / 60 /
// 144 fps and 100 ms stalls); every action and every axis must be identical in every frame.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include "../input_core.h"
using namespace input;

// ---------- 1.3.2 reference ----------
struct TCtx{int chaseMode=0;bool acro=false;int view=0;bool panUsed=false;bool camKeys=false;bool abi4=true;};
struct Out{std::vector<std::string> ev;float v[32]={};bool exited=false;
    void e(const char* s,int a=0){char b[64];snprintf(b,sizeof b,"%s:%d",s,a);ev.push_back(b);}};
struct Legacy{
    bool f6=false,hs=false,selHeld_=false,selHeldFlag=false;float selT=0;bool selSwitched=false,selHeldPrev=false;
    bool vH=false,tH=false;bool hl=false,hr=false,both=false;float tl=0,tr=0;bool mH=false,dH=false;bool heldStart=true;
    bool heldL=false,heldR=false;bool gH=false;bool hy=false;bool hR=false,hK[5]={};bool zoomed=false;
    // returns false when the frame ended early (exit)
    void frame(const Raw& st,const Raw& keysAll,float dt,const TCtx& c,Out& o,bool enabledAlready,bool& togg){
        bool focused=st.focused;
        auto down=[&](int k){return keysAll.key[k];};
        bool pressed=focused&&down(K_F6);togg=pressed&&!f6;f6=pressed;
        if(focused&&down(K_ESC)){o.exited=true;o.e("esc");return;}
        // state = pad snapshot, zero without focus
        Raw s=st;if(!focused){s.buttons=0;s.lx=s.ly=s.rx=s.ry=0;s.lt=s.rt=0;}
        bool kb=focused;uint16_t B=s.buttons;
        const bool r3Held=(B&P_R3)!=0;
        {bool sp=kb&&(down(K_H)||down(K_SPACE));if(sp&&!hs&&c.view!=2)o.e("hud");hs=sp;}
        {bool b=(B&P_BACK)!=0;selHeldFlag=b&&selT>.15f&&!selSwitched;
         if(b){selT+=dt;if(selT>=.6f&&!selSwitched){o.e("land");selSwitched=true;}}
         else{if(selHeldPrev&&!selSwitched)o.e("view");selT=0;selSwitched=false;}
         selHeldPrev=b;}
        {bool b=kb&&down(K_V);if(b&&!vH)o.e("view");vH=b;}
        {bool b=kb&&down(K_T);if(b&&!tH)o.e("land");tH=b;}
        {bool lb=((B&P_LB)&&!r3Held)||(kb&&down(K_Z)),rb=((B&P_RB)&&!r3Held)||(kb&&down(K_X));
         if(r3Held&&(B&P_LB)&&(B&P_RB))both=true;
         if(lb&&!hl)tl=0;if(rb&&!hr)tr=0;if(lb)tl+=dt;if(rb)tr+=dt;if(lb&&rb)both=true;
         if(r3Held)tl=tr=1;
         if(c.chaseMode==0&&!both){if(!lb&&hl&&tl<.4f)o.e("step",-1);if(!rb&&hr&&tr<.4f)o.e("step",1);}
         if(!lb&&!rb)both=false;hl=lb;hr=rb;}
        {bool b=kb&&down(K_M)&&!down(K_CTRL);if(b&&!mH)o.e("sound");mH=b;}
        {bool b=kb&&down(K_CTRL)&&down(K_D);if(b&&!dH)o.e("debug");dH=b;}
        {bool stt=(B&P_START)!=0;if(stt&&!heldStart){heldStart=stt;o.exited=true;o.e("exitpad");return;}heldStart=stt;}
        int k=0;
        auto ax=[](int16_t v){return input::axis(v);};
        float climb=trigger(s.rt)-trigger(s.lt)+(!kb?0:down(K_E)-down(K_Q));
        float turn=ax(s.rx)+(!kb?0:down(K_RIGHT)-down(K_LEFT));
        float forward=ax(s.ly)+(!kb?0:down(K_W)-down(K_S));
        float strafe=ax(s.lx)+(!kb?0:down(K_D)-down(K_A));
        o.v[k++]=climb;o.v[k++]=turn;o.v[k++]=forward;o.v[k++]=strafe;o.v[k++]=selHeldFlag;
        {float cc=c.camKeys?float(bool(B&P_UP))-float(bool(B&P_DOWN))+(!kb?0:down(K_HOME)-down(K_END)):0.f;o.v[k++]=cc;}
        if(c.abi4){bool bothSh=(B&P_LB)&&(B&P_RB);
            float z=(r3Held&&!bothSh)?float(bool(B&P_LB))-float(bool(B&P_RB)):0.f;z+=!kb?0:down(K_PGDN)-down(K_PGUP);o.v[k++]=z;}else k++;
        {bool l=B&P_LEFT,r=B&P_RIGHT;l=l||(kb&&down(K_COMMA));r=r||(kb&&down(K_PERIOD));
         if(!(c.acro&&c.chaseMode==0)){if(l&&!heldL)o.e("rider",-1);if(r&&!heldR)o.e("rider",1);}heldL=l;heldR=r;}
        {{bool kk_=kb&&down(K_G);if(kk_&&!gH)o.e("cinemaG");gH=kk_;}
         float rx=ax(s.rx),kk=!kb?0.f:float(down(K_K))-float(down(K_J));o.v[k++]=rx;o.v[k++]=kk;}
        {bool r3=B&P_R3;
         if(r3&&!hR)zoomed=false;if(c.panUsed)zoomed=true;if(r3&&(B&(P_LB|P_RB|P_Y)))zoomed=true;
         if(!r3&&hR&&!zoomed&&!c.acro)o.e("r3tap");hR=r3;
         for(int i=0;i<5;i++){bool kk=kb&&down(K_0+i);if(kk&&!hK[i]){if(i>0&&down(K_CTRL))o.e("vpsave",i);else o.e("vpgo",i);}hK[i]=kk;}}
        o.v[k++]=(B&(P_A|P_B|P_X|P_Y|P_START))!=0;
        {bool y=r3Held&&(B&P_Y);if(y&&!hy)o.e("cinemaY");hy=y;}
        o.v[k++]=((B&P_A)&&!r3Held)||(kb&&down(K_L));o.v[k++]=((B&P_Y)&&!r3Held)||(kb&&down(K_F));
        o.v[k++]=((B&P_X)&&!r3Held)||(kb&&down(K_C));o.v[k++]=((B&P_B)&&!r3Held)||(kb&&down(K_R));
        // acro keys, hover shoulders, stabilized tilt and boost
        o.v[k++]=!kb?0:down(K_RIGHT)-down(K_LEFT);o.v[k++]=!kb?0:down(K_W)-down(K_S);o.v[k++]=!kb?0:down(K_D)-down(K_A);
        {bool padL=B&P_LB,padR=B&P_RB,hov=padL&&padR;
         o.v[k++]=(padL&&(!r3Held||hov))||(kb&&down(K_Z));o.v[k++]=(padR&&(!r3Held||hov))||(kb&&down(K_X));}
        if(k>32){printf("out overflow\n");exit(2);}
    }
};

// ---------- the same through the new layer, consumed in the order drone.h does ----------
struct Consumer{
    Layer L;
    void frame(const Raw& raw,float dt,const TCtx& c,Out& o,bool& togg){
        auto gl=L.global(raw,dt);togg=gl.toggle;
        if(gl.esc){o.exited=true;o.e("esc");return;}
        Frame f=L.frame(raw,dt);
        if(f.hideHud&&c.view!=2)o.e("hud");
        if(f.selHold)o.e("land");if(f.selTap)o.e("view");if(f.viewKey)o.e("view");if(f.landKey)o.e("land");
        if(c.chaseMode==0){if(f.stepPrev)o.e("step",-1);if(f.stepNext)o.e("step",1);}
        if(f.sound)o.e("sound");if(f.debug)o.e("debug");
        if(f.exitPad){o.exited=true;o.e("exitpad");return;}
        int k=0;o.v[k++]=f.climb;o.v[k++]=f.turn;o.v[k++]=f.forward;o.v[k++]=f.strafe;o.v[k++]=f.selAim;
        o.v[k++]=c.camKeys?f.camTilt:0.f;
        if(c.abi4)o.v[k++]=f.zoom;else k++;
        if(!(c.acro&&c.chaseMode==0)){if(f.riderPrev)o.e("rider",-1);if(f.riderNext)o.e("rider",1);}
        if(f.cinemaKey)o.e("cinemaG");
        o.v[k++]=f.padRX;o.v[k++]=f.cineKeys;
        if(L.r3Tap(c.panUsed)&&!c.acro)o.e("r3tap");
        for(int i=0;i<5;i++)if(f.vp[i]){if(i>0&&f.ctrl)o.e("vpsave",i);else o.e("vpgo",i);}
        o.v[k++]=f.anyFace;
        if(f.cinemaPad)o.e("cinemaY");
        o.v[k++]=f.lock;o.v[k++]=f.follow;o.v[k++]=f.line;o.v[k++]=f.zero;
        o.v[k++]=f.keyYaw;o.v[k++]=f.keyPit;o.v[k++]=f.keyRol;o.v[k++]=f.hovL;o.v[k++]=f.hovR;
    }
};

static int bad=0,frames=0;
static void same(const char* tag,int fr,const Out& a,const Out& b){
    frames++;
    if(a.ev!=b.ev||a.exited!=b.exited||memcmp(a.v,b.v,sizeof a.v)){
        if(bad++<8){printf("MISMATCH %s frame %d\n old:",tag,fr);for(auto& s:a.ev)printf(" %s",s.c_str());printf("\n new:");for(auto& s:b.ev)printf(" %s",s.c_str());
            for(int i=0;i<32;i++)if(a.v[i]!=b.v[i])printf("\n  v[%d] old %g new %g",i,a.v[i],b.v[i]);printf("\n");}}
}
// The neutral gate of alpha.5a, written down independently of input_core.h: after the first frame and after the focus is back, what is held
// (buttons, keys, right stick) must be let go before it counts. Both implementations below get the gated snapshot where the 1.3.2 one needs it.
struct TGate{bool first=true,wasFocus=true,ax=false;uint16_t bb=0;bool bk[K_COUNT]={};
    Raw apply(const Raw& in){
        Raw r=in;
        if(in.focused&&!wasFocus){bb=in.buttons;for(int k=0;k<K_COUNT;k++)bk[k]=in.key[k]&&k!=K_F6&&k!=K_ESC;ax=true;}
        if(first){first=false;if(in.focused){bb|=in.buttons;ax=true;}}
        wasFocus=in.focused;
        bb&=in.focused?in.buttons:uint16_t(0);r.buttons&=uint16_t(~bb);
        for(int k=0;k<K_COUNT;k++){if(bk[k]&&!in.key[k])bk[k]=false;if(bk[k])r.key[k]=false;}
        if(ax){bool still=std::abs(int(in.rx))>=7000||std::abs(int(in.ry))>=7000;if(still||!in.focused)r.rx=r.ry=0;else ax=false;if(!in.focused)ax=true;}
        return r;}
};
struct Run{
    Legacy a;Consumer b;TGate g;double last=0,now=0;int fr=0;
    void reset(){a=Legacy();b=Consumer();g=TGate();last=0;}
    // one frame: both implementations get the same snapshot and the same dt (from the shared QPC clamp)
    void step(const Raw& raw,double dtSec,const TCtx& c,const char* tag){
        now+=dtSec;float dt=frameDt(last,now);
        Out oa,ob;bool ta,tb;
        {Raw gr=g.apply(raw);a.frame(gr,gr,dt,c,oa,true,ta);}b.frame(raw,dt,c,ob,tb);
        if(ta!=tb){bad++;printf("MISMATCH %s F6 toggle frame %d\n",tag,fr);}
        same(tag,fr++,oa,ob);
        if(oa.exited)reset();   // (after Esc / Start the drone is off; a new start begins with fresh detectors)
    }
};
static uint32_t rs=12345;static uint32_t rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}
static float frand(){return (rnd()&0xffff)/65535.f;}

int main(){
    // 1) hand-made: Select tap / hold at several frame rates, and the thresholds
    const double fps[]={30,60,144};
    for(double f:fps)for(int ms=100;ms<=800;ms+=25){
        Run r;TCtx c;Raw p;p.focused=true;double dt=1/f;
        for(int i=0;i<10;i++)r.step(p,dt,c,"sel idle");
        p.buttons=P_BACK;for(double t=0;t<ms/1000.0;t+=dt)r.step(p,dt,c,"sel down");
        p.buttons=0;for(int i=0;i<10;i++)r.step(p,dt,c,"sel up");}
    // LB / RB taps of different length, both shoulders, either release order, with R3
    for(double f:fps)for(int ms=50;ms<=600;ms+=25)for(int mode=0;mode<6;mode++){
        Run r;TCtx c;Raw p;p.focused=true;double dt=1/f;
        uint16_t b1=(mode&1)?P_RB:P_LB,b2=P_LB|P_RB;
        auto hold=[&](uint16_t b,int msec){p.buttons=b;for(double t=0;t<msec/1000.0;t+=dt)r.step(p,dt,c,"shoulder");p.buttons=0;for(int i=0;i<6;i++)r.step(p,dt,c,"shoulder up");};
        if(mode<2)hold(b1,ms);
        else if(mode<4){ // both, released one after the other
            p.buttons=b2;for(double t=0;t<ms/1000.0;t+=dt)r.step(p,dt,c,"both");
            p.buttons=(mode&1)?P_LB:P_RB;for(int i=0;i<10;i++)r.step(p,dt,c,"rel1");p.buttons=0;for(int i=0;i<6;i++)r.step(p,dt,c,"rel2");}
        else{p.buttons=b1|P_R3;for(double t=0;t<ms/1000.0;t+=dt)r.step(p,dt,c,"r3+sh");p.buttons=b1;r.step(p,dt,c,"r3 off");p.buttons=0;for(int i=0;i<6;i++)r.step(p,dt,c,"up");}}
    // 2) random sequences: pad + keyboard, mixed frame rates, stalls, focus loss, random contexts
    const uint16_t btns[]={P_UP,P_DOWN,P_LEFT,P_RIGHT,P_START,P_BACK,P_L3,P_R3,P_LB,P_RB,P_A,P_B,P_X,P_Y};
    for(int run=0;run<400;run++){
        Run r;Raw p;p.focused=true;TCtx c;double base=1/(run%3==0?30.0:run%3==1?60.0:144.0);
        for(int i=0;i<4000;i++){
            if(rnd()%12==0){uint16_t b=btns[rnd()%14];if(b!=P_START||rnd()%40==0)p.buttons^=b;}
            if(rnd()%10==0){int k=rnd()%K_COUNT;if(k!=K_ESC||rnd()%60==0)p.key[k]=!p.key[k];}
            if(rnd()%25==0){int16_t* ax[]={&p.lx,&p.ly,&p.rx,&p.ry};*ax[rnd()%4]=(int16_t)((int)(frand()*65535)-32768);if(rnd()%2)*ax[rnd()%4]=0;}
            if(rnd()%30==0){p.lt=rnd()%256;p.rt=rnd()%256;if(rnd()%2)p.lt=0;}
            if(rnd()%200==0){if(p.focused){p.buttons=0;memset(p.key,0,sizeof p.key);p.lx=p.ly=p.rx=p.ry=0;p.lt=p.rt=0;r.step(p,base,c,"neutral before focus loss");}p.focused=!p.focused;}
            if(rnd()%50==0){c.chaseMode=rnd()%3;c.acro=rnd()%2;c.view=rnd()%4;c.panUsed=rnd()%2;c.camKeys=rnd()%2;c.abi4=rnd()%8!=0;}
            double dt=rnd()%150==0?0.1:base*(0.8+0.4*frand());
            r.step(p,dt,c,"random");
        }
    }
    // 3) the first frame, a frame with dt = 0 and absurd dt
    {Run r;TCtx c;Raw p;p.focused=true;p.buttons=0;r.step(p,0.0,c,"first");p.buttons=P_BACK;r.step(p,0.0,c,"zero");r.step(p,5.0,c,"huge");}
    // 4) the hold fires once at 0.6 s and a tap never follows it; tap < 0.6 s gives one view change
    {Layer L;Raw p;p.focused=true;L.frame(p,1/144.f);p.buttons=P_BACK;int holds=0,taps=0;
     for(int i=0;i<200;i++){auto f=L.frame(p,1/144.f);holds+=f.selHold;taps+=f.selTap;}
     p.buttons=0;for(int i=0;i<20;i++){auto f=L.frame(p,1/144.f);holds+=f.selHold;taps+=f.selTap;}
     if(holds!=1||taps!=0){bad++;printf("hold: %d holds %d taps (want 1 / 0)\n",holds,taps);}
     p.buttons=P_BACK;for(int i=0;i<30;i++){auto f=L.frame(p,1/144.f);holds+=f.selHold;taps+=f.selTap;}
     p.buttons=0;for(int i=0;i<5;i++){auto f=L.frame(p,1/144.f);holds+=f.selHold;taps+=f.selTap;}
     if(holds!=1||taps!=1){bad++;printf("tap: %d holds %d taps (want 1 / 1)\n",holds,taps);}}
    // 5) no focus: nothing from pad or keyboard gets through; F6 / Esc only with focus
    {Layer L;Raw p;p.focused=false;p.buttons=0xFFFF;p.lx=30000;p.key[K_F6]=true;p.key[K_ESC]=true;for(int k=0;k<K_COUNT;k++)p.key[k]=true;
     auto g=L.global(p,.016f);Frame f=L.frame(p,.016f);
     if(g.toggle||g.esc||f.btn||f.lx||f.climb||f.turn||f.hideHud||f.exitPad||f.riderNext||f.vp[0]){bad++;printf("focus leak\n");}}
    printf("%d frames compared, %d mismatches\n",frames,bad);
    printf(bad?"FAILED\n":"input test ok\n");
    return bad!=0;
}
