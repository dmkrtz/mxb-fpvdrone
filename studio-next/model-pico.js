// PICO: 65 mm brushless whoop. Measured from the reference photos: hubs +-23 mm, 31 mm three-blade props in thin ducts hung on curved ribs,
// bare flight controller diamond, frosted canopy arch with a tilted round camera, whip antenna.
import {createKit,sec,segDist,HUB_SIGNS} from './model-kit.js?v=fx-3';
export function buildPico(ctx){
 const {o,doc}=ctx,k=createKit(ctx),{hull,box,soft,cyl,disc,ring,arm,ball,group}=k,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength;
 const h=23*o.armLength,hubs=HUB_SIGNS.map(([sx,sz])=>[sx*h,2,sz*h]),blue='main',pcbY=11.4;
 const board=[[-21,3.4],[-18.5,8],[-3,35],[-1,39],[1,39],[3,35],[7,25],[8,23]],edge=board.map(([z,w])=>[w/2*W,z*L]);
 let R=Math.min(15.1*o.propellerSize,h-5.2);for(const z of [h,-h]){for(let i=1;i<edge.length;i++)R=Math.min(R,segDist(h,z,edge[i-1],edge[i])-1.9);R=Math.min(R,segDist(h,z,[18*W,0],[0,z>0?17.5*L:-19*L])-2.9,Math.hypot(h,z-(z>0?17.5:-19)*L)-4.4,Math.hypot(h-18*W,h)-4.4)}
 const ri=(R+1.7)/Math.cos(Math.PI/32),ro=ri+1.15,ringY=9.7,ringH=4.3,disc0=9.7;
 const aw=1.7*o.armThickness,ah=1.6*Math.min(1.25,o.armThickness);
 // frame: four screw mounts carry the board, joined to the ducts
 const M={l:[-18*W,9.6,0],r:[18*W,9.6,0],f:[0,9.6,17.5*L],b:[0,9.6,-19*L]};
 for(const [a,b] of [['l','f'],['f','r'],['r','b'],['b','l']])arm('Frame rail',M[a],M[b],2,1.8,{role:blue,mat:'glossyPlastic'});
 for(const p of Object.values(M)){cyl('Screw mount',2.5,2.5,3.4,[p[0],10.2,p[2]],{role:blue,mat:'glossyPlastic',n:14});cyl('Frame screw',2.1,1.8,1.4,[p[0],12.9,p[2]],{role:'accent',mat:'glossyPlastic',color:'#e4e8ea',n:14})}
 // flight controller
 hull('Flight controller',board.map(([z,w])=>sec(z*L,w*W,pcbY+.7,pcbY-.7,.1,.1,0)),{seg:1,role:'frame',mat:'glossyPlastic'});
 if(o.accessories){const chip=(x,z,w,l,c,hh=.9)=>box('Board part',[w,hh,l],[x*W,pcbY+.7+hh/2-.05,z*L],{color:c});
  chip(5.6,-2,5,5,'#2a2d31',1);chip(-5.5,-7,4.4,4.4,'#2a2d31',1);chip(-9,2.2,2.6,3,'#c9b48a',1.2);chip(9.5,3,3,1.8,'#d9b23c',1.4);chip(-12.5,-1,1.4,2.2,'#b9babb');chip(12,-1.5,1.6,1.6,'#b9babb');chip(4,-10,3.2,3.2,'#34383d');chip(-1.5,-13,2,1.4,'#c98b2f');chip(-4,4,2.4,1.4,'#c98b2f');chip(1,3.8,5.4,5,'#b8322c',1.5)}
 if(o.battery){soft('LiPo cell',[8.6*Math.min(1,W),6.6*Math.min(1.1,H),44*L],[0,5.9,-2*L],{role:'secondary',bevel:1.6});box('Battery lead',[2,1.8,9],[1.4,7,-27*L],{color:'#2f57b8'});box('Battery lead',[2,1.8,9],[-1.2,7,-27*L],{color:'#d8dcdf'});soft('Battery plug',[5.6,3.4,4],[0,7,-32.6*L],{color:'#e7eaec',bevel:.8})}
 // ducts
 hubs.forEach(([x,y,z],i)=>{const [sx,sz]=HUB_SIGNS[i],g=group('Motor assembly '+(i+1),[x,y,z]),ms=o.motorSize;
  cyl('Motor base',4.6*ms,5*ms,1.6,[0,.6,0],{parent:g,role:'accent',color:'#1d4f9e',mat:'darkMetal',n:18});cyl('Motor bell',5.1*ms,5.1*ms,3.6,[0,3.1,0],{parent:g,mat:'glossyPlastic',color:'#b4b9bd',n:20});cyl('Motor bell top',3.6*ms,3*ms,.9,[0,5.2,0],{parent:g,color:'#2b2e32',n:20});
  k.rotor(g,i,{R,y:disc0-y,dir:[sx*.35,sz*.94],chord:.36,thickness:.5,hubR:1.9,hubH:5,world:[x,y,z]});
  cyl('Rotor lower hub',1.9,1.9,3,[0,6.2,0],{parent:g,role:'propeller',mat:'mattePlastic',n:12});
  if(o.guards){ring('Duct ring',ri,ro,ringH,[0,ringY-y,0],{parent:g,role:blue,mat:'glossyPlastic',bevel:.3});
   for(let j=0;j<6;j++){const a=(j*60+(sx*sz>0?10:-10)+30)*Math.PI/180,c=Math.cos(a),s=Math.sin(a);arm('Duct rib',[c*(ro-.45),ringY-y-1.7,s*(ro-.45)],[c*(ro-.9),.9,s*(ro-.9)],aw,1.1,{parent:g,role:blue,mat:'glossyPlastic'});arm('Duct rib',[c*(ro-1.3),1.4,s*(ro-1.3)],[c*2.5,-.1,s*2.5],[aw,aw*1.5],1.3,{parent:g,role:blue,mat:'glossyPlastic'})}}
  // arm below the propeller to the side mount, flat motor wires to the board
  const m=sx<0?M.l:M.r,dx=m[0]-x,dz=m[2]-z,D=Math.hypot(dx,dz),q=Math.min(.97,(R+2.4)/D),e=[x+dx*q,2.6,z+dz*q];
  arm('Frame arm',[x,1.9,z],e,[3*o.armThickness,2.2*o.armThickness],ah,{role:blue,mat:'glossyPlastic'});arm('Frame arm riser',[e[0],2,e[2]],[m[0],10,m[2]],2.2*o.armThickness,ah,{role:blue,mat:'glossyPlastic'});
  const bx=sx*9*W,bz=sz*(sz>0?5:7)*L,wx=bx-x,wz=bz-z,wd=Math.hypot(wx,wz),ux=wx/wd,uz=wz/wd,t=R+2.6;
  if(wd>t+1){arm('Motor cable',[x+ux*4,4.6,z+uz*4],[x+ux*t,5.6,z+uz*t],3.8,1,{role:'frame',color:'#17191b'});
   for(const off of [-1.5,0,1.5]){const ox=-uz*off,oz=ux*off;arm('Motor wire',[x+ux*(t-.5)+ox,5.5,z+uz*(t-.5)+oz],[bx+ox,pcbY,bz+oz],1.1,1.1,{role:'frame',color:'#17191b'})}}
 });
 if(o.guards){for(const s of [-1,1]){const reach=Math.sqrt(Math.max(0,ro*ro-1));arm('Side bow',[s*(h+1),9.6,h-reach+.8],[s*(h+1.6),9.6,0],2,2,{role:blue,mat:'glossyPlastic'});arm('Side bow',[s*(h+1.6),9.6,0],[s*(h+1),9.6,-h+reach-.8],2,2,{role:blue,mat:'glossyPlastic'});
   arm('End bow',[s*(h-ro+1),9.8,h+2.5],[0,9.8,h+3],2,2,{role:blue,mat:'glossyPlastic'});arm('End bow',[s*(h-ro+1.4),9.8,-h-4],[0,9.8,-h-7],2,2,{role:blue,mat:'glossyPlastic'})}
  arm('End link',[0,9.6,17*L],[0,9.8,h+3],2,1.8,{role:blue,mat:'glossyPlastic'})}
 // canopy: two legs, camera cup, arch to the rear mount
 const up=y=>12+(y-12)*H,cp=[0,up(25.5),10.5*L+o.cameraPosition],ice='#dfe7ec',clear={role:'secondary',color:ice,mat:'glossyPlastic'},cz=10.5*L;
 for(const s of [-1,1]){arm('Canopy leg',[s*16*W,12.3,2.2*L],[s*12.8*W,up(17),5*L],[4.4,5],1.5,clear);arm('Canopy leg',[s*12.9*W,up(16.7),4.9*L],[s*7*W,up(24.5),8.4*L],[5,8.4],1.5,clear);arm('Canopy cheek',[s*7.2*W,up(25),9*L],[s*5.4*W,up(33),1.5*L],[8,7],1.5,clear)}
 const arch=[[0,32.6,7.6,11.5],[0,35.2,1.5,9],[0,33.4,-4.5,7],[0,27,-10.2,5.6],[0,18.5,-15.2,5.4],[0,12.4,-19,5]];
 for(let i=1;i<arch.length;i++){const a=arch[i-1],b=arch[i];arm('Canopy arch',[0,up(a[1]),a[2]*L],[0,up(b[1]),b[2]*L],[a[3]*W,b[3]*W],1.5,clear)}
 box('Video board',[9*W,12*H,1.6],[0,up(23),.5*L],{role:'frame',color:'#23262a'});box('Video board stand',[4*W,8*H,1.4],[0,up(15.4),.6*L],{role:'frame',color:'#23262a'});box('Video chip',[5*W,5*H,1.2],[0,up(24),-.8*L],{color:'#8d9296'});
 // camera
 const cradle=group('Camera cradle',cp),back=cz-cp[2];for(const s of [-1,1])arm('Camera mount cheek',[s*7*W,0,1],[s*7*W,-.4,Math.min(-2.5,back-1.5)],1.4,6,{...clear,parent:cradle});
 k.disc('Camera mount pitch bearing',1.3,14.4*W,[0,0,0],{parent:cradle,rot:[0,0,90],n:10});
 const c=k.pivot(cp,-24);
 ring('Canopy cup',6.1,7.3,5.4,[0,0,-.4],{parent:c,...clear,rot:[90,0,0],n:24});disc('Camera housing',6.2,8.4,[0,0,-.8],{parent:c,role:'camera',mat:'mattePlastic',n:24});disc('Lens barrel',5.6,4.4,[0,0,5],{parent:c,role:'camera',mat:'mattePlastic',color:'#1b1d1f',n:24});
 k.eye('Camera optic',3.3,[0,0,7.2],{parent:c,glass:'#1c2542',depth:1.6});
 // whip antenna
 if(o.accessories){const a=[0,up(29),-7.6*L],b=[0,up(37),-13.5*L],d=[0,up(37)+9,-13.5*L-6.5];arm('Antenna sleeve',a,b,3.6,3.6,{role:'frame',color:'#191b1d',seg:2,bevel:.4});arm('Antenna whip',b,d,1,1,{color:'#e9edef'})}
 k.extras({top:z=>up(z<-1?33.2:35.6),zAction:0,zAnt:-4.2*L,xAnt:2*W,k:.42});
 k.led(5.5*W,pcbY+1.5,-14*L,[2.4,1.6,1.6]);
 return hubs;
}
