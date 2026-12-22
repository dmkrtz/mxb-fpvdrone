// Real GPU path tracing for the still picture in Studio Quality (three-gpu-pathtracer + three-mesh-bvh, loaded only when switched on).
// The tracer needs standard PBR materials, so a copy of the model is built from the same nodes with physical materials, smoothed round parts
// (creased normals) and a studio setup: gradient sky, two soft boxes, a floor. This is Studio-only: exported geometry, part budget and the
// native preview are untouched. Needs WebGL2 and a decent GPU; if loading or compiling fails the caller falls back to sample averaging.
import * as T from 'three';
const PBR={ // doc material id -> physical parameters
 mattePlastic:{roughness:.55,metalness:0},glossyPlastic:{roughness:.16,metalness:0,clearcoat:.6,clearcoatRoughness:.08},
 carbon:{roughness:.32,metalness:.15,clearcoat:.8,clearcoatRoughness:.12},rubber:{roughness:.92,metalness:0},
 aluminium:{roughness:.22,metalness:1},darkMetal:{roughness:.38,metalness:.9},cameraGlass:{roughness:.03,metalness:.1,clearcoat:1,clearcoatRoughness:.02},
 transparent:{roughness:.08,metalness:0,transmission:.92,ior:1.45,thickness:2},emissiveLED:{roughness:.4,metalness:0}};
const round=new Set(['cylinder','ellipsoid','ring','capsule','roundedBox','beveledBox','profileHull','propeller']);
let lib=null;
export function createPathTraced({renderer,camera,orbit,samples=160,scale=1}){
 let pt=null,ptScene=null,tracked=null,sig='',failed=false,loading=null,floorY=0,compiled=false,envTex=null;
 const geoCache=new WeakMap();
 function smooth(geometry,shape){if(!round.has(shape)||geometry.userData.smooth)return geometry;if(geoCache.has(geometry))return geoCache.get(geometry);
  const g=toCreased(geometry.clone());geoCache.set(geometry,g);return g}
 let toCreased=g=>g;
 function pbr(node,mat){const base=PBR[node.material]||PBR.mattePlastic,color=new T.Color(node.color);
  const m=new T.MeshPhysicalMaterial({color,...base,side:T.DoubleSide});
  if(node.material==='emissiveLED'){m.emissive=color.clone();m.emissiveIntensity=6*(node.led?.brightness??1)}
  if(mat?.alpha!==undefined&&node.material!=='transparent'){m.transparent=true;m.opacity=mat.alpha}
  return m}
 function build(model){
  const scene=new T.Scene(),root=model.clone(true);root.position.set(0,0,0);root.quaternion.identity();root.updateMatrixWorld(true);
  const kill=[];
  root.traverse(o=>{if(o.isSprite||o.userData.rotorDisc||(o.isMesh&&o.userData.fxRing))kill.push(o);
   const n=o.userData?.node;if(o.isMesh&&n){o.geometry=smooth(o.geometry,n.shape);o.material=pbr(n);o.castShadow=true}
   else if(o.isMesh&&!n)kill.push(o)});
  for(const o of kill)o.parent?.remove(o);
  scene.add(root);
  const box=new T.Box3().setFromObject(root),size=box.getSize(new T.Vector3()),c=box.getCenter(new T.Vector3()),L=Math.max(size.x,size.y,size.z);
  floorY=box.min.y-.2;
  const floor=new T.Mesh(new T.PlaneGeometry(L*40,L*40),new T.MeshStandardMaterial({color:'#4a5058',roughness:.7,metalness:0}));floor.rotation.x=-Math.PI/2;floor.position.y=floorY;scene.add(floor);
  // studio lights: big key soft box front-left-above, fill right, rim behind
  const mk=(w,h,intensity,pos,color='#ffffff')=>{const l=new lib.ShapedAreaLight(new T.Color(color),intensity,w,h);l.position.copy(pos);l.lookAt(c);scene.add(l)};
  mk(L*1.6,L*1.2,14,new T.Vector3(c.x-L*1.0,c.y+L*1.6,c.z+L*1.2),'#fff1e0');
  mk(L*1.2,L*1.0,6,new T.Vector3(c.x+L*1.5,c.y+L*.8,c.z+L*.6),'#dce8ff');
  mk(L*1.4,L*.6,9,new T.Vector3(c.x+L*.2,c.y+L*.9,c.z-L*1.6),'#ffffff');
  const sky=new lib.GradientEquirectTexture();sky.topColor.set('#aab6c6');sky.bottomColor.set('#2c3036');sky.update();
  scene.environment=sky;scene.background=sky;scene.environmentIntensity=.8;envTex=sky;
  return scene}
 return {
  get supported(){return renderer.capabilities.isWebGL2&&!failed},
  get failed(){return failed},
  get ready(){return !!pt&&compiled},
  get progress(){return pt?Math.floor(pt.samples):0},
  total:samples,
  async enable(){
   if(pt||failed)return;if(loading)return loading;
   loading=(async()=>{try{
     lib=await import('./pt/three-gpu-pathtracer.module.js');
     const u=await import('./pt/BufferGeometryUtils.js');toCreased=g=>u.toCreasedNormals(g,.75);
     pt=new lib.WebGLPathTracer(renderer);pt.renderScale=scale;pt.bounces=5;pt.transmissiveBounces=4;pt.tiles.set(2,2);pt.filterGlossyFactor=.4;
     pt.rasterizeScene=false;pt.renderDelay=0;pt.minSamples=1;pt.fadeDuration=0;pt.dynamicLowRes=false;pt.multipleImportanceSampling=true;
    }catch(e){failed=true;console.warn('Path tracer unavailable:',e)}})();return loading},
  // true when the path tracer drew (or holds the converged picture); false: caller draws the normal frame
  render(signature,model){
   if(failed||!pt||!model)return false;
   if(signature!==sig||tracked!==model){const modelChanged=tracked!==model;sig=signature;
     if(modelChanged){try{ptScene=build(model);tracked=model;pt.setScene(ptScene,camera);compiled=false}catch(e){failed=true;console.warn('Path tracer setup failed:',e);return false}}
     else pt.updateCamera();
     return false}
   if(pt.samples>=samples){compiled=true;return true}
   try{const tm=renderer.toneMapping;renderer.toneMapping=T.ACESFilmicToneMapping;renderer.setRenderTarget(null);pt.renderSample();renderer.toneMapping=tm;compiled=true}catch(e){failed=true;console.warn('Path tracer failed:',e);return false}
   return true},
  reset(){sig='';tracked=null}
 }}
