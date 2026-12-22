// Studio Quality look: smooth shading on curved parts, physically based materials and a photo-studio light tent for reflections.
// Only the Studio picture uses this. Exported geometry and the "Native 7.2 Preview" stay exactly as in the game.
import * as T from 'three';
// Averages face normals of touching faces that meet at less than `crease` degrees (corner-angle weighted). Hard edges stay hard.
export function smoothNormals(data,crease=48){
 const p=data.positions,n=data.normals,out=new Float32Array(n.length),lim=Math.cos(crease*Math.PI/180),map=new Map();
 const key=i=>Math.round(p[i]*200)+','+Math.round(p[i+1]*200)+','+Math.round(p[i+2]*200),keys=[],w=[];
 for(let f=0;f<p.length;f+=9)for(let c=0;c<3;c++){const i=f+c*3,a=f+((c+1)%3)*3,b=f+((c+2)%3)*3;let ux=p[a]-p[i],uy=p[a+1]-p[i+1],uz=p[a+2]-p[i+2],vx=p[b]-p[i],vy=p[b+1]-p[i+1],vz=p[b+2]-p[i+2];
  const d=(ux*vx+uy*vy+uz*vz)/((Math.hypot(ux,uy,uz)*Math.hypot(vx,vy,vz))||1);w.push(Math.acos(Math.max(-1,Math.min(1,d))));const k=key(i);keys.push(k);if(!map.has(k))map.set(k,[]);map.get(k).push(i)}
 for(let v=0;v<keys.length;v++){const i=v*3;let x=0,y=0,z=0;for(const j of map.get(keys[v]))if(n[i]*n[j]+n[i+1]*n[j+1]+n[i+2]*n[j+2]>=lim){const q=w[j/3];x+=n[j]*q;y+=n[j+1]*q;z+=n[j+2]*q}const l=Math.hypot(x,y,z)||1;out[i]=x/l;out[i+1]=y/l;out[i+2]=z/l}
 return out;
}
const PBR={mattePlastic:{roughness:.62,metalness:0},glossyPlastic:{roughness:.22,metalness:0,clearcoat:.6,clearcoatRoughness:.12},carbon:{roughness:.38,metalness:.15,clearcoat:.5,clearcoatRoughness:.2},rubber:{roughness:.92,metalness:0},aluminium:{roughness:.28,metalness:1},darkMetal:{roughness:.36,metalness:.75},cameraGlass:{roughness:.04,metalness:.1,clearcoat:1,clearcoatRoughness:.02},transparent:{roughness:.08,metalness:0,opacity:.35},emissiveLED:{roughness:.4,metalness:0}};
export function studioMaterial(n,wireframe=false){const {opacity,...q}=PBR[n.material]||PBR.mattePlastic,m=new T.MeshPhysicalMaterial({color:n.color,side:T.DoubleSide,wireframe,...q});if(opacity){m.transparent=true;m.opacity=opacity;m.depthWrite=false}
 if(n.material==='emissiveLED'){m.color.set('#101010');m.emissive=new T.Color(n.color);m.emissiveIntensity=1.6}return m}
// light tent: grey room, big overhead soft box, two side strips, dark floor gradient
export function studioEnvironment(renderer){const s=new T.Scene(),box=(w,h,d,x,y,z,c,i=1)=>{const m=new T.Mesh(new T.BoxGeometry(w,h,d),new T.MeshBasicMaterial({color:new T.Color(c).multiplyScalar(i),side:T.DoubleSide}));m.position.set(x,y,z);s.add(m)};
 box(20,12,20,0,3,0,'#8d939b',.55);box(9,.2,7,0,8.6,1,'#fff8ee',7);box(.2,4,8,9.6,3.5,2,'#eaf2ff',4.5);box(.2,3,6,-9.6,3,3,'#fff1e0',3);box(7,2.4,.2,0,4,9.6,'#ffffff',2);box(18,.2,18,0,-2.8,0,'#4a4d52',.6);
 const g=new T.PMREMGenerator(renderer),t=g.fromScene(s,.03).texture;g.dispose();s.traverse(o=>{o.geometry?.dispose();o.material?.dispose()});return t}
