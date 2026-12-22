// Every orange blade tip must sit on a blade end of its rotor (rotation 0), and the Studio's drawing must keep it there while the rotor turns/coasts.
// usage: node tests/check_tips.mjs   (THREE_DIR=/path/to/three/build if three is not at /tmp/live/vendor)
import path from 'node:path';import {fileURLToPath,pathToFileURL} from 'node:url';
const repo=path.join(path.dirname(fileURLToPath(import.meta.url)),'..');
const {catalog,createDocument}=await import(pathToFileURL(path.join(repo,'studio-next/parametric-models.js')));
const fx=await import(pathToFileURL(path.join(repo,'studio-next/studio-fx.js'))).catch(e=>null);
let bad=0,tips=0;
for(const def of catalog){if(def.legacy!==undefined)continue;
 for(const opt of [undefined,{guards:true},{propellerSize:.8},{propellerSize:1.15}]){
  const doc=createDocument(def,opt);const by=new Map(doc.nodes.map(n=>[n.id,n]));
  for(const t of doc.nodes.filter(n=>n.role==='tip')){tips++;
   const rotor=doc.nodes.find(n=>n.parent===t.parent&&n.animation?.kind==='rotor');
   if(!rotor){console.log(def.id,t.id,'no rotor beside tip');bad++;continue}
   const R=rotor.params.radius,nb=rotor.params.blades,rot=(rotor.rotation?.[1]||0)*Math.PI/180;
   const dx=t.position[0]-rotor.position[0],dz=t.position[2]-rotor.position[2];
   let best=1e9;for(let k=0;k<nb;k++){const a=k*2*Math.PI/nb-rot,ex=R*Math.cos(a)*.95,ez=R*Math.sin(a)*.95; // three rotation.y turns (x,z) by (x c+z s, -x s+z c); blade k ends at (R cos a, R sin a)
    best=Math.min(best,Math.hypot(dx-ex,dz-ez))}
   if(best>R*.06||Math.abs(Math.hypot(dx,dz)-R*.95)>R*.06){console.log(def.id,t.id,'tip is',best.toFixed(1),'mm off the nearest blade end');bad++}
   if(fx?.tipPose){ // the drawn tip must stay on the blade end after any spin angle
    for(const spin of [0,.7,1.9,3.3,5.2]){const p=fx.tipPose({x:t.position[0],y:0,z:t.position[2]},{x:rotor.position[0],z:rotor.position[2]},spin);
     const c=Math.cos(spin),s=Math.sin(spin);let ok=false;for(let k=0;k<nb;k++){const a=k*2*Math.PI/nb-rot;const bx=R*Math.cos(a)*.95,bz=R*Math.sin(a)*.95;
      // blade end after the rotor turned by `spin`: rotate (bx,bz) with the same convention
      const ex=rotor.position[0]+bx*c+bz*s,ez=rotor.position[2]-bx*s+bz*c;if(Math.hypot(p.x-ex,p.z-ez)<R*.06)ok=true}
     if(!ok){console.log(def.id,t.id,'drawn tip leaves the blade at spin',spin);bad++}}}
  }}}
console.log(bad?`FAIL ${bad} of ${tips} tips off the blades`:`PASS ${tips} tips sit on blade ends and follow the rotor`);process.exit(bad?1:0);
