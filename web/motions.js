// The library of motions: those that come with this, recordings that were brought here, in folders, and packs of thousands
// that are only looked into, straight from their .zip. What was brought here stays as it was. Changes go into copies.
function makeLibrary(host) {
  // --- what was brought here, kept in this browser
  let db = null, items = []; // { id, folder, name, text, made }
  const blocks = new Map(); // Recordings that motions of models speak of, by their number
  const ask = r => new Promise((done, no) => { r.onsuccess = () => done(r.result); r.onerror = () => no(r.error); });
  const ready = (async () => {
    try {
      const open = indexedDB.open('graphilator-motions', 1);
      open.onupgradeneeded = () => { open.result.createObjectStore('motions', { keyPath: 'id' }); open.result.createObjectStore('blocks', { keyPath: 'id' }); };
      db = await ask(open);
      // Texts are only read when they are asked for, as there may be very many
      items = (await ask(db.transaction('motions').objectStore('motions').getAll())).filter(t => typeof t.text === 'string' && typeof t.name === 'string');
      for (const b of await ask(db.transaction('blocks').objectStore('blocks').getAll())) blocks.set(b.id, b.keys);
    } catch (error) { console.warn('Motions are only kept until this closes:', error); }
  })();
  const put = async (store, value) => { if (db) try { await ask(db.transaction(store, 'readwrite').objectStore(store).put(value)); return true; } catch (error) { console.warn(error); } return false; };
  const drop = async (store, id) => { if (db) try { await ask(db.transaction(store, 'readwrite').objectStore(store).delete(id)); } catch (error) { console.warn(error); } };

  // A recording is long, and a model that learned from it need not have it twice. In what is saved with a model, there is only its number.
  const numberOf = text => { let a = 0xdeadbeef, b = 0x41c6ce57; for (let i = 0; i < text.length; ++i) { const c = text.charCodeAt(i); a = Math.imul(a ^ c, 2654435761); b = Math.imul(b ^ c, 1597334677); } return (a >>> 0).toString(36) + (b >>> 0).toString(36); };
  const KEYS = /(^keys .*\n?)+/m;
  function short(text) {
    const keys = KEYS.exec(text)?.[0];
    if (!keys || keys.length < 3000) return text;
    const id = numberOf(keys);
    if (!blocks.has(id)) { blocks.set(id, keys); put('blocks', { id, keys }); }
    return text.replace(KEYS, () => `like ${id}\n`);
  }
  const long = text => text.replace(/^like (\w+)\n?/m, (all, id) => blocks.get(id) ?? all);

  // --- packs: a .zip is only read where something is needed from it
  const packs = []; // { name, file, entries: [{ path, method, size, packed, at }] }
  async function openPack(file) {
    const tail = new DataView(await file.slice(Math.max(0, file.size - 65557)).arrayBuffer());
    let end = tail.byteLength - 22;
    while (end >= 0 && tail.getUint32(end, true) !== 0x06054b50) --end;
    if (end < 0) throw Object.assign(new Error('zip'), { said: ['.zip として読めません。', "This .zip can't be read. It may not have arrived completely."] });
    const size = tail.getUint32(end + 12, true), from = tail.getUint32(end + 16, true), d = new DataView(await file.slice(from, from + size).arrayBuffer()), entries = [], say = new TextDecoder();
    for (let p = 0; p + 46 <= d.byteLength && d.getUint32(p, true) === 0x02014b50;) {
      const n = d.getUint16(p + 28, true), path = say.decode(new Uint8Array(d.buffer, p + 46, n));
      if (!path.endsWith('/') && !/(^|\/)(__MACOSX|\.)/.test(path)) entries.push({ path, method: d.getUint16(p + 10, true), packed: d.getUint32(p + 20, true), size: d.getUint32(p + 24, true), at: d.getUint32(p + 42, true) });
      p += 46 + n + d.getUint16(p + 30, true) + d.getUint16(p + 32, true);
    }
    const good = entries.filter(e => /\.(bvh|glb|gltf)$/i.test(e.path));
    if (!good.length) throw Object.assign(new Error('empty'), { said: entries.some(e => /\.fbx$/i.test(e.path)) ? ['.fbx は読めません。glTF 版か .bvh を選んでください。', "It only has .fbx files, which I can't read. Choose the glTF version of this pack, or .bvh."] : ['動きが入っていません。', 'There are no .bvh, .glb or .gltf files in it.'] });
    const pack = { name: file.name.replace(/\.zip$/i, ''), file, entries, good };
    packs.push(pack);
    return pack;
  }
  async function take(pack, entry) { // One file out of it
    const head = new DataView(await pack.file.slice(entry.at, entry.at + 30).arrayBuffer()), from = entry.at + 30 + head.getUint16(26, true) + head.getUint16(28, true), raw = pack.file.slice(from, from + entry.packed);
    const blob = entry.method === 0 ? raw : entry.method === 8 ? await new Response(raw.stream().pipeThrough(new DecompressionStream('deflate-raw'))).blob() : null;
    if (!blob) throw new Error('This way of packing is not known.');
    return new File([blob], entry.path.split('/').at(-1));
  }
  async function filesOf(pack, entry) { // With what it speaks of
    const main = await take(pack, entry), all = [main];
    if (/\.gltf$/i.test(entry.path)) try {
      const folder = entry.path.slice(0, entry.path.lastIndexOf('/') + 1), json = JSON.parse(await main.text());
      for (const b of json.buffers ?? []) if (b.uri && !b.uri.startsWith('data:')) { const e = pack.entries.find(e => e.path === folder + decodeURIComponent(b.uri)); if (e) all.push(await take(pack, e)); }
    } catch { /* Then it says what is missing */ }
    return all;
  }

  // --- what the recordings from Carnegie Mellon are, by their numbers
  let cmu = null, about = null;
  async function starter() {
    if (cmu) return cmu;
    await new Promise(done => { const s = document.createElement('script'); s.src = 'cmu.js'; s.onload = s.onerror = done; document.head.append(s); });
    cmu = typeof CMU === 'undefined' ? { motions: [], names: '' } : CMU;
    about = new Map(cmu.names.split('\n').map(l => [l.slice(0, l.indexOf(' ')), l.slice(l.indexOf(' ') + 1)]));
    // All of them come with the app, packed by who did them. On a page without them there are only the few above.
    try {
      const [list, people] = await Promise.all(['cmu/list.txt', 'cmu/subjects.txt'].map(async at => { const r = await fetch(at); if (!r.ok) throw new Error(at); return (await r.text()).trim().split('\n'); }));
      every = list.map(l => l.split(' ')).filter(l => /^\d+_\d+$/.test(l[0])).map(([id, seconds]) => ({ id, who: id.split('_')[0], seconds: +seconds }));
      whose = new Map(people.map(l => [l.split(' ')[0], l.slice(l.indexOf(' ') + 1)]));
    } catch { every = []; }
    for (const t of cmu.motions) { const m = /^(.*) (\d+_\d+)$/.exec(titleOf(t)); if (m) NICE.set(m[2], m[1]); }
    return cmu;
  }
  // What cmupack.c wrote: each channel is foretold from its own last steps in the same way, and the difference is read with odds that learn
  function steps(from, many, n) {
    const PAST = 8, SIZES = 24, whole = new Int32Array(many * n);
    let at = 1, range = 0xFFFFFFFF, code = 0;
    const more = () => { while (range < 0x1000000) { range = range * 256; code = (code * 256 + (from[at++] ?? 0)) % 4294967296; } };
    for (let i = 0; i < 4; ++i) code = code * 256 + from[at++];
    const bit = (odds, i) => { const p = odds[i], cut = (range >>> 12) * p; let b = 0; if (code < cut) { range = cut; odds[i] = p + (4096 - p >> 5); } else { code -= cut; range -= cut; odds[i] = p - (p >> 5); b = 1; } more(); return b; };
    const even = () => { range = Math.floor(range / 2); let b = 0; if (code >= range) { code -= range; b = 1; } more(); return b; };
    const zero = new Uint16Array(16), sign = new Uint16Array(3), size = new Uint16Array(16 * SIZES), first = new Uint16Array(SIZES), w = new Float64Array(PAST), d = new Float64Array(PAST);
    for (let k = 0; k < many; ++k) {
      for (const odds of [zero, sign, size, first]) odds.fill(2048);
      const same = even();
      let last = 0;
      for (let b = 0; b < 18; ++b) last = last * 2 + even();
      last -= 131072;
      if (same) { whole.fill(last, k * n, k * n + n); continue; }
      whole[k * n] = last;
      w.fill(0); d.fill(0); w[0] = 32768;
      for (let f = 1, loud = 0, before = 0; f < n; ++f) {
        let sum = 32768;
        for (let i = 0; i < PAST; ++i) sum += w[i] * d[i];
        const guess = Math.floor(sum / 65536), m = Math.min(15, 32 - Math.clz32(loud));
        let e = 0;
        if (bit(zero, m)) {
          const less = bit(sign, before);
          let bits = 0;
          while (bits < SIZES - 1 && bit(size, m * SIZES + bits)) ++bits;
          e = 1;
          for (let i = bits - 1; i >= 0; --i) e = e * 2 + (i === bits - 1 ? bit(first, bits) : even());
          loud += Math.trunc(((Math.min(e, 4000) << 6) - loud) / 8);
          if (less) e = -e;
          for (let i = 0; i < PAST; ++i) if (d[i]) w[i] += (d[i] > 0) === (e > 0) ? 300 : -300;
        } else loud += Math.trunc(-loud / 8);
        before = e ? e < 0 ? 1 : 2 : 0;
        const step = guess + e;
        for (let i = PAST - 1; i; --i) d[i] = d[i - 1];
        d[0] = step; last += step; whole[k * n + f] = last;
      }
    }
    return whole;
  }
  // What kind of thing each one is, by what it is called, and if that says nothing, by what was recorded of that person. The first that fits counts, so
  // that whoever gets up from a chair is found with the chairs. They are only put together here: nothing about them changes.
  const KINDS = [
    ['acrobatics', ['宙返り', 'Acrobatics'], /cart ?wheel|flip|hand ?stand|hand ?spring|acrobat|somersault|break ?dance|round ?off|gymnast/],
    ['dance', ['踊り', 'Dance'], /danc|ballet|salsa|charleston|pirouette|arabesque|jete|attitude|glissade|waltz|indian|michael jackson|plie|rond|tourant|coupe|retire/],
    ['fight', ['戦う', 'Fighting'], /punch|boxing|sword|martial|karate|strike|smash|tai chi|dive roll|uppercut|combat|shoot(?!.*ball)/],
    ['sport', ['スポーツ', 'Sports'], /ball|golf|putt|swim|soccer|tennis|frisbee|skate|pitch|dribble|hockey|stroke|throw|catch|tee|swing(?!.*playground)(?=.*\b(?:club|bat|racket)\b)|offensivemove|defensivemove|motorcycle|fish(?:ing)?\b|weight ?lift/],
    ['climb', ['登る・よける', 'Climbing and obstacles'], /climb|ladder|stair|playground|hang|uneven|step ?stool|obstacle|slope|ledge|step over|duck|under(?:neath)?|avoid|scramble|lunges|swing/],
    ['sit', ['座る・立つ', 'Sitting down and up'], /\bsit|chair|stool|bench|\bseat|couch/],
    ['floor', ['床で', 'On the floor'], /crawl|lying|lay(?:ing)?\b|\blie\b|roll|(?<!sweep |mop )floor|ground|kneel|creep|all fours|yoga|sun salutation|push ?ups?\b|sit ?ups?\b|get(?:ting)? up|baby/],
    ['fall', ['転ぶ・よろける', 'Falling and stumbling'], /\bfall|stumbl|\btrip|\bslip|stagger|drunk/],
    ['pretend', ['なりきる', 'Pretending'], /bear|\bcat\b|chicken|monkey|elephant|dragon|dino|penguin|robot|zombie|superhero|snake|mummy|animal|mouse|mickey|prairie|\bdog\b|whale|rex|pterosaur|squirrel|hummingbird|cock robin|nursery|rhyme|tea ?pot|egyptian|insect|praying|roadrunner|ghost|alien|cow\b|lion|tiger|panda|pretend/],
    ['jump', ['跳ぶ', 'Jumping'], /jump|hop|leap|skip|bounc/],
    ['run', ['走る', 'Running'], /\brun|run\b|jog|sprint|startrun/],
    ['turn', ['曲がる・横へ', 'Turning and sidesteps'], /turn|spin|pivot|veer|side ?step|sideways|navigate|figure (?:of )?(?:8|eight)/],
    ['walk', ['歩く', 'Walking'], /walk|stroll|march|stride|sneak|tiptoe|limp|wander|steps?\b|stepping|wounded|gangly|shuffle|sneaking/],
    ['work', ['家事・仕事', 'Everyday work'], /wash|sweep|mop|pick|lift|carry|box|suitcase|drink|eat|cook|open|window|phone|sew|paint|hammer|nail|wrench|screw|put|place|placing|wipe|mix|chop|mug|soda|plant|fold|object|reach|grab|umbrella|hair|push|pull|construct|wallet|keys|skirt|dress|hold|saw/],
    ['stand', ['立つ・伸ばす', 'Standing and stretching'], /stand|wait|idle|balanc|stretch|still|pose|bend|twist|lean|squat|range of motion|static|yawn|calibrat|arms|legs?\b|raise|toes/],
    ['talk', ['身ぶり・二人で', 'Gestures, and with somebody else'], /gestur|talk|wave|point|signal|traffic|conversation|explain|quarrel|comfort|shake|hug|laugh|cry|angr|sad|happy|shrug|bow\b|curtsey|stare|look|vignette|story|vacation|link arms|link|shelter|soldier|subjects|express|scared|mope|whistle|emotion/]
  ];
  const kinds = new Map();
  const kindOf = m => {
    if (kinds.has(m.id)) return kinds.get(m.id);
    const find = said => KINDS.find(([, , is]) => is.test(said))?.[0], kind = find(`${NICE.get(m.id) ?? ''} ${about?.get(m.id) ?? ''}`.toLowerCase().replace(/([a-z])([A-Z])/g, '$1 $2')) ?? find((whose.get(m.who) ?? '').toLowerCase()) ?? 'other';
    kinds.set(m.id, kind);
    return kind;
  };
  // One of them as the file it once was (see cmupack.py)
  let every = [], whose = new Map(), opened = null;
  const NICE = new Map(); // The few to start with, and what they are called here
  async function unpacked(id) {
    const who = id.split('_')[0];
    if (opened?.who !== who) {
      const all = new Uint8Array(await (await fetch(`cmu/${who}.bin`)).arrayBuffer()), long = new DataView(all.buffer).getUint32(0, true);
      opened = { who, ...JSON.parse(new TextDecoder().decode(all.subarray(4, 4 + long))), all: all.subarray(4 + long) };
    }
    const { joints, ends, order, motions, all } = opened, [, n, at, bytes] = motions.find(m => m[0] === id);
    const many = joints.reduce((sum, j) => sum + j[5], 0), whole = steps(all.subarray(at, at + bytes), many, n), scale = c => c < 3 ? opened.long : opened.degrees;
    const write = (j, deep) => { // The bones, and what hangs on each
      const [name, above, x, y, z, channels] = joints[j], pad = '  '.repeat(deep), under = joints.map((_, i) => i).filter(i => joints[i][1] === j);
      return `${pad}${above < 0 ? 'ROOT' : 'JOINT'} ${name}\n${pad}{\n${pad}  OFFSET ${x} ${y} ${z}\n${pad}  CHANNELS ${channels} ${(channels === 6 ? order : order.slice(-3)).join(' ')}\n${under.map(i => write(i, deep + 1)).join('')}`
        + `${under.length ? '' : `${pad}  End Site\n${pad}  {\n${pad}    OFFSET ${(ends[j] ?? [0, 0, 1]).join(' ')}\n${pad}  }\n`}${pad}}\n`;
    };
    const rows = Array.from({ length: n }, (_, f) => Array.from({ length: many }, (_, c) => +(whole[c * n + f] * scale(c)).toFixed(2)).join(' '));
    return new File([`HIERARCHY\n${write(0, 0)}MOTION\nFrames: ${n}\nFrame Time: ${1 / opened.rate}\n${rows.join('\n')}\n`], `${id}.bvh`);
  }
  // They stay in the library: nothing of it goes into the collection, and whoever changes one gets a motion of their own
  const recalled = new Map();
  const recorded = ({ id, seconds }) => {
    const name = clean([NICE.get(id), id, about?.get(id) ?? ''].filter(Boolean).join(' ')), named = c => { const text = c.text.replace(/^motion .*$/m, `motion ${name}`); if (recalled.size > 30) recalled.clear(); recalled.set(id, text); return text; };
    return { name, about: `${seconds.toFixed(1)} s`,
      open: async () => (await host.convert([await unpacked(id)], true)).map(c => ({ ...c, keep: async () => named(c) })),
      text: async () => recalled.get(id) ?? named((await host.convert([await unpacked(id)]))[0]) };
  };
  const said = file => { const m = /(?:^|[^\d])0*(\d{1,3})_(\d{1,2})(?!\d)/.exec(file.replace(/\.\w+$/, '')); return m ? about?.get(`${m[1].padStart(2, '0')}_${m[2].padStart(2, '0')}`) ?? '' : ''; };

  const titleOf = text => /^[ \t]*motion[ \t]+(.+)$/im.exec(text)?.[1].trim() ?? '?';
  const secondsOf = text => +(/^seconds ([\d.]+)/m.exec(text)?.[1] ?? 0);
  const clean = name => name.replace(/[\n#]/g, ' ').replace(/, /g, ' · ').replace(/ \/ /g, '/').trim().slice(0, 90) || 'Motion';
  // Files become motions: exactly as they are, each clip by itself. They go into that folder.
  async function store(file, folder, { text, clip }, name = null) {
    const own = file.name.replace(/\.\w+$/, ''), what = said(file.name), title = clean([name ?? own, what, clip && clip !== own && !/^(mixamo\.com|take 001|\d+)$/i.test(clip) ? clip : ''].filter(Boolean).join(' '));
    const item = { id: numberOf(folder + title + text), folder, name: title, text: text.replace(/^motion .*$/m, `motion ${title}`), made: Date.now() };
    items = items.filter(t => t.id !== item.id); items.push(item);
    await put('motions', item);
    return item;
  }
  async function bring(files, folder, name = null) {
    const made = [];
    const mains = files.filter(f => /\.(bvh|glb|gltf)$/i.test(f.name));
    for (const f of mains) {
      for (const one of await host.convert([f, ...files.filter(o => o !== f && !/\.(bvh|glb|gltf)$/i.test(o.name))])) made.push(await store(f, folder, one, name));
    }
    return made;
  }

  // --- looking through it
  let path = [], looked = '', shown = 60; // Where it was last, to come back to
  const say = w => w[+host.english], natural = new Intl.Collator('en', { numeric: true }).compare;
  // What is in a place: folders first, and then motions. Every motion has a name, something about it, and a way to get its words.
  function inside() {
    const [top, ...rest] = path, under = rest.join('/');
    const sorted = (all, of, act) => { // By folders below here
      const folders = new Map(), here = [];
      for (const t of all) { const p = of(t); if (under && p !== under && !p.startsWith(under + '/')) continue; const left = under ? p.slice(under.length + 1) : p; if (left) { const f = left.split('/')[0]; folders.set(f, (folders.get(f) ?? 0) + 1); } else here.push(t); }
      return { folders: [...folders].sort((a, b) => natural(a[0], b[0])).map(([f, n]) => ({ name: f, about: String(n), to: [...path, f] })), motions: here.map(act) };
    };
    const own = text => ({ name: host.said(titleOf(text)), about: `${secondsOf(text).toFixed(1)} s`, text: async () => text });
    if (!top) return { folders: [
      ...(host.model().length ? [{ name: say(['この体の動き', "This body's own"]), about: String(host.model().length), to: ['model'] }] : []),
      { name: say(['元からある動き', 'Came with the app']), about: String(host.original().length), to: ['original'] },
      { name: say(['モーションキャプチャ（CMU）', 'Motion capture, from CMU']), about: cmu ? (every.length || cmu.motions.length).toLocaleString('en') : '', to: ['cmu'] },
      ...(host.written().length ? [{ name: say(['言葉で書いた動き', 'Written']), about: String(host.written().length), to: ['written'] }] : []),
      { name: say(['読み込んだ動き', 'Imported']), about: String(items.length + packs.reduce((n, p) => n + p.good.length, 0)), to: ['imported'] }
    ], motions: [] };
    if (top === 'imported') return { folders: [
      ...[...new Set(items.map(t => t.folder.split('/')[0]))].sort(natural).map(f => ({ name: f, about: String(items.filter(t => t.folder.split('/')[0] === f).length), to: ['mine', f] })),
      ...packs.map((p, i) => ({ name: `${p.name}.zip`, about: p.good.length.toLocaleString('en'), to: [`pack${i}`] }))
    ], motions: [] };
    if (top === 'model') return { folders: [], motions: host.model().map(own) };
    if (top === 'original') return { folders: [], motions: host.original().map(own) };
    if (top === 'written') return { folders: [], motions: host.written().map(own) };
    if (top === 'cmu' && rest[0] === 'picked') return { folders: [], motions: [...NICE.keys()].map(id => every.find(m => m.id === id)).filter(Boolean).map(recorded) };
    const kindName = k => say(KINDS.find(([n]) => n === k)?.[1] ?? ['まだ分けていないもの', 'Not sorted yet']);
    if (top === 'cmu' && rest[0] === 'kind') return { folders: [], motions: every.filter(m => kindOf(m) === rest[1]).map(recorded) };
    if (top === 'cmu' && rest[0] === 'people') return { folders: [...new Set(every.map(m => m.who))].map(w => ({ name: `${w} ${whose.get(w) ?? ''}`.trim(), about: String(every.filter(m => m.who === w).length), to: ['cmu', w] })), motions: [] };
    if (top === 'cmu' && rest.length) return { folders: [], motions: every.filter(m => m.who === rest[0]).map(recorded) };
    if (top === 'cmu') {
      const many = new Map(); for (const m of every) many.set(kindOf(m), (many.get(kindOf(m)) ?? 0) + 1);
      return { folders: every.length ? [{ name: say(['★ 始めやすいもの', '★ A few to start with']), about: String(cmu.motions.length), to: ['cmu', 'picked'] },
        ...['walk', 'run', 'jump', 'turn', 'stand', 'sit', 'floor', 'fall', 'climb', 'dance', 'fight', 'sport', 'acrobatics', 'work', 'talk', 'pretend', 'other'].filter(k => many.has(k)).map(k => ({ name: kindName(k), about: many.get(k).toLocaleString('en'), to: ['cmu', 'kind', k] })),
        { name: say(['人ごとに', 'By who did it']), about: String(whose.size), to: ['cmu', 'people'] }] : [], motions: every.length ? [] : (cmu?.motions ?? []).map(own), note: ['mocap.cs.cmu.edu の記録。NSF EIA-0196217 の助成によるものです。自由に使えますが、動きとして売ることはできません。', 'Recorded at Carnegie Mellon, mocap.cs.cmu.edu, with funding from NSF EIA-0196217. Free to use, change and pass on, but not to sell as motions.'] };
    }
    if (top === 'mine') return sorted(items, t => t.folder, t => ({ name: t.name, about: `${secondsOf(t.text).toFixed(1)} s`, text: async () => t.text, id: t.id }));
    const pack = packs[+top.slice(4)];
    const all = sorted(pack.good, e => e.path.split('/').slice(0, -1).join('/'), e => entry(pack, e));
    all.motions.sort((a, b) => natural(b.name, a.name)); // The later ones first
    all.folders.reverse();
    all.pack = pack;
    if (pack.good.some(e => said(e.path))) all.note = ['番号が大きいほど後の記録で、きれいなことが多いです。', 'Higher numbers were recorded later, and are often cleaner. They come first here.'];
    return all;
  }
  const entry = (pack, e) => {
    const file = e.path.split('/').at(-1), own = file.replace(/\.\w+$/, ''), folder = [pack.name, ...e.path.split('/').slice(0, -1)].join('/');
    const before = () => items.find(t => t.folder === folder && t.name.startsWith(clean([own, said(file)].filter(Boolean).join(' '))));
    return { name: [own, said(file)].filter(Boolean).join(' '), about: `${(e.size / 1e6).toFixed(1)} MB`,
      open: async () => { const files = await filesOf(pack, e); return (await host.convert(files, true)).map(c => ({ ...c, keep: async () => (before() ?? await store(files[0], folder, c)).text })); },
      text: async () => { const had = items.find(t => t.folder === folder && (t.name === clean([own, said(file)].filter(Boolean).join(' ')) || t.name.startsWith(clean([own, said(file)].filter(Boolean).join(' '))))); return (had ?? (await bring(await filesOf(pack, e), folder))[0])?.text; } };
  };
  function everywhere(words) { // Whatever has all of these words in its name
    const w = words.toLowerCase().split(/\s+/).filter(Boolean), has = t => { const l = t.toLowerCase(); return w.every(x => l.includes(x)); }, own = text => ({ name: host.said(titleOf(text)), about: `${secondsOf(text).toFixed(1)} s`, text: async () => text });
    const all = [...host.model(), ...host.original(), ...host.written(), ...(every.length ? [] : cmu?.motions ?? [])].filter(t => has(titleOf(t))).map(own);
    for (const m of every) if (has(`${NICE.get(m.id) ?? ''} ${m.id} ${about?.get(m.id) ?? ''} ${whose.get(m.who) ?? ''}`)) all.push(recorded(m));
    for (const t of items) if (has(`${t.folder} ${t.name}`)) all.push({ name: t.name, about: t.folder, text: async () => t.text, id: t.id });
    for (const p of packs) for (const e of p.good) if (has(`${e.path} ${said(e.path)}`)) all.push(entry(p, e));
    return all;
  }

  const NAMES = { model: ['この体の動き', "This body's own"], imported: ['読み込んだ動き', 'Imported'], original: ['元からある動き', 'Came with the app'], cmu: ['モーションキャプチャ（CMU）', 'Motion capture, from CMU'], written: ['言葉で書いた動き', 'Written'], mine: null };
  async function choose(then, never, player) { // Opens it. then(text) gets what was chosen. player shows a motion on the body, until then.
    await ready; await starter();
    const { panel } = host, values = { looked };
    let busy = false, asked = '', seen = null, running = 0, wasIn = 0, side = 0.6;
    const bones = document.createElement('canvas');
    bones.className = 'bones';
    bones.setAttribute('aria-label', say(['記録の骨', 'The bones, as recorded']));
    { let from = null; bones.addEventListener('pointerdown', e => { from = e.clientX; bones.setPointerCapture(e.pointerId); }); bones.addEventListener('pointermove', e => { if (from !== null) { side += (e.clientX - from) * 0.012; from = e.clientX; } }); for (const n of ['pointerup', 'pointercancel']) bones.addEventListener(n, () => { from = null; }); }
    const tick = now => { // The bones as they were recorded, before anything was made of them. A finger turns them.
      running = requestAnimationFrame(tick);
      const b = seen?.clips[values.which]?.bones;
      if (!b || !bones.isConnected || now - wasIn < 33) return;
      wasIn = now;
      const w = bones.clientWidth, h = bones.clientHeight, more = Math.min(2, devicePixelRatio || 1), g = bones.getContext('2d');
      if (bones.width !== Math.round(w * more)) { bones.width = Math.round(w * more); bones.height = Math.round(h * more); }
      g.setTransform(more, 0, 0, more, 0, 0);
      g.clearRect(0, 0, w, h);
      const f = b.frames[Math.floor(Math.max(0, now - seen.began) / 1000 * b.rate) % b.frames.length], k = (h - 22) / Math.max(b.high - b.low, b.wide * 0.5), c = Math.cos(side), s = Math.sin(side), at = i => [w / 2 + (f[i] * c + f[i + 2] * s) * k, h - 11 - (f[i + 1] - b.low) * k];
      g.strokeStyle = '#26331f55'; g.lineWidth = 1; g.beginPath(); g.moveTo(12, h - 10); g.lineTo(w - 12, h - 10); g.stroke();
      g.strokeStyle = '#b8365a'; g.lineWidth = 3; g.lineCap = 'round'; g.beginPath();
      for (let i = 0; i < f.length; i += 6) { g.moveTo(...at(i)); g.lineTo(...at(i + 3)); }
      g.stroke();
      g.fillStyle = '#26331f';
      for (let i = 0; i < f.length; i += 6) { const [x, y] = at(i + 3); g.fillRect(x - 2, y - 2, 4, 4); }
    };
    running = requestAnimationFrame(tick);
    const stop = () => { cancelAnimationFrame(running); player?.stop(); };
    const show = () => { seen.began = performance.now(); player?.show(seen.clips[values.which].text); };
    const get = async m => {
      if (busy) return;
      busy = true;
      try {
        const clips = m.open ? await m.open() : [{ text: await m.text() }];
        if (!panel.isOpen) return void (busy = false);
        if (!clips[0]?.text) throw new Error('Nothing moves in it.');
        seen = { m, name: m.name, clips }; values.which = 0;
        show(); panel.draw();
      }
      catch (error) { console.warn(error); host.tell(error.said ?? ['読めません。', "It can't be read."]); }
      busy = false;
    };
    const go = to => { path = to; shown = 60; seen = null; looked = values.looked = ''; panel.draw(); panel.top(); };
    const all = async pack => { // Brings everything that is here
      if (busy) return;
      busy = true;
      const { under } = { under: path.slice(1).join('/') }, list = pack.good.filter(e => !under || e.path.startsWith(under + '/'));
      let good = 0, bad = 0;
      for (const e of list) {
        if (!panel.isOpen) break;
        try { await entry(pack, e).text(); ++good; } catch { ++bad; }
        host.tell([`${good} / ${list.length}`, `${good} of ${list.length}${bad ? `, ${bad} couldn't be read` : ''}`]);
        await new Promise(done => setTimeout(done, 0));
      }
      busy = false;
      if (panel.isOpen) panel.draw();
    };
    panel.open({
      title: ['動きの図書館', 'Motions'], values,
      rows: () => {
        const here = looked ? { folders: [], motions: everywhere(looked) } : inside(), many = here.motions.length;
        return [
          ...(seen ? [
            ...(seen.clips[values.which].bones ? [{ type: 'stage', stage: bones }] : []),
            { type: 'note', name: seen.clips[values.which].bones ? [`${seen.name}。上は記録の骨、後ろは今の体です。「これを使う」までは何も残りません。`, `${seen.name}. These are its bones as recorded, and behind is your model doing it. Nothing is kept until you press Use this.`] : [`${seen.name}。気に入ったら「これを使う」。`, `${seen.name}. If it is the one, press Use this.`] },
            ...(seen.clips.length > 1 ? [{ type: 'choice', k: 'which', name: ['中の動き', 'Which one in it'], options: seen.clips.map((c, i) => [i, c.clip || `${i + 1}`]), then: () => { show(); panel.draw(); } }] : [])] : []),
          { type: 'search', k: 'looked', name: ['探す（歩く、crawl、limp…）', 'Search, like walk, crawl or limp'], then: v => { looked = v.trim(); shown = 60; seen = null; panel.draw(); } },
          ...(looked ? [{ type: 'note', name: [`${many} 件`, `${many.toLocaleString('en')} found`] }] : path.length ? [{ type: 'button', name: [`← ${NAMES[path[0]] ? NAMES[path[0]][0] : path.slice(1).join(' / ') || packs[+path[0].slice(4)]?.name}`, `← ${NAMES[path[0]] ? NAMES[path[0]][1] : path.slice(1).join(' / ') || packs[+path[0].slice(4)]?.name}`], act: () => go(path[0] === 'mine' && path.length === 2 || path[0].startsWith('pack') && path.length === 1 ? ['imported'] : path.slice(0, -1)) }] : []),
          ...here.folders.map(f => ({ type: 'item', folder: true, name: f.name, about: f.about, act: () => go(f.to) })),
          ...here.motions.slice(0, shown).map(m => ({ type: 'item', on: seen?.name === m.name, name: m.name, about: m.about, act: () => get(m) })),
          ...(many > shown ? [{ type: 'button', name: [`もっと（あと ${many - shown}）`, `More, ${(many - shown).toLocaleString('en')} are left`], act: () => { shown += 120; panel.draw(); } }] : []),
          ...(here.note ? [{ type: 'note', name: here.note }] : []),
          ...(here.pack && !looked ? [{ type: 'button', name: ['ここの全部を取り込む', 'Bring all of these here'], act: () => all(here.pack) }] : []),
          ...(path[0] === 'mine' && !looked ? [{ type: 'button', name: ['このフォルダーを捨てる', 'Throw this folder away'], act: async () => { const under = path.slice(1).join('/'); if (asked !== under) { asked = under; return host.tell(['もう一度押すと捨てます。', 'Tap again to throw it away.']); } asked = ''; for (const t of items.filter(t => t.folder === under || t.folder.startsWith(under + '/'))) await drop('motions', t.id); items = items.filter(t => t.folder !== under && !t.folder.startsWith(under + '/')); go(['imported']); } }] : []),
          ...(path[0] === 'imported' && !looked ? [
            { type: 'button', name: ['ファイルを足す（.bvh .glb .zip）', 'Add files: .bvh, .glb or a .zip of them'], act: () => host.pick(async files => {
              try {
                const zips = files.filter(f => /\.zip$/i.test(f.name)), others = files.filter(f => !/\.zip$/i.test(f.name));
                for (const z of zips) await openPack(z);
                if (others.length) { host.tell(['読んでいます。', 'Reading them.']); const made = await bring(others, host.english ? 'Added' : '追加'); if (!made.length) throw Object.assign(new Error('none'), { said: others.some(f => /\.fbx$/i.test(f.name)) ? ['.fbx は読めません。', "I can't read .fbx. Choose .bvh, .glb or .gltf."] : ['動きが入っていません。', 'Nothing moves in these files.'] }); host.tell([`${made.length} 個足しました。`, `${made.length} added.`]); path = ['mine', made[0].folder]; }
                if (zips.length) { path = [`pack${packs.length - 1}`]; host.tell([`${packs.at(-1).good.length} 個の動きがあります。`, `${packs.at(-1).good.length.toLocaleString('en')} motions in it. Nothing is copied until you choose it.`]); }
                if (panel.isOpen) panel.draw();
              } catch (error) { console.warn(error); host.tell(error.said ?? ['読めません。', "It can't be read."]); }
            }) },
            { type: 'note', name: ['.bvh はモーションキャプチャで最もよく使われる形です。動きはそのまま残り、変えるときは写しを変えます。', '.bvh is what most motion capture is kept as. A motion stays exactly as it came. Whatever you change is a copy.'] }] : [])
        ];
      },
      ok: ['これを使う', 'Use this'],
      get done() { return seen && (async () => {
        stop();
        try { const c = seen.clips[values.which]; then(c.keep ? await c.keep() : c.text); } catch (error) { console.warn(error); host.tell(['残せません。', "It couldn't be kept."]); never(); }
      }); },
      cancel() { stop(); never(); }
    });
  }
  return { choose, short, long, ready, get size() { return items.length; } };
}
