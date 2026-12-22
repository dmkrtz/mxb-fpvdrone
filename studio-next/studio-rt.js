// Progressive "ray traced" refinement for Studio Quality. While nothing moves the picture is rendered many times with tiny random changes
// (sub-pixel camera shifts = clean edges, a small lens aperture = depth of field, a slightly moved area light = soft penumbra shadows)
// and averaged into a half-float buffer. Any movement falls back to the normal single-pass picture immediately.
// This is sample accumulation on the rasteriser, not a path tracer: no bounce lighting, no self-shadowing.
import * as T from 'three';
export function createProgressive({renderer,scene,camera,key,orbit,samples=48}){
 const gl=renderer.getContext(),ok=renderer.capabilities.isWebGL2&&(renderer.extensions.has('EXT_color_buffer_float')||renderer.extensions.has('EXT_color_buffer_half_float'));
 let W=0,H=0,rts=[],cur=0,n=0,sig='',quad,qcam=new T.OrthographicCamera(-1,1,1,-1,0,1),mixMat,showMat,sampleRT;
 const baseKey=key.position.clone();
 function ensure(){const s=renderer.getDrawingBufferSize(new T.Vector2());if(s.x===W&&s.y===H&&rts.length)return;W=s.x;H=s.y;for(const r of rts)r.dispose();sampleRT?.dispose();
  const mk=()=>new T.WebGLRenderTarget(W,H,{type:T.HalfFloatType,format:T.RGBAFormat,minFilter:T.NearestFilter,magFilter:T.NearestFilter,depthBuffer:false,generateMipmaps:false});
  rts=[mk(),mk()];sampleRT=new T.WebGLRenderTarget(W,H,{type:T.HalfFloatType,format:T.RGBAFormat,minFilter:T.NearestFilter,magFilter:T.NearestFilter,depthBuffer:true,generateMipmaps:false});
  const vs='varying vec2 v;void main(){v=uv;gl_Position=vec4(position.xy,0.,1.);}';
  mixMat=new T.ShaderMaterial({vertexShader:vs,fragmentShader:'uniform sampler2D prev;uniform sampler2D cur;uniform float w;varying vec2 v;void main(){gl_FragColor=mix(texture2D(prev,v),texture2D(cur,v),w);}',uniforms:{prev:{value:null},cur:{value:null},w:{value:1}},depthTest:false,depthWrite:false,blending:T.NoBlending});
  showMat=new T.ShaderMaterial({vertexShader:vs,fragmentShader:'uniform sampler2D tex;varying vec2 v;void main(){gl_FragColor=texture2D(tex,v);\n#include <tonemapping_fragment>\n#include <colorspace_fragment>\n}',uniforms:{tex:{value:null}},depthTest:false,depthWrite:false,blending:T.NoBlending});
  quad=new T.Mesh(new T.PlaneGeometry(2,2),mixMat);quad.frustumCulled=false;n=0}
 function pass(mat,target){quad.material=mat;renderer.setRenderTarget(target);renderer.clear();renderer.render(quad,qcam)}
 const rnd=()=>{let u,v;do{u=Math.random()*2-1;v=Math.random()*2-1}while(u*u+v*v>1);return [u,v]};
 const halton=(i,b)=>{let f=1,r=0;while(i>0){f/=b;r+=f*(i%b);i=Math.floor(i/b)}return r};
 function oneSample(extent){
  baseKey.copy(key.position); // the light follows the model size
  const i=n+1,jx=halton(i,2)-.5,jy=halton(i,3)-.5,[ax,ay]=rnd(),[lx,ly]=rnd();
  const keep={pos:camera.position.clone(),quat:camera.quaternion.clone()};
  camera.setViewOffset(W,H,jx,jy,W,H);
  // depth of field: move the eye on a small disc, keep looking at the orbit target (the drone stays sharp)
  const ap=extent*.012,right=new T.Vector3().setFromMatrixColumn(camera.matrixWorld,0),up=new T.Vector3().setFromMatrixColumn(camera.matrixWorld,1);
  camera.position.addScaledVector(right,ax*ap).addScaledVector(up,ay*ap);camera.lookAt(orbit.target);camera.updateMatrixWorld();
  key.position.copy(baseKey).addScaledVector(right,lx*baseKey.length()*.07).addScaledVector(up,ly*baseKey.length()*.07);key.updateMatrixWorld();
  renderer.setRenderTarget(sampleRT);renderer.setClearColor(0x000000,0);renderer.clear();renderer.render(scene,camera);
  camera.clearViewOffset();camera.position.copy(keep.pos);camera.quaternion.copy(keep.quat);camera.updateMatrixWorld();key.position.copy(baseKey);key.updateMatrixWorld();
  const prev=rts[cur],next=rts[1-cur];mixMat.uniforms.prev.value=prev.texture;mixMat.uniforms.cur.value=sampleRT.texture;mixMat.uniforms.w.value=n===0?1:1/(n+1);pass(mixMat,next);cur=1-cur;n++;
  showMat.uniforms.tex.value=rts[cur].texture;pass(showMat,null);
 }
 return {
  supported:ok,
  get progress(){return n},
  total:samples,
  // returns true when it has drawn (or the picture is already converged), false when the caller must draw the normal frame
  render(signature,extent){
   if(!ok)return false;ensure();if(signature!==sig){sig=signature;n=0;return false}
   if(n>=samples)return true;
   const clear=renderer.getClearColor(new T.Color()),ca=renderer.getClearAlpha();renderer.setClearColor(0x000000,0);
   const sc=scene.background;oneSample(extent);renderer.setClearColor(clear,ca);return true},
  reset(){n=0;sig=''}
 };
}
