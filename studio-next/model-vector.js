// VECTOR: fast FPV camera drone. Measured from the reference photos (245 mm diagonal): smoked canopy over a dark X frame, rear motors well above the
// front ones and all rotors tilted forward, camera with silver cheeks in the nose, big black battery at the back, red blade tips.
import {createKit,sec,curve,HUB_SIGNS} from './model-kit.js?v=fx-5';
export function buildVector(ctx){
 const {o,node}=ctx,k=createKit(ctx),{hull,body,box,soft,cyl,disc,ring,arm,plate,eye,group}=k,W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength,A=o.armLength,T=o.armThickness;
 const slate='#5c6168',dark='#393c40',black='#2b2d30',y0=62,yy=y=>y0+(y-y0)*H,tilt=20;
 const hubs=HUB_SIGNS.map(([sx,sz])=>[sx*(sz>0?102:98)*A,sz>0?54:98,69*sz*A]);
 const canopy=[[-38,50,106,74],[-26,57,112,66],[-10,62,116.5,60],[8,63.5,117,56],[24,61,113,55],[38,57,105,56],[50,50,94,60],[58,43,84.5,66],[62,37,79.5,72]];
 const topOf=z=>z/L<-37?yy(105.5):yy(curve(canopy,z/L)[1]);
 const R=k.clearRadius(67.3*o.propellerSize,hubs,[[0,-29*W,38*L],[0,-31.5*W,18*L],[2,-30*W-3,-20*L],[2,-29*W-3,-39*L],[2,-26*W,-58*L]]);
 body('Smoked canopy',canopy,{n:15,y0,r:.75,ct:17,cb:8,mat:'glossyPlastic'});
 // vent in the canopy nose
 const va=Math.atan2((105-94)*H,12*L)*180/Math.PI;plate('Canopy vent',21*W,13,2,[0,topOf(44*L)+.6,44*L],{corner:2.4,pitch:va,role:'secondary',color:black});for(let i=0;i<6;i++)box('Vent slat',[1.5,1.6,10],[(i-2.5)*3.1*W,topOf(44*L)+1.6,44*L],{color:'#5d6166',rot:[va,0,0]});
 // X frame: rear deck with cooling grille, side frames running down to the front arms
 hull('Rear deck',[[-62,40,98,84],[-58,48,102,78],[-44,53,105.5,72],[-32,56,107,70],[-24,55,106,70]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),5,4,.3)),{role:'frame',color:slate});
 plate('Cooling grille',27*W,19*L,1.6,[0,yy(105)+.2,-47*L],{corner:5,pitch:-10,role:'secondary',color:black});if(o.accessories)for(let i=0;i<7;i++)box('Grille rib',[1.4,1.3,16*L],[(i-3)*3.4*W,yy(105)+1,-47*L],{color:'#5a5e63',rot:[-10,0,0]});
 hull('Lower frame',[[-30,50,74,60],[-10,60,70,54],[14,62,70,50],[34,58,68,48],[50,46,66,50]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),3,4,.3)),{role:'frame',color:slate});
 for(const s of [-1,1]){arm('Side frame',[s*28.5*W,yy(97),-38*L],[s*30*W,yy(64),24*L],[5,6],[22*H,20*H],{role:'frame',color:slate,seg:2});box('Side window',[1.6,13*H,25*L],[s*(29.4*W+2.8),yy(77),-2*L],{role:'secondary',color:black,rot:[Math.atan2(33*H,62*L)*180/Math.PI,0,0]});
  if(o.accessories)for(const [y,z] of [[92,-34],[80,-10],[68,20]])disc('Frame screw',1.7,2,[s*((28.5+(z+38)*.024)*W+2.4),yy(y),z*L],{role:'accent',color:'#c3c7ca',mat:'glossyPlastic',rot:[0,0,90],n:12})}
 // battery
 if(o.battery){soft('Flight battery',[45*W,42*H,62*L],[0,yy(66),-41*L],{color:black,bevel:3.4});box('Battery foot',[45*W,5,7*L],[0,yy(66)-21*H,-70*L],{color:black});box('Battery cap',[38*W,30*H,3],[0,yy(68),-72.4*L],{color:'#303336'});soft('Battery button',[8,8,2],[-8*W,yy(70),-72.4*L-2],{color:'#565a5f',bevel:.8});for(let i=0;i<4;i++)box('Charge dot',[1.7,1.7,1],[(3+i*3.6)*W,yy(70),-72.4*L-1.7],{color:'#d6d9da'});
  for(const s of [-1,1])for(let i=0;i<3;i++)box('Battery vent',[1.4,13*H,2.4],[s*22.6*W,yy(66),(-30-i*5)*L],{color:'#4a4d51'})}
 else soft('Battery rail',[36*W,8,60*L],[0,yy(62),-32*L],{role:'frame',color:slate,bevel:2});
 // forward sensors below the camera
 hull('Sensor bar',[[22,40,52,40],[40,58,52,37],[55,60,49,38],[59,56,47,40]].map(([z,w,t,b])=>sec(z*L,w*W,yy(t),yy(b),3,3,.4)),{role:'secondary',color:dark});for(const s of [-1,1])eye('Forward sensor',6.4,[s*22.5*W,yy(43.5),59*L],{depth:6,glass:'#12181c',n:22});
 soft('Belly module',[34*W,12*H,26*L],[0,yy(36),36*L],{role:'secondary',color:black,bevel:3});
 // arms, motors, legs
 hubs.forEach(([x,y,z],i)=>{const [sx,sz]=HUB_SIGNS[i],front=sz>0,g=group('Motor assembly '+(i+1),[x,y,z]),m=12.6*o.motorSize;k.last().rotation=[tilt,0,0];
  const root=front?[sx*21*W,yy(60),32*L]:[sx*18*W,Math.min(90,yy(90)),-44*L];
  arm(front?'Front arm':'Rear arm',root,[x,y-3,z-1],[24*T,15*T],[16*Math.min(1.2,T),12*Math.min(1.2,T)],{role:'frame',color:slate,seg:3,bevel:.36});
  cyl('Motor base',m*1.05,m*1.16,15,[0,-6.4,0],{parent:g,role:'frame',mat:'mattePlastic',color:slate,n:28});cyl('Motor stator',m*.88,m*.88,3,[0,2,0],{parent:g,color:'#26282b',mat:'mattePlastic',n:24});
  cyl('Motor bell',m,m,8.4,[0,7,0],{parent:g,color:'#aeb2b6',mat:'glossyPlastic',n:30});ring('Motor bell edge',m*.86,m*1.03,1.5,[0,10.4,0],{parent:g,role:'motor',color:'#d3d6d9',mat:'glossyPlastic'});cyl('Motor bell top',m*.96,m*.66,3,[0,12.6,0],{parent:g,color:'#2a2c2f',mat:'glossyPlastic',n:28});
  k.rotor(g,i,{R,y:19.5,dir:front?[-sx*.33,.94]:[sx*.49,-.87],chord:.25,thickness:1.2,hubR:m*.6,hubH:9,down:6,tips:true,world:[x,y,z]});ring('Hub accent',m*.3,m*.5,1,[0,22.4,0],{parent:g,role:'accent',n:20});cyl('Hub cap',m*.28,m*.24,2,[0,22.6,0],{parent:g,role:'propeller',color:'#8f9498',mat:'glossyPlastic',n:14});
  if(o.guards)k.guard(g,R,19.5,-6);
  if(o.landingGear&&front){arm('Front leg',[x,y-9,z-3],[x+sx*3,2.4,z-19*A],[17,8.5],[23,11],{role:'frame',color:slate,seg:3,bevel:.4});arm('Leg light',[x+sx*1,y-17,z+6.2],[x+sx*2.6,14,z-8.4*A],2.6,3.4,{color:'#eef2f4',mat:'glossyPlastic'})}
  if(!front){soft('Rear light',[9,7,3],[0,-6,-m*1.12],{parent:g,color:'#dfe4e6',mat:'glossyPlastic',bevel:1})}
 });
 // camera with silver cheeks
 const cp=[0,yy(68),62*L+o.cameraPosition],cradle=group('Camera cradle',cp),b=50*L-cp[2],cw=Math.min(1.08,W);
 box('Camera bay',[40*W,24*H,8],[0,0,b-2],{parent:cradle,role:'frame',color:black});disc('Camera mount pitch bearing',5,39*cw,[0,0,0],{parent:cradle,role:'frame',rot:[0,0,90],n:20});
 for(const s of [-1,1]){arm('Camera mount cheek',[s*17.6*cw,0,b],[s*17.6*cw,0,3],[4,4],[20,17],{parent:cradle,role:'camera',color:'#aeb2b6',mat:'glossyPlastic',seg:2,bevel:.4});disc('Camera side motor',10,4.6,[s*19*cw,0,0],{parent:cradle,role:'camera',color:'#c2c6c9',mat:'glossyPlastic',rot:[0,0,90],n:28})}
 const c=k.pivot(cp);soft('Camera housing',[28*cw,24,18],[0,0,0],{role:'camera',parent:c,bevel:5,seg:3,color:'#35383c'});disc('Camera nose',11.4,6,[0,0,10.4],{role:'camera',parent:c,mat:'mattePlastic',color:'#2a2d30',n:28});eye('Camera optic',9.4,[0,0,14],{parent:c,glass:'#171d33',depth:3.4,n:28});
 k.extras({top:topOf,zAction:4*L,zAnt:-30*L,xAnt:9*W});
 k.led(15*W,yy(91),-61.4*L,[7,3,3]);
 return hubs;
}
