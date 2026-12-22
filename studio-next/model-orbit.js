// ORBIT: ducted cinewhoop. Measured from the reference photos (212 x 185 mm): long body rising to the rear battery, four smooth ring guards fused
// in pairs by a waist, open camera bay with orange edge lights, dark lower chassis carrying the motors.
import {createKit,sec,curve,HUB_SIGNS} from './model-kit.js?v=fx-3';
export function buildOrbit(ctx){
 const {o,doc}=ctx,k=createKit(ctx),{node,hull,body,box,soft,cyl,disc,ring,arm,plate,group}=k,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength;
 const hx=58.7*o.armLength,hz=44.6*o.armLength,baseY=8,hubs=HUB_SIGNS.map(([sx,sz])=>[sx*hx,baseY,sz*hz]),dark='#36383b',mid='#46494c';
 const ringY=29,ringH=12.5,discY=27,y0=8;
 const R=k.clearRadius(37*o.propellerSize,hubs),Rr=Math.min(R,hx-19.8*W-2.2),ri=(Rr+1.8)/Math.cos(Math.PI/32),ro=ri+8.6;
 const profile=[[-73.5,29,53,14,6,3],[-71,36,57,10,6,4],[-58,38.6,60.5,8,6,4],[-34,39,59.5,8,6,4],[-26,39,57,8,6,4],[10,39,51,8,6,4],[50,39.4,45,8,6,4],[62,42,42.8,8,6,4],[67,43.5,41.6,9,6,4]];
 const top=z=>y0+(curve(profile,z/L)[1]-y0)*H,yy=y=>y0+(y-y0)*H,slope=-Math.atan((top(-24*L)-top(54*L))/(78*L))*-180/Math.PI;
 body('Main body',profile,{n:16,y0,r:.35});
 // recessed top plate with two upward sensors and a status light
 plate('Top panel',27.5*W,83*L,1.6,[0,(top(-26.5*L)+top(56*L))/2+.45,14.5*L],{corner:4,pitch:slope,role:'secondary',color:mid});
 if(o.accessories){for(const s of [-1,1]){cyl('Upward sensor ring',3.3,3.1,1.6,[s*9*W,top(-17.5*L)+1.5,-17.5*L],{role:'secondary',color:'#1b1c1e',mat:'mattePlastic',rot:[slope,0,0]});cyl('Upward sensor glass',1.8,1.7,.7,[s*9*W,top(-17.5*L)+2.5,-17.5*L],{role:'camera',color:'#10181c',mat:'cameraGlass',rot:[slope,0,0],n:14})}
  box('Status light',[4.4,.8,1.5],[0,top(-17.5*L)+1.5,-17.5*L],{color:'#d9dcdd',rot:[slope,0,0]})}
 // battery: seam, button and charge dots on the rear face, rear sensors in the dark lower housing
 if(o.battery){for(const s of [-1,1])box('Battery seam',[.7,24*H,1],[s*19.3*W,yy(42),-31*L],{color:mid});box('Battery seam top',[28*W,.7,1],[0,top(-31*L)+.1,-31*L],{color:mid});soft('Battery button',[10*W,7,2],[-7*W,yy(37),-73.6*L],{color:'#6b6c6e',bevel:.8});for(let i=0;i<4;i++)box('Charge dot',[1.6,1.6,1],[(3+i*3.2)*W,yy(37),-73.8*L],{color:'#d6d9da'})}
 hull('Lower chassis',[[-79,26,13,3],[-76,42,17,1],[-64,46,16,-1],[-40,42,11,-2],[-20,34,10,-2],[20,34,10,-2],[48,42,11,-2],[70,45,12,0],[84,40,11,3],[88,30,9.5,5]].map(([z,w,t,b])=>sec(z*L,w*W,t,b,3,3,.3)),{role:'secondary',color:dark});
 if(o.accessories){for(const s of [-1,1])k.eye('Rear sensor',4.2,[s*15*W,9,-77.5*L],{rot:[0,180,0],depth:3.4,n:16});
  for(let i=0;i<6;i++)for(const z of [-50,56])box('Cooling rib',[1.8*W,2,17*L],[(i-2.5)*4.4*W,-2.6,z*L],{color:'#1d1f20'});for(const s of [-1,1])cyl('Downward sensor',2.6,2.8,1.6,[s*7*W,-2.4,0],{role:'camera',mat:'cameraGlass',color:'#14191c',n:14})}
 // camera bay: two cheeks with orange edge lights
 for(const s of [-1,1]){hull('Camera bay cheek',[[58,7,42.5,9],[72,7,40.6,9],[84,6.4,37.5,10],[90,5.4,34.5,13],[92.5,3.6,32,16]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),2.2,1.4,.4,s*19.3*W)),{});
  node('Bay edge light','roundedBox',{width:2.6,height:20*H,length:3,bevel:1.1,segments:2},[s*21*W,yy(24),91.2*L],'mattePlastic','accent');box('Bay recess',[1.2,21*H,18*L],[s*15.6*W,yy(25),76*L],{role:'frame',color:'#141517'})}
 box('Bay back wall',[31*W,28*H,2],[0,yy(25),67.2*L],{role:'frame',color:'#141517'});
 // rings, waist, motors
 hubs.forEach(([x,y,z],i)=>{const [sx,sz]=HUB_SIGNS[i],g=group('Motor assembly '+(i+1),[x,y,z]),m=9.2*o.motorSize;
  cyl('Motor base',m*1.12,m*1.06,4,[0,-1.6,0],{parent:g,role:'secondary',color:dark,mat:'mattePlastic',n:24});cyl('Motor stator',m*.86,m*.86,3,[0,1.4,0],{parent:g,role:'accent',color:'#a5662c',mat:'darkMetal',n:20});
  cyl('Motor bell',m,m,9.6,[0,7.2,0],{parent:g,color:'#303336',mat:'glossyPlastic',n:28});cyl('Motor bell top',m*.96,m*.72,2.2,[0,13.1,0],{parent:g,color:'#292b2e',mat:'glossyPlastic',n:28});
  k.rotor(g,i,{R:Rr,y:discY-y,dir:[0,-sz],chord:.36,thickness:1.1,hubR:m*.62,hubH:11.5,down:6.6,world:[x,y,z]});
  cyl('Hub cap ring',m*.4,m*.36,1.2,[0,discY-y+5.6,0],{parent:g,role:'propeller',mat:'mattePlastic',color:'#0f1011',n:16});cyl('Hub cap screw',m*.16,m*.16,1,[0,discY-y+6.4,0],{parent:g,role:'accent',mat:'mattePlastic',n:12});
  if(o.guards)ring('Ring guard',ri,ro,ringH,[0,ringY-y,0],{parent:g,bevel:3.6});
  arm('Motor arm',[sx*8*W,4.5,z*.42],[x,5.6,z],[13*o.armThickness,11*o.armThickness],[7,5.6],{role:'secondary',color:dark,seg:2});
  if(o.guards&&hx-ro>17*W)arm('Ring bridge',[sx*15*W,ringY,z],[sx*(hx-ro+2),ringY,z],14,ringH*.7,{});
  if(o.landingGear)soft('Foot',[8,4,10],[x,.6,z],{color:dark,bevel:1.6});
 });
 if(o.guards)for(const s of [-1,1]){const q=ri+1.2,dx=Math.min(q*.72,hx-24*W),xs=[-1,-.8,-.6,-.4,-.2,0,.2,.4,.6,.8,1];
  hull('Ring waist',xs.map(t=>{const d=t*q*.7;return d}).filter(d=>s>0?-d<dx:d<dx).map(d=>sec(s*hx+d,Math.min(Math.abs(d)>q*.45?21+(hz-ri)*.2:1e3,2*(hz-Math.sqrt(q*q-d*d))),ringY+ringH/2-.6,ringY-ringH/2+.6,3.6,3.6,.6)),{rot:[0,90,0]})}
 // gimbal camera
 const cp=[0,yy(26),77*L+o.cameraPosition],cradle=group('Camera cradle',cp),bw=15.8*W;
 disc('Camera mount pitch bearing',3.4,2*bw,[0,0,0],{parent:cradle,role:'frame',rot:[0,0,90],n:16});for(const s of [-1,1]){disc('Camera pivot plate',6.8,2,[s*(bw-2),0,0],{parent:cradle,role:'frame',rot:[0,0,90],n:20});arm('Camera mount rail',[s*(bw-.2),0,2],[s*(bw-.2),0,-Math.max(9,o.cameraPosition+9)],1.4,6,{parent:cradle,role:'frame'})}
 const c=k.pivot(cp),cw=22*Math.min(1,W);soft('Camera housing',[cw,19,15],[0,0,0],{role:'camera',parent:c,bevel:3.5,color:'#3c3f42'});
 disc('Camera nose',11,5,[0,-.6,9],{role:'camera',parent:c,color:'#2a2c2f',mat:'mattePlastic',n:28});for(let i=0;i<7;i++)box('Cooling fin',[1.1,2.2,10],[(i-3)*2.4*Math.min(1,W),10,-1],{role:'frame',parent:c,color:'#26282a'});
 k.eye('Camera optic',9.4,[0,-.6,12.4],{parent:c,glass:'#14332a',depth:3,n:28});
 k.extras({top,zAction:-10*L,zAnt:-60*L,xAnt:12*W});
 k.led(13*W,yy(24),-73.6*L,[7,2.4,2]);
 return hubs;
}
