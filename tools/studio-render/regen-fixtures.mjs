// Regenerate fixtures/parametric/*.json from the Studio generator (studio-next/parametric-models.js).
// Then refresh the golden values of those 18 files from the native parser: node tests/check_parity.mjs <parametric_test>
import fs from 'node:fs';
import {catalog,createDocument} from '../../studio-next/parametric-models.js';
for(const d of catalog){if(d.legacy!==undefined)continue;fs.writeFileSync(new URL('../../fixtures/parametric/'+d.id+'.json',import.meta.url),JSON.stringify(createDocument(d),null,2)+"\n")}
