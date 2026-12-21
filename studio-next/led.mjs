export function checkLed(n) {
  const v=n.led;
  if(v===undefined)return;
  if(n.material!=='emissiveLED'||!v||typeof v!=='object'||Array.isArray(v))throw Error('Invalid LED settings');
  for(const [k,x] of Object.entries(v)){
    if(k==='mode' && ['steady','blink','flash','double'].includes(x))continue;
    if(k==='brightness' && Number.isFinite(x) && x>=0 && x<=1)continue;
    if(Number.isInteger(x) && (k==='phase' ? x>=0 && x<=39999 : ['on','pause'].includes(k) && x>=40 && x<=10000))continue;
    throw Error('Invalid LED '+k);
  }
}

export function timing({mode='steady',on,pause,phase=0,brightness=1}={}){
  const flash=mode==='double'||mode==='flash';
  return {mode,on:on??(flash?80:500),pause:pause??(flash?920:500),phase,brightness};
}
export function level({mode,on,pause,phase,brightness},ms){
  if(mode==='steady')return brightness;
  const cycle=(mode==='double'?3:1)*on+pause;
  const t=(Math.floor(ms)%cycle+phase)%cycle;
  return t<on || (mode==='double' && t>=2*on && t<3*on) ? brightness : 0;
}
