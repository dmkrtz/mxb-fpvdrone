// Included inside namespace model; uses the shared native lighting and OpenGL sink.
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
    for(int pass=0;pass<2;pass++){
        if(pass){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);}else glDisable(GL_BLEND);
        for(size_t i=0;i<m.nodes.size();i++){const auto&node=m.nodes[i];if(node.mesh.empty()||!visible(i))continue;bool rotor=node.animation==parametric::Node::Rotor;bool translucent=node.material.alpha<1||(rotor&&rpm>.01f);if(translucent!=(pass==1))continue;
            const auto base=node.material.emissive ? node.color*node.led.level(now) : node.color;
            alpha=float(node.material.alpha)*(rotor?1-rpm*.88f:1.f);mat(float(base.x),float(base.y),float(base.z),float(node.material.spec),float(node.material.shin));
            glBegin(GL_TRIANGLES);for(size_t v=0;v+2<node.mesh.size();v+=3){
                auto normal=transforms[i].normal(node.mesh[v].n),center=transforms[i].point((node.mesh[v].p+node.mesh[v+1].p+node.mesh[v+2].p)*(1./3));
                auto color=parametric::shade(base,normal,eye-center,node.material);glColor4f(float(color.x),float(color.y),float(color.z),alpha);
                for(int k=0;k<3;k++){auto p=transforms[i].point(node.mesh[v+k].p);vtx(float(p.x)*.001f,float(p.y)*.001f,float(p.z)*.001f);}}glEnd();
            if(rotor&&rpm>.01f){double radius=node.params.get("radius");alpha=.13f*rpm;glColor4f(float(parametric::displayRGB(base.x)),float(parametric::displayRGB(base.y)),float(parametric::displayRGB(base.z)),alpha);glBegin(GL_TRIANGLES);for(int k=0;k<24;k++){double a=k*2*parametric::PI/24,b=(k+1)*2*parametric::PI/24;for(auto p:{parametric::Vec{0,0,0},parametric::Vec{radius*std::cos(b),0,radius*std::sin(b)},parametric::Vec{radius*std::cos(a),0,radius*std::sin(a)}}){auto w=transforms[i].point(p);vtx(float(w.x)*.001f,float(w.y)*.001f,float(w.z)*.001f);}}glEnd();}
        }
    }
    // alpha.7.2-led.19: emissive parts shine - a soft additive halo around each lit LED (camera-facing sprites, depth-tested so a body in front hides it),
    // so a lit LED reads as light and not only as a coloured dot. Intensity follows the LED pulse.
    {
        // billboard axes in world: right = up x toCamera, up' = toCamera x right
        float rt[3]={Vd[2],0.f,-Vd[0]};float rl=std::sqrt(rt[0]*rt[0]+rt[2]*rt[2]);if(rl<1e-4f){rt[0]=1;rt[2]=0;rl=1;}for(float&c:rt)c/=rl;
        float up2[3]={Vd[1]*rt[2]-Vd[2]*rt[1],Vd[2]*rt[0]-Vd[0]*rt[2],Vd[0]*rt[1]-Vd[1]*rt[0]};
        const float gs=std::clamp(tune::g("glow_size")*.01f,0.f,3.f),gk=std::clamp(tune::g("glow_str")*.01f,0.f,2.f);   // F8 > Drone design > LED glow: size / strength in percent (0 = off)
        if(gs>.01f&&gk>.01f){
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_TEXTURE_2D);
        for(size_t i=0;i<m.nodes.size();i++){const auto&node=m.nodes[i];
            if(!node.material.emissive||node.mesh.empty()||!visible(i))continue;
            const double lvl=node.led.level(now);if(lvl<.02)continue;
            parametric::Vec c{0,0,0};size_t n=node.mesh.size();
            for(size_t v=0;v<n;v++)c=c+transforms[i].point(node.mesh[v].p);c=c*(1./double(n));
            double r=0;for(size_t v=0;v<n;v++){auto d=transforms[i].point(node.mesh[v].p)-c;r=std::max(r,std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z));}
            r=std::min(r,25.0);
            // centre in drone-local metres -> world (as vtx does)
            const float x=float(c.x)*.001f,y=float(c.y)*.001f,z=float(c.z)*.001f;
            float W[3];for(int a=0;a<3;a++)W[a]=O[a]+(U[0][a]*x+U[1][a]*y+U[2][a]*z)*S;
            const float cr0=float(parametric::displayRGB(node.color.x)),cg0=float(parametric::displayRGB(node.color.y)),cb0=float(parametric::displayRGB(node.color.z));
            struct L{float rad,alpha;};const L layers[2]={{float(std::max(9.0,r*3.2))*gs*.001f*S,.75f*gk},{float(std::max(24.0,r*8.0))*gs*.001f*S,.28f*gk}};
            for(const L&l:layers){
                glBegin(GL_TRIANGLE_FAN);glColor4f(std::min(1.f,cr0*.6f+.4f),std::min(1.f,cg0*.6f+.4f),std::min(1.f,cb0*.6f+.4f),l.alpha*float(lvl));glVertex3f(W[0],W[1],W[2]);
                glColor4f(cr0,cg0,cb0,0.f);
                for(int k=0;k<=24;k++){float t=k*6.2831853f/24,cs=std::cos(t)*l.rad,sn=std::sin(t)*l.rad;glVertex3f(W[0]+rt[0]*cs+up2[0]*sn,W[1]+rt[1]*cs+up2[1]*sn,W[2]+rt[2]*cs+up2[2]*sn);}
                glEnd();}
        }
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        }
    }
    if(srgb)glEnable(0x8DB9);
    alpha=1;S=keepScale;glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);
}
