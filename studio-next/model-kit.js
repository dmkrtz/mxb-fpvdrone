// Shared building blocks for the photo-referenced Studio models (model-*.js). Millimetres, X right / Y up / Z forward.
export const lerp=(a,b,t)=>a+(b-a)*t;
// smooth Catmull-Rom lookup in a table [[z,...values]]
export function curve(table,z){if(z<=table[0][0])return table[0].slice(1);if(z>=table.at(-1)[0])return table.at(-1).slice(1);
 let i=1;while(table[i][0]<z)i++;const a=table[Math.max(0,i-2)],b=table[i-1],c=table[i],d=table[Math.min(table.length-1,i+1)],h=c[0]-b[0],t=(z-b[0])/h;
 return b.slice(1).map((v,k)=>{const j=k+1,m0=(c[j]-a[j])/(c[0]-a[0])*h,m1=(d[j]-b[j])/(d[0]-b[0])*h,t2=t*t,t3=t2*t;return (2*t3-3*t2+1)*v+(t3-2*t2+t)*m0+(-2*t3+3*t2)*c[j]+(t3-t2)*m1})}
// hull section from top/bottom heights; ct/cb = shoulder chamfers, r = roundness 0..1
export const sec=(z,w,top,bottom,ct=3,cb=3,r=.3,x=0)=>({z,width:w,height:top-bottom,y:(top+bottom)/2,x,top:ct,bottom:cb,roundness:r});
export const segDist=(x,z,a,b)=>{const dx=b[0]-a[0],dz=b[1]-a[1],t=Math.max(0,Math.min(1,((x-a[0])*dx+(z-a[1])*dz)/(dx*dx+dz*dz||1)));return Math.hypot(x-a[0]-t*dx,z-a[1]-t*dz)};
export function createKit({o,doc,node,group}){
 const last=()=>doc.nodes.at(-1),tint=(color,material)=>{const n=last();if(color)n.color=color;if(material)n.material=material;return n.id};
 const hull=(name,sections,{seg=2,role='main',color,mat='mattePlastic',parent=null,pos=[0,0,0],rot=[0,0,0]}={})=>{node(name,'profileHull',{segments:seg,sections},pos,mat,role,parent,rot);return tint(color)};
 // body hull from a table [[z,width,top,bottom,(chamferTop),(chamferBottom)]], resampled into n smooth sections and scaled by the body sliders
 const body=(name,table,{n=14,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength,ct=8,cb=5,r=.25,y0=0,z0=0,x=0,...rest}={})=>{const a=table[0][0],b=table.at(-1)[0],zs=new Set(table.map(q=>q[0]));for(let k=1;zs.size<Math.min(16,n)&&k<200;k++){const s=[...zs].sort((p,q)=>p-q);let g=0,at=0;for(let i=1;i<s.length;i++)if(s[i]-s[i-1]>g){g=s[i]-s[i-1];at=(s[i]+s[i-1])/2}zs.add(at)}
  const rows=[...zs].sort((p,q)=>p-q).map(z=>{const [w,t,bt,c1=ct,c2=cb]=curve(table.map(q=>[q[0],q[1],q[2],q[3],q[4]??ct,q[5]??cb]),z);return sec((z+z0)*L,w*W,y0+(t-y0)*H,y0+(bt-y0)*H,Math.min(c1,w*.45)*Math.min(W,H),Math.min(c2,w*.45)*Math.min(W,H),r,x*W)});return hull(name,rows,rest)};
 const box=(name,size,pos,{role='secondary',color,mat='mattePlastic',parent=null,bevel=0,rot=[0,0,0]}={})=>{node(name,bevel?'beveledBox':'box',{width:size[0],height:size[1],length:size[2],...(bevel?{bevel,segments:1}:{})},pos,mat,role,parent,rot);return tint(color)};
 const soft=(name,size,pos,{role='secondary',color,mat='mattePlastic',parent=null,bevel=3,seg=2,rot=[0,0,0]}={})=>{node(name,'roundedBox',{width:size[0],height:size[1],length:size[2],bevel,segments:seg},pos,mat,role,parent,rot);return tint(color)};
 const cyl=(name,r0,r1,h,pos,{role='motor',color,mat='darkMetal',parent=null,n=20,rot=[0,0,0]}={})=>{node(name,'cylinder',{radiusBottom:r0,radiusTop:r1,height:h,segments:n},pos,mat,role,parent,rot);return tint(color)};
 const disc=(name,r,h,pos,opt={})=>cyl(name,r,r,h,pos,{rot:[90,0,0],...opt}); // axis along Z (faces forward)
 const ring=(name,ri,ro,h,pos,{role='main',color,mat='mattePlastic',parent=null,n=32,bevel=0,rot=[0,0,0]}={})=>{node(name,'ring',{innerRadius:ri,outerRadius:ro,height:h,segments:n,bevel},pos,mat,role,parent,rot);return tint(color)};
 const ball=(name,size,pos,{role='camera',color,mat='mattePlastic',parent=null,n=20,rings=12,rot=[0,0,0]}={})=>{node(name,'ellipsoid',{width:size[0],height:size[1],length:size[2],segments:n,rings},pos,mat,role,parent,rot);return tint(color)};
 // beam with rounded edges between two points; w/h may be [start,end]
 const arm=(name,a,b,w,h,{role='main',color,mat='mattePlastic',parent=null,bevel=.3,seg=1,roll=0}={})=>{const W=Array.isArray(w)?w:[w,w],H=Array.isArray(h)?h:[h,h];node(name,'taperedArm',{start:a,end:b,startWidth:W[0],endWidth:W[1],startHeight:H[0],endHeight:H[1],roll,bevel:Math.min(...W,...H)*bevel,segments:seg},[0,0,0],mat,role,parent);return tint(color)};
 // plate with cut corners lying on top (normal = +Y), optionally pitched
 const plate=(name,w,l,h,pos,{corner=2,pitch=0,role='secondary',color,mat='mattePlastic',parent=null}={})=>{const p=q=>({z:q,width:w,height:l,y:0,x:0,top:corner,bottom:corner,roundness:0});node(name,'profileHull',{segments:1,sections:[p(-h/2),p(h/2)]},pos,mat,role,parent,[-90+pitch,0,0]);return tint(color)};
 // glass eye looking along +Z of its parent (or rotated): barrel, bright ring, dome
 const eye=(name,r,pos,{parent=null,rot=[0,0,0],glass='#1b3f40',barrel='#17191b',depth=r*.5,n=20,trim='#767c81'}={})=>{const g=group(name,pos,parent);last().rotation=rot;disc('Lens barrel',r,depth,[0,0,0],{role:'camera',color:barrel,mat:'mattePlastic',parent:g,n});disc('Lens trim',r*.84,depth*.25,[0,0,depth*.55],{role:'camera',color:trim,parent:g,n});ball('Lens glass',[r*1.42,r*1.42,r*.44],[0,0,depth*.62],{parent:g,color:glass,mat:'cameraGlass',n:14,rings:6});return g};
 // radius that keeps all propellers clear of each other (and leaves room for guard rings)
 const clearRadius=(want,hubs,extra=[])=>{let r=want;for(let i=0;i<hubs.length;i++)for(let j=i+1;j<hubs.length;j++){const d=Math.hypot(hubs[i][0]-hubs[j][0],hubs[i][2]-hubs[j][2]);r=Math.min(r,o.guards?(d-12)/2.05:d/2-1.6)}for(const [i,x,z] of extra)r=Math.min(r,Math.hypot(hubs[i][0]-x,hubs[i][2]-z)-2.4);return r};
 // propeller with hub and optional coloured tips. dir = [dx,dz] direction of the first blade at rest
 const rotor=(parent,i,{R,y,dir=[1,0],chord=.18,thickness=1,hubR,hubH=4,down=hubH*.38,tips=false,direction=i===0||i===3?1:-1,world,pusher=false,hubColor,cap=true})=>{
  const g=group('Rotor',[0,y,0],parent);last().rotation=[0,Math.atan2(-dir[1],dir[0])*180/Math.PI,0];
  const id=node('Propeller','propeller',{radius:R,blades:o.blades,chord,thickness,tip:.08},[0,0,0],'mattePlastic','propeller',g);last().animation={kind:'rotor',direction};
  hubR=Math.max(hubR,R*.085); // blade roots start at 7 % of the radius
  if(cap){cyl('Propeller hub',hubR,hubR*.86,hubH,[0,hubH/2-down,0],{parent:g,role:'propeller',mat:'mattePlastic',n:16,color:hubColor})}
  if(tips)for(let k=0;k<o.blades;k++){const a=k*2*Math.PI/o.blades,h=thickness+.5;node('Orange prop tip','box',{width:R*.062,height:h,length:R*chord*.42},[Math.cos(a)*R*.95,-thickness/2,Math.sin(a)*R*.95],'mattePlastic','tip',g,[0,-k*360/o.blades,0])}
  doc.motors.push({node:parent,position:world,radius:R,rotor:id,direction,pusher});return g};
 // folding-drone motor: arm pod, stator gap, slotted bell and domed top; returns the height of the bell top
 const motor=(g,r,h,{pod='#6d7075',bell='#303336',band='#5a5e63',podH=9}={})=>{cyl('Motor base',r*1.02,r*1.1,podH,[0,-podH/2+1,0],{parent:g,role:'secondary',mat:'mattePlastic',color:pod,n:26});cyl('Motor stator',r*.86,r*.86,h*.24,[0,1+h*.1,0],{parent:g,color:band,n:24});cyl('Motor bell',r,r,h*.6,[0,1+h*.48,0],{parent:g,color:bell,mat:'glossyPlastic',n:28});ring('Motor band',r*.9,r*1.03,h*.07,[0,1+h*.42,0],{parent:g,role:'motor',color:'#7d8287',mat:'glossyPlastic',n:28});cyl('Motor bell top',r*.98,r*.7,h*.2,[0,1+h*.86,0],{parent:g,color:bell,mat:'glossyPlastic',n:28});return 1+h*.96};
 // clip-on guard for models that normally fly without one
 const guard=(g,R,y,baseY,{role='secondary',w=3}={})=>{const k=1/Math.cos(Math.PI/32),ri=(R+2.4)*k;ring('Propeller guard',ri,ri+2.6,5,[0,y,0],{role,parent:g});for(let i=0;i<4;i++){const a=Math.PI/4+i*Math.PI/2,c=Math.cos(a),s=Math.sin(a);if(i<2)arm('Guard strut',[-c*(ri+1),baseY,-s*(ri+1)],[c*(ri+1),baseY,s*(ri+1)],w,w,{role,parent:g});arm('Guard post',[c*(ri+1.3),baseY-1,s*(ri+1.3)],[c*(ri+1.3),y,s*(ri+1.3)],w,2.4,{role,parent:g})}};
 // optional extras shared by all models. top(z) = height of the body surface
 const extras=({top,zAction=0,zAnt,xAnt,k=1})=>{
  if(o.actionCamera){const ac=group('Action camera mount',[0,top(zAction)+(o.actionLift||0)+13*k+2,zAction]);soft('Action camera',[37*k,26*k,16*k],[0,0,0],{role:'camera',parent:ac,bevel:2*k});disc('Action lens',7.5*k,3*k,[-8*k,3*k,8.6*k],{role:'camera',mat:'cameraGlass',parent:ac});box('TPU action mount',[34*k,8*k,20*k],[0,-15*k,0],{role:'accent',parent:ac})}
  if(o.antennas)for(const s of [-1,1]){const e=[s*(xAnt+13*k),top(zAnt)+40*k,zAnt-20*k];arm('Antenna',[s*xAnt,top(zAnt)-3*k,zAnt],e,2*k,2*k,{role:'frame'});cyl('Antenna cap',3.2*k,3.2*k,7*k,e,{role:'accent',mat:'mattePlastic',n:12})}};
 const led=(x,y,z,size=[5,2,2])=>{for(const s of [-1,1])node('Navigation LED','box',{width:size[0],height:size[1],length:size[2]},[s*x,y,z],'emissiveLED','led')};
 const pivot=(cp,tilt=0)=>{const g=group('Camera pivot',cp);last().rotation=[o.cameraTilt+tilt,0,0];last().animation={kind:'gimbal',axis:'x',min:-80,max:35};return g};
 return {last,tint,hull,body,box,soft,cyl,disc,ring,ball,arm,plate,eye,clearRadius,rotor,motor,guard,extras,led,pivot,group,node};
}
export const HUB_SIGNS=[[-1,1],[1,1],[-1,-1],[1,-1]]; // front left, front right, rear left, rear right
