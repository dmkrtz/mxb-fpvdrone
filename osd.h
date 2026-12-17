#pragma once
// Pilot OSD for Acro / Angle / Horizon / Trainer, in the style of a DJI goggle view:
// bold italic white numbers with a soft shadow straight on the picture (no panels),
// bottom left height / distance with their speeds above, bottom right throttle,
// tilt and camera angle; a thin centre cross and the horizon line (first person).
// Text from a glyph atlas built once with GDI; per frame only a few hundred quads.
namespace osd {
static GLuint tex;static float adv[97];static const int CW=64,CH=72,COLS=16,AW=1024,AH=512;
static float home[3];static bool haveHome;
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
static float width(const wchar_t* s,float px){float w=0,k=px/52.f;for(;*s;s++)w+=adv[slot(*s)]*k;return w;}
// x, y: left end of the baseline box top; px: font size in pixels
static float text(const wchar_t* s,float x,float y,float px,float r,float g,float b,float a=1){
    float k=px/52.f;
    for(int pass=0;pass<2;pass++){
        float o=pass?0:std::max(1.5f,px*.05f),cx=x+o;
        if(pass)glColor4f(r,g,b,a);else glColor4f(0,0,0,.55f*a);
        glBegin(GL_QUADS);
        for(const wchar_t* p=s;*p;p++){int i=slot(*p);float u0=float((i%COLS)*CW)/AW,v0=float((i/COLS)*CH)/AH,u1=u0+float(CW)/AW,v1=v0+float(CH)/AH;
            float x0=cx-8*k,y0=y+o-4*k,x1=x0+CW*k,y1=y0+CH*k;
            glTexCoord2f(u0,v0);glVertex2f(x0,y0);glTexCoord2f(u1,v0);glVertex2f(x1,y0);
            glTexCoord2f(u1,v1);glVertex2f(x1,y1);glTexCoord2f(u0,v1);glVertex2f(x0,y1);
            cx+=adv[i]*k;}
        glEnd();
    }
    return width(s,px);
}
// One readout: small line above, big prefix letter + value below.
static float item(float x,float y,float u,const wchar_t* top,const wchar_t* pre,const wchar_t* val,bool warn=false){
    float r=1,g=warn?.25f:1,b=warn?.25f:1;
    text(top,x+(pre[0]?34*u:0),y,24*u,r,g,b,.92f);
    float w=0;if(pre[0]){w+=text(pre,x,y+26*u,38*u,r,g,b)+10*u;}
    w+=text(val,x+w,y+26*u,38*u,r,g,b);
    return std::max(w,width(top,24*u)+(pre[0]?34*u:0));
}
static void line(float x0,float y0,float x1,float y1){glVertex2f(x0,y0);glVertex2f(x1,y1);}
static void draw(const GLint* vp){
    if(!acro::active||!tune::osdOn||!drone::enabled){haveHome=false;return;}
    if(!haveHome||acro::resting){memcpy(home,drone::eye,12);haveHome=true;}   // home = where it last took off
    if(!tex)build();if(!tex)return;
    float W=float(vp[2]),Hh=float(vp[3]),u=Hh/1080.f;
    glViewport(vp[0],vp[1],vp[2],vp[3]);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,Hh,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    // Centre cross and horizon (first person only: the chase view is level anyway).
    if(!drone::thirdPerson){
        glDisable(GL_TEXTURE_2D);glEnable(GL_LINE_SMOOTH);
        float cx=W/2,cy=Hh/2,s=14*u;
        glLineWidth(std::max(1.f,1.6f*u));glColor4f(1,1,1,.85f);
        glBegin(GL_LINES);line(cx-s,cy,cx-4*u,cy);line(cx+4*u,cy,cx+s,cy);line(cx,cy-s,cx,cy-4*u);line(cx,cy+4*u,cx,cy+s);glEnd();
        auto& F=*H->frame3d;
        float x[3],y[3],z[3];acro::camera(x,y,z);
        float fl=hypotf(z[0],z[2]);
        if(F.haveProj&&F.proj[0]>0&&fl>.05f){
            float f[3]={z[0]/fl,0,z[2]/fl},rt[3]={f[2],0,-f[0]};
            auto proj=[&](float t,float* o){float d[3];for(int i=0;i<3;i++)d[i]=f[i]*cosf(t)+rt[i]*sinf(t);
                float dz=acro::dot(d,z);if(dz<.05f)return false;
                o[0]=(1+F.proj[0]*acro::dot(d,x)/dz)*W/2;o[1]=(1-F.proj[5]*acro::dot(d,y)/dz)*Hh/2;return true;};
            float a[2],b[2];
            if(proj(-.3f,a)&&proj(.3f,b)){
                float dx=b[0]-a[0],dy=b[1]-a[1],l=hypotf(dx,dy);
                if(l>1){dx/=l;dy/=l;
                    // closest point of the line to the centre: leave a gap there
                    float t0=(cx-a[0])*dx+(cy-a[1])*dy,px=a[0]+dx*t0,py=a[1]+dy*t0,R=W+Hh,gp=70*u,len=220*u;
                    glColor4f(1,1,1,.55f);glLineWidth(std::max(1.f,1.4f*u));
                    glBegin(GL_LINES);line(px-dx*len,py-dy*len,px-dx*gp,py-dy*gp);line(px+dx*gp,py+dy*gp,px+dx*len,py+dy*len);glEnd();
                    (void)R;}
            }
        }
        glDisable(GL_LINE_SMOOTH);glLineWidth(1);
    }
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,tex);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    const float* v=drone::velocity;wchar_t a[48],b[48];
    float vs=v[1],hs=hypotf(v[0],v[2]),agl=drone::agl;
    float dist=hypotf(drone::eye[0]-home[0],drone::eye[2]-home[2]);
    float y0=Hh-195*u,xl=46*u;   // above the control row (and clear of the game's gear box)
    // Mode badge
    {static const wchar_t* m[]={L"",L"ACRO",L"ANGLE",L"HORIZON",L"TRAINER"};const wchar_t* s=m[std::clamp(tune::fmode,1,4)];
     float w=width(s,30*u)+28*u;glDisable(GL_TEXTURE_2D);glColor4f(1,1,1,.95f);
     glBegin(GL_QUADS);glVertex2f(xl,y0+14*u);glVertex2f(xl+w,y0+14*u);glVertex2f(xl+w-8*u,y0+76*u);glVertex2f(xl-8*u,y0+76*u);glEnd();
     glEnable(GL_TEXTURE_2D);text(s,xl+10*u,y0+24*u,30*u,.08f,.09f,.11f);
     // (text() draws a black shadow first: harmless on the white badge)
     xl+=w+40*u;}
    swprintf(a,48,L"%+.1fm/s",vs);
    if(agl>=0)swprintf(b,48,agl<10?(drone::aglEst?L"~%.1fm":L"%.1fm"):(drone::aglEst?L"~%.0fm":L"%.0fm"),agl);else wcscpy(b,L"--");
    xl+=item(xl,y0,u,a,L"H",b,agl>=0&&agl<1.f&&vs<-1.f)+50*u;
    swprintf(a,48,L"%.0fkm/h",hs*3.6f);swprintf(b,48,dist<100?L"%.1fm":L"%.0fm",dist);
    item(xl,y0,u,a,L"D",b);
    // right side: throttle, attitude, camera
    float xr=W-46*u;wchar_t c[48];
    swprintf(a,48,L"CAM");swprintf(b,48,L"%.0f°",tune::g("uptilt"));
    {float w=std::max(width(b,38*u),width(a,24*u));xr-=w;item(xr,y0,u,a,L"",b);xr-=50*u;}
    swprintf(a,48,L"R %+.0f°",roundf(acro::rollAngle()*57.3f)+0.f);swprintf(c,48,L"%+.0f°",roundf(-acro::pitchAngle()*57.3f)+0.f);
    {float w=std::max(width(c,38*u)+width(L"P",38*u)+10*u,width(a,24*u)+34*u);xr-=w;item(xr,y0,u,a,L"P",c);xr-=50*u;}
    swprintf(a,48,L"%.1fg",acro::thrustG);swprintf(c,48,L"%.0f%%",acro::throttle*100);
    {float w=std::max(width(c,38*u)+width(L"T",38*u)+10*u,width(a,24*u)+34*u);xr-=w;item(xr,y0,u,a,L"T",c);}
    // status in the middle, like the goggles' warnings
    const wchar_t* st=!acro::armed?L"MOTORS OFF  -  throttle up to arm":acro::leveling?L"HOVER":tune::altHold?L"ALT HOLD":nullptr;
    if(st){float w=width(st,30*u);bool red=!acro::armed;text(st,(W-w)/2,Hh*.64f,30*u,1,red?.3f:1,red?.3f:1);}
    // Mode tip for 8 s after the start or a mode change
    {static int lm=-1;static ULONGLONG until;ULONGLONG now=GetTickCount64();
     if(lm!=tune::fmode)until=now+8000;lm=tune::fmode;
     static const wchar_t* tip[]={L"",L"ACRO: stick = rotation speed, let go = it keeps its angle. L1+R1 = hover",
        L"ANGLE: stick = tilt, let go = it levels itself",L"HORIZON: levels itself, full stick flips",
        L"TRAINER: stick = rotation speed, tilt limited, no flips. L1+R1 = hover"};
     if(now<until){const wchar_t* t=tip[std::clamp(tune::fmode,1,4)];float a=std::min(1.f,(until-now)/1000.f);
        text(t,(W-width(t,26*u))/2,Hh*.70f,26*u,1,1,1,a);}}
    // Control help: always on, in the OSD style - white key badges, italic labels, no panel.
    {auto list=hud::hints();
     const float ks=19*u,ls=23*u,gap=30*u,maxW=W*.56f;
     std::vector<float> wi;for(auto& h:list){float kw=width(h.key,ks)+16*u;wi.push_back(kw+8*u+width(h.label.c_str(),ls));}
     std::vector<std::pair<size_t,size_t>> rows;size_t st0=0;float w=0;
     for(size_t i=0;i<list.size();i++){float add=wi[i]+(i>st0?gap:0);if(i>st0&&w+add>maxW){rows.push_back({st0,i});st0=i;w=wi[i];}else w+=add;}
     if(!list.empty())rows.push_back({st0,list.size()});
     float ry=Hh-(rows.size()*34.f+18)*u;
     for(auto& r:rows){
        float rw=0;for(size_t i=r.first;i<r.second;i++)rw+=wi[i]+(i>r.first?gap:0);
        float x=(W-rw)/2;
        for(size_t i=r.first;i<r.second;i++){auto& h=list[i];float kw=width(h.key,ks)+16*u;
            glDisable(GL_TEXTURE_2D);glColor4f(1,1,1,.92f);
            glBegin(GL_QUADS);glVertex2f(x+4*u,ry+2*u);glVertex2f(x+kw+4*u,ry+2*u);glVertex2f(x+kw-2*u,ry+28*u);glVertex2f(x-2*u,ry+28*u);glEnd();
            glEnable(GL_TEXTURE_2D);
            text(h.key,x+8*u,ry+4*u,ks,.08f,.09f,.11f);
            COLORREF c=h.col;float cr=c?GetRValue(c)/255.f:1,cg=c?GetGValue(c)/255.f:1,cb=c?GetBValue(c)/255.f:1;
            text(h.label.c_str(),x+kw+8*u,ry,ls,cr,cg,cb);
            x+=wi[i]+gap;}
        ry+=34*u;}}
    glDisable(GL_TEXTURE_2D);
}
}
