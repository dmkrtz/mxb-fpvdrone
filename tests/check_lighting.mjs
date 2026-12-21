import {shade} from './reference/lighting.mjs';import{execFileSync}from'node:child_process';
const cases=[];let seed=72;const random=()=>{seed=(1664525*seed+1013904223)>>>0;return seed/4294967296};
for(let i=0;i<1000;i++)cases.push({b:[random(),random(),random()],n:[random()*2-1,random()*2-1,random()*2-1],v:[random()*2000-1000,random()*2000-1000,random()*2000-1000],spec:random(),shin:8+random()*82,e:i%13===0});
for(const x of [0,.0031308,1])cases.push({b:[x,x,x],n:[0,1,0],v:[0,0,1],spec:0,shin:8,e:true});
const exe=process.env.LIGHTING_TEST||process.argv[2]||'/tmp/mxb-alpha72-lighting';const input=cases.map(c=>[...c.b,...c.n,...c.v,c.spec,c.shin,+c.e].join(' ')).join('\n')+'\n';
const lines=execFileSync(exe,[],{input,encoding:'utf8'}).trim().split(/\r?\n/);if(lines.length!==cases.length)throw Error('Missing lighting results');let max=0;
lines.forEach((line,i)=>{const c=cases[i],ref=shade(c.b,c.n,c.v,c.spec,c.shin,c.e);line.split(' ').map(Number).forEach((value,k)=>{const delta=Math.abs(value-ref[k]);if(!Number.isFinite(value)||delta>1e-10)throw Error('Lighting mismatch '+i);max=Math.max(max,delta)})});console.log('PASS '+cases.length+' native C++ / Studio lighting cases; maximum channel error '+max);
