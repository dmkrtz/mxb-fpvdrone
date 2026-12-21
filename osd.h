#pragma once
#include "osd_layout.h"
#include "input_core.h"
// Pilot OSD for Acro / Angle / Horizon / Trainer (the user's mock-up, 0.7.7):
// - top left a plate "FPV / DRONE MODE" with a quad icon and orange slashes
// - top centre a compass tape (N in orange, orange marker)
// - top right the video signal (fades outside the track area; at 0 the picture breaks
//   up like analog video and the drone mode ends, see drone.h)
// - a thin centre cross and the
//   horizon line (first person)
// - bottom left the flight mode pill; bottom a bar with icon + label + value cells:
//   ALT, SPD, V.SPD, HOME | quad icon | G-FORCE, THR, ROLL, PITCH, CAM
// - the control help under the bar, in the same style (always on); in the centre
//   notch the two pad sticks and the throttle
// Text from a glyph atlas built once with GDI; per frame only some hundred quads and
// lines in immediate mode (well under the 0.05 ms budget).
namespace osd {
using i18n::tw;
static GLuint tex;static std::vector<float> adv(97),inkL(97),inkR(97);static float capTop=10,capBot=50;   // ink extents (atlas px at 52) for exact centring
static const int CW=64,CH=72,COLS=16,AW=1024;static int AH=512;
// Glyph slots: 0..94 = ASCII 32..126, 95 = DEL (blank), 96 = degree sign, then the other characters the current language needs
// (i18n::extraChars: umlauts, accents, Cyrillic), sorted. A character without a slot draws as a space. The atlas is built again
// when the language changes (atlasGen).
static std::vector<wchar_t> extra;static unsigned atlasGen;
static int slot(wchar_t c){
    if(c>=32&&c<127)return c-32;if(c==L'\u00b0')return 96;
    if(c>126&&!extra.empty()){auto it=std::lower_bound(extra.begin(),extra.end(),c);if(it!=extra.end()&&*it==c)return 97+int(it-extra.begin());}
    return 0;}
static float home[3];static bool haveHome;static float track;   // track: extra letter spacing (px)
static float pillAnim;static ULONGLONG tipUntil;static int tipMode=-1;   // the state pill's animated width (layout), the acro mode tip timer
static void build(){
    HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
    atlasGen=i18n::generation();extra=i18n::extraChars();
    const int NS=97+int(extra.size()),ROWS=(NS+COLS-1)/COLS;AH=ROWS*CH;
    adv.assign(NS,0.f);inkL.assign(NS,0.f);inkR.assign(NS,0.f);
    BITMAPINFO info={};auto& h=info.bmiHeader;h.biSize=sizeof h;h.biWidth=AW;h.biHeight=-AH;h.biPlanes=1;h.biBitCount=32;
    void* bits=nullptr;auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    auto font=CreateFontW(-52,0,0,0,800,1,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    if(bmp&&font){
        auto ob=SelectObject(dc,bmp),of=SelectObject(dc,font);memset(bits,0,size_t(AW)*AH*4);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
        for(int i=0;i<NS;i++){wchar_t c=i==96?L'\u00b0':i<96?wchar_t(32+i):extra[i-97];int x=(i%COLS)*CW,y=(i/COLS)*CH;
            SIZE s{};GetTextExtentPoint32W(dc,&c,1,&s);adv[i]=float(s.cx);RECT rc={x,y,x+CW,y+CH};ExtTextOutW(dc,x+8,y+4,ETO_CLIPPED,&rc,&c,1,nullptr);}   // alpha.6.1: clipped to its own cell - the bold italic Segoe UI glyphs (descenders, overhang) reached into the neighbouring cells = stray dashes next to other letters
        GdiFlush();
        auto p=(BYTE*)bits;for(size_t i=0;i<size_t(AW)*AH;i++){BYTE* q=p+i*4;BYTE a=std::max(q[0],std::max(q[1],q[2]));q[0]=q[1]=q[2]=255;q[3]=a;}
        auto A=[&](int x,int y){return p[(size_t(y)*AW+x)*4+3];};
        for(int i=0;i<NS;i++){int x0=(i%COLS)*CW,y0=(i/COLS)*CH,l=CW,rr=-1;
            for(int x=0;x<CW;x++)for(int y=0;y<CH;y++)if(A(x0+x,y0+y)>60){l=std::min(l,x);rr=std::max(rr,x);}
            inkL[i]=rr<0?0:float(l-8);inkR[i]=rr<0?adv[i]:float(rr+1-8);}
        {int i='H'-32,x0=(i%COLS)*CW,y0=(i/COLS)*CH,t=CH,b=-1;
         for(int y=0;y<CH;y++)for(int x=0;x<CW;x++)if(A(x0+x,y0+y)>60){t=std::min(t,y);b=std::max(b,y);}
         if(b>t){capTop=float(t);capBot=float(b+1);}}
        if(!tex)glGenTextures(1,&tex);
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,AW,AH,0,GL_BGRA_EXT,GL_UNSIGNED_BYTE,bits);
        glPopClientAttrib();
        SelectObject(dc,ob);SelectObject(dc,of);
    }
    DeleteObject(font);DeleteObject(bmp);DeleteDC(dc);
}
// ---- gamepad glyphs (Kenney "Input Prompts", CC0, Xbox Series set) from <plugin>/prompts/,
// loaded once with WIC; a missing file keeps the old text keycap ----
struct Glyph{const wchar_t* key;const wchar_t* file;GLuint t;};
static Glyph glyphs[]={{L"A",L"xbox_button_color_a"},{L"B",L"xbox_button_color_b"},{L"X",L"xbox_button_color_x"},{L"Y",L"xbox_button_color_y"},
    {L"D-PAD",L"xbox_dpad"},{L"D-PAD UD",L"xbox_dpad_vertical"},{L"D-PAD LR",L"xbox_dpad_horizontal"},{L"LS",L"xbox_stick_l"},{L"RS",L"xbox_stick_r"},{L"L3",L"xbox_stick_l_press"},{L"R3",L"xbox_stick_r_press"},
    {L"LT",L"xbox_lt"},{L"RT",L"xbox_rt"},{L"LB",L"xbox_lb"},{L"RB",L"xbox_rb"},{L"SEL",L"xbox_button_view"},
    {L"F6",L"keyboard_f6"},{L"M",L"keyboard_m"},{L"SPACE",L"keyboard_space"}};
static bool glyphsTried;
static GLuint loadPng(const fs::path& f){
    GLuint t=0;IWICImagingFactory* fac=nullptr;
    HRESULT ci=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&fac)))){
        IWICBitmapDecoder* dec=nullptr;IWICBitmapFrameDecode* fr=nullptr;IWICFormatConverter* cv=nullptr;
        if(SUCCEEDED(fac->CreateDecoderFromFilename(f.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&dec))&&SUCCEEDED(dec->GetFrame(0,&fr))
           &&SUCCEEDED(fac->CreateFormatConverter(&cv))&&SUCCEEDED(cv->Initialize(fr,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
            UINT w=0,h=0;cv->GetSize(&w,&h);std::vector<BYTE> px(size_t(w)*h*4);
            if(w&&h&&SUCCEEDED(cv->CopyPixels(nullptr,w*4,UINT(px.size()),px.data()))){
                glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_BGRA_EXT,GL_UNSIGNED_BYTE,px.data());glPopClientAttrib();}}
        if(cv)cv->Release();if(fr)fr->Release();if(dec)dec->Release();fac->Release();}
    if(SUCCEEDED(ci))CoUninitialize();
    return t;
}
static void loadGlyphs(){glyphsTried=true;int n=0;fs::path dir=tune::file.parent_path()/L"prompts";
    for(auto& g:glyphs){g.t=loadPng(dir/(std::wstring(g.file)+L".png"));if(g.t)n++;}
    fx::note("osd: %d/%d gamepad glyphs from prompts\n",n,int(sizeof glyphs/sizeof*glyphs));}
static GLuint glyph(const std::wstring& k){for(auto& g:glyphs)if(k==g.key)return g.t;return 0;}
// The textures of one key ("LB+RB" / "LB/RB" -> two), empty when any is missing.
static int glyphsFor(const wchar_t* key,GLuint* out){if(!drone::hintDevice.pad)return 0;std::wstring k=key;if((out[0]=glyph(k)))return 1;size_t p=k.find_first_of(L"+/");
    if(p==std::wstring::npos){out[0]=glyph(k);return out[0]?1:0;}
    out[0]=glyph(k.substr(0,p));out[1]=glyph(k.substr(p+1));return out[0]&&out[1]?2:0;}
static float width(const wchar_t* s,float px){float w=0,k=px/52.f;int n=0;for(;*s;s++,n++)w+=adv[slot(*s)]*k;return w+track*std::max(0,n-1);}
// Ink box of a string at size px, relative to the pen start: left / right edge.
static void ink(const wchar_t* s,float px,float& l,float& r){
    float k=px/52.f,pen=0;l=0;r=0;bool first=true;
    for(const wchar_t* c=s;*c;c++){int i=slot(*c);if(*c!=L' '){if(first){l=pen+inkL[i]*k;first=false;}r=pen+inkR[i]*k;}pen+=adv[i]*k+track;}
}
static float text(const wchar_t* s,float x,float y,float px,float r,float g,float b,float a,bool shadow);
// Text centred on (cx, cy) by its ink (capital height), not by its advance box.
static void textC(const wchar_t* s,float cx,float cy,float px,float r,float g,float b,float a=1,bool shadow=true){
    float l,rr;ink(s,px,l,rr);float k=px/52.f;
    text(s,cx-(l+rr)/2,cy-((capTop+capBot)/2-4)*k,px,r,g,b,a,shadow);
}
// Text whose capitals sit vertically centred on cy, starting at x.
static float textV(const wchar_t* s,float x,float cy,float px,float r,float g,float b,float a=1,bool shadow=true){
    float k=px/52.f;return text(s,x,cy-((capTop+capBot)/2-4)*k,px,r,g,b,a,shadow);
}
// x, y: top left of the text box; px: font size in pixels. Draws a soft shadow first.
static float text(const wchar_t* s,float x,float y,float px,float r,float g,float b,float a=1,bool shadow=true){
    float k=px/52.f;
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,tex);
    for(int pass=shadow?0:1;pass<2;pass++){
        float o=pass?0:std::max(1.5f,px*.05f),cx=x+o;
        if(pass)glColor4f(r,g,b,a);else glColor4f(0,0,0,.5f*a);
        glBegin(GL_QUADS);
        for(const wchar_t* p=s;*p;p++){int i=slot(*p);float u0=float((i%COLS)*CW)/AW,v0=float((i/COLS)*CH)/AH,u1=u0+float(CW)/AW,v1=v0+float(CH)/AH;
            float x0=cx-8*k,y0=y+o-4*k,x1=x0+CW*k,y1=y0+CH*k;
            // alpha.6.1: inset by one texel (UV and quad together): the linear filter at the cell edge read the neighbouring glyph cell - the stray dashes above / below the menu rows
            const float iu=1.f/AW,iv=1.f/AH;u0+=iu;u1-=iu;v0+=iv;v1-=iv;x0+=k;x1-=k;y0+=k;y1-=k;
            glTexCoord2f(u0,v0);glVertex2f(x0,y0);glTexCoord2f(u1,v0);glVertex2f(x1,y0);
            glTexCoord2f(u1,v1);glVertex2f(x1,y1);glTexCoord2f(u0,v1);glVertex2f(x0,y1);
            cx+=adv[i]*k+track;}
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
    return width(s,px);
}
// ---- shapes (untextured) ----
static const float OR=1.f,OG=.52f,OB=.08f;   // the orange accent
static void col(float r,float g,float b,float a){glColor4f(r,g,b,a);}
static void quad(float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy){
    glBegin(GL_QUADS);glVertex2f(ax,ay);glVertex2f(bx,by);glVertex2f(cx,cy);glVertex2f(dx,dy);glEnd();}
static void thick(float x0,float y0,float x1,float y1,float w){
    float dx=x1-x0,dy=y1-y0,l=hypotf(dx,dy);if(l<1e-3f)return;float nx=-dy/l*w*.5f,ny=dx/l*w*.5f;
    quad(x0+nx,y0+ny,x1+nx,y1+ny,x1-nx,y1-ny,x0-nx,y0-ny);}
static void ring(float cx,float cy,float r,float w,int n=16){
    for(int i=0;i<n;i++){float a0=i*6.2832f/n,a1=(i+1)*6.2832f/n;
        quad(cx+cosf(a0)*(r-w/2),cy+sinf(a0)*(r-w/2),cx+cosf(a0)*(r+w/2),cy+sinf(a0)*(r+w/2),
             cx+cosf(a1)*(r+w/2),cy+sinf(a1)*(r+w/2),cx+cosf(a1)*(r-w/2),cy+sinf(a1)*(r-w/2));}}
static void roundRect(float x0,float y0,float x1,float y1,float r,bool fill,float w=2){
    if(fill){quad(x0+r,y0,x1-r,y0,x1-r,y1,x0+r,y1);quad(x0,y0+r,x0+r,y0+r,x0+r,y1-r,x0,y1-r);quad(x1-r,y0+r,x1,y0+r,x1,y1-r,x1-r,y1-r);
        float c[4][2]={{x0+r,y0+r},{x1-r,y0+r},{x1-r,y1-r},{x0+r,y1-r}};
        for(int k=0;k<4;k++){glBegin(GL_TRIANGLE_FAN);glVertex2f(c[k][0],c[k][1]);
            for(int i=0;i<=6;i++){float a=(k+2)*1.5708f+i*1.5708f/6;glVertex2f(c[k][0]+cosf(a)*r,c[k][1]+sinf(a)*r);}glEnd();}
        return;}
    thick(x0+r,y0,x1-r,y0,w);thick(x0+r,y1,x1-r,y1,w);thick(x0,y0+r,x0,y1-r,w);thick(x1,y0+r,x1,y1-r,w);
    float c[4][2]={{x0+r,y0+r},{x1-r,y0+r},{x1-r,y1-r},{x0+r,y1-r}};
    for(int k=0;k<4;k++)for(int i=0;i<6;i++){float a0=(k+2)*1.5708f+i*1.5708f/6,a1=a0+1.5708f/6;
        thick(c[k][0]+cosf(a0)*r,c[k][1]+sinf(a0)*r,c[k][0]+cosf(a1)*r,c[k][1]+sinf(a1)*r,w);}
}
// quad icon (X frame, four props)
static void quadIcon(float cx,float cy,float s,float w){
    float d=s*.62f;thick(cx-d,cy-d*.7f,cx+d,cy+d*.7f,w);thick(cx-d,cy+d*.7f,cx+d,cy-d*.7f,w);
    for(int i=0;i<4;i++){float sx=i&1?1.f:-1.f,sy=i&2?1.f:-1.f;ring(cx+sx*d,cy+sy*d*.7f,s*.34f,w,14);}
    quad(cx-s*.22f,cy-s*.14f,cx+s*.22f,cy-s*.14f,cx+s*.22f,cy+s*.14f,cx-s*.22f,cy+s*.14f);
}
// small cell icons, 1 = size
static void icon(int k,float x,float y,float s,float w){
    switch(k){
    case 0: thick(x,y+s*.45f,x+s*.5f,y,w);thick(x+s*.5f,y,x+s,y+s*.45f,w);thick(x+s*.5f,y,x+s*.5f,y+s,w);thick(x,y+s,x+s,y+s,w);break;    // ALT
    case 1: for(int i=0;i<7;i++){float a0=3.4f+i*.37f,a1=a0+.37f;thick(x+s*.5f+cosf(a0)*s*.55f,y+s*.75f+sinf(a0)*s*.55f,x+s*.5f+cosf(a1)*s*.55f,y+s*.75f+sinf(a1)*s*.55f,w);}
            thick(x+s*.5f,y+s*.75f,x+s*.85f,y+s*.35f,w);break;                                                                                // SPD gauge
    case 2: thick(x,y+s*.5f,x+s*.5f,y+s*.1f,w);thick(x+s*.5f,y+s*.1f,x+s,y+s*.5f,w);thick(x,y+s*.95f,x+s*.5f,y+s*.55f,w);thick(x+s*.5f,y+s*.55f,x+s,y+s*.95f,w);break;   // V.SPD
    case 3: thick(x+s*.5f,y,x+s*.5f,y+s*.3f,w);ring(x+s*.5f,y+s*.6f,s*.3f,w,12);break;                                                     // HOME (pin)
    case 4: {float p[7][2]={{0,.55f},{.2f,.55f},{.32f,.15f},{.5f,.95f},{.65f,.35f},{.75f,.55f},{1,.55f}};
            for(int i=0;i<6;i++)thick(x+p[i][0]*s,y+p[i][1]*s,x+p[i+1][0]*s,y+p[i+1][1]*s,w);}break;                                       // G-FORCE pulse
    case 5: quad(x,y+s,x+s*.3f,y+s,x+s*.3f,y+s*.6f,x,y+s*.6f);quad(x+s*.35f,y+s,x+s*.65f,y+s,x+s*.65f,y+s*.3f,x+s*.35f,y+s*.3f);
            quad(x+s*.7f,y+s,x+s,y+s,x+s,y,x+s*.7f,y);break;                                                                                  // THR bars
    case 6: ring(x+s*.5f,y+s*.5f,s*.48f,w,16);thick(x+s*.1f,y+s*.5f,x+s*.9f,y+s*.5f,w);break;                                               // ROLL
    case 7: thick(x,y+s,x+s,y,w);thick(x,y+s,x+s,y+s,w);break;                                                                               // PITCH
    case 8: ring(x+s*.5f,y+s*.5f,s*.46f,w,16);ring(x+s*.5f,y+s*.5f,s*.16f,w,10);break;                                                     // CAM
    }
}
// one bottom-bar cell: icon + label on top, value + small unit below
static void cell(float x,float y,float u,int ic,const wchar_t* label,const wchar_t* val,const wchar_t* unit,bool warn=false){
    col(1,1,1,.85f);icon(ic,x,y+10*u,16*u,2*u);
    text(label,x+24*u,y+7*u,17*u,1,1,1,.8f,false);
    float r=1,g=warn?.3f:1,b=warn?.25f:1;
    float w=text(val,x,y+31*u,34*u,r,g,b);
    if(unit&&*unit)text(unit,x+w+6*u,y+44*u,19*u,r,g,b,.9f);
}
// Analog video break-up: noise texture (random offset every frame), dark scan lines,
// a few torn bright bands. k 0..1.
static GLuint noiseTex;
static void crtStatic(float W,float Hh,float k){
    if(k<=.01f)return;
    if(!noiseTex){static BYTE n[128*128];unsigned x=12345;for(auto& b:n){x=x*1103515245+12345;b=BYTE(40+(x>>16)%200);}
        glGenTextures(1,&noiseTex);glBindTexture(GL_TEXTURE_2D,noiseTex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glTexImage2D(GL_TEXTURE_2D,0,GL_LUMINANCE,128,128,0,GL_LUMINANCE,GL_UNSIGNED_BYTE,n);glPopClientAttrib();}
    static unsigned rs=1;auto rnd=[&]{rs=rs*1664525+1013904223;return (rs>>8)/16777216.f;};
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    col(0,0,0,.55f*k*k);quad(0,0,W,0,W,Hh,0,Hh);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,noiseTex);
    float px=std::max(2.f,Hh/360.f),su=W/(128*px),sv=Hh/(128*px),ou=rnd(),ov=rnd();
    glColor4f(1,1,1,std::min(1.f,.25f+.75f*k)*k);
    glBegin(GL_QUADS);glTexCoord2f(ou,ov);glVertex2f(0,0);glTexCoord2f(ou+su,ov);glVertex2f(W,0);glTexCoord2f(ou+su,ov+sv);glVertex2f(W,Hh);glTexCoord2f(ou,ov+sv);glVertex2f(0,Hh);glEnd();
    int bands=int(2+k*5);
    for(int i=0;i<bands;i++){float y=rnd()*Hh,h=(4+rnd()*30)*Hh/1080,o=(rnd()-.5f)*.3f;
        glColor4f(1,1,1,.5f*k);glBegin(GL_QUADS);glTexCoord2f(ou+o,ov);glVertex2f(0,y);glTexCoord2f(ou+o+su,ov);glVertex2f(W,y);
        glTexCoord2f(ou+o+su,ov+.02f);glVertex2f(W,y+h);glTexCoord2f(ou+o,ov+.02f);glVertex2f(0,y+h);glEnd();}
    glDisable(GL_TEXTURE_2D);
    col(0,0,0,.35f*k);glBegin(GL_LINES);for(float y=0;y<Hh;y+=3*px){glVertex2f(0,y);glVertex2f(W,y);}glEnd();
    if(k>.9f){const wchar_t* t=L"NO SIGNAL";track=6*Hh/1080;float w=width(t,40*Hh/1080);text(t,(W-w)/2,Hh/2-24*Hh/1080,40*Hh/1080,1,1,1,1);track=0;}
}
static void draw(const GLint* vp){
    {static unsigned g=glctx::gen;if(g!=glctx::gen){g=glctx::gen;tex=0;noiseTex=0;for(auto& gl:glyphs)gl.t=0;glyphsTried=false;}}
    // the break-up after the signal was lost keeps fading for a moment after the drone is off
    if(!drone::enabled||!acro::active){float t=(GetTickCount64()-drone::crtEnd)/700.f;
        if(drone::crtEnd&&t<1){if(!tex||atlasGen!=i18n::generation())build();crtStatic(float(vp[2]),float(vp[3]),1-t);}}
    if(!tune::osdOn||!drone::enabled){haveHome=false;return;}
    const bool AC=acro::active;   // acro: flight values; free flight / follow / watch: what fits there
    if(drone::hideHud||drone::view==2){if(drone::crt>.01f)crtStatic(float(vp[2]),float(vp[3]),drone::crt);return;}
    if(!haveHome||(AC&&acro::resting)){memcpy(home,drone::eye,12);haveHome=true;}   // home = where it last took off
    if(!tex||atlasGen!=i18n::generation())build();if(!tex)return;
    float W=float(vp[2]),Hh=float(vp[3]),u=Hh/1080.f,cx=W/2,cy=Hh/2;
    glViewport(vp[0],vp[1],vp[2],vp[3]);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    if(drone::crt>.01f){if(!tex||atlasGen!=i18n::generation())build();crtStatic(W,Hh,drone::crt);
        glViewport(vp[0],vp[1],vp[2],vp[3]);glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();}
    const float panelA=.62f;
    // ---- layout (osd_layout.h): every rectangle below comes from oslay::frame(), which tools/layout_test.cpp checks at all resolutions ----
    if(!glyphsTried)loadGlyphs();
    const auto hl=hud::hints();   // (also fills hud::whoText: the rider has its own plate)
    static const wchar_t* cn[]={L"CAMERA  FIXED",L"CAMERA  FREE LOOK",L"CAMERA  TARGET LOCK"};
    const int ccIdx=int(drone::ccNow());const auto cameraLabel=tw(cn[ccIdx]),shortLabel=tw(cn[ccIdx]+8);
    auto wt=[&](const wchar_t* t,float px,float tr){const float o=track;track=tr;const float w=width(t,px);track=o;return w;};
    // acro: status line and the mode tip of 8 s after a mode change (decided here so the layout knows their width)
    const wchar_t* acroSt=nullptr;bool acroRed=false;const wchar_t* tipT=nullptr;float tipA=0;
    if(AC){const bool weak=drone::signal<.4f&&(GetTickCount64()/400)%2==0;
        acroSt=!acro::armed?L"MOTORS OFF  -  THROTTLE UP TO ARM":drone::signal<.4f?(weak?L"SIGNAL LOW  -  TURN BACK":L""):drone::landing?L"LANDING":acro::leveling?L"HOVER":tune::altHold?L"ALT HOLD":nullptr;
        acroRed=!acro::armed||drone::signal<.4f;
        ULONGLONG now=GetTickCount64();if(tipMode!=tune::fmode)tipUntil=now+8000;tipMode=tune::fmode;
        static const wchar_t* tip[]={L"",L"ACRO: stick = rotation speed, let go = it keeps its angle. L1+R1 = hover",
            L"ANGLE: stick = tilt, let go = it levels itself",L"HORIZON: levels itself, full stick flips",
            L"TRAINER: stick = rotation speed, tilt limited, no flips. L1+R1 = hover"};
        if(now<tipUntil){tipT=tip[std::clamp(tune::fmode,1,4)];tipA=std::min(1.f,(tipUntil-now)/1000.f);}}
    const wchar_t* tlNote=(!AC)?(drone::noTarget()?L"TARGET LOCK  -  NO RIDER SELECTED  (D-PAD: PICK, OR AIM)":drone::panLimitOn?(drone::alignAble?L"PAN LIMIT  -  HOLD R3 TO ALIGN (OR SELECT + LB)":L"PAN LIMIT"):nullptr):nullptr;
    std::wstring stLocal,tipLocal,noteLocal;
    if(acroSt){stLocal=tw(acroSt);acroSt=stLocal.c_str();}
    if(tipT){tipLocal=tw(tipT);tipT=tipLocal.c_str();}
    if(tlNote){noteLocal=tw(tlNote);tlNote=noteLocal.c_str();}
    const int hm=std::clamp(int(tune::g("hint_mode")+.5f),0,3);
    // hint items: key art + label at scale 1, with their priority
    const float ks=16*u,ls=19*u,gs=34*u;
    auto keyW=[&](const wchar_t* key,float k){GLuint g[2];int n=glyphsFor(key,g);return n?n*gs*k-(n-1)*6*u*k:width(key,ks*k)+14*u*k;};
    std::vector<oslay::Item> items;for(auto& h:hl)items.push_back({keyW(h.key,1.f)+8*u+width(h.label.c_str(),ls),oslay::prioOfKey(h.key)});
    const auto menuRoute=i18n::tw(L"Menu > Controls");
    const float rowAvail=(W-14*u)-14*u-60*u,rowGap=22*u,chipW=width(menuRoute.c_str(),ls)+20*u;
    oslay::Plan hp;if(hm!=oslay::HINT_OFF)hp=oslay::planRow(items,rowAvail,rowGap,64*u,.85f,oslay::maxGroups(hm),chipW);
    // alpha.6.1: Full and Full + list show the hints in two rows, as many as fit by priority; the rest is one route: Menu > Controls
    const bool two=(hm==oslay::HINT_CONTEXTUAL||hm==oslay::HINT_EXTENDED)&&!items.empty();
    oslay::Plan2 p2;if(two){p2=oslay::planTwoRows(items,rowAvail,rowGap,chipW,.85f);if(p2.show.empty())p2.rows.clear();hp.show=p2.show;hp.hidden=hm==oslay::HINT_EXTENDED?int(items.size())-int(p2.show.size()):p2.hidden;}
    oslay::Env env;env.W=W;env.H=Hh;env.acro=AC;env.hintMode=hm;env.hintRows=two&&!p2.rows.empty()?2:1;
    env.tagW=wt(cameraLabel.c_str(),20*u,3*u);env.tagShortW=wt(shortLabel.c_str(),20*u,3*u);env.subW=wt(tw(L"/  DRONE MODE").c_str(),22*u,5*u);
    const bool riderOn=!AC&&!hud::whoText.empty()&&tune::g("osd_rider")>.5f;
    env.riderW=riderOn?width(hud::whoText.c_str(),20*u):0.f;
    {float mw=0;if(tlNote)mw=std::max(mw,wt(tlNote,22*u,3*u));if(acroSt&&*acroSt)mw=std::max(mw,wt(acroSt,26*u,2*u));if(tipT)mw=std::max(mw,width(tipT,24*u));env.msgW=mw;env.tipOn=tipT!=nullptr;}
    env.pillW=std::max(pillAnim,80*u);
    {static const wchar_t* mm[]={L"FREE",L"ACRO",L"ANGLE",L"HORIZON",L"TRAINER",L"CUSTOM"};float sw=0;for(auto m:mm)sw+=width(i18n::tw(m).c_str(),17*u)+30*u;env.stripW=sw;}
    oslay::Rows xr;std::vector<int> xrIdx;
    oslay::Frame F=oslay::frame(env);
    if(hm==oslay::HINT_EXTENDED){   // what the row could not take, wrapped into a column at the right
        std::vector<oslay::Item> rest;for(int i=0;i<int(items.size());i++)if(std::find(hp.show.begin(),hp.show.end(),i)==hp.show.end()){rest.push_back(items[i]);xrIdx.push_back(i);}
        const float ax=(W-14*u)-F.extraX0-28*u;
        if(!rest.empty()&&ax>120*u){xr=oslay::wrapRows(rest,ax,18*u,12);float widest=0;
            for(auto& row:xr.rows){float w=0;for(size_t q=0;q<row.size();q++)w+=std::min(rest[row[q]].w,ax)+(q?18*u:0);widest=std::max(widest,w);}
            env.extraRows=int(xr.rows.size())+(xr.hidden?1:0);env.extraW=widest;F=oslay::frame(env);}}
    // ---- camera control tag (alpha.4): always on, which camera control is live; the short form when the compass leaves no room ----
    if(!F.tag.empty()){track=3*u;text(F.tagShort?shortLabel.c_str():cameraLabel.c_str(),F.tag.x0,92*u,20*u,OR,OG,OB,.95f);track=0;}
    if(tlNote){track=3*u;textC(tlNote,cx,128*u,22*u,1,.78f,.2f,.95f);track=0;}   // (below the compass, clear of the bottom panel)
    // ---- top left plate ----
    {col(.06f,.08f,.1f,panelA+.1f);quad(62*u,26*u,272*u,26*u,256*u,84*u,46*u,84*u);
     col(1,1,1,1);quadIcon(102*u,55*u,24*u,2.6f*u);
     text(L"FPV",140*u,27*u,46*u,1,1,1);
     if(F.subOn){const float e=F.tl.x1;
        col(.06f,.08f,.1f,panelA-.15f);quad(278*u,32*u,e,32*u,e-12*u,78*u,266*u,78*u);
        track=5*u;text(tw(L"/  DRONE MODE").c_str(),286*u,42*u,22*u,1,1,1,.88f);track=0;
        col(OR,OG,OB,1);thick(e-46*u,74*u,e-34*u,36*u,6*u);thick(e-31*u,74*u,e-19*u,36*u,6*u);}
     else{col(OR,OG,OB,1);thick(276*u,76*u,288*u,38*u,5*u);}}
    // ---- compass tape ----
    {float hd=(AC?atan2f(acro::R[2][0],acro::R[2][2]):drone::camYaw())*57.29578f;if(hd<0)hd+=360;
     float span=62,k=F.compassHalf/span;
     static const wchar_t* nm[]={L"N",L"NE",L"E",L"SE",L"S",L"SW",L"W",L"NW"};
     int d0=int(floorf((hd-span)/5))*5;
     for(int d=d0;d<=hd+span;d+=5){float off=float(d)-hd,x=cx+off*k,a=1-powf(fabsf(off)/span,2);if(a<=0)continue;
        int dd=((d%360)+360)%360;bool big=dd%45==0,mid=dd%15==0;
        col(1,1,1,.85f*a);thick(x,(big?54:mid?58:61)*u,x,68*u,(big?2.4f:1.6f)*u);
        if(big){const wchar_t* s=nm[dd/45];bool n=dd==0;textC(s,x,32*u,23*u,n?OR:1,n?OG:1,n?OB:1,a);}
        else if(mid){wchar_t b[8];swprintf(b,8,L"%d",dd);textC(b,x,45*u,13*u,1,1,1,.7f*a,false);}}
     col(1,1,1,.35f);thick(cx-span*k,68*u,cx+span*k,68*u,1.2f*u);
     col(OR,OG,OB,1);glBegin(GL_TRIANGLES);glVertex2f(cx,70*u);glVertex2f(cx+9*u,82*u);glVertex2f(cx-9*u,82*u);glEnd();
     // alpha.5b: where the BODY points (B, blue) and where the drone MOVES (M, green) on the same tape; the orange marker is the camera
     if(!AC){const float by=drone::body.yaw*57.29578f,sp=hypotf(drone::velocity[0],drone::velocity[2]),my=atan2f(drone::velocity[0],drone::velocity[2])*57.29578f;
        auto mark=[&](float ang,const wchar_t* l,float r,float g,float b){float off=ang-hd;off=fmodf(off+540.f,360.f)-180.f;
            const bool in=fabsf(off)<=span;float x=cx+std::clamp(off,-span,span)*k;
            col(r,g,b,in?1.f:.45f);glBegin(GL_TRIANGLES);glVertex2f(x,65*u);glVertex2f(x+5*u,58*u);glVertex2f(x-5*u,58*u);glEnd();   // (at the edge: the direction is off the tape)
            textC(l,x,70*u,12*u,r,g,b,in?1.f:.55f,false);};
        mark(by,L"B",.35f,.7f,1.f);if(sp>1.f)mark(my,L"M",.4f,.95f,.45f);
        wchar_t t[64];float cd=hd,bd=fmodf(by+360.f,360.f),md=fmodf(my+360.f,360.f);
        if(sp>1.f)swprintf(t,64,L"CAM %03.0f   BODY %03.0f   MOVE %03.0f",cd,bd,md);else swprintf(t,64,L"CAM %03.0f   BODY %03.0f",cd,bd);
        textC(t,cx,98*u,13*u,1,1,1,.62f,false);}}
    // ---- top right: video signal (fades outside the track area, see drone.h) ----
    {float sg=drone::signal,x0=W-262*u;col(.06f,.08f,.1f,panelA+.05f);quad(x0+14*u,26*u,W-62*u,26*u,W-78*u,84*u,x0,84*u);
     int bars=sg>.75f?4:sg>.5f?3:sg>.25f?2:sg>0?1:0;bool warn=sg<.5f,bad=sg<.25f;
     float r=bad?1:warn?OR:1,g=bad?.3f:warn?OG:1,b=bad?.25f:warn?OB:1;
     for(int i=0;i<4;i++){float bx=x0+40*u+i*10*u,bh=(9+i*6)*u;if(i<bars)col(r,g,b,1);else col(1,1,1,.3f);quad(bx,70*u-bh,bx+6*u,70*u-bh,bx+6*u,70*u,bx,70*u);}
     col(1,1,1,.35f);thick(x0+100*u,38*u,x0+94*u,72*u,1.5f*u);
     text(L"SIGNAL",x0+112*u,34*u,15*u,1,1,1,.75f,false);
     wchar_t t[16];swprintf(t,16,L"%.0f%%",sg*100);text(t,x0+112*u,48*u,26*u,r,g,b);}
    // ---- centre reticle + horizon ----
    if(!drone::thirdPerson&&!chase::mode){   // follow / watch aim by themselves: no crosshair
        {float s2=15*u,g=4*u,w=1.8f*u;col(1,1,1,.9f);
         thick(cx-s2,cy,cx-g,cy,w);thick(cx+g,cy,cx+s2,cy,w);thick(cx,cy-s2,cx,cy-g,w);thick(cx,cy+g,cx,cy+s2,w);}
        auto& F=*H->frame3d;float x[3],y[3],z[3];acro::camera(x,y,z);float fl=hypotf(z[0],z[2]);
        if(AC&&F.haveProj&&F.proj[0]>0&&fl>.05f){
            float f[3]={z[0]/fl,0,z[2]/fl},rt[3]={f[2],0,-f[0]};
            auto proj=[&](float t,float* o){float d[3];for(int i=0;i<3;i++)d[i]=f[i]*cosf(t)+rt[i]*sinf(t);
                float dz=acro::dot(d,z);if(dz<.05f)return false;
                o[0]=(1+F.proj[0]*acro::dot(d,x)/dz)*W/2;o[1]=(1-F.proj[5]*acro::dot(d,y)/dz)*Hh/2;return true;};
            float a[2],b[2];
            if(proj(-.3f,a)&&proj(.3f,b)){float dx=b[0]-a[0],dy=b[1]-a[1],L=hypotf(dx,dy);
                if(L>1){dx/=L;dy/=L;float t0=(cx-a[0])*dx+(cy-a[1])*dy,px=a[0]+dx*t0,py=a[1]+dy*t0,gp=70*u,len=260*u;
                    col(1,1,1,.45f);thick(px-dx*len,py-dy*len,px-dx*gp,py-dy*gp,1.6f*u);thick(px+dx*gp,py+dy*gp,px+dx*len,py+dy*len,1.6f*u);}}
        }
    }
    // ---- status under the reticle, mode tip ----
    if(AC){
     if(acroSt&&*acroSt){track=2*u;float w=width(acroSt,26*u);text(acroSt,cx-w/2,drone::thirdPerson?cy-190*u:cy+128*u,26*u,acroRed?1:OR,acroRed?.3f:OG,acroRed?.25f:OB);track=0;}
     if(tipT)text(tipT,cx-width(tipT,24*u)/2,cy+170*u,24*u,1,1,1,tipA);}
    // ---- bottom panel: values, centre sticks and the control help in one piece ----
    float L0=14*u,R0=W-14*u,P0=F.panel.y0,Dy=F.hints.y0,P1=F.panel.y1,NT=P0-26*u;   // (alpha.6.1: from the frame - two hint rows make the panel taller)
    {const float NA=132*u,NB=137*u,cr=16*u;   // notch top / bottom half widths, corner radius
     col(.06f,.08f,.1f,panelA);roundRect(L0,P0,R0,P1,cr,true);
     quad(cx-NA,NT,cx+NA,NT,cx+NB,P0,cx-NB,P0);   // the raised centre: same fill, no overlap
     // one outline round the whole shape, notch included
     {std::vector<float> pt;auto P=[&](float x,float y){pt.push_back(x);pt.push_back(y);};
      auto arc=[&](float ox,float oy,float a0,float a1){for(int i=0;i<=6;i++){float a=a0+(a1-a0)*i/6;P(ox+cosf(a)*cr,oy+sinf(a)*cr);}};
      arc(L0+cr,P0+cr,3.14159f,4.71239f);P(cx-NB,P0);P(cx-NA,NT);P(cx+NA,NT);P(cx+NB,P0);
      arc(R0-cr,P0+cr,4.71239f,6.28318f);arc(R0-cr,P1-cr,0,1.5708f);arc(L0+cr,P1-cr,1.5708f,3.14159f);P(pt[0],pt[1]);
      col(1,1,1,.16f);for(size_t i=2;i+1<pt.size();i+=2)thick(pt[i-2],pt[i-1],pt[i],pt[i+1],1.3f*u);}
     col(1,1,1,.1f);thick(L0+14*u,Dy,R0-14*u,Dy,1.2f*u);
     // orange accents on the outer top corners
     col(OR,OG,OB,1);
     for(int sd=0;sd<2;sd++){float x=sd?R0:L0,dir=sd?-1.f:1.f;
        thick(x,P0+52*u,x,P0+16*u,3.5f*u);thick(x+dir*16*u,P0,x+dir*52*u,P0,3.5f*u);
        for(int i=0;i<6;i++){float a0=1.5708f*i/6,a1=1.5708f*(i+1)/6;
            thick(x+dir*(16*u-cosf(a0)*16*u),P0+16*u-sinf(a0)*16*u,x+dir*(16*u-cosf(a1)*16*u),P0+16*u-sinf(a1)*16*u,3.5f*u);}}
     // centre notch, raised
     col(0,0,0,.18f);roundRect(cx-124*u,NT+8*u,cx+124*u,Dy-8*u,10*u,true);   // a slightly deeper well behind the sticks
     col(OR,OG,OB,1);thick(cx-170*u,Dy-8*u,cx-163*u,Dy-46*u,6*u);thick(cx+170*u,Dy-8*u,cx+163*u,Dy-46*u,6*u);
     // the two pad sticks as crosshairs, the throttle between them
     {float bw=82*u,bh=70*u,my=(NT+Dy)/2+2*u;
      auto stick=[&](float sx0,float sx,float sy){float x0=sx0-bw/2,y0=my-bh/2;
          col(OR,OG,OB,.75f);thick(x0,my,x0+bw,my,1.6f*u);thick(sx0,y0,sx0,y0+bh,1.6f*u);
          col(OR,OG,OB,.4f);for(int i=-2;i<=2;i++)if(i){thick(sx0+i*bw/5,my-3*u,sx0+i*bw/5,my+3*u,1.2f*u);thick(sx0-3*u,my+i*bh/5,sx0+3*u,my+i*bh/5,1.2f*u);}
          float px=sx0+sx*bw*.46f,py=my-sy*bh*.46f;col(OR,OG,OB,1);ring(px,py,6*u,2.6f*u,14);col(1,1,1,.95f);ring(px,py,2*u,2*u,8);};
      stick(cx-56*u,acro::stk[0],acro::stk[1]);stick(cx+56*u,acro::stk[2],acro::stk[3]);
      if(AC){float t=std::clamp(acro::throttle,0.f,1.f),ty0=my-bh/2,ty1=my+bh/2;col(1,1,1,.18f);quad(cx-2.5f*u,ty0,cx+2.5f*u,ty0,cx+2.5f*u,ty1,cx-2.5f*u,ty1);
      col(OR,OG,OB,1);quad(cx-2.5f*u,ty1-(ty1-ty0)*t,cx+2.5f*u,ty1-(ty1-ty0)*t,cx+2.5f*u,ty1,cx-2.5f*u,ty1);}}}   // throttle only in acro
    // value cells: icon + label, value + unit, a small gauge under it
    if(tune::g("osd_telem")>.5f){const float* v=drone::velocity;wchar_t a[32];   // alpha.6.1: Telemetry switch
     float agl=drone::agl,vs=v[1],hs=hypotf(v[0],v[2]),dist=hypotf(drone::eye[0]-home[0],drone::eye[2]-home[2]);
     auto cellG=[&](float x,float cw,int ic,const wchar_t* label,const wchar_t* val,const wchar_t* unit,float fill,bool centred,bool orange,bool warn){
        float ix=x+cw/2-(width(label,17*u)+24*u)/2;   // icon + label centred in the cell
        col(1,1,1,.85f);icon(ic,ix,P0+14*u,16*u,2*u);text(label,ix+24*u,P0+11*u,17*u,1,1,1,.82f,false);
        float vw=width(val,36*u),uw=unit&&*unit?width(unit,19*u)+6*u:0,vx=x+cw/2-(vw+uw)/2;
        float r=1,g=warn?.3f:1,b=warn?.25f:1;
        textV(val,vx,P0+56*u,36*u,r,g,b);if(uw)textV(unit,vx+vw+6*u,P0+60*u,19*u,r,g,b,.85f);
        (void)fill;(void)centred;(void)orange;};   // (the small gauges under the values read as stray lines - removed)
     auto sep=[&](float x){col(1,1,1,.14f);thick(x+4*u,P0+16*u,x-4*u,Dy-12*u,1.2f*u);};
     float lx0=L0+10*u,lx1=cx-170*u,lw=(lx1-lx0)/4,x=lx0;
     if(!AC){float fl=ground::floorAt(drone::eye[0],drone::eye[2]);agl=fl>-1e8f?std::max(0.f,drone::eye[1]-fl):-1;}
     if(agl>=0)swprintf(a,32,agl<100?((AC&&drone::aglEst)?L"~%.1f":L"%.1f"):((AC&&drone::aglEst)?L"~%.0f":L"%.0f"),agl);else wcscpy(a,L"--");
     cellG(x,lw,0,tw(L"ALT").c_str(),a,L"m",agl/50.f,false,false,AC&&agl>=0&&agl<1.f&&vs<-1.f);sep(x+lw);x+=lw;
     swprintf(a,32,L"%.1f",hs*3.6f);cellG(x,lw,1,tw(L"SPD").c_str(),a,L"km/h",hs*3.6f/150.f,false,false,false);sep(x+lw);x+=lw;
     swprintf(a,32,L"%+.1f",fabsf(vs)<.05f?0.f:vs);cellG(x,lw,2,tw(L"V.SPD").c_str(),a,L"m/s",vs/10.f,true,false,false);sep(x+lw);x+=lw;
     const race::Rider* tr=nullptr;if(chase::mode)for(int i=0;i<chase::frame.count;i++)if(chase::frame.riders[i].id==chase::id)tr=&chase::frame.riders[i];
     if(tr){float d=hypotf(drone::eye[0]-tr->x,drone::eye[2]-tr->z);swprintf(a,32,d<100?L"%.1f":L"%.0f",d);cellG(x,lw,3,tw(L"RIDER").c_str(),a,L"m",d/30.f,false,true,false);}
     else{swprintf(a,32,dist<100?L"%.1f":L"%.0f",dist);cellG(x,lw,3,tw(L"HOME").c_str(),a,L"m",1-drone::signal,false,drone::signal<.5f,false);}
     float rx0=cx+170*u,rx1=R0-10*u;
     float zoom=1/std::max(.05f,drone::fovK);
     if(AC){float rw=(rx1-rx0)/5;x=rx0;
      swprintf(a,32,L"%.1f",acro::thrustG);cellG(x,rw,4,tw(L"G-FORCE").c_str(),a,L"g",acro::thrustG/5.f,false,false,false);sep(x+rw);x+=rw;
      swprintf(a,32,L"%.0f",acro::throttle*100);cellG(x,rw,5,tw(L"THR").c_str(),a,L"%",acro::throttle,false,true,false);sep(x+rw);x+=rw;
      swprintf(a,32,L"%+.0f\u00b0",roundf(acro::rollAngle()*57.3f)+0.f);cellG(x,rw,6,tw(L"ROLL").c_str(),a,L"",acro::rollAngle()/1.5708f,true,false,false);sep(x+rw);x+=rw;
      swprintf(a,32,L"%+.0f\u00b0",roundf(-acro::pitchAngle()*57.3f)+0.f);cellG(x,rw,7,tw(L"PITCH").c_str(),a,L"",-acro::pitchAngle()/1.5708f,true,false,false);sep(x+rw);x+=rw;
      swprintf(a,32,L"%.0f\u00b0",tune::g("uptilt"));cellG(x,rw,8,tw(L"CAM").c_str(),a,L"",tune::g("uptilt")/60.f,false,false,false);}
     else{float rw=(rx1-rx0)/4;x=rx0;
      if(tr){float rs=0;{static float lx,lz,sp;static ULONGLONG lt;ULONGLONG nw=GetTickCount64();if(lt&&nw>lt){float dd=hypotf(tr->x-lx,tr->z-lz)/((nw-lt)*.001f);if(dd<80)sp+=(dd-sp)*.15f;}lx=tr->x;lz=tr->z;lt=nw;rs=sp;}
        swprintf(a,32,L"%.0f",rs*3.6f);cellG(x,rw,1,tw(L"R.SPD").c_str(),a,L"km/h",rs*3.6f/120.f,false,true,false);}
      else{swprintf(a,32,L"%.0f",drone::body.yaw*57.29578f<0?drone::body.yaw*57.29578f+360:drone::body.yaw*57.29578f);cellG(x,rw,8,tw(L"HDG").c_str(),a,L"\u00b0",0,false,false,false);}
      sep(x+rw);x+=rw;
      swprintf(a,32,L"%+.0f\u00b0",roundf(drone::pitch*57.3f)+0.f);cellG(x,rw,7,tw(L"PITCH").c_str(),a,L"",drone::pitch/1.5708f,true,false,false);sep(x+rw);x+=rw;
      swprintf(a,32,L"%.1f",zoom);cellG(x,rw,8,tw(L"ZOOM").c_str(),a,L"x",(zoom-1)/9.f,false,false,false);sep(x+rw);x+=rw;
      {float pn=tune::g("pan");if(fabsf(pn)>=.5f)swprintf(a,32,L"%ls %+.0f\u00b0",drone::viewShort(drone::view),pn);else wcscpy(a,drone::viewShort(drone::view));}cellG(x,rw,4,tw(L"VIEW").c_str(),a,L"",0,false,false,false);}}
    // ---- state pill above the panel: what the drone does right now (ACRO / ANGLE /
    // HORIZON / TRAINER, FOLLOW, WATCH, FREE); beside it the other flight modes greyed,
    // or the followed rider ----
    {static const wchar_t* m[]={L"FREE",L"ACRO",L"ANGLE",L"HORIZON",L"TRAINER",L"CUSTOM"};
     const int nm=tune::haveCustom?6:5,cur=std::clamp(tune::modeSlot(),0,nm-1);const bool ML=chase::mode==0;   // ML: the mode list (LB / RB)
     const auto localizedState=i18n::tw(ML?m[cur]:chase::mode==2?L"FOLLOW":L"WATCH");
     const wchar_t* st=localizedState.c_str();
     // switching (LB / RB in acro, or a new state) animates: the pill eases to the new
     // width, the old name slides out and the new one in, the outline flashes
     static std::wstring lastSt;static const wchar_t* oldSt=L"";static int dir=1;static ULONGLONG chT;static float pw=0;
     static int lastCur=-1;ULONGLONG now=GetTickCount64();
     if(lastSt!=st){if(!lastSt.empty()){static std::wstring keep;keep=lastSt;oldSt=keep.c_str();chT=now;
            dir=(ML&&lastCur>=0&&((cur-lastCur+nm)%nm==nm-1))?-1:1;}lastSt=st;}
     lastCur=ML?cur:-1;
     float an=std::clamp((now-chT)/260.f,0.f,1.f),ease=1-powf(1-an,3);
     float h=46*u,fs=28*u,tw=width(st,fs),wT=tw+h*1.3f,px=58*u,py=P0-h-16*u;
     {static ULONGLONG lt;float fdt=lt?std::min(.1f,(now-lt)*.001f):1.f;lt=now;pw=pw<=0?wT:pw+(wT-pw)*(1-expf(-14*fdt));}
     float w=pw;pillAnim=pw;
     float ox=px+w+20*u,os=17*u,ow=0;
     // the strip: the other flight modes (LB / RB order) - only as many as fit before the raised centre (the rest becomes "...");
     // in Follow / Watch only the debug line (Ctrl+D). The rider has its own plate at the top right.
     std::wstring side=(!ML&&chase::debug&&chase::mode==2)?hud::dbgText:std::wstring();
     auto other=[&](int j){return (cur+j)%nm;};   // the next modes in RB order
     const float stripMax=std::max(0.f,(cx-147*u)-ox-6*u);int nShow=0;bool more=false;
     if(ML){float acc=0;const float dotsW=width(L"...",os)+16*u;
        for(int j=1;j<nm;j++){const float add=width(i18n::tw(m[other(j)]).c_str(),os)+30*u;const bool last=j==nm-1;
            if(acc+add+(last?0.f:dotsW)<=stripMax+1e-3f||(last&&acc+add<=stripMax+1e-3f)){acc+=add;nShow++;}else{more=true;break;}}
        if(nShow<nm-1)more=true;ow=acc+(more?dotsW:0.f);}
     else if(!side.empty()){const float aw=std::min(width(side.c_str(),os+2*u),stripMax-30*u);ow=aw>0?aw+30*u:0.f;}
     // the strip starts at the pill's round end (its left edge follows the arc): no
     // double layer showing through the pill
     if(ow>0){col(.06f,.08f,.1f,panelA-.08f);float ccx=px+w-h/2,ccy=py+h/2,rr=h/2,y0=py+7*u,y1=py+h-7*u,xr0=ox+ow+6*u,xr1=ox+ow-4*u;
        glBegin(GL_TRIANGLE_STRIP);for(int i=0;i<=12;i++){float y=y0+(y1-y0)*i/12,dy=y-ccy,xl=ccx+sqrtf(std::max(0.f,rr*rr-dy*dy));
            glVertex2f(xl,y);glVertex2f(xr0+(xr1-xr0)*i/12,y);}glEnd();}
     col(.06f,.08f,.1f,panelA+.12f);roundRect(px,py,px+w,py+h,h/2,true);
     if(an<1){col(OR,OG,OB,.35f*(1-an));roundRect(px,py,px+w,py+h,h/2,true);}
     col(OR,OG,OB,1);roundRect(px,py,px+w,py+h,h/2,false,(2.6f+2.4f*(1-an))*u);
     thick(px-34*u,py+h-6*u,px-23*u,py+6*u,5*u);thick(px-19*u,py+h-6*u,px-8*u,py+6*u,5*u);
     {glEnable(GL_SCISSOR_TEST);glScissor(vp[0]+int(px+h*.3f),vp[1]+int(Hh-(py+h)),std::max(1,int(w-h*.6f)),int(h));
      float sl=36*u*dir;
      if(an<1&&*oldSt)textC(oldSt,px+w/2-sl*ease,py+h/2,fs,1,1,1,1-ease);
      textC(st,px+w/2+sl*(1-ease),py+h/2,fs,1,1,1,an<1?ease:1.f);
      glDisable(GL_SCISSOR_TEST);}
     if(ML){float xx=ox+6*u;for(int j=1;j<=nShow;j++){int i=other(j);textV(i18n::tw(m[i]).c_str(),xx,py+h/2,os,1,1,1,(j==1?.7f:.45f)*(.4f+.6f*ease),false);xx+=width(i18n::tw(m[i]).c_str(),os)+30*u;}
        if(more)textV(L"...",xx,py+h/2,os,1,1,1,.45f,false);}
     else if(ow>0){const float aw=ow-30*u;bool cut=false;std::wstring t=side;
        auto wf=[&](const std::wstring& q){return width(q.c_str(),os+2*u);};
        size_t keep=oslay::elideCount(t,aw,wf,cut);if(cut)t=t.substr(0,keep)+L"...";
        textV(t.c_str(),ox+6*u,py+h/2,os+2*u,1,1,1,.95f,false);}}
    // ---- rider plate (alpha.5d): the rider information in its own place, outside the hint flow ----
    if(!F.rider.empty()&&tune::g("osd_rider")>.5f){const auto& rr=F.rider;
     col(.06f,.08f,.1f,panelA);roundRect(rr.x0,rr.y0,rr.x1,rr.y1,6*u,true);
     col(OR,OG,OB,1);thick(rr.x0,rr.y0+3*u,rr.x0,rr.y1-3*u,3*u);
     bool cut=false;std::wstring t=hud::whoText;auto wf=[&](const std::wstring& q){return width(q.c_str(),20*u);};
     size_t keep=oslay::elideCount(t,rr.w()-24*u,wf,cut);if(cut)t=t.substr(0,keep)+L"...";
     COLORREF c=hud::whoCol;float r=c?GetRValue(c)/255.f:1,g=c?GetGValue(c)/255.f:1,b=c?GetBValue(c)/255.f:1;
     textV(t.c_str(),rr.x0+12*u,(rr.y0+rr.y1)/2,20*u,r,g,b,.95f,false);}
    // ---- control help: the lower row of the panel (alpha.5d: chosen by priority, never wider than the row; Extended: the rest in a column) ----
    {float ty=(Dy+P1)/2;const float k=two?p2.k:hp.k,gap=hp.gap;
     auto drawItem=[&](const oslay::Item&,const hud::Hint& h,float x,float k,float maxW)->float{   // returns the width drawn
        const float kw=keyW(h.key,k);GLuint g[2];int n=glyphsFor(h.key,g);
        if(n){float s2=gs*k;glEnable(GL_TEXTURE_2D);glColor4f(1,1,1,1);
            float in=wcsncmp(h.key,L"D-PAD",5)==0?s2*.16f:0;   // the d-pad art fills its square: a little air
            for(int i=0;i<n;i++){float gx=x+i*(s2-6*u*k)+in,s3=s2-2*in;glBindTexture(GL_TEXTURE_2D,g[i]);glBegin(GL_QUADS);
                glTexCoord2f(0,0);glVertex2f(gx,ty-s3/2);glTexCoord2f(1,0);glVertex2f(gx+s3,ty-s3/2);
                glTexCoord2f(1,1);glVertex2f(gx+s3,ty+s3/2);glTexCoord2f(0,1);glVertex2f(gx,ty+s3/2);glEnd();}
            glDisable(GL_TEXTURE_2D);}
        else{col(1,1,1,.8f);roundRect(x,ty-13*u*k,x+kw,ty+13*u*k,4*u*k,false,1.5f*u);
            textC(h.key,x+kw/2,ty,ks*k,1,1,1,1,false);}
        COLORREF c=h.col;float cr=c?GetRValue(c)/255.f:1,cg=c?GetGValue(c)/255.f:1,cb=c?GetBValue(c)/255.f:1;
        std::wstring lab=h.label;const float room=maxW-kw-8*u*k;bool cut=false;
        auto wf=[&](const std::wstring& q){return width(q.c_str(),ls*k);};
        if(room>0){size_t keep=oslay::elideCount(lab,room,wf,cut);if(cut)lab=lab.substr(0,keep)+L"...";}
        float lw=textV(lab.c_str(),x+kw+8*u*k,ty,ls*k,cr,cg,cb,.92f);
        return kw+8*u*k+lw;};
     if(two&&!p2.rows.empty()){   // two rows, each centred; the route to the rest closes the second row
        const float rowH=(P1-Dy)/2;int ri=0;
        for(auto& row:p2.rows){ty=Dy+rowH*(ri+.5f);float sum=0;int cnt=int(row.size());
            for(int q:row)sum+=(q<int(items.size())?items[q].w:chipW)*k;
            const float g=cnt>1?std::clamp((rowAvail-sum)/float(cnt-1),rowGap,64*u):0.f;const float tot=sum+g*std::max(0,cnt-1);float x=cx-tot/2;
            for(int q:row){
                if(q<int(items.size())){x+=drawItem(items[q],hl[q],x,k,items[q].w*k)+g;}
                else if(hm!=oslay::HINT_EXTENDED){col(1,1,1,.55f);roundRect(x,ty-13*u,x+chipW*k-8*u,ty+13*u,13*u,false,1.4f*u);textC(menuRoute.c_str(),x+(chipW*k-8*u)/2,ty,15*u*k,1,1,1,.8f,false);x+=chipW*k+g;}}
            ri++;}}
     else if(!hp.show.empty()){
        float x=cx-hp.total/2;
        for(int idx:hp.show){const auto& h=hl[idx];x+=drawItem(items[idx],h,x,k,items[idx].w*k)+gap;}
        if(hp.hidden>0){   // alpha.6.1: no "+N": the explicit way to the rest (Quick Menu > Controls)
            col(1,1,1,.55f);roundRect(x,ty-13*u,x+chipW-8*u,ty+13*u,13*u,false,1.4f*u);textC(menuRoute.c_str(),x+(chipW-8*u)/2,ty,15*u,1,1,1,.8f,false);}}
     // Extended: the hints that did not fit, as a column at the right side of the picture
     if(!F.extra.empty()){const auto& ex=F.extra;col(.06f,.08f,.1f,panelA);roundRect(ex.x0,ex.y0,ex.x1,ex.y1,10*u,true);
        col(1,1,1,.14f);roundRect(ex.x0,ex.y0,ex.x1,ex.y1,10*u,false,1.2f*u);
        std::vector<int> rest;for(int i=0;i<int(hl.size());i++)if(std::find(hp.show.begin(),hp.show.end(),i)==hp.show.end())rest.push_back(i);
        float yy=ex.y0+8*u+17*u;
        for(auto& row:xr.rows){float xx=ex.x0+14*u;
            for(int q:row){const int idx=rest[q];const float room=ex.x1-14*u-xx;
                // (drawItem centres on the panel row: here the row y is passed through ty - a local copy keeps the code above simple)
                const float iw=std::min(items[idx].w,room);
                GLuint g[2];int n=glyphsFor(hl[idx].key,g);const float kw=keyW(hl[idx].key,1.f);
                if(n){glEnable(GL_TEXTURE_2D);glColor4f(1,1,1,1);float in=wcsncmp(hl[idx].key,L"D-PAD",5)==0?gs*.16f:0;
                    for(int i=0;i<n;i++){float gx=xx+i*(gs-6*u)+in,s3=gs-2*in;glBindTexture(GL_TEXTURE_2D,g[i]);glBegin(GL_QUADS);
                        glTexCoord2f(0,0);glVertex2f(gx,yy-s3/2);glTexCoord2f(1,0);glVertex2f(gx+s3,yy-s3/2);glTexCoord2f(1,1);glVertex2f(gx+s3,yy+s3/2);glTexCoord2f(0,1);glVertex2f(gx,yy+s3/2);glEnd();}
                    glDisable(GL_TEXTURE_2D);}
                else{col(1,1,1,.8f);roundRect(xx,yy-13*u,xx+kw,yy+13*u,4*u,false,1.5f*u);textC(hl[idx].key,xx+kw/2,yy,ks,1,1,1,1,false);}
                std::wstring lab=hl[idx].label;bool cut=false;auto wf=[&](const std::wstring& t){return width(t.c_str(),ls);};
                const float lr=iw-kw-8*u;if(lr>0){size_t keep=oslay::elideCount(lab,lr,wf,cut);if(cut)lab=lab.substr(0,keep)+L"...";}
                textV(lab.c_str(),xx+kw+8*u,yy,ls,1,1,1,.92f);
                xx+=iw+18*u;}
            yy+=34*u;}
        if(xr.hidden){wchar_t b[32];swprintf(b,32,L"+%d more",xr.hidden);textV(b,ex.x0+14*u,yy,ls,1,1,1,.6f,false);}}}
    glDisable(GL_TEXTURE_2D);
}
// F8 "Drone design" open: a framed live preview left of the settings window.
static void designPreview(const GLint* vp){
    if(!tune::designPage)return;
    if(!tex||atlasGen!=i18n::generation())build();if(!tex)return;
    float W=float(vp[2]),Hh=float(vp[3]),u=Hh/1080.f,bw=560*u,bh=440*u,x0=W-580*u-bw,y0=Hh*.46f-bh/2;
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    col(.06f,.08f,.1f,.82f);roundRect(x0,y0,x0+bw,y0+bh,16*u,true);
    col(1,1,1,.16f);roundRect(x0,y0,x0+bw,y0+bh,16*u,false,1.3f*u);
    col(OR,OG,OB,1);thick(x0,y0+52*u,x0,y0+16*u,3.5f*u);thick(x0+16*u,y0,x0+52*u,y0,3.5f*u);
    track=4*u;text(L"PREVIEW",x0+24*u,y0+14*u,20*u,1,1,1,.85f);track=0;
    model::preview(int(x0+8*u),int(y0+44*u),int(bw-16*u),int(bh-52*u),int(Hh));
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
}
// alpha.7.2-led.2: the drone as a turntable in the main menu (no event loaded, drone off), bottom right. Display only; setting show_menu.
static bool menuShowroomOn(){return tune::g("show_menu")>.5f&&*H->stage==0&&!drone::enabled&&chase::frame.count==0;}
static void menuShowroom(const GLint* vp){
    {static ULONGLONG at;if(tune::g("show_menu")>.5f&&GetTickCount64()>at){at=GetTickCount64()+4000;
        fx::note("showroom: panel check stage=%d droneOn=%d riders=%d on=%d tex=%u vp=%d x %d\n",int(*H->stage),int(drone::enabled),chase::frame.count,int(menuShowroomOn()),unsigned(tex),vp[2],vp[3]);}}
    if(!menuShowroomOn())return;
    if(!tex||atlasGen!=i18n::generation())build();if(!tex)return;
    float W=float(vp[2]),Hh=float(vp[3]),u=Hh/1080.f,bw=520*u,bh=400*u,x0=W-bw-40*u,y0=Hh-bh-60*u;
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    col(.06f,.08f,.1f,.70f);roundRect(x0,y0,x0+bw,y0+bh,16*u,true);
    col(1,1,1,.16f);roundRect(x0,y0,x0+bw,y0+bh,16*u,false,1.3f*u);
    col(OR,OG,OB,1);thick(x0,y0+52*u,x0,y0+16*u,3.5f*u);thick(x0+16*u,y0,x0+52*u,y0,3.5f*u);
    track=4*u;text(L"YOUR DRONE",x0+24*u,y0+14*u,20*u,1,1,1,.85f);track=0;
    {   // diagnosis: did the panel land in the buffer? one pixel of the panel's background, read back from the default framebuffer
        static ULONGLONG at;if(GetTickCount64()>at){at=GetTickCount64()+4000;
            using BindFb2=void(APIENTRY*)(GLenum,GLuint);static BindFb2 bf=(BindFb2)wglGetProcAddress("glBindFramebuffer");
            GLint rfb=0,db=0,rb=0;glGetIntegerv(0x8CAA,&rfb);glGetIntegerv(0x0C01,&db);glGetIntegerv(0x0C02,&rb);
            unsigned char px[4]={0,0,0,0};if(bf)bf(0x8CA8,0);glFinish();
            glReadPixels(int(x0+bw*.5f),int(Hh-(y0+bh*.5f)),1,1,GL_RGBA,GL_UNSIGNED_BYTE,px);
            if(bf)bf(0x8CA8,GLuint(rfb));
            fx::note("showroom: panel pixel %d %d %d %d (read fb %d, draw buffer 0x%x, read buffer 0x%x, glError 0x%x)\n",px[0],px[1],px[2],px[3],rfb,db,rb,glGetError());}}
    model::preview(int(x0+8*u),int(y0+44*u),int(bw-16*u),int(bh-52*u),int(Hh));
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
}
// alpha.5f: controller preview - raw and processed sticks, triggers, dead zone circles and the measured rest position (input_core.h Diag).
// On while the F8 page "Controller" is open, or with the setting "Show the controller preview on the OSD" while the drone flies.
// Display only: nothing here changes the neutral position or any setting.
static void controllerPreview(const GLint* vp){
    if(!(tune::ctlPage||(drone::enabled&&tune::g("in_diag")>.5f)))return;
    if(!tex||atlasGen!=i18n::generation())build();if(!tex)return;
    const input::Diag& D=input::g_diag;const input::Cal C=input::g_cal.safe();
    float W=float(vp[2]),Hh=float(vp[3]),u=Hh/1080.f,bw=420*u,bh=330*u,x0=24*u,y0=Hh*.5f-bh/2;
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    col(.06f,.08f,.1f,.82f);roundRect(x0,y0,x0+bw,y0+bh,14*u,true);
    col(1,1,1,.16f);roundRect(x0,y0,x0+bw,y0+bh,14*u,false,1.3f*u);
    track=3*u;text(L"CONTROLLER",x0+18*u,y0+12*u,18*u,1,1,1,.85f);track=0;
    const bool acro=acro::active&&chase::mode==0;
    const float side=150*u,top=y0+48*u;
    for(int s=0;s<2;s++){
        const float bx=x0+20*u+s*(side+40*u),cx=bx+side/2,cy=top+side/2,r=side/2;
        const float dz=acro?C.acDz:(s?C.dzR:C.dzL);
        col(1,1,1,.07f);quad(bx,top,bx+side,top,bx+side,top+side,bx,top+side);
        col(OR,OG,OB,.28f);ring(cx,cy,r*dz,1.4f*u,36);                      // the dead zone
        col(1,1,1,.3f);thick(bx,cy,bx+side,cy,1.f*u);thick(cx,top,cx,top+side,1.f*u);
        if(D.restValid[s]){const float rx=cx+D.rest[s*2]*r,ry=cy-D.rest[s*2+1]*r;col(.35f,.85f,1,.95f);thick(rx-5*u,ry,rx+5*u,ry,1.6f*u);thick(rx,ry-5*u,rx,ry+5*u,1.6f*u);}   // measured rest position
        const float px=cx+D.raw[s*2]*r,py=cy-D.raw[s*2+1]*r;col(OR,OG,OB,1);ring(px,py,6*u,2.4f*u,14);                // raw
        if(!acro){col(1,1,1,.95f);ring(cx+D.out[s*2]*r,cy-D.out[s*2+1]*r,2.5f*u,2.2f*u,10);}   // after dead zone, curve and sensitivity
        wchar_t b[64];swprintf(b,64,L"%ls  %+.2f  %+.2f",s?L"R":L"L",D.raw[s*2],D.raw[s*2+1]);textV(b,bx,top+side+8*u,15*u,1,1,1,.9f,false);
        swprintf(b,64,D.inDead[s]?L"inside dead zone (%.0f %%)":L"outside dead zone (%.0f %%)",dz*100);textV(b,bx,top+side+28*u,14*u,1,1,1,.65f,false);
        if(D.restValid[s]){swprintf(b,64,L"rest %+.3f %+.3f  suggest >= %.0f %%",D.rest[s*2],D.rest[s*2+1],D.suggest(s)*100);textV(b,bx,top+side+48*u,13*u,.6f,.9f,1,.9f,false);}
        else textV(L"rest: let go for 1 s",bx,top+side+48*u,13*u,1,1,1,.45f,false);
    }
    for(int t=0;t<2;t++){const float tx=x0+bw-34*u-t*18*u,ty0=top,ty1=top+side;col(1,1,1,.16f);quad(tx,ty0,tx+10*u,ty0,tx+10*u,ty1,tx,ty1);
        const float f=D.raw[4+t];col(OR,OG,OB,.9f);quad(tx,ty1-(ty1-ty0)*f,tx+10*u,ty1-(ty1-ty0)*f,tx+10*u,ty1,tx,ty1);
        const float dzf=C.dzT/255.f;col(1,1,1,.8f);thick(tx-2*u,ty1-(ty1-ty0)*dzf,tx+12*u,ty1-(ty1-ty0)*dzf,1.2f*u);}
    glDisable(GL_TEXTURE_2D);
}

// alpha.6: the Quick Menu - a side panel, drawn with the OSD's own font and shapes (nothing from MXB-UI). It draws even with the OSD hidden or in the clean Action view
// and never changes any OSD setting. The model is qmenu.h, the state drone.h (menu, menuView).
static std::wstring wide(const std::string& s){return i18n::widen(i18n::tr(s));}
static std::wstring fitW(const std::wstring& t,float maxW,float px){if(width(t.c_str(),px)<=maxW)return t;std::wstring u=t;while(u.size()>1&&width((u+L"...").c_str(),px)>maxW)u.pop_back();return u+L"...";}
static void quickMenuDraw(const GLint* vp){
    if(!drone::menu.open||!drone::enabled)return;
    if(!tex||atlasGen!=i18n::generation())build();if(!tex)return;
    const float W=float(vp[2]),Hh=float(vp[3]);const qm::Layout L=qm::layout(W,Hh);const float u=Hh/1080.f;
    drone::menu.visibleRows=L.rows;
    const qm::Page* pg=qm::findPage(drone::menuView,drone::menu.pageId());
    glViewport(0,0,int(W),int(Hh));glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    col(.05f,.07f,.09f,.88f);roundRect(L.x,L.y,L.x+L.w,L.y+L.h,12*u,true);
    col(1,1,1,.16f);roundRect(L.x,L.y,L.x+L.w,L.y+L.h,12*u,false,1.3f*u);
    col(OR,OG,OB,1);thick(L.x,L.y+44*u,L.x,L.y+14*u,3.5f*u);thick(L.x+14*u,L.y,L.x+44*u,L.y,3.5f*u);
    track=3*u;text(L"DRONE",L.x+L.pad+6*u,L.y+L.pad*.7f,L.font*.8f,OR,OG,OB,1,false);track=0;
    std::wstring title=pg?fitW(wide(pg->title),L.w-2*L.pad,L.font*1.08f):L"";
    textV(title.c_str(),L.x+L.pad+6*u,L.y+L.pad+L.row*1.15f,L.font*1.08f,1,1,1,1,false);
    const float ry0=L.y+L.pad+L.row*1.9f;
    if(pg){
        const int n=int(pg->items.size());int cur=std::clamp(drone::menu.cursor(),0,std::max(0,n-1));
        int top=drone::menu.top.back();top=std::clamp(top,0,std::max(0,n-L.rows));
        for(int r=0;r<L.rows&&top+r<n;r++){
            const qm::Item& it=pg->items[top+r];const float y=ry0+r*L.row,cy=y+L.row/2;const bool sel=top+r==cur;
            if(sel){col(OR,OG,OB,.22f);quad(L.x+4*u,y,L.x+L.w-4*u,y,L.x+L.w-4*u,y+L.row,L.x+4*u,y+L.row);col(OR,OG,OB,1);quad(L.x+4*u,y,L.x+9*u,y,L.x+9*u,y+L.row,L.x+4*u,y+L.row);}
            const float a=it.enabled?1.f:.4f,px=L.font;
            std::wstring lab=wide(it.label),val=wide(it.value);
            if(it.k==qm::PAGE)val+=val.empty()?L">":L"  >";
            if(it.current)lab=L"* "+lab;
            const float inner=L.w-2*L.pad-12*u;
            float vw=val.empty()?0:std::min(width(val.c_str(),px*.92f),inner*.5f);
            if(it.k==qm::INFO)lab=fitW(lab,inner,px*.92f);else lab=fitW(lab,inner-vw-12*u,px);
            textV(lab.c_str(),L.x+L.pad+10*u,cy,it.k==qm::INFO?px*.92f:px,1,1,1,a*(it.k==qm::INFO?.85f:.95f),false);
            if(!val.empty()){val=fitW(val,inner*.5f,px*.92f);const float w=width(val.c_str(),px*.92f);
                const bool on=it.k==qm::TOGGLE&&it.on;textV(val.c_str(),L.x+L.w-L.pad-w,cy,px*.92f,on?OR:.8f,on?OG:.85f,on?OB:.9f,a*.95f,false);}
        }
        if(n>L.rows){wchar_t b[24];swprintf(b,24,L"%d/%d",cur+1,n);const float w=width(b,L.font*.7f);textV(b,L.x+L.w-L.pad-w,L.y+L.pad+L.row*1.15f,L.font*.7f,1,1,1,.55f,false);}
    }
    const float fy=L.y+L.h-L.pad-L.row*.5f;
    if(!drone::menuMsg.empty()){std::wstring m=fitW(wide(drone::menuMsg),L.w-2*L.pad,L.font*.8f);textV(m.c_str(),L.x+L.pad+6*u,fy-L.row*.95f,L.font*.8f,OR,OG,OB,1,false);}
    else if(pg&&!pg->items.empty()){   // alpha.6.1: the full description of the highlighted row, wrapped (nothing cut off), clear of the rows and the footer
        const int n=int(pg->items.size());const qm::Item& it=pg->items[std::clamp(drone::menu.cursor(),0,n-1)];
        std::wstring d=wide(it.desc);const float fs=L.font*.64f,aw=L.w-2*L.pad-12*u;float yy=fy-L.row*1.0f-fs*1.15f;
        std::vector<std::wstring> ln;std::wstring cur;size_t p=0;
        while(p<=d.size()){size_t q=d.find(L' ',p);if(q==std::wstring::npos)q=d.size();std::wstring w=d.substr(p,q-p),t=cur.empty()?w:cur+L" "+w;
            if(!cur.empty()&&width(t.c_str(),fs)>aw){ln.push_back(cur);cur=w;}else cur=t;p=q+1;}
        if(!cur.empty())ln.push_back(cur);
        if(ln.size()>3){ln.resize(3);ln.back()+=L"...";}
        yy-=fs*1.15f*float(std::max<size_t>(ln.size(),1)-1);
        for(auto& s:ln){textV(s.c_str(),L.x+L.pad+6*u,yy,fs,1,1,1,.78f,false);yy+=fs*1.15f;}}
    col(1,1,1,.12f);thick(L.x+L.pad,fy-L.row*.5f,L.x+L.w-L.pad,fy-L.row*.5f,1.f*u);
    const std::wstring hint=fitW(i18n::tw(drone::menuHintPad?L"D-pad: move   A: select   B: back   Select: close":L"Arrows: move   Enter: select   Backspace: back   F6: close"),L.w-2*L.pad,L.font*.62f);
    textV(hint.c_str(),L.x+L.pad+6*u,fy,L.font*.62f,1,1,1,.6f,false);
    glDisable(GL_TEXTURE_2D);
}
}
