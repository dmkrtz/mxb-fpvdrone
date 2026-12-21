import asyncio,base64,json,os
from pathlib import Path
from playwright.async_api import async_playwright
from PIL import Image,ImageChops
async def main():
 results=[]
 Path('render-artifacts').mkdir(exist_ok=True)
 async with async_playwright() as p:
  browser=await p.chromium.launch(executable_path='/opt/playwright/browsers/chromium-1248/chrome-linux64/chrome',args=['--no-sandbox','--enable-unsafe-swiftshader'])
  page=await browser.new_page(viewport={'width':1400,'height':1000});errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
  await page.goto(os.environ.get('STUDIO_URL','https://fpv.mxb-mods.com/next/'),wait_until='networkidle')
  for id in ['falcon','orbit','vector','titan','wasp','scout']:
   await page.evaluate('(id)=>window.studio.selectModel(window.studio.catalog.find(d=>d.id===id))',id)
   fingerprints=[]
   for mode in ['studio','native']:
    await page.evaluate('(mode)=>window.studio.setMode(mode)',mode)
    result=await page.evaluate('''async()=>{const T=await import('three'),s=window.studio,root=s.model().clone(true),scene=new T.Scene();scene.add(root);root.updateMatrixWorld(true);const box=new T.Box3(),point=new T.Vector3();let triangles=0;root.traverse(o=>{if(!o.isMesh||o.userData.rotorDisc)return;let visible=true;for(let p=o;p;p=p.parent)visible&&=p.visible;if(!visible)return;const pos=o.geometry.attributes.position;triangles+=pos.count/3;for(let i=0;i<pos.count;i++)box.expandByPoint(point.fromBufferAttribute(pos,i).applyMatrix4(o.matrixWorld))});const center=box.getCenter(new T.Vector3()),radius=box.getSize(new T.Vector3()).length()/2,d=radius*4.2,a=24*Math.PI/180,b=35*Math.PI/180,camera=new T.PerspectiveCamera(2*Math.atan(.27)*180/Math.PI,1,100,100000);camera.position.copy(center).add(new T.Vector3(Math.sin(b)*Math.cos(a)*d,Math.sin(a)*d,Math.cos(b)*Math.cos(a)*d));camera.up.set(-Math.sin(b)*Math.sin(a),Math.cos(a),-Math.cos(b)*Math.sin(a));camera.lookAt(center);root.traverse(o=>{if(o.material?.uniforms?.eye)o.material.uniforms.eye.value=camera.position});const renderer=new T.WebGLRenderer({antialias:false,preserveDrawingBuffer:true});renderer.setSize(512,512);renderer.toneMapping=T.NoToneMapping;renderer.setClearColor(new T.Color().setRGB(.12,.14,.16,T.SRGBColorSpace),1);renderer.render(scene,camera);const png=renderer.domElement.toDataURL();renderer.dispose();return{png,triangles,radius,center:center.toArray()}}''')
    path=Path(f'render-artifacts/native72-{id}-{mode}.png');path.write_bytes(base64.b64decode(result.pop('png').split(',')[1]));fingerprints.append(result)
   assert fingerprints[0]==fingerprints[1],(id,fingerprints)
   assert ImageChops.difference(Image.open(f'render-artifacts/native72-{id}-studio.png'),Image.open(f'render-artifacts/native72-{id}-native.png')).getbbox() is None
   cpp=Image.open(str(Path(os.environ.get('WGL_DIR','build-alpha72-cross'))/f'{id}.json.bmp')).convert('RGB');cpp.save(f'render-artifacts/native72-{id}-opengl.png')
   js=Image.open(f'render-artifacts/native72-{id}-native.png').convert('RGB');a=list(cpp.getdata());b=list(js.getdata());bg=(31,36,41);mask=[i for i,(x,y) in enumerate(zip(a,b)) if sum(abs(x[k]-bg[k]) for k in range(3))>12 or sum(abs(y[k]-bg[k]) for k in range(3))>12];delta=[max(abs(a[i][k]-b[i][k]) for k in range(3)) for i in mask];mean=sum(delta)/len(delta);bad=sum(v>12 for v in delta)/len(delta)
   results.append({'model':id,'triangles':result['triangles'],'mean_max_channel_difference':round(mean,4),'fraction_above_12_levels':round(bad,5),'studio_native_identical':True})
   assert mean<4 and bad<.04,(id,results[-1])
  assert not errors,errors
  await browser.close()
 report={'status':'PASS','comparison':'Same pose, 512px, stopped rotors, neutral gimbal; real Windows WGL under Wine versus browser WebGL. Not an MX Bikes flight test.','models':results}
 Path('render-artifacts/native72-render-parity.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
asyncio.run(main())
