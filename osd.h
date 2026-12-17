#pragma once
// Pilot OSD for Acro / Angle / Horizon / Trainer (the user's mock-up, 0.7.7):
// - top left a plate "FPV / DRONE MODE" with a quad icon and orange slashes
// - top centre a compass tape (N in orange, orange marker)
// - top right the video signal (fades outside the track area; at 0 the picture breaks
//   up like analog video and the drone mode ends, see drone.h)
// - corner brackets round the screen, a thin centre cross and the
//   horizon line (first person)
// - bottom left the flight mode pill; bottom a bar with icon + label + value cells:
//   ALT, SPD, V.SPD, HOME | quad icon | G-FORCE, THR, ROLL, PITCH, CAM
// - the control help under the bar, in the same style (always on); in the centre
//   notch the two pad sticks and the throttle
// Text from a glyph atlas built once with GDI; per frame only some hundred quads and
// lines in immediate mode (well under the 0.05 ms budget).
namespace osd {
static GLuint tex;static float adv[97];static const int CW=64,CH=72,COLS=16,AW=1024,AH=512;
static float home[3];static bool haveHome;static float track;   // track: extra letter spacing (px)
static int slot(wchar_t c){return c==L'°'?96:(c>=32&&c<127)?c-32:0;}
static void build(){
    HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
    BITMAPINFO info={};auto& h=info.bmiHeader;h.biSize=sizeof h;h.biWidth=AW;h.biHeight=-AH;h.biPlanes=1;h.biBitCount=32;
    void* bits=nullptr;auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    auto font=CreateFontW(-52,0,0,0,800,1,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    if(bmp&&font){
        auto ob=SelectObject(dc,bmp),of=SelectObject(dc,font);memset(bits,0,size_t(AW)*AH*4);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
        for(int i=0;i<97;i++){wchar_t c=i==96?L'°':wchar_t(32+i);int x=(i%COLS)*CW,y=(i/COLS)*CH;
            SIZE s{};GetTextExtentPoint32W(dc,&c,1,&s);adv[i]=float(s.cx);TextOutW(dc,x+8,y+4,&c,1);}
        GdiFlush();
        auto p=(BYTE*)bits;for(size_t i=0;i<size_t(AW)*AH;i++){BYTE* q=p+i*4;BYTE a=std::max(q[0],std::max(q[1],q[2]));q[0]=q[1]=q[2]=255;q[3]=a;}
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
static float width(const wchar_t* s,float px){float w=0,k=px/52.f;int n=0;for(;*s;s++,n++)w+=adv[slot(*s)]*k;return w+track*std::max(0,n-1);}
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
    // the break-up after the signal was lost keeps fading for a moment after the drone is off
    if(!drone::enabled||!acro::active){float t=(GetTickCount64()-drone::crtEnd)/700.f;
        if(drone::crtEnd&&t<1){if(!tex)build();crtStatic(float(vp[2]),float(vp[3]),1-t);}}
    if(!acro::active||!tune::osdOn||!drone::enabled){haveHome=false;return;}
    if(drone::hideHud){if(drone::crt>.01f)crtStatic(float(vp[2]),float(vp[3]),drone::crt);return;}
    if(!haveHome||acro::resting){memcpy(home,drone::eye,12);haveHome=true;}   // home = where it last took off
    if(!tex)build();if(!tex)return;
    float W=float(vp[2]),Hh=float(vp[3]),u=Hh/1080.f,cx=W/2,cy=Hh/2;
    glViewport(vp[0],vp[1],vp[2],vp[3]);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    if(drone::crt>.01f){if(!tex)build();crtStatic(W,Hh,drone::crt);
        glViewport(vp[0],vp[1],vp[2],vp[3]);glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();}
    const float panelA=.62f;
    // ---- frame corners ----
    {float m=22*u,l=46*u,w=3*u;col(1,1,1,.8f);
     thick(m,m,m+l,m,w);thick(m,m,m,m+l,w);thick(W-m,m,W-m-l,m,w);thick(W-m,m,W-m,m+l,w);
     thick(m,Hh-m,m+l,Hh-m,w);thick(m,Hh-m,m,Hh-m-l,w);thick(W-m,Hh-m,W-m-l,Hh-m,w);thick(W-m,Hh-m,W-m,Hh-m-l,w);}
    // ---- top left plate ----
    {col(.06f,.08f,.1f,panelA+.1f);quad(62*u,26*u,272*u,26*u,256*u,84*u,46*u,84*u);
     track=5*u;float tw=width(L"/  DRONE MODE",22*u);track=0;float e=286*u+tw+64*u;
     col(.06f,.08f,.1f,panelA-.15f);quad(278*u,32*u,e,32*u,e-12*u,78*u,266*u,78*u);
     col(1,1,1,1);quadIcon(102*u,55*u,24*u,2.6f*u);
     text(L"FPV",140*u,27*u,46*u,1,1,1);
     track=5*u;text(L"/  DRONE MODE",286*u,42*u,22*u,1,1,1,.88f);track=0;
     col(OR,OG,OB,1);thick(e-46*u,74*u,e-34*u,36*u,6*u);thick(e-31*u,74*u,e-19*u,36*u,6*u);}
    // ---- compass tape ----
    {float hd=atan2f(acro::R[2][0],acro::R[2][2])*57.29578f;if(hd<0)hd+=360;
     float span=62,k=4.6f*u;
     static const wchar_t* nm[]={L"N",L"NE",L"E",L"SE",L"S",L"SW",L"W",L"NW"};
     int d0=int(floorf((hd-span)/5))*5;
     for(int d=d0;d<=hd+span;d+=5){float off=float(d)-hd,x=cx+off*k,a=1-powf(fabsf(off)/span,2);if(a<=0)continue;
        int dd=((d%360)+360)%360;bool big=dd%45==0,mid=dd%15==0;
        col(1,1,1,.85f*a);thick(x,(big?54:mid?58:61)*u,x,68*u,(big?2.4f:1.6f)*u);
        if(big){const wchar_t* s=nm[dd/45];bool n=dd==0;text(s,x-width(s,23*u)/2,22*u,23*u,n?OR:1,n?OG:1,n?OB:1,a);}}
     col(1,1,1,.35f);thick(cx-span*k,68*u,cx+span*k,68*u,1.2f*u);
     col(OR,OG,OB,1);glBegin(GL_TRIANGLES);glVertex2f(cx,70*u);glVertex2f(cx+9*u,82*u);glVertex2f(cx-9*u,82*u);glEnd();}
    // ---- top right: video signal (fades outside the track area, see drone.h) ----
    {float sg=drone::signal,x0=W-262*u;col(.06f,.08f,.1f,panelA+.05f);quad(x0+14*u,26*u,W-62*u,26*u,W-78*u,84*u,x0,84*u);
     int bars=sg>.75f?4:sg>.5f?3:sg>.25f?2:sg>0?1:0;bool warn=sg<.5f,bad=sg<.25f;
     float r=bad?1:warn?OR:1,g=bad?.3f:warn?OG:1,b=bad?.25f:warn?OB:1;
     for(int i=0;i<4;i++){float bx=x0+40*u+i*10*u,bh=(9+i*6)*u;if(i<bars)col(r,g,b,1);else col(1,1,1,.3f);quad(bx,70*u-bh,bx+6*u,70*u-bh,bx+6*u,70*u,bx,70*u);}
     col(1,1,1,.35f);thick(x0+100*u,38*u,x0+94*u,72*u,1.5f*u);
     text(L"SIGNAL",x0+112*u,34*u,15*u,1,1,1,.75f,false);
     wchar_t t[16];swprintf(t,16,L"%.0f%%",sg*100);text(t,x0+112*u,48*u,26*u,r,g,b);}
    // ---- centre reticle + horizon ----
    if(!drone::thirdPerson){
        {float s2=15*u,g=4*u,w=1.8f*u;col(1,1,1,.9f);
         thick(cx-s2,cy,cx-g,cy,w);thick(cx+g,cy,cx+s2,cy,w);thick(cx,cy-s2,cx,cy-g,w);thick(cx,cy+g,cx,cy+s2,w);}
        auto& F=*H->frame3d;float x[3],y[3],z[3];acro::camera(x,y,z);float fl=hypotf(z[0],z[2]);
        if(F.haveProj&&F.proj[0]>0&&fl>.05f){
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
    {bool weak=drone::signal<.4f&&(GetTickCount64()/400)%2==0;
     const wchar_t* st=!acro::armed?L"MOTORS OFF  -  THROTTLE UP TO ARM":drone::signal<.4f?(weak?L"SIGNAL LOW  -  TURN BACK":L""):acro::leveling?L"HOVER":tune::altHold?L"ALT HOLD":nullptr;
     if(st&&*st){bool red=!acro::armed||drone::signal<.4f;track=2*u;float w=width(st,26*u);text(st,cx-w/2,drone::thirdPerson?cy-190*u:cy+128*u,26*u,red?1:OR,red?.3f:OG,red?.25f:OB);track=0;}
     static int lm=-1;static ULONGLONG until;ULONGLONG now=GetTickCount64();
     if(lm!=tune::fmode)until=now+8000;lm=tune::fmode;
     static const wchar_t* tip[]={L"",L"ACRO: stick = rotation speed, let go = it keeps its angle. L1+R1 = hover",
        L"ANGLE: stick = tilt, let go = it levels itself",L"HORIZON: levels itself, full stick flips",
        L"TRAINER: stick = rotation speed, tilt limited, no flips. L1+R1 = hover"};
     if(now<until){const wchar_t* t=tip[std::clamp(tune::fmode,1,4)];float a=std::min(1.f,(until-now)/1000.f);
        text(t,cx-width(t,24*u)/2,cy+170*u,24*u,1,1,1,a);}}
    // ---- bottom bar ----
    float y0=Hh-152*u,y1=Hh-74*u,L0=36*u,R0=W-36*u;
    {col(.06f,.08f,.1f,panelA);
     quad(L0,y0,cx-102*u,y0,cx-124*u,y1,L0,y1);                     // left panel
     quad(cx+102*u,y0,R0,y0,R0,y1,cx+124*u,y1);                     // right panel
     col(.06f,.08f,.1f,panelA+.12f);quad(cx-80*u,y0-30*u,cx+80*u,y0-30*u,cx+104*u,y1,cx-104*u,y1);   // centre notch
     col(1,1,1,.18f);thick(L0,y0,cx-102*u,y0,1.2f*u);thick(cx+102*u,y0,R0,y0,1.2f*u);thick(cx-80*u,y0-30*u,cx+80*u,y0-30*u,1.2f*u);
     // the two sticks (as the pad gives them) and the throttle between them
     {float bs=62*u,by=y0-22*u;
      auto box=[&](float bx,float sx,float sy){col(0,0,0,.35f);quad(bx,by,bx+bs,by,bx+bs,by+bs,bx,by+bs);
          col(OR,OG,OB,.85f);thick(bx+bs/2,by,bx+bs/2,by+bs,1.4f*u);thick(bx,by+bs/2,bx+bs,by+bs/2,1.4f*u);
          float px=bx+bs/2+sx*bs*.42f,py=by+bs/2-sy*bs*.42f;col(OR,OG,OB,1);ring(px,py,5*u,2.4f*u,12);col(1,1,1,.9f);ring(px,py,2*u,2*u,8);};
      box(cx-bs-9*u,acro::stk[0],acro::stk[1]);box(cx+9*u,acro::stk[2],acro::stk[3]);
      float t=std::clamp(acro::throttle,0.f,1.f);col(1,1,1,.2f);quad(cx-2*u,by,cx+2*u,by,cx+2*u,by+bs,cx-2*u,by+bs);
      col(OR,OG,OB,1);quad(cx-2*u,by+bs*(1-t),cx+2*u,by+bs*(1-t),cx+2*u,by+bs,cx-2*u,by+bs);}
     col(OR,OG,OB,1);thick(cx-118*u,y1-2*u,cx-108*u,y1-36*u,6*u);thick(cx+118*u,y1-2*u,cx+108*u,y1-36*u,6*u);
     thick(L0+2*u,y0,L0+2*u,y0+34*u,4*u);}
    {const float* v=drone::velocity;wchar_t a[32],b[32];
     float agl=drone::agl,vs=v[1],hs=hypotf(v[0],v[2]),dist=hypotf(drone::eye[0]-home[0],drone::eye[2]-home[2]);
     float lw=(cx-124*u-L0-20*u)/4,x=L0+22*u;
     if(agl>=0)swprintf(a,32,agl<100?(drone::aglEst?L"~%.1f":L"%.1f"):(drone::aglEst?L"~%.0f":L"%.0f"),agl);else wcscpy(a,L"--");
     cell(x,y0,u,0,L"ALT",a,L"m",agl>=0&&agl<1.f&&vs<-1.f);
     col(1,1,1,.2f);thick(x+lw-14*u,y0+14*u,x+lw-20*u,y1-14*u,1.2f*u);x+=lw;
     swprintf(a,32,L"%.1f",hs*3.6f);cell(x,y0,u,1,L"SPD",a,L"km/h");
     col(1,1,1,.2f);thick(x+lw-14*u,y0+14*u,x+lw-20*u,y1-14*u,1.2f*u);x+=lw;
     swprintf(a,32,L"%+.1f",fabsf(vs)<.05f?0.f:vs);cell(x,y0,u,2,L"V.SPD",a,L"m/s");
     col(1,1,1,.2f);thick(x+lw-14*u,y0+14*u,x+lw-20*u,y1-14*u,1.2f*u);x+=lw;
     swprintf(a,32,dist<100?L"%.1f":L"%.0f",dist);cell(x,y0,u,3,L"HOME",a,L"m");
     float rw=(R0-(cx+124*u)-20*u)/5;x=cx+124*u+18*u;
     swprintf(a,32,L"%.1f",acro::thrustG);cell(x,y0,u,4,L"G-FORCE",a,L"g");
     col(1,1,1,.2f);thick(x+rw-14*u,y0+14*u,x+rw-20*u,y1-14*u,1.2f*u);x+=rw;
     swprintf(a,32,L"%.0f",acro::throttle*100);cell(x,y0,u,5,L"THR",a,L"%");
     col(1,1,1,.2f);thick(x+rw-14*u,y0+14*u,x+rw-20*u,y1-14*u,1.2f*u);x+=rw;
     swprintf(b,32,L"%+.0f°",roundf(acro::rollAngle()*57.3f)+0.f);cell(x,y0,u,6,L"ROLL",b,L"");
     col(1,1,1,.2f);thick(x+rw-14*u,y0+14*u,x+rw-20*u,y1-14*u,1.2f*u);x+=rw;
     swprintf(b,32,L"%+.0f°",roundf(-acro::pitchAngle()*57.3f)+0.f);cell(x,y0,u,7,L"PITCH",b,L"");
     col(1,1,1,.2f);thick(x+rw-14*u,y0+14*u,x+rw-20*u,y1-14*u,1.2f*u);x+=rw;
     swprintf(b,32,L"%.0f°",tune::g("uptilt"));cell(x,y0,u,8,L"CAM",b,L"");}
    // ---- mode pill ----
    {static const wchar_t* m[]={L"",L"ACRO",L"ANGLE",L"HORIZON",L"TRAINER"};const wchar_t* s=m[std::clamp(tune::fmode,1,4)];
     float h=44*u,tw=width(s,28*u),w=tw+h*1.2f,px=74*u,py=y0-h-14*u;
     col(.06f,.08f,.1f,panelA+.1f);roundRect(px,py,px+w,py+h,h/2,true);
     col(OR,OG,OB,1);roundRect(px,py,px+w,py+h,h/2,false,2.6f*u);
     thick(px-30*u,py+h-4*u,px-20*u,py+4*u,5*u);thick(px-16*u,py+h-4*u,px-6*u,py+4*u,5*u);
     text(s,px+(w-tw)/2-2*u,py+h/2-17*u,28*u,1,1,1);}   // centred (minus the italic lean)
    // ---- control help: a full-width strip under the bar, in the bar's style ----
    {auto list=hud::hints();
     float sy0=y1+8*u,sy1=y1+42*u,avail=R0-L0-60*u,ks=16*u,ls=19*u;   // under the bar
     auto natural=[&](float k){float t=0;for(auto& h:list)t+=width(h.key,ks*k)+14*u*k+8*u*k+width(h.label.c_str(),ls*k);return t;};
     float k=1,nat=natural(1),minGap=22*u;
     if(nat+minGap*(list.size()-1)>avail){k=std::max(.7f,(avail-minGap*(list.size()-1))/nat);nat=natural(k);}
     float gap=list.size()>1?std::min(70*u,(avail-nat)/(list.size()-1)):0,tot=nat+gap*(list.size()-1);
     col(.06f,.08f,.1f,panelA-.12f);quad(L0,sy0,R0,sy0,R0,sy1,L0,sy1);
     col(1,1,1,.14f);thick(L0,sy0,R0,sy0,1.2f*u);
     float x=cx-tot/2,ty=(sy0+sy1)/2;
     for(auto& h:list){float kw=width(h.key,ks*k)+14*u*k;
        col(1,1,1,.85f);roundRect(x,ty-12*u*k,x+kw,ty+12*u*k,4*u*k,false,1.5f*u);
        text(h.key,x+7*u*k,ty-10*u*k,ks*k,1,1,1,1,false);
        COLORREF c=h.col;float cr=c?GetRValue(c)/255.f:1,cg=c?GetGValue(c)/255.f:1,cb=c?GetBValue(c)/255.f:1;
        float lw=text(h.label.c_str(),x+kw+8*u*k,ty-12*u*k,ls*k,cr,cg,cb,.92f);
        x+=kw+8*u*k+lw+gap;}}
    glDisable(GL_TEXTURE_2D);
}
}
