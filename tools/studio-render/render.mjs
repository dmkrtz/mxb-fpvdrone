// Render contact sheets of Studio models. usage: node render.mjs <outdir> [label] [views=three,side,top]   env: ONLY=scout,pico  Q='w=1200&h=800&bg=white'
import http from 'node:http';import fs from 'node:fs';import path from 'node:path';import {fileURLToPath} from 'node:url';
import {createRequire} from 'node:module';
const here=path.dirname(fileURLToPath(import.meta.url)),repo=path.join(here,'..','..'),out=process.argv[2]||'/tmp/render';fs.mkdirSync(out,{recursive:true});
const views=(process.argv[4]||'three,side,top').split(',');
const {catalog,createDocument}=await import(process.env.GEN||path.join(repo,'studio-next/parametric-models.js'));
const vendor=process.env.THREE_DIR||'/tmp/live/vendor';
const srv=http.createServer((q,s)=>{let u=q.url.split('?')[0],f=u==='/'?path.join(here,'render.html'):u.startsWith('/vendor/')?path.join(vendor,u.slice(8)):path.join(repo,u);try{const b=fs.readFileSync(f);s.setHeader('content-type',f.endsWith('.html')?'text/html':'text/javascript');s.end(b)}catch{s.statusCode=404;s.end()}}).listen(0);
const port=srv.address().port;
const {chromium}=createRequire('/opt/node-tools/node_modules/')('playwright');
const b=await chromium.launch({args:['--use-gl=swiftshader','--enable-unsafe-swiftshader','--no-sandbox']});const pg=await b.newPage({viewport:{width:640,height:420}});
pg.on('pageerror',e=>console.log('pageerror',e.message));await pg.goto('http://localhost:'+port+'/?'+(process.env.Q||''));await pg.waitForFunction('window.ready');
for(const def of catalog){if(def.legacy!==undefined||process.env.ONLY&&!process.env.ONLY.split(',').includes(def.id))continue;const doc=createDocument(def);for(const v of views){const url=await pg.evaluate(([d,v])=>window.renderDoc(d,v),[doc,v]);fs.writeFileSync(path.join(out,`${def.id}-${v}.png`),Buffer.from(url.split(',')[1],'base64'))}}
await b.close();srv.close();
