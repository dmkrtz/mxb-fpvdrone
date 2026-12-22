// Studio Quality at rest: as soon as nothing moves, the picture is refined over some frames without any button. Every frame is lit from another point of the
// sky and of the key soft box, each with its own shadow, and all frames are averaged. The result has soft shadows, darkening in gaps and under the drone
// (ambient occlusion) and clean edges. LEDs are drawn live on top, so blinking lights keep blinking. Movement returns to the normal picture at once.
// This averages rasterised frames and is no path tracer: there are no mirror images of the drone in itself and no light bounced between parts.
import * as T from 'three';
const halton=(i,b)=>{let f=1,r=0;while(i>0){f/=b;r+=f*(i%b);i=Math.floor(i/b)}return r};
export function createSoftLight({renderer,scene,key,ground,samples=96,sky=1.75,env=.2,groundOpacity=.42}){
 const ok=renderer.capabilities.isWebGL2&&(renderer.extensions.has('EXT_color_buffer_float')||renderer.extensions.has('EXT_color_buffer_half_float'));
 const light=new T.DirectionalLight('#eef2f8',sky);light.castShadow=true;light.shadow.mapSize.set(1024,1024);light.shadow.radius=2;
 const vs='varying vec2 v;void main(){v=uv;gl_Position=vec4(position.xy,0.,1.);}',flat={vertexShader:vs,depthTest:false,depthWrite:false,blending:T.NoBlending};
 const mixMat=new T.ShaderMaterial({...flat,fragmentShader:'uniform sampler2D prev;uniform sampler2D cur;uniform float w;varying vec2 v;void main(){gl_FragColor=mix(texture2D(prev,v),texture2D(cur,v),w);}',uniforms:{prev:{value:null},cur:{value:null},w:{value:1}}});
 // colours are stored premultiplied: undo that for tone mapping, then multiply again for the transparent canvas
 const showMat=new T.ShaderMaterial({...flat,fragmentShader:'uniform sampler2D base;uniform sampler2D tex;uniform float k;uniform vec4 bg;varying vec2 v;void main(){vec4 c=mix(texture2D(base,v),texture2D(tex,v),k);gl_FragColor=vec4(c.rgb/max(c.a,1e-4),c.a);\n#include <tonemapping_fragment>\n#include <colorspace_fragment>\ngl_FragColor.rgb*=c.a;gl_FragColor+=bg*(1.-c.a);}',uniforms:{bg:{value:new T.Vector4(0,0,0,0)},base:{value:null},tex:{value:null},k:{value:0}}});
 const quad=new T.Mesh(new T.PlaneGeometry(2,2),mixMat),qcam=new T.OrthographicCamera(-1,1,1,-1,0,1),depthOnly=new T.MeshBasicMaterial({colorWrite:false,side:T.DoubleSide});quad.frustumCulled=false;
 let W=0,H=0,base=null,shot=null,acc=[],cur=0,n=0,sig='',leds=[],lastLed='',failed=false;
 function free(){for(const t of [base,shot,...acc])t?.dispose();base=shot=null;acc=[];W=H=0}
 function ensure(){const s=renderer.getDrawingBufferSize(new T.Vector2());if(s.x===W&&s.y===H&&base)return;free();W=s.x;H=s.y;
  const mk=(depthBuffer,msaa=0)=>new T.WebGLRenderTarget(W,H,{type:T.HalfFloatType,format:T.RGBAFormat,minFilter:T.NearestFilter,magFilter:T.NearestFilter,depthBuffer,samples:msaa,generateMipmaps:false});
  base=mk(true,4);shot=mk(true);acc=[mk(false),mk(false)]}
 function pass(mat,target){quad.material=mat;renderer.setRenderTarget(target);renderer.render(quad,qcam)}
 // runs `draw` without the LEDs in the picture
 function withoutLeds(draw){const was=leds.map(l=>l.visible);leds.forEach(l=>l.visible=false);try{draw()}finally{leds.forEach((l,i)=>l.visible=was[i])}}
 function start(model){leds=[];model.traverse(o=>{if(o.userData.ledBase){leds.push(o);o.layers.enable(1);o.children.forEach(c=>c.layers.enable(1))}});n=0;cur=0;lastLed=''}
 function sample(camera){
  const i=n+1,target=key.target.position,offset=key.position.clone().sub(target),D=offset.length(),side=new T.Vector3(0,1,0).cross(offset).normalize(),up=offset.clone().cross(side).normalize();
  const keep={key:key.position.clone(),env:scene.environmentIntensity,ground:ground.material.opacity},angle=halton(i,5)*Math.PI*2,rad=Math.sqrt(halton(i,7))*D*.16;
  key.position.addScaledVector(side,Math.cos(angle)*rad).addScaledVector(up,Math.sin(angle)*rad);
  const u=halton(i,2),phi=halton(i,3)*Math.PI*2,r=Math.sqrt(u);light.position.set(r*Math.cos(phi),Math.sqrt(1-u)+.04,r*Math.sin(phi)).multiplyScalar(D).add(target);light.target.position.copy(target);
  const a=light.shadow.camera,b=key.shadow.camera;Object.assign(a,{left:b.left,right:b.right,top:b.top,bottom:b.bottom,near:b.near,far:b.far});a.updateProjectionMatrix();light.shadow.normalBias=key.shadow.normalBias*2;light.shadow.bias=key.shadow.bias*1.5;
  scene.add(light,light.target);scene.environmentIntensity=env;ground.material.opacity=groundOpacity;
  camera.setViewOffset(W,H,halton(i,2)-.5,halton(i,3)-.5,W,H);
  try{renderer.setRenderTarget(shot);renderer.clear();withoutLeds(()=>renderer.render(scene,camera))}
  finally{camera.clearViewOffset();scene.remove(light,light.target);scene.environmentIntensity=keep.env;ground.material.opacity=keep.ground;key.position.copy(keep.key)}
  mixMat.uniforms.prev.value=acc[cur].texture;mixMat.uniforms.cur.value=shot.texture;mixMat.uniforms.w.value=1/(n+1);pass(mixMat,acc[1-cur]);cur=1-cur;n++}
 // refined picture on the canvas, then the LEDs with their current brightness, hidden by whatever is in front of them
 function show(camera,k){
  const auto=renderer.autoClear,shadows=renderer.shadowMap.autoUpdate,mask=camera.layers.mask,background=scene.background;
  showMat.uniforms.base.value=base.texture;showMat.uniforms.tex.value=acc[cur].texture;showMat.uniforms.k.value=k;pass(showMat,null);
  renderer.autoClear=false;renderer.shadowMap.autoUpdate=false;scene.background=null;
  try{renderer.clearDepth();scene.overrideMaterial=depthOnly;withoutLeds(()=>renderer.render(scene,camera));scene.overrideMaterial=null;camera.layers.set(1);renderer.render(scene,camera)}
  finally{scene.overrideMaterial=null;camera.layers.mask=mask;renderer.autoClear=auto;renderer.shadowMap.autoUpdate=shadows;scene.background=background}}
 const ledState=()=>leds.map(l=>(l.material.emissiveIntensity||0).toFixed(2)+l.children.map(c=>c.visible?c.material.opacity.toFixed(2):'')).join();
 return {
  supported:ok,total:samples,get progress(){return n},
  // true: the canvas holds the (partly) refined picture. false: the caller draws the normal frame.
  render(signature,model,camera){
   if(!ok||failed||!model)return false;if(signature!==sig){sig=signature;n=-1;return false}
   try{
    if(n<0){ensure();start(model);renderer.setRenderTarget(base);renderer.clear();withoutLeds(()=>renderer.render(scene,camera))}
    const state=ledState();if(n>=samples&&state===lastLed)return true;lastLed=state;
    if(n<samples)sample(camera);const x=Math.min(1,n/40);show(camera,x*x*(3-2*x));return true
   }catch(e){failed=true;console.warn('Soft light refinement stopped:',e);return false}finally{renderer.setRenderTarget(null)}},
  // complete picture at the current canvas size in one go (image export)
  full(model,camera,background=null){if(!ok||failed||!model)return false;try{if(background){const c=new T.Color(background).convertLinearToSRGB();showMat.uniforms.bg.value.set(c.r,c.g,c.b,1)}ensure();start(model);renderer.setRenderTarget(base);renderer.clear();withoutLeds(()=>renderer.render(scene,camera));while(n<samples)sample(camera);show(camera,1);return true}catch(e){console.warn('Soft light export stopped:',e);return false}finally{showMat.uniforms.bg.value.set(0,0,0,0);renderer.setRenderTarget(null);free();sig=''}},
  reset(){sig='';n=-1}
 };
}
