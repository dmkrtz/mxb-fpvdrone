const fs=require('fs'),os=require('os'),path=require('path'),assert=require('assert');
process.env.FPV_STORE=fs.mkdtempSync(path.join(os.tmpdir(),'fpv-relay-model-'));
const {cleanModel}=require('../relay/relay');
for(const name of fs.readdirSync('fixtures/parametric')){const source=JSON.parse(fs.readFileSync('fixtures/parametric/'+name)),clean=cleanModel(source);assert.equal(clean.fmt,'mxbfpv2-parametric');assert.equal(clean.nodes.length,source.nodes.length);assert(!clean.options);assert(!clean.materials);const again=cleanModel(clean);assert.deepEqual(again,clean)}
const base=JSON.parse(fs.readFileSync('fixtures/parametric/falcon.json'));for(const mutate of [x=>x.nodes[0].shape='mesh',x=>x.nodes[0].parent=x.nodes[0].id,x=>x.nodes[0].scale[0]=0,x=>x.nodes[0].params.sections[0].width=-1]){const bad=structuredClone(base);mutate(bad);assert.throws(()=>cleanModel(bad))}
fs.rmSync(process.env.FPV_STORE,{recursive:true,force:true});console.log('PASS relay: 18 parametric models, canonical roundtrip and invalid-model rejection');
