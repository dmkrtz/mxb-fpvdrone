"use strict";
function checkLed(n) {
  const v=n.led;
  if(v===undefined)return;
  if(n.material!=='emissiveLED'||!v||typeof v!=='object'||Array.isArray(v))throw Error('Invalid LED settings');
  for(const [k,x] of Object.entries(v)){
    if(k==='mode' && ['steady','blink','flash','double'].includes(x))continue;
    if(k==='brightness' && Number.isFinite(x) && x>=0 && x<=1)continue;
    if(Number.isInteger(x) && (k==='phase' ? x>=0 && x<=39999 : ['on','pause'].includes(k) && x>=40 && x<=10000))continue;
    throw Error('Invalid LED '+k);
  }
}
// Model-only validator. Authentication, room authorization and hash handling remain unchanged.
const scalarFields={box:'width height length',beveledBox:'width height length bevel segments',roundedBox:'width height length bevel segments',taperedBox:'width height length frontWidth frontHeight',wedge:'width height length frontHeight',cylinder:'radiusBottom radiusTop height segments',ellipsoid:'width height length segments rings',profileHull:'segments sections',taperedArm:'start end startWidth endWidth startHeight endHeight roll bevel segments',ring:'innerRadius outerRadius height segments bevel',capsule:'width height length segments',propeller:'radius blades chord thickness tip',legacyArm:'x0 z0 x1 z1 w0 w1 y thickness',group:''};
const mats=new Set(['mattePlastic','glossyPlastic','carbon','rubber','aluminium','darkMetal','cameraGlass','transparent','emissiveLED']);
const num=(v,lo,hi)=>typeof v==='number'&&Number.isFinite(v)&&v>=lo&&v<=hi;
const vec=(v,lo,hi)=>Array.isArray(v)&&v.length===3&&v.every(x=>num(x,lo,hi));
function cleanParametric(o){
 if(o.fmt!=='mxbfpv2-parametric'||o.version!==1||o.units!=='mm'||o.axes!=='x-right,y-up,z-forward'||typeof o.name!=='string'||o.name.length>120||/[\u0000-\u001f<>"\\]/.test(o.name)||!num(o.budget,500,4000)||!Array.isArray(o.nodes)||!o.nodes.length||o.nodes.length>512)throw Error('parametric envelope');
 const ids=new Map();let upperCost=0;
 const nodes=o.nodes.map(n=>{
  if(!n||typeof n.id!=='string'||!n.id||n.id.length>64||ids.has(n.id)||typeof n.name!=='string'||n.name.length>120||!Object.hasOwn(scalarFields,n.shape)||!vec(n.position,-5000,5000)||!vec(n.rotation,-3600,3600)||!vec(n.scale,-10,10)||n.scale.some(x=>Math.abs(x)<.01)||!mats.has(n.material)||!/^#[0-9a-f]{6}$/i.test(n.color)||n.parent!==null&&typeof n.parent!=='string')throw Error('parametric node');
  const fields=scalarFields[n.shape].split(' ').filter(Boolean),p=n.params;if(!p||typeof p!=='object'||Array.isArray(p)||Object.keys(p).length!==fields.length)throw Error('parametric fields');const params={};
  for(const key of fields){const v=p[key];if(key==='start'||key==='end'){if(!vec(v,-2500,2500))throw Error('arm endpoint');params[key]=v.slice();continue}if(key==='sections'){if(!Array.isArray(v)||v.length<2||v.length>16)throw Error('sections');let last=-2501;params.sections=v.map(s=>{if(!s||Object.keys(s).length!==8||!num(s.z,-2500,2500)||s.z<=last||!num(s.width,.1,2000)||!num(s.height,.1,1000)||!num(s.x,-1000,1000)||!num(s.y,-1000,1000)||!num(s.top,0,500)||!num(s.bottom,0,500)||!num(s.roundness,0,1))throw Error('profile section');last=s.z;return{z:s.z,width:s.width,height:s.height,y:s.y,x:s.x,top:s.top,bottom:s.bottom,roundness:s.roundness}});continue}if(!num(v,-2500,2500))throw Error('scalar');if(['segments','rings','blades'].includes(key)){const low=key==='rings'||key==='blades'?2:['cylinder','ring','ellipsoid'].includes(n.shape)?3:1,high=key==='blades'?5:key==='segments'&&['profileHull','roundedBox','beveledBox','capsule','taperedArm'].includes(n.shape)?3:32;if(!Number.isInteger(v)||v<low||v>high)throw Error('segments')}else if(!['roll','x0','x1','z0','z1','y'].includes(key)&&(v<0||v===0&&!['bevel','tip','radiusBottom','radiusTop'].includes(key)))throw Error('positive size');params[key]=v}
  if(n.shape==='ring'&&p.innerRadius>=p.outerRadius||n.shape==='cylinder'&&!p.radiusBottom&&!p.radiusTop||n.shape==='taperedArm'&&Math.hypot(...p.start.map((x,i)=>x-p.end[i]))<.01)throw Error('degenerate primitive');
  let cost=0;switch(n.shape){case 'group':break;case 'box':case 'taperedBox':case 'wedge':cost=12;break;case 'legacyArm':cost=8;break;case 'cylinder':cost=4*p.segments;break;case 'ring':cost=(p.bevel?16:8)*p.segments;break;case 'ellipsoid':cost=2*p.segments*(p.rings-1);break;case 'profileHull':cost=16*p.segments*(p.sections.length-1)+2*(8*p.segments-2);break;case 'taperedArm':cost=16*p.segments+2*(8*p.segments-2);break;case 'propeller':cost=8*p.blades;break;default:cost=16*p.segments*(2*(p.segments+1)-1)+2*(8*p.segments-2)}upperCost+=cost;if(upperCost>20000)throw Error('parametric cost');
  const out={id:n.id,name:n.name,parent:n.parent,shape:n.shape,params,position:n.position.slice(),rotation:n.rotation.slice(),scale:n.scale.slice(),material:n.material,color:n.color};checkLed(n);if(n.led)out.led={...n.led};if(n.visible!==undefined){if(typeof n.visible!=='boolean')throw Error('visibility');out.visible=n.visible}
  if(n.animation){const a=n.animation;if(a.kind==='rotor'&&n.shape==='propeller'&&[1,-1].includes(a.direction))out.animation={kind:'rotor',direction:a.direction};else if(a.kind==='gimbal'&&n.shape==='group'&&['x','y','z'].includes(a.axis)&&num(a.min,-180,180)&&num(a.max,-180,180)&&a.min<a.max)out.animation={kind:'gimbal',axis:a.axis,min:a.min,max:a.max};else throw Error('animation')}
  ids.set(n.id,out);return out;
 });
 for(const n of nodes){let current=n,seen=new Set();while(current){if(seen.has(current.id)||seen.size>=32)throw Error('hierarchy');seen.add(current.id);if(current.parent!==null&&!ids.has(current.parent))throw Error('missing parent');current=ids.get(current.parent)}}
 // Only renderer fields are relayed: source editor metadata and unknown resources are stripped.
 return{fmt:'mxbfpv2-parametric',version:1,name:o.name,modelId:typeof o.modelId==='string'?o.modelId.slice(0,64):'remote',units:'mm',axes:'x-right,y-up,z-forward',budget:o.budget,nodes};
}
module.exports={cleanParametric};
