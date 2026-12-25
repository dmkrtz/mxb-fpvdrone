// Offline check of the Quick Menu (alpha.6). No game, no MXB-UI, g++ only:  sh tools/qmenu_test.sh [folder for the layout report]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <set>
#include <fstream>
#include <sstream>
#include <string>
#include <regex>
#include "../qmenu.h"
#include "../ctl_presets.h"
using namespace qm;
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static std::string slurp(const char* f){std::ifstream i(f);std::stringstream s;s<<i.rdbuf();return s.str();}

// A realistic Env: the numeric settings (label, range, step, format) are read from the real settings table in tune.h.
static void fillMeta(Env& e,const std::string& tune){
    std::regex re("\\{\"([a-z0-9_]+)\",\"([^\"]*)\",\"([a-z]+)\",(-?[0-9.]+)f?,(-?[0-9.]+)f?,(-?[0-9.]+)f?,(-?[0-9.]+)f?,\"([^\"]*)\"");
    for(auto it=std::sregex_iterator(tune.begin(),tune.end(),re);it!=std::sregex_iterator();++it){auto& m=*it;if(m[3]=="hidden")continue;
        Meta mt;mt.label=m[2];mt.fmt=m[8];mt.mn=std::stof(m[5]);mt.mx=std::stof(m[6]);mt.st=std::stof(m[7]);if(mt.mx>mt.mn){e.meta[m[1]]=mt;e.v[m[1]]=std::stof(m[4]);}}
    Meta v;v.label="Volume";v.fmt="%.0f %%";v.mn=0;v.mx=100;v.st=5;e.meta["sound_vol"]=v;
    e.v["osd"]=1;e.v["sound_on"]=1;e.v["fmode"]=0;e.v["cc_manual"]=0;e.v["cc_auto"]=2;e.v["hud_visible"]=1;e.v["ctl_preset"]=1;
}
static std::string TUNE;
static Env base(){Env e;fillMeta(e,TUNE);e.riders={{3,"P1  #3 Anna"},{7,"P2  #7 Ben"},{12,"P3  #12 Cara"}};e.controls={"x"};return e;}
static bool has(const Page* p,const std::string& id){if(!p)return false;for(auto& i:p->items)if(i.id==id)return true;return false;}
static bool hasLabel(const Page* p,const std::string& l){if(!p)return false;for(auto& i:p->items)if(i.label==l)return true;return false;}
static int depth(const std::vector<Page>& P,const std::string& id,int d=1,int lim=8){const Page* p=findPage(P,id);int m=d;if(!p||d>lim)return d;for(auto& i:p->items)if(i.k==PAGE)m=std::max(m,depth(P,i.page,d+1,lim));return m;}

struct Drv{   // drives the menu like drone.h: held levels per frame
    Menu m;Env e;double dt;std::vector<Cmd> log;
    Drv(double fps=60):dt(1/fps){e=base();m.openMenu();Held h;step(h);}   // (arming frame: nothing held)
    void step(const Held& h){auto c=m.update(h,float(dt),e);for(auto& x:c){log.push_back(x);apply(x);}}
    void apply(const Cmd& c){if(c.t==Cmd::SET)e.v[c.id]=c.v;}   // the dispatcher of drone.h, reduced to the value store
    void tap(Held h,int frames=3){step(h);Held n;for(int i=1;i<frames;i++)step(n);}
    int count(Cmd::T t,const std::string& id=""){int n=0;for(auto& c:log)if(c.t==t&&(id.empty()||c.id==id))n++;return n;}
    void goTo(const std::string& page){m.stack={"main"};m.cur={0};m.top={0};std::vector<std::string> path;
        if(page!="main"){/*find a path by breadth first search*/auto P=pages(e);std::map<std::string,std::string> par;std::vector<std::string> q{"main"};par["main"]="";
            for(size_t i=0;i<q.size();i++){auto* pg=findPage(P,q[i]);if(!pg)continue;for(auto& it:pg->items)if(it.k==PAGE&&!par.count(it.page)){par[it.page]=q[i];q.push_back(it.page);}}
            for(std::string c=page;c!="main"&&par.count(c);c=par[c])path.insert(path.begin(),c);}
        for(auto& p:path){m.stack.push_back(p);m.cur.push_back(0);m.top.push_back(0);}}
};
static void sel(Drv& d,const std::string& id){auto P=pages(d.e);auto* pg=findPage(P,d.m.pageId());for(size_t i=0;i<pg->items.size();i++)if(pg->items[i].id==id){d.m.cur.back()=int(i);return;}CHECK(false);}

// SIMULATED previews (not game screenshots): the pages model drawn with the real layout() numbers as SVG, plus the controls overview as text.
static std::string esc(std::string t){std::string o;for(char c:t){if(c=='<')o+="&lt;";else if(c=='>')o+="&gt;";else if(c=='&')o+="&amp;";else o+=c;}return o;}
static void previewSvg(const std::string& dir,const std::string& name,const Env& e,const std::string& pageId,int cursor,int W,int H){
    auto P=pages(e);const Page* pg=findPage(P,pageId);if(!pg)return;Layout L=layout(float(W),float(H));
    std::ofstream o(dir+"/"+name+".svg");o<<"<svg xmlns='http://www.w3.org/2000/svg' width='"<<W<<"' height='"<<H<<"' viewBox='0 0 "<<W<<" "<<H<<"' font-family='Segoe UI,Arial,sans-serif'>\n";
    o<<"<rect width='100%' height='100%' fill='#2b3a2b'/><rect y='"<<H*.62f<<"' width='100%' height='"<<H*.38f<<"' fill='#3d3326'/>\n";
    o<<"<text x='"<<W-20<<"' y='"<<H-16<<"' text-anchor='end' fill='#fff' fill-opacity='.7' font-size='20'>SIMULATED PREVIEW (pages model + layout, not a game screenshot)</text>\n";
    o<<"<rect x='"<<L.x<<"' y='"<<L.y<<"' width='"<<L.w<<"' height='"<<L.h<<"' rx='10' fill='#0b1218' fill-opacity='.82'/>\n";
    o<<"<text x='"<<L.x+L.pad+6<<"' y='"<<L.y+L.pad+L.font<<"' fill='#fff' font-size='"<<L.font<<"' font-weight='bold'>"<<esc(pg->title)<<"</text>\n";
    const float ry0=L.y+L.pad+L.row*1.9f;int n=int(pg->items.size());int top=std::max(0,std::min(cursor-L.rows+1,n-L.rows));if(cursor<L.rows)top=0;
    for(int r=0;r<L.rows&&top+r<n;r++){const Item& it=pg->items[top+r];const float y=ry0+r*L.row;const bool sel=top+r==cursor;
        if(sel)o<<"<rect x='"<<L.x+L.pad<<"' y='"<<y<<"' width='"<<L.w-2*L.pad<<"' height='"<<L.row<<"' rx='6' fill='#ff9a1f' fill-opacity='.35'/>\n";
        o<<"<text x='"<<L.x+L.pad+10<<"' y='"<<y+L.row*.68f<<"' fill='#fff' fill-opacity='"<<(it.enabled?".95":".4")<<"' font-size='"<<L.font<<"'>"<<esc((it.current?"* ":"")+it.label)<<"</text>\n";
        std::string v=it.value+(it.k==PAGE?"  >":"");if(!v.empty())o<<"<text x='"<<L.x+L.w-L.pad-6<<"' y='"<<y+L.row*.68f<<"' text-anchor='end' fill='"<<(it.k==TOGGLE&&it.on?"#ff9a1f":"#dde")<<"' font-size='"<<L.font*.92f<<"'>"<<esc(v)<<"</text>\n";}
    const float fy=L.y+L.h-L.pad-L.row*.5f;
    o<<"<line x1='"<<L.x+L.pad<<"' x2='"<<L.x+L.w-L.pad<<"' y1='"<<fy-L.row*.5f<<"' y2='"<<fy-L.row*.5f<<"' stroke='#fff' stroke-opacity='.12'/>\n";
    o<<"<text x='"<<L.x+L.pad+6<<"' y='"<<fy<<"' fill='#fff' fill-opacity='.6' font-size='"<<L.font*.62f<<"'>D-pad: move   A: select   B: back   Select: close</text></svg>\n";
}
int main(int argc,char** argv){
    TUNE=slurp("tune.h");CHECK(TUNE.size()>1000);
    printf("== alpha.6: Quick Menu ==\n");
    // ---- 1. structure ----
    {Env e=base();auto P=pages(e);std::set<std::string> ids;for(auto& p:P)ids.insert(p.id);CHECK(ids.size()==P.size());
     int links=0,missing=0,dup=0;for(auto& p:P){std::set<std::string> seen;for(auto& i:p.items){if(i.k==PAGE){links++;if(!findPage(P,i.page))missing++;}if(i.k!=INFO&&!seen.insert(i.id).second)dup++;}}
     CHECK(missing==0&&dup==0);const int dmax=depth(P,"main");CHECK(dmax<=4);
     auto* mp=findPage(P,"main");
     for(const char* l:{"Operating mode","Camera view","Rider","Reset Shot","HUD","Controls","Settings"})CHECK(hasLabel(mp,l));
     CHECK(has(findPage(P,"osd"),"osd")&&has(findPage(P,"osd"),"hint_mode")&&has(findPage(P,"osd"),"hud_visible")&&has(findPage(P,"osd"),"osd_telem")&&has(findPage(P,"osd"),"osd_rider"));   // alpha.6.1: one master switch, telemetry / rider information / hints separate
     {int d=0,n=0;for(auto& pg2:P)for(auto& it:pg2.items)if(it.k!=INFO){n++;if(it.desc.empty())d++;}CHECK(has(mp,"page:controls"));CHECK(n>40);printf("  %d rows without a description (of %d)\n",d,n);}
     for(auto& pg2:P)for(auto& it:pg2.items)if(it.k==TOGGLE||it.k==CHOICE)CHECK(!it.desc.empty());
     CHECK(hasLabel(findPage(P,"camera"),"Recenter camera")&&hasLabel(findPage(P,"camera"),"Reset zoom")&&hasLabel(findPage(P,"camera"),"Action camera gimbal"));
     CHECK(hasLabel(findPage(P,"follow"),"Reset follow position")&&hasLabel(findPage(P,"follow"),"Centerline")&&has(findPage(P,"follow"),"follow_style")&&has(findPage(P,"follow"),"alt_ctrl"));
     auto* mo=findPage(P,"flight");CHECK(has(mo,"fmode")&&has(mo,"pilot")&&has(mo,"land")&&has(findPage(P,"adv_ctl"),"ctrl_scheme")&&has(findPage(P,"adv_ctl"),"ctrl_profile")&&has(findPage(P,"osd"),"sound_on"));
     printf("  %d pages, %d page links, deepest path %d levels, no duplicate ids, every link resolves\n",int(P.size()),links,dmax);}
    // ---- 2. relevance ----
    {Env e=base();e.acro=true;e.chase=0;e.v["fmode"]=1;auto P=pages(e);auto* mp=findPage(P,"main");
     CHECK(!has(findPage(P,"camera"),"vp_next")&&!has(findPage(P,"camera"),"cc_manual")&&!has(mp,"vp_next"));   // no camera control entries in acro
     CHECK(has(mp,"reset_shot")&&has(mp,"page:osd")&&has(mp,"page:modes")&&has(mp,"page:adv")&&has(mp,"page:controls"));           // but the way out, the OSD and the settings stay
     // alpha.6.1c: the Quick Menu is short - what is quick stays, the rest is under Settings
     {Env q=base();auto Q=pages(q);auto* m=findPage(Q,"main");CHECK(m->items.size()<=8);
      for(const char* g:{"cc_manual","cc_auto","shot_preset","page:flight","page:camera","page:follow","page:online","vp_next"})CHECK(!has(m,g));
      auto* st=findPage(Q,"adv");for(const char* g:{"page:online","page:camera","page:follow","page:flight","page:adv_ctl","page:osd","page:adv_look","page:adv_share"})CHECK(has(st,g));CHECK(st->items.size()<=9);   // the same 8 pages as F8, one list
      CHECK(findPage(Q,"adv")->title=="Settings");}
     e.acro=false;e.chase=2;e.v["fmode"]=0;P=pages(e);CHECK(has(findPage(P,"camera"),"cc_auto")&&has(findPage(P,"camera"),"cc_manual")&&has(findPage(P,"camera"),"vp_next")&&has(findPage(P,"camera"),"mb_on"));
     e.chase=0;P=pages(e);CHECK(has(findPage(P,"camera"),"cc_manual")&&has(findPage(P,"camera"),"cc_auto"));
     // the five flight modes are discoverable (modes page, FPV Assisted, More > Flight mode)
     auto* pm=findPage(P,"modes");auto* pa=findPage(P,"assist");CHECK(has(pm,"op:"+std::to_string(OP_ACRO))&&has(pm,"page:assist")&&has(pa,"op:"+std::to_string(OP_ANGLE))&&has(pa,"op:"+std::to_string(OP_HORIZON))&&has(pa,"op:"+std::to_string(OP_TRAINER))&&has(pm,"op:"+std::to_string(OP_CLASSIC))&&has(pm,"op:"+std::to_string(OP_HYBRID))&&has(findPage(P,"flight"),"fmode"));
     CHECK(!has(pm,"op:"+std::to_string(OP_CUSTOM)));e.haveCustom=true;P=pages(e);CHECK(has(findPage(P,"modes"),"op:"+std::to_string(OP_CUSTOM)));
     printf("  relevance: acro hides camera / Follow entries and keeps Reset Shot, OSD, modes, settings; Custom only when one is saved\n");}
    // ---- 3. operating modes: every start state, every mode ----
    {int combos=0,ok=0;for(int want=0;want<OP_COUNT;want++)for(int chase=0;chase<3;chase++)for(int target=0;target<2;target++){combos++;
        Plan p=plan(Op(want),chase);int after=applyButtons(chase,p.buttons,target);
        const int expect=(want==OP_WATCH)?1:(want==OP_FOLLOW||want==OP_CLASSIC||want==OP_BROADCAST||want==OP_HYBRID)?2:0;
        // a mode that needs a target but has none stays in manual flight and says so (needTarget): the caller picks one first, then the same plan works
        const bool good=(expect==0||target||chase!=0)?after==expect:(after==0&&p.needTarget);   // (a target matters only when starting from manual flight)
        if(good)ok++;else{printf("  mode %d from chase %d target %d -> %d (expected %d)\n",want,chase,target,after,expect);}CHECK(good);
        // two choices in a row: the second one is the same plan from the new state (repeatable)
        if(target){Plan q=plan(Op(want),after);CHECK(applyButtons(after,q.buttons,true)==expect);}}
     printf("  operating modes: %d / %d combinations of (mode, start state, target present) end in the right state, repeating a choice is stable\n",ok,combos);
     // the live state reads back as the chosen mode
     for(int want=0;want<OP_COUNT;want++){Env e=base();e.haveCustom=true;Plan p=plan(Op(want),0);
        if(p.custom){e.customOn=true;}else{if(p.fmode>=0)e.v["fmode"]=float(p.fmode);if(p.ccManual>=0)e.v["cc_manual"]=float(p.ccManual);if(p.shot>=0)e.v["shot_preset"]=float(p.shot);e.chase=applyButtons(0,p.buttons,true);}
        CHECK(current(e)==Op(want));}
     Env h=base();h.chase=2;h.v["shot_preset"]=2;CHECK(current(h)==OP_HYBRID);h.v["shot_preset"]=3;CHECK(current(h)==OP_CLASSIC);h.v["shot_preset"]=0;CHECK(current(h)==OP_FOLLOW);}   // alpha.6.1: Hybrid FPV and Classic Chase are operating presets of their own
    // ---- 4. navigation ----
    for(int fps:{30,60,144}){
        Drv d(fps);Held h;
        // held buttons at opening do nothing until they are let go
        {Menu m;Env e=base();m.openMenu();Held a;a.confirm=true;a.down=true;int n=0;for(int i=0;i<30;i++)n+=int(m.update(a,1/60.f,e).size());CHECK(n==0&&m.cursor()==0);
         Held z;m.update(z,1/60.f,e);a={};a.down=true;m.update(a,1/60.f,e);CHECK(m.cursor()==1);}
        // down / up with wrap, a press = exactly one step
        h={};h.down=true;d.tap(h);CHECK(d.m.cursor()==1);h={};h.up=true;d.tap(h);CHECK(d.m.cursor()==0);h={};h.up=true;d.tap(h);auto n=pages(d.e)[0].items.size();CHECK(d.m.cursor()==int(n)-1);
        // confirm on a PAGE pushes it, back pops it
        d.m.cur.back()=0;h={};h.confirm=true;d.tap(h);CHECK(d.m.pageId()=="modes"&&d.m.stack.size()==2);h={};h.back=true;d.tap(h);CHECK(d.m.pageId()=="main");
        // back at the root closes (once), nothing else is emitted
        h={};h.back=true;d.tap(h);CHECK(!d.m.open&&d.count(Cmd::CLOSE)==1);
        // Select (close) closes from depth 3, a second press does nothing
        Drv c(fps);c.goTo("assist");c.m.visibleRows=10;h={};h.close=true;c.tap(h);CHECK(!c.m.open&&c.count(Cmd::CLOSE)==1);c.tap(h);CHECK(c.count(Cmd::CLOSE)==1);
        // numeric adjust: step, clamp, repeat
        Drv n2(fps);n2.goTo("follow");sel(n2,"dist");float v0=n2.e.v["dist"];h={};h.right=true;n2.tap(h);CHECK(std::fabs(n2.e.v["dist"]-(v0+.05f))<1e-4f);h={};h.left=true;n2.tap(h);n2.tap(h);CHECK(std::fabs(n2.e.v["dist"]-(v0-.05f))<1e-4f);
        for(int i=0;i<60;i++){h={};h.right=true;n2.tap(h,2);}CHECK(n2.e.v["dist"]<=3.0001f);
        // choice / toggle
        Drv t(fps);t.goTo("osd");sel(t,"osd");h={};h.right=true;t.tap(h);CHECK(t.e.v["osd"]==0.f);h={};h.confirm=true;t.tap(h);CHECK(t.e.v["osd"]==1.f);
        sel(t,"hint_mode");float hm=t.e.v["hint_mode"];h={};h.right=true;t.tap(h);CHECK(t.e.v["hint_mode"]==std::fmod(hm+1,4));
        // an action emits one ACT
        Drv a(fps);sel(a,"reset_shot");h={};h.confirm=true;a.tap(h);CHECK(a.count(Cmd::ACT,"reset_shot")==1);
        // key repeat: held down for 1.0 s = first step at once, then after 0.45 s every 0.12 s
        Drv r(fps);int cur0=r.m.cursor();h={};h.down=true;for(double s=0;s<1.0;s+=1.0/fps)r.step(h);const int nn=int(pages(r.e)[0].items.size());int steps=((r.m.cursor()-cur0)%nn+nn)%nn;
        const int expect=1+int(std::floor((1.0-.45)/.12))+1;CHECK(std::abs(steps-expect)<=2);
        if(fps==60)printf("  navigation at 30 / 60 / 144 fps: single steps, wrap, push / pop, close at the root and from depth 3, clamp, toggle, choice, repeat (%d steps in 1 s at %d fps)\n",steps,fps);}
    // ---- 5. rider selection without MRP3 ----
    {Drv d;d.goTo("riders");auto P=pages(d.e);auto* pg=findPage(P,"riders");CHECK(pg->items.size()==3);sel(d,"pick:7");Held h;h.confirm=true;d.tap(h);CHECK(d.count(Cmd::ACT,"pick:7")==1);
     d.e.riders.clear();P=pages(d.e);CHECK(findPage(P,"riders")->items.size()==1&&findPage(P,"riders")->items[0].k==INFO);   // no rider: a line, no dead button
     d.e.riders={{3,"P1  #3"}};d.e.rider=3;P=pages(d.e);CHECK(findPage(P,"riders")->items[0].current);
     for(int n:{1,5,24,60}){Env e=base();e.riders.clear();for(int i=0;i<n;i++)e.riders.push_back({i,"P"+std::to_string(i+1)+"  #"+std::to_string(i)+" Long Rider Name Surname"});auto Q=pages(e);CHECK(int(findPage(Q,"riders")->items.size())==n);}
     printf("  rider selection: 0 / 1 / 5 / 24 / 60 riders, pick emits one command, the current one is marked\n");}
    // ---- 6. settings coverage: every control the menu offers has a place in the one settings store ----
    {   // alpha.6.1c: nothing exists only in MXB-UI: every F8 setting (tune.h) is reachable on the drone's own Settings pages, with the same key
     Env e=base();e.v["layout"]=1;auto P=pages(e);std::set<std::string> used;for(auto& p:P)for(auto& i:p.items)if(i.k==NUM||i.k==CHOICE||i.k==TOGGLE||i.k==ACTION)used.insert(i.id);
     std::regex re("\\{\"([a-z0-9_]+)\",\"[^\"]*\",\"([a-z]+)\",");int total=0,miss=0;
     static const std::set<std::string> internal={"pan","cinema","return_manual","return_auto","horizon_lock","sw_smooth","key_menu","hz_hold","follow"};   // not user settings (state / legacy / mapped to menu_key)
     for(auto it=std::sregex_iterator(TUNE.begin(),TUNE.end(),re);it!=std::sregex_iterator();++it){const std::string id=(*it)[1];if(internal.count(id))continue;total++;if(!used.count(id)){printf("  F8 setting without a Settings entry: %s\n",id.c_str());miss++;}}
     for(const char* id:{"online","preset","pilot","fmode","layout","thr_in","inv_pitch","air_mode","alt_hold","turtle","osd","sound_on","sound_vol","d_frame","d_accent","d_props","d_tpu","d_ant","d_cam","mdl_imp","reset_preset","exp_follow","imp_acro","exp_design","exp_sound"}){total++;if(!used.count(id)){printf("  F8 item without a Settings entry: %s\n",id);miss++;}}
     CHECK(miss==0);printf("  parity: %d F8 settings and buttons, all on the drone's Settings pages\n",total);
     // Online: switch on, status line, consent text, and persistence through the one store (Cmd::SET "online")
     auto* on=findPage(P,"online");CHECK(has(on,"online")&&has(on,"online_info")&&on->items.size()==3&&on->items[1].k==INFO);
     CHECK(!findPage(P,"online")->items[2].desc.empty()&&findPage(P,"online")->items[2].desc.find("fpv.mxb-mods.com")!=std::string::npos);
     Drv d;d.goTo("online");sel(d,"online");Held h;h.confirm=true;d.tap(h);CHECK(d.count(Cmd::SET,"online")==1&&d.e.v["online"]>.5f);
     Env s=base();s.onlineStatus="Joining the room...";auto S=pages(s);CHECK(findPage(S,"online")->items[1].label=="Status: Joining the room...");
     Env o2=base();o2.v["online"]=1;CHECK(findPage(pages(o2),"adv")->items.size()>3);
    }
    {Env e=base();e.uiHandoff=true;e.uiKey="F8";auto P=pages(e);std::set<std::string> used;for(auto& p:P)for(auto& i:p.items)if(i.k==NUM||i.k==CHOICE||i.k==TOGGLE)used.insert(i.id);
     std::set<std::string> known;{std::regex re("\\{\"([a-z0-9_]+)\",\"");for(auto it=std::sregex_iterator(TUNE.begin(),TUNE.end(),re);it!=std::sregex_iterator();++it)known.insert((*it)[1]);}
     std::string ms=TUNE.substr(TUNE.find("static bool menuSet"));ms=ms.substr(0,ms.find("static void menuMode"));
     std::regex re2("strcmp\\(id,\"([a-z0-9_]+)\"\\)");for(auto it=std::sregex_iterator(ms.begin(),ms.end(),re2);it!=std::sregex_iterator();++it)known.insert((*it)[1]);
     known.insert("hud_visible");   // drone.h
     {std::regex rd("\\{\"(d_[a-z]+)\",&");for(auto it=std::sregex_iterator(TUNE.begin(),TUNE.end(),rd);it!=std::sregex_iterator();++it)known.insert((*it)[1]);}   // dopts: the drone design choices
     int miss=0;for(auto& u:used)if(!known.count(u)){printf("  no store for %s\n",u.c_str());miss++;}CHECK(miss==0);
     printf("  settings: %d distinct controls in the menu, all have a key in tune.h / menuSet / drone.h\n",int(used.size()));
     // the groups the assignment names are all reachable offline
     auto adv=findPage(P,"adv");for(const char* g:{"page:follow","page:camera","page:flight","page:adv_ctl","page:osd","page:adv_look","page:online","page:adv_share"})CHECK(has(adv,g));
     CHECK(has(findPage(P,"adv_ctl"),"ctl_preset")&&has(findPage(P,"adv_ctl"),"ctrl_profile")&&has(findPage(P,"adv_ctl"),"menu_key")&&has(findPage(P,"adv_ctl"),"ctrl_scheme"));}
    // ---- 7. with / without MXB-UI: the same pages, the hand-off is only an extra item ----
    {Env a=base();a.uiHandoff=false;a.uiKey="";Env b=base();b.uiHandoff=true;b.uiKey="F8";Env c=base();c.uiHandoff=false;c.uiKey="F8";
     auto A=pages(a),B=pages(b),C=pages(c);
     CHECK(!has(findPage(A,"adv"),"open_ui")&&has(findPage(B,"adv"),"open_ui")&&!has(findPage(C,"adv"),"open_ui"));
     CHECK(A.size()==B.size()&&A.size()==C.size());
     for(auto* P:{&A,&B,&C}){auto* adv=findPage(*P,"adv");CHECK(has(adv,"page:follow")&&has(adv,"page:adv_ctl"));}   // the drone-owned route is always there
     auto txt=[&](std::vector<Page>& P){std::string s;for(auto& p:P)for(auto& i:p.items)s+=i.label+" "+i.value+"|";return s;};
     CHECK(txt(A).find("F8")==std::string::npos);                       // no host key known: no shortcut is ever invented
     CHECK(txt(C).find("F8")!=std::string::npos&&txt(B).find("F8")!=std::string::npos);   // a verified name is shown as given
     // the hand-off item only emits OPEN_UI; whatever the caller does with it, the menu stays usable
     Drv d;d.e=b;d.goTo("adv");sel(d,"open_ui");Held h;h.confirm=true;d.tap(h);CHECK(d.count(Cmd::OPEN_UI)==1&&d.m.open);
     printf("  MXB-UI: absent / unknown key / API 4 with key: same pages; the hand-off item exists only with a verified OpenWindow; no shortcut text without a host key\n");}
    // ---- 8. controls overview from the real bindings ----
    {auto M=controlsLines(true,false,false,0,true,true),C=controlsLines(false,false,false,0,true,true),S=controlsLines(true,true,false,0,true,true),K=controlsLines(true,false,false,0,false,true),G=controlsLines(true,false,false,0,true,false);
     auto join=[](const std::vector<std::string>& v){std::string s;for(auto& x:v)s+=x+"\n";return s;};
     CHECK(join(M).find("Modern")!=std::string::npos&&join(C).find("Classic")!=std::string::npos&&join(S).find("Single Stick")!=std::string::npos);
     CHECK(join(C).find("Follow:  A")!=std::string::npos&&join(C).find("Boost:  L3")!=std::string::npos);   // read from the Classic table
     CHECK(join(S).find("right stick")!=std::string::npos&&join(S).find("X: Reset Shot")!=std::string::npos);
     CHECK(join(K).find("A: Follow")==std::string::npos&&join(K).find("D-pad")==std::string::npos);        // keyboard only: no pad hints
     CHECK(join(G).find("Keys:")==std::string::npos);                                                       // pad only: no key hints
     for(auto* v:{&M,&C,&S,&K,&G})CHECK(join(*v).find("F8")==std::string::npos&&join(*v).find("F7")==std::string::npos);
     CHECK(join(controlsLines(true,false,false,2,true,true)).find("A / B: release")!=std::string::npos&&join(controlsLines(true,false,false,1,true,true)).find("Y / B: release")!=std::string::npos);   // follows the flight state
     CHECK(join(M).find("Quick Menu")!=std::string::npos&&join(C).find("R3 + Select")!=std::string::npos);
     printf("  controls overview: Modern / Classic / Single Stick, keyboard only, pad only, per flight state; no F7 / F8 anywhere\n");}
    // ---- 9. layout ----
    {FILE* rep=nullptr;int cases=0,fail=0;const int res[][2]={{1280,720},{1366,768},{1600,900},{1920,1080},{2560,1080},{2560,1440},{3440,1440},{3840,2160},{1024,768}};
     for(auto& r:res)for(float sc:{1.f,1.35f}){const float W=float(r[0]),H=float(r[1]);Layout L=layout(W,H,sc);cases++;
        bool ok=L.x>=0&&L.y>=0&&L.x+L.w<=W*.5f&&L.y+L.h<=H&&L.rows>=3&&L.font>=13&&L.row>L.font&&L.rows*L.row+L.pad*2+L.row*5.25f<=L.h+L.row*2.5f&&L.pad+L.row*1.9f+L.rows*L.row<=L.h-L.pad-L.row*1.95f+.01f&&(L.x+L.w)<W*.6f;   // the centre of the picture stays free
        auto width=[&](const std::string& s){return float(s.size())*L.font*.55f;};
        for(int len:{8,24,48,90}){std::string lab(len,'W');std::string f=fit(lab,L.w-2*L.pad-12,width);ok=ok&&width(f)<=L.w-2*L.pad-12+1;}
        if(!ok){fail++;printf("  layout %dx%d scale %.2f: %.0f,%.0f %.0fx%.0f rows %d font %.1f\n",r[0],r[1],sc,L.x,L.y,L.w,L.h,L.rows,L.font);}CHECK(ok);}
     printf("  layout: %d cases (9 resolutions x UI scale 1.0 / 1.35): side panel left of the centre, rows >= 3, long labels cut with '...'\n",cases);}
    // ---- 10. F6, Select, Classic, own key ----
    for(int fps:{30,60,144}){
        const float dt=1.f/fps;
        {input::Layer L;input::Raw r;r.focused=true;L.scheme=input::Scheme::Modern;
         auto run=[&](double s,bool active,int& tg,int& hd){for(double t=0;t<s-1e-9;t+=dt){auto g=L.globalActive(r,dt,active);tg+=g.toggle;hd+=g.f6Hold;}};
         int tg=0,hd=0;
         // inactive: the press switches on at once; holding that same press never opens the menu
         r.key[input::K_F6]=true;run(1.5,false,tg,hd);CHECK(tg==1&&hd==0);r.key[input::K_F6]=false;run(.2,false,tg,hd);CHECK(tg==1&&hd==0);
         // active: tap = toggle on RELEASE, once
         tg=hd=0;r.key[input::K_F6]=true;run(.2,true,tg,hd);CHECK(tg==0&&hd==0);r.key[input::K_F6]=false;run(.1,true,tg,hd);CHECK(tg==1&&hd==0);
         // active: hold = menu once, the release does nothing
         tg=hd=0;r.key[input::K_F6]=true;run(1.5,true,tg,hd);CHECK(hd==1&&tg==0);r.key[input::K_F6]=false;run(.2,true,tg,hd);CHECK(tg==0&&hd==1);
         // after the activation press is released, the next hold opens the menu
         tg=hd=0;r.key[input::K_F6]=true;run(1.0,false,tg,hd);r.key[input::K_F6]=false;run(.2,false,tg,hd);r.key[input::K_F6]=true;run(.8,true,tg,hd);CHECK(hd==1);r.key[input::K_F6]=false;run(.1,true,tg,hd);
         // focus lost during a tap: nothing fires
         tg=hd=0;r.key[input::K_F6]=true;run(.1,true,tg,hd);r.focused=false;run(.3,true,tg,hd);r.focused=true;r.key[input::K_F6]=false;run(.2,true,tg,hd);CHECK(tg==0);
         // hold duration scales (accessibility): x2
         input::Cal c;c.holdK=2;input::g_cal=c;L.frame(r,dt);tg=hd=0;r.key[input::K_F6]=true;run(.9,true,tg,hd);CHECK(hd==0);run(.5,true,tg,hd);CHECK(hd==1);r.key[input::K_F6]=false;run(.1,true,tg,hd);input::g_cal=input::Cal{};}
        // Modern: Select hold / (option) tap, own key, consumption
        {input::g_cal=input::Cal{};input::Layer L;input::Raw r;r.focused=true;L.scheme=input::Scheme::Modern;L.frame(r,dt);int q=0,tp=0,v=0;
         r.buttons=input::P_BACK;for(double t=0;t<1.0;t+=dt){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;}r.buttons=0;for(int i=0;i<10;i++){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;}CHECK(q==1&&tp==0);   // hold: once, the release is no tap
         q=tp=0;r.buttons=input::P_BACK;for(int i=0;i<int(.15/dt);i++){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;}r.buttons=0;for(int i=0;i<5;i++){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;}CHECK(q==0&&tp==1);   // tap = view
         input::Cal c;c.menuTap=true;input::g_cal=c;q=tp=0;r.buttons=input::P_BACK;for(int i=0;i<int(.15/dt);i++){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;}r.buttons=0;for(int i=0;i<5;i++){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;}CHECK(q==1&&tp==0);   // single press
         input::g_cal=input::Cal{};q=0;r.keyMenu=true;for(int i=0;i<10;i++){auto f=L.frame(r,dt);q+=f.quick;}r.keyMenu=false;for(int i=0;i<3;i++){auto f=L.frame(r,dt);q+=f.quick;}CHECK(q==1);   // own key: once per press
         r.focused=false;r.keyMenu=true;q=0;for(int i=0;i<5;i++){auto f=L.frame(r,dt);q+=f.quick;}CHECK(q==0);}                                                                                            // no focus: nothing
        // Classic: R3 + Select (chord), consumed; without the chord flag the 1.3.2 behaviour is unchanged
        {input::Cal c;c.classicChord=true;input::g_cal=c;input::Layer L;input::Raw r;r.focused=true;L.scheme=input::Scheme::Classic;L.frame(r,dt);
         int q=0,tp=0,hd=0,land=0,vp=0;auto go=[&](double s){for(double t=0;t<s-1e-9;t+=dt){auto f=L.frame(r,dt);q+=f.quick;tp+=f.selTap;land+=f.selHold;vp+=L.r3Tap(false);}};
         r.buttons=input::P_R3;go(.1);r.buttons=input::P_R3|input::P_BACK;go(1.0);r.buttons=input::P_R3;go(.1);r.buttons=0;go(.2);   // R3 first, then Select
         CHECK(q==1&&tp==0&&land==0&&vp==0);
         q=tp=land=vp=0;r.buttons=input::P_BACK;go(.1);r.buttons|=input::P_R3;go(1.0);r.buttons=0;go(.3);CHECK(q==1&&tp==0&&land==0&&vp==0);                       // Select first, then R3
         q=tp=land=vp=0;r.buttons=input::P_BACK;go(.1);r.buttons=0;go(.3);CHECK(q==0&&tp==1);                                                                       // Select alone is still the view
         q=tp=land=vp=0;r.buttons=input::P_BACK;go(1.0);r.buttons=0;go(.2);CHECK(q==0&&land==1);                                                                    // Select hold alone is still Land Here
         input::g_cal=input::Cal{};}
    }
    printf("  F6 (inactive / active tap / hold / focus loss / hold scale), Select hold and tap, own key, Classic R3 + Select at 30 / 60 / 144 fps: consumed, once per press\n");
    // ---- 11. dependencies: no mandatory MXB-UI import, asset or registration ----
    {std::string qh=slurp("qmenu.h"),osd=slurp("osd.h"),drone=slurp("drone.h"),tune=TUNE,core=slurp("core.cpp"),inp=slurp("input_core.h");
     CHECK(qh.find("mxbui")==std::string::npos&&qh.find("htmlui")==std::string::npos&&qh.find("LoadLibrary")==std::string::npos&&qh.find("windows.h")==std::string::npos);
     CHECK(inp.find("mxbui")==std::string::npos&&inp.find("htmlui")==std::string::npos);
     CHECK(osd.find("mxbui")==std::string::npos&&osd.find("htmlui")==std::string::npos&&osd.find("MXBUI")==std::string::npos);   // the OSD and the menu are drawn with the drone's own font
     CHECK(core.find("quickMenuDraw")!=std::string::npos&&core.find("quickMenuDraw")>core.find("osd::draw"));
     // the menu draw call does not depend on a registration: it is in core.cpp's own draw path, guarded by drone::menu.open only
     CHECK(osd.find("if(!drone::menu.open||!drone::enabled)return;")!=std::string::npos);
     // every MXB-UI API 4 call in tune.h sits behind uiApi4() (a version check) - never a bare ui->OpenWindow etc.
     int calls=0,guarded=0;for(const char* fn:{"OpenWindow","GetWindowState","GetInputCapture","GetSettingsKey"}){size_t p=0;std::string k=std::string("ui->")+fn;while((p=tune.find(k,p))!=std::string::npos){if(tune.compare(p-0,0,"")==0){}
            size_t ls=tune.rfind('\n',p);std::string line=tune.substr(ls,p-ls+k.size()+40);calls++;if(line.find("uiApi4()")!=std::string::npos||line.find("uiCanOpen")!=std::string::npos)guarded++;p+=k.size();}}
     CHECK(calls>=4&&calls==guarded);
     // drone.h reaches the host only through tune::ui* wrappers
     CHECK(drone.find("ui->")==std::string::npos&&drone.find("MXBUI_Load")==std::string::npos);
     // F8 / F7 / Tab are never registered as a drone key
     CHECK(drone.find("VK_F8")==std::string::npos&&drone.find("VK_F7")==std::string::npos&&inp.find("VK_F8")==std::string::npos);
     // no simulated keyboard input for the hand-off
     CHECK(drone.substr(drone.find("alpha.6: Quick Menu")).find("keybd_event")==std::string::npos&&drone.substr(drone.find("alpha.6: Quick Menu")).find("SendInput")==std::string::npos);
     printf("  dependencies: qmenu.h / input_core.h / osd.h contain no MXB-UI import; %d API 4 calls, all behind a version check; drone.h uses only tune::ui* wrappers; no F7 / F8, no simulated keys\n",calls);}
    if(argc>1){const std::string d=argv[1];
        {Env e=base();previewSvg(d,"qmenu_main_follow",e,"main",1,1920,1080);}
        {Env e=base();e.chase=2;previewSvg(d,"qmenu_modes",e,"modes",2,1920,1080);}
        {Env e=base();e.chase=2;previewSvg(d,"qmenu_riders",e,"riders",1,1920,1080);}
        {Env e=base();e.acro=true;e.v["fmode"]=1;previewSvg(d,"qmenu_main_acro_manual",e,"main",0,1920,1080);}
        {Env e=base();previewSvg(d,"qmenu_osd",e,"osd",0,1280,720);}
        {Env e=base();previewSvg(d,"qmenu_adv_ctl_1080p",e,"adv_ctl",18,1920,1080);}
        {Env e=base();e.onlineStatus="Joining the room...";previewSvg(d,"qmenu_settings_1080p",e,"adv",0,1920,1080);}
        {Env e=base();e.onlineStatus="Connected: 3 other drones in the room.";e.v["online"]=1;previewSvg(d,"qmenu_online_1080p",e,"online",0,1920,1080);}
        std::ofstream c(d+"/controls_overview.txt");
        auto dump=[&](const char* t,bool m,bool sg,bool pad,bool keys){c<<"== "<<t<<"\n";for(auto& l:controlsLines(m,sg,false,0,pad,keys))c<<l<<"\n";c<<"\n";};
        dump("Modern, pad + keyboard",true,false,true,true);dump("Classic (1.3.2), pad + keyboard",false,false,true,true);dump("Single Stick Broadcasting, pad",true,true,true,false);dump("Modern, keyboard only",true,false,false,true);
        c<<"== Modern in Follow / Watch (state hints)\n";for(int ch:{1,2}){for(auto& l:controlsLines(true,false,false,ch,true,false))c<<(ch==1?"[Watch] ":"[Follow] ")<<l<<"\n";}
        c<<"\n== Modern in manual Acro\n";for(auto& l:controlsLines(true,false,true,0,true,false))c<<l<<"\n";}
    printf("%d checks, %d failed\n",checks,bad);printf(bad?"FAILED\n":"qmenu test ok\n");return bad!=0;
}
