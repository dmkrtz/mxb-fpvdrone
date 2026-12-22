// Studio presentation effects: LED light emission (glow halos like the in-game "lamps"), hover/glide while the props run,
// the same trick cycle as the in-game menu drone (showroom.h: roll, backflip, loop), and a reflective stage in Studio Quality.
// Purely visual: nothing here changes the model document or the export.
import * as T from 'three';
const TAU=Math.PI*2,cycle=9,trickStart=6,trickLen=2.2;
let glowTexture;
function glow(){if(glowTexture)return glowTexture;const c=document.createElement('canvas');c.width=c.height=64;const g=c.getContext('2d'),r=g.createRadialGradient(32,32,0,32,32,32);
 r.addColorStop(0,'rgba(255,255,255,1)');r.addColorStop(.18,'rgba(255,255,255,.65)');r.addColorStop(.5,'rgba(255,255,255,.14)');r.addColorStop(1,'rgba(255,255,255,0)');g.fillStyle=r;g.fillRect(0,0,64,64);return glowTexture=new T.CanvasTexture(c)}
const smooth=u=>u*u*(3-2*u);
export function createFx({scene,ground,ledTiming,ledLevel}){
 let tracked=null,pivot=new T.Vector3(),ext=300,halos=[],mirrorRoot=null,pairs=[],tm=0,trickNow=null,lastT=0;
 const mirrorGroup=new T.Group();mirrorGroup.scale.y=-1;mirrorGroup.visible=false;scene.add(mirrorGroup);
 ground.material.depthWrite=false;
 function clearMirror(){if(mirrorRoot){mirrorGroup.remove(mirrorRoot);mirrorRoot.traverse(o=>{if(o.isMesh&&o.userData.fxOwn)o.material.dispose()})}mirrorRoot=null;pairs=[];}
 function track(model){
  clearMirror();halos=[];tracked=model;
  model.position.set(0,0,0);model.quaternion.identity();model.updateMatrixWorld(true);
  const box=new T.Box3().setFromObject(model);box.getCenter(pivot);ext=Math.max(...box.getSize(new T.Vector3()).toArray());
  model.traverse(o=>{if(o.isMesh&&o.userData.ledBase){o.geometry.computeBoundingBox();const s=o.geometry.boundingBox.getSize(new T.Vector3()),size=Math.max(s.x,s.y,s.z);
   const sp=new T.Sprite(new T.SpriteMaterial({map:glow(),color:o.userData.ledBase.clone(),blending:T.AdditiveBlending,transparent:true,depthTest:false,depthWrite:false,opacity:0}));
   sp.scale.setScalar(size*4.2);sp.renderOrder=20;sp.userData.fxGlow=true;o.add(sp);halos.push({sprite:sp,mesh:o,size})}});
  // reflection: a mirrored copy that follows the original every frame and is drawn faint
  mirrorRoot=model.clone(true);
  const a=[],b=[];model.traverse(o=>a.push(o));mirrorRoot.traverse(o=>b.push(o));
  for(let i=0;i<a.length;i++){const o=a[i],m=b[i];if(m.isSprite){m.visible=false;continue}
   if(m.isMesh){m.material=m.material.clone();m.userData.fxOwn=true;m.material.transparent=true;m.material.depthWrite=false;m.castShadow=false}
   pairs.push([o,m])}
  mirrorGroup.add(mirrorRoot);
 }
 return {
  reset(){tracked=null},
  update(model,time,dt,rpm,{glow:glowOn=true,motion=true,tricks=true,reflect=false}={}){
   if(!model)return;if(model!==tracked)track(model);
   const t=time/1000,m=Math.max(0,Math.min(1,rpm));
   // light emission
   for(const h of halos){const n=h.mesh.userData.node,lv=glowOn?ledLevel(ledTiming(n.led),time):0;h.sprite.visible=lv>.001;h.sprite.material.opacity=Math.min(1,lv*.85)}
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
   const planeY=-lift*m;ground.position.y=planeY;mirrorGroup.position.y=2*planeY;
   const q=new T.Quaternion().setFromEuler(new T.Euler(rx,yaw,rz,'YXZ'));
   model.quaternion.copy(q);model.position.copy(off).add(pivot).sub(pivot.clone().applyQuaternion(q));
   // reflective stage (Studio Quality)
   mirrorGroup.visible=reflect;ground.material.opacity=reflect?.1:.16;
   if(reflect&&mirrorRoot){mirrorRoot.position.copy(model.position);mirrorRoot.quaternion.copy(model.quaternion);
    for(const [o,mo] of pairs){if(o===model)continue;mo.position.copy(o.position);mo.quaternion.copy(o.quaternion);mo.scale.copy(o.scale);mo.visible=o.visible;
     if(mo.isMesh){const u=o.material.uniforms,mu=mo.material.uniforms;if(u&&mu){mu.base.value.copy(u.base.value);mu.alpha.value=(u.alpha.value)*.22;if(mu.eye)mu.eye.value=u.eye.value}else{mo.material.opacity=(o.material.opacity||0)*.22}}}}
  },
  get trick(){return trickNow}
 };
}
