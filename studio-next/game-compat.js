import * as T from './vendor/three.module.js';
import {generate,defaults} from './geometry.js';
import {MATERIALS,clone,validate} from './parametric.js?v=led-72-1';
const materialMap={mattePlastic:'plastic',glossyPlastic:'plastic',carbon:'carbon',rubber:'rubber',aluminium:'silver',darkMetal:'metal',cameraGlass:'glass',transparent:'glass',emissiveLED:'light'};
export function validateV1(v){
 if(v?.fmt!=='mxbfpv1')throw Error('Expected mxbfpv1');if(new TextEncoder().encode(JSON.stringify(v)).length>262144)throw Error('Game file exceeds 256 KiB');
 const nums=(a,n,min,max)=>Array.isArray(a)&&a.length===n&&a.every(x=>Number.isFinite(x)&&x>=min&&x<=max);
 if(!v.props||!Number.isFinite(v.props.R)||v.props.R<3||v.props.R>150||!Number.isFinite(v.props.y)||v.props.y<0||v.props.y>100||!nums(v.props.color,3,0,1)||!Array.isArray(v.props.hubs)||!v.props.hubs.length||v.props.hubs.length>8||!v.props.hubs.every(h=>nums(h,3,-500,500)))throw Error('Invalid game propellers');
 if(!Array.isArray(v.parts)||!v.parts.length||v.parts.length>3000)throw Error('Invalid game parts');let cost=0;
 for(const p of v.parts){if(!nums(p.c,3,0,1))throw Error('Invalid game colour');const count=p.s==='box'?6:p.s==='arm'?8:p.s==='cyl'?[6,7]:0;if(!count||!nums(p.a,Array.isArray(count)?p.a.length:count,-500,500)||Array.isArray(count)&&!count.includes(p.a.length))throw Error('Invalid game primitive');if(p.s==='box'&&p.a.slice(3).some(x=>x<0))throw Error('Negative box size');if(p.s==='cyl'&&(p.a.slice(3,6).some(x=>x<0)||p.a[3]>300||p.a[4]>300||p.a.length===7&&(p.a[6]<3||p.a[6]>48)))throw Error('Invalid cylinder size');if(p.r&&(!nums(p.r,3,-500,500)||Math.abs(p.r[2])>180))throw Error('Invalid game tilt');cost+=p.s==='cyl'?(p.a[6]||16)*2:6}if(cost>40000)throw Error('Game geometry cost exceeded');return v;
}
export function fromV1(input,id='imported-v1'){
 const raw=validateV1(clone(input));const doc={fmt:'mxbfpv2-parametric',version:1,name:String(raw.name||'Imported drone').slice(0,120),modelId:id,units:'mm',axes:'x-right,y-up,z-forward',budget:4000,options:{legacyTransformVersion:2,...(input.studio?.model?{legacyModel:clone(input.studio.model)}:{})},materials:clone(MATERIALS),nodes:[],motors:[],plugin:{current:false,requires:'Original mxbfpv1 or compatible export'}};
 const color=a=>'#'+new T.Color().setRGB(...a).getHexString();let serial=0;const groups=new Map();
 const base=(name,shape,params,position,mat,c,parent=null,rotation=[0,0,0])=>{const n={id:'v1-'+serial++,name,shape,params,position,rotation,scale:[1,1,1],material:mat,color:c,parent,role:mat==='cameraGlass'?'camera':'main'};doc.nodes.push(n);return n};
 for(const p of raw.parts){let parent=null;const a=p.a;let position=p.s==='box'?a.slice(0,3):p.s==='cyl'?[a[0],a[1]+a[5]/2,a[2]]:[0,0,0];if(p.r){const key=JSON.stringify([p.r,p.pk]);if(!groups.has(key)){const group=base('Original tilt pivot','group',{},[0,p.r[0],p.r[1]],'mattePlastic','#555555',null,[-p.r[2],0,0]);if(p.pk)group.role='original-camera-'+p.pk;groups.set(key,group.id)}parent=groups.get(key)}
 const params=p.s==='box'?{width:a[3]*2,height:a[4]*2,length:a[5]*2}:p.s==='cyl'?{radiusBottom:a[3],radiusTop:a[4],height:a[5],segments:a[6]||16}:{x0:a[0],z0:a[1],x1:a[2],z1:a[3],w0:a[4],w1:a[5],y:a[6],thickness:a[7]};
 const shape=p.s==='box'?'box':p.s==='cyl'?'cylinder':'legacyArm';const mat=Object.entries(materialMap).find(([,v])=>v===p.m)?.[0]||'mattePlastic';base('Original '+p.s,shape,params,position,mat,color(p.c),parent)}
 raw.props.hubs.forEach(([x,z,d],i)=>{const g=base('Motor '+(i+1),'group',{},[x,raw.props.y-1,z],'darkMetal','#555555'),n=base('Original propeller','propeller',{...defaults.propeller,radius:raw.props.R,blades:3},[0,0,0],'mattePlastic',color(raw.props.color),g.id);n.animation={kind:'rotor',direction:d<0?-1:1};doc.motors.push({node:g.id,rotor:n.id,position:[x,raw.props.y-1,z],radius:raw.props.R,direction:d<0?-1:1,pusher:false})});return clone(doc);
}
// Before version 2, the importer subtracted the mount translation from already-local
// primitive coordinates. Repair that one offset once, retaining component edits.
export function repairLegacyTransforms(source){
 const doc=clone(source);if(doc.options?.legacyTransformVersion>=2)return doc;
 const mounts=new Map(doc.nodes.filter(n=>n.shape==='group'&&n.name==='Original tilt pivot'&&n.id.startsWith('v1-')).map(n=>[n.id,n]));
 if(!mounts.size)return doc;
 for(const n of doc.nodes){const mount=mounts.get(n.parent);if(mount&&n.id.startsWith('v1-')){n.position[1]+=mount.position[1];n.position[2]+=mount.position[2]}}
 doc.options={...doc.options,legacyTransformVersion:2};return doc;
}
function worldNodes(doc){const nodes=new Map(doc.nodes.map(n=>[n.id,n])),cache=new Map();const get=n=>{if(cache.has(n.id))return cache.get(n.id);const m=new T.Matrix4().compose(new T.Vector3(...n.position),new T.Quaternion().setFromEuler(new T.Euler(...n.rotation.map(x=>x*Math.PI/180))),new T.Vector3(...n.scale));if(n.parent)m.premultiply(get(nodes.get(n.parent)));cache.set(n.id,m);return m};const visible=n=>n.visible!==false&&(!n.parent||visible(nodes.get(n.parent)));return doc.nodes.filter(n=>n.shape!=='group'&&visible(n)).map(n=>({n,m:get(n)}))}
export function exportGame(source,{maxParts=240}={}){
 validate(source);const doc=clone(source),warnings=['Current-plugin conversion: stepped hulls/ducts, fixed three-blade rotors and one shared rotor height. Keep the project JSON for lossless editing.'];
 if(doc.nodes.some(n=>n.led))warnings.push('Legacy export cannot represent LED timing or brightness. Use the LED test plugin and native export.');
 // The current plugin has one rotor height. Move complete motor assemblies and arm endpoints together.
 const rotorHeights=doc.motors.map(m=>{const g=doc.nodes.find(n=>n.id===m.node),r=doc.nodes.find(n=>n.id===m.rotor);return g.position[1]+r.position[1]});const common=rotorHeights.length?Math.max(...rotorHeights):25;
 for(const motor of doc.motors){const group=doc.nodes.find(n=>n.id===motor.node),rotor=doc.nodes.find(n=>n.id===motor.rotor),old=group.position[1],dy=common-(old+rotor.position[1]);group.position[1]+=dy;for(const arm of doc.nodes.filter(n=>n.shape==='taperedArm'&&!n.parent)){if(Math.hypot(arm.params.end[0]-group.position[0],arm.params.end[2]-group.position[2])<2)arm.params.end[1]+=dy}}
 const entries=worldNodes(doc).filter(({n})=>n.animation?.kind!=='rotor'),bounds=new T.Box3();for(const {n,m}of entries){const g=generate(n.shape,n.params);for(let i=0;i<g.positions.length;i+=3)bounds.expandByPoint(new T.Vector3(...g.positions.slice(i,i+3)).applyMatrix4(m))}
 const extent=Math.max(...bounds.min.toArray().map(Math.abs),...bounds.max.toArray().map(Math.abs),common*5),scale=Math.min(1,440/(extent||1),99/Math.max(1,common));if(scale<.999)warnings.push('Game size scaled to '+Math.round(scale*100)+'% to stay inside the current plugin limits.');
 const transformed=entries.map(({n,m})=>{m.premultiply(new T.Matrix4().makeScale(scale,scale,scale));const g=generate(n.shape,n.params),ps=[];const box=new T.Box3();for(let i=0;i<g.positions.length;i+=3){const p=new T.Vector3(...g.positions.slice(i,i+3)).applyMatrix4(m);ps.push(...p.toArray());box.expandByPoint(p)}return {n,m,ps,box}});
 const rgb=n=>{const c=new T.Color(n.color);return [c.r,c.g,c.b].map(x=>+x.toFixed(5))};const rnd=a=>a.map(x=>+x.toFixed(3));
 let pitch=Math.max(2,bounds.getSize(new T.Vector3()).length()*scale/70),parts=[];
 for(let attempt=0;attempt<14;attempt++){
 parts=[];
 for(const {n,m,ps,box}of transformed){const e=m.elements,axisAligned=[1,2,4,6,8,9].every(i=>Math.abs(e[i])<1e-7),size=box.getSize(new T.Vector3()),center=box.getCenter(new T.Vector3()),base={m:materialMap[n.material],c:rgb(n)};
 if(axisAligned&&n.shape==='box'){parts.push({...base,s:'box',a:rnd([...center.toArray(),...size.multiplyScalar(.5).toArray()])});continue}
 if(axisAligned&&n.shape==='cylinder'&&Math.abs(Math.abs(e[0])-Math.abs(e[10]))<1e-7){parts.push({...base,s:'cyl',a:rnd([center.x,box.min.y,center.z,n.params.radiusBottom*Math.abs(e[0]),n.params.radiusTop*Math.abs(e[0]),size.y,n.params.segments])});continue}
 // Rasterize vertical solid intervals; merge equal adjacent intervals along X.
 const nx=Math.max(1,Math.ceil(size.x/pitch)),nz=Math.max(1,Math.ceil(size.z/pitch)),dx=size.x/nx,dz=size.z/nz;if(dx<1e-6||dz<1e-6)continue;
 for(let iz=0;iz<nz;iz++){let run=null;const flush=()=>{if(run)parts.push({...base,s:'box',a:rnd([(run.x0+run.x1)/2,(run.lo+run.hi)/2,box.min.z+(iz+.5)*dz,(run.x1-run.x0)/2,Math.max(.05,(run.hi-run.lo)/2),dz/2])});run=null};
 for(let ix=0;ix<nx;ix++){const x=box.min.x+(ix+.5)*dx,z=box.min.z+(iz+.5)*dz,hits=[];for(let j=0;j<ps.length;j+=9){const ax=ps[j],az=ps[j+2],bx=ps[j+3],bz=ps[j+5],cx=ps[j+6],cz=ps[j+8],det=(bz-cz)*(ax-cx)+(cx-bx)*(az-cz);if(Math.abs(det)<1e-8)continue;const u=((bz-cz)*(x-cx)+(cx-bx)*(z-cz))/det,v=((cz-az)*(x-cx)+(ax-cx)*(z-cz))/det;if(u>=-1e-7&&v>=-1e-7&&u+v<=1.0000001)hits.push(u*ps[j+1]+v*ps[j+4]+(1-u-v)*ps[j+7])}
 const unique=[...new Set(hits.map(y=>Math.round(y*10000)/10000))].sort((a,b)=>a-b);if(unique.length<2){flush();continue}for(let h=0;h+1<unique.length;h+=2){const lo=Math.floor(unique[h]/(pitch/4))*pitch/4,hi=Math.ceil(unique[h+1]/(pitch/4))*pitch/4;if(run&&Math.abs(run.lo-lo)<1e-4&&Math.abs(run.hi-hi)<1e-4&&h===0)run.x1=box.min.x+(ix+1)*dx;else{flush();run={x0:box.min.x+ix*dx,x1:box.min.x+(ix+1)*dx,lo,hi}}if(h+2<unique.length)flush()}}
 flush()}
 }
 if(parts.length<=maxParts)break;pitch*=1.35;
 }
 if(!parts.length||parts.length>maxParts)throw Error('This construction cannot fit the current-plugin compatibility budget. Reduce its complexity.');
 const uniqueMotors=doc.motors.filter((m,i,all)=>all.findIndex(x=>x.node===m.node)===i);if(uniqueMotors.length!==doc.motors.length)warnings.push('Coaxial rotor pairs are combined into one rotor per arm.');const hubs=uniqueMotors.slice(0,8).map(m=>{const n=doc.nodes.find(n=>n.id===m.node);return [n.position[0]*scale,n.position[2]*scale,m.direction]});if(!hubs.length)hubs.push([0,0,1]);
 const radius=doc.motors.length?Math.max(3,Math.min(150,...doc.motors.map(m=>m.radius*scale))):3,bodyColor=source.nodes.find(n=>n.role==='propeller')?.color||'#222222',color=new T.Color(bodyColor);
 const project=JSON.stringify(source),chunks=project.match(/[\s\S]{1,160}/g)||[];
 const out={fmt:'mxbfpv1',name:source.name.replace(/[^a-zA-Z0-9 .-]/g,'').slice(0,32),props:{R:+radius.toFixed(3),y:+Math.max(0,Math.min(100,common*scale+1)).toFixed(3),hubs:hubs.map(rnd),color:[color.r,color.g,color.b]},parts,studioNext:{version:1,chunks}};validateV1(out);return {file:out,warnings,scale,pitch,triangles:parts.reduce((s,p)=>s+(p.s==='box'?12:p.s==='arm'?8:4*(p.a[6]||16)),0)+out.props.hubs.length*30};
}
export function recoverProject(file){if(!Array.isArray(file.studioNext?.chunks))return null;const doc=JSON.parse(file.studioNext.chunks.join(''));validate(doc);return doc}
// Preserve native v1 primitives and X-pivot groups when an imported original is edited.
export function nativeGame(document){
 const nodes=new Map(document.nodes.map(n=>[n.id,n]));if(document.nodes.some(n=>!n.id.startsWith('v1-')))return null;
 const parts=[];for(const n of document.nodes){if(n.shape==='group'||n.animation?.kind==='rotor'||n.visible===false||(n.parent&&nodes.get(n.parent)?.visible===false))continue;if(!['box','cylinder','legacyArm'].includes(n.shape)||n.rotation.some(Math.abs)||n.scale.some(x=>x!==1))return null;const p=n.parent?nodes.get(n.parent):null;if(p&&(p.parent||p.rotation[1]||p.rotation[2]||p.scale.some(x=>x!==1)))return null;const center=n.position,a=n.params;const values=n.shape==='box'?[...center,a.width/2,a.height/2,a.length/2]:n.shape==='cylinder'?[center[0],center[1]-a.height/2,center[2],a.radiusBottom,a.radiusTop,a.height,a.segments]:[a.x0+center[0],a.z0+center[2],a.x1+center[0],a.z1+center[2],a.w0,a.w1,a.y+center[1],a.thickness];const c=new T.Color(n.color);parts.push({s:n.shape==='box'?'box':n.shape==='cylinder'?'cyl':'arm',m:materialMap[n.material],c:[c.r,c.g,c.b],a:values,...(p?{r:[p.position[1],p.position[2],-p.rotation[0]],...(p.role?.startsWith('original-camera-')?{pk:+p.role.split('-').at(-1)}:{})}:{})})}
 const m=document.motors;if(!m.length)return null;const c=new T.Color(document.nodes.find(n=>n.animation?.kind==='rotor').color),radius=m[0].radius,y=m[0].position[1]+1;if(m.some(x=>Math.abs(x.radius-radius)>1e-5||Math.abs(x.position[1]+1-y)>1e-5))return null;
 const file={fmt:'mxbfpv1',name:document.name,props:{R:radius,y,hubs:m.map(x=>[x.position[0],x.position[2],x.direction]),color:[c.r,c.g,c.b]},parts,studioNext:{version:1,chunks:JSON.stringify(document).match(/[\s\S]{1,160}/g)}};validateV1(file);return {file,warnings:document.nodes.some(n=>n.led)?['Legacy export cannot represent LED timing or brightness. Use the LED test plugin and native export.']:[],scale:1,triangles:parts.reduce((s,p)=>s+(p.s==='box'?12:p.s==='arm'?8:4*(p.a[6]||16)),0)+m.length*30};
}
