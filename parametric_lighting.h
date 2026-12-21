#pragma once
#include "parametric_geometry.h"
namespace parametric {
inline double displayRGB(double x){x=std::max(0.,std::min(1.,x));return x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055;}
inline Vec shade(Vec base,Vec normal,Vec view,const Material&m){
 if(m.emissive)return{displayRGB(base.x),displayRGB(base.y),displayRGB(base.z)};
 Vec n=norm(normal),v=norm(view),l=norm({.35,.85,.4}),h=norm(l+v);
 double ndl=std::max(0.,dot(n,l)),ndh=std::max(0.,dot(n,h)),ndv=std::max(0.,dot(n,v)),f=n.y*.5+.5;
 const double sky[3]={.8,.86,.94},ground[3]={.48,.5,.53},sun[3]={1,.97,.92},b[3]={base.x,base.y,base.z};double out[3];
 double sp=m.spec*.25*std::pow(ndh,m.shin)*(ndl>0?1:0),rim=std::pow(1-ndv,3)*(.05+.12*m.spec);
 for(int i=0;i<3;i++)out[i]=displayRGB(b[i]*((ground[i]+(sky[i]-ground[i])*f)*.72+sun[i]*ndl*.8)+sun[i]*sp+sky[i]*rim);
 return{out[0],out[1],out[2]};
}
}
