// Native Alpha 7.2 lighting contract. Linear authored colours, model-relative rig,
// flat face-centre highlights, display-sRGB output; no exposure or tone mapping.
const norm=v=>{const l=Math.hypot(...v)||1;return v.map(x=>x/l)},dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
export const linearToDisplay=x=>{x=Math.max(0,Math.min(1,x));return x<=.0031308?12.92*x:1.055*Math.pow(x,1/2.4)-.055};
export function shade(base,normal,view,spec,shin,emissive=false){
 if(emissive)return base.map(linearToDisplay);
 const n=norm(normal),v=norm(view),l=norm([.35,.85,.4]),h=norm(l.map((x,i)=>x+v[i])),ndl=Math.max(0,dot(n,l)),ndh=Math.max(0,dot(n,h)),ndv=Math.max(0,dot(n,v)),f=n[1]*.5+.5;
 const sky=[.8,.86,.94],ground=[.48,.5,.53],sun=[1,.97,.92],sp=spec*.25*Math.pow(ndh,shin)*(ndl>0?1:0),rim=Math.pow(1-ndv,3)*(.05+.12*spec);
 return base.map((b,i)=>linearToDisplay(b*((ground[i]+(sky[i]-ground[i])*f)*.72+sun[i]*ndl*.8)+sun[i]*sp+sky[i]*rim));
}
export const nativeFragmentShader=`uniform vec3 base;uniform float specK;uniform float shin;uniform float alpha;uniform float emissive;uniform vec3 eye;varying vec3 N;varying vec3 W;
vec3 displayRGB(vec3 x){x=clamp(x,0.,1.);return mix(1.055*pow(x,vec3(1./2.4))-.055,12.92*x,step(x,vec3(.0031308)));}
void main(){vec3 n=normalize(N),L=normalize(vec3(.35,.85,.4)),V=normalize(eye-W),H=normalize(L+V);float ndl=max(0.,dot(n,L)),ndh=max(0.,dot(n,H)),ndv=max(0.,dot(n,V));vec3 sky=vec3(.8,.86,.94),gnd=vec3(.48,.5,.53),sun=vec3(1.,.97,.92);float sp=specK*.25*pow(ndh,shin)*step(.00000001,ndl),rim=pow(1.-ndv,3.)*(.05+.12*specK);vec3 c=base*(mix(gnd,sky,n.y*.5+.5)*.72+sun*ndl*.8)+sun*sp+sky*rim;if(emissive>.5)c=base;gl_FragColor=vec4(displayRGB(c),alpha);}`;
