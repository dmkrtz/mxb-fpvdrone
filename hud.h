#pragma once
#include "i18n.h"
#include <string>
#include <vector>
// Bottom HUD: mode pill plus up to two rows of [glyph] label, rasterized with GDI
// into one texture (only when the content changes) and drawn fixed-function.
namespace hud {
using i18n::tw;
static bool hidden;
static std::wstring whoText;static COLORREF whoCol;   // followed / watched rider (P x/n #nr name ping), for the OSD   // Space toggles the whole overlay
static GLuint tex;static std::wstring shown;
static const int TW=2400,TH=200;
struct Hint{const wchar_t* key;std::wstring label;COLORREF col=0;};   // col 0 = default text colour
// Ping of a player from the game's own client table (read only): 50 entries of
// 0x2E0 bytes at exe+0x599044 - state, client id, ping (ms), name at +0x14.
static int pingScan(const char* want){   // no C++ objects here: SEH guard around the raw reads
    const char* base=(const char*)GetModuleHandleW(nullptr)+0x599044;
    __try{
        for(int i=0;i<50;i++){const char* e=base+i*0x2E0;
            if(*(const int*)e<1)continue;
            char nm[33]={};memcpy(nm,e+0x14,32);
            int n=(int)strlen(nm);while(n>0&&nm[n-1]==' ')nm[--n]=0;
            const char* s=nm;while(*s==' ')s++;
            if(!strcmp(s,want))return *(const int*)(e+8);}
    }__except(1){}
    return -1;
}
static int pingOf(int raceId){
    char n[128];if(!H->riderName(raceId,n,sizeof n))return -1;
    int L=(int)strlen(n);while(L>0&&n[L-1]==' ')n[--L]=0;
    const char* s=n;while(*s==' ')s++;
    return *s?pingScan(s):-1;
}
static COLORREF pingColor(int ms){
    float t=std::clamp((ms-60)/190.f,0.f,1.f);   // 60 ms green -> 155 yellow -> 250 red
    int r=int(t<.5f?90+330*t:255),g=int(t<.5f?225:225-340*(t-.5f));
    return RGB(std::min(r,255),std::max(g,55),70);
}
static std::wstring rider(int id){
    std::wstring w=L"#"+std::to_wstring(id);
    char n[128];
    if(H->riderName(id,n,sizeof n)){wchar_t b[128];MultiByteToWideChar(CP_UTF8,0,n,-1,b,128);w+=L" ";w+=b;}
    return w;
}
static std::wstring viewText(int v){return tw(drone::viewName(v));}
static Hint soundHint(){
    if(!tune::soundOn)return {L"M",tw(L"Sound OFF"),RGB(150,154,160)};
    return {L"M",tw(L"Sound {0} %",{std::to_wstring(int(tune::soundVol*100+.5f))})};
}
static std::wstring viewHint(bool hold){   // "View: Top down" (+ " / hold: land" in the acro modes)
    return hold?tw(L"View: {0} / hold: land",{viewText(drone::nextViewId(drone::view))}):tw(L"View: {0}",{viewText(drone::nextViewId(drone::view))});}
static Hint cinemaHint(){   // Camera control (alpha.4): the live one for this flight state
    const int c=std::clamp(int(tune::g(chase::mode?"cc_auto":"cc_manual")+.5f),0,2);
    const wchar_t* t=c==0?TWK(L"Camera: Fixed"):c==1?(chase::mode?TWK(L"Camera: Free Look (RS X pans)"):TWK(L"Camera: Free Look (R3 + RS X pans)"))
        :(chase::mode?TWK(L"Camera: Target Lock (RS moves framing)"):TWK(L"Camera: Target Lock (D-pad: rider, R3 + RS: framing)"));
    return {L"G / R3+Y",tw(t)};}
static Hint zoomHint(){return {L"R3+RB/LB",tw(L"Zoom in / out (PgUp / PgDn)")};}
static std::wstring followHint(){return chase::aimId<0?tw(L"Follow (aim at a rider)"):tw(L"Follow {0}",{rider(chase::aimId)});}
static std::vector<Hint> hintsClassic(){
    if(chase::mode==0&&acro::active){
        std::vector<Hint> v;
        if(tune::layout==0){v.push_back({L"LS",tw((tune::fmode==2||tune::fmode==3)?L"Tilt":L"Pitch / Roll")});v.push_back({L"RS",tw(L"Yaw")});v.push_back({L"RT",tw(L"Up")});v.push_back({L"LT",tw(L"Down")});}
        else{if(tune::thrIn==0){v.push_back({L"RT",tw(L"Throttle")});v.push_back({L"LS",tw(L"Yaw")});}else v.push_back({L"LS",tw(L"Throttle / Yaw")});
            v.push_back({L"RS",tw((tune::fmode==2||tune::fmode==3)?L"Tilt":L"Pitch / Roll")});}
        v.push_back({L"LB/RB",tw(L"Flight mode -/+")});v.push_back({L"LB+RB",tw(acro::leveling?L"Hovering":L"Hover (both)")});v.push_back({L"D-PAD UD",tw(L"Camera tilt")});v.push_back(zoomHint());
        v.push_back({L"A",followHint()});v.push_back({L"Y",tw(L"Watch")});
        v.push_back({L"SEL",viewHint(true)});v.push_back(soundHint());v.push_back({L"SPACE",tw(L"OSD")});v.push_back({L"F6",tw(L"Exit")});
        return v;}
    if(chase::mode==0)return {{L"D-PAD LR",tw(L"Pick rider")},{L"A",followHint()},{L"Y",tw(L"Watch")},{L"LS",tw(L"Move")},{L"RS",tw(L"Look")},
                              {L"LT",tw(L"Down")},{L"RT",tw(L"Up")},{L"L3",tw(L"Boost")},{L"LB/RB",tw(L"Flight mode -/+")},{L"R3",tw(L"Viewpoint")},cinemaHint(),zoomHint(),{L"SEL",viewHint(true)},soundHint(),{L"F6",tw(L"Exit")}};
    std::wstring who;   // [P x/n  ]#nr name  ping
    {int pos=0,n=0;auto& F=chase::frame;const race::Rider* me=nullptr;
     for(int i=0;i<F.count;i++)if(F.riders[i].id==chase::id)me=&F.riders[i];
     if(me)for(int i=0;i<F.count;i++){auto& r=F.riders[i];if(!chase::valid(r))continue;n++;if(chase::raceDist(r)>chase::raceDist(*me))pos++;}
     if(me&&n>1)who+=L"P"+std::to_wstring(pos+1)+L"/"+std::to_wstring(n)+L"  ";}
    who+=rider(chase::id);
    if(chase::mode==2&&chase::debug){wchar_t b[96];swprintf(b,96,L"   Curv %+.0f\u00b0 | Orbit %+.0f/%+.0f\u00b0 | %.1f m | Air %d%s",chase::antTurn14*57.3f,chase::orbitA*57.3f,chase::dbgWant*57.3f,chase::dbgDist,chase::dbgAir>1.f?1:0,chase::dbgOk?L"":L" | NO LINE");who+=b;}if(chase::mode==2&&chase::debug&&chase::blocked)who+=L" | WALL";
    COLORREF wc=0;{int ms=pingOf(chase::id);if(ms>0){who+=L"  "+std::to_wstring(ms)+L" ms";wc=pingColor(ms);}}
    if(tune::osdOn){whoText=who;whoCol=wc;who=tw(L"Switch rider");wc=0;}   // the OSD shows the rider beside the state
    else who=tw(chase::mode==1?L"Watching {0}":L"Following {0}",{who});
    if(chase::mode==1)return {{L"D-PAD LR",who,wc},{L"A",tw(L"Release")},{L"Y",tw(L"Follow")},{L"LS",tw(L"Move")},{L"LT",tw(L"Down")},{L"RT",tw(L"Up")},{L"R3",tw(L"Viewpoint")},cinemaHint(),zoomHint(),{L"SEL",viewHint(false)},soundHint(),{L"F6",tw(L"Exit")}};
    return {{L"D-PAD LR",who,wc},{L"A",tw(L"Release")},{L"Y",tw(L"Watch")},{L"X",tw(chase::useLine?L"Centerline ON":L"Centerline OFF")},{L"B",tw(L"Reset")},
            {L"LS",tw(L"Side/Dist")},{L"LT",tw(L"Lower")},{L"RT",tw(L"Higher")},{L"R3",tw(L"Viewpoint")},cinemaHint(),zoomHint(),{L"SEL",viewHint(false)},soundHint(),{L"F6",tw(L"Exit")}};
}
static Hint cinemaHintModern(){   // Modern: X cycles Fixed / Free Look / Target Lock; the live one for this flight state
    const int c=std::clamp(int(tune::g(chase::mode?"cc_auto":"cc_manual")+.5f),0,2);
    return {L"X",tw(c==0?L"Camera: Fixed":c==1?L"Camera: Free Look (RS X pans)":L"Camera: Target Lock (RS: framing, R3 recenter)")};}
static std::vector<Hint> hintsModern(){
    std::vector<Hint> v;
    const bool man=chase::mode==0;
    if(man&&acro::active){
        if(tune::layout==0){v.push_back({L"LS",tw((tune::fmode==2||tune::fmode==3)?L"Tilt":L"Pitch / Roll")});v.push_back({L"RS",tw(L"Yaw")});v.push_back({L"RT",tw(L"Up")});v.push_back({L"LT",tw(L"Down")});}
        else{if(tune::thrIn==0){v.push_back({L"RT",tw(L"Throttle")});v.push_back({L"LS",tw(L"Yaw")});}else v.push_back({L"LS",tw(L"Throttle / Yaw")});
            v.push_back({L"RS",tw((tune::fmode==2||tune::fmode==3)?L"Tilt":L"Pitch / Roll")});}
        v.push_back({L"LB+RB",tw(acro::leveling?L"Hovering":L"Emergency hover")});v.push_back({L"L3",tw(L"Boost")});v.push_back({L"D-PAD UD",tw(L"Camera tilt")});
    }else{
        v.push_back({L"LS",tw(L"Move")});v.push_back({L"RS",tw(L"Look")});v.push_back({L"LT",tw(L"Down")});v.push_back({L"RT",tw(L"Up")});v.push_back({L"L3",tw(L"Boost")});}
    v.push_back({L"LB/RB",tw(L"Zoom out / in (PgDn / PgUp)")});
    v.push_back({L"D-PAD LR",(man&&drone::tlId>=0)?tw(L"Rider: {0}",{rider(drone::tlId)}):chase::mode?tw(L"Rider: {0}",{rider(chase::id)}):tw(L"Pick rider")});
    if(man)v.push_back({L"A / Y",tw(L"Follow / Watch")});
    else if(chase::mode==2)v.push_back({L"A / Y",tw(L"Release / Watch")});
    else v.push_back({L"A / Y",tw(L"Follow / Release")});
    v.push_back({L"B",tw(man?L"Release target":L"Release")});
    v.push_back(cinemaHintModern());v.push_back({L"R3",tw(L"Recenter camera")});
    v.push_back({L"SEL",viewHint(false)});
    v.push_back(soundHint());v.push_back({L"SEL+...",tw(L"A land, X line, B reset, Y viewpoint, LR flight mode, RB gimbal")});v.push_back({L"F6",tw(L"Exit")});
    return v;
}
static std::vector<Hint> hints(){return tune::g("ctrl_scheme")>.5f?hintsClassic():hintsModern();}
static COLORREF glyphColor(const wchar_t* k){
    if(!wcscmp(k,L"A"))return RGB(92,180,40);
    if(!wcscmp(k,L"B"))return RGB(214,48,40);
    if(!wcscmp(k,L"X"))return RGB(40,110,220);
    if(!wcscmp(k,L"Y"))return RGB(236,176,0);
    return RGB(70,76,86);
}
static void build(const std::wstring& title,const std::vector<Hint>& list,const std::wstring& id){
    HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
    BITMAPINFO info={};auto& h=info.bmiHeader;
    h.biSize=sizeof h;h.biWidth=TW;h.biHeight=-TH;h.biPlanes=1;h.biBitCount=32;
    void* bits=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    auto font=CreateFontW(-30,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    auto small=CreateFontW(-22,0,0,0,800,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    if(bmp&&font&&small){
        auto oldBmp=SelectObject(dc,bmp),oldFont=SelectObject(dc,font);
        memset(bits,0,size_t(TW)*TH*4);
        SetBkMode(dc,TRANSPARENT);
        const COLORREF bg=RGB(16,20,26);const int top=64;   // pill row above the band
        auto bgBrush=CreateSolidBrush(bg);
        // Title pill.
        SIZE ts{};GetTextExtentPoint32W(dc,title.c_str(),int(title.size()),&ts);
        int pw=int(ts.cx)+70,px=(TW-pw)/2;
        {auto ob=SelectObject(dc,bgBrush);auto op=SelectObject(dc,GetStockObject(NULL_PEN));
         RoundRect(dc,px,4,px+pw,top-8,22,22);SelectObject(dc,ob);SelectObject(dc,op);}
        {auto dot=CreateSolidBrush(RGB(60,240,180));auto ob=SelectObject(dc,dot);auto op=SelectObject(dc,GetStockObject(NULL_PEN));
         Ellipse(dc,px+22,top/2-10,px+36,top/2+2);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(dot);}
        SetTextColor(dc,RGB(236,238,242));
        RECT tr={px+44,4,px+pw,top-8};DrawTextW(dc,title.c_str(),-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        // Measure hints, break into rows.
        struct Item{int w,gw;};std::vector<Item> items;
        for(auto& it:list){
            SIZE t{};SelectObject(dc,font);GetTextExtentPoint32W(dc,it.label.c_str(),int(it.label.size()),&t);
            SIZE g{};SelectObject(dc,small);GetTextExtentPoint32W(dc,it.key,int(wcslen(it.key)),&g);
            int gw=std::max(40,int(g.cx)+20);items.push_back({gw+10+int(t.cx),gw});
        }
        const int gap=44,band=TH-top,rowH=band/2;
        std::vector<std::pair<size_t,size_t>> rows;size_t start=0;int width=0,widest=0;
        for(size_t i=0;i<items.size();i++){
            int add=items[i].w+(i>start?gap:0);
            if(i>start&&width+add>TW-80){rows.push_back({start,i});widest=std::max(widest,width);start=i;width=items[i].w;}else width+=add;
        }
        rows.push_back({start,items.size()});widest=std::max(widest,width);
        int bw=std::min(TW,widest+80),bx=(TW-bw)/2,bh=int(rows.size())*rowH+16,by=top+(band-bh)/2;
        {auto ob=SelectObject(dc,bgBrush);auto op=SelectObject(dc,GetStockObject(NULL_PEN));
         RoundRect(dc,bx,by,bx+bw,by+bh,40,40);SelectObject(dc,ob);SelectObject(dc,op);}
        for(size_t r=0;r<rows.size();r++){
            int w=0;for(size_t i=rows[r].first;i<rows[r].second;i++)w+=items[i].w+(i>rows[r].first?gap:0);
            int x=(TW-w)/2,cy=by+8+int(r)*rowH+rowH/2;
            for(size_t i=rows[r].first;i<rows[r].second;i++){
                auto& it=list[i];int gw=items[i].gw;bool face=wcslen(it.key)==1;
                auto brush=CreateSolidBrush(glyphColor(it.key));auto pen=CreatePen(PS_SOLID,2,RGB(230,232,236));
                auto ob=SelectObject(dc,brush),op=SelectObject(dc,pen);
                if(face)Ellipse(dc,x,cy-20,x+40,cy+20);else RoundRect(dc,x,cy-18,x+gw,cy+18,14,14);
                SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(brush);DeleteObject(pen);
                SelectObject(dc,small);SetTextColor(dc,RGB(255,255,255));
                RECT g={x,cy-20,x+(face?40:gw),cy+20};DrawTextW(dc,it.key,-1,&g,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
                SelectObject(dc,font);SetTextColor(dc,it.col?it.col:RGB(236,238,242));
                RECT t={x+(face?40:gw)+10,cy-24,TW,cy+24};DrawTextW(dc,it.label.c_str(),-1,&t,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
                x+=items[i].w+gap;
            }
        }
        GdiFlush();DeleteObject(bgBrush);
        // GDI leaves alpha at 0: untouched pixels stay clear, panels translucent, glyphs/text opaque.
        auto px8=(BYTE*)bits;
        for(size_t i=0;i<size_t(TW)*TH;i++){
            BYTE* q=px8+i*4;
            bool empty=!q[0]&&!q[1]&&!q[2];
            bool panel=q[0]==GetBValue(bg)&&q[1]==GetGValue(bg)&&q[2]==GetRValue(bg);
            q[3]=empty?0:panel?190:255;
        }
        if(!tex)glGenTextures(1,&tex);
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,TW,TH,0,GL_BGRA_EXT,GL_UNSIGNED_BYTE,bits);
        glPopClientAttrib();
        SelectObject(dc,oldBmp);SelectObject(dc,oldFont);
        shown=id;
    }
    DeleteObject(font);DeleteObject(small);DeleteObject(bmp);DeleteDC(dc);
}
// GL state is saved/prepared by the caller (overlay::begin).
static void draw(const GLint* vp){
    {static unsigned g=glctx::gen;if(g!=glctx::gen){g=glctx::gen;tex=0;shown.clear();}}
    const wchar_t* names[]={TWK(L"Drone Mode (free)"),TWK(L"LOCKED IN"),TWK(L"Drone Mode (follower)")};
    // Acro with the pilot OSD: osd.h draws the control help itself, in its own style.
    if(drone::infoPending){drone::infoPending=false;drone::infoUntil=GetTickCount64()+8000;tune::infoSeen=131;tune::save();fx::note("controls changed info (1.3.x) shown once\n");}
    const bool info=drone::infoUntil>GetTickCount64();   // one-time "controls changed" note after an update
    if(tune::osdOn&&!info)return;   // the pilot OSD (osd.h) shows every state and its controls
    std::wstring title=tw(names[chase::mode]);
    if(chase::mode==0&&acro::active){static const wchar_t* t[]={L"",TWK(L"Drone Mode (acro)"),TWK(L"Drone Mode (angle)"),TWK(L"Drone Mode (horizon)"),TWK(L"Drone Mode (acro trainer)")};
        title=tw(t[std::clamp(tune::fmode,1,4)]);if(tune::altHold)title+=L" \u00b7 "+tw(L"alt hold");if(!acro::armed)title+=L" \u00b7 "+tw(L"motors off");}
    auto list=hints();
    if(info){title=tw(L"Controls changed (1.3)");list={{L"PGUP/PGDN",tw(L"Zoom (also R3+RB/LB)")},{L"G",tw(L"Cinema mode (also R3+Y)")},{L"D-PAD LR",tw(L"Rider select, always")},
        {L"R3+RS X",tw(L"Cinema pan, free flight (J / K)")},{L"RS X",tw(L"Cinema pan while following")},{L"LB+RB",tw(L"Hover, even with R3")},{L"ACTION",tw(L"Locked camera: tilt only")}};}
    std::wstring id=title+L"\n";for(auto& it:list){id+=it.key;id+=L'|';id+=it.label;id+=L';';}
    if(id!=shown||!tex)build(title,list,id);
    if(!tex||shown!=id)return;
    int ww=std::min(vp[2]*52/100,int(vp[3]*.95f)),hh=ww*TH/TW;
    glViewport(vp[0]+(vp[2]-ww)/2,vp[1]+vp[3]/60,ww,hh);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,tex);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);glColor4f(1,1,1,1);
    glBegin(GL_QUADS);   // top-down DIB: v=0 is the top row
    glTexCoord2f(0,1);glVertex2f(-1,-1);glTexCoord2f(1,1);glVertex2f(1,-1);
    glTexCoord2f(1,0);glVertex2f(1,1);glTexCoord2f(0,0);glVertex2f(-1,1);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}
}
