// The calculator: its keys, its programs, and what it is prepared to say.
{
  const $ = id => document.getElementById(id);
  // Whether to keep things still: as the phone asks, unless the settings say otherwise (F5)
  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  const still = { get matches() { return state.move ? state.move === 2 : calm.matches; } };
  // Which materials turn to jelly when things are see-through, and how much they stop
  const jelly = clear => Array.from({ length: 48 }, (_, i) => clear[i] ?? 1);
  const crystal = stop => Object.fromEntries(Array.from({ length: 7 }, (_, i) => [16 + i, stop]));

  // Every label is [Japanese, how it's read, English].
  const words = {
    menu: ['メニュー', 'menyū', 'menu'], undo: ['戻る', 'もどる', 'back'],
    home: ['全体', 'ぜんたい', 'whole'], words: ['言葉', 'ことば', 'words'],
    up: ['上', 'うえ', 'raise the cut'], down: ['下', 'した', 'lower the cut'],
    left: ['左', 'ひだり', 'turn left'], right: ['右', 'みぎ', 'turn right'],
    del: ['消す', 'けす', 'delete'], clear: ['全消', 'ぜんけし', 'clear'],
    x: ['x', '', 'x'], z: ['z', '', 'z'], pow: ['xⁿ', '', 'to a power'], par: ['( )', '', 'brackets'], flip: ['反転', 'はんてん', 'flip'], '∂': ['∂', '', 'derivative'], '∫': ['∫', '', 'integral'],
    prev: ['前', 'まえ', 'prev'], next: ['次', 'つぎ', 'next'], draw: ['描く', 'かく', 'draw'], save: ['保存', 'ほぞん', 'save']
  };

  // How it looks is said by each program and place itself, with look. Settings are only what is about you and your phone.
  const SHAPES = ['cubes', 'octahedra', 'dodecahedra', 'spheres', 'none'];

  // Walking through the land, which has no text to say it. In places it is only what there is to choose from. Each is a name in world.js.
  const outside = {
    light: [['昼', 'ひる', 'day', 'day'], ['夕焼け', 'ゆうやけ', 'red', 'dusk'], ['宵', 'よい', 'purple', 'purple'], ['闇夜', 'やみよ', 'blue', 'blue'], ['普通の昼', 'ふつう', 'plain', 'plain']],
    fog: [['遠い', 'とおい', 'far', 'far'], ['近い', 'ちかい', 'near', 'near'], ['霧', 'きり', 'mist', 'mist'], ['快晴', 'かいせい', 'clear', 'clear']],
    motion: [['滑る', 'すべる', 'glide', 'glide'], ['止める', 'とめる', 'held', 'held'], ['60コマ', 'ろくじゅうこま', '60 fps', 'smooth']],
    detail: [['自然', 'しぜん', 'natural', 'natural'], ['8ビット', 'はちビット', '8-bit', 'blocky']]
  };

  // Everything on the menu is a program, and all but the graph and the creator are texts, in the
  // language of recipes/LANGUAGE.md in the engine. They can be opened in the library and changed. A
  // changed one that came with the calculator can always be had back.
  const BUILT = { ...PROGRAMS, ...RECIPES, ...TRAINING, ...MOTIONS };
  const isMotion = text => /^\s*(#[^\n]*\n\s*)*motion\b/i.test(text ?? ''); // How a skeleton moves. It needs a model to be seen.
  const textOf = id => written_.find(r => r.id === id)?.text ?? (Object.hasOwn(BUILT, id) ? BUILT[id] : undefined);
  const small = text => /^\s*world\s+(16|32|64|128)\b(?!.*fine\s+2)/im.test(text); // Small enough to be a model
  const isWorld = text => !isMotion(text) && (/^[ \t]*(walk|stand|person)\b/im.test(text) || (/^[ \t]*world\b/im.test(text) && !small(text))); // One is walked in, the other is looked at
  const three = t => { const a = t.split(' / ').map(p => p.trim()); return a.length < 2 ? [t, t, t] : a.length === 2 ? [a[0], a[0], a[1]] : a; }; // As it is written in them: 上段 / じょうだん / top
  const two = t => { const a = three(t); return [a[0], a[2]]; };
  const titled = text => /^[ \t]*(?:name|motion)[ \t]+([^\n#]+)/im.exec(text)?.[1].trim().slice(0, 80) ?? '?';
  let running = null; // The one on the screen: its id, what the engine says about it, and how high it is
  const talk = { // To the engine, and back
    put(text) { const b = new TextEncoder().encode(text); engine.HEAPU8.set(b, engine._vox_text(b.length)); },
    get() { const at = engine._vox_text(-1); return new TextDecoder().decode(engine.HEAPU8.slice(at, at + engine._vox_text_length())); }
  };
  function growProgram(id, own, follows) {
    const attempt = text => {
      talk.put(Object.entries(own).map(e => e.join(' ')).join('\n'));
      engine._vox_given(follows ? 1 : 0);
      talk.put(text);
      const wrong = engine._vox_program(1);
      return wrong ? { wrong: talk.get(), line: wrong - 1 } : null;
    };
    const no = attempt(textOf(id));
    if (no) { // Something is wrong with it since it was changed
      if (!BUILT[id] || attempt(BUILT[id])) throw Object.assign(new Error(no.wrong), { line: no.line });
    }
    engine._vox_about(0);
    const about = JSON.parse(talk.get());
    running = { id, about, high: engine._vox_reach(1) / 1000 };
    return about;
  }
  const textual = id => programs[id] ??= {
    text: true,
    get about() { return running?.id === id ? running.about : null; },
    get name() { return three(this.about?.name ?? titled(textOf(id) ?? '')); },
    get short() { return places[id] ?? this.name; },
    get height() { return (running?.high ?? 0.5) * 0.42; },
    get jelly() { return jelly(Object.fromEntries(Object.entries(this.about?.jelly ?? {}).map(([m, p]) => [m, p / 100]))); },
    get soft() { return [1, 2, 3, 4, 5].map(i => { const k = this.about?.keys.find(k => k[0] === `f${i}`); return k ? three(k[1] || `F${i}`) : ['', '', '']; }); },
    on() { return [1, 2, 3, 4, 5].flatMap(i => this.about?.keys.some(k => k[0] === `f${i}` && k[2]) ? [i - 1] : []); },
    numbers() { return this.about ? this.about.sliders.slice(0, 3).map(k => this.about.state[k]) : []; },
    build(s, follows) { ranText = textOf(id); const own = Object.entries(s.own[id] ?? {}), kept = follows ? own : own.filter(([k]) => Sliders.find(ranText).some(f => f.k === k)); s.own[id] = growProgram(id, Object.fromEntries(kept), follows).state; },
    press(i) { pressed(`f${i + 1}`); }
  };
  const programs = {};
  // Graphs. An expression is plain text, in the language of VoxAlgebra.hpp: brackets, exponents,
  // multiplication and addition. Nothing is taken away or divided, and nothing is worked out for you.
  const REACH = [2, 4, 8, 16, 32];
  // Exponents are always in brackets, and in them [1|2] is a fraction. See editor.js.
  const EXAMPLES = ['4^(-1)(x^(2)+z^(2))', '8^(-1)(x^(3)+-3x*z^(2))', 'x^(2)', '4(1+x^(2)+z^(2))^(-1)', '3^(-1)x^(3)+-x', '(x^(2)+z^(2))^([1|2])', '2^(x)', 'x^(-1)', '2^(-1)x*z', '(16+-x^(2)+-z^(2))^([1|2])', '2x^([2|3])'];
  const algebra = { // Talks to the engine
    put(text) { const at = engine._vox_text(text.length); for (let i = 0; i < text.length; ++i) engine.HEAPU8[at + i] = text.charCodeAt(i); },
    get() { const at = engine._vox_text(-1); return String.fromCharCode(...engine.HEAPU8.subarray(at, at + engine._vox_text_length())); },
    run(text, how, by = 'x') { this.put(text); const said = engine._vox_algebra(how, by.charCodeAt(0)); return { said, text: this.get() }; },
    uses(text, v) { this.put(text); return !!engine._vox_uses(v.charCodeAt(0)); }
  };
  // As people write it. Exponents go up where they belong, without their brackets, and a fraction
  // is one number over another. Every character remembers its place, so that it can be touched.
  function written(text, chosen, caret = -1) {
    let placed = false;
    const within = (s, e) => chosen && s >= chosen[0] && e <= chosen[1] ? 'chosen' : '';
    const box = (to, tag, n, kind = '') => { const e = document.createElement(tag); e.className = `${kind} ${within(n.s, n.e)}`; e.dataset.i = n.s; to.append(e); return e; };
    const letter = (to, i, show) => { const e = document.createElement('span'); e.textContent = show; e.dataset.i = i; e.className = within(i, i + 1); to.append(e); };
    const mark = (to, at) => { if (at === caret && !placed) { placed = true; to.append(Object.assign(document.createElement('b'), { className: 'caret' })); } };
    const draw = (to, n) => {
      if (n.k === 'hole') { // Something is missing here
        const here = n.s === caret;
        mark(to, n.s);
        if (!here || /[([|]/.test(text[n.s - 1] ?? '')) { const e = document.createElement('span'); e.textContent = '\u25a1'; e.className = 'hole'; e.dataset.at = n.s; to.append(e); }
        return;
      }
      if (n.k === 'up') { const up = box(to, 'sup', n); draw(up, n.kids[0]); return mark(up, n.e - 1); }
      if (n.k === 'frac') { const f = box(to, 'span', n, 'frac'); for (const half of n.kids) { const h = box(f, 'span', half); draw(h, half.kids[0]); mark(h, half.e); } return; }
      if (n.k === 'integral') { letter(to, n.s, '∫'); draw(to, n.kids[0]); mark(to, n.e - 1); return letter(to, n.s, ` d${text[n.s + 1]}`); }
      for (let i = n.s; i < n.e;) {
        mark(to, i);
        const kid = n.kids.find(k => k.s === i && (k.e > i || k.k === 'hole') && !k.done);
        if (kid) { kid.done = true; draw(to, kid); i = kid.e; continue; }
        if (!(n.k === 'pow' && text[i] === '^')) letter(to, i, { '*': '×', '-': '−' }[text[i]] ?? text[i]);
        ++i;
      }
      const end = n.kids.at(-1);
      if (end?.k === 'hole' && !end.done) draw(to, end);
    };
    const out = document.createDocumentFragment();
    draw(out, Editor.parse(text));
    mark(out, text.length);
    return out;
  }
  const UP = { '-': '⁻', x: 'ˣ', z: 'ᶻ' };
  const inLine = text => text.replace(/\^\((-?(?:\d+|[xz]))\)/g, (_, n) => [...n].map(c => UP[c] ?? '⁰¹²³⁴⁵⁶⁷⁸⁹'[c]).join('')).replaceAll('*', '×').replaceAll('-', '−').replaceAll('|', '/').replace(/[[\]]/g, ''); // For names, which have no raised letters
  const JELLY = [0.5, 0.18]; // How much of the light a voxel of a graph stops: a surface is only a few thick
  programs.graph = {
    name: ['グラフ', 'gurafu', 'Graph'], short: ['グラフ', 'gurafu', 'graph'], height: 0.57, get jelly() { return state.filled === 2 ? jelly({}) : jelly({ ...crystal(JELLY[state.filled]) }); }, // Thick, or solid
    get soft() { const r = REACH[state.reach]; return [state.by ? ['z で', 'ぜっと', 'by z'] : ['x で', 'えっくす', 'by x'], [`±${r}`, '', `±${r}`], [['面', 'めん', 'surface'], ['中まで', 'なかまで', 'filled'], ['不透明', 'ふとうめい', 'solid']][state.filled], ['例', 'れい', 'example'], ['+C', 'ていすう', '+C']]; },
    on: () => -1, numbers: () => [],
    build(s) { algebra.put(s.f); if (!engine._vox_graph(REACH[s.reach], s.filled === 1)) { s.f = EXAMPLES[0]; algebra.put(s.f); engine._vox_graph(REACH[s.reach], s.filled === 1); } },
    press(i, s) {
      if (i === 0) { s.by ^= 1; return keep(); }
      remember();
      if (i === 1) { s.reach = (s.reach + 1) % REACH.length; show(); }
      if (i === 2) { s.filled = (s.filled + 1) % 3; show(); }
      if (i === 3) graphOf(EXAMPLES[(EXAMPLES.indexOf(s.f) + 1) % EXAMPLES.length], true);
      if (i === 4) { const r = algebra.run(`${s.f}+1`, 0); if (r.said === 1 || r.said === 2) graphOf(r.text, true); } // It could be anything
    }
  };
  function graphPose() { // One in x alone is seen from the front, and a surface from a corner
    const flat = !algebra.uses(state.f, 'z');
    return flat ? { turn: Math.PI / 2 - 0.3, tilt: 0.2, zoom: 0.98 } : { turn: Math.PI / 2 - 0.62, tilt: 0.5, zoom: 0.8 };
  }
  // Shows a new graph. If the view fitted the old one, it may need to move.
  function graphOf(text, remembered) {
    if (!remembered) remember();
    const was = state.program === 'graph' && algebra.uses(state.f, 'z');
    const moved = state.program !== 'graph' || was !== algebra.uses(text, 'z');
    state.program = 'graph';
    state.f = text;
    typed = '';
    chosen = lastRewrite = null;
    setting = false;
    if (moved) view.home(graphPose());
    show(moved);
  }
  function change2(how) { // The derivative, 1, or the integral, 2, of what is typed or of what is drawn
    const by = state.by ? 'z' : 'x', from = Editor.tidy(typed && !/^\d+$/.test(typed) || state.program !== 'graph' && typed ? typed : state.f);
    if (state.program !== 'graph' && !typed) return run('graph');
    const { said, text } = algebra.run(from, how, by);
    if (!said) { buzz('no'); return tell(['まだ式になっていません。', "That isn't an expression yet."]); }
    if (said === 3) { buzz('no'); return tell(['数が大きすぎます。', 'The numbers got too big.']); }
    graphOf(text);
    lastRewrite = { how, from };
    labels();
  }

  // The creator. It edits the tree in Voxigen's memory, so build() only puts one there.
  const TOOLS = [['置く', 'おく', 'add'], ['削る', 'けずる', 'take'], ['塗る', 'ぬる', 'paint']];
  const NAMES = ['', ['蜂蜜', 'honey'], ['檸檬', 'lemon'], ['木苺', 'raspberry'], ['苺', 'strawberry'], ['深緑', 'deep teal'], ['薄荷', 'mint'], ['生クリーム', 'cream'], ['桃色', 'pink icing'], ['種', 'seed red'], ['皿', 'plate blue'], ['墨', 'ink'], ['抹茶', 'matcha'], ['チョコ', 'chocolate'], ['石', 'stone'], ['紙', 'paper'],
    ['結晶 1', 'crystal 1'], ['結晶 2', 'crystal 2'], ['結晶 3', 'crystal 3'], ['結晶 4', 'crystal 4'], ['結晶 5', 'crystal 5'], ['結晶 6', 'crystal 6'], ['結晶 7', 'crystal 7'],
    ['肌 1', 'skin 1'], ['髪', 'hair'], ['藍', 'denim'], ['鋼', 'steel'], ['木', 'wood'], ['ガラス', 'glass'], ['肌 2', 'skin 2'], ['肌 3', 'skin 3'], ['革', 'leather'], ['帆布', 'canvas'], ['古い木', 'timber'], ['板', 'plank'], ['瓦', 'shingle'], ['煉瓦', 'brick'], ['真鍮', 'brass'], ['鉄', 'iron'], ['白', 'white']];
  const MATERIAL_WORDS = 'air amber butter berry rose teal mint cream icing red plate ink matcha chocolate stone paper crystal1 crystal2 crystal3 crystal4 crystal5 crystal6 crystal7 skin hair denim steel wood glass umber bronze leather canvas timber plank shingle brick brass iron white'.split(' '); // As recipes call them
  // words is the piece being worked on. If there are several, pieces has all of them, and links what holds
  // them together. text is the recipe it was grown from, as long as nothing else was done to it.
  const bench = { bends: '', words: null, levels: 5, id: null, name: null, past: [], saved: true, sure: false, pieces: null, links: [], names: null, motions: [], bends: '', fine: 0, active: 0, text: null, seed: 1 };
  // The cube that is drawn along the model: how long its sides are, and how thick a layer it works on, in voxels of the usual size
  const SIZES = [0.5, 1, 2, 4, 8, 16, 32], DEPTHS = [0.25, 0.5, 1, 2, 4, 8, 16];
  const part = n => ({ 0.25: '¼', 0.5: '½' }[n] ?? n);
  const maker = { tool: 0, size: 3, depth: 2, mirror: 0, material: 9, morph: 'grow', seed: 1 };
  // The blocks to start from: which one, and how many times the voxels double up to its box
  const STARTS = {
    cell: [0, 5, ['細胞', 'さいぼう', 'one cell']], cube: [1, 5, ['立方', 'りっぽう', 'cube']], slab: [2, 5, ['板', 'いた', 'slab']], ball: [3, 5, ['球', 'きゅう', 'ball']],
    column: [4, 5, ['柱', 'はしら', 'column']], whole: [5, 5, ['塊', 'かたまり', 'full block']], bigslab: [2, 6, ['大きな板', 'いた', 'big slab']], bigwhole: [5, 6, ['大きな塊', 'かたまり', 'big block']], person: [0, 7, ['人', 'ひと', 'person']]
  };
  const MORPHS = { swell: [0, ['膨らむ', 'ふくらむ', 'swell']], thin: [1, ['痩せる', 'やせる', 'thin']], round: [2, ['丸める', 'まるめる', 'round']], crumble: [3, ['崩す', 'くずす', 'crumble']], grow: [4, ['育てる', 'そだてる', 'grow']] };
  programs.make = {
    name: ['作る', 'つくる', 'Create'], short: ['作る', 'つくる', 'create'], height: 0.3, jelly: jelly({ ...crystal(0.12), 7: 0.12, 8: 0.12 }),
get soft() { const n = part(SIZES[maker.size]), d = part(DEPTHS[maker.depth]); return [TOOLS[maker.tool], [`− ${n}³ +`, `大きさ ${n}`, `− ${n}³ +`, 1], [`−深さ${d}+`, `深さ ${d}`, `−${d} deep+`, 1], ['道具', 'どうぐ', 'tools'], ['新しい', 'あたらしい', 'new']]; },
    on: () => -1, numbers: () => [],
    build() {
      if (!bench.words || !load(bench)) { engine._vox_start(5, 0, 9); Object.assign(bench, { words: readOut(), levels: 5, pieces: null, links: [], names: null, motions: [], bends: '', fine: 0, active: 0, text: null }); }
      bench.past = [];
    },
    press(i, _, by = 0) { // by: -1 or 1 from the sides of a button. A key goes round and round.
      if (i === 0) { maker.tool = (maker.tool + 1) % 3; shaving.again(); }
      if (i === 1 || i === 2) {
        const all = i === 1 ? SIZES : DEPTHS, k = i === 1 ? 'size' : 'depth', was = maker[k];
        maker[k] = by ? Math.max(0, Math.min(all.length - 1, was + by)) : (was + 1) % all.length;
        const small = all[maker[k]] < 1 && all[was] >= 1, size = SIZES[maker.size], depth = DEPTHS[maker.depth];
        tell(depth > size ? ['深さは大きさまでです。', 'It goes no deeper than the cube is wide.'] : small ? ['小さなボクセルです。必要な所だけ細かくなります。', 'Small voxels. The model only gets finer where you use them.']
          : i === 1 ? [`立方体の一辺は ${part(size)}。`, `The cube is ${part(size)} wide.`] : [`一度に ${part(depth)} の層。`, `One stroke works on a layer ${part(depth)} thick.`]);
        shaving.again();
      }
      if (i === 3) openMenu(true, 'tools');
      if (i === 4) openMenu(true, 'starts');
    }
  };
  function load({ words, levels }) { engine.HEAPU32.set(words, engine._vox_incoming(words.length) >> 2); return engine._vox_load(levels); }
  function readOut() { const at = engine._vox_words() >> 2; return engine.HEAPU32.slice(at, at + engine._vox_word_count()); }
  const colorOf = i => { const c = engine._vox_color(i); return c < 0 ? '#ffffff' : '#' + c.toString(16).padStart(6, '0'); };
  const palette = () => Array.from({ length: 48 }, (_, i) => { const c = Math.max(0, engine._vox_color(i)); return [c >> 16, c >> 8 & 255, c & 255].map(v => v / 255); });

  // Everything there is to go back to. Trees are never changed once read out, so this takes no room.
  const snapshot = () => { const { words, levels, fine, pieces, links, names, motions, bends, active, text, seed, id, name } = bench; return { words, levels, fine, pieces, links, names, motions, bends, active, text, seed, id, name }; };
  // Voxels half as long, or a quarter. The words of it stay the same: only what is made with them later takes more.
  function finer(to) {
    const more = to - bench.fine;
    if (more <= 0) return;
    Object.assign(bench, { fine: to, levels: bench.levels + more, links: bench.links.map(l => ({ ...l, at: l.at.map(v => v * 2 ** more) })) });
    load(bench);
  }
  function together() { // All the pieces, as one tree to be shown
    if (!bench.pieces) return bench.words;
    workshop.lend();
    engine._vox_pieces_show();
    const at = engine._vox_words_of(1) >> 2;
    return engine.HEAPU32.slice(at, at + engine._vox_word_count());
  }
  // A body that moves, from its pieces, as the engine left it (see vox_body)
  const body = (levels, fine = 0) => { view.cube = null; view.setBody(engine, levels, fine, state.style); };
  const look = (words, levels, fine = bench.fine) => { view.cube = shaving.shown(levels - fine); view.setTree(words, levels, palette(), jelly({}), fine); view.draw(); };
  const refresh = () => look(together(), bench.levels);
  // After an edit: show it, and keep a copy in this browser in case the page closes. same says that the
  // voxels are still what the recipe gives.
  function edited(before, same) {
    if (before) { bench.past.push(before); if (bench.past.length > 100) bench.past.shift(); }
    bench.words = readOut();
    bench.levels = engine._vox_levels();
    if (!same) bench.text = null;
    if (bench.pieces) {
      bench.pieces = bench.pieces.map((w, i) => i === bench.active ? bench.words : w);
      if (bench.words[0] === 0) { without(i => i === bench.active); load(bench); bench.words = readOut(); }
    }
    bench.saved = bench.sure = false;
    refresh();
    keepBench();
  }
  function without(gone) { // Leaves out pieces of which nothing is left, and what held them
    const stays = bench.pieces.map((_, i) => i).filter(i => !gone(i)), kept = stays.length ? stays : [0];
    if (kept.length === bench.pieces.length) return;
    bench.links = bench.links.filter(l => kept.includes(l.a) && kept.includes(l.b)).map(l => ({ ...l, a: kept.indexOf(l.a), b: kept.indexOf(l.b) }));
    bench.pieces = kept.map(i => bench.pieces[i]);
    bench.names &&= kept.map(i => bench.names[i]);
    bench.active = Math.max(0, kept.indexOf(bench.active));
    bench.words = bench.pieces[bench.active];
    if (kept.length < 2) Object.assign(bench, { pieces: null, links: [], names: null, active: 0 });
  }
  function goTo(then, as) { // Back to a snapshot. as: as saved as it was
    Object.assign(bench, then, as ? {} : { saved: false, sure: false });
    load(bench);
    refresh();
    keepBench();
    labels();
  }
  function activate(i) { bench.active = i; bench.words = bench.pieces[i]; load(bench); keepBench(); labels(); }
  let benchTimer = 0;
  function keepBench() { clearTimeout(benchTimer); benchTimer = setTimeout(writeBench, 400); }
  addEventListener('pagehide', () => { if (benchTimer) writeBench(); });
  // Two letters for each number, as there is only so much room. 256 is added, as the first few letters take six when written down.
  const tight = w => { const half = new Uint16Array(w.buffer, w.byteOffset, w.length * 2).map(v => v + 256); let s = ''; for (let i = 0; i < half.length; i += 16384) s += String.fromCharCode(...half.subarray(i, i + 16384)); return s; };
  const loose = s => { if (Array.isArray(s)) return Uint32Array.from(s); const half = new Uint16Array(s.length); for (let i = 0; i < s.length; ++i) half[i] = s.charCodeAt(i) - 256; return new Uint32Array(half.buffer); };
  function writeBench() {
    benchTimer = 0;
    const { levels, fine, id, name, saved, person, words, pieces, links, names, motions, active, text, seed } = bench, all = pieces ?? [words], small = all.reduce((n, w) => n + w.length, 0) < 900000;
    try { localStorage.setItem('graphilator-bench', JSON.stringify({ levels, fine, id, name, saved, person, words: small ? tight(words) : null, text, seed, ...(pieces && small ? { pieces: pieces.map(tight), links, names, motions: motions.map(library.short), bends: bench.bends, active } : {}) })); } catch { /* full or private */ }
  }
  function restoreBench() {
    try {
      const b = JSON.parse(localStorage.getItem('graphilator-bench'));
      if ((Array.isArray(b?.words) || typeof b?.words === 'string' && b.words.length % 2 === 0) && Number.isInteger(b.levels)) Object.assign(bench, { words: loose(b.words), levels: b.levels, person: b.person === true, fine: [1, 2].includes(b.fine) ? b.fine : 0, id: typeof b.id === 'string' ? b.id : null, name: typeof b.name === 'string' ? b.name : null, saved: !!b.saved, text: typeof b.text === 'string' ? b.text : null, seed: b.seed | 0,
        ...(Array.isArray(b.pieces) && b.pieces.length > 1 && Array.isArray(b.links) && b.pieces[b.active] ? { pieces: b.pieces.map(loose), links: b.links, active: b.active, names: Array.isArray(b.names) ? b.names.map(String) : null, motions: Array.isArray(b.motions) ? b.motions.map(String) : [], bends: String(b.bends ?? '') } : {}) });
    } catch { /* nothing there */ }
  }
  // The cube. A tap puts it on the model, and nothing else happens. Drawing it along works like an eraser: a layer
  // goes from whatever it reaches into, whichever piece that is, once in each stroke. Waiting in one place goes on.
  const shaving = (() => {
    const WAIT = 130, HOLD = 650, STILL = 5; // Milliseconds before it starts and before it goes on, and how far a finger can stray
    let cube = null, stroke = null, timer = 0;
    const depth = () => Math.min(DEPTHS[maker.depth], SIZES[maker.size]);
    const tint = () => { const c = maker.tool === 1 ? 0xc9527f : engine._vox_color(maker.material); return [c >> 16, c >> 8 & 255, c & 255].map(v => v / 255); };
    const spotOf = c => view.project(c.at.map(v => v * (1 << bench.fine)));
    function ready() { // Lends all the pieces, in voxels as small as are needed
      const least = Math.min(1, SIZES[maker.size], depth());
      if (bench.fine < -Math.log2(least)) { finer(-Math.log2(least)); refresh(); }
      workshop.lend();
      engine._vox_shave_begin();
    }
    function aim(x, y) {
      const k = 1 << bench.fine, size = SIZES[maker.size], at = engine._vox_shave_aim(...view.ray(x, y), maker.tool, size * k, depth() * k, Math.min(1, size, depth()) * k) >> 2;
      const [hit, ...all] = Array.from(engine.HEAPF32.subarray(at, at + 7));
      if (hit) cube = { from: all.slice(0, 3).map(v => v / k), at: all.slice(3).map(v => v / k), size, color: tint(), room: bench.levels - bench.fine };
      return !!hit;
    }
    const shown = room => { if (cube && (cube.room !== room || !building())) cube = null; return workshop?.busy ? null : cube; };
    function draw() { view.cube = shown(bench.levels - bench.fine); view.draw(); }
    function work() {
      const n = engine._vox_shave(maker.tool, depth() * (1 << bench.fine), maker.material, maker.mirror, bench.pieces ? bench.active : 0);
      if (n) { stroke.did += n; stroke.stale = true; }
      return n;
    }
    function show() {
      if (stroke?.stale) { stroke.stale = false; engine._vox_shave_show(); const at = engine._vox_words_of(1) >> 2; look(engine.HEAPU32.slice(at, at + engine._vox_word_count()), bench.levels); }
      else draw();
    }
    function hold() { // It stayed where it is, so on to the next layer
      timer = setTimeout(() => {
        if (!stroke) return;
        if (stroke.begun) engine._vox_shave_again(); // The first time there is still a layer to do
        const [x, y] = stroke.to;
        stroke.begun = true;
        aim(x, y);
        if (work()) { buzz('soft'); show(); }
        if (maker.tool !== 2) hold();
      }, stroke.begun ? HOLD : WAIT);
    }
    function grab(x, y) { // Whether a finger is on the cube, and it can be seen
      if (!cube || workshop.busy || !shown(bench.levels - bench.fine)) return false;
      const k = 1 << bench.fine, ends = Array.from({ length: 8 }, (_, i) => view.project(cube.from.map((v, a) => (v + (i >> a & 1) * cube.size) * k)));
      for (const [a, v] of [x, y].entries()) {
        const all = ends.map(e => e[a]), low = Math.min(...all), high = Math.max(...all), more = Math.max(6, 24 - (high - low) / 2);
        if (v < low - more || v > high + more) return false;
      }
      const before = snapshot(), was = cube, [px, py] = spotOf(cube);
      ready();
      if (!aim(px, py) || Math.hypot(...cube.at.map((v, a) => v - was.at[a])) > cube.size * 1.5 + 2) { cube = was; return false; } // It is behind something
      stroke = { before, off: [px - x, py - y], to: [px, py], begun: false, did: 0, stale: false };
      hold();
      draw();
      return true;
    }
    function drag(x, y) {
      if (!stroke) return;
      const to = [x + stroke.off[0], y + stroke.off[1]], from = stroke.to, far = Math.hypot(to[0] - from[0], to[1] - from[1]);
      if (far < STILL) return;
      const k = 1 << bench.fine, [a, b] = [cube.at, [cube.at[0], cube.at[1] + cube.size, cube.at[2]]].map(p => view.project(p.map(v => v * k)));
      const steps = Math.min(16, Math.max(1, Math.ceil(far / Math.max(4, Math.hypot(a[0] - b[0], a[1] - b[1]) / 3))));
      for (let i = 1; i <= steps; ++i) if (aim(from[0] + (to[0] - from[0]) * i / steps, from[1] + (to[1] - from[1]) * i / steps) && stroke.begun) work();
      stroke.to = to;
      clearTimeout(timer);
      hold();
      show();
    }
    function drop(really) {
      if (!stroke) return;
      clearTimeout(timer);
      if (!stroke.begun && really) { aim(...stroke.to); work(); } // Only a tap
      const { before, did, to } = stroke;
      if (did) {
        const words = (bench.pieces ?? [bench.words]).map((_, i) => { const at = engine._vox_shave_words(i) >> 2; return engine.HEAPU32.slice(at, at + engine._vox_word_count()); });
        stroke = null;
        if (bench.pieces) { bench.pieces = words; bench.words = words[bench.active]; without(i => bench.pieces[i][0] === 0); }
        else bench.words = words[0];
        load(bench);
        aim(...to); // On the new surface
        edited(before);
        buzz('soft');
      } else {
        stroke = null;
        draw();
        if (really) (buzz('no'), tell)(maker.tool === 1 ? ['何もありません。', 'Nothing there.'] : maker.tool ? ['もうその色です。', 'It already has that colour.'] : ['ここには置けません。', "It doesn't fit there."]);
      }
      labels();
    }
    return {
      shown, grab, drag, drop,
      get idle() { return !stroke?.did; },
      leave() { clearTimeout(timer); stroke = null; }, // Two fingers were meant
      away() { cube = null; },
      hide(yes) { view.cube = yes ? null : cube; view.draw(); },
      again() { if (!cube) return; const [x, y] = spotOf(cube); ready(); aim(x, y); draw(); }, // After a change of tool, size or depth
      put(x, y) {
        if (workshop.busy) return;
        ready();
        if (!aim(x, y)) { if (cube) { cube = null; draw(); } return tell(maker.tool ? ['何もありません。', 'Nothing there.'] : ['ここには置けません。', "It doesn't fit there."]); }
        buzz('soft');
        draw();
        tell(maker.tool === 1 ? ['立方体を引くと削れます。ほかを引くと回ります。', 'Drag the cube to shave. Elsewhere turns it.'] : maker.tool ? ['立方体を引くと塗れます。ほかを引くと回ります。', 'Drag the cube to paint. Elsewhere turns it.'] : ['立方体を引くと足せます。ほかを引くと回ります。', 'Drag the cube to add. Elsewhere turns it.']);
      }
    };
  })();
  function fingerOn(x, y) { // On a program that wants to know
    const n = running.about.size, [a, b, c, ...way] = view.ray(x, y), k = n / (1 << engine._vox_levels());
    if (happens(engine._vox_tap(0, a * k, b * k, c * k, ...way, 1e5))) buzz('soft');
    keep();
  }
  function morph(name) { // Once for each press, so it can be taken as far as wanted
    maker.morph = name;
    const [how, words_] = MORPHS[name], before = snapshot(), n = engine._vox_morph(how, maker.seed++);
    if (n < 0) return (buzz('no'), tell)(['細かすぎてできません。', 'It is too large for that with voxels so small.']);
    if (!n) return (buzz('no'), tell)(['これ以上変わりません。', 'Nothing more changes.']);
    edited(before);
    tell([`${words_[0]}：${n} 個。「描く」でもう一度。`, `${words_[2]}: ${n} voxels. Draw does it again.`]);
  }
  function frameIt() { // Steps back far enough to see all of what is being built
    const wide = engine._vox_reach(0) / 1000, tall = engine._vox_reach(1) / 1000;
    view.home({ zoom: Math.min(1.1, 1.1 / Math.max(wide * 1.41, wide * 0.75 + tall * 0.85, 0.1)) });
    view.height = Math.max(0.2, tall * 0.46);
    view.draw();
  }
  function begin(name) {
    const [block, levels] = STARTS[name], before = snapshot();
    if (!certain()) { $('menuname').textContent = pick(message); return; } // The menu hides the usual line
    if (name === 'person') { openMenu(false); workshop.person(); bench.saved = true; labels(); return tell(['骨のある人です。「道具」の「動き」で動きます。', 'Someone with bones. Motions, under tools, makes them move.']); }
    engine._vox_start(levels, block, maker.material);
    Object.assign(bench, { id: null, name: null, levels, pieces: null, links: [], names: null, motions: [], bends: '', fine: 0, active: 0, text: null });
    openMenu(false);
    edited(before);
    frameIt();
    bench.saved = true;
    tell(name === 'cell' ? ['一つの細胞から始めます。', 'It starts from one cell.'] : ['好きなだけ削ってください。', 'Shave away as much as you like.']);
    if (name !== 'cell') maker.tool = 1;
    labels();
  }
  function certain() { // Asks once before unsaved work is lost
    if (bench.saved || bench.sure) return true;
    bench.sure = true;
    tell(['保存していません。もう一度押すと消えます。', 'Not saved. Press again to lose it.']);
    return false;
  }
  function mirror() { maker.mirror ^= 1; tell(maker.mirror ? ['左右同じにします。', 'Both sides alike.'] : ['片方だけにします。', 'One side only.']); labels(); }
  function choose(i) { maker.material = (i - 2 + NAMES.length) % (NAMES.length - 1) + 1; tell([NAMES[maker.material][0], NAMES[maker.material][1]]); labels(); }

  // --- what was made and saved. A character is a model with bones whose motions have nerves, so that it moves by itself.
  const MADE = ['characters', 'models', 'chosen', 'animate', 'bodies'], WRITTEN = ['main', 'worlds', 'programs', 'worldwords', 'develop', 'grounds', 'landgrounds'];
  const isCharacter = t => !!t.names && (t.motions ?? []).some(m => /^(learned|skill) /m.test(m));
  const shelf = makeShelf(() => { if (menuOpen() && [...MADE, 'library', 'main'].includes(menuPage)) drawMenu(); }, (...a) => workshop.grow(...a));
  let saving = false;
  async function save() {
    if (saving) return;
    saving = true;
    const p = program();
    const count = shelf.items.filter(t => /^作品 \d+$/.test(t.name)).reduce((m, t) => Math.max(m, +t.name.slice(3)), 0) + 1;
    const making = building();
    const id = making && bench.id ? bench.id : Date.now().toString(36) + Math.floor(Math.random() * 1e6).toString(36);
    const name = making ? bench.name ?? `作品 ${count}` : state.program === 'graph' ? `y = ${inLine(state.f)}`.slice(0, 40) : `${p.short[0]} ${p.numbers(state).join(' ')}`.trim();
    if (making) { shaving.hide(true); await frames(2); } // Not in its picture
    const small = Object.assign(document.createElement('canvas'), { width: 88, height: 88 }), from = $('gl'), side = Math.min(from.width, from.height) * (making && bench.names ? 0.62 : 1); // Somebody with bones fills less of it
    small.getContext('2d').drawImage(from, (from.width - side) / 2, (from.height - side) / 2, side, side, 0, 0, 88, 88);
    if (making) shaving.hide(false);
    try {
      const picture = small.toDataURL('image/jpeg', 0.75), several = making && bench.pieces;
      if (!making) await frames(1);
      const words = several ? together() : readOut(), levels = engine._vox_levels();
      const found = several ? '' : making && bench.text ? bench.text : workshop.describe(0, name.replace(/[\n#]/g, ' ')); // Words for it, if there are any
      const { kept, short, bytes, voxels } = await shelf.save({ id, name, levels, fine: making ? bench.fine : 0, words, picture, found, seed: making && bench.text ? bench.seed : 1, ...(several ? { pieces: bench.pieces, links: bench.links, names: bench.names, motions: bench.motions.map(library.short), bends: bench.bends } : {}) });
      const who = several && isCharacter({ names: bench.names, motions: bench.motions });
      if (making) { Object.assign(bench, { id, name, saved: true }); keepBench(); labels(); }
      if (kept && short) tell([`図書館の「模型」に置きました。${bytes} 文字の言葉です。`, `In the library, under models, as ${bytes.toLocaleString('en')} characters of words.`]);
      else tell(kept ? [`「${name}」を図書館の「${who ? '登場人物' : '模型'}」に置きました。`, `“${name}” is in the library, under ${who ? 'characters' : 'models'}.`] : [`「${name}」をこの端末に保存しました。`, `“${name}” is saved on this device.`]);
    } catch (error) {
      console.error(error);
      tell(['大きすぎて保存できません。', 'Too big to save.']);
    }
    saving = false;
  }
  async function open(id) {
    await library.ready;
    if (!certain()) { const said = message; openMenu(false); tell(said); return; }
    try {
      let next;
      if (id === 'graphilator') { engine._vox_graphilator(); next = { words: readOut(), levels: 7, id: null, name: null }; }
      else { const item = shelf.items.find(t => t.id === id); const pieces = item.pieces ? await shelf.pieces(item) : null; next = { words: pieces ? pieces[0] : await shelf.unpack(item), levels: item.levels, fine: item.fine ?? 0, id, name: item.name, pieces, links: pieces ? item.links : [], names: item.names ?? null, motions: (item.motions ?? []).map(library.long), bends: String(item.bends ?? ''), text: item.text ?? null, seed: item.seed ?? 1 }; }
      if (!load(next)) throw new Error('damaged');
      Object.assign(bench, { pieces: null, links: [], names: null, motions: [], bends: '', fine: 0, active: 0, text: null }, next, { saved: true, sure: false });
      run('make');
      if (id === 'graphilator') { view.home({ turn: 1.15, tilt: 0.3, zoom: 0.95 }); view.height = 0.47; view.draw(); }
      keepBench();
      tell(id === 'graphilator' ? ['グラフィレーター、全部ボクセル。', 'The Graphilator, all voxels.'] : [next.name, next.name]);
    } catch (error) { console.error(error); openMenu(false); tell(['開けません。', "It can't be opened."]); }
  }
  // --- the tools (see workshop.js)
  let chosenFor = null, chooseTitle = ['', '']; // What a model from the shelf is wanted for
  const library = makeLibrary({
    get panel() { return workshop.panel; }, tell: (...a) => tell(...a), get english() { return state.english; }, said: t => two(t)[+state.english],
    convert: (files, look) => workshop.convert(files, look), model: () => (bench.motions ?? []).map(t => library.long(t)), original: () => Object.keys(MOTIONS).map(textOf), written: () => written_.filter(w => isMotion(w.text) && !Object.hasOwn(MOTIONS, w.id)).map(w => w.text),
    pick(then) { const input = $('motionfiles'); input.value = ''; input.onchange = () => { const files = [...input.files]; if (files.length) then(files); }; input.click(); }
  });
  const workshop = makeWorkshop({
    bench, maker, snapshot, edited, refresh, look, body, activate, colorOf: i => colorOf(i), copy: (...a) => copy(...a), tell: m => tell(m),
    get engine() { return engine; }, get english() { return state.english; },
    materials: NAMES, get names() { return MATERIAL_WORDS; },
    put(words, levels) { load({ words, levels }); bench.words = words; bench.levels = levels; }, // Then edited() shows it
    roomier(levels) { // A bigger box, with all that is in it
      if (levels === bench.levels) return;
      const by = ((1 << levels) - (1 << bench.levels)) / 2, bigger = w => { load({ words: w, levels: bench.levels }); engine._vox_in_box(0, levels); const at = engine._vox_words_of(1) >> 2; return engine.HEAPU32.slice(at, at + engine._vox_word_count()); };
      if (bench.pieces) bench.pieces = bench.pieces.map(bigger);
      bench.words = bench.pieces ? bench.pieces[bench.active] : bigger(bench.words);
      bench.links = bench.links.map(l => ({ ...l, at: [l.at[0] + by, l.at[1], l.at[2] + by] }));
      bench.levels = levels;
      load(bench);
    },
    replace({ words, levels, text, seed, name, pieces = null, links = [], names = null, fine = 0 }) { // Something new altogether
      const before = snapshot();
      Object.assign(bench, { id: null, person: false, name: name ?? null, pieces, links, names, motions: [], bends: '', fine, active: 0, text, seed });
      load({ words, levels });
      edited(before, true);
      frameIt();
      labels();
    },
    frame(words, levels) { const mine = readOut(), l = engine._vox_levels(), { turn, tilt } = view; load({ words, levels }); frameIt(); load({ words: mine, levels: l }); Object.assign(view, { turn, tilt }); view.draw(); },
    choose(title, then) { chosenFor = then; chooseTitle = title; pages.chosen.name = title; openMenu(true, 'chosen'); },
    writeRecipe(text) { writeRecipe(text); },
    load, goTo, finer, get view() { return view; }, get big() { return big; }, said: t => two(t)[+state.english],
    library, save, throwAway, buzz: () => buzz('key'), setGait, gaitIsOwn: look => gaits[look] !== undefined,
    motions: () => [...written_.filter(w => isMotion(w.text) && !Object.hasOwn(MOTIONS, w.id)).map(w => w.text), ...Object.keys(MOTIONS).map(textOf)],
    letGo() { big = false; watching = null; placed = false; enter('build', ROOM); },
    // Worlds that someone can practise in, those made for it first
    grounds: () => [...Object.keys(TRAINING), ...Object.keys(RECIPES), ...written_.filter(w => isWorld(w.text) && !Object.hasOwn(BUILT, w.id)).map(w => w.id)].filter(id => isWorld(textOf(id))).map(id => ({ id, name: two(titled(textOf(id))), text: textOf(id), made: Object.hasOwn(TRAINING, id) })),
    stock: text => developer.stock(text),
    left: () => left(),
    watch(text, where = null) { big = false; watching = text; const id = where ?? /^in (\S+)/m.exec(text)?.[1], there = id && textOf(id); placed = !!there && isWorld(there); enter('build', placed ? there : stage(text)); }
  });
  const developer = makeDeveloper({
    panel: workshop.panel, tell: (...a) => { quiet = performance.now() + 3500; tell(...a); }, shelf, materialRow: workshop.materialRow, grown: (text, seed) => workshop.grown(text, seed), partName: k => [places[k][0], places[k][2]], materials: MATERIAL_WORDS,
    buzz: k => buzz(k), labels: () => labels(), get engine() { return engine; }, get english() { return state.english; }, get world() { return world; },
    keep(id, text) { const mine = written_.find(r => r.id === id); if (mine) Object.assign(mine, { text, name: titled(text) }); else written_.push({ id, name: titled(text), text }); if (!Object.hasOwn(BUILT, id) && !state.pins.includes(id)) { state.pins.push(id); keep(); } if (!keepNotes()) tell(['保存できませんでした。', 'It couldn\'t be kept.']); },
    async read(id) { await leave(); openRecipe(id); }
  });
  async function develop(name) { // Into a world, to build it
    const id = name === 'newland' ? `r${Date.now().toString(36)}` : name, text = name === 'newland' ? developer.NEW : textOf(name);
    trying = null;
    await enter(id, text, true);
  }
  // Whoever came to Create from Animate goes back there, and Create is left as it was
  let animating = null;
  function left() {
    const to = animating;
    animating = null;
    if (!to || !building() || !big) return false;
    (async () => {
      if (bench.id && !bench.saved) await save(); // What it learned stays with it
      await grown(false);
      if (to.program !== 'make' && state.program === 'make') run(to.program);
      openMenu(true, to.page);
    })();
    return true;
  }
  let placed = false; // Whether that is a world of its own, and not only some ground
  let watching = null; // The motion a model follows in a world
  const ROOM = 'name Try it\nworld 128\nbox 0:128 0:4 0:128 pick((x/8+z/8)%2, paper, plate)\nwalk 22 64\n';
  function stage(text) { // The ground and the gravity it practised with. Larger for those who walk by themselves, and can't turn on the spot.
    const n = /^(learned|free)\b/m.test(text) && /^(go|side) [^0]/m.test(text) ? 256 : 128, { grounds, much, gravity } = workshop.practiceOf(text), ground = grounds.find(g => g !== 'flat') ?? 'flat', wave = '(sin(x*7+40, 100)+sin(z*9+80, 100)+200)';
    const top = { hills: `${wave}*${much * 17}/100000`, steps: `${wave}*7/400*${much * 11}/1000`, rubble: `(any(4, x/3, z/3)*${much * 5}+500)/1000`, slope: `x*${much * 28}/10000` }[ground];
    return `name Try it\nworld ${n}\ngravity ${gravity}\nbox 0:${n} 0:4 0:${n} pick((x/8+z/8)%2, paper, plate)\n${top ? `box 0:${n} 4:${ground === 'slope' ? 5 + Math.ceil(n * much * 28 / 10000) : 13} 0:${n} pick((x/8+z/8)%2, paper, plate) if y-4<${top}\n` : ''}walk ${n > 128 ? '40 128' : '22 64'}\n`;
  }
  async function pickModel(id) { // From the shelf, for a tool
    const then = chosenFor, item = shelf.items.find(t => t.id === id);
    chosenFor = null;
    openMenu(false);
    if (!item || !then) return;
    try { then({ words: await shelf.unpack(item), levels: item.levels, fine: item.fine ?? 0, name: item.name }); } catch (error) { console.error(error); tell(['開けません。', "It can't be opened."]); }
  }
  async function useTool(name) {
    openMenu(false);
    animating = null;
    if (name === 'import') return $('file').click(); // It has to be asked for at once, or the browser won't
    if (!big) { await grown(true); if (!big) return; }
    ({ parts: () => openMenu(true, 'parts'), cut: () => workshop.cut(), join: () => workshop.join(), pieces: () => workshop.pieces(), own: () => workshop.automaton(), bones: () => bench.names ? workshop.joints() : workshop.bones(), moves: () => workshop.moves(), inwords: () => workshop.showWords(), morphs: () => openMenu(true, 'morphs') })[name]();
  }
  async function animate(name) { // A body first, then what it does
    openMenu(false);
    trying = null;
    const from = { program: state.program, page: menuPage }, had = name === 'person' && bench.person && !bench.id ? bench.motions : [];
    if (shelf.items.some(t => t.id === name)) { await open(name); if (bench.id !== name) return; } else run('make');
    if (!big) await grown(true);
    if (!big) return;
    if (name === 'person') { workshop.person(); Object.assign(bench, { person: true, motions: had, saved: !had.length }); keepBench(); }
    animating = from;
    workshop.moves();
  }
  async function folder(name) { // All the motions, or all the nerves. They are seen on whoever is there already, or else on one of the people
    openMenu(false);
    trying = null;
    const from = { program: state.program, page: menuPage };
    if (state.program !== 'make') run('make');
    if (!big) await grown(true);
    if (!big) return;
    if (!bench.names) { workshop.person(); Object.assign(bench, { person: true, motions: [], saved: true }); keepBench(); }
    animating = from;
    if (name === 'school') { tell(['どこから始めるかは自由です。', 'Begin wherever you like.']); return workshop.school(); }
    tell(name === 'nerves' ? ['神経を選んで、この体で試せます。', 'Choose some, and see them in this body.'] : ['動きを選ぶと、この体がやって見せます。', 'Choose one, and this body shows it.']);
    if (name === 'nerves') workshop.nerves(); else workshop.motions();
  }
  $('file').addEventListener('change', async () => {
    const files = [...$('file').files];
    $('file').value = '';
    if (!files.length) return;
    if (!big) await grown(true);
    workshop.bring(files);
  });
  let doomed = false;
  function throwAway() {
    if (!bench.id) return tell(['図書館にありません。', "This isn't in the library."]);
    if (!doomed) { doomed = true; setTimeout(() => { doomed = false; }, 6000); return tell([`もう一度押すと「${bench.name}」を捨てます。`, `Press again to throw away “${bench.name}”.`]); }
    doomed = false;
    shelf.remove(bench.id).catch(() => {});
    bench.id = bench.name = null;
    bench.saved = false;
    labels();
    tell(['図書館から捨てました。', 'Gone from the library.']);
  }

  let state = { program: 'cake', english: false, own: {}, pins: ['crystal', 'rule', 'life', 'sand', ...Object.keys(RECIPES)], light: 0, fog: 0, motion: 0, detail: 0, buzz: 1, move: 0, intro: 0, style: 1, each: 0, f: EXAMPLES[0], by: 0, reach: 1, filled: 0 }; // intro: asked for, even where the phone wants less motion
  let world = null, walking = false, big = false; // Whether a game, or the creator, has the whole window
  const building = () => state.program === 'make' && !walking && !!view; // Not until there is something to build with
  let caret = 0, chosen = null, lastRewrite = null; // Where typing goes, which part is chosen, and the last ∂ or ∫
  let typed = '', setting = false, took = 0, past = [], engine = null, view = null, message = ['準備中です。', 'Getting ready.'];
  const numeric = ['light', 'fog', 'motion', 'detail', 'buzz', 'move', 'intro', 'style', 'each', 'by', 'reach', 'filled'];

  // --- remembering between visits, and across an update of the page
  function restore(saved) {
    if (!saved || typeof saved.program !== 'string') return;
    if (saved.top !== undefined && !saved.own) saved.own = { cake: { top: saved.top, middle: saved.middle, bottom: saved.bottom, layer: saved.layer, eaten: saved.eaten, seed_: saved.seed }, crystal: { code: saved.code }, rule: { code: saved.rule } }; // From before they were texts
    if (saved.own && typeof saved.own === 'object') for (const [id, own] of Object.entries(saved.own)) if (textOf(id) && own) state.own[id] = Object.fromEntries(Object.entries(own).filter(([k, v]) => /^[a-z_]\w*$/.test(k) && Number.isInteger(v)));
    if (Array.isArray(saved.pins)) state.pins = saved.pins.filter(p => typeof p === 'string');
    else state.pins.push(...written_.map(w => w.id));
    const limits = { light: 4, fog: 3, motion: 2, detail: 1, buzz: 1, move: 2, intro: 1, style: STYLES.length - 1, each: 1, by: 1, reach: 4, filled: 2 };
    for (const k of numeric) if (Number.isInteger(saved[k]) && saved[k] >= 0 && saved[k] <= (limits[k] ?? 255)) state[k] = saved[k];
    if (saved.style === undefined && saved.retro === 0) state.style = 0; // From when there were two
    if (saved.intro === undefined) state.intro = 1; // From before there was a choice, when it was asked for
    if (typeof saved.f === 'string' && /^[\dxzSlog()[\]|+*^-]{1,2000}$/.test(saved.f)) state.f = saved.f;
    if (['graph', 'make'].includes(saved.program) || textOf(saved.program) && !isWorld(textOf(saved.program)) && !isMotion(textOf(saved.program))) state.program = saved.program;
    state.english = !!saved.english;
  }
  function keep() { try { localStorage.setItem('graphilator', JSON.stringify(state)); } catch { /* private mode */ } }
  function remember() { past.push(JSON.stringify(state)); if (past.length > 50) past.shift(); }

  // --- the screen
  const pick = label => label[state.english ? 1 : 0];
  const program = () => programs[state.program] ?? textual(state.program);
  const cakeNow = () => { const c = state.own.cake ?? {}; return [c.top ?? 30, c.middle ?? 90, c.bottom ?? 170, c.seed_ ?? 0]; };
  // What is being worked on in a formula is shown by its operator. A message takes its place until
  // the next key.
  let spoken = false;
  const algebraic = () => !!typed && (state.program === 'graph' || !/^\d+$/.test(typed));
  const formulaic = () => !walking && !setting && !big && (algebraic() || (state.program === 'graph' && !!engine));
  const SIGNS = { '+': 'adding', '(−)': 'negative', '×': 'multiplying', '÷': 'dividing', 'xⁿ': 'power', 'ⁿ√': 'root', '∂': 'derivative', '∫': 'integral' };
  function say() {
    const sign = formulaic() && !spoken;
    $('say').textContent = !sign ? pick(message) : lastRewrite && !typed && !chosen ? ' ∂∫'[lastRewrite.how] : Editor.sign(typed || chosen ? formulaNow() : { text: state.f, at: 0, sel: [0, state.f.length] });
    $('say').classList.toggle('sign', sign);
    if (sign) $('say').setAttribute('aria-label', SIGNS[$('say').textContent]); else $('say').removeAttribute('aria-label');
  }
  function tell(m) { message = m; spoken = true; say(); }

  function labels() {
    const small = w => state.english ? w[2] : w[1];
    for (const b of document.querySelectorAll('[data-k]')) {
      const w = words[b.dataset.k];
      if (!w) continue;
      b.setAttribute('aria-label', `${w[0]}, ${w[2]}`);
      if (b.dataset.k === 'pow') b.innerHTML = '<span>x<sup>n</sup></span>';
      else if (!b.closest('#pad') && !w[1]) b.textContent = w[0];
      else if (!b.closest('#pad')) { b.textContent = w[0]; b.append(Object.assign(document.createElement('small'), { textContent: small(w) })); }
    }
    const p = program();
    $('mode').textContent = state.english ? p.name[2] : p.name[0];
    $('rules').textContent = walking && world.place ? developer.on ? developer.clock() : '' : (walking ? cakeNow().slice(0, 3) : p.numbers(state)).join(' ');
    if (building()) $('rules').append(...(maker.mirror ? [Object.assign(document.createElement('span'), { textContent: state.english ? 'mirror' : '左右' })] : []), Object.assign(document.createElement('span'), { textContent: `${maker.material} `, className: 'chip' }), Object.assign(document.createElement('i'), { style: `background:${colorOf(maker.material)}` }));
    const on = setting ? -1 : walking && developer.on ? developer.lit() : walking ? (ownKeys?.() ?? []).flatMap((k, i) => k?.[2] ? [i] : []) : p.on(state);
    const soft = walking && game === 'legs' && world.legs.length ? legKeys() : walking && world.place ? placeKeys() : walking ? [...Object.keys(outside).map(k => outside[k][state[k]]), ['終わる', 'おわる', 'done']] : setting ? [state.buzz ? ['振動', 'しんどう', 'buzz on'] : ['静か', 'しずか', 'buzz off'], still.matches ? ['静止', 'せいし', 'still'] : ['動く', 'うごく', 'motion'], STYLES[state.style][1], state.each ? ['各自', 'かくじ', 'own styles'] : ['同じ', 'おなじ', 'one style']] : p.soft;
    $('soft').replaceChildren(...soft.map((w, i) => Object.assign(document.createElement('button'), { textContent: state.english ? w[2] : w[0], className: i === on || on.includes?.(i) ? 'on' : '', tabIndex: walking || big ? 0 : -1, disabled: !w[0], onclick: e => press(`f${i}`, w[3] === 1 && e.detail ? e.offsetX < e.currentTarget.clientWidth / 2 ? -1 : 1 : 0) })));
    $('soft').toggleAttribute('inert', !walking && !big);
    $('expand').hidden = !building() || big;
    drawTools();
    if (setting) $('mode').textContent = state.english ? 'Settings' : '設定';
    if (walking && !places[game]) $('mode').textContent = two(world.place?.name ?? '')[+state.english]; else if (walking) $('mode').textContent = places[game][state.english ? 2 : 0].replace(/^./, c => c.toUpperCase());
    soft.forEach((w, i) => $(`f${i}`).setAttribute('aria-label', `F${i + 1}: ${w[0]}, ${w[2]}`));
    if (menuOpen()) drawMenu();
    // An expression is written large across the top. A rule's number is small, in the corner.
    $('typed').textContent = typed && !algebraic() ? typed + '_' : '';
    const formula = $('formula');
    formula.hidden = !formulaic();
    if (formulaic()) {
      formula.replaceChildren('y = ', written(algebraic() ? typed : state.f, chosen, algebraic() && !chosen ? caret : -1));
      formula.classList.toggle('typing', algebraic());
      const at = formula.querySelector('.caret, .chosen'); // Kept in sight
      if (at) { const a = at.getBoundingClientRect(), b = formula.getBoundingClientRect(), k = b.height / formula.offsetHeight || 1; if (a.bottom > b.bottom || a.top < b.top) formula.scrollTop += (a.bottom - b.bottom) / k + 12; }
    }
    say();
    dress();
  }

  // The buttons of a full window. They belong to what is being done, not to the calculator.
  const extras = {
    ball: ['鉄球', 'てっきゅう', 'ball'], tags: ['気持ち', 'きもち', 'minds'], turn: ['横', 'よこ', 'turn'], done: ['終わる', 'おわる', 'done'], undo: ['戻る', 'もどる', 'undo'], save: ['保存', 'ほぞん', 'save'],
    draw: ['計測', 'けいそく', 'measure'], pixel: ['描き方', 'かきかた', 'style'], 'par': ['左右', 'さゆう', 'mirror'], '−': ['−', '', '−'], '+': ['+', '', '+'], del: ['捨てる', 'すてる', 'discard']
  };
  let throwing = false; // Whether a tap in a world throws an iron ball
  function drawTools() {
    const upright = innerHeight > innerWidth; // Turning the phone does the same as the button
    const names = walking ? [...(world?.place && !developer.on ? ['ball', ...(world.people.length ? ['tags'] : [])] : []), 'pixel', '−', '+', ...(upright ? ['turn'] : []), 'done'] : big ? ['undo', 'save', 'par', ...(bench.id ? ['del'] : []), ...(upright ? ['turn'] : []), 'done'] : [];
    $('tools').replaceChildren(...names.map(n => { const b = Object.assign(document.createElement('button'), { textContent: n === 'done' ? '' : n === 'pixel' ? (world.each ? ['各自', '', 'own styles'] : STYLES[world.style][1])[state.english ? 2 : 0] : extras[n][state.english ? 2 : 0], className: n === 'par' && maker.mirror || n === 'ball' && throwing || n === 'tags' && world.tags ? 'on' : '', onclick: () => press(n) }); if (n === 'done') b.innerHTML = '<svg viewBox="0 0 20 20" aria-hidden="true"><path d="M6 2h2v6H2V6h4zm6 0h2v4h4v2h-6zM2 12h6v6H6v-4H2zm10 0h6v2h-4v4h-2z"/></svg>'; b.setAttribute('aria-label', n === 'done' ? '全画面を終わる, leave full screen' : `${extras[n][0]}, ${extras[n][2]}`); return b; }));
    if (!big) return $('paints').replaceChildren();
    if ($('paints').children.length !== NAMES.length - 1) $('paints').replaceChildren(...NAMES.slice(1).map((n, i) => { const b = Object.assign(document.createElement('button'), { onclick: () => choose(i + 1) }); b.style.background = colorOf(i + 1); b.setAttribute('aria-label', `${n[0]}, ${n[1]}`); return b; }));
    [...$('paints').children].forEach((b, i) => b.classList.toggle('on', i + 1 === maker.material));
  }

  // Runs the rule in C++, then hands the tree to the GPU.
  // fresh: seen from where it is best seen from. follows: it is the same one, with other numbers.
  function show(rise, fresh, follows) {
    let p = program();
    try { p.build(state, follows); } catch (error) {
      if (!p.text || state.program === 'cake') throw error;
      const line = error.line;
      state.program = 'cake';
      show(false, true);
      return tell([`このプログラムは ${line} 行目が読めません。`, `That program can't be read: line ${line}. ${error.message}`]);
    }
    if (fresh) view.home(pose());
    useLook(p);
    picture(p);
    if (rise && !building()) grow(); else stop();
    keep();
    if (p.text) { came = performance.now(); happens(engine._vox_pass(0, 0, -1e5, -1e5)); }
    labels();
  }
  function picture(p) {
    const start = engine._vox_words() >> 2;
    view.height = p.height;
    view.setTree(state.program === 'make' && bench.pieces ? together() : engine.HEAPU32.slice(start, start + engine._vox_word_count()), engine._vox_levels(), palette(), state.program === 'graph' || p.text && running?.about?.look?.see === 'through' ? p.jelly : jelly({}), state.program === 'make' ? bench.fine : 0);
  }

  // --- what programs do. The engine works it out, and says what came of it.
  let came = 0, nested = 0;
  function happens(any, rise) {
    if (!any || nested > 3) return false;
    const h = JSON.parse(talk.get()), about = running.about, before = JSON.stringify(about.keys);
    Object.assign(about, { state: h.state, keys: h.keys });
    state.own[running.id] = h.state;
    if (h.buzz) buzz(h.buzz > 1 ? 'no' : 'key');
    if (h.again) { nested++; try { show(rise, false, true); } finally { nested--; } }
    else if (h.painted) { picture(program()); view.draw(); }
    if (h.wrong) about.timed = 0; // Time stands still, or it would go wrong again and again
    if (h.wrong) tell([`${h.line} 行目で止まりました。`, `Stopped at line ${h.line}: ${h.wrong}`]);
    else if (h.said) tell(two(h.said));
    if (h.open) openNamed(h.open);
    else if (!h.again && before !== JSON.stringify(h.keys)) labels();
    else $('rules').textContent = program().numbers(state).join(' ');
    return true;
  }
  function pressed(key, typedNow = -1) { // Whether this program has such a key
    const p = program();
    if (!p.text || !running?.about.keys.some(k => k[0] === key)) { if (/^f\d$/.test(key)) { buzz('no'); tell(['このキーは空いています。', 'Nothing is on this key.']); } return false; }
    const before = JSON.stringify(state), own = JSON.stringify(state.own);
    talk.put(key);
    happens(engine._vox_press(0, typedNow), key === 'draw');
    if (own !== JSON.stringify(state.own)) { past.push(before); if (past.length > 50) past.shift(); }
    keep();
    return true;
  }
  function openNamed(name) {
    const id = [...Object.keys(BUILT), ...written_.map(w => w.id)].find(id => id === name || titled(textOf(id)).toLowerCase().split(' / ').some(n => n.trim() === name));
    if (id && id !== state.program) setTimeout(() => run(id)); else if (!id) tell(['そのプログラムはありません。', `There is no program called ${name}.`]);
  }
  setInterval(() => { // Time goes by for whatever waits for it
    const now = performance.now(), gone = Math.min(500, now - came);
    came = now;
    if (!engine || !view || !program().text || running?.id !== state.program || !running.about.timed || walking || inFlight || moving || document.hidden || menuOpen() || !$('recipe').hidden) return;
    happens(engine._vox_pass(0, gone, -1e5, -1e5));
  }, 40);

  // --- settings
  function useLook(p) { view.shape = Math.max(0, SHAPES.indexOf(p.text ? running?.about?.look?.shape : 'cubes')); }
  function openSettings() { setting = true; typed = ''; openMenu(false); tell(['F1〜F4で変えます。F3は描き方です。', 'F1 to F4. F3 is the drawing style.']); labels(); }
  function change(i) {
    if (i === 0) { state.buzz ^= 1; keep(); buzz('key'); return tell(state.buzz ? ['ボタンが少し震えます。', 'Buttons give a small tick.'] : ['震えません。', 'Buttons stay still.']); }
    if (i === 2) { state.style = (state.style + 1) % STYLES.length; keep(); labels(); return tell(STYLES[state.style][2]); }
    if (i === 3) { state.each ^= 1; keep(); labels(); return tell(state.each ? ['人はそれぞれ自分の描き方です。', 'Everybody has a style of their own.'] : ['人も世界と同じ描き方です。', 'People look like their world.']); }
    if (i !== 1) return;
    state.move = still.matches ? 1 : 2;
    keep();
    document.documentElement.classList.toggle('lively', !still.matches);
    if (still.matches) return tell(['動きを減らします。', 'Things keep still.']);
    tell(['動きます。', 'Things move.']);
    arrive();
  }

  // --- the land
  // --- how the buttons feel
  // A short tick for a key, a softer one for a button on the screen, two for something that can't
  // be done. A few thousandths of a second each. It only works where the phone and app allow it.
  const FEEL = { key: 12, soft: 8, no: [10, 45, 10] };
  function buzz(kind) { if (state.buzz) rumble(kind); if (state.buzz) try { navigator.vibrate?.(FEEL[kind]); } catch { /* not allowed here */ } }
  // Buttons on the screen are often drawn again as soon as they are pressed, so the spring goes
  // to whichever one is there afterwards.
  function springBack(b) {
    const parent = b.parentElement, at = parent ? [...parent.children].indexOf(b) : -1;
    requestAnimationFrame(() => {
      const now = b.isConnected ? b : parent?.isConnected ? parent.children[at] : null;
      if (!now) return;
      now.classList.remove('sprung');
      void now.offsetWidth;
      now.classList.add('sprung');
    });
  }
  document.addEventListener('pointerdown', e => { const b = e.target.closest?.('button'); if (b && !b.disabled) buzz(b.closest('#keys') ? 'key' : 'soft'); });
  document.addEventListener('click', e => { const b = e.target.closest?.('#lcd button'); if (b) springBack(b); }, true);

  // --- the calculator as a thing
  // It is a 3D model (shell.js) dressed with the page's own layout, and its screen is really on it.
  let shell = null, turned = false, angle = 0, inFlight = false;
  const main = document.querySelector('main');
  // The calculator only stands one way up. If the phone is turned, it lies on its side, as a real
  // one would. What is through the screen can use the whole width.
  // The sky behind the calculator: clouds of large pixels, like those over the worlds. Always the same ones.
  let skyIs = null;
  function drawSky() {
    const S = 4, w = Math.ceil(innerWidth / S), h = Math.ceil(innerHeight / S);
    if (skyIs?.key === `${w},${h}`) return;
    const sky = $('sky'), g = sky.getContext('2d'), full = new Uint8Array(w * h);
    Object.assign(sky, { width: w, height: h });
    let seed = 7;
    const any = n => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff * n;
    const cloud = (cx, foot, long) => { // Puffs side by side on a flat foot, the largest in the middle
      for (let x = -long; x <= long; x += 3 + any(4)) {
        const r = 2.5 + (1 - (x / long) ** 2) * long * 0.32 + any(2.5), px = cx + x, py = foot - r * 0.55;
        for (let j = Math.floor(py - r); j <= foot; ++j) for (let i = Math.floor(px - r); i <= px + r; ++i) if (i >= 0 && j >= 0 && i < w && j < h && (i - px) ** 2 + (j - py) ** 2 < r * r) full[j * w + i] = 1;
      }
    };
    cloud(w * 0.1, 11, 15); cloud(w * 0.9, 15, 17); // Where they are seen beside the camera
    for (let y = 40; y < h + 14; y += 21) { cloud(any(w * 0.45) - w * 0.05, y + any(9), 11 + any(13)); cloud(w * 0.6 + any(w * 0.45), y + 10 + any(9), 11 + any(13)); }
    // The sun is behind the Graphilator, and shows when that turns. The lower half of it is behind a cloud.
    const sun = { x: Math.round(w * 0.79), y: Math.round(h * 0.27), r: Math.round(Math.min(w, h) * 0.13) };
    for (let y = Math.max(0, sun.y - sun.r * 3); y < sun.y + sun.r * 0.4; ++y) for (let x = 0; x < w; ++x) if (Math.abs(x - sun.x) < sun.r * 2.4) full[y * w + x] = 0;
    cloud(sun.x - 4, sun.y + Math.round(sun.r * 0.95), Math.round(sun.r * 1.7));
    const at = (x, y) => x >= 0 && y >= 0 && x < w && y < h && full[y * w + x], still = new Uint32Array(w * h), way = new Float32Array(w * h), far = new Float32Array(w * h);
    const ink = c => (0xff000000 | (c & 255) << 16 | c & 0xff00 | c >> 16) >>> 0;
    for (let y = 0; y < h; ++y) for (let x = 0; x < w; ++x) {
      const k = y * w + x, d = Math.hypot(x - sun.x, y - sun.y);
      way[k] = Math.atan2(y - sun.y, x - sun.x), far[k] = d;
      if (at(x, y)) {
        const low = !at(x, y + 1) || !at(x, y + 2) || (!at(x, y + 4) && (x + y) % 2);
        still[k] = ink(low ? 0xec9fbb : d < sun.r * 2.2 && (d < sun.r * 1.7 || (x + y) % 2) ? 0xfff6dd : 0xfff3f7);
      } else if (d < sun.r) still[k] = ink(d < sun.r * 0.78 ? 0xfffbe9 : 0xffedbe);
    }
    skyIs = { key: `${w},${h}`, g, w, h, still, way, far, sun, ink };
    drawRays();
  }
  // Faint rays from the sun out to the edges, in the few shades of an old game. They only move while something else does.
  const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
  let rayTime = 0, rayTimer = 0;
  function drawRays() {
    const { g, w, h, still, way, far, sun, ink } = skyIs, picture = g.createImageData(w, h), out = new Uint32Array(picture.data.buffer), t = rayTime;
    const plain = ink(0xf5c3d3), light = ink(0xf9d2dc), bright = ink(0xfde3e2);
    for (let k = 0; k < out.length; ++k) {
      if (still[k]) { out[k] = still[k]; continue; }
      const a = way[k], ray = 0.5 + 0.26 * Math.sin(a * 9 + t) + 0.17 * Math.sin(a * 14 - t * 1.4) + 0.12 * Math.sin(a * 5 + t * 0.6);
      const much = ray * ray * (1.25 + 1.9 * Math.exp(-far[k] / (sun.r * 2.6))), step = (BAYER[(Math.floor(k / w) & 3) * 4 + (k % w & 3)] + 0.5) / 16;
      out[k] = much > 1.05 + step * 0.7 ? bright : much > 0.42 + step * 0.5 ? light : plain;
    }
    g.putImageData(picture, 0, 0);
  }
  function shine() { // For as long as the Graphilator is on its way, or in someone's hand
    if (rayTimer || still.matches) return;
    let rest = 6;
    rayTimer = setInterval(() => {
      if (!skyIs || document.hidden || walking || big) rest = 0;
      else if (!tiltAt?.[3] && !document.body.classList.contains('arriving')) --rest;
      if (rest <= 0) { clearInterval(rayTimer); rayTimer = 0; return; }
      rayTime += 0.07;
      drawRays();
    }, 110);
  }
  function arrange() {
    drawSky();
    const W = innerWidth, H = innerHeight, full = walking || big, phone = W > H && H < 560;
    angle = !full && phone ? (screen.orientation?.angle === 270 ? 90 : -90) : full && turned && H > W ? 90 : 0;
    const [w, h] = angle ? [H, W] : [W, H];
    Object.assign($('stage').style, { width: `${w}px`, height: `${h}px`, transform: angle === 90 ? `translate(${W}px,0) rotate(90deg)` : angle ? `translate(0,${H}px) rotate(-90deg)` : '' });
    document.body.classList.toggle('wide', full && w > h);
    // How much the camera takes, from the app around the page, turned like the stage is
    const [top, right, bottom, left] = Array.isArray(window.clearOf) ? window.clearOf.map(v => Math.min(120, Math.max(0, +v || 0))) : [0, 0, 0, 0];
    const mine = angle === 90 ? [right, bottom, left, top] : angle ? [left, top, right, bottom] : [top, right, bottom, left];
    ['--t', '--r', '--b', '--l'].forEach((k, i) => $('stage').style.setProperty(k, `${mine[i]}px`));
    $('recipe').style.setProperty('--t', `${top}px`);
  }
  const unturn = (x, y) => angle === 90 ? [y, innerWidth - x] : angle ? [innerHeight - y, x] : [x, y];
  function boxOf(what) { // Where something is on the stage, whichever way that lies
    const r = what.getBoundingClientRect(), [ax, ay] = unturn(r.left, r.top), [bx, by] = unturn(r.right, r.bottom);
    return { x: Math.min(ax, bx), y: Math.min(ay, by), w: Math.abs(bx - ax), h: Math.abs(by - ay) };
  }
  // Puts the page's words where they are, in ink
  function lettering(g) {
    g.textBaseline = 'alphabetic';
    const light = b => b.matches('.d,.f,.go');
    for (const b of [...document.querySelectorAll('header *, footer *, #keys .k')]) {
      const walk = document.createTreeWalker(b, NodeFilter.SHOW_TEXT);
      while (walk.nextNode()) {
        const node = walk.currentNode;
        if (!node.textContent.trim()) continue;
        const range = document.createRange(); range.selectNodeContents(node);
        const r = boxOf(range), css = getComputedStyle(node.parentElement);
        g.font = `${css.fontWeight} ${css.fontSize} ${css.fontFamily}`;
        g.fillStyle = b.matches('.k') && light(b) ? '#ffffff' : '#4a1230';
        const m = g.measureText(node.textContent), high = m.fontBoundingBoxAscent + m.fontBoundingBoxDescent;
        g.fillText(node.textContent, r.x + (r.w - m.width) / 2, r.y + (r.h - high) / 2 + m.fontBoundingBoxAscent);
      }
    }
    g.fillStyle = '#ffffff';
    for (const [name, dx, dy] of [['up', 0, -1], ['down', 0, 1], ['left', -1, 0], ['right', 1, 0]]) {
      const r = boxOf(document.querySelector(`#${name} svg`)), x = r.x + r.w / 2, y = r.y + r.h / 2, k = r.w * 0.42;
      g.beginPath(); g.moveTo(x + dx * k, y + dy * k); g.lineTo(x - dx * k + dy * k * 1.1, y - dy * k + dx * k * 1.1); g.lineTo(x - dx * k - dy * k * 1.1, y - dy * k - dx * k * 1.1); g.fill();
    }
  }
  let dressed = '', plan = null;
  function dress(again) { // Builds the model from the layout, when that has changed
    if (!shell || walking || big || inFlight) return;
    const stage = $('stage'), key = [stage.clientWidth, stage.clientHeight, angle, state.english, devicePixelRatio, window.clearOf].join();
    if (key === dressed && !again) return;
    dressed = key;
    $('lcd').style.transform = '';
    const m = boxOf(main);
    const kinds = b => ['f', 'd', 'o', 'go'].find(c => b.classList.contains(c)) ?? 'plain';
    plan = {
      w: stage.clientWidth, h: stage.clientHeight, words: lettering, glass: boxOf($('glass')), lcd: boxOf($('lcd')), pad: boxOf($('pad')),
      body: { x: m.x + 4, y: m.y + 3, w: m.w - 8, h: m.h - 7 },
      keys: [...document.querySelectorAll('#keys .k')].map(b => ({ name: b.dataset.k, rect: boxOf(b), kind: kinds(b) }))
    };
    shell.build(plan);
    lay();
  }
  function lay() { // The live screen lies on the model's glass, however that is turned
    const { x, y } = plan.lcd, { tiltX, tiltY, near } = shell.view;
    $('lcd').style.transform = tiltX || tiltY || near !== 1 ? `translate(${-x}px,${-y}px) ${shell.lay(x, y)}` : '';
    $('lcd').style.visibility = shell.facing ? '' : 'hidden'; // Not from behind
  }

  // Switching on: it comes a little closer and turns to face you, in about a second.
  // Touching the screen skips it. Tapping its name plays it again.
  async function arrive() {
    const body = document.body.classList;
    if (!shell || !plan || inFlight || walking || big) return body.remove('arriving');
    shine();
    inFlight = true;
    const long = 1150;
    let last = 0, spent = 0, skip = false;
    const hurry = () => { skip = true; };
    addEventListener('pointerdown', hurry, true);
    await new Promise(done => {
      const step = now => {
        spent += last ? Math.min(34, now - last) : 0; // A slow frame makes it wait, not jump ahead
        last = now;
        const t = skip ? 1 : Math.min(1, spent / long), left = (1 - t) ** 2 * (1 + 0.6 * t); // Gentle all the way, and slowest at the end
        Object.assign(shell.view, { near: 1 / (1 + 0.55 * left), tiltY: -1.3 * left, tiltX: 0.16 * left });
        shell.drawNow();
        lay();
        $('stage').style.opacity = Math.min(1, t * 6);
        body.remove('arriving');
        if (t < 1) requestAnimationFrame(step); else done();
      };
      requestAnimationFrame(step);
    });
    removeEventListener('pointerdown', hurry, true);
    $('stage').style.opacity = '';
    Object.assign(shell.view, { near: 1, tiltX: 0, tiltY: 0 });
    inFlight = false;
    lay();
    shell.draw();
    labels();
  }

  // The first frames are slow, while the phone gets everything ready to draw. Lets that happen
  // out of sight, until a few in a row come quickly.
  async function warmUp() {
    if (!shell || !plan) return;
    const began = performance.now();
    let last = began, quick = 0;
    Object.assign(shell.view, { near: 0.65, tiltY: -1.3, tiltX: 0.16 });
    while (quick < 3 && performance.now() - began < 3000) {
      shell.drawNow();
      await frames(1);
      const now = performance.now();
      quick = now - last < 45 ? quick + 1 : 0;
      last = now;
    }
  }

  // Claude covers a page with a loading ring until it is ready, and the page can't see that it is
  // covered. The browser can, if it is asked to watch something on top of everything else.
  async function uncovered() {
    const pane = document.body.appendChild(Object.assign(document.createElement('div'), { style: 'position:fixed;inset:0;z-index:99;pointer-events:none' }));
    let watch;
    const seen = new Promise(done => {
      try {
        watch = new IntersectionObserver(all => { const e = all[all.length - 1]; if (e.isVisible) done(true); else if (e.isVisible === undefined) setTimeout(done, 700); }, { trackVisibility: true, delay: 100, threshold: [0, 1] });
        watch.observe(pane);
      } catch { setTimeout(done, 700); }
    });
    await Promise.race([seen, new Promise(r => setTimeout(r, 5000))]);
    watch?.disconnect();
    pane.remove();
    await new Promise(r => setTimeout(r, 120)); // Time to look up
  }

  // Flies in through the screen, or back out. The calculator is a frame around the hole. What is
  // through it lies deeper, so it grows less as the camera comes closer.
  async function fly(open) {
    const glass = $('glass'), body = document.body.classList;
    if (open) { dress(); body.add('playing'); body.toggle('making', big); }
    if (!shell || still.matches || !plan) { finish(); return; }
    inFlight = true;
    body.remove('inside');
    const { w, h, lcd } = plan, over = Math.max(w / lcd.w, h / lcd.h) * 1.12, small = Math.max(lcd.w / w, lcd.h / h);
    const from = [lcd.x + lcd.w / 2, lcd.y + lcd.h / 2], long = 900;
    if (tiltAt) { tiltAt = null; }
    shell.view.tiltX = shell.view.tiltY = 0;
    const began = performance.now();
    await new Promise(done => {
      const step = now => {
        const t = Math.min(1, Math.max(0, (now - began) / long)), e = t < 0.5 ? 4 * t ** 3 : 1 - (2 - 2 * t) ** 3 / 2, p = open ? e : 1 - e;
        const q = Math.min(1, p * 1.18), near = over ** p; // The hole is in the middle before it is wider than the window
        const to = [from[0] + (w / 2 - from[0]) * q, from[1] + (h / 2 - from[1]) * q], size = Math.min(1, Math.max(small ** (1 - p), near * lcd.w / w * 1.01));
        Object.assign(shell.view, { near, focus: from, to });
        shell.drawNow();
        glass.style.transform = `translate(${to[0] - w / 2 * size}px,${to[1] - h / 2 * size}px) scale(${size})`;
        if (t < 1) requestAnimationFrame(step); else done();
      };
      requestAnimationFrame(step);
    });
    inFlight = false;
    finish();
    function finish() {
      glass.style.transform = '';
      if (shell) Object.assign(shell.view, { near: 1, focus: null, to: null });
      body.toggle('inside', open);
      if (!open) body.remove('playing', 'making');
      arrange();
      labels();
      if (!open) { dress(true); again(); }
      view?.draw();
    }
  }
  // Android's browser inside apps goes on showing nothing for a canvas that was hidden, however
  // often it is drawn, until its size changes. drawNow() is less sharp than draw(), so together
  // they change it.
  function again() {
    for (const wait of [120, 900]) setTimeout(() => { if (!walking && !big && !inFlight) { shell?.drawNow(); shell?.draw(); view?.draw(); } }, wait);
  }
  addEventListener('visibilitychange', () => { if (!document.hidden) again(); });
  let tiltAt = null;
  main.addEventListener('pointerdown', e => { // Take hold of the body, not of a key, to turn it a little
    if (!shell || walking || big || inFlight || e.target.closest('#lcd, button')) return;
    // A finger that comes up from the edge of the screen is on its way home, and doesn't mean the Graphilator
    if (e.pointerType === 'touch' && e.clientY > innerHeight - Math.min(80, Math.max(window.gestureStrip ? window.gestureStrip + 6 : 0, 24))) return;
    main.setPointerCapture(e.pointerId);
    tiltAt = [e.pointerId, ...unturn(e.clientX, e.clientY)];
  });
  main.addEventListener('pointermove', e => {
    if (tiltAt?.[0] !== e.pointerId) return;
    const [x, y] = unturn(e.clientX, e.clientY);
    if (!tiltAt[3] && Math.hypot(x - tiltAt[1], y - tiltAt[2]) < 8) return;
    if (!tiltAt[3]) { tiltAt[3] = true; shine(); }
    shell.tilt((y - tiltAt[2]) * -0.0045, (x - tiltAt[1]) * 0.0105);
  });
  for (const x of ['pointerup', 'pointercancel']) main.addEventListener(x, e => {
    if (!tiltAt) return;
    const [ux, uy] = unturn(e.clientX, e.clientY), tapped = x === 'pointerup' && Math.hypot(ux - tiltAt[1], uy - tiltAt[2]) < 8;
    tiltAt = null;
    shell.release();
    if (tapped && uy < plan.glass.y) { buzz('soft'); state.intro = 1; keep(); arrive(); }
  });
  function switchOnShell() {
    try { shell = makeShell($('shell')); } catch (error) { console.error(error); }
    if (!shell) { $('shell').hidden = true; return; }
    document.body.classList.add('solid');
    shell.onTilt = lay;
    const again = () => dress(true);
    document.fonts?.addEventListener?.('loadingdone', () => { if (!inFlight && !document.body.classList.contains('arriving')) again(); });
    // Keys go down under the finger
    const down = e => { const b = e.target.closest('[data-k]'); if (b) shell.press(b.dataset.k, true); };
    $('keys').addEventListener('pointerdown', down);
    for (const x of ['pointerup', 'pointercancel']) addEventListener(x, () => { for (const b of document.querySelectorAll('#keys [data-k]')) shell.press(b.dataset.k, false); });
  }
  addEventListener('resize', () => { arrange(); labels(); });
  addEventListener('clearof', () => { arrange(); labels(); dispatchEvent(new Event('resize')); });

  const frames = n => new Promise(done => { const f = () => n-- > 0 ? requestAnimationFrame(f) : done(); f(); });
  // The creator works inside the calculator, with all its keys, or fills the window.
  async function grown(open) {
    if (inFlight || big === open || !building()) return;
    if (!open) animating = null;
    openMenu(false);
    big = open;
    turned = false;
    arrange();
    await fly(open);
  }
  // The second game is about one creature with weight. These are its keys.
  let game = 'world';
  const DOES = [['気まま', 'きまま', 'roam', 'roam'], ['立つ', 'たつ', 'stand', 'stand'], ['歩く', 'あるく', 'walk', 'walk']];
  const LOADS = [['丸ごと', 'まるごと', 'whole'], ['一口', 'ひとくち', 'bitten'], ['石', 'いし', 'stone']];
  const legKeys = () => { const l = world.legs[0]; return [DOES.find(d => d[3] === l.does), ['跳ぶ', 'とぶ', 'jump'], ['押す', 'おす', 'push'], LOADS[l.load], ['終わる', 'おわる', 'done']]; };
  function legKey(i) {
    const l = world.legs[0];
    if (i === 0) { l.does = DOES[(DOES.findIndex(d => d[3] === l.does) + 1) % 3][3]; l.goal = null; l.think = 0; }
    if (i === 1) world.leap(l);
    if (i === 2) { const a = world.walker.turn + (Math.random() < 0.5 ? 1.57 : -1.57); world.shove(l, Math.cos(a), Math.sin(a)); }
    if (i === 3) world.load(l, (l.load + 1) % 3);
  }
  // In a place grown from a recipe, the first person is the one who can be told and shoved. Where
  // there is no grill to put a patty on, the place can be grown again.
  const ownKeys = () => world.place?.about.keys.length ? ['f1', 'f2', 'f3'].map(f => world.place.about.keys.find(k => k[0] === f)) : null;
  const placeKeys = () => developer.on ? developer.keys() : ownKeys() ? [...ownKeys().map((k, i) => k ? three(k[1] || `F${i + 1}`) : ['', '', '']), lightNow(), ['終わる', 'おわる', 'done']] : world.place?.build?.motion ? [['次', 'つぎ', 'next'], world.place.build.motion.learned ? ['押す', 'おす', 'push'] : [`${world.place.build.motion.speed}×`, '', `${world.place.build.motion.speed}×`], ['離す', 'はなす', 'let go'], lightNow(), ['終わる', 'おわる', 'done']] : [...(world.place?.build ? [['', '', ''], ['押す', 'おす', 'push']] : world.people.length ? [DOES.find(d => d[3] === world.people[0].does), ['押す', 'おす', 'push']] : [['', '', ''], ['', '', '']]), world.place?.build ? ['もう一度', 'もういちど', 'again'] : world.place?.grill ? ['肉', 'にく', 'patty'] : ['育てる', 'そだてる', 'grow'], lightNow(), ['終わる', 'おわる', 'done']];
  function placeKey(i) {
    if (developer.on) { developer.press(i); return labels(); }
    const p = world.people[0];
    if (ownKeys() && i < 3) return world.pressed(`f${i + 1}`);
    const m = world.place.build?.motion;
    if (m && i < 3) {
      if (i === 0) { const all = known(), text = all[(all.indexOf(watching) + 1) % all.length], next = perform(text); if (next) { world.follow({ ...next, speed: m.speed, time: 0 }); quiet = performance.now() + 2500; tell(two(titled(text))); } }
      if (i === 1 && m.learned) world.nudge();
      else if (i === 1) m.speed = { 1: 2, 2: 0.25, 0.25: 0.5, 0.5: 1 }[m.speed] ?? 1;
      if (i === 2) world.follow(null);
      return;
    }
    if (world.place.build && i < 3) return i === 1 ? world.nudge() : i === 2 ? world.letGo() : undefined;
    if (i < 2 && !p) return;
    if (i === 0) { p.does = DOES[(DOES.findIndex(d => d[3] === p.does) + 1) % 3][3]; p.goal = null; p.think = 0; }
    if (i === 1) { const a = Math.random() < 0.5 ? 1.57 : -1.57; world.shove(p, Math.cos(a), Math.sin(a)); }
    if (i === 2) { if (world.place.grill) world.patty(); else world.again(); }
    if (i === 3) { visit.light = outside.light[(outside.light.indexOf(lightNow()) + 1) % outside.light.length][3]; useOutside(); }
  }
  async function enter(which = 'world', text = textOf(which), building_ = false) {
    if (inFlight) return;
    if (text) await developer.stock(text);
    const known = text && check(text);
    if (known?.wrong) return tell(['レシピが読めません。', 'This recipe can\'t be read.']);
    game = which;
    try { world ??= makeWorld($('land'), engine, report); } catch (error) { console.error(error); return tell(['世界を開けません。', `Couldn't open the world: ${error.message}`]); }
    if (!world) return tell(['WebGL 2 が必要です。', 'This needs WebGL 2.']);
    world.gaits = gaitOf;
    stop();
    setting = false; typed = ''; turned = false;
    openMenu(false);
    tell(['生地を焼いています。', 'Baking the ground.']);
    // Whatever is on the shelf stands in the world. Until there is something, the Graphilator does.
    const made = [];
    if (!text) for (const t of shelf.items.slice(0, 12)) try { made.push({ id: t.id, levels: t.levels, fine: t.fine ?? 0, words: await shelf.unpack(t) }); } catch { /* a damaged one stays home */ }
    if (!text && !made.length) {
      const kept = readOut(), levels = engine._vox_levels();
      engine._vox_graphilator();
      made.push({ id: 'graphilator', levels: 7, words: readOut() });
      load({ words: kept, levels });
    }
    await frames(2);
    walking = true;
    $('land').hidden = false;
    document.body.classList.add('playing');
    let motion = null;
    if (which === 'build') { workshop.lend(); engine._vox_links_clear(); for (const l of bench.links) engine._vox_link_add(l.a, l.b, ...l.at, l.holds, l.stiff / 100); if (watching) motion = perform(watching); }
    world.start(cakeNow(), made, text, which === 'build' ? { levels: bench.levels, fine: bench.fine, links: bench.links, motion } : null);
    visit = {};
    useOutside();
    if (text) world.place.name = known.name;
    if (building_) { developer.start(which, text); tell(['「置く」で始めます。', 'Start with place.']); }
    world.happened = h => {
      if (h.buzz) buzz(h.buzz > 1 ? 'no' : 'key');
      if (h.again) { world.place.name = known.name; useOutside(); }
      quiet = Math.max(quiet, performance.now() + (h.said || h.wrong ? 4000 : 0));
      if (h.wrong) tell([`${h.line} 行目で止まりました。`, `Stopped at line ${h.line}: ${h.wrong}`]); else if (h.said) tell(two(h.said));
      if (h.open) leave().then(() => openNamed(h.open));
      labels();
    };
    labels();
    await fly(true);
  }
  // How the people in the worlds walk: each kind of them as they come, or like something you taught
  let gaits = {};
  try { const g = JSON.parse(localStorage.getItem('graphilator-gaits')); if (g && typeof g === 'object') for (const k of '0123') if (typeof g[k] === 'string') gaits[k] = g[k]; } catch { /* as they come */ }
  const gaitOf = look => gaits[look] ?? textOf('stroll') ?? '';
  function setGait(looks, text) {
    for (const k of looks) if (text === null) delete gaits[k]; else gaits[k] = text;
    try { localStorage.setItem('graphilator-gaits', JSON.stringify(gaits)); return true; } catch { tell(['保存できませんでした。', "It couldn't be kept."]); return false; }
  }
  function perform(text) { // Gives the engine the skeleton and the motion
    talk.put((bench.names ?? []).join('\n')); engine._vox_puppet();
    talk.put(text);
    if (engine._vox_motion()) return null;
    const { seconds, loops, go, side, turns, learned, free, recorded } = JSON.parse(talk.get());
    watching = text;
    return { seconds, loops, go, side, turns, recorded, placed, learned: learned || free, speed: 1, time: 0, way: undefined, told: false };
  }
  const known = () => [...new Set([watching, ...(bench.motions ?? []).map(library.long), ...Object.keys(MOTIONS).map(textOf)])].filter(Boolean);
  async function leave() {
    if (!walking || inFlight) return;
    fingersOnLand.clear();
    $('stick').hidden = true;
    if (developer.on) developer.stop();
    walking = throwing = false;
    turned = false;
    arrange();
    await fly(false);
    world.stop();
    $('land').hidden = true;
    tell(['ただいま。', 'Home again.']);
    labels();
    view.draw();
    if (trying) openRecipe(trying); // Back to where it was being written
    else if (game === 'build' && building()) { load(bench); refresh(); await grown(true); if (watching) workshop.moves(); else workshop.pieces(); }
  }
  // --- the library: programs and worlds as text (the guide is recipes/LANGUAGE.md in the engine).
  // Changing one that came with the calculator keeps the changed one under the same name, and it can be put back.
  const NOTES = 'graphilator-recipes';
  let written_ = [], reading = null, trying = null; // Which one is open, and which one is being tried out
  try { written_ = (JSON.parse(localStorage.getItem(NOTES)) ?? []).filter(r => typeof r?.id === 'string' && typeof r.text === 'string' && typeof r.name === 'string'); } catch { /* none kept */ }
  const keepNotes = () => { try { localStorage.setItem(NOTES, JSON.stringify(written_)); return true; } catch { return false; } };
  const BLANK_WORLD = 'name My tree\nworld 64\ngrow dirt 45\norigin 0 4 0\n\nbox 0:64 -4:0 0:64 matcha\nbox 0:64 -1 0:64 wood if on(dirt,x,z)\n\n# Change a number, and it is another tree\nkind mine life 34 bare 10 split 4 angle 55 around 137 share 90 up 0 light 8 wander 8 leaves 5 thick 6\nsprout 40 0 32 mine leaf icing\n\nwalk 6 32\n';
  const BLANK = 'name My program\nworld 32\nslider high 6 1:20        # How high\nvalue presses 0\n\nbox 0:32 0 0:32 cream\nbox 12:20 1:1+high 12:20 berry\n\nkey f1 taller\n  set high high+1\nend\nkey f2 ball\n  set presses presses+1\n  ball 4+presses*5%24 3 26 5 amber+presses%8\n  say That makes {presses}.\nend\nwhen tap\n  box besidex besidey besidez mint\nend\n';
  function check(text) { // Whether it can be read, and if not, what is wrong and where
    if (isMotion(text)) { talk.put(text); const line = engine._vox_motion(), said = talk.get(); return line ? { wrong: said, line: line - 1 } : { ...JSON.parse(said), motion: true }; }
    const bytes = new TextEncoder().encode(text);
    engine.HEAPU8.set(bytes, engine._vox_text(bytes.length));
    const steps = engine._vox_place(1), at = engine._vox_text(-1), said = new TextDecoder().decode(engine.HEAPU8.slice(at, at + engine._vox_text_length()));
    return steps < 0 ? { wrong: said, line: -1 - steps } : { steps, name: said };
  }
  function judge() {
    const r = check($('words').value), n = $('words').value.length.toLocaleString('en');
    $('recipe').classList.toggle('wrong', !!r.wrong);
    $('verdict').dataset.line = r.line ?? 0;
    $('verdict').textContent = r.wrong ? (r.line ? `${state.english ? 'Line ' : ''}${r.line}${state.english ? '' : '行目'}: ` : '') + r.wrong : r.motion ? pick([`骨 ${r.bones.length} 本・${n} 文字`, `${r.bones.length} bones, ${n} characters`]) : state.english ? `${r.steps} steps, ${n} characters` : `${r.steps} 手順・${n} 文字`;
    $('growit').disabled = !!r.wrong;
    if (!r.wrong) $('recipename').textContent = two(r.name)[+state.english];
    $('makeit').hidden = !!r.wrong || !small($('words').value);
    slide();
    return r;
  }
  // Whatever sliders the recipe has are here to be moved. They change the number in the words.
  let slidersNow = '';
  function slide() {
    const found = Sliders.find($('words').value), key = JSON.stringify(found.map(s => [s.k, s.name, s.from, s.to, s.value]));
    if (key === slidersNow && $('sliders').childElementCount === found.length) return;
    slidersNow = key;
    if (document.activeElement?.closest?.('#sliders')) return;
    $('sliders').replaceChildren(...found.map(s => {
      const label = document.createElement('label'), value = Object.assign(document.createElement('output'), { textContent: s.value }), input = Object.assign(document.createElement('input'), { type: 'range', min: s.from, max: s.to, step: 1, value: s.value });
      input.addEventListener('input', () => { value.textContent = input.value; const t = $('words'), top = t.scrollTop; t.value = Sliders.set(t.value, s.k, +input.value); t.scrollTop = top; t.dispatchEvent(new Event('input')); });
      label.append(two(s.name)[+state.english], value, gentle(input));
      return label;
    }));
  }
  function writeRecipe(text) { // One of your own, with these words in it
    const id = `r${Date.now().toString(36)}`;
    written_.push({ id, name: titled(text), text });
    state.pins.push(id);
    keep();
    keepNotes();
    (async () => { if (big) await grown(false); openRecipe(id); })();
  }
  const inMenu = id => id === 'cake' || state.pins.includes(id);
  function marks() { // What can be done with this one depends on whose it is
    const mine = written_.some(r => r.id === reading), built = Object.hasOwn(BUILT, reading);
    binning = 0;
    $('binit').hidden = !mine;
    $('binit').textContent = pick(built ? ['元に戻す', 'Restore'] : ['捨てる', 'Delete']);
    $('pinit').hidden = !mine && !built || reading === 'cake' || isMotion(textOf(reading));
    $('pinit').classList.toggle('on', inMenu(reading));
    $('pinit').textContent = pick(inMenu(reading) ? ['★ メニュー', '★ In menu'] : ['☆ メニュー', '☆ In menu']);
  }
  function openRecipe(id) {
    reading = id;
    openMenu(false);
    $('words').value = textOf(id) ?? (id === 'blankworld' ? BLANK_WORLD : BLANK);
    $('recipe').hidden = false;
    for (const [k, w] of Object.entries({ growit: ['動かす', 'Run'], copyit: ['写す', 'Copy'], askit: ['AIに', 'Ask AI'], makeit: ['作品に', 'Model'] })) $(k).textContent = pick(w);
    marks();
    $('recipename').textContent = '';
    judge();
    $('words').scrollTop = 0;
    room();
  }
  $('pinit').addEventListener('click', () => { state.pins = inMenu(reading) ? state.pins.filter(p => p !== reading) : [...state.pins, reading]; keep(); marks(); });
  function closeRecipe() { $('words').blur(); $('recipe').hidden = true; trying = null; if (program().text && textOf(state.program) !== ranText) { if (textOf(state.program)) show(); else run('cake'); } openMenu(true, isWorld($('words').value) ? 'worldwords' : 'programs'); }
  let binning = 0;
  async function copy(text, said) {
    let done = false;
    try { await navigator.clipboard.writeText(text); done = true; } catch { /* not allowed here: the old way */ }
    if (!done) {
      const t = Object.assign(document.createElement('textarea'), { value: text, readOnly: true });
      t.style.cssText = 'position:fixed;left:0;top:0;opacity:0';
      document.body.append(t);
      t.select();
      try { done = document.execCommand('copy'); } catch { /* neither */ }
      t.remove();
    }
    said ??= ['写しました。', 'Copied.'];
    const told = done ? said : ['写せませんでした。', 'It couldn\'t be copied.'];
    if ($('recipe').hidden) tell(told); else $('verdict').textContent = pick(told);
  }
  // The keyboard takes half the screen away
  function room() { const v = window.visualViewport; if (v && !$('recipe').hidden) { $('recipe').style.height = `${v.height}px`; $('recipe').style.top = `${v.offsetTop}px`; } }
  window.visualViewport?.addEventListener('resize', room);
  window.visualViewport?.addEventListener('scroll', room);
  let soon = 0;
  $('words').addEventListener('input', () => {
    if (!written_.some(r => r.id === reading)) { // A new one, or a change to one that came with the calculator
      const id = Object.hasOwn(BUILT, reading) ? reading : `r${Date.now().toString(36)}`;
      written_.push({ id, name: '', text: $('words').value });
      if (id !== reading) { state.pins.push(id); keep(); }
      reading = id;
      marks();
    }
    clearTimeout(soon);
    soon = setTimeout(() => {
      const r = judge(), mine = written_.find(w => w.id === reading);
      if (!mine) return;
      mine.text = $('words').value;
      mine.name = r.name || mine.name || titled(mine.text);
      if (!keepNotes()) $('verdict').textContent = pick(['保存できませんでした。', 'It couldn\'t be kept.']);
    }, 250);
  });
  $('verdict').addEventListener('click', () => { // To the line that is wrong
    const line = +$('verdict').dataset.line, t = $('words'), lines = t.value.split('\n');
    if (!line) return;
    const from = lines.slice(0, line - 1).join('\n').length + (line > 1);
    t.focus();
    t.setSelectionRange(from, from + lines[line - 1].length);
  });
  $('growit').addEventListener('click', () => {
    const text = $('words').value;
    if (judge().wrong) return;
    $('words').blur();
    $('recipe').hidden = true;
    if (isMotion(text)) { // On whatever has bones
      if (!Object.hasOwn(BUILT, reading) && !written_.some(w => w.id === reading)) { reading = `r${Date.now().toString(36)}`; written_.push({ id: reading, name: titled(text), text }); keepNotes(); }
      if (state.program !== 'make') run('make');
      return void grown(true).then(() => { if (!bench.names) workshop.person(); workshop.moves({ text }); });
    }
    trying = reading;
    if (isWorld(text)) return enter(reading, text);
    const mine = written_.find(w => w.id === reading);
    if (mine) mine.text = text; else if (!Object.hasOwn(BUILT, reading)) { reading = trying = `r${Date.now().toString(36)}`; written_.push({ id: reading, name: titled(text), text }); state.pins.push(reading); }
    keepNotes();
    delete state.own[reading]; // From the numbers that are in it now
    run(reading);
    past = [];
  });
  $('makeit').addEventListener('click', async () => {
    const text = $('words').value;
    if (judge().wrong) return;
    $('words').blur();
    $('recipe').hidden = true;
    run('make'); // What was there can be had back with undo
    await grown(true);
    workshop.part(text);
  });
  $('copyit').addEventListener('click', () => copy($('words').value, ['写しました。', 'Copied.']));
  $('askit').addEventListener('click', () => copy(`${GUIDE}\n---\n\nHere is a recipe in that language:\n\n${$('words').value}\n\n---\n\nWrite me a new one, or change this one. Answer with the whole recipe and nothing else. What I would like: `, ['説明書とレシピを写しました。どのAIにも貼れます。', 'Copied, with the guide. Paste it to any AI and say what you want.']));
  $('binit').addEventListener('click', () => { // Asks once
    if (!binning++) { $('binit').textContent = pick(['本当に？', 'Sure?']); return; }
    clearTimeout(soon);
    written_ = written_.filter(r => r.id !== reading);
    delete state.own[reading];
    keepNotes();
    if (Object.hasOwn(BUILT, reading)) { openRecipe(reading); $('verdict').textContent = pick(['最初の姿に戻しました。', 'As it came.']); return; }
    state.pins = state.pins.filter(p => p !== reading);
    keep();
    closeRecipe();
  });
  $('recipeclose').addEventListener('click', closeRecipe);
  // The land looks as you left it, and a place as it says. What is changed in a place is only for this visit.
  let visit = {};
  function useOutside() {
    const look = world.place ? { ...world.place.about.look, ...visit } : null;
    for (const k in outside) world[k] = look ? look[k] ?? outside[k][0][3] : outside[k][state[k]][3];
    // How it is drawn: what was chosen just now, or what the world says, or what the settings say
    world.style = STYLE[look?.style ?? (look?.pixels ? look.pixels === 'on' ? 'pixels' : 'voxels' : '')] ?? state.style;
    world.each = look?.people ? look.people === 'own' : !!state.each;
    world.styles = look && !visit.style ? Object.fromEntries(['manager', 'trucker', 'student', 'cowboy', 'model'].filter(k => look[k]).map(k => [k, STYLE[look[k]]])) : {};
  }
  const lightNow = () => outside.light.find(l => l[3] === world.light) ?? outside.light[0];
  let quiet = 0;
  function report(r) {
    if (walking && developer.on) $('rules').textContent = developer.clock();
    if (!walking || performance.now() < quiet) return;
    if (game === 'legs') { const l = world.legs[0], kg = Math.round(l.mass / 8); return tell([`${kg} kg・${Math.round(r.fps)} fps・転んだ ${l.falls}`, `${kg} kg, ${Math.round(r.fps)} fps, fell ${l.falls}`]); }
    if (world.place && !world.place.solid) { const k = Math.min(99, Math.round(100 * world.place.done / Math.max(1, world.place.steps))); return tell([`育っています ${k}%`, `Growing, ${k}%`]); }
    if (world.place?.grill && world.people.length) { const p = world.people[0], l = Math.round(100 * p.left / Math.max(0.1, p.left + p.right)); return tell([`店長の重さ 左${l} 右${100 - l}・${Math.round(r.fps)} fps`, `His weight: left ${l}, right ${100 - l}. ${Math.round(r.fps)} fps`]); }
    if (world.place?.build) {
      const b = world.place.build, broke = b.links.map((l, i) => b.pulls[i] < 0 ? i : -1).filter(i => i >= 0), name = i => `${b.links[i].a + 1}–${b.links[i].b + 1}`;
      const most = b.links.reduce((m, l, i) => l.holds > 0 && b.pulls[i] >= 0 && b.pulls[i] / l.holds > m[0] ? [b.pulls[i] / l.holds, i] : m, [0, -1]), fps_ = `${Math.round(r.fps)} fps`;
      if (broke.length) return tell([`${fps_}・${broke.map(name).join('、')} が外れました`, `${fps_}. Broke: ${broke.map(name).join(', ')}`]);
      return tell(most[1] < 0 ? [fps_, fps_] : [`${fps_}・${name(most[1])} に力の ${Math.round(most[0] * 100)}%`, `${fps_}. Joint ${name(most[1])} at ${Math.round(most[0] * 100)}% of its strength`]);
    }
    if (world.place?.minds) { // What whoever is nearest is up to
      const w = world.walker, far = p => Math.hypot(p.x - w.x, p.z - w.z), p = world.people.reduce((a, b) => far(b) < far(a) ? b : a);
      if (far(p) < 70) {
        const who = [['店長', 'Manager'], ['運転手', 'Trucker'], ['学生', 'Student'], ['カウボーイ', 'Cowboy']][p.look];
        const mood = p.down ? ['起きあがる', 'getting up'] : p.hurt && p.goal && p.wary?.[world.people.length] > 0.35 ? ['あなたを避ける', 'keeping away from you'] : p.sore > 0.3 ? ['痛い', 'sore']
          : { water: p.goal ? p.thirst > 0.25 ? ['のどが渇いた', 'thirsty'] : ['水のそばへ', 'heading for the trough'] : p.thirst > 0.5 ? ['水がない?', 'is this one dry?'] : ['水のそば', 'by the trough'],
            someone: p.goal ? ['さびしい', 'looking for company'] : ['おしゃべり', 'enjoying company'], place: p.goal ? ['見に行く', 'off to look around'] : ['見ている', 'looking around'] }[p.wants] ?? ['満足', 'content'];
        return tell([`${Math.round(r.fps)} fps・${who[0]}: ${mood[0]}`, `${Math.round(r.fps)} fps. ${who[1]}: ${mood[1]}`]);
      }
    }
    const sharp = r.sharp < 1 ? ` ${Math.round(r.sharp * 100)}%` : '';
    tell([`${Math.round(r.fps)} fps${sharp}・三角 ${r.triangles.toLocaleString('en')}`, `${Math.round(r.fps)} fps${sharp}, ${r.triangles.toLocaleString('en')} triangles`]);
  }
  function outsideKey(i) {
    if (i === 4) return leave();
    if (game === 'legs' && i < 4) return legKey(i);
    if (world.place && i < 4) return placeKey(i);
    if (i === 5) {
      const m = world.measure(), ms = n => n < 10 ? n.toFixed(1) : Math.round(n);
      quiet = performance.now() + 8000;
      return tell([`一枚 ${ms(m.picture)} ms・影 ${ms(m.shadows)} ms`, `Picture ${ms(m.picture)} ms, shadows ${ms(m.shadows)} ms`]);
    }
    const k = Object.keys(outside)[i];
    state[k] = (state[k] + 1) % outside[k].length;
    useOutside();
    keep();
  }

  // --- movement
  const flat = () => !!program().text && (running?.high ?? 1) < 0.06; // Best seen from above
  const pose = () => state.program === 'graph' ? graphPose() : flat() ? { tilt: 1.15, turn: Math.PI / 2 } : state.program === 'crystal' ? { zoom: 1.3 } : {};
  const highest = () => program().text ? Math.min(1, (running?.high ?? 1) + 0.03) : 1;
  let moving = 0;
  function stop() { if (moving) { cancelAnimationFrame(moving); moving = 0; view.cut = 1; } }
  function grow() { // Builds the picture from the bottom up
    stop();
    const tall = highest();
    if (still.matches || flat()) { view.cut = 1; return view.draw(); }
    const began = performance.now(), turn = view.turn;
    const step = now => {
      const t = Math.min(1, (now - began) / 1500), ease = 1 - (1 - t) ** 3;
      view.cut = tall * ease;
      view.turn = turn - 0.9 * (1 - ease);
      if (t < 1) moving = requestAnimationFrame(step); else { moving = 0; view.cut = 1; }
      view.draw();
    };
    moving = requestAnimationFrame(step);
  }

  // --- the keys
  // The menu has three pages. Games are apart, because choosing one leaves the calculator.
  const pages = {
    main: { name: ['メニュー', 'Menu'], get items() { return ['graph', 'cake', 'make', 'animate', 'develop', 'worlds', 'library', 'settings', ...state.pins.filter(p => p !== 'cake' && textOf(p) && !isWorld(textOf(p)) && !isMotion(textOf(p)))]; } },
    worlds: { up: 'main', name: ['世界', 'Worlds'], get items() { return [...state.pins.filter(p => textOf(p) && isWorld(textOf(p))), 'world', 'legs', 'grounds']; } },
    grounds: { up: 'worlds', name: ['練習場', 'Practice grounds'], items: Object.keys(TRAINING) },
    // The library has a folder for each kind of thing. A motion is only a way to move, nerves are what makes a body do it, and a character is a body that has them.
    library: { up: 'main', name: ['図書館', 'Library'], items: ['characters', 'models', 'motions', 'nerves', 'worldwords', 'programs'] },
    characters: { up: 'library', name: ['登場人物', 'Characters'], get items() { return ['person', ...shelf.items.filter(isCharacter).map(t => t.id)]; } },
    models: { up: 'library', name: ['模型', 'Models'], get items() { return [...shelf.items.filter(t => !isCharacter(t)).map(t => t.id), 'graphilator']; } },
    worldwords: { up: 'library', name: ['世界の言葉', 'Worlds, in words'], get items() { return ['blankworld', ...texts(isWorld)]; } },
    programs: { up: 'library', name: ['プログラム', 'Programs, in words'], get items() { return ['blank', ...texts((t, id) => !isWorld(t) && !Object.hasOwn(MOTIONS, id))]; } },
    starts: { name: ['どの塊から始めますか', 'Start from which block?'], items: Object.keys(STARTS) },
    animate: { up: 'main', name: ['動かす', 'Animate'], get items() { const others = shelf.items.some(t => !isCharacter(t)); return ['school', 'motions', 'nerves', 'person', ...(bench.words?.length > 1 && !(bench.id && shelf.items.some(t => t.id === bench.id)) ? ['thisone'] : []), ...shelf.items.filter(isCharacter).map(t => t.id), ...(others ? ['bodies'] : [])]; } },
    bodies: { up: 'animate', name: ['どの模型を動かしますか', 'Animate which model?'], get items() { return shelf.items.filter(t => !isCharacter(t)).map(t => t.id); } },
    develop: { up: 'main', name: ['世界を作る', 'Develop a world'], get items() { return ['newland', ...texts(isWorld).filter(k => !Object.hasOwn(TRAINING, k)), 'landgrounds']; } },
    landgrounds: { up: 'develop', name: ['練習場', 'Practice grounds'], items: Object.keys(TRAINING) },
    tools: { name: ['道具', 'Tools'], items: ['parts', 'import', 'cut', 'join', 'bones', 'moves', 'pieces', 'own', 'inwords', 'morphs'] },
    parts: { name: ['何を育てますか', 'Grow which?'], items: Object.keys(PARTS) },
    chosen: { name: ['図書館', 'Library'], get items() { return shelf.items.map(t => t.id); } },
    morphs: { name: ['変形', 'Morph'], items: Object.keys(MORPHS) }
  };
  const texts = good => [...written_.filter(r => !Object.hasOwn(BUILT, r.id)).map(r => r.id), ...Object.keys(BUILT)].filter(id => good(textOf(id), id)); // One's own first
  const places = {
    characters: ['登場人物', 'じんぶつ', 'characters'], models: ['模型', 'もけい', 'models'], motions: ['動き', 'うごき', 'motions'], nerves: ['神経', 'しんけい', 'nerves'], worldwords: ['世界', 'せかい', 'worlds'], programs: ['算譜', 'さんぷ', 'programs'],
    grounds: ['練習場', 'れんしゅうじょう', 'practice'], landgrounds: ['練習場', 'れんしゅうじょう', 'practice'], bodies: ['模型', 'もけい', 'models'],
    worlds: ['世界', 'せかい', 'worlds'], library: ['図書館', 'としょかん', 'library'], cake: ['ケーキ', 'kēki', 'cake'], crystal: ['結晶', 'けっしょう', 'crystal'], rule: ['一次元', 'いちじげん', '1D rule'], life: ['ライフ', 'raifu', 'life'], sand: ['砂', 'すな', 'sand'], cabin: ['小屋', 'こや', 'cabin'], blankworld: ['新世界', 'しんせかい', 'new world'], settings: ['設定', 'せってい', 'settings'],
    world: ['ケーキ国', 'けーきこく', 'cake land'], legs: ['歩く子', 'あるくこ', 'legs'], shop: ['店', 'みせ', 'shop'], town: ['町', 'まち', 'town'], woods: ['森', 'もり', 'woods'], blank: ['新しい', 'あたらしい', 'new'], graphilator: ['この電卓', 'このでんたく', 'this calculator']
  };
  Object.assign(places, {
    parts: ['育てる', 'そだてる', 'grow'], import: ['読み込む', 'よみこむ', 'import'], cut: ['切る', 'きる', 'cut'], join: ['足す', 'たす', 'join'], pieces: ['部品', 'ぶひん', 'pieces'], own: ['ルール', 'るーる', 'own rule'], bones: ['骨', 'ほね', 'bones'], moves: ['動き', 'うごき', 'motions'], inwords: ['言葉', 'ことば', 'words'], morphs: ['変形', 'へんけい', 'morph'],
    stairs: ['階段', 'かいだん', 'stairs'], spiral: ['螺旋階段', 'らせん', 'spiral'], wall: ['壁', 'かべ', 'wall'], roof: ['屋根', 'やね', 'roof'], dome: ['ドーム', 'どーむ', 'dome'], table: ['机と椅子', 'つくえ', 'table'], tree: ['木', 'き', 'tree']
  });
  Object.assign(places, { school: ['教室', 'きょうしつ', 'teach a body'], animate: ['動かす', 'うごかす', 'animate'], develop: ['世界作り', 'せかいづくり', 'develop'], thisone: ['今の作品', 'いまのさくひん', 'this one'], newland: ['新天地', 'しんてんち', 'new land'] });
  for (const k in TRAINING) places[k] = three(titled(TRAINING[k]));
  for (const k in MOTIONS) places[k] = three(titled(MOTIONS[k]));
  for (const k in STARTS) places[k] = STARTS[k][2];
  for (const k in MORPHS) places[k] = MORPHS[k][1];
  let menuPage = 'main';
  const menuOpen = () => !$('menu').hidden;
  function openMenu(open, page = 'main') { $('menu').hidden = !open; if (open) { menuPage = page; drawMenu(); } }
  function upMenu() { const up = pages[menuPage].up; openMenu(!!up || menuPage !== 'main' && !building(), up ?? 'main'); }
  function drawMenu() {
    const page = pages[menuPage];
    $('menuname').textContent = page.name[+state.english];
    $('apps').replaceChildren(...page.items.map(name => {
      const b = document.createElement('button'), made = MADE.includes(menuPage) && shelf.items.find(t => t.id === name);
      const own = !made && WRITTEN.includes(menuPage) && written_.find(r => r.id === name), w = made ? [made.name, '', made.name] : own && !Object.hasOwn(BUILT, name) ? three(own.name) : (menuPage === 'main' && programs[name] && !programs[name].text && programs[name].short) || places[name];
      const changed = own && Object.hasOwn(BUILT, name) && ['programs', 'worldwords'].includes(menuPage); // Not as it came
      b.dataset.p = name;
      if (FOLDERS.includes(name)) b.className = 'folder';
      if (made?.picture) b.append(Object.assign(new Image(), { src: made.picture, alt: '' }));
      else b.innerHTML = `<svg viewBox="0 0 40 40" aria-hidden="true">${icon[name] ?? (own && isMotion(own.text) || Object.hasOwn(MOTIONS, name) ? icon.moves : own ? isWorld(own.text) ? icon.world : icon.recipes : icon.make)}</svg>`;
      b.append(Object.assign(document.createElement('span'), { textContent: w[0] }));
      if (!made) b.append(Object.assign(document.createElement('small'), { textContent: changed ? (state.english ? 'changed' : '変えた') : state.english ? w[2] : w[1] }));
      return b;
    }));
  }
  const FOLDERS = ['worlds', 'grounds', 'library', 'characters', 'models', 'motions', 'nerves', 'worldwords', 'programs', 'animate', 'bodies', 'develop', 'landgrounds'];
  function pickItem(name) {
    spoken = false;
    if (name === 'motions' || name === 'nerves' || name === 'school') return folder(name);
    if (FOLDERS.includes(name)) return openMenu(true, name);
    if (menuPage === 'models') return open(name);
    if (menuPage === 'starts') return begin(name);
    if (menuPage === 'chosen') return pickModel(name);
    if (menuPage === 'tools') return useTool(name);
    if (menuPage === 'parts') { openMenu(false); return workshop.part(PARTS[name]); }
    if (menuPage === 'morphs') { openMenu(false); return morph(name); }
    if (menuPage === 'programs' || menuPage === 'worldwords') return openRecipe(name);
    if (['animate', 'characters', 'bodies'].includes(menuPage)) return animate(name);
    if (menuPage === 'develop' || menuPage === 'landgrounds') return develop(name);
    trying = null;
    run(name);
  }
  let ranText = '';
  function run(name) {
    chosen = lastRewrite = null;
    caret = 0;
    if (name === 'world' || name === 'legs' || textOf(name) && isWorld(textOf(name))) return enter(name);
    if (name === 'settings') return openSettings();
    setting = false;
    remember();
    state.program = name;
    typed = '';
    openMenu(false);
    message = ['', ''];
    show(true, true);
    if (name === 'make') frameIt();
    if (name === 'graph') { spoken = false; return labels(); }
    if (!message[0]) tell(greeting()); else say(); // It may have said something itself
  }
  const greeting = () => state.program === 'make' ? ['触ると立方体を置けます。引くと回ります。', 'Tap to put the cube there. Drag to turn.'] : [program().name[0], program().name[2]];

  function step(by) {
    typed = '';
    if (state.program === 'graph') return program().press(1, state);
    if (!pressed(by > 0 ? 'next' : 'prev')) { buzz('no'); tell(['このキーは空いています。', 'Nothing is on this key.']); }
    labels();
  }

  function draw() {
    if (!typed) { if (!pressed('draw') || !moving && !running.about.timed) { stop(); grow(); } return labels(); }
    if (state.program === 'graph' || /\D/.test(typed)) {
      const text = Editor.tidy(typed), { said } = algebra.run(text, 0);
      if (!said) { buzz('no'); return tell(['まだ式になっていません。', "That isn't an expression yet."]); }
      const still_ = !/[xz]/.test(text);
      if (still_) { algebra.put(text); const high = Math.abs(engine._vox_at(0, 0)), fits = REACH.findIndex(r => high < r * 0.8); if (fits > state.reach || high * 8 < REACH[state.reach]) { remember(); state.reach = fits < 0 ? REACH.length - 1 : fits; } } // Nothing is worked out. It only has to be in sight.
      return graphOf(text);
    }
    const n = Math.min(999999, Number(typed));
    typed = '';
    if (!pressed('draw', n)) { buzz('no'); tell(['このプログラムは数を使いません。', 'This program has no use for a number.']); }
    labels();
  }

  const actions = {
    menu: () => { if (!walking && !big) openMenu(!menuOpen()); },
    done: () => big ? grown(false) : leave(),
    turn() { turned = !turned; arrange(); labels(); view.draw(); },
    save,
    undo() {
      if (menuOpen()) return upMenu();
      if (walking) return leave();
      if (setting) { setting = false; tell(['設定しました。', 'Settings kept.']); return labels(); }
      if (state.program === 'make' && bench.past.length) { goTo(bench.past.pop()); return tell(['戻りました。', 'Back.']); }
      if (state.program === 'make') return tell(['これ以上戻れません。', 'Nothing further back.']);
      if (!past.length && trying && trying === state.program) return openRecipe(trying);
      if (!past.length) return tell(['これ以上戻れません。', 'Nothing further back.']);
      const { program, english, pins } = state;
      state = { ...JSON.parse(past.pop()), english, pins };
      if (state.program !== 'graph' && state.program !== 'make' && !textOf(state.program)) state.program = 'cake';
      typed = '';
      chosen = lastRewrite = null;
      show(false, state.program !== program, state.program === program);
      tell(['戻りました。', 'Back.']);
    },
    home() { stop(); if (building()) frameIt(); else view.home(pose()); tell(['全体です。', 'The whole of it.']); },
    words() { state.english = !state.english; keep(); labels(); },
    up: () => pressed('up') || cut(1 / 64), down: () => pressed('down') || cut(-1 / 64),
    left: () => { if (pressed('left')) return; stop(); view.turn += 0.13; view.draw(); }, right: () => { if (pressed('right')) return; stop(); view.turn -= 0.13; view.draw(); },
    del() { typed = typed.slice(0, -1); caret = typed.length; labels(); }, clear() { typed = ''; caret = 0; chosen = null; labels(); },
    prev: () => step(-1), next: () => step(1), draw
  };
  function cut(by) {
    stop();
    const tall = highest();
    view.cut = Math.min(1, Math.max(1 / 64, Math.min(view.cut, tall) + by));
    if (view.cut >= tall) view.cut = 1;
    view.draw();
    tell(view.cut === 1 ? ['全体です。', 'The whole of it.'] : [`断面 ${Math.round(view.cut * 128)}`, `Cut at ${Math.round(view.cut * 128)}`]);
  }

  // --- the formula. What is drawn stays as it is until something in it changes.
  const formulaNow = () => ({ text: typed || (state.program === 'graph' ? state.f : ''), at: typed ? caret : state.f.length, sel: chosen });
  function edit(next) {
    if (!next) buzz('no');
    else {
      if (typed || !next.sel || next.text !== state.f) typed = next.text;
      caret = next.at;
      chosen = next.sel;
      lastRewrite = null;
    }
    labels();
  }
  // A new number or letter starts a new formula, unless a part is chosen. An operator goes on from the old one.
  const type = key => edit(Editor.type(!typed && !chosen && /^([\dxz]|par)$/.test(key) || !typed && state.program !== 'graph' ? { text: '', at: 0, sel: null } : formulaNow(), { '+': '+', '×': '×' }[key] ?? key));
  const derived = (text, by) => { const r = algebra.run(text, 1, by); return r.said && r.said !== 3 ? r.text : null; };
  function flip() {
    if (!chosen && !typed && state.program !== 'graph') return run('graph');
    if (!chosen && !typed && lastRewrite) { // Straight after a derivative or an integral, it is the other one
      const { how, from } = lastRewrite, f = state.f;
      state.f = from;
      change2(3 - how);
      if (state.f === from) state.f = f;
      return;
    }
    if (typed) return edit(Editor.flip(formulaNow(), derived));
    const whole = !chosen, r = Editor.flip(whole ? { text: state.f, at: 0, sel: [0, state.f.length] } : formulaNow(), derived);
    const said = r && algebra.run(r.text, 0).said;
    if (!said || said === 3) { buzz('no'); return labels(); }
    graphOf(r.text);
    if (!whole) { chosen = r.sel; caret = r.at; }
    labels();
  }

  function press(key, by) {
    if (!view || inFlight) return;
    spoken = false;
    if (/^f\d$/.test(key) && !walking && !big) { const b = $('soft').children[key[1]]; if (b) springBack(b); }
    if (/^f\d$/.test(key)) { const sub_ = menuOpen() && menuPage; openMenu(false);
      if (building() && ((key === 'f3' && sub_ === 'morphs') || (key === 'f4' && sub_ === 'starts'))) return; // The same key closes it
      if (typed) chosen = null;
      typed = ''; if (walking) outsideKey(+key[1]); else if (setting) change(+key[1]); else program().press(+key[1], state, by); return labels(); }
    if (menuOpen() && /^\d$/.test(key)) { const name = pages[menuPage].items[(+key + 9) % 10]; if (name) pickItem(name); return; }
    if (walking && !['menu', 'undo', 'words', 'turn', 'done'].includes(key)) {
      if (key === 'draw') return outsideKey(5);
      if (key === 'ball') { throwing = !throwing; tell(throwing ? ['触った所に鉄球を投げます。', 'Tap anything to throw an iron ball at it.'] : ['手で押します。', 'Taps push again.']); return labels(); }
      if (key === 'tags') { world.tags = !world.tags; world.english = state.english; return drawTools(); }
      if (key === 'pixel') { // The next style, and after the last one everybody has one of their own, if there is anybody
        const next = world.each ? 0 : world.style + 1, each = next === STYLES.length && world.place && (world.people.length || world.place.build), style = next % STYLES.length, says = world.place?.about.look ?? {};
        if (world.place) Object.assign(visit, { people: each ? 'own' : 'same', style: each ? STYLES[world.style][0] : STYLES[style][0] });
        if (!world.place || !says.style && !says.pixels && !says.people) { if (!each) state.style = style; state.each = +!!each; }
        useOutside(); keep(); quiet = performance.now() + 3000; tell(each ? ['みんな、自分の描き方です。', 'Everyone in a style of their own.'] : STYLES[style][2]); return labels();
      }
      if (key === '+' || key === '−') { world.zoom = Math.min(12, Math.max(1, world.zoom * (key === '+' ? 1.5 : 1 / 1.5))); quiet = performance.now() + 2500; return tell([`望遠鏡 ${world.zoom.toFixed(1)}倍`, `Telescope ×${world.zoom.toFixed(1)}`]); }
      if (key === 'home') { world.home(); return tell(['全体です。', 'Back to the cake.']); }
      if (!['up', 'down', 'left', 'right'].includes(key)) { quiet = performance.now() + 2500; tell(['今は歩いています。', 'You are out walking.']); }
      return;
    }
    if (building() && !setting) {
      if (/^\d$/.test(key)) return choose(+key || 10);
      if (key === 'prev' || key === 'next') return choose(maker.material + (key === 'next' ? 1 : -1));
      if (key === 'draw') return morph(maker.morph);
      if (key === 'par') return mirror();
      if (/^(x|z|pow|flip|∂|∫)$/.test(key)) { buzz('no'); return tell(['式は「グラフ」で使います。', 'That key is for graphs.']); }
      if (key === 'del') return throwAway();
      if (key === 'clear') return openMenu(true, 'starts');
      if (key === 'up' || key === 'down') { view.tilt = Math.min(1.5, Math.max(0.06, view.tilt + (key === 'up' ? 0.1 : -0.1))); return view.draw(); }
      if (key === 'turn' || key === 'done') return actions[key]();
      if (key === '+' || key === '×') { zoom(key === '+' ? 1.25 : 0.8); return view.draw(); }
    }
    if (program().text && !setting && !menuOpen()) {
      if (key === 'flip' && !typed && pressed('flip')) return;
      if (/^\d$/.test(key) && !algebraic() && pressed('number', +key)) return;
    }
    if (key === '∂' || key === '∫') return change2(key === '∂' ? 1 : 2);
    if (key === 'flip') return flip();
    if (/^([\dxz+×]|pow|par)$/.test(key)) return type(key);
    if (formulaic() && !menuOpen()) {
      if (/^(up|down|left|right)$/.test(key)) return edit(Editor.move(formulaNow(), key));
      if (key === 'del') return edit(Editor.rub(formulaNow()));
    }
    actions[key]?.();
  }

  const key = (k, kind, text) => `<button class="k ${kind}" data-k="${k}"${/^f/.test(k) ? ` id="${k}"` : ''}>${text ?? ''}</button>`;
  $('fkeys').innerHTML = [0, 1, 2, 3, 4].map(i => key(`f${i}`, 'f', `F${i + 1}`)).join('');
  $('numbers').innerHTML = [...'789'].map(n => key(n, 'num', n)).join('') + key('del', '') + key('clear', '')
    + [...'456'].map(n => key(n, 'num', n)).join('') + key('×', 'o', '×') + key('pow', 'o')
    + [...'123'].map(n => key(n, 'num', n)).join('') + key('+', 'o', '+') + key('par', 'o')
    + key('0', 'num', '0') + key('x', 'num') + key('z', 'num') + key('∂', 'go big') + key('∫', 'go big')
    + key('flip', 'o') + key('prev', '') + key('next', '') + key('save', '') + key('draw', 'go');

  const icon = {
    parts: '<path d="M4 34v-7h8v-7h8v-7h8V6h8v28z" fill="#c9906b" stroke="#26331f" stroke-width="2"/>', import: '<path d="M6 24v10h28V24h-5v5H11v-5zM17 5h6v11h7L20 27 10 16h7z" fill="#c9527f"/>',
    cut: '<path d="M6 16h28v18H6z" fill="#ffd66b"/><path d="M20 16h14v18z" fill="#f0647a"/><path d="M32 4 12 36" stroke="#26331f" stroke-width="3"/>', join: '<path d="M4 18h18v16H4z" fill="#3fb6b0"/><path d="M18 6h18v16H18z" fill="#ffa9c0"/><path d="M18 18h4v4h-4z" fill="#26331f"/>',
    pieces: '<path d="M4 22h13v12H4zM23 22h13v12H23zM13 5h14v11H13z" fill="#f58a5b"/><path d="M18 16h4v6h-4zM17 26h6v4h-6z" fill="#26331f"/>', own: '<path d="M16 4h8v8h-8zM8 12h8v8H8zM24 12h8v8h-8zM16 20h8v8h-8zM8 28h8v8H8zM24 28h8v8h-8z" fill="#6f4aa8"/>',
    inwords: '<path d="M6 4h28v32H6z" fill="#fff1ea" stroke="#26331f" stroke-width="2"/><path d="M11 11h18M11 17h12M11 23h18M11 29h9" stroke="#b8365a" stroke-width="2.500"/>', morphs: '<path d="M4 12h12v12H4z" fill="#ffd66b"/><circle cx="29" cy="18" r="8" fill="#f0647a"/><path d="M12 32h16M24 28l4 4-4 4" stroke="#26331f" stroke-width="2" fill="none"/>',
    stairs: '<path d="M4 34v-7h8v-7h8v-7h8V6h8v28z" fill="#b9794c"/>', spiral: '<path d="M18 3h4v34h-4z" fill="#26331f"/><path d="M22 6h13v5H22zM5 14h13v5H5zM22 22h13v5H22zM5 30h13v5H5z" fill="#c9a06e"/>', wall: '<path d="M4 8h32v26H4z" fill="#b5533c"/><path d="M9 14h9v11H9zM22 14h9v11h-9z" fill="#9fd0e6" stroke="#fff" stroke-width="2"/>',
    roof: '<path d="M2 28 20 9l18 19z" fill="#5c5470"/>', dome: '<path d="M4 32a16 18 0 0 1 32 0z" fill="#b5533c"/><path d="M16 32v-9h8v9z" fill="#26331f"/>', table: '<path d="M4 13h32v5H4zM7 18h4v16H7zM29 18h4v16h-4z" fill="#b9794c"/>', tree: '<path d="M17 20h6v16h-6z" fill="#b9794c"/><circle cx="20" cy="14" r="11" fill="#8fbf5a"/>',
    cake: '<path d="M4 15 28 6l8 9z" fill="#ffa9c0"/><path d="M4 15h32v4H4z" fill="#fff1ea"/><path d="M4 19h32v5H4z" fill="#ffd66b"/><path d="M4 24h32v5H4z" fill="#b8365a"/><path d="M4 29h32v5H4z" fill="#3fb6b0"/><path d="M19 5h6v6h-6z" fill="#e8394f"/>',
    crystal: [0, 1, 2, 3].map(i => `<path d="M${16 - i * 4} ${6 + i * 7}h${8 + i * 8}v7H${16 - i * 4}z" fill="${['#ffe08a', '#f58a5b', '#b8478f', '#2f7fa3'][i]}"/>`).join(''),
    rule: (() => { // Rule 90, drawn by Rule 90
      let row = Array(16).fill(0), out = ''; row[8] = 1;
      for (let y = 0; y < 8; y++) { row.forEach((c, x) => { if (c) out += `<path d="M${(x * 2.4 + 0.8).toFixed(1)} ${y * 4 + 4}h2.400v4h-2.400z" fill="#b8365a"/>`; }); row = row.map((_, x) => (row[x - 1] || 0) ^ (row[x + 1] || 0)); }
      return out;
    })()
  };
  icon.settings = '<path d="M20 3 35 11.500v17L20 37 5 28.500v-17z" fill="#176b7c"/><path d="M20 3 35 11.500 20 20 5 11.500z" fill="#3fb6b0"/><path d="M20 20 35 11.500v17L20 37z" fill="#0c4652"/>';
  icon.world = '<path d="M0 27h40v9H0z" fill="#3fb6b0"/><path d="M2 20h13v-6h12v8h11v7H2z" fill="#b8365a"/><path d="M2 18h13v-6h12v8h11v3H27v-6H15v6H2z" fill="#ffa9c0"/><path d="M31 5h5v5h-5z" fill="#f2a93b"/>';
  icon.shop = '<path d="M6 15a13 9 0 0 1 26 0z" fill="#f2a93b"/><path d="M5 16h28v3H5z" fill="#8fbf5a"/><path d="M6 19h26v5H6z" fill="#6b4030"/><path d="M7 25h24v2a4 4 0 0 1-4 4H11a4 4 0 0 1-4-4z" fill="#f2a93b"/><path d="M13 10h2v1h-2zm5-2h2v1h-2zm5 2h2v1h-2z" fill="#fff1ea"/>';
  icon.town = '<path d="M3 12h13v20H3zm20 4h14v16H23z" fill="#b8365a"/><path d="M1 8h17v5H1zm20 4h18v5H21z" fill="#6b4030"/><path d="M7 20h5v12H7zm20 3h6v9h-6z" fill="#3a1530"/><path d="M0 32h40v4H0z" fill="#ffd66b"/><path d="M19 22h2v10h-2zm-3 2h3v2h-3z" fill="#6f9a45"/>';
  icon.woods = '<path d="M0 32h40v4H0z" fill="#8fbf5a"/><path d="M9 24h4v8H9zm19 0h4v8h-4z" fill="#6b4030"/><path d="M10 4h2v4h2v5h3v5h3v6H2v-6h3v-5h3V8h2z" fill="#176b7c"/><path d="M24 9h12v3h3v9h-3v3H24v-3h-3v-9h3z" fill="#ffa9c0"/>';
  icon.recipes = '<path d="M8 3h24v34H8z" fill="#fff1ea"/><path d="M8 3h24v6H8z" fill="#e8779c"/><path d="M12 13h12v2H12zm0 5h16v2H12zm3 5h12v2H15zm0 5h8v2h-8z" fill="#4a1230"/>';
  icon.library = '<path d="M4 6h8v26H4z" fill="#b8365a"/><path d="M13 10h7v22h-7z" fill="#3fb6b0"/><path d="M21 6h6v26h-6z" fill="#ffd66b"/><path d="m28 11 6-2 5 22-6 2z" fill="#8e2453"/><path d="M6 10h4v3H6zm9 4h3v3h-3zm7.500-4h3v3h-3z" fill="#fff1ea"/><path d="M2 32h36v4H2z" fill="#6b4030"/>';
  icon.life = '<path d="M4 4h32v32H4z" fill="#fff1ea"/><path d="M17 7h7v7h-7zM25 16h7v7h-7zM8 25h7v7H8zM17 25h7v7h-7zM25 25h7v7h-7z" fill="#f0647a"/>';
  icon.sand = '<path d="M18 2h4v14h-4z" fill="#ffd66b"/><path d="M20 13 34 31H6z" fill="#f2a93b"/><path d="M20 13 24 18l-10 13H6z" fill="#ffd66b"/><path d="M2 24h4v9h28v-9h4v13H2z" fill="#176b7c"/>';
  icon.balance = '<path d="M0 32h40v4H0z" fill="#8fbf5a"/><path d="M2 24h36v4H2zM8 28h4v4H8zm20 0h4v4h-4z" fill="#b9794c"/><path d="M18 5h5v5h-5zM18 11h5v7h-5zM5 11h13v3H5zm18 0h12v3H23zM18 18h2v6h-2zm3 0h2v6h-2z" fill="#c9527f"/>';
  icon.course = '<path d="M0 32h40v4H0z" fill="#e9e2d0"/><path d="M4 28h5v4H4zm9-4h5v8h-5zm9-5h5v13h-5zm9-7h5v20h-5z" fill="#f0647a"/><path d="M4 26h5v2H4zm9-4h5v2h-5zm9-5h5v2h-5zm9-7h5v2h-5z" fill="#fff1ea"/>';
  icon.ice = '<path d="M0 30h40v6H0z" fill="#9fdfe8"/><path d="M4 30h9v3H4zm18 2h11v3H22z" fill="#fff"/><path d="M2 8h22v3H2zm22-4h4v7h-4zM2 15h31v3H2zm31 0h4v8h-4zM2 22h16v3H2z" fill="#3fb6b0"/>';
  icon.ship = '<path d="M0 30h40v6H0z" fill="#176b7c"/><path d="M4 22h32l-5 9H9z" fill="#6b4030"/><path d="M19 3h3v19h-3z" fill="#b9794c"/><path d="M22 5h11v13H22zM8 8h11v10H8z" fill="#fff1ea"/>';
  icon.moon = '<path d="M0 0h40v40H0z" fill="#26224a"/><path d="M13 6h14v3h4v4h3v14h-3v4h-4v3H13v-3H9v-4H6V13h3V9h4z" fill="#f3ecef"/><path d="M14 13h6v5h-6zM24 21h5v5h-5zM15 26h4v3h-4z" fill="#c9bfd0"/>';
  icon.cabin = '<path d="M2 20 20 5l18 15z" fill="#5c5470"/><path d="M6 20h28v15H6z" fill="#b9794c"/><path d="M10 24h7v11h-7z" fill="#3a1530"/><path d="M22 24h8v6h-8z" fill="#ffd66b"/>';
  icon.blank = '<path d="M8 3h24v34H8z" fill="#fff1ea"/><path d="M8 3h24v6H8z" fill="#e8779c"/><path d="M18 15h4v14h-4zm-5 5h14v4H13z" fill="#176b7c"/>';
  icon.blankworld = icon.blank;
  icon.moves = '<path d="M20 3h7v7h-7z" fill="#e0a07c"/><path d="M14 11h11v4h7v4H22v5l7 5-3 4-9-6v-8l-6 5-3-3z" fill="#c9527f"/><path d="M17 25l3 3-7 8H7v-4h4z" fill="#8e2453"/><path d="M2 8h8v3H2zm-1 7h6v3H1z" fill="#3fb6b0"/>';
  icon.animate = icon.motions = icon.moves;
  icon.school = '<path d="M3 5h34v22H3z" fill="#8e5a3c"/><path d="M6 8h28v16H6z" fill="#2f6b55"/><path d="M14 10h4v4h-4zm-2 5h8v4h-3v4h-2v-4h-3z" fill="#fff1ea"/><path d="M23 12h8v2h-8zm0 4h6v2h-6zm0 4h8v2h-8z" fill="#ffd66b"/><path d="M8 27h3v9H8zm21 0h3v9h-3z" fill="#6b4030"/>';
  icon.nerves = '<path d="M20 20 7 8m13 12L33 7M20 20 5 27m15-7 14 9M20 20l-3 15M7 8 3 13m4-5V3m26 4 4 5M34 29l1 6" stroke="#c9527f" stroke-width="2.500" fill="none"/><path d="M14 14h12v12H14z" fill="#e8779c"/><path d="M18 18h4v4h-4z" fill="#fff1ea"/><path d="M5 6h4v4H5zm26-1h4v4h-4zM3 25h4v4H3zm29 2h4v4h-4zM15 33h4v4h-4z" fill="#ffd66b"/>';
  icon.characters = '<path d="M24 5h7v7h-7z" fill="#c98f63"/><path d="M21 13h13v11H21z" fill="#3fb6b0"/><path d="M22 24h5v11h-5zm6 0h5v11h-5z" fill="#6b4030"/><path d="M9 7h8v8H9z" fill="#e0a07c"/><path d="M7 4h12v3H7z" fill="#8e2453"/><path d="M6 16h14v11H6z" fill="#b8365a"/><path d="M7 27h5v10H7zm7 0h5v10h-5z" fill="#3d5a94"/>';
  icon.models = icon.bodies = '<path d="M3 17h34v3H3zm0 17h34v3H3z" fill="#6b4030"/><path d="M6 8h9v9H6z" fill="#ffa9c0"/><path d="M20 5h7v12h-7z" fill="#3fb6b0"/><path d="M30 11h5v6h-5z" fill="#f2a93b"/><path d="M9 25h12v9H9z" fill="#b8365a"/><path d="M26 23h8v11h-8z" fill="#ffd66b"/>';
  icon.programs = icon.recipes;
  icon.grounds = icon.landgrounds = '<path d="M0 32h40v4H0z" fill="#8fbf5a"/><path d="M3 26h8v6H3zm8-6h8v12h-8zm8-6h8v18h-8z" fill="#ffd66b"/><path d="M31 6h2v26h-2z" fill="#6b4030"/><path d="M33 6h7v7h-7z" fill="#e8394f"/>';
  icon.thisone = icon.make;
  icon.develop = '<path d="M2 28h36v8H2z" fill="#8fbf5a"/><path d="M22 14h12v14H22z" fill="#b8365a"/><path d="M20 14 28 6l8 8z" fill="#5c5470"/><path d="M4 21 16 9l4 4L8 25l-5 1z" fill="#ffd66b"/><path d="m16 9 3-3 4 4-3 3z" fill="#e8394f"/>';
  icon.newland = icon.blank;
  icon.bones = '<path d="M9 5a5 5 0 0 1 6 6l14 14a5 5 0 1 1-1 7 5 5 0 1 1-6-1L8 17a5 5 0 1 1-3-7 5 5 0 0 1 4-5z" fill="#fff1ea" stroke="#26331f" stroke-width="2"/>';
  icon.person = '<path d="M16 3h8v8h-8z" fill="#e0a07c"/><path d="M12 12h16v12H12z" fill="#b8365a"/><path d="M8 12h4v12H8zm20 0h4v12h-4z" fill="#e0a07c"/><path d="M13 24h6v13h-6zm8 0h6v13h-6z" fill="#3d5a94"/>';
  icon.legs = '<path d="M7 9h24v14H7z" fill="#ffd66b"/><path d="M7 6h24v5H7z" fill="#fff1ea"/><path d="M7 17h24v6H7z" fill="#3fb6b0"/><path d="M24 13h3v4h-3zm5 0h2v4h-2z" fill="#3a1530"/><path d="M9 23h5v5h-3v6H7v-7h2zm15 0h5v4h3v7h-4v-5h-4z" fill="#ffa9c0"/><path d="M15 2h6v5h-6z" fill="#e8394f"/>';
  icon.make = '<path d="M6 22h12v12H6z" fill="#e8394f"/><path d="M18 22h12v12H18z" fill="#ffd66b"/><path d="M18 10h12v12H18z" fill="#3fb6b0"/><path d="M33 3h4v6h-4zm-2 1.500h8v3h-8z" fill="#4a1230"/>';
  const block = (x, y, w, h, c = ['#ffa9c0', '#e8779c', '#b8365a']) => `<path d="M${x} ${y}l${w} ${-w / 2} ${w} ${w / 2} ${-w} ${w / 2}z" fill="${c[0]}"/><path d="M${x} ${y}l${w} ${w / 2}v${h}l${-w} ${-w / 2}z" fill="${c[1]}"/><path d="M${x + w} ${y + w / 2}l${w} ${-w / 2}v${h}l${-w} ${w / 2}z" fill="${c[2]}"/>`;
  const teal = ['#8fe0da', '#3fb6b0', '#176b7c'], faint = ['#d8dfc9', '#c3ccb2', '#b0ba9d'];
  Object.assign(icon, {
    cell: block(15, 23, 5, 5), cube: block(8, 15, 12, 13), slab: block(3, 22, 17, 5), whole: block(4, 12, 16, 18), bigslab: block(1, 20, 19, 6, teal), bigwhole: block(1, 10, 19, 20, teal), column: block(13, 8, 7, 24),
    ball: '<circle cx="20" cy="20" r="14" fill="#e8779c"/><circle cx="16" cy="15" r="7" fill="#ffa9c0"/>',
    swell: block(5, 14, 15, 15, faint) + block(11, 16, 9, 9), thin: block(5, 14, 15, 15) + block(12, 18, 8, 7, faint),
    round: '<path d="M7 7h26v26H7z" fill="#c3ccb2"/><path d="M15 7h10a8 8 0 0 1 8 8v10a8 8 0 0 1-8 8H15a8 8 0 0 1-8-8V15a8 8 0 0 1 8-8z" fill="#e8779c"/>',
    crumble: '<path d="M7 11h9v-4h6v5h5v7h5v14H7z" fill="#e8779c"/><path d="M27 6h4v4h-4zm6 6h4v4h-4zm-30-5h3v3H3z" fill="#b8365a"/>',
    grow: '<path d="M17 17h6v6h-6z" fill="#e8394f"/><path d="M17 11h6v6h-6zm0 12h6v6h-6zm-6-6h6v6h-6zm12 0h6v6h-6z" fill="#f58a5b"/><path d="M17 5h6v6h-6zm0 24h6v6h-6zM5 17h6v6H5zm24 0h6v6h-6z" fill="#6f4aa8"/>'
  });
  icon.graph = '<path d="M19 4h2v32h-2zM4 19h32v2H4z" fill="#26331f"/>' + Array.from({ length: 13 }, (_, i) => { const u = (i - 6) / 6, y = Math.round((16 - u * u * 13 + 4) / 2.4) * 2.4 + 6; return `<path d="M${(4.4 + i * 2.4).toFixed(1)} ${(40 - y - 8).toFixed(1)}h2.400v5h-2.400z" fill="${['#2f7fa3', '#6f4aa8', '#b8478f', '#e85d75', '#f58a5b'][Math.min(4, Math.floor(u * u * 5))]}"/>`; }).join('');
  icon.worlds = '<path d="M5 13h30v14H5z" fill="#8e2453"/><path d="M9 18h8v3H9zm2.500-2.500h3v8h-3z" fill="#fff1ea"/><path d="M24 20h4v4h-4z" fill="#ffd66b"/><path d="M29 15h4v4h-4z" fill="#3fb6b0"/><path d="M5 27h7v5H5zm23 0h7v5h-7z" fill="#8e2453"/>';
  icon.worldwords = icon.worlds;
  icon.graphilator = '<path d="M9 2h22v36H9z" fill="#ffa9c0"/><path d="M11 5h18v13H11z" fill="#3a1530"/><path d="M12 6h16v11H12z" fill="#e9f0dc"/><path d="M15 10h10v5H15z" fill="#b8365a"/><path d="M15 8h10v2H15z" fill="#ffa9c0"/><path d="M11 21h5v4h-5zm7 0h5v4h-5zm7 0h4v4h-4zm-14 6h5v4h-5zm7 0h5v4h-5zm-7 6h5v3h-5zm7 0h5v3h-5z" fill="#fff1ea"/><path d="M25 27h4v4h-4z" fill="#ffd66b"/><path d="M25 33h4v3h-4z" fill="#176b7c"/>';

  $('expand').addEventListener('click', () => grown(true));
  $('menuclose').addEventListener('click', () => actions.undo());
  $('keys').addEventListener('click', e => { const b = e.target.closest('[data-k]'); if (b) press(b.dataset.k); });
  $('apps').addEventListener('click', e => { const b = e.target.closest('[data-p]'); if (b && view) pickItem(b.dataset.p); });
  // Holding a direction repeats it.
  let held = 0, padHeld = null;
  const release = e => {
    if (e && e.type !== 'blur') { if (padHeld) world?.held.delete(padHeld); } // Only what a finger held: keys and mouse work together
    else { world?.held.clear(); keysDown.clear(); if (world) world.push.x = world.push.y = 0; }
    padHeld = null; clearInterval(held); clearTimeout(held); held = 0;
  };
  $('pad').addEventListener('pointerdown', e => {
    const b = e.target.closest('[data-k]');
    release(e);
    if (b && walking) { world.held.add(padHeld = b.dataset.k); return; }
    if (b) held = setTimeout(() => { held = setInterval(() => press(b.dataset.k), formulaic() ? 220 : 50); }, 350);
  });
  $('pad').addEventListener('contextmenu', e => e.preventDefault());
  for (const x of ['pointerup', 'pointercancel', 'blur']) addEventListener(x, release);

  // --- keys, a mouse and a controller. Whatever they do can be done with fingers too.
  const keysDown = new Set();
  function tread(x, y) { // Walking without turning, from -1 to 1
    if (!world || world.place && !world.place.walks) return;
    const far = Math.max(1, Math.hypot(x, y));
    world.push.x = x / far; world.push.y = y / far;
  }
  function glance(x, y) { // Turning one's head
    world.looked = performance.now();
    world.walker.turn -= x / world.zoom;
    world.walker.tilt = Math.min(1.2, Math.max(-1.2, world.walker.tilt + y / world.zoom));
  }
  function reach(x = land.clientWidth / 2, y = land.clientHeight / 2) { // Pushes what is there, or throws something at it
    if (developer.on) return developer.tap(x, y).then(did => { if (did) buzz('soft'); });
    if (throwing && world.place ? world.hurl(x, y) : world.poke(x, y)) buzz('soft');
  }
  const telescope = by => { world.zoom = Math.min(12, Math.max(1, world.zoom * by)); };
  let aimed = 0;
  function aim() { $('aim').hidden = false; clearTimeout(aimed); aimed = setTimeout(() => { $('aim').hidden = true; }, 4000); } // Without a finger, one has to see where the middle is
  function wander(way) { // From one button of the menu to the next that lies that way
    const all = [...document.querySelectorAll('#menu button')].filter(b => b.offsetParent && !b.disabled), from = all.includes(document.activeElement) ? document.activeElement : null;
    if (!from) return (all.find(b => b.closest('#apps')) ?? all[0])?.focus();
    const middle = b => { const r = b.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; }, [x, y] = middle(from), across = way === 'left' || way === 'right', sign = way === 'left' || way === 'up' ? -1 : 1;
    let best = null, least = 1e9;
    for (const b of all) {
      const [u, v] = middle(b), on = (across ? u - x : v - y) * sign, off = Math.abs(across ? v - y : u - x);
      if (on > 4 && on + off * 3 < least) least = on + off * 3, best = b;
    }
    best?.focus(); best?.scrollIntoView({ block: 'nearest' });
  }
  function helpWithKeys() {
    tell(walking ? ['WASDで歩く、マウスか矢印で見る、スペースで押す、Bで鉄球、ホイールで望遠、Escで終わる。', 'WASD walks, the mouse or arrows look, Space pushes or throws, B is the iron ball, the wheel is a telescope, Esc leaves.']
      : ['数字、x、z、+ * ^ ( )、Dで微分、Sで積分、Enterで描く、Mでメニュー、F1〜F5。', 'Numbers, x, z, + * ^ ( ), D for a derivative, S for an integral, Enter draws, M is the menu, and F1 to F5.']);
  }
  const STEPS = { KeyW: [0, -1], KeyS: [0, 1], KeyA: [-1, 0], KeyD: [1, 0] };
  const stride = () => { let x = 0, y = 0; for (const c of keysDown) x += STEPS[c][0], y += STEPS[c][1]; tread(x, y); };
  addEventListener('keydown', e => {
    if (e.ctrlKey || e.metaKey || e.altKey || !$('recipe').hidden || /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName)) return;
    if (e.key === '?') { e.preventDefault(); return helpWithKeys(); }
    if (menuOpen() && /^Arrow/.test(e.key)) { e.preventDefault(); return wander(e.key.slice(5).toLowerCase()); }
    if (walking && !menuOpen()) {
      if (STEPS[e.code]) { e.preventDefault(); keysDown.add(e.code); aim(); return stride(); }
      if (e.key === ' ' && !e.target.closest('button')) { e.preventDefault(); if (!e.repeat) aim(), reach(); return; }
      if (e.code === 'KeyB' && world.place && !developer.on) { if (!e.repeat) press('ball'); return; }
      if (e.key === '-' || e.key === '+' || e.key === '=') return press(e.key === '-' ? '−' : '+');
      if (e.key === 'Escape') { e.preventDefault(); return press('done'); }
    }
    const k = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Backspace: 'del', Delete: 'clear', Escape: 'undo', '-': 'flip', '*': '×', '^': 'pow', '(': 'par', ')': 'par', x: 'x', z: 'z', d: '∂', s: '∫', m: 'menu', PageUp: 'prev', PageDown: 'next' }[e.key.length === 1 ? e.key.toLowerCase() : e.key]
      ?? (/^[\d+]$/.test(e.key) ? e.key : /^F[1-5]$/.test(e.key) ? `f${e.key[1] - 1}` : e.key === 'Enter' && !e.target.closest('button') ? 'draw' : null);
    if (k) { e.preventDefault(); if (walking && /^(up|down|left|right)$/.test(k)) world.held.add(k); else press(k); }
  });
  addEventListener('keyup', e => { if (e.key.startsWith('Arrow')) world?.held.delete(e.key.slice(5).toLowerCase()); if (keysDown.delete(e.code) && world) stride(); });

  // A controller is only asked while there is one.
  let padding = 0, padUsed = 0, padWas = [], padStepped = false, padRests = 0;
  function rumble(kind) {
    if (performance.now() - padUsed > 5000) return;
    for (const p of navigator.getGamepads?.() ?? []) p?.vibrationActuator?.playEffect?.('dual-rumble', { duration: kind === 'no' ? 120 : 40, strongMagnitude: kind === 'no' ? 0.5 : 0.15, weakMagnitude: 0.3 })?.catch?.(() => {});
  }
  function askPad(now) {
    const p = [...navigator.getGamepads()].find(p => p?.connected);
    if (!p) { padding = 0; if (padStepped && world) tread(0, 0); padStepped = false; return; }
    const dt = Math.min(0.05, (now - (askPad.last ?? now)) / 1000);
    askPad.last = now;
    requestAnimationFrame(askPad);
    if (document.hidden || inFlight || !view) return;
    const soft = v => Math.abs(v ?? 0) < 0.16 ? 0 : Math.sign(v) * ((Math.abs(v) - 0.16) / 0.84) ** 1.5; // Sticks never rest quite in the middle
    const [lx, ly, rx, ry] = [0, 1, 2, 3].map(i => soft(p.axes[i])), down = i => p.buttons[i]?.pressed ?? false, squeeze = (p.buttons[7]?.value ?? 0) - (p.buttons[6]?.value ?? 0);
    const hit = i => down(i) && !padWas[i], out = walking && !menuOpen(), reading = !$('recipe').hidden, panel = !$('panel').hidden;
    if (lx || ly || rx || ry || squeeze || p.buttons.some(b => b.pressed)) padUsed = now;
    if (reading) { if (hit(1)) $('recipeclose').click(); }
    else if (panel) { if (hit(1)) $('panelno').click(); if (hit(0)) (document.activeElement?.closest?.('#panel') ? document.activeElement : $('panelok')).click(); }
    else {
      const ways = { up: 12, down: 13, left: 14, right: 15 };
      if (out) {
        if (lx || ly || padStepped) tread(lx, ly), padStepped = !!(lx || ly);
        if (rx || ry) glance(-rx * 2.6 * dt, -ry * 1.8 * dt);
        if (lx || ly || rx || ry) aim();
        if (squeeze) telescope(Math.exp(squeeze * 1.6 * dt));
        for (const [w, i] of Object.entries(ways)) if (hit(i)) world.held.add(w); else if (!down(i) && padWas[i]) world.held.delete(w);
        if (hit(0)) aim(), reach();
        if (hit(1)) press('done');
        if (hit(2) && world.place && !developer.on) press('ball');
      } else {
        if (rx || ry) { stop(); view.turn += rx * 2.4 * dt; view.tilt = Math.min(1.5, Math.max(0.06, view.tilt + ry * 1.6 * dt)); view.draw(); }
        if (squeeze) { stop(); zoom(Math.exp(squeeze * 1.6 * dt)); view.draw(); }
        const way = Object.keys(ways).find(w => down(ways[w])) ?? (Math.max(Math.abs(lx), Math.abs(ly)) < 0.4 ? null : Math.abs(lx) > Math.abs(ly) ? lx < 0 ? 'left' : 'right' : ly < 0 ? 'up' : 'down');
        if (!way) padRests = 0;
        else if (now >= padRests) { padRests = now + (padRests ? 130 : 380); if (menuOpen()) wander(way); else press(way); }
        if (hit(0)) { const b = document.activeElement; if (menuOpen() && b?.closest('#menu')) b.click(); else press('draw'); }
        if (hit(1)) { if (menuOpen()) $('menuclose').click(); else press('undo'); }
        if (hit(2)) press('f0');
      }
      if (hit(4)) press('prev');
      if (hit(5)) press('next');
      if (hit(3) || hit(9)) { press('menu'); if (menuOpen()) wander('down'); }
    }
    padWas = p.buttons.map(b => b.pressed);
  }
  const padComes = () => { if (!padding) { padding = 1; askPad.last = undefined; requestAnimationFrame(askPad); } };
  addEventListener('gamepadconnected', () => { padComes(); tell(['コントローラーがつながりました。Yでメニュー。', 'A controller is here. Y opens the menu.']); });
  if ([...(navigator.getGamepads?.() ?? [])].some(Boolean)) padComes();
  document.addEventListener('visibilitychange', () => { if (document.hidden) release(); });

  // --- touching the drawing
  const fingers = new Map(), canvas = $('gl');
  const spread = () => { const [a, b] = [...fingers.values()]; return Math.hypot(a.x - b.x, a.y - b.y); };
  let pinch = 0, tap = null, grabbed = null, holding = null, heldAt = null;
  $('formula').addEventListener('click', e => { if (inFlight) return; const hole = e.target.closest('[data-at]'), at = e.target.closest('[data-i]'), ed = formulaNow();
    buzz('soft');
    spoken = false;
    if (!at && !hole && !typed) { chosen = null; return labels(); }
    edit(hole ? { ...ed, at: +hole.dataset.at, sel: null } : at ? Editor.touch(ed, +at.dataset.i) : { ...ed, at: ed.text.length, sel: null });
  });
  // offsetX and offsetY are from the corner of the drawing itself, even if it lies on its side.
  canvas.addEventListener('pointerdown', e => {
    if (!view || inFlight) return;
    canvas.setPointerCapture(e.pointerId);
    if (!fingers.size && grabbed === null) {
      const what = workshop.grab(e.offsetX, e.offsetY) ? workshop : building() && shaving.grab(e.offsetX, e.offsetY) ? shaving : null; // A joint or the cube, and not the view
      if (what) { grabbed = e.pointerId; holding = what; heldAt = [e.offsetX, e.offsetY]; if (what === workshop) buzz('soft'); return; }
    }
    if (grabbed !== null) {
      if (holding !== shaving || !shaving.idle) return;
      shaving.leave(); // Two fingers, so they mean the view
      fingers.set(grabbed, { x: heldAt[0], y: heldAt[1] });
      grabbed = null;
    }
    fingers.set(e.pointerId, { x: e.offsetX, y: e.offsetY });
    stop();
    view.draw();
    if (fingers.size === 2) pinch = spread();
    tap = fingers.size === 1 && (building() || !setting && running?.id === state.program && running.about.taps) ? { x: e.offsetX, y: e.offsetY } : null;
  });
  canvas.addEventListener('pointermove', e => {
    if (grabbed === e.pointerId) { heldAt = [e.offsetX, e.offsetY]; return holding.drag(...heldAt); }
    const f = fingers.get(e.pointerId);
    if (!f) return;
    if (tap && Math.hypot(e.offsetX - tap.x, e.offsetY - tap.y) < 9) return; // Fingers are never quite still
    tap = null;
    const dx = e.offsetX - f.x, dy = e.offsetY - f.y;
    f.x = e.offsetX; f.y = e.offsetY;
    if (fingers.size === 2) { const now = spread(); if (pinch > 0) zoom(now / pinch); pinch = now; }
    else if (fingers.size === 1) { view.turn += dx * 0.009; view.tilt = Math.min(1.5, Math.max(0.06, view.tilt + dy * 0.008)); }
    view.draw();
  });
  for (const x of ['pointerup', 'pointercancel']) canvas.addEventListener(x, e => { if (grabbed === e.pointerId) { grabbed = null; return holding.drop(x === 'pointerup'); } if (tap && x === 'pointerup' && fingers.has(e.pointerId)) (building() ? shaving.put : fingerOn)(tap.x, tap.y); tap = null; fingers.delete(e.pointerId); pinch = fingers.size === 2 ? spread() : 0; });
  function zoom(by) { view.zoom = Math.min(8, Math.max(0.5, view.zoom * by)); }
  canvas.addEventListener('wheel', e => { if (!view) return; e.preventDefault(); stop(); zoom(Math.exp(-e.deltaY * 0.0015)); view.draw(); }, { passive: false });

  // Out in a game: the left thumb walks, and the right one looks around.
  const land = $('land'), fingersOnLand = new Map(), STICK = 52;
  // Holding the right button takes the mouse along, so that looking around never ends at the edge of the screen
  land.addEventListener('contextmenu', e => e.preventDefault());
  land.addEventListener('mousedown', e => { if (e.button === 2) { aim(); land.requestPointerLock?.()?.catch?.(() => {}); } });
  addEventListener('mouseup', e => { if (e.button === 2 && document.pointerLockElement) document.exitPointerLock(); });
  land.addEventListener('mousemove', e => { if (document.pointerLockElement === land && walking && Math.hypot(e.movementX, e.movementY) < 150) glance(-e.movementX * 0.003, -e.movementY * 0.003); });
  land.addEventListener('wheel', e => { if (!walking) return; e.preventDefault(); telescope(Math.exp(-e.deltaY * 0.0015)); }, { passive: false });
  land.addEventListener('pointerdown', e => {
    if (e.pointerType === 'mouse' && e.button === 2) return;
    land.setPointerCapture(e.pointerId);
    const walks = (!world.place || world.place.walks) && e.pointerType !== 'mouse' && e.offsetX < land.clientWidth * 0.45 && ![...fingersOnLand.values()].some(f => f.walks);
    fingersOnLand.set(e.pointerId, { walks, x: e.offsetX, y: e.offsetY, fromX: e.offsetX, fromY: e.offsetY, when: e.timeStamp });
    if (walks) { Object.assign($('stick').style, { left: `${e.offsetX}px`, top: `${e.offsetY}px` }); $('stick').hidden = false; $('knob').style.transform = ''; }
  });
  land.addEventListener('pointermove', e => {
    const f = fingersOnLand.get(e.pointerId);
    if (!f) return;
    const dx = e.offsetX - f.x, dy = e.offsetY - f.y;
    if (f.walks) {
      const far = Math.hypot(dx, dy), most = Math.min(1, STICK / Math.max(far, 1));
      $('knob').style.transform = `translate(${dx * most}px,${dy * most}px)`;
      const k = far < 7 ? 0 : most / STICK;
      world.push.x = dx * k; world.push.y = dy * k;
      return;
    }
    // Dragging pulls the view round, as if it were a photograph
    glance(dx * 0.005, dy * 0.005);
    f.x = e.offsetX; f.y = e.offsetY;
  });
  for (const x of ['pointerup', 'pointercancel']) land.addEventListener(x, e => {
    const tapped = fingersOnLand.get(e.pointerId);
    if (x === 'pointerup' && tapped && e.timeStamp - tapped.when < 300 && Math.hypot(e.offsetX - tapped.fromX, e.offsetY - tapped.fromY) < 12) reach(e.offsetX, e.offsetY);
    if (tapped?.walks) { world.push.x = world.push.y = 0; $('stick').hidden = true; }
    fingersOnLand.delete(e.pointerId);
  });

  // --- switching on
  const engineComing = Voxigen(), fontsReady = Promise.race([Promise.all(['500 16px "M PLUS Rounded 1c"', '800 16px "M PLUS Rounded 1c"', '16px DotGothic16'].map(f => document.fonts?.load(f, 'あA'))).catch(() => {}), new Promise(r => setTimeout(r, 1200))]);
  engineComing.catch(() => {}); // start() deals with it
  async function start(kept) {
    let saved = kept?.state;
    if (!saved) try { saved = JSON.parse(localStorage.getItem('graphilator')); } catch { /* nothing saved */ }
    restore(saved);
    restoreBench();
    arrange();
    document.documentElement.classList.toggle('lively', state.move === 1);
    const plays = () => state.move !== 2 && (state.intro || !still.matches);
    document.body.classList.toggle('arriving', plays());
    shine();
    switchOnShell();
    if (typeof kept?.typed === 'string') typed = kept.typed.replace(/[^\dxzSlog()[\]|+*^-]/g, '').slice(0, 400);
    caret = typed.length;
    try {
      labels();
      const v = makeView(canvas, lost => tell(lost ? ['画面が切れました。', 'The screen went out.'] : ['戻りました。', 'Back.']), ms => { took = ms; });
      if (!v) { document.body.classList.remove('arriving'); return tell(['WebGL 2 が必要です。', 'This needs WebGL 2.']); }
      const mark = name => performance.mark('graphilator: ' + name);
      engine = await engineComing;
      mark('engine');
      view = v;
      const modern = text => { if (!/\^(?!\()/.test(text)) return text; const r = algebra.run(text, 0); return r.said && r.said !== 3 ? r.text : ''; }; // Saved before exponents had brackets
      state.f = modern(state.f) || EXAMPLES[0];
      typed = modern(typed);
      caret = typed.length;
      if (building()) view.home();
      show(false, !building());
      if (building()) frameIt();
      if (!plays()) { if (!building()) show(true); }
      else {
        const rises = !building() && !flat() && !still.matches;
        if (rises) { view.cut = 1 / 128; view.draw(); } // Bare graph paper, until it has landed
        view.rough = true;
        mark('first picture');
        await fontsReady;
        mark('fonts');
        dress(true);
        await Promise.all([warmUp(), window.claude && uncovered()]);
        mark('ready');
        await arrive();
        view.rough = false;
        if (!rises) view.draw();
        if (rises) grow();
      }
      if (state.program === 'graph') { spoken = false; return labels(); }
      tell(greeting());
    } catch (error) {
      document.body.classList.remove('arriving');
      inFlight = false;
      console.error(error);
      tell(['起動できません。', `Couldn't start: ${error.message}`]);
    }
  }
  // For the app around the page: the phone's back button. Says whether there was somewhere to go back to.
  window.graphilator = { back() {
    if (inFlight) return true;
    if (!$('recipe').hidden) { closeRecipe(); return true; }
    if (workshop.busy) { workshop.panel.back(); return true; }
    if (menuOpen()) { upMenu(); return true; }
    if (walking) { leave(); return true; }
    if (big) { grown(false); return true; }
    if (setting) { actions.undo(); return true; }
    if (trying && trying === state.program) { openRecipe(trying); return true; }
    return false;
  } };

  const hot = window.claude?.hot;
  hot?.snapshot?.(() => ({ state, typed }));
  // Claude waits for whatever ready() is given before it takes its loading ring away, for up to
  // five seconds. start() waits for the ring, so it must not be handed over.
  if (hot?.ready) hot.ready(kept => { start(kept); }); else start(hot?.data);
}
