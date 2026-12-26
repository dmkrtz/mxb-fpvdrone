#pragma once
// OSD layout (alpha.5d): where the pieces of the pilot OSD (osd.h) sit, as pure functions with no Windows and no GL, so tools/layout_test.cpp can
// check bounds and overlaps for every supported resolution and text width. osd.h draws with exactly these numbers.
//
//   hint row    the control hints in the lower row of the bottom panel: chosen by priority, scaled, never wider than the row
//   strip       the other flight modes beside the state pill: trailing names are dropped when there is no room
//   rider plate the rider information (position, number, name, ping) in its own plate under the signal plate - outside the hint flow
//   extra plate "Extended" hints: the hints that do not fit the row, wrapped into a column at the right side
//
// All lengths are pixels. u = height / 1080 (the OSD scales with the height). A text width comes from a callable (GDI glyph advances in the
// game, a table in the test), so a localisation or a larger font changes the result but never the guarantee: nothing leaves its rectangle.
#include <vector>
#include <string>
#include <algorithm>
#include <functional>
namespace oslay{
struct R{float x0=0,y0=0,x1=0,y1=0;bool empty()const{return !(x1>x0&&y1>y0);}float w()const{return x1-x0;}float h()const{return y1-y0;}};
inline bool hit(const R& a,const R& b){return !a.empty()&&!b.empty()&&a.x0<b.x1&&b.x0<a.x1&&a.y0<b.y1&&b.y0<a.y1;}
inline bool inside(const R& a,const R& o,float eps=.5f){return a.x0>=o.x0-eps&&a.y0>=o.y0-eps&&a.x1<=o.x1+eps&&a.y1<=o.y1+eps;}

enum HintMode{HINT_MINIMAL=0,HINT_CONTEXTUAL=1,HINT_EXTENDED=2,HINT_OFF=3};
inline int maxGroups(int mode){return mode==HINT_MINIMAL?3:mode==HINT_CONTEXTUAL?6:99;}

// Hint priority (0 = always the first one chosen). Keys as in hud.h; unknown keys are low priority.
inline int prioOfKey(const std::wstring& k){
    if(k==L"LS"||k==L"WASD")return 0;
    if(k==L"L"||k==L"F"||k==L"F6 hold"||k==L", / ."||k==L"Esc"||k==L"Start")return 1;
    if(k==L"Arrows"||k==L"Q / E"||k==L"Backspace"||k==L"Y"||k==L"G")return 2;
    if(k==L"LB/RB"||k==L"LB+RB"||k==L"D-PAD LR"||k==L"A / Y"||k==L"A"||k==L"F6")return 1;
    if(k==L"RS"||k==L"B"||k==L"X"||k==L"Y"||k==L"SEL"||k==L"LT/RT"||k==L"D-PAD UD")return 2;
    if(k==L"SEL hold"||k==L"R3+SEL")return 1;
    if(k==L"SEL+R3")return 2;
    if(k==L"R3"||k==L"RT"||k==L"LT"||k==L"G / R3+Y"||k==L"R3+RB/LB")return 3;
    if(k==L"L3")return 4;
    if(k==L"M"||k==L"SPACE")return 5;
    return 6;
}

struct Item{float w=0;int prio=5;};   // w: natural width (key art + label) at scale 1
struct Plan{std::vector<int> show;float k=1,gap=0,total=0;int hidden=0;};
// Choose the items for one row of width `avail`: in priority order (ties: the original order) while they fit at the smallest scale `minK` with
// `minGap` between them (and room for the "+N" chip when something is left out); then show them in the original order, as large as possible
// (scale up to 1) with the leftover space spread as gaps (at most maxGap). The sum of widths, gaps and the chip never exceeds avail.
inline Plan planRow(const std::vector<Item>& it,float avail,float minGap,float maxGap,float minK,int maxItems,float moreW){
    Plan p;const int n=int(it.size());if(n==0||avail<=0)return p;
    std::vector<int> ord(n);for(int i=0;i<n;i++)ord[i]=i;
    std::stable_sort(ord.begin(),ord.end(),[&](int a,int b){return it[a].prio<it[b].prio;});
    std::vector<int> take;float sum=0;
    for(int idx:ord){
        if(int(take.size())>=maxItems)break;
        const float s2=sum+it[idx].w,cnt=float(take.size()+1);
        const bool more=int(take.size())+1<n;   // (something would still be left out)
        const float need=s2*minK+minGap*(cnt-1)+(more?minGap+moreW:0.f);
        if(need>avail+1e-3f)break;
        take.push_back(idx);sum=s2;}
    if(take.empty())return p;
    std::sort(take.begin(),take.end());
    p.show=take;p.hidden=n-int(take.size());
    const float chip=p.hidden>0?moreW:0.f;const int slots=int(take.size())-1+(p.hidden>0?1:0);   // the "+N" chip is one more element in the row
    p.k=std::clamp((avail-chip-minGap*slots)/std::max(sum,1e-3f),minK,1.f);
    const float used=sum*p.k+chip;
    p.gap=slots>0?std::clamp((avail-used)/slots,minGap,maxGap):0.f;
    p.total=used+p.gap*slots;
    return p;
}
// Greedy wrap into rows of width `avail` (Extended hints): rows of item indices in the original order, at most maxRows (the rest is counted).
struct Rows{std::vector<std::vector<int>> rows;int hidden=0;};
inline Rows wrapRows(const std::vector<Item>& it,float avail,float gap,int maxRows){
    Rows r;float x=0;std::vector<int> cur;
    for(int i=0;i<int(it.size());i++){
        const float w=std::min(it[i].w,avail);
        if(!cur.empty()&&x+gap+w>avail){r.rows.push_back(cur);cur.clear();x=0;}
        if(int(r.rows.size())>=maxRows){r.hidden=int(it.size())-i;return r;}
        x+=(cur.empty()?0.f:gap)+w;cur.push_back(i);}
    if(!cur.empty())r.rows.push_back(cur);
    return r;
}

// alpha.6.1: the control hints in two rows (Full / Full + list). Items by priority while the wrap of the chosen ones (original order, scale minK, gap minGap) still fits two
// rows; when something is left out the last element of the second row is the route to the rest ("Menu > Controls", width moreW). rows hold indices into `it`
// (an index == it.size() is that route); k = the common scale (minK..1) of all rows. Nothing is ever cut: every row fits `avail` at scale k.
struct Plan2{std::vector<std::vector<int>> rows;std::vector<int> show;int hidden=0;bool route=false;float k=1;};
inline Plan2 planTwoRows(const std::vector<Item>& it,float avail,float minGap,float moreW,float minK){
    Plan2 p;const int n=int(it.size());if(n==0||avail<=0)return p;
    std::vector<int> ord(n);for(int i=0;i<n;i++)ord[i]=i;
    std::stable_sort(ord.begin(),ord.end(),[&](int a,int b){return it[a].prio<it[b].prio;});
    auto fits=[&](std::vector<int> take,bool route,std::vector<std::vector<int>>* out){
        std::sort(take.begin(),take.end());std::vector<Item> sub;for(int i:take){Item x=it[i];x.w=std::min(x.w*minK,avail);sub.push_back(x);}
        if(route){Item x;x.w=moreW;sub.push_back(x);}
        Rows r=wrapRows(sub,avail,minGap,2);if(r.hidden>0)return false;
        if(out){out->clear();for(auto& row:r.rows){std::vector<int> o;for(int q:row)o.push_back(q<int(take.size())?take[q]:n);out->push_back(o);}}
        return true;};
    std::vector<int> take;
    for(int idx:ord){std::vector<int> t=take;t.push_back(idx);const bool more=int(t.size())<n;if(!fits(t,more,nullptr))break;take=t;}
    if(take.empty())return p;
    p.route=int(take.size())<n;fits(take,p.route,&p.rows);
    std::sort(take.begin(),take.end());p.show=take;p.hidden=n-int(take.size());
    float k=1;
    for(auto& row:p.rows){float sum=0;int cnt=int(row.size());for(int q:row)sum+=q<n?it[q].w:moreW;
        k=std::min(k,std::clamp((avail-minGap*std::max(0,cnt-1))/std::max(sum,1e-3f),minK,1.f));}
    p.k=k;return p;
}

// A text that must fit `maxW`: the characters that fit, then "..." (the three dots count). Returns the number of characters kept; keep == n means untouched.
inline size_t elideCount(const std::wstring& t,float maxW,const std::function<float(const std::wstring&)>& width,bool& cut){
    cut=false;if(width(t)<=maxW)return t.size();
    cut=true;size_t n=t.size();const float dots=width(L"...");
    while(n>0&&width(t.substr(0,n))+dots>maxW)n--;
    return n;
}

// ---- the frame: every rectangle that has to stay clear of the others ----
struct Env{
    float W=1920,H=1080;
    bool acro=false;                 // acro / angle flight (centre status and tip texts)
    float tagW=0,tagShortW=0;        // "CAMERA  TARGET LOCK" tag (px) and its short form "TARGET LOCK", 0 = none
    float subW=0;                    // "/  DRONE MODE" label width (px) - the plate is dropped when the compass would not fit beside it
    float riderW=0;                  // the rider text (px), 0 = none
    float msgW=0;                    // widest centre message (px): PAN LIMIT / NO RIDER, acro status and tip; 0 = none
    bool tipOn=false;                // acro mode tip showing (cy + 170)
    float pillW=0,stripW=0;          // state pill and the other modes beside it (natural widths, px)
    int hintMode=HINT_CONTEXTUAL;
    int hintRows=1;                  // alpha.6.1: 2 = the panel is 40 px (x u) taller: two rows of control hints
    int extraRows=0;float extraW=0;  // Extended: rows and the widest row of the extra plate (px)
};
struct Frame{
    R tl,tag,compass,signal,rider,pill,strip,panel,notch,hints,extra,msgTL,msgAcro,tip;
    bool subOn=false;                // the "/ DRONE MODE" part of the top-left plate is drawn
    float compassHalf=0,stripAvail=0,riderAvail=0,extraX0=0,tagAvail=0;
    bool tagShort=false;             // the tag does not fit beside the compass: its short form is drawn
};
// Rectangles of every element for the given widths. osd.h and tools/layout_test.cpp both call this.
inline Frame frame(const Env& e){
    Frame f;const float W=e.W,H=e.H,u=H/1080.f,cx=W/2,cy=H/2;
    const float X=e.hintRows>1?40*u:0.f;   // (two hint rows: the telemetry part moves up, the hint zone grows)
    const float P0=H-164*u-X,P1=H-12*u,Dy=H-70*u-X,NT=P0-26*u,L0=14*u,R0=W-14*u;
    // top left plate (FPV icon + optional "/ DRONE MODE"), compass tape, signal plate
    const float eFull=286*u+e.subW+64*u,eShort=296*u;
    const float sigX0=W-262*u,compassWant=285*u;
    f.subOn=(cx-eFull-16*u)>=256*u;   // the "/ DRONE MODE" part only when the tape keeps (nearly) its width beside it
    float half=std::min(compassWant,std::min(cx-(f.subOn?eFull:eShort)-16*u,sigX0-cx-16*u));
    f.compassHalf=std::max(half,60*u);
    f.tl={46*u,26*u,f.subOn?eFull:eShort,84*u};
    f.compass={cx-f.compassHalf,26*u,cx+f.compassHalf,108*u};
    f.signal={sigX0,26*u,W-62*u,84*u};
    f.tagAvail=std::max(0.f,f.compass.x0-12*u-62*u);
    if(e.tagW>0){float w=e.tagW;if(w>f.tagAvail&&e.tagShortW>0){w=e.tagShortW;f.tagShort=true;}w=std::min(w,f.tagAvail);if(w>40*u)f.tag={62*u,88*u,62*u+w,114*u};}
    // rider plate: right aligned under the signal plate, between the compass tape and the screen margin
    f.riderAvail=std::min(380*u,W-62*u-(cx+f.compassHalf)-12*u);
    if(e.riderW>0&&f.riderAvail>=120*u){const float w=std::min(e.riderW+24*u,f.riderAvail);f.rider={W-62*u-w,92*u,W-62*u,114*u};}
    // bottom panel (with the raised centre) and the row of the hints
    f.panel={L0,P0,R0,P1};f.notch={cx-137*u,NT,cx+137*u,P0};
    f.hints={L0+30*u,Dy,R0-30*u,P1};
    // state pill above the panel and the strip of other modes; they stop short of the raised centre
    {const float h=46*u,px=58*u,py=P0-h-16*u;f.pill={px,py,px+e.pillW,py+h};
     const float ox=px+e.pillW+20*u;f.stripAvail=std::max(0.f,(cx-147*u)-ox-6*u);
     const float sw=std::min(e.stripW,f.stripAvail);if(sw>0)f.strip={ox,py,ox+sw,py+h};}
    // centre messages: Target Lock notes below the compass, acro status and tip below the crosshair
    if(e.msgW>0){const float w=e.msgW;
        if(!e.acro)f.msgTL={cx-w/2,116*u,cx+w/2,142*u};
        else{f.msgAcro={cx-w/2,cy+126*u,cx+w/2,cy+160*u};if(e.tipOn)f.tip={cx-w/2,cy+168*u,cx+w/2,cy+202*u};}}
    // extended hints: a column right of the centre messages, above the panel; never taller than the free space below the rider plate
    {const float half2=e.msgW>0?e.msgW/2+16*u:0;
     f.extraX0=std::max(cx+147*u,std::max(cx+half2,R0-560*u));
     if(e.hintMode==HINT_EXTENDED&&e.extraRows>0&&e.extraW>0){
        const float w=std::min(e.extraW+28*u,R0-f.extraX0),h=e.extraRows*34*u+16*u;
        f.extra={R0-w,std::max(NT-8*u-h,150*u),R0,NT-8*u};}}
    return f;
}
// A preview box (bw x bh) attached to the settings window `win`: at its left edge, top aligned; at the right edge when the left has no room. When neither
// side fits, the wider side with a smaller box (not below 35 %). Always inside the picture. MXB-UI draws above the OSD, so it must not lie under the window.
inline R besideWindow(const R& win,float W,float H,float bw,float bh,float gap,float margin){
    const float left=win.x0-gap-margin,right=W-margin-win.x1-gap;
    const bool useLeft=left>=bw||left>=right;
    const float k=std::clamp((useLeft?left:right)/bw,.35f,1.f),w=bw*k,h=bh*k;
    const float x=std::clamp(useLeft?win.x0-gap-w:win.x1+gap,margin,std::max(margin,W-margin-w));
    const float y=std::clamp(win.y0,margin,std::max(margin,H-margin-h));
    return {x,y,x+w,y+h};
}
// Everything that must not overlap, as (name pairs): used by the test. Returns the pairs that DO overlap.
struct Clash{const char* a;const char* b;};
inline std::vector<Clash> clashes(const Frame& f,const Env& e){
    std::vector<Clash> c;
    struct N{const char* n;const R* r;};
    const N all[]={{"top-left plate",&f.tl},{"camera tag",&f.tag},{"compass",&f.compass},{"signal",&f.signal},{"rider plate",&f.rider},{"state pill",&f.pill},
        {"mode strip",&f.strip},{"panel notch",&f.notch},{"target note",&f.msgTL},{"acro status",&f.msgAcro},{"mode tip",&f.tip},{"extra hints",&f.extra}};
    for(size_t i=0;i<sizeof all/sizeof*all;i++)for(size_t j=i+1;j<sizeof all/sizeof*all;j++){
        // pill + strip belong together; the notch is part of the panel (the pill row sits above the panel by design) - the strip must still clear it
        if(hit(*all[i].r,*all[j].r))c.push_back({all[i].n,all[j].n});}
    // the tag (62, 88-114) sits under the top-left plate (ends at 84) by construction; the tag and the TL note share no column
    (void)e;return c;
}
}
