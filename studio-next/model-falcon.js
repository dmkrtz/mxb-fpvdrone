// FALCON PRO: folding camera drone. Measured from the reference photos (380 mm diagonal): wedge body that is widest behind the nose, high front arms with
// tapered legs, low swept rear arms, dark triple-lens gimbal under the brow, dark battery with power button at the tail.
import {createKit,sec,curve,HUB_SIGNS} from './model-kit.js?v=fx-3';
export function buildFalcon(ctx){
 const {o,node,def}=ctx,k=createKit(ctx),{hull,body,box,soft,cyl,disc,ring,arm,ball,plate,eye,group}=k,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength,A=o.armLength,T=o.armThickness;
 const dark='#383b3f',mid='#54575c',grey='#8a8d92',y0=44,yy=y=>y0+(y-y0)*H;
 const hubs=HUB_SIGNS.map(([sx,sz])=>sz>0?[sx*164*A,50,121*A]:[sx*129*A,27,-121*A]);
 const profile=[[-59,45,69,45,7,6],[-54,53,75,40,9,6],[-40,60,81,37,11,7],[-18,67,86.5,36,13,8],[8,72,90,36,14,8],[42,79,94,36,15,8],[72,83,97,37,15,8],[96,83,97,40,14,8],[108,81,96,48,13,7],[116,79,95,59,12,6]];
 const topOf=z=>yy(curve(profile,z/L)[1]),R=k.clearRadius(119*o.propellerSize,hubs,[[0,-43*W,100*L],[2,-32*W,-45*L],[2,-25*W,-59*L]]);
 body('Main body',profile,{n:16,y0,r:.3});
 // brow over the gimbal with the two fisheye sensors
 body('Nose brow',[[104,81,96,60,13,6],[120,79,94.5,62,13,7],[134,76,92,64,12,8],[142,71,89.5,67,10,8],[148,60,86.5,71,8,6],[151,48,83,75,4,3.5]],{n:9,y0,r:.5});
 for(const s of [-1,1]){eye('Front sensor',8.2,[s*27.5*W,yy(78.5),139.5*L],{rot:[-8,s*30,0],depth:9,trim:'#5b6066',glass:'#14191d',n:26});arm('Shoulder line',[s*40.6*W,yy(75),104*L],[s*35*W,yy(66),12*L],2.2,3,{color:'#74777c'})}
 // vent in the nose, slashes at the flanks, sensors in the dark tail
 plate('Nose vent',39*W,8*L,1.2,[0,topOf(108*L)+.2,110*L],{corner:3,pitch:5,role:'secondary',color:dark});if(o.accessories)for(let i=0;i<5;i++)box('Vent rib',[1.4,.9,6*L],[(i-2)*6.6*W,topOf(108*L)+.9,110*L],{color:mid,rot:[5,0,0]});
 if(o.battery){plate('Battery top',44*W,41*L,2,[0,(topOf(-18*L)+topOf(-56*L))/2+1.5,-36.5*L],{corner:9,pitch:-17*H/L,role:'secondary',color:dark});for(const s of [-1,1])cyl('Rear upward sensor',5.4,5,2.4,[s*15*W,topOf(-32*L)+1.4,-32*L],{role:'secondary',color:'#1b1d1f',mat:'glossyPlastic',rot:[-14,0,0],n:24});
  soft('Battery latch',[31*W,10*H,3],[0,yy(56),-59*L],{color:dark,bevel:1.4});for(let i=0;i<4;i++)box('Charge dot',[1.8,1.8,1],[(i-1.5)*4.6*W,yy(58),-59*L-1.6],{color:'#d6d9da'})}
 if(o.accessories){for(const s of [-1,1])for(let i=0;i<3;i++)arm('Side vent',[s*(31+i*.7)*W,yy(74),(-22+i*8)*L],[s*(31.8+i*.7)*W,yy(63),(-29+i*8)*L],5,3.4,{role:'secondary',color:dark});
  for(const s of [-1,1])k.eye('Rear corner sensor',5.4,[s*21*W,yy(61),-57*L],{rot:[0,180-s*24,0],depth:5,glass:'#14191d',n:20})}
 hull('Belly battery tray',[[-46,42,38,33],[-36,52,38,31],[50,60,40,31],[72,52,42,34]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),3,5,.3)),{role:'secondary',color:mid});
 if(o.accessories)for(const s of [-1,1])for(const z of [12,44])cyl('Downward sensor',4.4,4.8,2.4,[s*14*W,yy(31),z*L],{role:'camera',mat:'cameraGlass',color:'#16191c',n:20});
 // arms, motors, legs
 hubs.forEach(([x,y,z],i)=>{const [sx,sz]=HUB_SIGNS[i],front=sz>0,g=group('Motor assembly '+(i+1),[x,y,z]),m=13.4*o.motorSize;
  const root=front?[sx*33*W,Math.min(68,yy(68)),80*L]:[sx*25*W,yy(48),-34*L],d=Math.hypot(x-root[0],z-root[2]),u=[(x-root[0])/d,(z-root[2])/d],q=t=>[root[0]+(x-root[0])*t,root[1]+(y-3-root[1])*t,root[2]+(z-root[2])*t];
  soft('Arm hinge',[20*W,front?22:20,24*L],[root[0]+sx*2*W,root[1]-1,root[2]],{role:'main',bevel:6,rot:[0,Math.atan2(u[0],u[1])*180/Math.PI,0]});
  arm(front?'Front arm':'Rear arm',root,q(1),[17*T,13.5*T],[19*Math.min(1.12,T),14*Math.min(1.12,T)],{seg:3,bevel:.36});arm('Arm seam',q(.17),q(.185),17.4*T,18.6*Math.min(1.12,T),{role:'secondary',color:mid,seg:3,bevel:.36});
  const t=k.motor(g,m,25,{pod:grey,podH:15});
  k.rotor(g,i,{R,y:t+6,dir:front?[-sx*.49,.87]:[sx*.74,.68],chord:.165,thickness:1.3,hubR:m*.52,hubH:9,down:6.2,tips:true,world:[x,y,z]});
  for(const s of [-1,1])cyl('Hub screw',1.7,1.7,1.4,[s*3.6,t+8,0],{parent:g,role:'propeller',color:'#b9bdc1',mat:'mattePlastic',n:10});
  if(o.accessories)soft('Status light cover',[7,3.4,3],[u[0]*m*1.08,-6,u[1]*m*1.08],{parent:g,color:dark,bevel:1,rot:[0,Math.atan2(u[0],u[1])*180/Math.PI,0]});
  if(o.guards)k.guard(g,R,t+6,-4);
  if(o.landingGear){if(front){arm('Front leg',[x,y-6,z],[x+sx*7,1.8,z+4],[17,9],[14,8],{seg:3,bevel:.36});soft('Leg pad',[9.4,3.4,8.4],[x+sx*7.2,1.7,z+4.1],{color:dark,bevel:1.3})}else{cyl('Rear foot',6.5,9,14,[x,y-19,z],{role:'main',mat:'mattePlastic',n:20});cyl('Leg pad',6,6.4,2.4,[x,y-26,z],{role:'secondary',mat:'mattePlastic',color:dark,n:20})}}
 });
 // triple-lens gimbal
 const cp=[0,yy(43),139*L+o.cameraPosition],cradle=group('Camera cradle',cp),cw=48,b=108*L-cp[2];
 cyl('Gimbal damper',19,17,7,[0,yy(66)-cp[1],0],{parent:cradle,role:'frame',mat:'mattePlastic',color:'#2b2d30',n:28});box('Gimbal bridge',[40,9*H,Math.abs(b)+6],[0,yy(66)-cp[1],b/2],{parent:cradle,role:'frame',color:'#2b2d30'});box('Gimbal back wall',[60*W,26*H,4],[0,yy(56)-cp[1],b],{parent:cradle,role:'frame',color:'#2b2d30'});
 for(const s of [-1,1]){arm('Gimbal yoke',[s*12,yy(66)-cp[1]-1,-7],[s*(cw/2+7),13,-7],[13,10],[8,10],{parent:cradle,role:'camera',color:dark,seg:2});arm('Gimbal yoke arm',[s*(cw/2+7),15,-7],[s*(cw/2+7),-3,-1],[7,7],[14,18],{parent:cradle,role:'camera',color:dark,seg:2})}
 disc('Camera mount pitch bearing',11.5,cw+18,[0,0,0],{parent:cradle,role:'camera',rot:[0,0,90],n:28,color:'#404347',mat:'mattePlastic'});for(const s of [-1,1])for(let j=0;j<2;j++)ring('Motor rib',9,12.6,1.5,[s*(cw/2+4+j*3.4),0,0],{parent:cradle,role:'camera',rot:[0,0,90],n:26,color:'#2d3033'});
 const c=k.pivot(cp),fz=[[-18,40,42],[-12,cw,50],[8,cw+1,52],[17,cw-1,50],[20,cw-6,45]];hull('Camera housing',fz.map(([z,w,h])=>({z,width:w,height:h,y:-1,x:0,top:6,bottom:13,roundness:.15})),{role:'camera',parent:c,color:'#4a4d51',seg:2});
 plate('Lens panel',cw-9,41,1.6,[0,-1,20.6],{corner:9,pitch:90,role:'camera',parent:c,color:'#222427',mat:'glossyPlastic'});
 for(const s of [-1,1])eye('Tele lens',7.6,[s*10.2,8,21],{parent:c,glass:'#14302b',depth:2.6,n:24});eye('Camera optic',8.8,[0,-10.2,21],{parent:c,glass:'#132a2e',depth:3.4,n:26});
 for(let i=0;i<5;i++)box('Cooling fin',[2.6,2.4,22],[(i-2)*7,25,-3],{parent:c,role:'camera',color:'#2a2c2f'});
 k.extras({top:topOf,zAction:20*L,zAnt:-10*L,xAnt:15*W});
 k.led(12*W,yy(47.5),-58.6*L,[8,3,2.6]);
 return hubs;
}
