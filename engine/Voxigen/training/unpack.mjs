// Recordings as the app has them, back to .bvh: node unpack.mjs <the app's web folder> <where to> 111_21 ...
import fs from 'node:fs';
const [web, to, ...ids] = process.argv.slice(2), page = fs.readFileSync(`${web}/motions.js`, 'utf8');
const from = page.indexOf('  function steps('), end = page.indexOf('  const recalled = new Map()'); // The app's own way to read them
globalThis.fetch = async at => ({ arrayBuffer: async () => new Uint8Array(fs.readFileSync(`${web}/${at}`)).buffer });
const unpacked = new Function(`let every, whose, opened = null; ${page.slice(from, end).replace(/let every[^\n]*\n/, '\n')}; return unpacked;`)();
for (const id of ids) fs.writeFileSync(`${to}/${id}.bvh`, await (await unpacked(id)).text());
