// APEX: folding flagship. Measured from the reference photos (430 mm diagonal): waisted body with a round ball gimbal filling the nose,
// level arms from strong shoulders, three upward eyes, tail vent, slim front legs, domed motors.
import {createKit,sec,curve,HUB_SIGNS} from './model-kit.js?v=fx-5';
export function buildApex(ctx){
 const {o}=ctx,k=createKit(ctx),{hull,body,box,soft,cyl,disc,ring,arm,ball,plate,eye,group}=k,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength,A=o.armLength,T=o.armThickness;
 const dark='#34373b',mid='#4e5156',grey='#7d8086',y0=58,yy=y=>y0+(y-y0)*H;
 const hubs=HUB_SIGNS.map(([sx,sz])=>[sx*(sz>0?177:154)*A,sz>0?53:58,sz*134*A]);
 const profile=[[-70,46,80,50,9,7],[-64,62,86,42,12,9],[-48,76,90,37,16,10],[-30,75,92.5,34,18,10],[-6,67,95,34,18,10],[24,63,97,34,17,10],[52,72,98,34,18,10],[74,86,98,34,20,10],[98,86,97,35,20,11],[118,82,94.5,38,19,12],[127,77,92,42,18,12]];
 const topOf=z=>yy(curve(profile,z/L)[1]),R=k.clearRadius(130*o.propellerSize,hubs,[[0,-44*W,92*L],[0,-40*W,125*L],[2,-39*W,-46*L],[2,-30*W,-66*L]]);
 body('Main body',profile,{n:16,y0,r:.55});
 // three upward eyes, crown panel, tail vent
 const up=(name,x,z,r)=>{const g=group(name,[x*W,topOf(z*L)-(x?1.8*H:0),z*L]);cyl('Sensor bezel',r*1.18,r,6,[0,-1.4,0],{parent:g,role:'secondary',color:dark,mat:'glossyPlastic',n:26});ball('Sensor glass',[r*1.5,r*.8,r*1.5],[0,1.4,0],{parent:g,color:'#12171b',mat:'cameraGlass',n:18,rings:8})};
 up('Upward sensor',-22,86,7.4);up('Upward sensor',22,86,7.4);up('Rear upward sensor',0,22,7.2);
 plate('Tail vent',41*W,8.5*L,1.6,[0,topOf(-48*L)+.3,-48*L],{corner:3.8,pitch:-7,role:'secondary',color:dark});if(o.accessories)for(let i=0;i<8;i++)box('Vent rib',[1.1,1,6.4*L],[(i-3.5)*4.6*W,topOf(-48*L)+1,-48*L],{color:mid,rot:[-7,0,0]});
 for(const s of [-1,1]){arm('Crown line',[s*17*W,topOf(62*L)-1.6,62*L],[s*16*W,topOf(-30*L)-1.6,-30*L],1.1,4.4,{role:'secondary',color:'#5c5f64'});if(o.accessories)eye('Rear corner sensor',6,[s*24*W,yy(66),-66*L],{rot:[0,180-s*26,0],depth:5,glass:'#14191d',n:22})}
 hull('Lower shell',[[-62,44,46,37],[-50,58,44,31],[60,58,42,30],[92,62,44,32],[108,56,46,36]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),3,6,.4)),{role:'secondary',color:'#33363a'});
 if(o.accessories)for(const s of [-1,1])cyl('Downward sensor',4.8,5.2,2.6,[s*14*W,yy(30),30*L],{role:'camera',mat:'cameraGlass',color:'#14171a',n:20});
 if(o.battery){soft('Battery latch',[30*W,11*H,3],[0,yy(65),-70*L],{color:'#33363a',bevel:1.4});for(let i=0;i<4;i++)box('Charge dot',[1.8,1.8,1],[(i-1.5)*4.6*W,yy(67),-70*L-1.6],{color:'#d6d9da'})}
 hubs.forEach(([x,y,z],i)=>{const [sx,sz]=HUB_SIGNS[i],front=sz>0,g=group('Motor assembly '+(i+1),[x,y,z]),m=14*o.motorSize;
  const root=front?[sx*34*W,yy(66),78*L]:[sx*27*W,yy(63),-42*L],d=Math.hypot(x-root[0],z-root[2]),u=[(x-root[0])/d,(z-root[2])/d],yaw=Math.atan2(u[0],u[1])*180/Math.PI,q=t=>[root[0]+(x-root[0])*t,root[1]+(y-4-root[1])*t,root[2]+(z-root[2])*t];
  ball('Arm shoulder',[34*W,40*H,38*L],[root[0]+sx*2*W,root[1]-3*H,root[2]],{role:'main',n:24,rings:14,rot:[0,yaw,0]});
  arm(front?'Front arm':'Rear arm',root,q(1),[21*T,15*T],[22*T,16*T],{seg:3,bevel:.4});arm('Arm seam',q(.2),q(.21),20.4*T,21.4*T,{role:'secondary',color:mid,seg:3,bevel:.4});
  const t=k.motor(g,m,24,{pod:grey,podH:16,bell:'#2e3134'});
  k.rotor(g,i,{R,y:t+5,dir:front?[-sx*.57,.82]:[sx*.72,.69],chord:.18,thickness:1.3,hubR:m*.6,hubH:8,down:5.6,tips:true,world:[x,y,z]});
  cyl('Rotor cap',m*.98,m*.8,3,[0,t+8,0],{parent:g,role:'propeller',mat:'glossyPlastic',color:'#2c2f32',n:26});for(const s of [-1,1])box('Cap mark',[1.2,.6,7],[s*m*.55,t+9.6,0],{parent:g,role:'accent'});
  if(o.accessories)soft('Status light cover',[8,3.6,3],[u[0]*m*1.08,-7,u[1]*m*1.08],{parent:g,color:dark,bevel:1,rot:[0,yaw,0]});
  if(o.guards)k.guard(g,R,t+5,-5);
  if(o.landingGear&&front){arm('Front leg',[x,y-7,z],[x+sx*4,26,z+1],[21,12],[17,10],{seg:3,bevel:.38});arm('Front leg tip',[x+sx*3.9,27,z+1],[x+sx*7,1.6,z+3],[11.6,6],[9.6,6],{seg:3,bevel:.38})}
  if(o.landingGear&&!front)cyl('Rear foot',6,11,9,[x,y-19,z],{role:'main',mat:'mattePlastic',n:22});
 });
 // ball gimbal in an open yoke
 const cp=[0,yy(60),139*L+o.cameraPosition],cradle=group('Camera cradle',cp),b=122*L-cp[2],bd=Math.min(1.1,W)*1;
 disc('Gimbal back plate',35*bd,7,[0,0,b+1],{parent:cradle,role:'frame',color:'#1a1c1e',n:32});disc('Gimbal roll motor',21*bd,Math.max(6,-b-8),[0,0,(b-14)/2-2],{parent:cradle,role:'frame',color:'#1a1c1e',n:28});ring('Gimbal collar',31*bd,37*bd,9,[0,0,b+4],{parent:cradle,role:'secondary',color:dark,rot:[90,0,0],bevel:2.4});
 for(const s of [-1,1]){arm('Gimbal yoke',[s*32.5*bd,0,b],[s*33*bd,0,8],[8,8],[28,20],{parent:cradle,role:'camera',color:'#3e4145',seg:3,bevel:.45});disc('Yoke cap',12.5,4,[s*36*bd,0,0],{parent:cradle,role:'camera',rot:[0,0,90],color:'#303336',mat:'mattePlastic',n:28})}
 disc('Camera mount pitch bearing',7,66*bd,[0,0,0],{parent:cradle,role:'frame',rot:[0,0,90],n:20});
 const c=k.pivot(cp);ball('Camera housing',[59*bd,65,60],[0,0,0],{parent:c,color:'#3e4145',n:32,rings:18});
 hull('Camera face',[[10,52,60],[20,50,58],[26,47,54],[29.4,41,47]].map(([z,w,h])=>({z,width:w*bd,height:h,y:0,x:0,top:15*bd,bottom:17*bd,roundness:.8})),{role:'camera',parent:c,color:'#26282b',mat:'glossyPlastic',seg:3});
 eye('Camera optic',9.6,[0,8.5,29.6],{parent:c,glass:'#122a33',depth:3,n:28});eye('Tele lens',6.6,[-9*bd,-10.5,29.4],{parent:c,glass:'#14302b',depth:2.6,n:24});eye('Tele lens',7.4,[8.4*bd,-10,29.4],{parent:c,glass:'#14302b',depth:2.6,n:24});
 k.extras({top:topOf,zAction:52*L,zAnt:-8*L,xAnt:12*W});
 k.led(13*W,yy(54),-69.8*L,[8,3,2.6]);
 return hubs;
}
