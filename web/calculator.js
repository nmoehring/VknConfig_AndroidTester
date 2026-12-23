// The calculator: its keys, its programs, and what it is prepared to say.
{
  const $ = id => document.getElementById(id);
  const still = matchMedia('(prefers-reduced-motion: reduce)');
  const hex = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16) / 255);
  const colors = list => Array.from({ length: 12 }, (_, i) => hex(list[i - 1] || '#ffffff'));

  // Every label is [Japanese, how it's read, English].
  const words = {
    menu: ['メニュー', 'menyū', 'menu'], undo: ['戻る', 'もどる', 'back'],
    home: ['全体', 'ぜんたい', 'whole'], words: ['言葉', 'ことば', 'words'],
    up: ['上', 'うえ', 'raise the cut'], down: ['下', 'した', 'lower the cut'],
    left: ['左', 'ひだり', 'turn left'], right: ['右', 'みぎ', 'turn right'],
    del: ['消す', 'けす', 'delete'], clear: ['全消', 'ぜんけし', 'clear'],
    prev: ['前', 'まえ', 'previous'], next: ['次', 'つぎ', 'next'], draw: ['描く', 'かく', 'draw']
  };

  // How it is drawn. The first choice of shape and see-through is the original.
  const settings = {
    shape: [['立方体', 'りっぽうたい', 'cubes'], ['切頂八面体', 'せっちょうはちめんたい', 'truncated octahedra', '八面体', 'octa'], ['菱形十二面体', 'りょうけいじゅうにめんたい', 'rhombic dodecahedra', '十二面体', 'dodeca'], ['球', 'きゅう', 'spheres'], ['形なし', 'かたちなし', 'no shape']],
    rays: [['光線 1', 'こうせん', '1 ray'], ['光線 9', 'こうせん', '9 rays'], ['角柱', 'かくちゅう', 'prism']],
    clear: [['不透明', 'ふとうめい', 'opaque'], ['透明', 'とうめい', 'see-through']]
  };

  // Walking through the land. Each choice is a name in world.js.
  const outside = {
    light: [['昼', 'ひる', 'day', 'day'], ['夕方', 'ゆうがた', 'evening', 'evening'], ['夜', 'よる', 'night', 'night']],
    fog: [['遠い', 'とおい', 'far', 'far'], ['近い', 'ちかい', 'near', 'near'], ['霧', 'きり', 'mist', 'mist']],
    motion: [['滑る', 'すべる', 'glide', 'glide'], ['止める', 'とめる', 'held', 'held'], ['60コマ', 'ろくじゅうこま', '60 fps', 'smooth']],
    detail: [['自然', 'しぜん', 'natural', 'natural'], ['8ビット', 'はちビット', '8-bit', 'blocky']]
  };

  // The three programs. rule() lists the numbers that decide the picture.
  const programs = {
    cake: {
      name: ['カオスケーキ', 'kaosu kēki', 'Chaos Cake'], short: ['ケーキ', 'kēki', 'cake'],
      height: 0.245, max: 255, palette: colors(['#f2a93b', '#ffd66b', '#b8365a', '#f0647a', '#176b7c', '#3fb6b0', '#fff1ea', '#ffa9c0', '#e8394f', '#cfdcf0']),
      // Cells that are off turn to jelly, so the cells that are on show in the round.
      jelly: [1, 0.03, 1, 0.03, 1, 0.03, 1, 0.05, 0.08, 1, 1, 1],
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
      height: 0.2, max: 1023, palette: colors(['#ffe08a', '#ffc05a', '#f58a5b', '#e85d75', '#b8478f', '#6f4aa8', '#2f7fa3']),
      jelly: Array(12).fill(0.05),
      presets: [686, 942, 614, 452, 4],
      soft: [], numbers: s => [s.code], build: s => engine._vox_crystal(s.code),
      get: s => s.code, set: (s, n) => { s.code = n; }
    },
    rule: {
      name: ['一次元', 'いちじげん', 'One dimension'], short: ['一次元', 'いちじげん', '1D rule'],
      height: 0.02, max: 255, palette: colors(['#fff1ea', '#f2a93b', '#f58a5b', '#e85d75', '#b8365a', '#6f4aa8', '#176b7c']),
      jelly: [1, 0.15, ...Array(10).fill(0.45)],
      presets: [30, 90, 110, 73, 150],
      soft: [], numbers: s => [s.rule], build: s => engine._vox_rule(s.rule),
      get: s => s.rule, set: (s, n) => { s.rule = n; }
    }
  };
  for (const p of [programs.crystal, programs.rule]) {
    p.soft = p.presets.map(n => [`${n}`, `${n}`, `${n}`]);
    p.press = (i, s) => { remember(); p.set(s, p.presets[i]); show(true); tell(drawn()); };
    p.on = s => p.presets.indexOf(p.get(s));
  }

  let state = { program: 'cake', english: false, top: 30, middle: 90, bottom: 170, layer: 0, eaten: 1, seed: 0, code: 686, rule: 30, shape: 0, rays: 1, clear: 0, light: 0, fog: 0, motion: 0, detail: 0 };
  let world = null, walking = false;
  let typed = '', setting = false, took = 0, past = [], engine = null, view = null, message = ['準備中です。', 'Getting ready.'];
  const numeric = ['top', 'middle', 'bottom', 'layer', 'eaten', 'seed', 'code', 'rule', 'shape', 'rays', 'clear', 'light', 'fog', 'motion', 'detail'];

  // --- remembering between visits, and across an update of the page
  function restore(saved) {
    if (!saved || !programs[saved.program]) return;
    const limits = { layer: 2, eaten: 4, seed: 99, code: 1023, shape: 4, rays: 2, clear: 1, light: 2, fog: 2, motion: 2, detail: 1 };
    for (const k of numeric) if (Number.isInteger(saved[k]) && saved[k] >= 0 && saved[k] <= (limits[k] ?? 255)) state[k] = saved[k];
    state.program = saved.program;
    state.english = !!saved.english;
  }
  function save() { try { localStorage.setItem('graphilator', JSON.stringify(state)); } catch { /* private mode */ } }
  function remember() { past.push(JSON.stringify(state)); if (past.length > 50) past.shift(); }

  // --- the screen
  const pick = label => label[state.english ? 1 : 0];
  const words3 = (label, ja, en) => [`${label[0]} ${ja}`, `${label[2]}: ${en}`];
  const program = () => programs[state.program];
  const drawn = () => { const n = program().get(state); return [`ルール ${n} を描きました。`, `Rule ${n}, drawn.`]; };
  function tell(m) { message = m; $('say').textContent = pick(m); }

  function labels() {
    const small = w => state.english ? w[2] : w[1];
    for (const b of document.querySelectorAll('[data-k]')) {
      const w = words[b.dataset.k];
      if (!w) continue;
      b.setAttribute('aria-label', `${w[0]}, ${w[2]}`);
      if (!b.closest('#pad')) { b.textContent = w[0]; b.append(Object.assign(document.createElement('small'), { textContent: small(w) })); }
    }
    const p = program();
    $('mode').textContent = state.english ? p.name[2] : p.name[0];
    $('rules').textContent = (walking ? programs.cake : p).numbers(state).join(' ');
    const on = setting || walking ? -1 : p.on(state);
    const soft = walking ? [...Object.keys(outside).map(k => outside[k][state[k]]), ['終わる', 'おわる', 'done']] : setting ? [...Object.keys(settings).map(k => { const w = settings[k][state[k]]; return [w[3] ?? w[0], w[1], w[4] ?? w[2]]; }), ['', '', ''], ['終わる', 'おわる', 'done']] : p.soft;
    $('soft').replaceChildren(...soft.map((w, i) => Object.assign(document.createElement('span'), { textContent: state.english ? w[2] : w[0], className: i === on ? 'on' : '' })));
    if (setting) $('mode').textContent = state.english ? 'Settings' : '設定';
    if (walking) $('mode').textContent = state.english ? 'World' : '世界';
    soft.forEach((w, i) => $(`f${i}`).setAttribute('aria-label', `F${i + 1}: ${w[0]}, ${w[2]}`));
    $('menuname').textContent = state.english ? 'Menu' : 'メニュー';
    for (const b of $('apps').children) {
      const q = programs[b.dataset.p] ?? { world: { short: ['世界', 'せかい', 'world'] }, settings: { short: ['設定', 'せってい', 'settings'] } }[b.dataset.p];
      b.querySelector('span').textContent = q.short[0];
      b.querySelector('small').textContent = small(q.short);
    }
    $('typed').textContent = typed && typed + '_';
    $('say').textContent = pick(message);
  }

  // Runs the rule in C++, then hands the tree to the GPU.
  function show(rise) {
    const p = program();
    p.build(state);
    const start = engine._vox_words() >> 2;
    view.height = p.height;
    view.setTree(engine.HEAPU32.slice(start, start + engine._vox_word_count()), engine._vox_levels(), p.palette, state.clear ? p.jelly : Array(12).fill(1));
    useSettings();
    if (rise) grow(); else stop();
    save();
    labels();
  }

  // --- settings
  function useSettings() { view.shape = state.shape; view.rays = [1, 3, 0][state.rays]; }
  function openSettings() { setting = true; typed = ''; openMenu(false); tell(['F1からF3で変えます。', 'F1 to F3 change these.']); labels(); }
  function change(i) {
    if (i > 2) { if (i === 4) { setting = false; tell(['設定しました。', 'Settings kept.']); } return; }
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
  function enter() {
    try { world ??= makeWorld($('land'), engine, report); } catch (error) { console.error(error); return tell(['世界を開けません。', `Couldn't open the world: ${error.message}`]); }
    if (!world) return tell(['WebGL 2 が必要です。', 'This needs WebGL 2.']);
    stop();
    setting = false;
    typed = '';
    walking = true;
    $('land').hidden = false;
    openMenu(false);
    useOutside();
    tell(['生地を焼いています。', 'Baking the ground.']);
    labels();
    setTimeout(() => { if (walking) world.start([state.top, state.middle, state.bottom, state.seed]); }, 30);
  }
  function leave() {
    if (!walking) return;
    walking = false;
    world.stop();
    $('land').hidden = true;
    tell(['ただいま。', 'Home again.']);
    labels();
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
    save();
  }

  // --- movement
  const poses = { cake: {}, crystal: { zoom: 1.3 }, rule: { tilt: 1.15, turn: Math.PI / 2 } };
  let moving = 0;
  function stop() { if (moving) { cancelAnimationFrame(moving); moving = 0; view.cut = 1; } }
  function grow() { // Builds the picture from the bottom up
    stop();
    const tall = { cake: 0.62, crystal: 0.5, rule: 0.05 }[state.program];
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
  const apps = ['cake', 'crystal', 'rule', 'world', 'settings'];
  const menuOpen = () => !$('menu').hidden;
  function openMenu(open) { $('menu').hidden = !open; }
  function run(name) { if (name === 'world') return enter(); leave(); if (name === 'settings') return openSettings(); setting = false; remember(); state.program = name; typed = ''; openMenu(false); view.home(poses[state.program]); show(true); tell(drawn()); if (name === 'cake') tell(['カオスケーキ', 'Chaos Cake']); }

  function step(by) {
    const p = program();
    remember();
    p.set(state, (p.get(state) + by + p.max + 1) % (p.max + 1));
    typed = '';
    show();
    tell(drawn());
  }

  function draw() {
    const p = program();
    if (!typed) { show(true); return tell(drawn()); }
    // What arithmetic does is still to be decided. For now, nothing is reduced to a value.
    if (/\D/.test(typed)) { const said = typed; typed = ''; labels(); return tell([`${said} は ${said} です。`, `${said} is ${said}.`]); }
    const n = Number(typed);
    typed = '';
    if (n > p.max) { labels(); return tell([`ルールは ${p.max} までです。`, `Rules go up to ${p.max}.`]); }
    remember();
    p.set(state, n);
    show(true);
    tell(drawn());
  }

  const actions = {
    menu: () => openMenu(!menuOpen()),
    undo() {
      if (menuOpen()) return openMenu(false);
      if (walking) return leave();
      if (setting) { setting = false; tell(['設定しました。', 'Settings kept.']); return labels(); }
      if (!past.length) return tell(['これ以上戻れません。', 'Nothing further back.']);
      const program = state.program, english = state.english;
      state = { ...JSON.parse(past.pop()), english };
      if (state.program !== program) view.home(poses[state.program]);
      typed = '';
      show();
      tell(['戻りました。', 'Back.']);
    },
    home() { stop(); view.home(poses[state.program]); tell(['全体です。', 'The whole of it.']); },
    words() { state.english = !state.english; save(); labels(); },
    up: () => cut(1 / 64), down: () => cut(-1 / 64),
    left: () => { stop(); view.turn += 0.13; view.draw(); }, right: () => { stop(); view.turn -= 0.13; view.draw(); },
    del() { typed = typed.slice(0, -1); labels(); }, clear() { typed = ''; labels(); tell(['消しました。', 'Cleared.']); },
    prev: () => step(-1), next: () => step(1), draw
  };
  function cut(by) {
    stop();
    const tall = { cake: 0.62, crystal: 0.5, rule: 0.04 }[state.program];
    view.cut = Math.min(1, Math.max(1 / 64, Math.min(view.cut, tall) + by));
    if (view.cut >= tall) view.cut = 1;
    view.draw();
    tell(view.cut === 1 ? ['全体です。', 'The whole of it.'] : [`断面 ${Math.round(view.cut * 128)}`, `Cut at ${Math.round(view.cut * 128)}`]);
  }

  function press(key) {
    if (!view) return;
    if (/^f\d$/.test(key)) { openMenu(false); typed = ''; if (walking) outsideKey(+key[1]); else if (setting) change(+key[1]); else program().press(+key[1], state); return labels(); }
    if (menuOpen() && /^[1-5]$/.test(key)) return run(apps[key - 1]);
    if (walking && !['menu', 'undo', 'words'].includes(key)) {
      if (key === 'draw') return outsideKey(5);
      if (key === '+' || key === '−') { world.zoom = Math.min(12, Math.max(1, world.zoom * (key === '+' ? 1.5 : 1 / 1.5))); quiet = performance.now() + 2500; return tell([`望遠鏡 ${world.zoom.toFixed(1)}倍`, `Telescope ×${world.zoom.toFixed(1)}`]); }
      if (key === 'home') { world.home(); return tell(['全体です。', 'Back to the cake.']); }
      if (!['up', 'down', 'left', 'right'].includes(key)) { quiet = performance.now() + 2500; tell(['今は歩いています。', 'You are out walking.']); }
      return;
    }
    if (/^[\d+−×÷]$/.test(key)) { if (typed.length < 12) typed += key; return labels(); }
    actions[key]?.();
  }

  const key = (k, kind, text) => `<button class="k ${kind}" data-k="${k}"${/^f/.test(k) ? ` id="${k}"` : ''}>${text ?? ''}</button>`;
  $('fkeys').innerHTML = [0, 1, 2, 3, 4].map(i => key(`f${i}`, 'f', `F${i + 1}`)).join('');
  $('numbers').innerHTML = [...'789'].map(n => key(n, 'num', n)).join('') + key('del', '') + key('clear', '')
    + [...'456'].map(n => key(n, 'num', n)).join('') + key('×', 'o', '×') + key('÷', 'o', '÷')
    + [...'123'].map(n => key(n, 'num', n)).join('') + key('+', 'o', '+') + key('−', 'o', '−')
    + key('0', 'num', '0') + key('prev', '') + key('next', '') + key('draw', 'go');
  document.querySelector('#numbers .go').style.gridColumn = 'span 2';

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
  $('apps').innerHTML = apps.map(p => `<button data-p="${p}"><svg viewBox="0 0 40 40" aria-hidden="true">${icon[p]}</svg><span></span><small></small></button>`).join('');

  $('keys').addEventListener('click', e => { const b = e.target.closest('[data-k]'); if (b) press(b.dataset.k); });
  $('apps').addEventListener('click', e => { const b = e.target.closest('[data-p]'); if (b && view) run(b.dataset.p); });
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
    const k = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Backspace: 'del', Delete: 'clear', Escape: 'undo', '-': '−', '*': '×', '/': '÷', m: 'menu' }[e.key]
      ?? (/^[\d+]$/.test(e.key) ? e.key : /^F[1-5]$/.test(e.key) ? `f${e.key[1] - 1}` : e.key === 'Enter' && !e.target.closest('button') ? 'draw' : null);
    if (k) { e.preventDefault(); if (walking && /^(up|down|left|right)$/.test(k)) world.held.add(k); else press(k); }
  });
  addEventListener('keyup', e => { if (e.key.startsWith('Arrow')) world?.held.delete(e.key.slice(5).toLowerCase()); });
  document.addEventListener('visibilitychange', () => { if (document.hidden) release(); });

  // --- touching the drawing
  const fingers = new Map(), canvas = $('gl');
  const spread = () => { const [a, b] = [...fingers.values()]; return Math.hypot(a.x - b.x, a.y - b.y); };
  let pinch = 0;
  canvas.addEventListener('pointerdown', e => { if (!view) return; canvas.setPointerCapture(e.pointerId); fingers.set(e.pointerId, { x: e.clientX, y: e.clientY }); stop(); view.draw(); if (fingers.size === 2) pinch = spread(); });
  canvas.addEventListener('pointermove', e => {
    const f = fingers.get(e.pointerId);
    if (!f) return;
    const dx = e.clientX - f.x, dy = e.clientY - f.y;
    f.x = e.clientX; f.y = e.clientY;
    if (fingers.size === 2) { const now = spread(); if (pinch > 0) zoom(now / pinch); pinch = now; }
    else if (fingers.size === 1) { view.turn += dx * 0.009; view.tilt = Math.min(1.5, Math.max(0.06, view.tilt + dy * 0.008)); }
    view.draw();
  });
  for (const x of ['pointerup', 'pointercancel']) canvas.addEventListener(x, e => { fingers.delete(e.pointerId); pinch = fingers.size === 2 ? spread() : 0; });
  function zoom(by) { view.zoom = Math.min(8, Math.max(0.5, view.zoom * by)); }
  canvas.addEventListener('wheel', e => { if (!view) return; e.preventDefault(); stop(); zoom(Math.exp(-e.deltaY * 0.0015)); view.draw(); }, { passive: false });

  const land = $('land');
  let look = null;
  land.addEventListener('pointerdown', e => { land.setPointerCapture(e.pointerId); look = { id: e.pointerId, x: e.clientX, y: e.clientY }; });
  land.addEventListener('pointermove', e => {
    if (look?.id !== e.pointerId) return;
    world.walker.turn -= (e.clientX - look.x) * 0.006 / world.zoom;
    world.walker.tilt = Math.min(1.2, Math.max(-1.2, world.walker.tilt + (e.clientY - look.y) * 0.005 / world.zoom));
    look.x = e.clientX; look.y = e.clientY;
  });
  for (const x of ['pointerup', 'pointercancel']) land.addEventListener(x, () => { look = null; });

  // --- switching on
  async function start(kept) {
    let saved = kept?.state;
    if (!saved) try { saved = JSON.parse(localStorage.getItem('graphilator')); } catch { /* nothing saved */ }
    restore(saved);
    if (typeof kept?.typed === 'string') typed = kept.typed.replace(/[^\d+−×÷]/g, '').slice(0, 12);
    labels();
    try {
      const v = makeView(canvas, lost => tell(lost ? ['画面が切れました。', 'The screen went out.'] : ['戻りました。', 'Back.']), ms => { took = ms; if (setting) timed(); });
      if (!v) return tell(['WebGL 2 が必要です。', 'This needs WebGL 2.']);
      engine = await Voxigen();
      view = v;
      view.home(poses[state.program]);
      show(true);
      tell(state.program === 'cake' ? ['カオスケーキ', 'Chaos Cake'] : drawn());
    } catch (error) {
      console.error(error);
      tell(['起動できません。', `Couldn't start: ${error.message}`]);
    }
  }
  const hot = window.claude?.hot;
  hot?.snapshot?.(() => ({ state, typed }));
  if (hot?.ready) hot.ready(start); else start(hot?.data);
}
