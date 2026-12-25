// TITAN: cinema lifter. Measured from the reference photos (690 mm diagonal): slim silver wedge fuselage, carbon V arms up to two long side tubes,
// motors and tapered legs at the tube ends, black twin battery at the tail, large hanging gimbal camera under the nose.
import {createKit,sec,curve,lerp,HUB_SIGNS} from './model-kit.js?v=fx-5';
export function buildTitan(ctx){
 const {o}=ctx,k=createKit(ctx),{hull,body,box,soft,cyl,disc,ring,arm,ball,plate,eye,group}=k,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength,A=o.armLength,T=o.armThickness;
 const dark='#4b4e53',black='#313337',y0=98,yy=y=>y0+(y-y0)*H,tubeY=158;
 const hubs=HUB_SIGNS.map(([sx,sz])=>[sx*(sz>0?304:223)*A,tubeY,228*sz*A]);
 const profile=[[-112,24,112,92,8,6],[-90,38,119,84,13,8],[-50,52,127,76,17,10],[-10,64,132,71,20,12],[28,78,135,68,23,14],[62,84,136,67,25,15],[98,74,135,70,24,14],[145,58,131,77,19,12],[190,47,125.5,86,15,10],[216,37,121,93,12,8],[229,27,117,98,8,6]];
 const topOf=z=>yy(curve(profile,z/L)[1]),R=k.clearRadius(203*o.propellerSize,hubs);
 body('Fuselage',profile,{n:16,y0,r:.12});
 for(const s of [-1,1]){hull('Side intake',[[20,8,118,84],[48,12,124,78],[92,12,122,80],[118,7,116,88]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),4,4,.3,s*37*W)),{role:'secondary',color:black})}
 plate('Top hatch',26*W,66*L,2,[0,topOf(-2*L)+.2,-2*L],{corner:9,pitch:-3.5,role:'secondary',color:'#b9b9bd'});
 if(o.accessories){for(const s of [-1,1])cyl('Upward sensor',5,4.6,6,[s*12*W,topOf(-46*L)-1,-46*L],{role:'camera',mat:'cameraGlass',color:'#14181b',n:20});cyl('Position beacon',6,4.6,5,[0,topOf(120*L)+1,120*L],{role:'secondary',color:dark,mat:'mattePlastic',n:20})}
 eye('Nose pilot camera',10.5,[0,yy(110),226*L],{depth:16,glass:'#14191d',n:26});ring('Nose camera hood',10.2,13,9,[0,yy(110),229*L],{role:'secondary',color:dark,rot:[90,0,0],n:26,bevel:1.4});
 // battery pair
 if(o.battery){for(const s of [-1,1]){soft('Flight battery',[35.4*W,54*H,108*L],[s*18*W,yy(84),-66*L],{color:black,bevel:4});box('Battery latch',[9*W,10*H,2],[s*18*W,yy(92),-120*L-.4],{color:'#5b5e63'});for(let i=0;i<4;i++)box('Charge dot',[2.2,2.2,1],[(s*18+(i-1.5)*5)*W,yy(80),-120*L-.2],{color:'#d6d9da'})}}
 else soft('Battery tray',[58*W,16*H,96*L],[0,yy(80),-54*L],{color:dark,bevel:4});
 hull('Lower fuselage',[[-60,50,74,60],[0,62,72,56],[80,64,72,58],[150,46,80,68],[190,34,88,76]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),4,7,.2)),{role:'secondary',color:dark});
 if(o.accessories)for(const s of [-1,1])cyl('Downward sensor',5,5.4,3,[s*14*W,yy(56.5),60*L],{role:'camera',mat:'cameraGlass',color:'#14181b',n:20});
 // V arms: folding hub, main carbon tubes, side tubes, tension rods
 disc('Arm pivot',23,104*W,[0,yy(98),70*L],{role:'secondary',mat:'mattePlastic',color:dark,rot:[0,0,90],n:30});
 const round={seg:3,bevel:.48},carbon={role:'frame',mat:'carbon',...round};
 for(const s of [-1,1]){const F=hubs[s<0?0:1],B=hubs[s<0?2:3],at=t=>[lerp(F[0],B[0],t),tubeY,lerp(F[2],B[2],t)],J=at(.49),root=[s*42*W,yy(98),70*L],mix=(a,b,t)=>a.map((v,i)=>lerp(v,b[i],t));
  arm('Main arm tube',root,J,33*T,33*T,carbon);arm('Arm root sleeve',root,mix(root,J,.2),[46*T,39*T],[46*T,39*T],{role:'secondary',color:dark,...round});arm('Arm end sleeve',mix(root,J,.84),J,[37*T,42*T],[37*T,40*T],{role:'secondary',color:dark,...round});
  arm('Side tube',F,B,26*T,26*T,carbon);arm('T joint',at(.39),at(.6),38*T,36*T,{role:'secondary',color:dark,...round});for(const [a,b] of [[0,.13],[.87,1]])arm('Tube sleeve',at(a),at(b),32*T,31*T,{role:'secondary',color:dark,...round});
  arm('Tension rod',[s*30*W,yy(82),22*L],[at(.585)[0],tubeY-13*T,at(.585)[2]],7,7,carbon);arm('Rod bracket',at(.585),[at(.585)[0],tubeY-22*T,at(.585)[2]],12,14,{role:'secondary',color:dark})}
 hubs.forEach(([x,y,z],i)=>{const [sx,sz]=HUB_SIGNS[i],front=sz>0,g=group('Motor assembly '+(i+1),[x,y,z]),m=22*o.motorSize;
  cyl('Motor base',m*1.06,m*1.14,36,[0,2,0],{parent:g,role:'secondary',mat:'mattePlastic',color:dark,n:30});cyl('Motor stator',m*.9,m*.9,6,[0,22,0],{parent:g,color:'#1d1f21',n:26});cyl('Motor bell',m,m,15,[0,30,0],{parent:g,color:'#34373b',mat:'glossyPlastic',n:32});
  for(const [yb,h] of [[26,1.8],[31,4]])ring('Motor band',m*.9,m*1.025,h,[0,yb,0],{parent:g,role:'motor',color:'#a9adb1',mat:'glossyPlastic'});cyl('Motor bell top',m*.97,m*.66,5,[0,39.6,0],{parent:g,color:'#2a2c2f',mat:'glossyPlastic',n:30});
  k.rotor(g,i,{R,y:49,dir:front?[-sx*.61,.79]:[sx*.7,.72],chord:.16,thickness:2,hubR:m*.6,hubH:15,down:10,tips:true,world:[x,y,z]});for(const s of [-1,1])cyl('Hub screw',2.6,2.6,2,[s*7,54.6,0],{parent:g,role:'propeller',color:'#c9ccd0',mat:'glossyPlastic',n:12});
  if(o.guards)k.guard(g,R,49,-6,{w:5});
  if(o.landingGear){arm('Landing leg',[x,y+4,z],[x+sx*3,3,z-sz*4],[42,16],[36,14],{role:'secondary',color:dark,seg:3,bevel:.4});soft('Leg pad',[17,6,16],[x+sx*3,3,z-sz*4],{color:black,bevel:2});arm('Leg light',[x+sx*.8,y-34,z+sz*15.4],[x+sx*2.4,40,z+sz*6.6],3,4,{color:'#e6ebee',mat:'glossyPlastic'})}
 });
 // hanging gimbal camera
 const cp=[0,46,234*L+o.cameraPosition],cradle=group('Camera cradle',cp),sy=yy(80)-cp[1],sz0=188*L-cp[2],K=1;
 cyl('Gimbal damper',22,25,12,[0,sy-6,sz0],{parent:cradle,role:'secondary',mat:'mattePlastic',color:dark,n:28});for(let i=0;i<2;i++)ring('Damper ring',19,27,2.4,[0,sy-3-i*5,sz0],{parent:cradle,role:'secondary',color:'#6b6e73',n:28});
 cyl('Gimbal pan motor',19,19,16,[0,20,sz0],{parent:cradle,role:'camera',mat:'glossyPlastic',color:'#2f3236',n:28});cyl('Gimbal column',12,12,Math.max(8,sy-22),[0,(sy+20)/2,sz0],{parent:cradle,role:'secondary',mat:'mattePlastic',color:dark,n:22});
 arm('Gimbal cross arm',[-54,15,sz0-2],[54,15,sz0-2],14,16,{parent:cradle,role:'camera',color:dark,seg:2});
 for(const s of [-1,1]){arm('Gimbal yoke',[s*54,15,sz0-6],[s*54,0,6],[11,11],[18,24],{parent:cradle,role:'camera',color:dark,seg:2});disc('Gimbal tilt motor',17,16,[s*55,0,0],{parent:cradle,role:'camera',mat:'glossyPlastic',color:'#34373b',rot:[0,0,90],n:30})}
 disc('Camera mount pitch bearing',8,108,[0,0,0],{parent:cradle,role:'frame',rot:[0,0,90],n:20});
 const c=k.pivot(cp);soft('Camera housing',[80,58,48],[0,-1,-4],{role:'camera',parent:c,bevel:7,seg:3,color:'#3b3e42'});disc('Lens mount',32,8,[0,0,22],{role:'camera',parent:c,color:'#8d9195',mat:'glossyPlastic',n:32});disc('Lens barrel body',29.5,40,[0,0,43],{role:'camera',parent:c,mat:'mattePlastic',color:'#2c2f32',n:32});
 for(const z of [36,54])ring('Focus ring',28,31,5,[0,0,z],{parent:c,role:'camera',color:'#4b4f54',rot:[90,0,0]});eye('Camera optic',28,[0,0,64],{parent:c,glass:'#141c2c',depth:6,n:32});
 soft('Camera monitor block',[46,12,30],[0,31,-6],{role:'camera',parent:c,bevel:3,color:'#2f3236'});
 k.extras({top:topOf,zAction:40*L,zAnt:-30*L,xAnt:7*W,k:1.2});
 if(o.battery)k.led(18*W,yy(103),-120*L-.4,[11,4,3]);else k.led(7*W,yy(103),-112*L-.4,[7,4,3]);
 return hubs;
}
