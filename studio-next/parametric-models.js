import {MATERIALS} from './parametric.js?v=fx-4';
import {buildScout} from './model-scout.js?v=fx-4';
import {buildPico} from './model-pico.js?v=fx-4';
import {buildOrbit} from './model-orbit.js?v=fx-4';
import {buildFalcon} from './model-falcon.js?v=fx-4';
import {buildApex} from './model-apex.js?v=fx-4';
import {buildVector} from './model-vector.js?v=fx-4';
import {buildTitan} from './model-titan.js?v=fx-4';
const photoModels={vector:buildVector,titan:buildTitan,falcon:buildFalcon,apex:buildApex,orbit:buildOrbit,scout:buildScout,pico:buildPico}; // built from reference photos, one file per model
export const catalog=[
['falcon','FALCON PRO','Consumer','DJI Mavic 3 Pro',9.4,2000],['orbit','ORBIT','Cinewhoop','DJI Avata 2',3,2000],['vector','VECTOR','Cinematic','DJI FPV',5.3,2000],['titan','TITAN','Professional','DJI Inspire 3',16,3000],['wasp','WASP','FPV Freestyle','iFlight Nazgul Evoque F5',5,2000],['scout','SCOUT','Consumer','DJI Neo',2,1000],
['apex','APEX','Consumer','DJI Mavic 4 Pro',10,2000],['swift','SWIFT','Consumer','DJI Mini 4 Pro',6,1000],['stratus','STRATUS','Consumer','DJI Air 3S',9.4,2000],['spectre','SPECTRE','Professional','DJI Phantom 4 Pro',9.4,2000],['sentinel','SENTINEL','Professional','DJI Matrice 350 RTK',21,3000],['halo','HALO 35','Cinewhoop','GEPRC CineLog35',3.5,2000],['rebel','REBEL 5','FPV Freestyle','GEPRC MARK5',5,2000],['atlas','ATLAS X','Heavy Lift','Freefly Alta X',33,4000],['colossus','COLOSSUS X8','Heavy Lift','X8 Cinema Cinelifter',12,4000],['razor','RAZOR','Racing','Ultralight racing quad',5,1000],['nomad','NOMAD 7','Long Range','Long-range FPV',7,2000],['pico','PICO 65','Cinewhoop','Tinywhoop',1.2,1000]
].map(([id,name,category,reference,prop,budget],i)=>({id,name,category,reference,prop,budget,priority:i<6,motors:id==='colossus'?8:4,construction:'Parametric low-poly',dimensions:[0,0,0]}));
// Detailed models: short part ids, stable for the same part, so a fully equipped drone still fits the relay's 64 KiB limit.
function shortIds(doc){const map=new Map(),used=new Set();for(const n of doc.nodes){let h=2166136261;for(const ch of n.id)h=Math.imul(h^ch.charCodeAt(0),16777619);let id;do{id='p'+(h>>>0).toString(36);h=Math.imul(h^97,16777619)}while(used.has(id));used.add(id);map.set(n.id,id)}
 for(const n of doc.nodes){n.id=map.get(n.id);if(n.parent)n.parent=map.get(n.parent);if(n.mirrorOf)n.mirrorOf=map.get(n.mirrorOf)}for(const m of doc.motors){m.node=map.get(m.node);m.rotor=map.get(m.rotor)}}
const plateLayouts={wasp:[43,118,29],halo:[39,104,19],rebel:[47,126,25],colossus:[110,220,53],razor:[29,83,17],nomad:[42,153,29],pico:[18,33,13]};
const palettes={
falcon:{main:'#93969b',secondary:'#4b4e53',accent:'#f08a2c',frame:'#2b2d30',motor:'#1d1f22',propeller:'#3a3d41',tip:'#f7941d',camera:'#33363a'},
orbit:{main:'#7b7c7e',secondary:'#33353a',accent:'#f07a1c',frame:'#1b1d1f',motor:'#25272a',propeller:'#333639',camera:'#2d2f32'},
vector:{main:'#807f7e',secondary:'#393c40',accent:'#d8322a',frame:'#5c6168',motor:'#aeb2b6',propeller:'#3a3d40',tip:'#d8322a',camera:'#33363a'},
titan:{main:'#939297',secondary:'#4b4e53',accent:'#f2a32b',frame:'#3c3f43',motor:'#3c4044',propeller:'#3a3c40',tip:'#f2a32b',camera:'#33363a'},
wasp:{main:'#23282d',secondary:'#323840',accent:'#b7dd39',frame:'#14171a',motor:'#4a4f55'},
scout:{main:'#cfd2d3',secondary:'#9ea2a4',accent:'#ff8a3d',frame:'#c9cbcb',motor:'#2c2f32',propeller:'#26292c',camera:'#34383b'},
apex:{main:'#7d8086',secondary:'#45484d',accent:'#e8a33a',frame:'#26282b',motor:'#1b1d1f',propeller:'#34373a',tip:'#f0b04a',camera:'#2f3236'},
swift:{main:'#e0e0da',secondary:'#8a8e8c',accent:'#ff8a3d',frame:'#b9bab2',motor:'#3a3f44',tip:'#ff8a3d'},
stratus:{main:'#9fb3c6',secondary:'#566472',accent:'#3fa7ff',frame:'#3a444e',motor:'#2c3238',tip:'#3fa7ff'},
spectre:{main:'#ecece8',secondary:'#9a9d9a',accent:'#d8d8d0',frame:'#c7c8c2',motor:'#363b41'},
sentinel:{main:'#e9eaec',secondary:'#4d555d',accent:'#ff6a1a',frame:'#59616a',motor:'#2c3137'},
halo:{main:'#2c3036',secondary:'#40454c',accent:'#8cf14d',frame:'#1d2024',motor:'#555a61'},
rebel:{main:'#2d3238',secondary:'#454b52',accent:'#ff4fa3',frame:'#1a1d20',motor:'#8b9097'},
razor:{main:'#1d3045',secondary:'#2c4560',accent:'#38b6ff',frame:'#16212d',motor:'#a3a8ae'},
nomad:{main:'#3c4132',secondary:'#545a45',accent:'#ffd21f',frame:'#262a1f',motor:'#6a6f66'},
pico:{main:'#8ed0ee',secondary:'#4a5057',accent:'#c9ced2',frame:'#1c1f22',motor:'#34393f',propeller:'#dfe9ef',camera:'#24272a'},
atlas:{main:'#e6e8ea',secondary:'#8e949a',accent:'#1b7de0',frame:'#5a626a',motor:'#2c3137'},
colossus:{main:'#d8d8d4',secondary:'#6a6f74',accent:'#e84a1c',frame:'#4f565d',motor:'#2c3137'}};
const colors={main:'#555a60',secondary:'#292e34',accent:'#d87c37',frame:'#20262b',motor:'#383d43',propeller:'#15191d',tip:'#df8b3a',camera:'#20272d',led:'#68e993'};
const profiles={
falcon:[[-76,24,17,21],[-58,57,28,25],[-15,71,36,29],[30,67,34,32],[61,49,26,29],[72,28,18,24]],
orbit:[[-63,23,17,18],[-48,35,27,23],[-12,43,29,25],[28,38,25,24],[56,28,20,20]],
vector:[[-76,28,25,40],[-50,57,52,54],[-12,82,73,55],[28,86,66,47],[58,57,45,38],[69,34,27,29]],
titan:[[-119,31,34,89],[-84,73,57,96],[-22,88,68,101],[39,78,58,98],[85,54,46,87],[106,28,30,82]],
apex:[[-89,26,20,26],[-57,69,34,34],[0,88,43,40],[49,73,35,39],[83,41,27,29]],
swift:[[-58,16,13,18],[-35,39,23,23],[0,49,30,27],[36,41,26,24],[53,25,18,19]],
stratus:[[-69,20,18,24],[-40,51,32,28],[9,65,39,32],[43,54,34,30],[64,29,22,24]],
spectre:[[-65,32,20,65],[-39,73,27,72],[0,91,32,74],[39,75,29,71],[65,34,21,64]],
sentinel:[[-130,49,30,120],[-95,97,46,129],[-12,119,53,133],[74,94,47,122],[117,54,34,110]],
atlas:[[-150,61,34,100],[-91,132,48,105],[0,156,58,112],[91,130,48,105],[150,61,34,100]]};
// Every entry has its own hull profile or its own plate layout and motor coordinates.
const GSEG=32;
const hubs={falcon:[[-139,27,101],[139,27,101],[-123,15,-101],[123,15,-101]],orbit:[[-54,9,47],[54,9,47],[-54,9,-47],[54,9,-47]],vector:[[-119,12,91],[119,12,91],[-104,59,-91],[104,59,-91]],titan:[[-253,128,220],[253,128,220],[-253,128,-220],[253,128,-220]],wasp:[[-106,9,89],[106,9,89],[-87,9,-92],[87,9,-92]],apex:[[-156,29,117],[156,29,117],[-139,17,-116],[139,17,-116]],swift:[[-104,19,80],[104,19,80],[-96,10,-80],[96,10,-80]],stratus:[[-130,23,98],[130,23,98],[-119,13,-98],[119,13,-98]],spectre:[[-115,76,115],[115,76,115],[-115,76,-115],[115,76,-115]],sentinel:[[-335,136,278],[335,136,278],[-335,136,-278],[335,136,-278]],halo:[[-58,6,56],[58,6,56],[-58,6,-56],[58,6,-56]],rebel:[[-101,9,95],[101,9,95],[-101,9,-95],[101,9,-95]],atlas:[[-570,120,570],[570,120,570],[-570,120,-570],[570,120,-570]],colossus:[[-248,76,235],[248,76,235],[-248,76,-235],[248,76,-235]],razor:[[-96,5,92],[96,5,92],[-96,5,-92],[96,5,-92]],nomad:[[-151,13,126],[151,13,126],[-123,13,-141],[123,13,-141]],pico:[[-20,4,20],[20,4,20],[-20,4,-20],[20,4,-20]]};
export function createDocument(def,options={}){
 const o={armLength:1,armThickness:1,bodyWidth:1,bodyHeight:1,bodyLength:1,motorSize:1,propellerSize:1,blades:['vector','wasp','halo','rebel','razor','pico','scout','orbit'].includes(def.id)?3:2,cameraTilt:0,cameraPosition:0,landingGear:true,guards:['orbit','scout','halo','pico'].includes(def.id),antennas:['wasp','rebel','nomad','razor'].includes(def.id),actionCamera:def.id==='wasp',battery:true,accessories:true,...options,cameraRigVersion:2};
 const c={...colors,...palettes[def.id],...o.colors};
 const doc={fmt:'mxbfpv2-parametric',version:1,name:def.name,modelId:def.id,units:'mm',axes:'x-right,y-up,z-forward',budget:def.budget,options:o,materials:structuredClone(MATERIALS),nodes:[],motors:[],plugin:{current:false,requires:'parametric primitives after Alpha 7.1'}};
 const counters={};const node=(name,shape,params,position=[0,0,0],material='mattePlastic',role='main',parent=null,rotation=[0,0,0])=>{const key=(parent?parent+':':'')+name.toLowerCase().replace(/[^a-z0-9]+/g,'-');const id=key+'-'+(counters[key]=(counters[key]||0)+1);doc.nodes.push({id,name,parent,shape,params,position,rotation,scale:[1,1,1],material,color:c[role],role});return id};
 const group=(name,position=[0,0,0],parent=null)=>node(name,'group',{},position,'mattePlastic','main',parent);
 const box=(name,size,pos,role='secondary',parent=null,bevel=0)=>node(name,bevel?'beveledBox':'box',{width:size[0],height:size[1],length:size[2],...(bevel?{bevel,segments:1}:{})},pos,'mattePlastic',role,parent);
 const cyl=(name,r,h,pos,role='motor',parent=null,n=16)=>node(name,'cylinder',{radiusBottom:r,radiusTop:r,height:h,segments:n},pos,role==='camera'?'cameraGlass':'darkMetal',role,parent);
 const beam=(name,a,b,w,h,role='main',parent=null)=>node(name,'taperedArm',{start:a,end:b,startWidth:w,endWidth:w*.7,startHeight:h,endHeight:h*.8,roll:0,bevel:0,segments:1},[0,0,0],role==='frame'?'carbon':'mattePlastic',role,parent);
 const lens=(name,r,pos,parent)=>{const id=cyl(name,r,1.5,pos,'camera',parent,8);doc.nodes.at(-1).rotation=[90,0,0];doc.nodes.at(-1).color='#1b3441';return id};
 // Hull / plate lookups so arms, LEDs and sensors are anchored inside the real body, at any slider value.
 const ledK=def.prop>=20?3:def.prop>12?2:1; // big airframes get bigger lights so they read at normal viewing distance
 const finish=motorCoords=>{
 const roots=doc.nodes.filter(n=>!n.parent),point=n=>n.shape==='taperedArm'?n.params.end:n.position;
 for(const left of roots.filter(n=>point(n)[0]<-0.01)){const a=point(left),right=roots.find(n=>n.name===left.name&&n.shape===left.shape&&Math.abs(point(n)[0]+a[0])<.001&&Math.abs(point(n)[1]-a[1])<.001&&Math.abs(point(n)[2]-a[2])<.001);if(right){right.mirrorOf=left.id;right.mirrorAxis='x'}}
 doc.dimensions=[Math.max(...motorCoords.map(p=>Math.abs(p[2])))*2,Math.max(...motorCoords.map(p=>Math.abs(p[0])))*2,Math.max(...motorCoords.map(p=>p[1]))];const exact=!photoModels[def.id];if(!exact){if(o.colors)for(const n of doc.nodes)if(o.colors[n.role])n.color=o.colors[n.role];shortIds(doc)}return JSON.parse(JSON.stringify(doc,(k,v)=>typeof v==='number'&&!exact?+v.toFixed(2):v)); // 0.01 mm keeps detailed models below the 64 KiB relay limit
 };
 if(photoModels[def.id])return finish(photoModels[def.id]({o,def,doc,node,group,box,cyl,beam}));
 const hp=profiles[def.id],pl=plateLayouts[def.id]?.map((v,i)=>v*[o.bodyWidth,o.bodyLength,o.bodyHeight][i]);
 const zIn=z=>hp?Math.max(hp[0][0]*o.bodyLength+8,Math.min(hp.at(-1)[0]*o.bodyLength-8,z)):z;
 const hullAt=z=>{let a=hp[0],b=hp.at(-1);const zz=Math.max(hp[0][0]*o.bodyLength,Math.min(hp.at(-1)[0]*o.bodyLength,z));for(let i=1;i<hp.length;i++)if(zz<=hp[i][0]*o.bodyLength){a=hp[i-1];b=hp[i];break}const t=Math.max(0,Math.min(1,(zz/o.bodyLength-a[0])/(b[0]-a[0]))),y=a[3]+(b[3]-a[3])*t,h=(a[2]+(b[2]-a[2])*t)*o.bodyHeight;return {y,top:y+h/2,bottom:y-h/2,width:(a[1]+(b[1]-a[1])*t)*o.bodyWidth}};
 if(profiles[def.id]){node('Profile fuselage','profileHull',{segments:3,sections:profiles[def.id].map(([z,width,height,y])=>({z:z*o.bodyLength,width:width*o.bodyWidth,height:height*o.bodyHeight,y,x:0,top:height*.2,bottom:height*.18,roundness:.55}))},[0,0,0]);if(o.battery)box('Integrated battery',[def.id==='titan'?63:29,5,def.id==='titan'?100:48],[0,profiles[def.id][2][3]+profiles[def.id][2][2]*o.bodyHeight/2-2,-14],'secondary',null,3)}
 else {const [w,l,h]=plateLayouts[def.id].map((v,i)=>v*[o.bodyWidth,o.bodyLength,o.bodyHeight][i]);const pb=def.id==='pico'?1.4:0;box('Bottom carbon plate',[w,3,l],[0,0,0],'frame',null,pb);box('Upper carbon plate',[w-3,3,l-6],[0,h,0],'frame',null,pb);for(const s of [-1,1])box('Side protection',[3,h,l*.65],[s*(w/2),h/2,0],'secondary');if(def.id==='pico'){if(o.battery)node('LiPo battery','roundedBox',{width:w*.72,height:h*.62,length:l*.42,bevel:3,segments:2},[0,h*1.2,-11],'mattePlastic','secondary')}else{if(o.battery)box('LiPo battery',[w*.82,h*.82,l*.55],[0,h*1.5,-8],'secondary',null,2);for(const z of [-l*.2,l*.12])box('Battery strap',[w+3,h*.95,5],[0,h*1.45,z],'frame')}if(def.id==='pico')node('Micro canopy','ellipsoid',{width:17*o.bodyWidth,height:11*o.bodyHeight,length:32*o.bodyLength,segments:24,rings:10},[0,pl[2]+1.2+5.5*o.bodyHeight,5*o.bodyLength],'mattePlastic','main')}
 if(def.id==='vector'&&o.battery)node('Underslung smart battery','wedge',{width:43,height:38,length:61,frontHeight:20},[0,hullAt(-11).bottom-7,-11],'mattePlastic','secondary');
 if(def.id==='vector')node('Dark sensor canopy','profileHull',{segments:1,sections:[[-53,19,7,77],[-26,52,17,87],[9,56,15,82],[35,33,9,72]].map(([z,width,height,y])=>({z,width,height,y,x:0,top:3,bottom:2,roundness:0}))},[0,0,0],'glossyPlastic','secondary');
 const pusherModel=['orbit','halo'].includes(def.id),heavyModel=['titan','sentinel','atlas','colossus'].includes(def.id);
 // Propeller plane (relative to the motor): above the cap and clearly above the arm that feeds the motor (pushers: below the motor, arm from above).
 const armEndHalf=(heavyModel?18:7)*o.armThickness*.5,rotorY0=pusherModel?-13:Math.max(def.prop<3?5.4:8.6,-6+armEndHalf+3.2),bellTop=def.prop<3?3:6.5;
 const motorCoords=hubs[def.id].map(([x,y,z])=>[x*o.armLength,y,z*o.armLength]);let radius=def.prop*25.4/2*o.propellerSize;
 // Clamp prop radius against every non-coaxial neighbour, with a 2 mm tip gap.
 const minDistance=Math.min(...motorCoords.flatMap((a,i)=>motorCoords.slice(i+1).filter(b=>Math.abs(a[1]-b[1])<20).map(b=>Math.hypot(a[0]-b[0],a[2]-b[2]))));radius=Math.min(radius,minDistance/2-1);
 if(o.guards)radius=Math.min(radius,def.id==='orbit'?(minDistance-14.3)/2.13:(minDistance-12)/2.1);
 if(def.id==='titan')radius=Math.min(radius,Math.min(...motorCoords.map(m=>Math.abs(m[2])))-12); // the transverse boom crosses the middle
 // keep every propeller disc clear of the airframe in plan view wherever the body is at the height of the disc
 {let fd=1e9;for(const [mx,my,mz] of motorCoords){const plane=my+rotorY0;
   if(hp){for(let k=0;k<=40;k++){const z=hp[0][0]*o.bodyLength+(hp.at(-1)[0]-hp[0][0])*o.bodyLength*k/40,h=hullAt(z);if(plane<h.bottom-2||plane>h.top+2)continue;fd=Math.min(fd,Math.hypot(Math.max(0,Math.abs(mx)-h.width/2),mz-z))}}
   else if(pl&&plane>-2&&plane<pl[2]*2+4)fd=Math.min(fd,Math.hypot(Math.max(0,Math.abs(mx)-pl[0]/2-1),Math.max(0,Math.abs(mz)-pl[1]/2-6)))}
  radius=Math.min(radius,Math.max(fd-3,radius*.3))}
 if(def.id==='titan')for(const s of [-1,1])beam('Articulated transverse boom',[s*Math.min(39,hullAt(0).width*.3),hullAt(0).y,0],[s*211,138,0],18,14,'frame');
 motorCoords.forEach(([x,y,z],i)=>{
 const g=group('Motor assembly '+(i+1),[x,y,z]);const front=z>0,s=Math.sign(x),heavy=['titan','sentinel','atlas','colossus'].includes(def.id),armZ=hp?Math.min(35,hp.at(-1)[0]*o.bodyLength*.55):0,start=heavy?(def.id==='titan'?[s*211,138,0]:hp?[s*Math.min(40,hullAt(0).width*.3),hullAt(0).y,front?Math.min(30,hp.at(-1)[0]*o.bodyLength*.4):-Math.min(30,hp.at(-1)[0]*o.bodyLength*.4)]:[s*Math.min(40,pl[0]*.3),pl[2]+6,front?25:-25]):hp?[s*Math.min(23,hullAt(front?armZ:-armZ).width*.32),hullAt(front?armZ:-armZ).y,front?armZ:-armZ]:[s*Math.min(12,pl[0]*.3),2,front?Math.min(20,pl[1]*.2):-Math.min(20,pl[1]*.2)];
 {const end=[x,y+(pusherModel?4:-6),z],aw=(heavy?26:profiles[def.id]?13:11)*o.armThickness,ah=(heavy?18:7)*o.armThickness,role=heavy?'frame':profiles[def.id]?'main':'frame';
  // The arm must meet the motor from below the propeller disc (pushers: from above) and only rise towards the body outside the disc.
  const hx=start[0]-x,hz=start[2]-z,D=Math.hypot(hx,hz),reach=radius+4,planeRel=rotorY0,half=ah*.5;
  const yAt=d=>end[1]+(start[1]-end[1])*(d/Math.max(D,1e-6));
  const clear=pusherModel?(yAt(radius+1.5)-half>=y+planeRel+2):(yAt(radius+1.5)+half<=y+planeRel-2);
  if(D>reach+3&&!clear){const e2=[x+hx/D*reach,end[1],z+hz/D*reach];beam('Tapered arm',e2,end,aw,ah,role);beam('Tapered arm riser',start,e2,aw,ah,role)}
  else beam('Tapered arm',start,end,aw,ah,role)}
 const mr=(def.prop>12?17:def.prop<=3?5.5:10)*o.motorSize;cyl('Motor bell',mr,def.prop<3?6:13,[0,0,0],'motor',g,def.prop<3?6:8);cyl('Motor cap',mr*.77,2,[0,def.prop<3?4:7,0],'motor',g,def.prop<3?6:8);
 const pusher=['orbit','halo'].includes(def.id),rotorY=rotorY0;{const hr=Math.max(mr*.55,radius*.1);let top=rotorY+1.2;const bot=pusher?rotorY-1.2:bellTop-.5;if(pusher)top=-bellTop+.5;cyl('Propeller hub',hr,top-bot,[0,(top+bot)/2,0],'motor',g,def.prop<3?6:8)}const rotor=node('Propeller','propeller',{radius,blades:o.blades,chord:.11,thickness:.8,tip:.08},[0,rotorY,0],'mattePlastic','propeller',g);doc.nodes.at(-1).animation={kind:'rotor',direction:i===0||i===3?1:-1};
 // A small single face at each blade tip, rather than a second full blade layer.
 if(['falcon','apex','swift','stratus'].includes(def.id))for(let k=0;k<o.blades;k++){const a=k*2*Math.PI/o.blades;const t=box('Orange prop tip',[radius*.055,.35,radius*.07],[Math.cos(a)*radius*.95,rotorY+.2,Math.sin(a)*radius*.95],'tip',g);doc.nodes.at(-1).rotation=[0,-k*360/o.blades,0]}
 doc.motors.push({node:g,position:[x,y,z],radius,rotor,direction:i===0||i===3?1:-1,pusher});
 if(o.guards)node('Integrated duct','ring',{innerRadius:(radius+3.2)/Math.cos(Math.PI/GSEG),outerRadius:(radius+3.2)/Math.cos(Math.PI/GSEG)+(def.id==='orbit'?7.8:2.3),height:def.id==='orbit'?6:4,segments:GSEG,bevel:0},[0,rotorY,0],'mattePlastic','main',g);
 if(o.guards&&def.id==='orbit')doc.nodes.at(-1).scale=[1.11,1,.98];
 if(o.guards){const d=Math.hypot(x,z)||1,k2=radius+(def.id==='orbit'?6.5:4);{const sy=rotorY+(pusherModel?3.5:-3.5);beam('Duct strut',[0,sy,0],[-x/d*k2,sy,-z/d*k2],3,3,'main',g)}}
 if(o.landingGear&&front&&['falcon','vector','swift','apex','stratus'].includes(def.id)){const low=def.id==='vector'?-40:-26;beam('Front landing leg',[0,-6,0],[0,low,0],7,7,'main',g);box('Landing foot pad',[10,3,14],[0,low-1,2],'secondary',g);doc.nodes.at(-1).material='rubber'}
 if(o.landingGear&&heavy){const lift=def.id==='titan'?54:0;beam('Landing strut',[0,-6,0],[0,-90+lift,0],7,7,'frame',g);box('Landing pad',[15,5,28],[0,-90+lift,0],'frame',g)}
 if(def.id==='colossus'){cyl('Coaxial lower motor',mr,13,[0,-36,0],'motor',g);cyl('Coaxial motor shaft',mr*.4,32,[0,-21,0],'motor',g,6);cyl('Lower propeller hub',Math.max(mr*.55,radius*.1),2.4,[0,-43.5,0],'motor',g,8);const id=node('Lower pusher rotor','propeller',{radius,blades:2,chord:.1,thickness:1,tip:.08},[0,-43.5,0],'mattePlastic','propeller',g);doc.nodes.at(-1).animation={kind:'rotor',direction:-(i===0||i===3?1:-1)};doc.motors.push({node:g,position:[x,y-36,z],radius,rotor:id,direction:-1,pusher:true})}
 });
 if(o.guards){const ry=rotorY0,mid=(radius+(def.id==='orbit'?7:4))*(def.id==='orbit'?1.11:1);for(const s of [-1,1]){const fx=s*(Math.abs(motorCoords[0][0])-mid);beam('Joined duct chassis',[fx,ry+motorCoords[0][1],motorCoords[0][2]],[s*(Math.abs(motorCoords[2][0])-mid),ry+motorCoords[2][1],motorCoords[2][2]],3,4,'secondary')}}
 // Camera mounts derive from the actual body/plate surfaces, never motor span.
 // The pitch pivot rotates the camera only; its chassis attachment stays fixed.
 const profile=profiles[def.id],plate=plateLayouts[def.id]?.map((v,i)=>v*[o.bodyWidth,o.bodyLength,o.bodyHeight][i]);
 const surface=z=>{let a=profile[0],b=profile.at(-1);for(let i=1;i<profile.length;i++)if(z<=profile[i][0]*o.bodyLength){a=profile[i-1];b=profile[i];break}const t=Math.max(0,Math.min(1,(z/o.bodyLength-a[0])/(b[0]-a[0]))),y=a[3]+(b[3]-a[3])*t,h=(a[2]+(b[2]-a[2])*t)*o.bodyHeight;return {bottom:y-h/2,top:y+h/2,y,width:(a[1]+(b[1]-a[1])*t)*o.bodyWidth}};
 const suspended={falcon:[30,14,3],apex:[36,18,4],swift:[20,8,3],stratus:[28,12,3],spectre:[26,39,22],titan:[48,64,20],sentinel:[42,72,28],atlas:[52,90,28],colossus:[48,50,16]};
 let cp,size,height,depth,anchor,style;
 if(suspended[def.id]){const [w,setback,drop]=suspended[def.id];size=w;height=size*.75;depth=size*.65;const z=(profile?profile.at(-1)[0]*o.bodyLength:plate[1]/2)-setback*o.bodyLength;const bottom=profile?surface(z).bottom:-1.5;cp=[0,bottom-height/2-drop,z+o.cameraPosition];anchor=[0,bottom,z];style='suspended'}
 else if(profile){size=({orbit:24,vector:28})[def.id];height=size*.75;depth=size*.65;const front=profile.at(-1)[0]*o.bodyLength;cp=[0,surface(front).y,front+depth/2-3+o.cameraPosition];anchor=[0,surface(front-5*o.bodyLength).y,front-5*o.bodyLength];style='nose'}
 else if(def.id==='pico'){size=10;height=8;depth=7;cp=[0,20*o.bodyHeight,14.5*o.bodyLength+depth/2-2+o.cameraPosition];anchor=[0,20*o.bodyHeight,10*o.bodyLength];style='nose'}
 else {size=Math.min(({wasp:19,halo:19,rebel:20,razor:16,nomad:20})[def.id],plate[0]-8);height=Math.min(size*.75,plate[2]-5);depth=size*.65;cp=[0,plate[2]/2,plate[1]/2-3+o.cameraPosition];anchor=[0,plate[2]/2,plate[1]/2-10];style='fpv'}
 const cradle=group('Camera cradle',cp),half=size/2,wall=def.id==='pico'?1:2;
 if(style==='suspended'){
  // Fixed suspension attaches at the hull underside, with an X-axis pitch fork.
  const top=anchor[1]-cp[1],back=-depth/2-3;
  box('Camera mount plate',[size*.85,3,Math.max(8,depth*.7)],[0,top,anchor[2]-cp[2]],'secondary',cradle);
  beam('Camera mount neck',[0,top,anchor[2]-cp[2]],[0,top-5,back],wall*3,wall*2,'secondary',cradle);
  for(const side of [-1,1]){beam('Camera mount fork',[0,top-5,back],[side*(half+wall),top-5,back],wall*2,wall*2,'secondary',cradle);beam('Camera mount side',[side*(half+wall),top-5,back],[side*(half+wall),0,0],wall*2,wall*2,'secondary',cradle)}
 }else if(style==='fpv'){
  const rear=Math.min(anchor[2]-cp[2],-3),front=depth/2+1,length=front-rear,center=(front+rear)/2;
  for(const side of [-1,1])box('Camera mount side plate',[wall,plate[2],length],[side*(half+wall),0,center],'frame',cradle);
 }else{
  for(const side of [-1,1])beam('Camera mount nose cheek',[side*(half+wall),0,0],[side*(profile?Math.min(half+wall,surface(anchor[2]).width*.4):half),anchor[1]-cp[1],anchor[2]-cp[2]],wall*2,wall*2,'main',cradle);
 }
 // Bearing caps bridge the fixed cheeks and the rotating camera without a gap.
 for(const side of [-1,1]){cyl('Camera mount pitch bearing',Math.max(1.4,size*.07),wall*2,[side*(half+wall*.5),0,0],'motor',cradle,6);doc.nodes.at(-1).rotation=[0,0,90]}
 const mount=group('Camera pivot',cp);doc.nodes.at(-1).rotation=[o.cameraTilt,0,0];doc.nodes.at(-1).animation={kind:'gimbal',axis:'x',min:-80,max:35};
 box('Camera housing',[size,height,depth],[0,0,0],'camera',mount,def.id==='pico'?1.8:Math.min(2,height*.1));
 if(def.id==='falcon'){lens('Upper left optic',5.2,[-7,5,depth/2+.5],mount);lens('Upper right optic',4.3,[7,5,depth/2+.5],mount);lens('Main lower optic',7,[0,-4,depth/2+.5],mount)}
 else {const r=size*(style==='fpv'?.29:.31);cyl('Camera lens barrel',r+1,3,[0,0,depth/2+.7],'motor',mount,8);doc.nodes.at(-1).rotation=[90,0,0];lens('Camera optic',r,[0,0,depth/2+2.6],mount)}
 if(o.actionCamera){
  const z=plate?plate[1]/2-15:profile.at(-1)[0]*o.bodyLength-20,top=plate?plate[2]+1.5:surface(z).top;
  const ac=group('Action camera mount',[0,top+18,z]);box('Action camera',[37,26,16],[0,0,0],'camera',ac,2);lens('Action lens',8,[-8,2,9],ac);box('TPU action mount',[39,5,23],[0,-15.5,0],'accent',ac)
 }
 if(o.antennas)for(const s of [-1,1]){const hz=zIn(-42),hh=hp&&hullAt(hz),bx=Math.min(13,hp?hh.width*.3:pl[0]*.3),by=hp?hh.top-2:pl[2],bz=hp?hz:-Math.min(42,pl[1]*.4),e=[s*(bx+15),by+46,bz-23];beam('Antenna',[s*bx,by,bz],e,2,2,'frame');cyl('Antenna cap',3.5,7,e,'accent')}
 if(o.accessories&&profiles[def.id]&&def.id!=='orbit')for(const s of [-1,1]){{const sz=zIn(40),h=hullAt(sz);cyl('Recessed obstacle sensor',3.4,1.2,[s*Math.min(22,h.width*.12),h.top-.6,sz],'camera')}}
 if(o.guards){ // ducted: the rear duct rings hide the hull, so the lights sit on top of the rear rings
  const ry=rotorY0,orb=def.id==='orbit',ringH=orb?6:4,rm=((radius+3.2)/Math.cos(Math.PI/GSEG)+(orb?3.9:1.15))*(orb?.98:1);
  for(const s of [-1,1]){const m=motorCoords[s<0?2:3];box('Navigation LED',[6*ledK,2*Math.min(ledK,1.5),2],[m[0],m[1]+ry+ringH/2,m[2]-rm],'led');doc.nodes.at(-1).material='emissiveLED'}
 }else
 for(const s of [-1,1]){const z=hp?hp[0][0]*o.bodyLength+5:-(pl[1]/2-4),h=hp&&hullAt(z),n=box('Navigation LED',[6*ledK,2*Math.min(ledK,1.5),3*ledK],[s*Math.min(22,hp?h.width*.26:pl[0]*.3),hp?h.top+.3:pl[2]+1.4,z],'led');doc.nodes.at(-1).material='emissiveLED'}
 return finish(motorCoords);
}

const cameraRoot=n=>n.name==='Camera pivot'||n.name==='Camera cradle'||n.name==='Action camera mount';
function cameraNodes(doc){const byId=new Map(doc.nodes.map(n=>[n.id,n]));return doc.nodes.filter(n=>{if(n.name==='Gimbal support')return true;let p=n;const seen=new Set();while(p&&!seen.has(p.id)){if(cameraRoot(p))return true;seen.add(p.id);p=byId.get(p.parent)}return false})}
export function repairCameraMounts(source){
 if(source.options?.cameraRigVersion>=2||!source.nodes.some(n=>n.id==='camera-pivot-1'))return source;
 const def=catalog.find(d=>d.id===source.modelId);if(!def||def.legacy!==undefined)return source;
 const doc=structuredClone(source),settings={...source.options},layout=plateLayouts[def.id],bottom=doc.nodes.find(n=>n.name==='Bottom carbon plate'),upper=doc.nodes.find(n=>n.name==='Upper carbon plate');
 // Older plate models ignored body-size sliders. Mount against the geometry
 // actually stored in those projects, preserving the existing frame and edits.
 if(layout&&bottom?.shape==='box'&&upper&&!bottom.edited&&!upper.edited){settings.bodyWidth=bottom.params.width/layout[0];settings.bodyLength=bottom.params.length/layout[1];settings.bodyHeight=upper.position[1]/layout[2]}
 const fresh=createDocument(def,settings),previous=cameraNodes(doc),old=new Map(previous.map(n=>[n.id,n])),remove=new Set(old.keys());
 const replacements=cameraNodes(fresh).map(n=>{const before=old.get(n.id);if(before?.edited)return before;return before?{...n,...(before.material!=='cameraGlass'?{color:before.color}:{}),...(before.visible!==undefined?{visible:before.visible}:{}),...(before.locked!==undefined?{locked:before.locked}:{})}:n});
 const nextIds=new Set(replacements.map(n=>n.id));for(const n of previous)if(n.edited&&!nextIds.has(n.id))replacements.push(n);
 doc.nodes=doc.nodes.filter(n=>!remove.has(n.id)).concat(replacements);doc.options={...doc.options,cameraRigVersion:2};return doc;
}
