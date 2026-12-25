// SCOUT: palm-sized consumer drone with moulded guard cages. Proportions measured from the reference photos (157 x 130 mm plan, rotor hubs at
// +-44.3 / +-31.3 mm, 25 mm propellers, cage openings 27 mm): one closed gull-wing shell, camera in a bay inside the nose, no arms.
const lerp=(a,b,t)=>a+(b-a)*t;
// smooth (monotone-ish Catmull-Rom) lookup in a table [[z,...values]]
function curve(table,z){if(z<=table[0][0])return table[0].slice(1);if(z>=table.at(-1)[0])return table.at(-1).slice(1);
 let i=1;while(table[i][0]<z)i++;const a=table[Math.max(0,i-2)],b=table[i-1],c=table[i],d=table[Math.min(table.length-1,i+1)],h=c[0]-b[0],t=(z-b[0])/h;
 return b.slice(1).map((v,k)=>{const j=k+1,m0=(c[j]-a[j])/(c[0]-a[0])*h,m1=(d[j]-b[j])/(d[0]-b[0])*h,t2=t*t,t3=t2*t;return (2*t3-3*t2+1)*v+(t3-2*t2+t)*m0+(-2*t3+3*t2)*c[j]+(t3-t2)*m1})}
// spine: z, width, top, bottom
const spine=[[-59.5,14,15,4],[-58,20,18.4,2],[-54,24,21.4,.6],[-44,27,25,0],[-28,29,29.4,0],[-10,29.6,32.4,0],[10,29.8,33.6,0],[28,29.8,33.2,0],[46,29.8,30.8,0]];
export function buildScout({o,doc,node,group,box,cyl,beam}){
 const W=o.bodyWidth,H=o.bodyHeight,L=o.bodyLength,last=()=>doc.nodes.at(-1),tint=(color,material)=>{const n=last();n.color=color;if(material)n.material=material};
 const dark='#24272a',hx=44.3*o.armLength,hz=31.3*o.armLength,cageY=3.6,cageH=11,cageTop=cageY+cageH,discY=12.6,half=z=>curve(spine,z/L)[0]*W/2,top=z=>curve(spine,z/L)[1]*H,bottom=z=>curve(spine,z/L)[2]*H;
 let radius=Math.min(25.2*o.propellerSize,(2*hz-10)/2,hx-14.9*W-2.4);
 const open=radius+2.4; // cage opening
 const sec=(z,w,t,b,ct,cb,r)=>({z,width:w,height:t-b,y:(t+b)/2,x:0,top:ct,bottom:cb,roundness:r});
 // 1. spine
 node('Profile fuselage','profileHull',{segments:3,sections:[-59.5,-58.6,-57,-54,-49,-42,-34,-24,-13,-2,9,20,30,38,46].map(z=>{const [w,t,b]=curve(spine,z);return sec(z*L,w*W,t*H,b*H,Math.min(5.5,w*.3)*W,3.2,.16)})});
 // 2. shell between the cages: its outline follows the round cage openings, so body and guards read as one moulding
 const zEnd=Math.max(hz+6,Math.min(hz*1.8,56*L)),cut=z=>{const d=Math.abs(z)-hz,r=open+1.2;return Math.abs(d)>=r?hx-1:hx-Math.sqrt(r*r-d*d)};
 const zs=[.09,.3,.55,.8,1].map(f=>f*hz).concat([.4,.75,1].map(f=>lerp(hz,zEnd,f))),all=[...zs.slice().reverse().map(z=>-z),...zs.filter(z=>z<44.5*L)]; // stops behind the camera bay
 const shell=z=>{const a=Math.abs(z),i=zs.findIndex(v=>Math.abs(v-a)<1e-6);let w=Math.min(cut(z),hx-1);if(i===6)w=Math.min(w,half(z)+6);if(i===7)w=half(Math.sign(z)*Math.min(a,56*L))+.4;return Math.max(w,half(z)*.9)};
 node('Cage web','profileHull',{segments:2,sections:all.map(z=>sec(z,shell(z)*2,cageTop+.6,Math.abs(z)>hz*1.7?4:2.4,4,3,.45))});
 // 3. two soft fairings from the spine down to the web (gull wing)
 const zf=[-52,-46,-38,-30,-22,-14,-7,0,7,14,22,30,38,43].map(z=>z*L),hump=z=>Math.exp(-((z/(17*L))**2));
 const fairing=(name,reach,rise,base)=>node(name,'profileHull',{segments:2,sections:zf.map(z=>{const w=Math.min(half(z)+.6+reach*hump(z),cut(z)+1.5),t=lerp(cageTop-1,Math.max(top(z),cageTop),rise*(.35+.65*hump(z)));return sec(z,2*w,t,base,5,3,1)})});
 fairing('Shoulder fairing',4.5,.42,1.5);fairing('Shoulder fairing',11,.17,1.2);
 // 4. nose: side cheeks and hood around the camera bay
 const noseTop=[[44,27.4],[50.4,28.2],[54,26],[58.8,20.4],[62.5,12.5]];
 for(const s of [-1,1])node('Nose cheek','profileHull',{segments:1,sections:noseTop.map(([z,t],i)=>({...sec(z*L,3.9*W,t*H,[0,0,.2,.8,2.6][i],1.6,1.2,.3),x:s*12.95*W}))});
 node('Nose hood','profileHull',{segments:2,sections:[[43,31],[46.2,30.86],[49,30.2],[51,29.3],[52,28.3]].map(([z,t],i)=>sec(z*L,(29.8-[.4,0,.1,.7,2.4][i])*W,t*H,(26.9+[0,0,0,.2,.5][i])*H,[4,4.4,4,3,1.6][i],.3,.16))});
 box('Camera bay wall',[22.6*W,26.4*H,1.2],[0,14*H,46.3*L],'camera');tint(dark);
 box('Camera bay floor',[22.8*W,2,15*L],[0,1.4,53*L],'camera');tint(dark);box('Nose lip',[23.4*W,3,2.4],[0,1.7,60.6*L],'main',null,.8);
 for(const s of [-1,1]){box('Camera bay liner',[.7,22*H,11*L],[s*11*W,12.8*H,51.4*L],'camera');tint(dark)}
 // top panel with the mode button and charge dots, laid on the slope of the spine
 const plate=(name,w,l,h,z,lift,corner,color)=>{const a=Math.atan2(top(z+4)-top(z-4),8),y=top(z)+lift;const p=(q,t)=>({z:q,width:w,height:l,y:0,x:0,top:corner,bottom:corner,roundness:0});node(name,'profileHull',{segments:1,sections:[p(-h/2),p(h/2)]},[0,y,z],'mattePlastic','main',null,[-90-a*180/Math.PI,0,0]);if(color)tint(color)};
 if(o.accessories){plate('Control panel',18.5*W,23,.8,28*L,-.33,2.6,'#cfd2d3');plate('Mode button',9,4.2,.8,35.4*L,.1,1.3,'#e2e4e4');plate('Rear latch',9.5,5.6,.8,-45*L,-.3,1.4,'#cfd2d3');
  for(let i=0;i<4;i++){const z=18.5*L;node('Charge dot','box',{width:1.1,height:.5,length:1.1},[(i-1.5)*2.7,top(z)+.2,z],'mattePlastic','secondary');tint('#7d8285')}}
 if(o.battery){box('Integrated battery',[12*W,8*H,2.4],[0,9*H,-59.2*L],'secondary',null,.8)}
 for(const [x,z] of [[13,55],[8,-47]])for(const s of [-1,1])box('Body foot',[2.6,3.4,5],[s*x*W,-.9,z*L],'secondary');
 // 5. rotors, cages and guards
 [[-1,1],[1,1],[-1,-1],[1,-1]].forEach(([sx,sz],i)=>{
  const x=sx*hx,z=sz*hz,y0=6,g=group('Motor assembly '+(i+1),[x,y0,z]),at=(px,py,pz)=>[sx*px,py-y0,sz*pz],ms=o.motorSize,direction=i===0||i===3?1:-1; // local axes: +x away from the body, +z away from the middle
  cyl('Motor base',6.4*ms,2.4,at(0,4.8,0),'motor',g,14);cyl('Motor bell',5.5*ms,4.6,at(0,8.2,0),'motor',g,14);cyl('Propeller hub',2.4,4,at(0,12.3,0),'propeller',g,10);
  const rotor=node('Propeller','propeller',{radius,blades:o.blades,chord:.36,thickness:.8,tip:.08},at(0,discY,0),'mattePlastic','propeller',g,[0,sz>0?-90:90,0]);last().animation={kind:'rotor',direction};
  doc.motors.push({node:g,position:[x,y0,z],radius,rotor,direction,pusher:false});
  const at3=(name,a,b,w,h,role='main')=>beam(name,a,b,w,h,role,g),aw=3.4*o.armThickness,ah=2.6*Math.min(1.3,o.armThickness);
  const reach=o.guards?open+2.4:hx;
  if(o.guards){for(const [ax,az] of [[1,0],[-.5,.866],[-.5,-.866]])at3('Motor strut',at(0,4.8,0),at(ax*reach,4.8,az*reach),aw,ah)}
  else at3('Motor strut',at(0,4.8,0),at(-(hx-half(z)*.6),6,0),aw*2,ah);
  if(!o.guards)return;
  const k=1/Math.cos(Math.PI/32);
  node('Guard cage','ring',{innerRadius:open*k,outerRadius:open*k+6.2,height:cageH,segments:32,bevel:2.8},at(0,cageY+cageH/2,0),'mattePlastic','main',g);
  const gy=cageTop+3.4,gr=radius*.76;
  node('Guard ring','ring',{innerRadius:gr-.8,outerRadius:gr+.8,height:1.7,segments:24,bevel:0},at(0,gy,0),'mattePlastic','main',g);
  cyl('Guard hub plate',3.4,1.7,at(0,gy,0),'main',g,10);last().material='mattePlastic';
  const spoke=(dx,dz)=>{const l=Math.hypot(dx,dz),e=open+3.4,m=gr+.8;dx/=l;dz/=l;at3('Guard spoke',at(dx*2,gy,dz*2),at(dx*m,gy,dz*m),2.3,1.8);at3('Guard spoke end',at(dx*m,gy,dz*m),at(dx*e,cageTop-.5,dz*e),2.1,1.8)};
  spoke(.62,.79);spoke(-.57,.82);
  at3('Guard spoke',at(1.2,gy,-1.6),at(18,cageTop+1.4,-hz),2.3,1.8);at3('Guard spoke',at(-1.6,gy,-1.6),at(-4,cageTop+1.4,-hz),2.3,1.8);
 });
 if(o.guards)for(const s of [-1,1])box('Guard bridge',[26,1.9,2.6],[s*(hx+7),cageTop+1,0],'main');
 // 6. camera on its pitch gimbal inside the bay
 const cp=[0,12.4*H,53.5*L+o.cameraPosition],cradle=group('Camera cradle',cp);
 for(const s of [-1,1]){beam('Camera mount arm',[s*10,0,1.5],[s*10,0,Math.min(-4,45*L-cp[2]-1)],1.6,5,'camera',cradle);last().material='mattePlastic';cyl('Camera mount pitch bearing',2,3,[s*9.2,0,0],'motor',cradle,8);last().rotation=[0,0,90]}
 const mount=group('Camera pivot',cp);last().rotation=[o.cameraTilt,0,0];last().animation={kind:'gimbal',axis:'x',min:-80,max:35};
 node('Camera housing','roundedBox',{width:18.6,height:18.4,length:12,bevel:4,segments:3},[0,1.9,-.5],'mattePlastic','camera',mount);
 const tube=(name,r,l,z,color,material,n=24)=>{node(name,'cylinder',{radiusBottom:r,radiusTop:r,height:l,segments:n},[0,-.6,z],material,'camera',mount,[90,0,0]);tint(color)};
 tube('Camera lens barrel',8.1,3.4,6.6,'#1c1f21','mattePlastic');tube('Lens ring',6.9,.8,8.3,'#4a5054','darkMetal');
 node('Camera optic','ellipsoid',{width:11.6,height:11.6,length:3.6,segments:16,rings:8},[0,-.6,8.5],'cameraGlass','camera',mount);tint('#1b3f40');
 node('Lens iris','ring',{innerRadius:2.9,outerRadius:3.4,height:.5,segments:16,bevel:0},[0,-.6,9.75],'darkMetal','camera',mount,[90,0,0]);tint('#5b6e70');
 // 7. extras
 if(o.actionCamera){const z=0,ac=group('Action camera mount',[0,top(z)+10,z]);box('Action camera',[26,18,12],[0,0,0],'camera',ac,2);cyl('Action lens',5.5,2,[-6,2,6.5],'camera',ac,14);last().rotation=[90,0,0];box('TPU action mount',[24,4,16],[0,-9.6,0],'accent',ac)}
 if(o.antennas)for(const s of [-1,1]){const z=-34*L,e=[s*18*W,top(z)+26,z-12];beam('Antenna',[s*7*W,top(z)-2.5,z],e,1.6,1.6,'frame');cyl('Antenna cap',2.2,5,e,'accent',null,10)}
 for(const s of [-1,1]){node('Navigation LED','box',{width:4.2,height:2,length:2},[s*5.2*W,lerp(bottom(-58*L),top(-58*L),.82),-59.6*L],'emissiveLED','led')}
 return [[-hx,6,hz],[hx,6,hz],[-hx,6,-hz],[hx,6,-hz]];
}
