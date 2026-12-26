// Offline check of the OSD layout (osd_layout.h), alpha.5d. No game, no Windows:   sh tools/layout_test.sh [folder for layout_report.txt]
//
// PRODUCTION CODE: oslay::planRow / wrapRows / frame / clashes - the very functions osd.h draws with.
// MODEL: the glyph widths. The game measures with GDI (Segoe UI); here a table of typical Segoe UI Bold advances (em fractions) times 1.08
// stands in, and a second pass multiplies every text width by 1.35 (long translations). The test therefore proves the guarantee ("nothing
// leaves its rectangle, nothing overlaps") for any width up to that, not the exact look.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include "../osd_layout.h"
static int bad=0,checks=0;
#define CHECK(c) do{checks++;if(!(c)){bad++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
using namespace oslay;
static float emOf(wchar_t c){
    if(c==L' ')return .27f;
    if(wcschr(L"il.,:;'!|j",c))return .29f;
    if(wcschr(L"ftr()/-+[]",c))return .38f;
    if(c==L'm'||c==L'w')return .88f;if(c==L'M'||c==L'W')return 1.f;
    if(c==L'\u00b0')return .4f;if(c==L'%')return .9f;
    if(c>=L'0'&&c<=L'9')return .6f;
    if(c>=L'A'&&c<=L'Z')return .68f;
    return .6f;
}
static float widthOf(const std::wstring& s,float px,float scale,float track=0){float w=0;for(wchar_t c:s)w+=(emOf(c)*1.08f*px*scale+track);return w;}
struct Hint{std::wstring key,label;};
// hint lists as hud.h builds them (labels copied; the rider name is not in the list any more - it has its own plate)
static std::vector<Hint> modernManual(){return {{L"LS",L"Move"},{L"RS",L"Look"},{L"LT/RT",L"Down / Up"},{L"L3",L"Boost"},{L"LB/RB",L"Zoom out / in (PgDn / PgUp)"},{L"D-PAD LR",L"Pick rider"},
    {L"A / Y",L"Follow / Watch"},{L"B",L"Release target"},{L"X",L"Camera: Target Lock (RS: framing, R3 recenter)"},{L"R3",L"Recenter camera"},{L"SEL",L"View: Action cam"},{L"M",L"Sound 35 %"},{L"SEL+...",L"A land, X line, B reset, Y viewpoint, LR flight mode, RB gimbal"},{L"F6",L"Exit"}};}
static std::vector<Hint> modernAcro(){return {{L"LS",L"Pitch / Roll"},{L"RS",L"Yaw"},{L"RT",L"Up"},{L"LT",L"Down"},{L"LB+RB",L"Emergency hover"},{L"L3",L"Boost"},{L"D-PAD UD",L"Camera tilt"},
    {L"LB/RB",L"Zoom out / in (PgDn / PgUp)"},{L"D-PAD LR",L"Pick rider"},{L"A / Y",L"Follow / Watch"},{L"B",L"Release target"},{L"X",L"Camera: Fixed"},{L"R3",L"Recenter camera"},{L"SEL",L"View: Action cam"},{L"M",L"Sound 35 %"},{L"F6",L"Exit"}};}
static std::vector<Hint> classicFollow(){return {{L"D-PAD LR",L"Switch rider"},{L"A",L"Release"},{L"Y",L"Watch"},{L"X",L"Centerline ON"},{L"B",L"Reset"},{L"LS",L"Side/Dist"},{L"LT",L"Lower"},{L"RT",L"Higher"},{L"R3",L"Viewpoint"},
    {L"G / R3+Y",L"Camera: Target Lock (RS moves framing)"},{L"R3+RB/LB",L"Zoom in / out (PgUp / PgDn)"},{L"SEL",L"View: Action cam"},{L"M",L"Sound OFF"},{L"F6",L"Exit"}};}
struct Res{int w,h;const char* name;};
static const Res RES[]={{1280,720,"1280x720"},{1920,1080,"1920x1080"},{2560,1440,"2560x1440"},{3440,1440,"3440x1440 (21:9)"},{3840,2160,"3840x2160"},{1440,1080,"1440x1080 (4:3)"},{1728,1080,"1728x1080 (16:10)"},{1024,768,"1024x768 (4:3)"},{1600,1200,"1600x1200 (4:3)"}};
static FILE* rep;
static void check(const Res& r,float tx,bool acro,int mode,const std::vector<Hint>& hl,const char* what){
    const float W=float(r.w),H=float(r.h),u=H/1080.f,cx=W/2;
    const float ks=16*u,ls=19*u,gs=34*u;
    // the hint items: glyph art (two for "LT/RT") or a key cap, plus the label, at scale 1
    std::vector<Item> items;
    for(auto& h:hl){const bool two=h.key==L"LT/RT"||h.key==L"LB/RB"||h.key==L"LB+RB"||h.key==L"R3+RB/LB";const bool art=h.key!=L"SEL+..."&&h.key!=L"G / R3+Y"&&h.key!=L"A / Y"&&h.key!=L"F6"&&h.key!=L"M";
        const float kw=art?(two?2*gs-6*u:gs):widthOf(h.key,ks,tx)+14*u;items.push_back({kw+8*u+widthOf(h.label,ls,tx),prioOfKey(h.key)});}
    Env e;e.W=W;e.H=H;e.acro=acro;e.hintMode=mode;
    e.tagW=widthOf(L"CAMERA  TARGET LOCK",20*u,tx,3*u);e.tagShortW=widthOf(L"TARGET LOCK",20*u,tx,3*u);e.subW=widthOf(L"/  DRONE MODE",22*u,tx,5*u);
    e.riderW=widthOf(L"P12/24  #137 A Very Long Rider Name Indeed 245 ms",20*u,tx);
    e.msgW=std::max(widthOf(L"TARGET LOCK  -  NO RIDER SELECTED  (D-PAD: PICK, OR AIM)",22*u,tx,3*u),acro?widthOf(L"ACRO: stick = rotation speed, let go = it keeps its angle. L1+R1 = hover",24*u,tx):0.f);
    e.tipOn=acro;e.pillW=widthOf(L"HORIZON",28*u,tx)+46*u*1.3f;
    e.stripW=0;for(const wchar_t* m:{L"ACRO",L"ANGLE",L"HORIZON",L"TRAINER",L"CUSTOM"})e.stripW+=widthOf(m,17*u,tx)+30*u;
    // the hint row
    const float avail=(W-14*u)-(14*u)-60*u,minGap=22*u,minK=.85f;
    Plan pl=planRow(items,avail,minGap,64*u,minK,maxGroups(mode),widthOf(L"+99",ls,tx)+14*u);
    if(mode==HINT_OFF)pl=Plan{};
    // the plan itself
    float sum=0;for(int i:pl.show)sum+=items[i].w;
    CHECK(pl.total<=avail+.5f);CHECK(pl.k>=minK-1e-4f&&pl.k<=1.f+1e-4f);
    CHECK(pl.show.size()<=size_t(maxGroups(mode)));
    CHECK(std::is_sorted(pl.show.begin(),pl.show.end()));
    if(mode!=HINT_OFF)CHECK(!pl.show.empty());
    if(!pl.show.empty()){float chip=pl.hidden>0?widthOf(L"+99",ls,tx)+14*u:0;const int slots=int(pl.show.size())-1+(pl.hidden>0?1:0);CHECK(sum*pl.k+pl.gap*slots+chip<=avail+.5f);CHECK(pl.gap>=minGap-.01f||slots==0);}
    // priority: every hidden item comes after every shown one in the priority order
    {int worst=-1;for(int i:pl.show)worst=std::max(worst,items[i].prio);
     bool order=true;for(int i=0;i<int(items.size());i++)if(std::find(pl.show.begin(),pl.show.end(),i)==pl.show.end()&&items[i].prio<worst)order=false;
     // (a hidden item may only have a lower priority than the worst shown one when it came later in the list at the same rank - never a LOWER number)
     CHECK(order||pl.show.empty());}
    // the minimum readable size: label text at least 10.5 px
    if(!pl.show.empty())CHECK(ls*pl.k>=10.5f);
    // the frame
    Rows rw;
    Env e2=e;
    if(mode==HINT_EXTENDED){
        std::vector<Item> rest;for(int i=0;i<int(items.size());i++)if(std::find(pl.show.begin(),pl.show.end(),i)==pl.show.end())rest.push_back(items[i]);
        Frame f0=frame(e);const float availX=(W-14*u)-f0.extraX0-28*u;
        rw=wrapRows(rest,availX,18*u,12);
        float widest=0;for(auto& row:rw.rows){float w=0;for(size_t k=0;k<row.size();k++)w+=std::min(rest[row[k]].w,availX)+(k?18*u:0);widest=std::max(widest,w);}
        e2.extraRows=int(rw.rows.size())+(rw.hidden?1:0);e2.extraW=widest;
        for(auto& row:rw.rows){float w=0;for(size_t k=0;k<row.size();k++)w+=std::min(rest[row[k]].w,availX)+(k?18*u:0);CHECK(w<=availX+.5f);}
    }
    // alpha.6.1: Full / Full + list = two rows
    if(mode==HINT_CONTEXTUAL||mode==HINT_EXTENDED){
        const float moreW=widthOf(L"Menu > Controls",ls,tx)+20*u;
        Plan2 p2=planTwoRows(items,avail,minGap,moreW,minK);
        CHECK(!p2.show.empty()&&p2.rows.size()>=1&&p2.rows.size()<=2);
        CHECK(p2.k>=minK-1e-4f&&p2.k<=1.f+1e-4f);
        int cnt=0;for(auto& row:p2.rows){float sum=0;for(int q:row){sum+=q<int(items.size())?items[q].w:moreW;if(q<int(items.size()))cnt++;}
            CHECK(sum*p2.k+minGap*std::max(0,int(row.size())-1)<=avail+.5f);}   // no row is wider than the room: nothing is cut off
        CHECK(cnt==int(p2.show.size()));CHECK(p2.hidden==int(items.size())-cnt);CHECK(p2.route==(p2.hidden>0));
        CHECK(ls*p2.k>=10.5f);
        {int worst=-1;for(int i:p2.show)worst=std::max(worst,items[i].prio);bool order=true;for(int i=0;i<int(items.size());i++)if(std::find(p2.show.begin(),p2.show.end(),i)==p2.show.end()&&items[i].prio<worst)order=false;CHECK(order);}   // the essentials (priority) are never the ones left out
        e2.hintRows=2;
    }
    Frame f=frame(e2);
    auto cl=clashes(f,e2);
    for(auto& c:cl)printf("  clash %s x %s  (%s, %s, tx %.2f, mode %d)\n",c.a,c.b,r.name,what,tx,mode);
    CHECK(cl.empty());
    const R screen{0,0,W,H};
    const R* all[]={&f.tl,&f.tag,&f.compass,&f.signal,&f.rider,&f.pill,&f.strip,&f.panel,&f.notch,&f.hints,&f.extra,&f.msgTL,&f.msgAcro,&f.tip};
    for(auto p:all)if(!p->empty())CHECK(inside(*p,screen));
    if(!f.hints.empty())CHECK(inside(f.hints,f.panel));
    // the strip: its plan must keep the strip inside what is available
    {std::vector<Item> st;for(const wchar_t* m:{L"ACRO",L"ANGLE",L"HORIZON",L"TRAINER",L"CUSTOM"})st.push_back({widthOf(m,17*u,tx)+30*u,1});
     Plan sp=planRow(st,f.stripAvail,6*u,6*u,1.f,99,widthOf(L"...",17*u,tx)+14*u);
     CHECK(sp.total<=f.stripAvail+.5f);}
    if(!f.tag.empty())CHECK(f.tag.x1<=f.compass.x0-12*u+.5f);
    // compass and the top-left plate never fight for the same pixels; the sub plate drops out at narrow aspect ratios
    CHECK(f.compass.x0>=f.tl.x1+15*u-.5f);
    // the rider plate: never wider than the room, inside the screen
    CHECK(f.riderAvail>=0);
    if(rep&&mode==HINT_CONTEXTUAL&&tx==1.f)fprintf(rep,"%-18s %-12s hints %2zu of %2zu  scale %.2f  sub-plate %-3s compass +-%4.0f px  rider room %4.0f px\n",r.name,what,pl.show.size(),items.size(),pl.k,f.subOn?"yes":"no",f.compassHalf,f.riderAvail);
}
int main(int argc,char** argv){
    if(argc>1){std::string p=std::string(argv[1])+"/layout_report.txt";rep=fopen(p.c_str(),"w");if(rep)fprintf(rep,"OSD layout check (osd_layout.h, test model of the glyph widths). Contextual hints, normal text.\n");}
    // elide
    {auto wf=[](const std::wstring& t){return float(t.size())*10.f;bool x=false;(void)x;return float(t.size())*10.f;};
     bool cut=false;auto n=elideCount(L"abcdefghij",1000,wf,cut);CHECK(n==10&&!cut);
     n=elideCount(L"abcdefghij",70,wf,cut);CHECK(cut&&n==4&&(n*10.f+30.f)<=70.f);   // 4 chars + 3 dots = 70
     n=elideCount(L"abcdefghij",20,wf,cut);CHECK(cut&&n==0);}
    // the preview beside the settings window: inside the picture, never under the window while a side has room for 35 % of it
    for(auto& r:RES){const float W=float(r.w),H=float(r.h),u=H/1080.f;
        for(float ww:{300.f,564.f,900.f})for(float fx=0;fx<=1.f;fx+=.05f)for(float fy:{0.f,.12f,.6f}){
            const float x=(W-ww*u)*fx,y=H*fy;const R win{x,y,x+ww*u,std::min(H,y+790*u)},b=besideWindow(win,W,H,560*u,440*u,10*u,12*u);
            CHECK(inside(b,R{0,0,W,H}));
            if(std::max(win.x0,W-win.x1)>=.35f*560*u+22*u)CHECK(!hit(b,win));}}
    // plan basics
    {std::vector<Item> it={{200,0},{200,1},{200,2},{200,3},{200,4}};
     Plan p=planRow(it,500,20,64,.85f,99,40);   // room for two items at k 1 (+ chip), 3 at k .85: 3*170+2*20 = 550 > 500
     CHECK(p.show.size()==2&&p.show[0]==0&&p.show[1]==1&&p.hidden==3&&p.total<=500.f);
     Plan q=planRow(it,1100,20,64,.85f,99,40);CHECK(q.show.size()==5&&q.hidden==0&&q.k<=1.f);
     Plan z=planRow(it,100,20,64,.85f,99,40);CHECK(z.show.empty());
     Plan m=planRow(it,5000,20,64,.85f,3,40);CHECK(m.show.size()==3&&m.hidden==2);
     std::vector<Item> eq={{100,2},{100,2},{100,1},{100,2}};Plan t=planRow(eq,330,10,40,.85f,99,30);CHECK(t.show.size()==3&&t.show[0]==0&&t.show[1]==1&&t.show[2]==2&&t.hidden==1);   // (the prio-1 item first, then the ties in list order; the fourth no longer fits)
     auto w=wrapRows(std::vector<Item>(10,Item{100,0}),350,10,3);CHECK(w.rows.size()==3&&w.rows[0].size()==3&&w.hidden==1);}
    for(auto& r:RES){
        for(float tx:{1.f,1.35f})for(int mode=0;mode<4;mode++){
            check(r,tx,false,mode,modernManual(),"modern free");
            check(r,tx,true,mode,modernAcro(),"modern acro");
            check(r,tx,false,mode,classicFollow(),"classic follow");}}
    printf("%d checks, %d failed\n",checks,bad);if(rep)fclose(rep);
    if(bad){printf("layout test FAILED\n");return 1;}printf("layout test ok\n");return 0;
}
