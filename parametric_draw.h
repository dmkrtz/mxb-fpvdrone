// Included inside namespace model; uses the shared native lighting and OpenGL sink.
// The glow of a lit LED: a soft additive halo (sprites facing the camera, depth-tested so a body in front hides it), so it reads as light and not only as a
// coloured dot. For every kind of drone: Studio models, older Studio files and the built-in quad. F8 > Drone design > LED glow: size / strength in percent (0 = off).
static float haloSize,haloStrength;
static bool haloBegin(){
    haloSize=std::clamp(tune::g("glow_size")*.01f,0.f,3.f);haloStrength=std::clamp(tune::g("glow_str")*.01f,0.f,2.f);
    if(haloSize<=.01f||haloStrength<=.01f)return false;
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_TEXTURE_2D);return true;
}
// Lit LEDs are noted while the parts are drawn (lamp: middle in the axes in use then, radius in metres, colour as shown on the screen, level 0..1 of the
// pulse) and get their halo at the end, over everything else (lamps).
struct Lamp{float c[3],r,col[3],level;};static std::vector<Lamp> lampList;
static void lamp(float x,float y,float z,float r,float cr,float cg,float cb,float level=1){
    if(lampList.size()>=256)return;Lamp l{{},r*S,{cr,cg,cb},level};for(int a=0;a<3;a++)l.c[a]=O[a]+(U[0][a]*x+U[1][a]*y+U[2][a]*z)*S;lampList.push_back(l);}
static void halo(const Lamp& lamp){
    const float r=lamp.r,cr=lamp.col[0],cg=lamp.col[1],cb=lamp.col[2];
    float c[3],to[3];for(int a=0;a<3;a++){c[a]=lamp.c[a];to[a]=nativeEyeWorld[a]-c[a];}
    const float dist=std::sqrt(to[0]*to[0]+to[1]*to[1]+to[2]*to[2]);if(dist<1e-3f)return;for(float&t:to)t/=dist;
    const float front=std::min(r*1.15f,dist*.3f);for(int a=0;a<3;a++)c[a]+=to[a]*front;   // just in front of the LED: its own housing does not cover the glow
    float rt[3]={to[2],0.f,-to[0]};float l=std::sqrt(rt[0]*rt[0]+rt[2]*rt[2]);if(l<1e-4f){rt[0]=1;rt[2]=0;l=1;}for(float&t:rt)t/=l;
    const float up[3]={to[1]*rt[2]-to[2]*rt[1],to[2]*rt[0]-to[0]*rt[2],to[0]*rt[1]-to[1]*rt[0]};
    const float rad[2]={std::max(.009f,r*3.2f),std::max(.024f,r*8.f)},alphas[2]={.75f,.28f};
    for(int k=0;k<2;k++){const float R=rad[k]*haloSize;
        glBegin(GL_TRIANGLE_FAN);glColor4f(std::min(1.f,cr*.6f+.4f),std::min(1.f,cg*.6f+.4f),std::min(1.f,cb*.6f+.4f),std::min(1.f,alphas[k]*haloStrength*lamp.level));glVertex3f(c[0],c[1],c[2]);
        glColor4f(cr,cg,cb,0.f);
        for(int i=0;i<=24;i++){const float t=i*6.2831853f/24,cs=std::cos(t)*R,sn=std::sin(t)*R;glVertex3f(c[0]+rt[0]*cs+up[0]*sn,c[1]+rt[1]*cs+up[1]*sn,c[2]+rt[2]*cs+up[2]*sn);}
        glEnd();}
}
static void lamps(){
    if(!lampList.empty()&&haloBegin()){for(auto& l:lampList)halo(l);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);}
    lampList.clear();
}
// Main menu: MXB-UI blurs the background by the depth image. The see-through bands leave no depth, so it would take them for background and smear them:
// drawMenu asks for a depth-only pass of the bands after everything else.
static bool bandDepth;
static void depthOnly(bool on){const auto c=on?GL_FALSE:GL_TRUE;glColorMask(c,c,c,c);glDepthMask(on?GL_TRUE:GL_FALSE);}
static constexpr float TIP_RING=.35f;   // opacity of the coloured tips' band at full speed
static void parametricDraw(const parametric::Model&m,parametric::Vec eye={1000,700,1200}){
    // glColor receives display-sRGB; prevent a second transfer on modern game contexts.
    const char*version=reinterpret_cast<const char*>(glGetString(GL_VERSION));const char*extensions=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    const bool srgbSupported=(version&&version[0]>='3')||(extensions&&std::strstr(extensions,"GL_EXT_framebuffer_sRGB"));
    const bool srgb=srgbSupported&&glIsEnabled(0x8DB9);if(srgb)glDisable(0x8DB9);
    const float keepScale=S;S=sizeMul; // parametric files are authored in real millimetres, no implicit v1 enlargement
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_TEXTURE_2D);glDisable(GL_CULL_FACE);
    static ULONGLONG previous=0;static float spin=0,rpm=0;
    ULONGLONG now=GetTickCount64();float dt=previous?std::min(.05f,float(now-previous)*.001f):0.f;previous=now;
    float target=acro::active&&!acro::armed?0.f:1.f;rpm+=(target-rpm)*(1-std::exp(-dt*5.f));spin=std::fmod(spin+rpm*dt*35.f,6.2831853f);
    const auto transforms=parametric::matrices(m,spin,camTilt,camPan);
    auto visible=[&](size_t i){int p=int(i);while(p>=0){if(!m.nodes[p].visible)return false;p=m.nodes[p].parent;}return true;};
    auto band=[&](const parametric::Node&node){const double n0=node.ringIn,n1=node.ringOut;
        glBegin(GL_TRIANGLES);for(int k=0;k<48;k++){double a=k*2*parametric::PI/48,b=(k+1)*2*parametric::PI/48;
            const parametric::Vec q[4]={{n0*std::cos(a),node.ringY,n0*std::sin(a)},{n1*std::cos(a),node.ringY,n1*std::sin(a)},{n1*std::cos(b),node.ringY,n1*std::sin(b)},{n0*std::cos(b),node.ringY,n0*std::sin(b)}};
            for(int j:{0,1,2,0,2,3}){auto w=transforms[node.parent].point(q[j]);vtx(float(w.x)*.001f,float(w.y)*.001f,float(w.z)*.001f);}}glEnd();};
    for(int pass=0;pass<2;pass++){
        if(pass){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);}else glDisable(GL_BLEND);
        for(size_t i=0;i<m.nodes.size();i++){const auto&node=m.nodes[i];if(node.mesh.empty()||!visible(i))continue;bool rotor=node.animation==parametric::Node::Rotor;bool translucent=node.material.alpha<1||((rotor||node.tip)&&rpm>.01f);if(translucent!=(pass==1))continue;
            const auto base=node.material.emissive ? node.color*node.led.level(now) : node.color;
            alpha=float(node.material.alpha)*(rotor?1-rpm*.88f:node.tip?1-rpm:1.f);mat(float(base.x),float(base.y),float(base.z),float(node.material.spec),float(node.material.shin));
            if(node.tip&&rpm>.01f&&node.ringOut>0){   // turning: the eye sees the band the coloured tips sweep, not the tips (same width and opacity in the Studio)
                glColor4f(float(parametric::displayRGB(base.x)),float(parametric::displayRGB(base.y)),float(parametric::displayRGB(base.z)),TIP_RING*rpm);band(node);}
            if(node.tip&&alpha<.01f)continue;
            glBegin(GL_TRIANGLES);for(size_t v=0;v+2<node.mesh.size();v+=3){
                auto normal=transforms[i].normal(node.mesh[v].n),center=transforms[i].point((node.mesh[v].p+node.mesh[v+1].p+node.mesh[v+2].p)*(1./3));
                auto color=parametric::shade(base,normal,eye-center,node.material);glColor4f(float(color.x),float(color.y),float(color.z),alpha);
                for(int k=0;k<3;k++){auto p=transforms[i].point(node.mesh[v+k].p);vtx(float(p.x)*.001f,float(p.y)*.001f,float(p.z)*.001f);}}glEnd();
            if(rotor&&rpm>.01f){double radius=node.params.get("radius");alpha=.13f*rpm;glColor4f(float(parametric::displayRGB(base.x)),float(parametric::displayRGB(base.y)),float(parametric::displayRGB(base.z)),alpha);glBegin(GL_TRIANGLES);for(int k=0;k<24;k++){double a=k*2*parametric::PI/24,b=(k+1)*2*parametric::PI/24;for(auto p:{parametric::Vec{0,0,0},parametric::Vec{radius*std::cos(b),0,radius*std::sin(b)},parametric::Vec{radius*std::cos(a),0,radius*std::sin(a)}}){auto w=transforms[i].point(p);vtx(float(w.x)*.001f,float(w.y)*.001f,float(w.z)*.001f);}}glEnd();}
        }
    }
    // alpha.7.2-led.19: lit emissive parts shine (halo above). Strength follows the LED pulse.
    {
        for(size_t i=0;i<m.nodes.size();i++){const auto&node=m.nodes[i];
            if(!node.material.emissive||node.mesh.empty()||!visible(i))continue;
            const double lvl=node.led.level(now);if(lvl<.02)continue;
            parametric::Vec c{0,0,0};size_t n=node.mesh.size();
            for(size_t v=0;v<n;v++)c=c+transforms[i].point(node.mesh[v].p);c=c*(1./double(n));
            double r=0;for(size_t v=0;v<n;v++){auto d=transforms[i].point(node.mesh[v].p)-c;r=std::max(r,std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z));}
            lamp(float(c.x)*.001f,float(c.y)*.001f,float(c.z)*.001f,float(std::min(r,25.0))*.001f,
                 float(parametric::displayRGB(node.color.x)),float(parametric::displayRGB(node.color.y)),float(parametric::displayRGB(node.color.z)),float(lvl));
        }
        lamps();
    }
    if(bandDepth&&rpm>.3f){depthOnly(true);for(size_t i=0;i<m.nodes.size();i++)if(m.nodes[i].tip&&m.nodes[i].ringOut>0&&visible(i))band(m.nodes[i]);depthOnly(false);}
    if(srgb)glEnable(0x8DB9);
    alpha=1;S=keepScale;glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);
}
