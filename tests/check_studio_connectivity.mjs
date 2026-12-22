// Connectivity check for Studio models: every visible solid part must touch or overlap
// the rest of the airframe (transitively), also at slider extremes.
// usage: node tests/check_studio_connectivity.mjs [--verbose]
import {catalog,createDocument} from '../studio-next/parametric-models.js';
import {generate} from '../studio-next/geometry.js';

const TOL=0.6; // mm of allowed gap (surface to surface)
const rotX=a=>[[1,0,0],[0,Math.cos(a),-Math.sin(a)],[0,Math.sin(a),Math.cos(a)]];
const rotY=a=>[[Math.cos(a),0,Math.sin(a)],[0,1,0],[-Math.sin(a),0,Math.cos(a)]];
const rotZ=a=>[[Math.cos(a),-Math.sin(a),0],[Math.sin(a),Math.cos(a),0],[0,0,1]];
const mm=(a,b)=>a.map((r,i)=>[0,1,2].map(j=>r[0]*b[0][j]+r[1]*b[1][j]+r[2]*b[2][j]));
// three.js Euler 'XYZ': R = Rx*Ry*Rz
function local(n){const d=Math.PI/180,R=mm(mm(rotX(n.rotation[0]*d),rotY(n.rotation[1]*d)),rotZ(n.rotation[2]*d));
 return {R:R.map((r,i)=>r.map((v,j)=>v*n.scale[j])),t:n.position};}
function compose(p,c){return {R:mm(p.R,c.R),t:p.R.map((r,i)=>r[0]*c.t[0]+r[1]*c.t[1]+r[2]*c.t[2]+p.t[i])}}
const apply=(m,v)=>m.R.map((r,i)=>r[0]*v[0]+r[1]*v[1]+r[2]*v[2]+m.t[i]);

export function worldParts(doc){
 const byId=new Map(doc.nodes.map(n=>[n.id,n])),cache=new Map();
 const world=n=>{if(cache.has(n.id))return cache.get(n.id);const l=local(n),w=n.parent?compose(world(byId.get(n.parent)),l):l;cache.set(n.id,w);return w};
 const hidden=n=>n.visible===false||(n.parent&&hidden(byId.get(n.parent)));
 const parts=[];
 for(const n of doc.nodes){if(n.shape==='group'||hidden(n))continue;
  const g=generate(n.shape,n.params),m=world(n),tris=[];
  for(let i=0;i<g.positions.length;i+=9)tris.push([0,3,6].map(o=>apply(m,[g.positions[i+o],g.positions[i+o+1],g.positions[i+o+2]])));
  parts.push({node:n,tris,origin:m.t,R:m.R});}
 return parts;
}
// sample points on triangles (<= step mm apart) so two meshes that touch or overlap share close samples
function samples(tris,step=2){const out=[];for(const [a,b,c] of tris){const e=Math.max(dist(a,b),dist(b,c),dist(c,a)),k=Math.min(12,Math.max(1,Math.ceil(e/step)));
 for(let i=0;i<=k;i++)for(let j=0;j<=k-i;j++){const u=i/k,v=j/k,w=1-u-v;out.push([0,1,2].map(d=>a[d]*u+b[d]*v+c[d]*w))}}return out}
const dist=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
const bbox=pts=>{const lo=[1e9,1e9,1e9],hi=[-1e9,-1e9,-1e9];for(const p of pts)for(let d=0;d<3;d++){lo[d]=Math.min(lo[d],p[d]);hi[d]=Math.max(hi[d],p[d])}return {lo,hi}};
const inside=(p,bb,e=0)=>[0,1,2].every(d=>p[d]>=bb.lo[d]-e&&p[d]<=bb.hi[d]+e);
// ray parity point-in-mesh (+X ray, Moller-Trumbore); meshes are closed lofts
function inMesh(p,tris){let c=0;for(const [a,b,d] of tris){const e1=[b[0]-a[0],b[1]-a[1],b[2]-a[2]],e2=[d[0]-a[0],d[1]-a[1],d[2]-a[2]];
 const h=[0,-e2[2],e2[1]],det=e1[0]*h[0]+e1[1]*h[1]+e1[2]*h[2];if(Math.abs(det)<1e-9)continue;const f=1/det,s=[p[0]-a[0],p[1]-a[1],p[2]-a[2]],u=f*(s[0]*h[0]+s[1]*h[1]+s[2]*h[2]);if(u<0||u>1)continue;
 const q=[s[1]*e1[2]-s[2]*e1[1],s[2]*e1[0]-s[0]*e1[2],s[0]*e1[1]-s[1]*e1[0]],v=f*q[0];if(v<0||u+v>1)continue;const t=f*(e2[0]*q[0]+e2[1]*q[1]+e2[2]*q[2]);if(t>1e-6)c++}return c%2===1}
function touch(A,B){ // true if surfaces within TOL, or one part's centroid-sample lies inside the other's (convex-ish) volume
 const ba=A.bb,bb=B.bb;if([0,1,2].some(d=>ba.lo[d]>bb.hi[d]+TOL||bb.lo[d]>ba.hi[d]+TOL))return false;
 const grid=new Map(),key=p=>p.map(v=>Math.floor(v/TOL)).join();
 const near=(p,b)=>inside(p,b,TOL);
 for(const p of B.pts){if(!near(p,ba))continue;const k=key(p),l=grid.get(k);if(l)l.push(p);else grid.set(k,[p])}
 if(grid.size)for(const p of A.pts){if(!near(p,bb))continue;const k=p.map(v=>Math.floor(v/TOL));for(let x=-1;x<=1;x++)for(let y=-1;y<=1;y++)for(let z=-1;z<=1;z++){const l=grid.get((k[0]+x)+','+(k[1]+y)+','+(k[2]+z));if(l)for(const q of l)if(dist(p,q)<=TOL)return true}}
 // volume overlap without surface proximity (one part buried inside the other)
 for(const [X,Y] of [[A,B],[B,A]])for(let i=0;i<X.pts.length;i++)if(inside(X.pts[i],Y.bb)&&inMesh(X.pts[i],Y.tris))return true;
 return false}

export function check(doc){
 const parts=worldParts(doc);for(const p of parts){p.pts=samples(p.tris);p.bb=bbox(p.pts)}
 // propellers are spinning blades: they connect through their hub to the motor cap (treat as connected if blade root touches)
 const n=parts.length,par=[...Array(n).keys()],find=i=>par[i]===i?i:(par[i]=find(par[i]));
 for(let i=0;i<n;i++)for(let j=i+1;j<n;j++)if(touch(parts[i],parts[j]))par[find(i)]=find(j);
 const sizes=new Map();for(let i=0;i<n;i++)sizes.set(find(i),(sizes.get(find(i))||0)+1);
 const main=[...sizes.entries()].sort((a,b)=>b[1]-a[1])[0][0];
 return parts.filter((p,i)=>find(i)!==main).map(p=>p.node.name+' ['+p.node.id+']');
}
// LEDs must be visible from outside: some point of the LED has a clear ray upward (+Y) or backward (-Z) to the open air.
function rayHits(o,d,tris){for(const [a,b,c] of tris){const e1=b.map((v,i)=>v-a[i]),e2=c.map((v,i)=>v-a[i]),h=[d[1]*e2[2]-d[2]*e2[1],d[2]*e2[0]-d[0]*e2[2],d[0]*e2[1]-d[1]*e2[0]],det=e1[0]*h[0]+e1[1]*h[1]+e1[2]*h[2];if(Math.abs(det)<1e-9)continue;const f=1/det,sv=o.map((v,i)=>v-a[i]),u=f*(sv[0]*h[0]+sv[1]*h[1]+sv[2]*h[2]);if(u<0||u>1)continue;const q=[sv[1]*e1[2]-sv[2]*e1[1],sv[2]*e1[0]-sv[0]*e1[2],sv[0]*e1[1]-sv[1]*e1[0]],v=f*(d[0]*q[0]+d[1]*q[1]+d[2]*q[2]);if(v<0||u+v>1)continue;if(f*(e2[0]*q[0]+e2[1]*q[1]+e2[2]*q[2])>0.05)return true}return false}
export function hiddenLeds(doc){const parts=worldParts(doc),others=parts.filter(p=>p.node.material!=='emissiveLED'&&!p.node.animation&&p.node.shape!=='propeller').flatMap(p=>p.tris),bad=[];
 for(const p of parts.filter(p=>p.node.material==='emissiveLED')){const pts=samples(p.tris,1.5);const vis=pts.filter(q=>!rayHits(q,[0,1,0],others)||!rayHits(q,[0,0,-1],others)).length/pts.length;if(vis<.15)bad.push(p.node.id+' ('+Math.round(vis*100)+'% visible)')}return bad}
// Propeller clearance: nothing may reach into a rotor's swept disc (radius + CLEAR, thickness +-CLEAR in height), except its own hub.
const CLEAR=1.5;
export function propellerIntrusions(doc){
 const parts=worldParts(doc),out=[],byId=new Map(parts.map(p=>[p.node.id,p]));
 const props=parts.filter(p=>p.node.animation?.kind==='rotor');
 for(const pr of props){
  // everything is measured in the rotor's own frame, so tilted motors are checked against their tilted disc
  const loc=q=>{const d=[q[0]-pr.origin[0],q[1]-pr.origin[1],q[2]-pr.origin[2]];return [0,1,2].map(j=>pr.R[0][j]*d[0]+pr.R[1][j]*d[1]+pr.R[2][j]*d[2])};
  const pts=pr.tris.flat().map(loc),cx=0,cy=0,cz=0;
  const R=Math.max(...pts.map(q=>Math.hypot(q[0]-cx,q[2]-cz))),hub=Math.max(R*.25,14);
  for(const other of parts){if(other===pr||/prop tip/i.test(other.node.name))continue; // coloured tips blend into a translucent ring while spinning (studio-fx.js)

   // hub parts of the same motor are allowed inside the hub radius only
   const hits=samples(other.tris,1.5).filter(p=>{const q=loc(p),d=Math.hypot(q[0]-cx,q[2]-cz);if(Math.abs(q[1]-cy)>CLEAR)return false;if(other.node.animation?.kind==='rotor')return d<R+CLEAR;return d<R+CLEAR&&!(d<hub&&/hub|cap|bell|lower|prop tip/i.test(other.node.name))});
   if(hits.length)out.push(other.node.name+' ['+other.node.id+'] in disc of '+pr.node.id)}}
 return [...new Set(out)];
}
// All variants stay inside the real Studio slider ranges (arm length .85-1.4, arm thickness .65-1.6, body .8-1.25, motor .75-1.3, propeller .75-1.15,
// camera position -10..15, camera tilt -65..35); optional parts are switched on in most of them.
const variants=[{},
 {armLength:.85,armThickness:.65,bodyWidth:.8,bodyHeight:.8,bodyLength:.8,motorSize:.75,propellerSize:.75},
 {armLength:1.4,armThickness:1.6,bodyWidth:1.25,bodyHeight:1.25,bodyLength:1.25,motorSize:1.3,propellerSize:1.15},
 {armLength:1.4,bodyWidth:.8,bodyLength:1.25},
 {armLength:.85,bodyWidth:1.25,bodyHeight:1.25},
 {cameraPosition:15,cameraTilt:-65},{cameraPosition:-10,cameraTilt:35},
 {armLength:.85,armThickness:.65,bodyWidth:.8,bodyHeight:.8,bodyLength:.8,motorSize:.75,propellerSize:.75,guards:true,antennas:true,actionCamera:true,blades:5},
 {armLength:1.4,armThickness:1.6,bodyWidth:1.25,bodyHeight:1.25,bodyLength:1.25,motorSize:1.3,propellerSize:1.15,cameraPosition:15,cameraTilt:35,guards:true,antennas:true,actionCamera:true,blades:4},
 {armLength:.85,bodyWidth:1.25,bodyHeight:.8,bodyLength:1.25,guards:true,antennas:true,actionCamera:true,landingGear:false,battery:false},
 {armLength:1.4,bodyWidth:.8,bodyHeight:1.25,bodyLength:.8,guards:false,accessories:false}];
if(process.argv[1].endsWith('check_studio_connectivity.mjs')){
 let bad=0,total=0;const verbose=process.argv.includes('--verbose');
 for(const def of catalog){if(def.legacy!==undefined)continue;if(process.env.ONLY&&!process.env.ONLY.split(',').includes(def.id))continue;for(const [vi,v] of variants.entries()){if(process.env.VARIANTS&&!process.env.VARIANTS.split(',').includes(String(vi)))continue;total++;let doc;try{doc=createDocument(def,v)}catch(e){console.log('ERR',def.id,vi,e.message);bad++;continue}
  const f=check(doc).concat(propellerIntrusions(doc).map(x=>'IN-DISC '+x)).concat(hiddenLeds(doc).map(x=>'HIDDEN '+x));if(f.length){bad++;console.log(def.id,'variant',vi,'floating:',f.length);if(verbose||vi===0)console.log('   '+f.join('\n   '))}}}
 console.log(bad?`FAIL ${bad}/${total} model variants have floating parts`:`PASS ${total} model variants fully connected`);process.exit(bad?1:0)}
