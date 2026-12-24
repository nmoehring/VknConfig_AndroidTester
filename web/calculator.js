// The calculator: its keys, its programs, and what it is prepared to say.
{
  const $ = id => document.getElementById(id);
  // Whether to keep things still: as the phone asks, unless the settings say otherwise (F5)
  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  const still = { get matches() { return state.move ? state.move === 2 : calm.matches; } };
  // Which materials turn to jelly when things are see-through, and how much they stop
  const jelly = clear => Array.from({ length: 32 }, (_, i) => clear[i] ?? 1);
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

  // How it is drawn. The first choice of shape and see-through is the original.
  const settings = {
    shape: [['立方体', 'りっぽうたい', 'cubes'], ['切頂八面体', 'せっちょうはちめんたい', 'truncated octahedra', '八面体', 'octa'], ['菱形十二面体', 'りょうけいじゅうにめんたい', 'rhombic dodecahedra', '十二面体', 'dodeca'], ['球', 'きゅう', 'spheres'], ['形なし', 'かたちなし', 'no shape']],
    rays: [['光線 1', 'こうせん', '1 ray'], ['光線 9', 'こうせん', '9 rays'], ['角柱', 'かくちゅう', 'prism']],
    clear: [['不透明', 'ふとうめい', 'opaque'], ['透明', 'とうめい', 'see-through']]
  };

  // Walking through the land. Each choice is a name in world.js.
  const outside = {
    light: [['昼', 'ひる', 'day', 'day'], ['夕焼け', 'ゆうやけ', 'red dusk', 'dusk'], ['宵', 'よい', 'purple', 'purple'], ['闇夜', 'やみよ', 'blue night', 'blue']],
    fog: [['遠い', 'とおい', 'far', 'far'], ['近い', 'ちかい', 'near', 'near'], ['霧', 'きり', 'mist', 'mist']],
    motion: [['滑る', 'すべる', 'glide', 'glide'], ['止める', 'とめる', 'held', 'held'], ['60コマ', 'ろくじゅうこま', '60 fps', 'smooth']],
    detail: [['自然', 'しぜん', 'natural', 'natural'], ['8ビット', 'はちビット', '8-bit', 'blocky']]
  };

  // The three programs. rule() lists the numbers that decide the picture.
  const programs = {
    cake: {
      name: ['カオスケーキ', 'kaosu kēki', 'Chaos Cake'], short: ['ケーキ', 'kēki', 'cake'],
      height: 0.245, max: 255, // Cells that are off turn to jelly, so the cells that are on show in the round.
      jelly: jelly({ 1: 0.03, 3: 0.03, 5: 0.03, 7: 0.05, 8: 0.08 }),
      soft: [['上段', 'じょうだん', 'top'], ['中段', 'ちゅうだん', 'middle'], ['下段', 'げだん', 'bottom'], ['食べる', 'たべる', 'eat'], ['種', 'たね', 'seed']],
      numbers: s => [s.top, s.middle, s.bottom],
      build: s => engine._vox_cake(s.top, s.middle, s.bottom, s.eaten, s.seed),
      press(i, s) {
        if (i < 3) { s.layer = i; return tell(words3(this.soft[i], `ルール ${this.numbers(s)[i]}`, `Rule ${this.numbers(s)[i]}`)); }
        remember();
        if (i === 3) { s.eaten = (s.eaten + 1) % 5; show(); tell([['お召し上がりください。', 'Please, have some.'], ['いただきます。', 'Thank you for the food.'], ['もう一切れ。', 'Another slice.'], ['最後の一切れです。', 'This is the last slice.'], ['ごちそうさまでした。', 'That was a feast.']][s.eaten]); }
        else { s.seed = (s.seed + 1) % 100; show(); tell(['種を変えました。', 'A different seed.']); }
      },
      on: s => s.layer, get: s => s[['top', 'middle', 'bottom'][s.layer]], set: (s, n) => { s[['top', 'middle', 'bottom'][s.layer]] = n; }
    },
    crystal: {
      name: ['結晶', 'けっしょう', 'Crystal'], short: ['結晶', 'けっしょう', 'crystal'],
      height: 0.2, max: 1023, jelly: jelly(crystal(0.05)),
      presets: [686, 942, 614, 452, 4],
      soft: [], numbers: s => [s.code], build: s => engine._vox_crystal(s.code),
      get: s => s.code, set: (s, n) => { s.code = n; }
    },
    rule: {
      name: ['一次元', 'いちじげん', 'One dimension'], short: ['一次元', 'いちじげん', '1D rule'],
      height: 0.02, max: 255, jelly: jelly({ 7: 0.15, ...crystal(0.45) }),
      presets: [30, 90, 110, 73, 150],
      soft: [], numbers: s => [s.rule], build: s => engine._vox_rule(s.rule),
      get: s => s.rule, set: (s, n) => { s.rule = n; }
    }
  };
  // Graphs. An expression is plain text, in the language of VoxAlgebra.hpp: brackets, exponents,
  // multiplication and addition. Nothing is taken away or divided, and nothing is worked out for you.
  const REACH = [2, 4, 8, 16, 32];
  const EXAMPLES = ['4^-1(x^2+z^2)', '8^-1(x^3+-3x*z^2)', 'x^2', '4(1+x^2+z^2)^-1', '3^-1x^3+-x', '(x^2+z^2)^(2^-1)', '2^x', 'x^-1', '2^-1x*z', '(16+-x^2+-z^2)^(2^-1)'];
  const algebra = { // Talks to the engine
    put(text) { const at = engine._vox_text(text.length); for (let i = 0; i < text.length; ++i) engine.HEAPU8[at + i] = text.charCodeAt(i); },
    get() { const at = engine._vox_text(-1); return String.fromCharCode(...engine.HEAPU8.subarray(at, at + engine._vox_text_length())); },
    run(text, how, by = 'x') { this.put(text); const said = engine._vox_algebra(how, by.charCodeAt(0)); return { said, text: this.get() }; },
    uses(text, v) { this.put(text); return !!engine._vox_uses(v.charCodeAt(0)); }
  };
  // The parts of an expression, each knowing where it starts and ends, so that they can be
  // touched. Unlike the engine, this accepts one that is only half typed.
  function parts(text) {
    let i = 0;
    const make = (k, s, kids = []) => ({ k, s, e: i, kids });
    const sum = () => { const s = i, all = [product()]; while (text[i] === '+') { ++i; all.push(product()); } return all.length > 1 ? make('sum', s, all) : all[0]; };
    const product = () => { const s = i, all = [power()]; while (i < text.length && !/[+)^]/.test(text[i])) { if (text[i] === '*') ++i; all.push(power()); } return all.length > 1 ? make('product', s, all) : all[0]; };
    const power = () => {
      const s = i;
      if (text[i] === '-') { ++i; const inside = power(); return make('neg', s, [inside]); }
      const base = atom();
      if (text[i] !== '^') return base;
      ++i;
      const up = power();
      return make('pow', s, [base, up]);
    };
    const atom = () => {
      const s = i;
      if (/\d/.test(text[i])) { while (/\d/.test(text[i])) ++i; return make('number', s); }
      if (/[xz]/.test(text[i])) { ++i; return make('letter', s); }
      const k = text[i] === '(' ? 'group' : text.startsWith('log(', i) ? 'log' : text[i] === 'S' ? 'integral' : 'hole';
      if (k === 'hole') { if (i < text.length && !/[+*)^]/.test(text[i])) ++i; return make(k, s); }
      i += { group: 1, log: 4, integral: 3 }[k];
      const inside = sum();
      if (text[i] === ')') ++i;
      return make(k, s, [inside]);
    };
    const all = sum();
    return all.e < text.length ? { k: 'sum', s: 0, e: text.length, kids: [all] } : all;
  }
  // From the smallest part that has a place in it, out to the whole. What is directly inside
  // brackets counts as the brackets.
  function around(text, at) {
    const path = [];
    for (let n = parts(text); n; n = n.kids.find(k => k.s <= at && at < k.e)) path.unshift(n);
    return path.filter((n, i) => n.e > n.s && path[i + 1]?.k !== 'group');
  }
  const lineage = (text, s, e) => { const path = []; for (let n = parts(text); n; n = n.kids.find(k => k.s <= s && e <= k.e && k.e > k.s)) { path.unshift(n); if (n.s === s && n.e === e && !n.kids.some(k => k.s === s && k.e === e)) break; } return path[0]?.s === s && path[0].e === e ? path : null; };

  // Turns one part into its inverse, whatever that is where it stands: something added becomes
  // its negative, something multiplied goes to the power -1, a power becomes a root, and an
  // integral becomes a derivative. Doing it twice changes it back.
  function flipped(text, path) {
    let [n, up] = path, at = 0;
    if (up?.k === 'pow' && up.kids[0] === n) { n = up; up = path[++at + 1]; } // What is raised goes with its power
    if (up?.k === 'neg' && path[at + 2]?.k !== 'product') { n = up; up = path[++at + 1]; }
    const t = text.slice(n.s, n.e), of = k => text.slice(k.s, k.e);
    const put = (r, kind, from = n) => ({ text: text.slice(0, from.s) + r + text.slice(from.e), s: from.s, e: from.s + r.length, kind });
    if (n.k === 'integral') { const { said, text: r } = algebra.run(of(n.kids[0]), 1, text[n.s + 1]); return said && said !== 3 ? put(up && !/^([\dxz]+|\(.*\))$/.test(r) ? `(${r})` : r, 'derivative') : null; }
    if (up?.k === 'pow') { // It is the exponent
      if (t === '-1') return put(of(up.kids[0]), 'power', up);
      const inside = n.k === 'group' && n.kids[0].k === 'pow' && of(n.kids[0].kids[1]) === '-1' ? n.kids[0].kids[0] : null;
      return put(inside ? of(inside) : `(${t}^-1)`, 'power');
    }
    if (up?.k === 'product' || up?.k === 'neg') {
      const turn = m => {
        if (m.k === 'neg') return '-' + turn(m.kids[0]);
        if (m.k !== 'pow') return of(m) + '^-1';
        const [base, e] = m.kids.map(of);
        return e === '-1' ? base : base + '^' + (e[0] === '-' ? e.slice(1) : '-' + e);
      };
      return put(turn(n), 'product');
    }
    if (t[0] === '-') { const bare = n.k === 'neg' && n.kids[0].k === 'group' && of(n.kids[0]).endsWith(')') ? of(n.kids[0].kids[0]) : t.slice(1); return put(up?.k === 'sum' || !up ? bare : t.slice(1), 'sum'); }
    return put('-' + (n.k === 'sum' ? `(${t})` : t), 'sum');
  }

  // As people write it. Exponents go up where they belong, without their brackets. Every
  // character remembers its place, so that it can be touched.
  function written(text, chosen, caret = -1) {
    let placed = false;
    const endOf = i => { // Where the exponent that starts here ends
      if (text[i] === '-') ++i;
      const n = /^(\d+|log\(|S[xz]?\(?|\(|.)?/.exec(text.slice(i))[0];
      let k = i + n.length;
      if (n.endsWith('(')) for (let deep = 1; deep && k < text.length; ++k) deep += text[k] === '(' ? 1 : text[k] === ')' ? -1 : 0;
      return text[k] === '^' ? endOf(k + 1) : k;
    };
    const closes = (i, end) => { let deep = 0; for (let k = i; k < end; ++k) { deep += text[k] === '(' ? 1 : text[k] === ')' ? -1 : 0; if (!deep) return k === end - 1; } return true; };
    const letter = (to, i, show) => { const e = document.createElement('span'); e.textContent = show; e.dataset.i = i; if (chosen && i >= chosen[0] && i < chosen[1]) e.className = 'chosen'; to.append(e); };
    const mark = to => { placed = true; to.append(Object.assign(document.createElement('b'), { className: 'caret' })); };
    const fill = (to, i, end) => {
      while (i < end) {
        if (i === caret && !placed) mark(to);
        const c = text[i];
        if (c === '^') {
          const up = document.createElement('sup'), stop = Math.min(end, endOf(i + 1));
          const bare = text[i + 1] === '(' && closes(i + 1, stop), last = bare && text[stop - 1] === ')' && stop - i > 2;
          if (stop === i + 1) { if (caret === stop) mark(up); up.append('\u25a1'); } else fill(up, i + 1 + bare, stop - last);
          to.append(up);
          i = stop;
        } else if (c === 'S') { letter(to, i, '∫'); i += 2; to.lastChild.after(''); const v = text[i - 1]; let k = i, deep = 0; do { deep += text[k] === '(' ? 1 : text[k] === ')' ? -1 : 0; ++k; } while (deep && k < end); fill(to, i, k); letter(to, i - 2, `d${v}`); i = k; }
        else { letter(to, i, { '*': '×', '-': '−' }[c] ?? c); ++i; }
      }
      if (caret === end && !placed) mark(to);
    };
    const out = document.createDocumentFragment();
    fill(out, 0, text.length);
    return out;
  }
  const UP = { '-': '⁻', x: 'ˣ', z: 'ᶻ' };
  const inLine = text => text.replace(/\^(-?(?:\d+|[xz]))/g, (_, n) => [...n].map(c => UP[c] ?? '⁰¹²³⁴⁵⁶⁷⁸⁹'[c]).join('')).replaceAll('*', '×').replaceAll('-', '−'); // For names, which have no raised letters
  programs.graph = {
    name: ['グラフ', 'gurafu', 'Graph'], short: ['グラフ', 'gurafu', 'graph'], height: 0.57, jelly: jelly({ ...crystal(0.07) }),
    get soft() { const r = REACH[state.reach]; return [state.by ? ['z で', 'ぜっと', 'by z'] : ['x で', 'えっくす', 'by x'], [`±${r}`, '', `±${r}`], state.filled ? ['中まで', 'なかまで', 'filled'] : ['面', 'めん', 'surface'], ['例', 'れい', 'example'], ['+C', 'ていすう', '+C']]; },
    on: () => -1, numbers: () => [], get: () => 0, set() {},
    build(s) { algebra.put(s.f); if (!engine._vox_graph(REACH[s.reach], s.filled)) { s.f = EXAMPLES[0]; algebra.put(s.f); engine._vox_graph(REACH[s.reach], s.filled); } },
    press(i, s) {
      if (i === 0) { s.by ^= 1; keep(); return tell(s.by ? ['z で微分、積分します。', 'Derivatives and integrals go by z.'] : ['x で微分、積分します。', 'Derivatives and integrals go by x.']); }
      remember();
      if (i === 1) { s.reach = (s.reach + 1) % REACH.length; show(); tell([`−${REACH[s.reach]} から ${REACH[s.reach]} まで。`, `From −${REACH[s.reach]} to ${REACH[s.reach]}.`]); }
      if (i === 2) { s.filled ^= 1; show(); tell(s.filled ? ['y = 0 まで詰めました。', 'Filled in to y = 0.'] : ['表面だけです。', 'Only the surface.']); }
      if (i === 3) graphOf(EXAMPLES[(EXAMPLES.indexOf(s.f) + 1) % EXAMPLES.length], ['例です。', 'An example.'], true);
      if (i === 4) { const r = algebra.run(`${s.f}+1`, 0); if (r.said === 1 || r.said === 2) graphOf(r.text, ['C は何でもいいので、1 上げました。', 'C could be anything, so up by 1.'], true); }
    }
  };
  function graphPose() { // One in x alone is seen from the front, and a surface from a corner
    const flat = !algebra.uses(state.f, 'z');
    return flat ? { turn: Math.PI / 2 - 0.3, tilt: 0.2, zoom: 0.98 } : { turn: Math.PI / 2 - 0.62, tilt: 0.5, zoom: 0.8 };
  }
  // Shows a new graph. If the view fitted the old one, it may need to move.
  function graphOf(text, said, remembered) {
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
    tell(said);
  }
  function change2(how) { // The derivative, 1, or the integral, 2, of what is typed or of what is drawn
    const by = state.by ? 'z' : 'x', from = typed && !/^\d+$/.test(typed) || state.program !== 'graph' && typed ? typed : state.f;
    if (state.program !== 'graph' && !typed) return run('graph');
    const { said, text } = algebra.run(from, how, by);
    if (!said) { buzz('no'); return tell(['まだ式になっていません。', "That isn't an expression yet."]); }
    if (said === 3) { buzz('no'); return tell(['数が大きすぎます。', 'The numbers got too big.']); }
    graphOf(text, how === 1 ? [`${by} で微分しました。`, `The derivative, by ${by}.`] : said === 2 ? ['式では書けない積分ですが、描けます。', 'No formula, but it can be drawn.'] : [`${by} で積分しました。+C`, `The integral, by ${by}. +C`]);
    lastRewrite = { how, from };
  }

  // The creator. It edits the tree in Voxigen's memory, so build() only puts one there.
  const TOOLS = [['置く', 'おく', 'add'], ['削る', 'けずる', 'take'], ['塗る', 'ぬる', 'paint']];
  const NAMES = ['', ['蜂蜜', 'honey'], ['檸檬', 'lemon'], ['木苺', 'raspberry'], ['苺', 'strawberry'], ['深緑', 'deep teal'], ['薄荷', 'mint'], ['生クリーム', 'cream'], ['桃色', 'pink icing'], ['種', 'seed red'], ['皿', 'plate blue'], ['墨', 'ink'], ['抹茶', 'matcha'], ['チョコ', 'chocolate'], ['石', 'stone'], ['紙', 'paper'],
    ['結晶 1', 'crystal 1'], ['結晶 2', 'crystal 2'], ['結晶 3', 'crystal 3'], ['結晶 4', 'crystal 4'], ['結晶 5', 'crystal 5'], ['結晶 6', 'crystal 6'], ['結晶 7', 'crystal 7']];
  const bench = { words: null, levels: 5, id: null, name: null, roots: [], saved: true, sure: false };
  const maker = { tool: 0, brush: 1, count: 0, mirror: 0, material: 9, morph: 'grow', seed: 1 };
  const COUNTS = [1, 3, 10, 30];
  // The blocks to start from: which one, and how many times the voxels double up to its box
  const STARTS = {
    cell: [0, 5, ['細胞', 'さいぼう', 'one cell']], cube: [1, 5, ['立方', 'りっぽう', 'cube']], slab: [2, 5, ['板', 'いた', 'slab']], ball: [3, 5, ['球', 'きゅう', 'ball']],
    column: [4, 5, ['柱', 'はしら', 'column']], whole: [5, 5, ['塊', 'かたまり', 'full block']], bigslab: [2, 6, ['大きな板', 'いた', 'big slab']], bigwhole: [5, 6, ['大きな塊', 'かたまり', 'big block']]
  };
  const MORPHS = { swell: [0, ['膨らむ', 'ふくらむ', 'swell']], thin: [1, ['痩せる', 'やせる', 'thin']], round: [2, ['丸める', 'まるめる', 'round']], crumble: [3, ['崩す', 'くずす', 'crumble']], grow: [4, ['育てる', 'そだてる', 'grow']] };
  programs.make = {
    name: ['作る', 'つくる', 'Create'], short: ['作る', 'つくる', 'create'], height: 0.3, jelly: jelly({ ...crystal(0.12), 7: 0.12, 8: 0.12 }),
    get soft() { const n = 1 << maker.brush, c = COUNTS[maker.count]; return [TOOLS[maker.tool], [`${n}³`, '', `${n}³`], [`${c} 個`, '', `×${c}`], ['変形', 'へんけい', 'morph'], ['新しい', 'あたらしい', 'new']]; },
    on: () => -1, numbers: () => [], get: () => 0, set() {},
    build() {
      if (!bench.words || !load(bench)) { engine._vox_start(5, 0, 9); bench.levels = 5; }
      bench.roots = [];
    },
    press(i) {
      if (i === 0) maker.tool = (maker.tool + 1) % 3;
      if (i === 1) maker.brush = (maker.brush + 1) % 5;
      if (i === 2) maker.count = (maker.count + 1) % COUNTS.length;
      if (i === 3) openMenu(true, 'morphs');
      if (i === 4) openMenu(true, 'starts');
    }
  };
  function load({ words, levels }) { engine.HEAPU32.set(words, engine._vox_incoming(words.length) >> 2); return engine._vox_load(levels); }
  function readOut() { const at = engine._vox_words() >> 2; return engine.HEAPU32.slice(at, at + engine._vox_word_count()); }
  const colorOf = i => { const c = engine._vox_color(i); return c < 0 ? '#ffffff' : '#' + c.toString(16).padStart(6, '0'); };
  const palette = () => Array.from({ length: 32 }, (_, i) => { const c = Math.max(0, engine._vox_color(i)); return [c >> 16, c >> 8 & 255, c & 255].map(v => v / 255); });

  // After an edit: show it, and keep a copy in this browser in case the page closes.
  function edited(before) {
    if (before !== undefined) { bench.roots.push(before); if (bench.roots.length > 200) bench.roots.shift(); }
    bench.words = readOut();
    bench.saved = bench.sure = false;
    view.setTree(bench.words, engine._vox_levels(), palette(), state.clear ? programs.make.jelly : jelly({}));
    keepBench();
  }
  let benchTimer = 0;
  function keepBench() { clearTimeout(benchTimer); benchTimer = setTimeout(writeBench, 400); }
  addEventListener('pagehide', () => { if (benchTimer) writeBench(); });
  function writeBench() {
    benchTimer = 0;
    try { localStorage.setItem('graphilator-bench', JSON.stringify({ levels: engine && state.program === 'make' ? engine._vox_levels() : bench.levels, id: bench.id, name: bench.name, saved: bench.saved, words: bench.words.length < 60000 ? Array.from(bench.words) : null })); } catch { /* full or private */ }
  }
  function restoreBench() {
    try {
      const b = JSON.parse(localStorage.getItem('graphilator-bench'));
      if (Array.isArray(b?.words) && Number.isInteger(b.levels)) Object.assign(bench, { words: Uint32Array.from(b.words), levels: b.levels, id: typeof b.id === 'string' ? b.id : null, name: typeof b.name === 'string' ? b.name : null, saved: !!b.saved });
    } catch { /* nothing there */ }
  }
  function touch(x, y) {
    const before = engine._vox_root();
    const n = engine._vox_touch(...view.ray(x, y), maker.tool, 1 << maker.brush, COUNTS[maker.count], maker.material, maker.mirror, maker.seed++);
    if (n) { edited(before); buzz('soft'); }
    else (buzz('no'), tell)(maker.tool ? ['何もありません。', 'Nothing there.'] : ['ここには置けません。', "It doesn't fit there."]);
  }
  function morph(name) { // Once for each press, so it can be taken as far as wanted
    maker.morph = name;
    const [how, words_] = MORPHS[name], before = engine._vox_root(), n = engine._vox_morph(how, maker.seed++);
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
    const [block, levels] = STARTS[name], same = engine._vox_levels() === levels, before = engine._vox_root();
    if (!same && !certain()) { $('menuname').textContent = pick(message); return; } // The menu hides the usual line
    engine._vox_start(levels, block, maker.material);
    Object.assign(bench, { id: null, name: null, levels });
    if (!same) bench.roots = [];
    openMenu(false);
    edited(same ? before : undefined);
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
  function choose(i) { maker.material = (i - 1 + 22) % 22 + 1; tell([NAMES[maker.material][0], NAMES[maker.material][1]]); labels(); }

  // --- the shelf
  const shelf = makeShelf(() => { if (menuOpen() && menuPage === 'shelf') drawMenu(); });
  let saving = false;
  async function save() {
    if (saving) return;
    saving = true;
    const p = program();
    const count = shelf.items.filter(t => /^作品 \d+$/.test(t.name)).reduce((m, t) => Math.max(m, +t.name.slice(3)), 0) + 1;
    const making = building();
    const id = making && bench.id ? bench.id : Date.now().toString(36) + Math.floor(Math.random() * 1e6).toString(36);
    const name = making ? bench.name ?? `作品 ${count}` : state.program === 'graph' ? `y = ${inLine(state.f)}`.slice(0, 40) : `${p.short[0]} ${p.numbers(state).join(' ')}`;
    const small = Object.assign(document.createElement('canvas'), { width: 88, height: 88 }), from = $('gl'), side = Math.min(from.width, from.height);
    small.getContext('2d').drawImage(from, (from.width - side) / 2, (from.height - side) / 2, side, side, 0, 0, 88, 88);
    try {
      const kept = await shelf.save({ id, name, levels: engine._vox_levels(), words: readOut(), picture: small.toDataURL('image/jpeg', 0.75) });
      if (making) { Object.assign(bench, { id, name, saved: true }); keepBench(); labels(); }
      tell(kept ? [`「${name}」を棚に置きました。`, `“${name}” is on the shelf.`] : [`「${name}」をこの端末に保存しました。`, `“${name}” is saved on this device.`]);
    } catch (error) {
      console.error(error);
      tell(['大きすぎて保存できません。', 'Too big to save.']);
    }
    saving = false;
  }
  async function open(id) {
    if (!certain()) { const said = message; openMenu(false); tell(said); return; }
    try {
      let next;
      if (id === 'graphilator') { engine._vox_graphilator(); next = { words: readOut(), levels: 7, id: null, name: null }; }
      else { const item = shelf.items.find(t => t.id === id); next = { words: await shelf.unpack(item), levels: item.levels, id, name: item.name }; }
      if (!load(next)) throw new Error('damaged');
      Object.assign(bench, next, { saved: true, sure: false });
      run('make');
      if (id === 'graphilator') { view.home({ turn: 1.15, tilt: 0.3, zoom: 0.95 }); view.height = 0.47; view.draw(); }
      keepBench();
      tell(id === 'graphilator' ? ['グラフィレーター、全部ボクセル。', 'The Graphilator, all voxels.'] : [next.name, next.name]);
    } catch (error) { console.error(error); openMenu(false); tell(['開けません。', "It can't be opened."]); }
  }
  let doomed = false;
  function throwAway() {
    if (!bench.id) return tell(['棚にありません。', "This isn't on the shelf."]);
    if (!doomed) { doomed = true; setTimeout(() => { doomed = false; }, 4000); return tell([`もう一度押すと「${bench.name}」を捨てます。`, `Press again to throw away “${bench.name}”.`]); }
    doomed = false;
    shelf.remove(bench.id).catch(() => {});
    bench.id = bench.name = null;
    bench.saved = false;
    labels();
    tell(['棚から捨てました。', 'Gone from the shelf.']);
  }

  for (const p of [programs.crystal, programs.rule]) {
    p.soft = p.presets.map(n => [`${n}`, `${n}`, `${n}`]);
    p.press = (i, s) => { remember(); p.set(s, p.presets[i]); show(true); tell(drawn()); };
    p.on = s => p.presets.indexOf(p.get(s));
  }

  let state = { program: 'cake', english: false, top: 30, middle: 90, bottom: 170, layer: 0, eaten: 1, seed: 0, code: 686, rule: 30, shape: 0, rays: 1, clear: 0, light: 0, fog: 0, motion: 0, detail: 0, buzz: 1, move: 0, intro: 0, f: EXAMPLES[0], by: 0, reach: 1, filled: 0 }; // intro: asked for, even where the phone wants less motion
  let world = null, walking = false, big = false; // Whether a game, or the creator, has the whole window
  const building = () => state.program === 'make' && !walking && !!view; // Not until there is something to build with
  let caret = 0, chosen = null, lastRewrite = null; // Where typing goes, which part is chosen, and the last ∂ or ∫
  let typed = '', setting = false, took = 0, past = [], engine = null, view = null, message = ['準備中です。', 'Getting ready.'];
  const numeric = ['top', 'middle', 'bottom', 'layer', 'eaten', 'seed', 'code', 'rule', 'shape', 'rays', 'clear', 'light', 'fog', 'motion', 'detail', 'buzz', 'move', 'intro', 'by', 'reach', 'filled'];

  // --- remembering between visits, and across an update of the page
  function restore(saved) {
    if (!saved || !programs[saved.program]) return;
    const limits = { layer: 2, eaten: 4, seed: 99, code: 1023, shape: 4, rays: 2, clear: 1, light: 3, fog: 2, motion: 2, detail: 1, buzz: 1, move: 2, intro: 1, by: 1, reach: 4, filled: 1 };
    for (const k of numeric) if (Number.isInteger(saved[k]) && saved[k] >= 0 && saved[k] <= (limits[k] ?? 255)) state[k] = saved[k];
    if (saved.intro === undefined) state.intro = 1; // From before there was a choice, when it was asked for
    if (typeof saved.f === 'string' && /^[\dxzSlog()+*^-]{1,2000}$/.test(saved.f)) state.f = saved.f;
    state.program = saved.program;
    state.english = !!saved.english;
  }
  function keep() { try { localStorage.setItem('graphilator', JSON.stringify(state)); } catch { /* private mode */ } }
  function remember() { past.push(JSON.stringify(state)); if (past.length > 50) past.shift(); }

  // --- the screen
  const pick = label => label[state.english ? 1 : 0];
  const words3 = (label, ja, en) => [`${label[0]} ${ja}`, `${label[2]}: ${en}`];
  const program = () => programs[state.program];
  const drawn = () => { if (state.program === 'graph') return ['描きました。', 'Drawn.']; const n = program().get(state); return [`ルール ${n} を描きました。`, `Rule ${n}, drawn.`]; };
  function tell(m) { message = m; $('say').textContent = pick(m); }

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
    $('rules').textContent = (walking ? programs.cake : p).numbers(state).join(' ');
    if (building()) $('rules').append(...(maker.mirror ? [Object.assign(document.createElement('span'), { textContent: state.english ? 'mirror' : '左右' })] : []), Object.assign(document.createElement('span'), { textContent: `${maker.material} `, className: 'chip' }), Object.assign(document.createElement('i'), { style: `background:${colorOf(maker.material)}` }));
    const on = setting || walking ? -1 : p.on(state);
    const soft = walking ? [...Object.keys(outside).map(k => outside[k][state[k]]), ['終わる', 'おわる', 'done']] : setting ? [...Object.keys(settings).map(k => { const w = settings[k][state[k]]; return [w[3] ?? w[0], w[1], w[4] ?? w[2]]; }), state.buzz ? ['振動', 'しんどう', 'buzz on'] : ['静か', 'しずか', 'buzz off'], still.matches ? ['静止', 'せいし', 'still'] : ['動く', 'うごく', 'motion']] : p.soft;
    $('soft').replaceChildren(...soft.map((w, i) => Object.assign(document.createElement('button'), { textContent: state.english ? w[2] : w[0], className: i === on ? 'on' : '', tabIndex: walking || big ? 0 : -1, disabled: !w[0], onclick: () => press(`f${i}`) })));
    $('soft').toggleAttribute('inert', !walking && !big);
    $('expand').hidden = !building() || big;
    drawTools();
    if (setting) $('mode').textContent = state.english ? 'Settings' : '設定';
    if (walking) $('mode').textContent = state.english ? 'World' : '世界';
    soft.forEach((w, i) => $(`f${i}`).setAttribute('aria-label', `F${i + 1}: ${w[0]}, ${w[2]}`));
    if (menuOpen()) drawMenu();
    // An expression is written large across the top. A rule's number is small, in the corner.
    const algebraic = typed && (state.program === 'graph' || !/^\d+$/.test(typed));
    $('typed').textContent = typed && !algebraic ? typed + '_' : '';
    const formula = $('formula'), shows = !walking && !setting && (algebraic || (state.program === 'graph' && engine));
    formula.hidden = !shows;
    if (shows) { formula.replaceChildren('y = ', written(algebraic ? typed : state.f, chosen, algebraic && !chosen ? caret : -1)); formula.classList.toggle('typing', !!algebraic); if (algebraic && caret === typed.length) formula.scrollTop = formula.scrollHeight; }
    $('say').textContent = pick(message);
    dress();
  }

  // The buttons of a full window. They belong to what is being done, not to the calculator.
  const extras = {
    turn: ['横', 'よこ', 'turn'], done: ['終わる', 'おわる', 'done'], undo: ['戻る', 'もどる', 'undo'], save: ['保存', 'ほぞん', 'save'],
    draw: ['計測', 'けいそく', 'measure'], 'par': ['左右', 'さゆう', 'mirror'], '−': ['−', '', '−'], '+': ['+', '', '+'], del: ['捨てる', 'すてる', 'discard']
  };
  function drawTools() {
    const upright = innerHeight > innerWidth; // Turning the phone does the same as the button
    const names = walking ? ['draw', '−', '+', ...(upright ? ['turn'] : []), 'done'] : big ? ['undo', 'save', 'par', ...(bench.id ? ['del'] : []), ...(upright ? ['turn'] : []), 'done'] : [];
    $('tools').replaceChildren(...names.map(n => { const b = Object.assign(document.createElement('button'), { textContent: n === 'done' ? '' : extras[n][state.english ? 2 : 0], className: n === 'par' && maker.mirror ? 'on' : '', onclick: () => press(n) }); if (n === 'done') b.innerHTML = '<svg viewBox="0 0 20 20" aria-hidden="true"><path d="M6 2h2v6H2V6h4zm6 0h2v4h4v2h-6zM2 12h6v6H6v-4H2zm10 0h6v2h-4v4h-2z"/></svg>'; b.setAttribute('aria-label', n === 'done' ? '全画面を終わる, leave full screen' : `${extras[n][0]}, ${extras[n][2]}`); return b; }));
    if (!big) return $('paints').replaceChildren();
    if ($('paints').children.length !== 22) $('paints').replaceChildren(...NAMES.slice(1).map((n, i) => { const b = Object.assign(document.createElement('button'), { onclick: () => choose(i + 1) }); b.style.background = colorOf(i + 1); b.setAttribute('aria-label', `${n[0]}, ${n[1]}`); return b; }));
    [...$('paints').children].forEach((b, i) => b.classList.toggle('on', i + 1 === maker.material));
  }

  // Runs the rule in C++, then hands the tree to the GPU.
  function show(rise) {
    const p = program();
    p.build(state);
    const start = engine._vox_words() >> 2;
    view.height = p.height;
    view.setTree(engine.HEAPU32.slice(start, start + engine._vox_word_count()), engine._vox_levels(), palette(), state.clear ? p.jelly : jelly({}));
    useSettings();
    if (rise && !building()) grow(); else stop();
    keep();
    labels();
  }

  // --- settings
  function useSettings() { view.shape = state.shape; view.rays = [1, 3, 0][state.rays]; }
  function openSettings() { setting = true; typed = ''; openMenu(false); tell(['F1からF5で変えます。「戻る」で終わり。', 'F1 to F5. Back when done.']); labels(); }
  function change(i) {
    if (i === 3) { state.buzz ^= 1; keep(); buzz('key'); return tell(state.buzz ? ['ボタンが少し震えます。', 'Buttons give a small tick.'] : ['震えません。', 'Buttons stay still.']); }
    if (i === 4) {
      state.move = still.matches ? 1 : 2;
      keep();
      document.documentElement.classList.toggle('lively', !still.matches);
      if (still.matches) return tell(['動きを減らします。', 'Things keep still.']);
      tell(['動きます。', 'Things move.']);
      return void arrive();
    }
    const k = Object.keys(settings)[i];
    remember();
    state[k] = (state[k] + 1) % settings[k].length;
    show();
    timed();
  }
  // Says what is on, and how long the still picture took. Only while the settings are open.
  function timed() {
    const time = took ? ` ${took < 10 ? took.toFixed(1) : Math.round(took)} ms` : '';
    const now = Object.keys(settings).map(k => settings[k][state[k]]);
    tell([now.map(w => w[0].replace(' ', '')).join('・') + time, now.map(w => w[2]).join(', ') + time]);
  }

  // --- the land
  // --- how the buttons feel
  // A short tick for a key, a softer one for a button on the screen, two for something that can't
  // be done. A few thousandths of a second each. It only works where the phone and app allow it.
  const FEEL = { key: 12, soft: 8, no: [10, 45, 10] };
  function buzz(kind) { if (state.buzz) try { navigator.vibrate?.(FEEL[kind]); } catch { /* not allowed here */ } }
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
  function arrange() {
    const W = innerWidth, H = innerHeight, full = walking || big, phone = W > H && H < 560;
    angle = !full && phone ? (screen.orientation?.angle === 270 ? 90 : -90) : full && turned && H > W ? 90 : 0;
    const [w, h] = angle ? [H, W] : [W, H];
    Object.assign($('stage').style, { width: `${w}px`, height: `${h}px`, transform: angle === 90 ? `translate(${W}px,0) rotate(90deg)` : angle ? `translate(0,${H}px) rotate(-90deg)` : '' });
    document.body.classList.toggle('wide', full && w > h);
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
    const stage = $('stage'), key = [stage.clientWidth, stage.clientHeight, angle, state.english, devicePixelRatio].join();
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
      if (!open) { dress(true); }
      view?.draw();
    }
  }
  let tiltAt = null;
  main.addEventListener('pointerdown', e => { // Take hold of the body, not of a key, to turn it a little
    if (!shell || walking || big || inFlight || e.target.closest('#lcd, button')) return;
    main.setPointerCapture(e.pointerId);
    tiltAt = [e.pointerId, ...unturn(e.clientX, e.clientY)];
  });
  main.addEventListener('pointermove', e => {
    if (tiltAt?.[0] !== e.pointerId) return;
    const [x, y] = unturn(e.clientX, e.clientY);
    if (!tiltAt[3] && Math.hypot(x - tiltAt[1], y - tiltAt[2]) < 8) return;
    tiltAt[3] = true;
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

  const frames = n => new Promise(done => { const f = () => n-- > 0 ? requestAnimationFrame(f) : done(); f(); });
  // The creator works inside the calculator, with all its keys, or fills the window.
  async function grown(open) {
    if (inFlight || big === open || !building()) return;
    openMenu(false);
    big = open;
    turned = false;
    arrange();
    await fly(open);
  }
  async function enter() {
    if (inFlight) return;
    try { world ??= makeWorld($('land'), engine, report); } catch (error) { console.error(error); return tell(['世界を開けません。', `Couldn't open the world: ${error.message}`]); }
    if (!world) return tell(['WebGL 2 が必要です。', 'This needs WebGL 2.']);
    stop();
    setting = false; typed = ''; turned = false;
    openMenu(false);
    useOutside();
    tell(['生地を焼いています。', 'Baking the ground.']);
    // Whatever is on the shelf stands in the world. Until there is something, the Graphilator does.
    const made = [];
    for (const t of shelf.items.slice(0, 12)) try { made.push({ id: t.id, levels: t.levels, words: await shelf.unpack(t) }); } catch { /* a damaged one stays home */ }
    if (!made.length) {
      const kept = readOut(), levels = engine._vox_levels();
      engine._vox_graphilator();
      made.push({ id: 'graphilator', levels: 7, words: readOut() });
      load({ words: kept, levels });
      bench.roots = [];
    }
    await frames(2);
    walking = true;
    $('land').hidden = false;
    document.body.classList.add('playing');
    world.start([state.top, state.middle, state.bottom, state.seed], made);
    labels();
    await fly(true);
  }
  async function leave() {
    if (!walking || inFlight) return;
    fingersOnLand.clear();
    $('stick').hidden = true;
    walking = false;
    turned = false;
    arrange();
    await fly(false);
    world.stop();
    $('land').hidden = true;
    tell(['ただいま。', 'Home again.']);
    labels();
    view.draw();
  }
  function useOutside() { for (const k in outside) world[k] = outside[k][state[k]][3]; }
  let quiet = 0;
  function report(r) {
    if (!walking || performance.now() < quiet) return;
    const sharp = r.sharp < 1 ? ` ${Math.round(r.sharp * 100)}%` : '';
    tell([`${Math.round(r.fps)} fps${sharp}・三角 ${r.triangles.toLocaleString('en')}`, `${Math.round(r.fps)} fps${sharp}, ${r.triangles.toLocaleString('en')} triangles`]);
  }
  function outsideKey(i) {
    if (i === 4) return leave();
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
  const poses = { cake: {}, crystal: { zoom: 1.3 }, rule: { tilt: 1.15, turn: Math.PI / 2 }, make: {}, get graph() { return graphPose(); } };
  let moving = 0;
  function stop() { if (moving) { cancelAnimationFrame(moving); moving = 0; view.cut = 1; } }
  function grow() { // Builds the picture from the bottom up
    stop();
    const tall = { cake: 0.62, crystal: 0.5, rule: 0.05, graph: 1 }[state.program];
    if (still.matches || state.program === 'rule') { view.cut = 1; return view.draw(); }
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
    main: { name: ['メニュー', 'Menu'], items: ['cake', 'crystal', 'rule', 'graph', 'make', 'shelf', 'games', 'settings'] },
    games: { name: ['遊ぶ', 'Games'], items: ['world'] },
    starts: { name: ['どの塊から始めますか', 'Start from which block?'], items: Object.keys(STARTS) },
    morphs: { name: ['変形', 'Morph'], items: Object.keys(MORPHS) },
    shelf: { name: ['棚', 'Shelf'], get items() { return [...shelf.items.map(t => t.id), 'graphilator']; } }
  };
  const places = {
    shelf: ['棚', 'たな', 'shelf'], games: ['遊ぶ', 'あそぶ', 'games'], settings: ['設定', 'せってい', 'settings'],
    world: ['世界', 'せかい', 'world'], graphilator: ['この電卓', 'このでんたく', 'this calculator']
  };
  for (const k in STARTS) places[k] = STARTS[k][2];
  for (const k in MORPHS) places[k] = MORPHS[k][1];
  let menuPage = 'main';
  const menuOpen = () => !$('menu').hidden;
  function openMenu(open, page = 'main') { $('menu').hidden = !open; if (open) { menuPage = page; drawMenu(); } }
  function drawMenu() {
    const page = pages[menuPage];
    $('menuname').textContent = page.name[+state.english];
    $('apps').replaceChildren(...page.items.map(name => {
      const b = document.createElement('button'), made = menuPage === 'shelf' && shelf.items.find(t => t.id === name);
      const w = made ? [made.name, '', made.name] : (menuPage === 'main' && programs[name]?.short) || places[name];
      b.dataset.p = name;
      if (made?.picture) b.append(Object.assign(new Image(), { src: made.picture, alt: '' }));
      else b.innerHTML = `<svg viewBox="0 0 40 40" aria-hidden="true">${icon[name] ?? icon.make}</svg>`;
      b.append(Object.assign(document.createElement('span'), { textContent: w[0] }));
      if (!made) b.append(Object.assign(document.createElement('small'), { textContent: state.english ? w[2] : w[1] }));
      return b;
    }));
  }
  function pickItem(name) {
    if (menuPage === 'shelf') return open(name);
    if (menuPage === 'starts') return begin(name);
    if (menuPage === 'morphs') { openMenu(false); return morph(name); }
    if (name === 'shelf' || name === 'games') return openMenu(true, name);
    run(name);
  }
  function run(name) {
    chosen = lastRewrite = null;
    caret = 0;
    if (name === 'world') return enter();
    if (name === 'settings') return openSettings();
    setting = false;
    remember();
    state.program = name;
    typed = '';
    openMenu(false);
    view.home(poses[state.program]);
    show(true);
    if (name === 'make') frameIt();
    tell(name === 'cake' ? ['カオスケーキ', 'Chaos Cake'] : name === 'graph' ? ['式を打って「描く」。', 'Type something, then draw.'] : name === 'make' ? ['触ると置けます。引くと回ります。', 'Tap to build. Drag to turn.'] : drawn());
  }

  function step(by) {
    const p = program();
    if (state.program === 'graph') return p.press(1, state);
    remember();
    p.set(state, (p.get(state) + by + p.max + 1) % (p.max + 1));
    typed = '';
    show();
    tell(drawn());
  }

  function draw() {
    const p = program();
    if (!typed) { show(true); return tell(drawn()); }
    if (state.program === 'graph' || /\D/.test(typed)) {
      const { said } = algebra.run(typed, 0), text = typed;
      if (!said) { buzz('no'); return tell(['まだ式になっていません。', "That isn't an expression yet."]); }
      const still_ = !/[xz]/.test(text);
      if (still_) { algebra.put(text); const high = Math.abs(engine._vox_at(0, 0)), fits = REACH.findIndex(r => high < r * 0.8); if (fits > state.reach || high * 8 < REACH[state.reach]) { remember(); state.reach = fits < 0 ? REACH.length - 1 : fits; } } // Nothing is worked out. 2+2 is 2+2, and that is where it is drawn.
      return graphOf(text, still_ && /[+*^]/.test(text) ? [`${inLine(text)} は ${inLine(text)} です。`, `${inLine(text)} is ${inLine(text)}.`] : ['描きました。項に触れます。', 'Drawn. Touch a term to pick it.']);
    }
    const n = Number(typed);
    typed = '';
    if (n > p.max) { labels(); return tell([`ルールは ${p.max} までです。`, `Rules go up to ${p.max}.`]); }
    remember();
    p.set(state, n);
    show(true);
    tell(drawn());
  }

  const actions = {
    menu: () => { if (!walking && !big) openMenu(!menuOpen()); },
    done: () => big ? grown(false) : leave(),
    turn() { turned = !turned; arrange(); labels(); view.draw(); },
    save,
    undo() {
      if (menuOpen()) return openMenu(menuPage !== 'main' && !building());
      if (walking) return leave();
      if (setting) { setting = false; tell(['設定しました。', 'Settings kept.']); return labels(); }
      if (state.program === 'make' && bench.roots.length) { engine._vox_restore(bench.roots.pop()); edited(); return tell(['戻りました。', 'Back.']); }
      if (state.program === 'make') return tell(['これ以上戻れません。', 'Nothing further back.']);
      if (!past.length) return tell(['これ以上戻れません。', 'Nothing further back.']);
      const program = state.program, english = state.english;
      state = { ...JSON.parse(past.pop()), english };
      if (state.program !== program) view.home(poses[state.program]);
      typed = '';
      chosen = lastRewrite = null;
      show();
      tell(['戻りました。', 'Back.']);
    },
    home() { stop(); if (building()) frameIt(); else view.home(poses[state.program]); tell(['全体です。', 'The whole of it.']); },
    words() { state.english = !state.english; keep(); labels(); },
    up: () => cut(1 / 64), down: () => cut(-1 / 64),
    left: () => { stop(); view.turn += 0.13; view.draw(); }, right: () => { stop(); view.turn -= 0.13; view.draw(); },
    del() { rubOut(); labels(); }, clear() { typed = ''; caret = 0; chosen = null; labels(); tell(['消しました。', 'Cleared.']); },
    prev: () => step(-1), next: () => step(1), draw
  };
  function cut(by) {
    stop();
    const tall = { cake: 0.62, crystal: 0.5, rule: 0.04, graph: 1 }[state.program];
    view.cut = Math.min(1, Math.max(1 / 64, Math.min(view.cut, tall) + by));
    if (view.cut >= tall) view.cut = 1;
    view.draw();
    tell(view.cut === 1 ? ['全体です。', 'The whole of it.'] : [`断面 ${Math.round(view.cut * 128)}`, `Cut at ${Math.round(view.cut * 128)}`]);
  }

  // Adds what a key stands for where the caret is, if it can go there. If a part is chosen,
  // numbers and letters take its place, and + × and powers go on after it.
  function type(key) {
    if (typed.length > 90) return false;
    let before = typed.slice(0, caret), after = typed.slice(caret);
    if (chosen) {
      const text = typed || state.f, [from, to] = chosen, part = text.slice(from, to), replaces = /^([\dxz]|par)$/.test(key);
      const k = lineage(text, from, to)?.[0].k;
      before = text.slice(0, from) + (replaces ? '' : key === 'pow' && /^(sum|product|neg|pow)$/.test(k) ? `(${part})` : part);
      after = text.slice(to);
    }
    const last = before.at(-1) ?? '', ended = /[\dxz)]/.test(last);
    if (/^[\dxz]$/.test(key)) before += last === ')' && /\d/.test(key) || /[xz]/.test(last) && /\d/.test(key) ? '*' + key : key;
    else if (key === '+' || key === '×' || key === 'pow') { if (!ended) return false; before += { '+': '+', '×': '*', pow: '^' }[key]; }
    else { // Closes a bracket if there is one to close and something in it
      const open = before.split('(').length - before.split(')').length;
      before += open > 0 && ended && !after ? ')' : '(';
    }
    typed = before + after;
    caret = before.length;
    chosen = null;
    return true;
  }
  function rubOut() {
    if (chosen) { const text = typed || state.f; typed = text.slice(0, chosen[0]) + text.slice(chosen[1]); caret = chosen[0]; chosen = null; return; }
    if (!typed && state.program === 'graph') { typed = state.f; caret = typed.length; return; }
    const before = typed.slice(0, caret).replace(/(log\(|S[xz]\(|.)$/, '');
    typed = before + typed.slice(caret);
    caret = before.length;
  }
  // Touching the formula chooses the smallest part there. Touching it again takes in more.
  function choosePart(at) {
    const text = typed || state.f;
    if (at === null) { chosen = null; if (typed) caret = typed.length; return labels(); }
    const path = around(text, at), now = chosen ? path.findIndex(n => n.s === chosen[0] && n.e === chosen[1]) : -1;
    const n = path[now + 1];
    chosen = n ? [n.s, n.e] : null; // Past the whole of it, nothing
    tell(chosen ? ['「反転」で逆にします。', 'Flip turns it into its inverse.'] : message);
    labels();
  }
  const FLIPS = {
    sum: ['足し算の逆。', 'The inverse of adding: a negative.'], product: ['掛け算の逆、−1 乗。', 'The inverse of times: to the −1.'],
    power: ['べき乗の逆、根。', 'The inverse of a power: a root.'], derivative: ['積分の逆、微分。', 'The inverse of ∫: a derivative.']
  };
  function flip() {
    if (!chosen && !typed && state.program !== 'graph') return run('graph');
    if (!chosen && !typed && lastRewrite) { // Straight after a derivative or an integral, it is the other one
      const { how, from } = lastRewrite, f = state.f;
      state.f = from;
      change2(3 - how);
      if (state.f === from) state.f = f;
      return;
    }
    const text = typed || state.f;
    let path;
    if (chosen) path = lineage(text, ...chosen);
    else if (typed) { // The last thing typed
      if (caret && /[\dxz)]/.test(typed[caret - 1])) path = around(typed, caret - 1);
      else if (!caret || /[+(^-]/.test(typed[caret - 1])) { // Nothing there yet, so only its sign
        if (typed[caret - 1] === '-') { typed = typed.slice(0, caret - 1) + typed.slice(caret); --caret; }
        else { typed = typed.slice(0, caret) + '-' + typed.slice(caret); ++caret; }
        return labels();
      }
    } else path = [parts(text)];
    const r = path && path[0].k !== 'hole' && flipped(text, path);
    if (!r) { buzz('no'); return tell(['そこは反転できません。', "That can't be flipped."]); }
    if (typed) { const tail = typed.length - Math.max(caret, r.s); typed = r.text; caret = chosen ? typed.length : Math.max(r.e, typed.length - Math.max(0, tail)); if (chosen) chosen = [r.s, r.e]; tell(FLIPS[r.kind]); return labels(); }
    const keepChosen = chosen && [r.s, r.e];
    graphOf(r.text, FLIPS[r.kind]);
    chosen = keepChosen && lineage(state.f, ...keepChosen) ? keepChosen : null;
    labels();
  }

  function press(key) {
    if (!view || inFlight) return;
    if (/^f\d$/.test(key) && !walking && !big) { const b = $('soft').children[key[1]]; if (b) springBack(b); }
    if (/^f\d$/.test(key)) { const sub_ = menuOpen() && menuPage; openMenu(false);
      if (building() && ((key === 'f3' && sub_ === 'morphs') || (key === 'f4' && sub_ === 'starts'))) return; // The same key closes it
      typed = ''; if (walking) outsideKey(+key[1]); else if (setting) change(+key[1]); else program().press(+key[1], state); return labels(); }
    if (menuOpen() && /^[1-9]$/.test(key)) { const name = pages[menuPage].items[key - 1]; if (name) pickItem(name); return; }
    if (walking && !['menu', 'undo', 'words', 'turn', 'done'].includes(key)) {
      if (key === 'draw') return outsideKey(5);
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
    if (key === '∂' || key === '∫') return change2(key === '∂' ? 1 : 2);
    if (key === 'flip') return flip();
    if (/^([\dxz+×]|pow|par)$/.test(key)) { caret = Math.min(caret, typed.length); if (!type(key)) buzz('no'); return labels(); }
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
  icon.shelf = '<path d="M3 17h34v3H3zm0 17h34v3H3z" fill="#6b4030"/><path d="M6 8h9v9H6z" fill="#ffa9c0"/><path d="M20 5h7v12h-7z" fill="#3fb6b0"/><path d="M30 11h5v6h-5z" fill="#f2a93b"/><path d="M9 25h12v9H9z" fill="#b8365a"/><path d="M26 23h8v11h-8z" fill="#ffd66b"/>';
  icon.games = '<path d="M5 13h30v14H5z" fill="#8e2453"/><path d="M9 18h8v3H9zm2.500-2.500h3v8h-3z" fill="#fff1ea"/><path d="M24 20h4v4h-4z" fill="#ffd66b"/><path d="M29 15h4v4h-4z" fill="#3fb6b0"/><path d="M5 27h7v5H5zm23 0h7v5h-7z" fill="#8e2453"/>';
  icon.graphilator = '<path d="M9 2h22v36H9z" fill="#ffa9c0"/><path d="M11 5h18v13H11z" fill="#3a1530"/><path d="M12 6h16v11H12z" fill="#e9f0dc"/><path d="M15 10h10v5H15z" fill="#b8365a"/><path d="M15 8h10v2H15z" fill="#ffa9c0"/><path d="M11 21h5v4h-5zm7 0h5v4h-5zm7 0h4v4h-4zm-14 6h5v4h-5zm7 0h5v4h-5zm-7 6h5v3h-5zm7 0h5v3h-5z" fill="#fff1ea"/><path d="M25 27h4v4h-4z" fill="#ffd66b"/><path d="M25 33h4v3h-4z" fill="#176b7c"/>';

  $('expand').addEventListener('click', () => grown(true));
  $('menuclose').addEventListener('click', () => actions.undo());
  $('keys').addEventListener('click', e => { const b = e.target.closest('[data-k]'); if (b) press(b.dataset.k); });
  $('apps').addEventListener('click', e => { const b = e.target.closest('[data-p]'); if (b && view) pickItem(b.dataset.p); });
  // Holding a direction repeats it.
  let held = 0;
  const release = () => { world?.held.clear(); clearInterval(held); clearTimeout(held); held = 0; };
  $('pad').addEventListener('pointerdown', e => {
    const b = e.target.closest('[data-k]');
    release();
    if (b && walking) { world.held.add(b.dataset.k); return; }
    if (b) held = setTimeout(() => { held = setInterval(() => press(b.dataset.k), 50); }, 350);
  });
  $('pad').addEventListener('contextmenu', e => e.preventDefault());
  for (const x of ['pointerup', 'pointercancel', 'blur']) addEventListener(x, release);

  addEventListener('keydown', e => {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const k = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Backspace: 'del', Delete: 'clear', Escape: 'undo', '-': 'flip', '*': '×', '^': 'pow', '(': 'par', ')': 'par', x: 'x', z: 'z', d: '∂', s: '∫', m: 'menu' }[e.key]
      ?? (/^[\d+]$/.test(e.key) ? e.key : /^F[1-5]$/.test(e.key) ? `f${e.key[1] - 1}` : e.key === 'Enter' && !e.target.closest('button') ? 'draw' : null);
    if (k) { e.preventDefault(); if (walking && /^(up|down|left|right)$/.test(k)) world.held.add(k); else press(k); }
  });
  addEventListener('keyup', e => { if (e.key.startsWith('Arrow')) world?.held.delete(e.key.slice(5).toLowerCase()); });
  document.addEventListener('visibilitychange', () => { if (document.hidden) release(); });

  // --- touching the drawing
  const fingers = new Map(), canvas = $('gl');
  const spread = () => { const [a, b] = [...fingers.values()]; return Math.hypot(a.x - b.x, a.y - b.y); };
  let pinch = 0, tap = null;
  $('formula').addEventListener('click', e => { if (inFlight) return; const at = e.target.closest('[data-i]'); buzz('soft'); choosePart(at ? +at.dataset.i : null); });
  // offsetX and offsetY are from the corner of the drawing itself, even if it lies on its side.
  canvas.addEventListener('pointerdown', e => {
    if (!view || inFlight) return;
    canvas.setPointerCapture(e.pointerId);
    fingers.set(e.pointerId, { x: e.offsetX, y: e.offsetY });
    stop();
    view.draw();
    if (fingers.size === 2) pinch = spread();
    tap = fingers.size === 1 && building() ? { x: e.offsetX, y: e.offsetY } : null;
  });
  canvas.addEventListener('pointermove', e => {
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
  for (const x of ['pointerup', 'pointercancel']) canvas.addEventListener(x, e => { if (tap && x === 'pointerup' && fingers.has(e.pointerId)) touch(tap.x, tap.y); tap = null; fingers.delete(e.pointerId); pinch = fingers.size === 2 ? spread() : 0; });
  function zoom(by) { view.zoom = Math.min(8, Math.max(0.5, view.zoom * by)); }
  canvas.addEventListener('wheel', e => { if (!view) return; e.preventDefault(); stop(); zoom(Math.exp(-e.deltaY * 0.0015)); view.draw(); }, { passive: false });

  // Out in a game: the left thumb walks, and the right one looks around.
  const land = $('land'), fingersOnLand = new Map(), STICK = 52;
  land.addEventListener('pointerdown', e => {
    land.setPointerCapture(e.pointerId);
    const walks = e.pointerType !== 'mouse' && e.offsetX < land.clientWidth * 0.45 && ![...fingersOnLand.values()].some(f => f.walks);
    fingersOnLand.set(e.pointerId, { walks, x: e.offsetX, y: e.offsetY });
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
    world.walker.turn -= dx * 0.005 / world.zoom;
    world.walker.tilt = Math.min(1.2, Math.max(-1.2, world.walker.tilt + dy * 0.005 / world.zoom));
    f.x = e.offsetX; f.y = e.offsetY;
  });
  for (const x of ['pointerup', 'pointercancel']) land.addEventListener(x, e => {
    if (fingersOnLand.get(e.pointerId)?.walks) { world.push.x = world.push.y = 0; $('stick').hidden = true; }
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
    if (plays()) document.body.classList.add('arriving');
    switchOnShell();
    if (typeof kept?.typed === 'string') typed = kept.typed.replace(/[^\dxz+*^()-]/g, '').slice(0, 90);
    caret = typed.length;
    try {
      labels();
      const v = makeView(canvas, lost => tell(lost ? ['画面が切れました。', 'The screen went out.'] : ['戻りました。', 'Back.']), ms => { took = ms; if (setting) timed(); });
      if (!v) { document.body.classList.remove('arriving'); return tell(['WebGL 2 が必要です。', 'This needs WebGL 2.']); }
      const mark = name => performance.mark('graphilator: ' + name);
      engine = await engineComing;
      mark('engine');
      view = v;
      view.home(poses[state.program]);
      show(false);
      if (building()) frameIt();
      if (!plays()) { if (!building()) show(true); }
      else {
        const rises = !building() && state.program !== 'rule' && !still.matches;
        if (rises) { view.cut = 1 / 128; view.draw(); } // Bare graph paper, until it has landed
        view.rough = true;
        mark('first picture');
        await fontsReady;
        mark('fonts');
        dress(true);
        await Promise.all([warmUp(), uncovered()]);
        mark('ready');
        await arrive();
        view.rough = false;
        if (!rises) view.draw();
        if (rises) grow();
      }
      tell(state.program === 'cake' ? ['カオスケーキ', 'Chaos Cake'] : state.program === 'graph' ? ['式を打って「描く」。', 'Type something, then draw.'] : state.program === 'make' ? ['触ると置けます。引くと回ります。', 'Tap to build. Drag to turn.'] : drawn());
    } catch (error) {
      document.body.classList.remove('arriving');
      inFlight = false;
      console.error(error);
      tell(['起動できません。', `Couldn't start: ${error.message}`]);
    }
  }
  const hot = window.claude?.hot;
  hot?.snapshot?.(() => ({ state, typed }));
  // Claude waits for whatever ready() is given before it takes its loading ring away, for up to
  // five seconds. start() waits for the ring, so it must not be handed over.
  if (hot?.ready) hot.ready(kept => { start(kept); }); else start(hot?.data);
}
