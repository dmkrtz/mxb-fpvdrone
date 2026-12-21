// Included inside namespace model; uses the shared native lighting and OpenGL sink.
static void parametricDraw(const parametric::Model&m,parametric::Vec eye={1000,700,1200}){
    // glColor receives display-sRGB; prevent a second transfer on modern game contexts.
    const char*version=reinterpret_cast<const char*>(glGetString(GL_VERSION));const char*extensions=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    const bool srgbSupported=(version&&version[0]>='3')||(extensions&&std::strstr(extensions,"GL_EXT_framebuffer_sRGB"));
    const bool srgb=srgbSupported&&glIsEnabled(0x8DB9);if(srgb)glDisable(0x8DB9);
    const float keepScale=S;S=1.f; // parametric files are authored in real millimetres, no implicit v1 enlargement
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
    if(srgb)glEnable(0x8DB9);
    alpha=1;S=keepScale;glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);
}
