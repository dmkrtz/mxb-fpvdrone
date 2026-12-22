// Studio presentation effects: LED light emission (glow halos like the in-game "lamps"), hover/glide while the props run,
// the same trick cycle as the in-game menu drone (showroom.h: roll, backflip, loop), and a reflective stage in Studio Quality.
// Purely visual: nothing here changes the model document or the export.
import * as T from 'three';
const TAU=Math.PI*2,cycle=9,trickStart=6,trickLen=2.2;
let glowTexture;
function glow(){if(glowTexture)return glowTexture;const c=document.createElement('canvas');c.width=c.height=64;const g=c.getContext('2d'),r=g.createRadialGradient(32,32,0,32,32,32);
 r.addColorStop(0,'rgba(255,255,255,1)');r.addColorStop(.18,'rgba(255,255,255,.65)');r.addColorStop(.5,'rgba(255,255,255,.14)');r.addColorStop(1,'rgba(255,255,255,0)');g.fillStyle=r;g.fillRect(0,0,64,64);return glowTexture=new T.CanvasTexture(c)}
const smooth=u=>u*u*(3-2*u);
// position of a blade tip that hangs on the motor group while its rotor has turned by `spin` (three.js rotation.y convention) around the rotor axis
export function tipPose(base,pivot,spin){const c=Math.cos(spin),s=Math.sin(spin),x=base.x-pivot.x,z=base.z-pivot.z;return{x:pivot.x+x*c+z*s,y:base.y,z:pivot.z-x*s+z*c}}
export function createFx({scene,ground,ledTiming,ledLevel}){
 let tips=[],rings=[],center=new T.Vector3(),tracked=null,pivot=new T.Vector3(),ext=300,halos=[],tm=0,trickNow=null,lastT=0;
 // soft contact shadow under the drone (no floor reflection)
 const blob=(()=>{const c=document.createElement('canvas');c.width=c.height=128;const g=c.getContext('2d'),r=g.createRadialGradient(64,64,0,64,64,64);r.addColorStop(0,'rgba(0,0,0,.55)');r.addColorStop(.45,'rgba(0,0,0,.22)');r.addColorStop(1,'rgba(0,0,0,0)');g.fillStyle=r;g.fillRect(0,0,128,128);
  const m=new T.Mesh(new T.PlaneGeometry(1,1),new T.MeshBasicMaterial({map:new T.CanvasTexture(c),transparent:true,depthWrite:false,opacity:0}));m.rotation.x=-Math.PI/2;m.renderOrder=-1;scene.add(m);return m})();
 ground.material.depthWrite=false;
 function track(model){
  halos=[];tips=[];rings=[];tracked=model;
  model.position.set(0,0,0);model.quaternion.identity();model.updateMatrixWorld(true);
  const box=new T.Box3().setFromObject(model);box.getCenter(pivot);ext=Math.max(...box.getSize(new T.Vector3()).toArray());
  model.traverse(o=>{if(o.isMesh&&o.userData.ledBase){o.geometry.computeBoundingBox();const s=o.geometry.boundingBox.getSize(new T.Vector3()),size=Math.max(s.x,s.y,s.z);
   const sp=new T.Sprite(new T.SpriteMaterial({map:glow(),color:o.userData.ledBase.clone(),blending:T.AdditiveBlending,transparent:true,depthTest:true,depthWrite:false,opacity:0,toneMapped:false}));
   sp.scale.setScalar(size*4.2);sp.renderOrder=20;sp.userData.fxGlow=true;o.add(sp);halos.push({sprite:sp,mesh:o,size})}});
  // coloured blade tips: solid marks at rest, while spinning they blend into a thin translucent ring at the disc edge (same values as the game: 0.9225..0.9775 of the radius, 48 segments, opacity .35)
  model.traverse(o=>{const n=o.userData?.node;if(!o.isMesh||n?.role!=='tip'||!o.parent)return;
   const rotor=o.parent.children.find(c=>c.userData?.node?.animation?.kind==='rotor');if(!rotor)return;
   tips.push({mesh:o,rotor,base:o.position.clone(),baseRot:o.rotation.y,rot0:(rotor.userData.node.rotation?.[1]||0)*Math.PI/180});
   if(!rotor.userData.fxRing){const R=rotor.userData.node.params.radius,g=new T.RingGeometry(R*.9225,R*.9775,48);g.rotateX(-Math.PI/2);
    const ring=new T.Mesh(g,new T.MeshBasicMaterial({color:new T.Color(n.color),transparent:true,opacity:0,depthWrite:false,side:T.DoubleSide}));ring.position.copy(rotor.position);ring.position.y+=.3;ring.visible=false;o.parent.add(ring);rotor.userData.fxRing=ring;rings.push(ring)}});
 }
 return {
  reset(){tracked=null},
  update(model,time,dt,rpm,{glow:glowOn=true,motion=true,tricks=true,reflect=false,freezeLeds=false}={}){
   if(!model)return;if(model!==tracked)track(model);
   const t=time/1000,m=Math.max(0,Math.min(1,rpm));
   // light emission
   for(const h of halos){const n=h.mesh.userData.node,lv=glowOn?(freezeLeds?ledTiming(n.led).brightness:ledLevel(ledTiming(n.led),time)):0;h.sprite.visible=lv>.001;h.sprite.material.opacity=Math.min(1,lv*.85)}
   for(const t of tips){const k=1-m,spin=t.rotor.rotation.y-t.rot0,p=tipPose(t.base,t.rotor.position,spin);
    t.mesh.position.set(p.x,p.y,p.z);t.mesh.rotation.y=t.baseRot+spin;
    t.mesh.visible=k>.02;const mt=t.mesh.material,u=mt.uniforms;if(u?.alpha)u.alpha.value=k;mt.opacity=k;mt.transparent=k<.999;mt.depthWrite=k>=.999}
   for(const r of rings){r.material.opacity=.35*m;r.visible=m>.01}
   // hover / glide / tricks while the props run
   let yaw=0,rx=0,rz=0,lift=0,off=new T.Vector3();
   if(motion&&m>.001){
    const a=ext*.1;lift=ext*(tricks?.62:.3);
    if(m>.5)tm+=dt;
    off.set(a*(Math.sin(t*.61)+.6*Math.sin(t*1.37+1)),a*.7*(Math.sin(t*1.21)+.55*Math.sin(t*2.3+.5)),a*(Math.sin(t*.47+2)+.6*Math.sin(t*1.13)));
    yaw=.18*Math.sin(t*.31)+.07*Math.sin(t*.83);rz=.07*Math.sin(t*.71+.3)+.03*Math.sin(t*1.7);rx=.04+.05*Math.sin(t*.9)+.02*Math.sin(t*2.1);
    off.multiplyScalar(m);yaw*=m;rz*=m;rx*=m;
    if(tricks&&m>.9){const c=tm%cycle,u=Math.max(0,Math.min(1,(c-trickStart)/trickLen)),e=smooth(u),k=Math.floor(tm/cycle)%3;
     if(c>=trickStart&&u<1){const names=['roll','backflip','loop'];trickNow=names[k];
      if(k===0)rz+=-TAU*e;else if(k===1)rx+=-TAU*e;else{const th=TAU*e,R=ext*.42;rx+=-th;off.x+=Math.sin(yaw)*R*Math.sin(th);off.z+=Math.cos(yaw)*R*Math.sin(th);off.y+=R*(1-Math.cos(th))}}
     else trickNow=null}
   }
   // the drone stays in the picture; the floor sinks away instead, so the trick has room and the camera framing holds
   const planeY=-lift*m;ground.position.y=planeY;
   const q=new T.Quaternion().setFromEuler(new T.Euler(rx,yaw,rz,'YXZ'));
   model.quaternion.copy(q);model.position.copy(off).add(pivot).sub(pivot.clone().applyQuaternion(q));
   center.copy(off).add(pivot);
   blob.visible=reflect;{const h=Math.max(0,model.position.y-planeY),k=ext*(1.6+h/ext*.9);blob.scale.set(k,k,1);blob.position.set(model.position.x,planeY+.3,model.position.z);blob.material.opacity=Math.max(.12,.5/(1+h/ext*2.2))*(m>.001?1:0)}
  },
  get center(){return center},
  get trick(){return trickNow}
 };
}
