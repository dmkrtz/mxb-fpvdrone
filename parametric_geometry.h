#pragma once
// Renderer-independent parametric geometry, matching Studio geometry.js v1.
#include <array>
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <stdexcept>
namespace parametric {
constexpr double PI=3.14159265358979323846;
struct Vec{double x=0,y=0,z=0;Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}Vec operator*(double s)const{return{x*s,y*s,z*s};}};
inline double dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}inline Vec cross(Vec a,Vec b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}inline double length(Vec a){return std::sqrt(dot(a,a));}inline Vec norm(Vec a){double l=length(a);return a*(1/(l?l:1));}
struct Vertex{Vec p,n;};struct Section{double z=0,width=0,height=0,y=0,x=0,top=0,bottom=0,roundness=0;};
struct Params{std::unordered_map<std::string,double> scalars;Vec start,end;std::vector<Section> sections;double get(const char* k)const{auto p=scalars.find(k);if(p==scalars.end())throw std::runtime_error(std::string("Missing parameter: ")+k);return p->second;}};
using Ring=std::vector<Vec>;using Mesh=std::vector<Vertex>;
struct Sink{Mesh out;void tri(Vec a,Vec b,Vec c){Vec k=cross(b-a,c-a);if(length(k)<1e-8)return;if(out.size()>=60000)throw std::runtime_error("Primitive triangle limit");Vec n=norm(k);out.push_back({a,n});out.push_back({b,n});out.push_back({c,n});}void quad(Vec a,Vec b,Vec c,Vec d){tri(a,b,c);tri(a,c,d);}
void loft(const std::vector<Ring>& rings){if(rings.size()<2)return;size_t n=rings[0].size();for(size_t i=1;i<rings.size();i++)for(size_t j=0;j<n;j++){size_t k=(j+1)%n;quad(rings[i-1][j],rings[i-1][k],rings[i][k],rings[i][j]);}for(size_t j=1;j+1<n;j++){tri(rings.front()[0],rings.front()[j+1],rings.front()[j]);tri(rings.back()[0],rings.back()[j],rings.back()[j+1]);}}
};
inline Ring section(const Section&s,int segments){double w=s.width/2,h=s.height/2,t=std::min({s.top,w,h}),b=std::min({s.bottom,w,h});std::array<std::array<double,2>,8> points={{{-w+b,-h},{w-b,-h},{w,-h+b},{w,h-t},{w-t,h},{-w+t,h},{-w,h-t},{-w,-h+b}}};Ring out;for(int i=0;i<8;i++)for(int j=0;j<segments;j++){double f=double(j)/segments,x=points[i][0]+(points[(i+1)%8][0]-points[i][0])*f,y=points[i][1]+(points[(i+1)%8][1]-points[i][1])*f;if(s.roundness){double a=std::atan2(y/h,x/w),q=s.roundness;x=x*(1-q)+std::cos(a)*w*q;y=y*(1-q)+std::sin(a)*h*q;}out.push_back({x+s.x,y+s.y,s.z});}return out;}
inline Ring rect(double w,double h,double z,double cy=0){return{{-w/2,-h/2+cy,z},{w/2,-h/2+cy,z},{w/2,h/2+cy,z},{-w/2,h/2+cy,z}};}
inline Mesh generate(const std::string& kind,const Params&p){Sink g;auto v=[&](const char*k){return p.get(k);};
if(kind=="box"||kind=="taperedBox"||kind=="wedge"){double w=v("width"),h=v("height"),l=v("length"),fw=kind=="taperedBox"?v("frontWidth"):w,fh=kind=="box"?h:v("frontHeight");g.loft({rect(w,h,-l/2),rect(fw,fh,l/2,kind=="wedge"?-(h-fh)/2:0)});}
else if(kind=="profileHull"){std::vector<Ring> rings;for(const auto&s:p.sections)rings.push_back(section(s,int(v("segments"))));g.loft(rings);}
else if(kind=="beveledBox"||kind=="roundedBox"||kind=="capsule"){double w=v("width"),h=v("height"),l=v("length"),B=std::min({kind=="capsule"?w/2:v("bevel"),w/2-.01,h/2-.01,l/2-.01});int n=int(v("segments"));std::vector<Section> sections;for(int i=0;i<=n;i++){double u=double(i)/n,a=u*PI/2,shrink=kind=="beveledBox"?B*(1-u):B*(1-std::sin(a)),z=-l/2+(kind=="beveledBox"?B*u:B*(1-std::cos(a)));Section s;s.z=z;s.width=w-2*shrink;s.height=h-2*shrink;s.top=s.bottom=std::max(.01,B-shrink);s.roundness=kind=="beveledBox"?0:.22;sections.push_back(s);}int count=int(sections.size());for(int i=count-1;i>=0;i--){Section s=sections[i];s.z=-s.z;sections.push_back(s);}std::vector<Ring> rings;for(auto&s:sections)rings.push_back(section(s,n));g.loft(rings);}
else if(kind=="cylinder"){int n=int(v("segments"));double r0=v("radiusBottom"),r1=v("radiusTop"),h=v("height");auto point=[](double r,double y,double a)->Vec{return{r*std::cos(a),y,r*std::sin(a)};};for(int i=0;i<n;i++){double a=i*2*PI/n,b=(i+1)*2*PI/n;Vec a0=point(r0,-h/2,a),b0=point(r0,-h/2,b),a1=point(r1,h/2,a),b1=point(r1,h/2,b);g.quad(a0,a1,b1,b0);g.tri({0,-h/2,0},a0,b0);g.tri({0,h/2,0},b1,a1);}}
else if(kind=="ring"){double ri=v("innerRadius"),ro=v("outerRadius"),h=v("height"),B=std::min({v("bevel"),(ro-ri)/2,h/2});int n=int(v("segments"));std::vector<std::array<double,2>> profile;if(B>0)profile={{ri+B,-h/2},{ro-B,-h/2},{ro,-h/2+B},{ro,h/2-B},{ro-B,h/2},{ri+B,h/2},{ri,h/2-B},{ri,-h/2+B}};else profile={{ri,-h/2},{ro,-h/2},{ro,h/2},{ri,h/2}};auto point=[](std::array<double,2>p,double a)->Vec{return{p[0]*std::cos(a),p[1],p[0]*std::sin(a)};};for(size_t j=0;j<profile.size();j++)for(int i=0;i<n;i++){double a=i*2*PI/n,b=(i+1)*2*PI/n;auto A=profile[j],B2=profile[(j+1)%profile.size()];g.quad(point(A,a),point(B2,a),point(B2,b),point(A,b));}}
else if(kind=="ellipsoid"){int n=int(v("segments")),r=int(v("rings"));auto point=[&](int i,int j)->Vec{double a=i*PI/r,b=j*2*PI/n;return{v("width")/2*std::sin(a)*std::cos(b),v("height")/2*std::cos(a),v("length")/2*std::sin(a)*std::sin(b)};};for(int i=0;i<r;i++)for(int j=0;j<n;j++)g.quad(point(i,j),point(i,j+1),point(i+1,j+1),point(i+1,j));}
else if(kind=="taperedArm"){Vec D=norm(p.end-p.start),R=std::abs(D.y)>.95?Vec{0,0,1}:Vec{0,1,0},X=norm(cross(R,D)),Y=norm(cross(D,X));double a=v("roll")*PI/180;Vec U=X*std::cos(a)+Y*std::sin(a),V=Y*std::cos(a)-X*std::sin(a);std::vector<Ring> rings;for(int i=0;i<2;i++){Section s;s.width=v(i?"endWidth":"startWidth");s.height=v(i?"endHeight":"startHeight");s.top=s.bottom=v("bevel");Ring r=section(s,int(v("segments")));Vec center=i?p.end:p.start;for(auto&q:r)q=center+U*q.x+V*q.y;rings.push_back(r);}g.loft(rings);}
else if(kind=="legacyArm"){double dx=v("x1")-v("x0"),dz=v("z1")-v("z0"),L=std::hypot(dx,dz);if(L>1e-5){double nx=-dz/L,nz=dx/L,y=v("y"),w0=v("w0"),w1=v("w1"),t=v("thickness");Vec A{v("x0")+nx*w0,y,v("z0")+nz*w0},B{v("x1")+nx*w1,y,v("z1")+nz*w1},C{v("x1")-nx*w1,y,v("z1")-nz*w1},D{v("x0")-nx*w0,y,v("z0")-nz*w0};auto up=[&](Vec p){return p+Vec{0,t,0};};g.quad(up(A),up(B),up(C),up(D));g.quad(D,C,B,A);g.quad(A,B,up(B),up(A));g.quad(D,up(D),up(C),C);}}
else if(kind=="propeller"){double r=v("radius"),c=v("chord"),h=v("thickness");int blades=int(v("blades"));std::array<std::array<double,2>,6> points={{{.07,0},{.35,-c*.45},{.96,-c*.25},{1,0},{.8,c*.6},{.26,c*.7}}};for(int k=0;k<blades;k++){double a=k*2*PI/blades;auto point=[&](int i,double y)->Vec{double x=points[i][0]*r,z=points[i][1]*r;return{x*std::cos(a)-z*std::sin(a),y,x*std::sin(a)+z*std::cos(a)};};for(int i=1;i<5;i++){g.tri(point(0,0),point(i+1,0),point(i,0));g.tri(point(0,-h),point(i,-h),point(i+1,-h));}}}
else throw std::runtime_error("Unsupported parametric primitive: "+kind);
return std::move(g.out);
}
struct Matrix{std::array<double,16>a{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};Vec point(Vec p)const{return{a[0]*p.x+a[4]*p.y+a[8]*p.z+a[12],a[1]*p.x+a[5]*p.y+a[9]*p.z+a[13],a[2]*p.x+a[6]*p.y+a[10]*p.z+a[14]};}Vec normal(Vec n)const{Vec x{a[0],a[1],a[2]},y{a[4],a[5],a[6]},z{a[8],a[9],a[10]};double d=dot(x,cross(y,z));if(std::abs(d)<1e-12)return{};return norm((cross(y,z)*n.x+cross(z,x)*n.y+cross(x,y)*n.z)*(1/d));}};
inline Matrix operator*(const Matrix&l,const Matrix&r){Matrix o;for(int c=0;c<4;c++)for(int row=0;row<4;row++){o.a[c*4+row]=0;for(int k=0;k<4;k++)o.a[c*4+row]+=l.a[k*4+row]*r.a[c*4+k];}return o;}
inline Matrix transform(Vec position,Vec rotation,Vec scale){double x=rotation.x*PI/180,y=rotation.y*PI/180,z=rotation.z*PI/180;Matrix T,X,Y,Z,S;T.a[12]=position.x;T.a[13]=position.y;T.a[14]=position.z;X.a[5]=X.a[10]=std::cos(x);X.a[6]=std::sin(x);X.a[9]=-std::sin(x);Y.a[0]=Y.a[10]=std::cos(y);Y.a[2]=-std::sin(y);Y.a[8]=std::sin(y);Z.a[0]=Z.a[5]=std::cos(z);Z.a[1]=std::sin(z);Z.a[4]=-std::sin(z);S.a[0]=scale.x;S.a[5]=scale.y;S.a[10]=scale.z;return T*X*Y*Z*S;}
struct Material{double spec=.15,shin=16,alpha=1;bool emissive=false;};
struct Led {
    enum Mode { Steady, Blink, Flash, Double } mode=Steady;
    unsigned on=500, pause=500, phase=0;
    double brightness=1;
    double level(unsigned long long ms) const {
        if(mode==Steady) return brightness;
        const unsigned cycle=(mode==Double ? 3 : 1)*on+pause;
        const unsigned t=unsigned((ms%cycle+phase)%cycle);
        return (t<on || (mode==Double && t>=2*on && t<3*on)) ? brightness : 0;
    }
};
struct Node{Led led;std::string id,name,parentId,shape;int parent=-1;Params params;Vec position,rotation,scale{1,1,1},color;Material material;bool visible=true;enum Animation{None,Rotor,Gimbal}animation=None;int direction=1,axis=0;double minimum=-80,maximum=35;Mesh mesh;bool tip=false;double ringIn=0,ringOut=0,ringY=0;};   // tip: a coloured blade tip, turns with its rotor; ring*: the band it sweeps (mm, in the rotor's axes; set on one tip per rotor and colour)
struct Model{std::vector<Node>nodes;size_t triangles=0;double radius=100;Vec center;};
inline std::vector<Matrix> matrices(const Model&m,double spin=0,double cameraTilt=0,double cameraPan=0){std::vector<Matrix> out(m.nodes.size());std::vector<unsigned char>done(m.nodes.size());auto calc=[&](auto&&self,int i)->void{if(done[i])return;const auto&n=m.nodes[i];Vec rotation=n.rotation;if(n.animation==Node::Rotor)rotation.y+=spin*n.direction*180/PI;if(n.animation==Node::Gimbal){double*angle=n.axis==0?&rotation.x:n.axis==1?&rotation.y:&rotation.z;*angle=std::clamp(*angle+(n.axis==0?-cameraTilt:n.axis==1?cameraPan:0),n.minimum,n.maximum);}out[i]=transform(n.position,rotation,n.scale);if(n.parent>=0){self(self,n.parent);out[i]=out[n.parent]*out[i];}done[i]=1;};for(int i=0;i<int(m.nodes.size());i++)calc(calc,i);return out;}
}
