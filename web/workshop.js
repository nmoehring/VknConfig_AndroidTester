// The tools that work on a whole model: growing parts with sliders, importing, cutting, joining,
// pieces and joints, automata, and finding words. All the work is done by the engine
// (VoxWorkshop.hpp). Here is what is on the screen: one panel, with a model that changes while you slide.
//
// host is what the calculator lends: engine, bench, and a few of its functions.

// The sliders written in a recipe: slider steps 12 3:40   # What it is called
const Sliders = {
  find: text => [...text.matchAll(/^([ \t]*slider[ \t]+([a-z_]\w*)[ \t]+)(-?\d+)([ \t]+(-?\d+)[ \t]*:[ \t]*(-?\d+))([^\n#]*)(?:#[ \t]*([^\n]*))?/gmi)]
    .map(m => ({ k: m[2].toLowerCase(), name: m[8]?.trim() || m[2], value: +m[3], from: +m[5], to: +m[6], at: m.index + m[1].length, long: m[3].length })).filter(s => s.to > s.from),
  set(text, k, value) { const s = Sliders.find(text).find(s => s.k === k); return s ? text.slice(0, s.at) + value + text.slice(s.at + s.long) : text; }
};

// A slider that doesn't mind being touched on the way to somewhere else: it only moves when it is dragged sideways, from where it is, and never jumps to
// a finger. Dragging up or down goes on scrolling whatever it lies in. Keys work as they always do.
function gentle(input) {
  const hold = Object.assign(document.createElement('span'), { className: 'gentle' });
  let from = null;
  const span = () => +input.max - +input.min, wide = () => Math.max(40, input.clientWidth - 18);
  hold.addEventListener('pointerdown', e => { if (e.button) return; from = { x: e.clientX, y: e.clientY, was: +input.value, id: e.pointerId, moves: false }; });
  hold.addEventListener('pointermove', e => {
    if (!from || e.pointerId !== from.id) return;
    const dx = e.clientX - from.x, dy = e.clientY - from.y;
    if (!from.moves) {
      if (Math.abs(dx) < 9) return;
      if (Math.abs(dx) < 1.4 * Math.abs(dy)) { from = null; return; }
      from.moves = true; from.x = e.clientX; hold.classList.add('moves'); hold.setPointerCapture?.(from.id);
    }
    const step = +input.step || 1, to = Math.round((from.was + (e.clientX - from.x) / wide() * span()) / step) * step, next = Math.max(+input.min, Math.min(+input.max, to));
    if (next !== +input.value) { input.value = next; input.dispatchEvent(new Event('input', { bubbles: true })); }
  });
  for (const n of ['pointerup', 'pointercancel', 'lostpointercapture']) hold.addEventListener(n, () => { if (from?.moves) input.dispatchEvent(new Event('change', { bubbles: true })); from = null; hold.classList.remove('moves'); });
  hold.addEventListener('click', e => e.preventDefault()); // In a label, that would go to the slider
  hold.append(input);
  return hold;
}

function makePanel(host) {
  const $ = id => document.getElementById(id), make = (tag, set = {}, ...kids) => { const e = Object.assign(document.createElement(tag), set); e.append(...kids); return e; };
  const say = w => Array.isArray(w) ? w[host.english ? 1 : 0] : typeof w === 'string' && w.includes(' / ') ? w.split(' / ').at(host.english ? -1 : 0).trim() : w;
  let now = null, due = 0;
  const later = () => { if (!due) due = requestAnimationFrame(() => { due = 0; now?.change?.(now.values); }); };
  function row(r, values) {
    const label = make('span', { textContent: say(r.name), className: 'name' });
    if (r.type === 'note') return make('p', { textContent: say(r.name) });
    if (r.type === 'stage') return r.stage;
    if (r.type === 'button') return make('button', { textContent: say(r.name), className: 'wide', onclick: r.act });
    if (r.type === 'meter') { // now() gives its name, how full it is, and what stands beside it. It can change while a finger is on something else.
      const bar = make('i', {}), name = make('span', {}), show = make('output', {});
      const set = () => { const [w, much, said] = r.now(); name.textContent = say(w); bar.style.width = `${Math.max(0, Math.min(1, much)) * 100}%`; show.textContent = said; };
      set(); living.push(set);
      return make('div', { className: 'row meter' }, name, show, make('div', {}, bar));
    }
    if (r.type === 'said') { const p = make('p', {}), set = () => { p.textContent = say(r.now()); }; set(); living.push(set); return p; }
    if (r.type === 'heading') return make('h3', { textContent: say(r.name) });
    if (r.type === 'search') {
      const input = make('input', { type: 'search', value: values[r.k] ?? '', placeholder: say(r.name), className: 'search', enterKeyHint: 'search', autocomplete: 'off' });
      let wait = 0;
      input.setAttribute('aria-label', say(r.name));
      input.addEventListener('input', () => { values[r.k] = input.value; clearTimeout(wait); wait = setTimeout(() => { r.then(input.value); const now_ = $('panelrows').querySelector('.search'); now_?.focus(); now_?.setSelectionRange(now_.value.length, now_.value.length); }, 350); });
      return input;
    }
    if (r.type === 'item') return make('button', { className: `item${r.folder ? ' folder' : ''}${r.on ? ' on' : ''}`, onclick: r.act }, make('span', { textContent: say(r.name) }), make('small', { textContent: r.about ?? '' }));
    if (r.type === 'several') { // Any of them, a bit for each, but at least one
      const box = make('div', { className: 'choices' });
      const draw = () => box.replaceChildren(...r.options.map(([v, w]) => { const on = values[r.k] >>> v & 1, b = make('button', { textContent: say(w), className: on ? 'on' : '', onclick: () => { const next = values[r.k] ^ 1 << v; if (!next) return; values[r.k] = next; draw(); r.then?.(v, values); later(); } }); b.setAttribute('aria-pressed', !!on); return b; }));
      draw();
      return make('div', { className: 'row' }, label, box);
    }
    if (r.type === 'choice') {
      const box = make('div', { className: 'choices' });
      const draw = () => box.replaceChildren(...r.options.map(([v, w, color]) => {
        const b = make('button', { textContent: color ? '' : say(w), className: `${values[r.k] === v ? 'on' : ''}${color ? ' color' : ''}`, onclick: () => { values[r.k] = v; draw(); box.querySelector('.on')?.scrollIntoView({ block: 'nearest', inline: 'nearest' }); r.then?.(v, values); later(); } });
        if (color) b.style.background = color;
        b.setAttribute('aria-label', say(w)); b.setAttribute('aria-pressed', values[r.k] === v);
        return b;
      }));
      draw();
      requestAnimationFrame(() => { const on = box.querySelector('.on'); if (on) box.scrollLeft = on.offsetLeft - box.offsetLeft - 60; });
      return make('div', { className: 'row' }, label, box);
    }
    if (r.type === 'counts') { // Which numbers of neighbours, 0 to r.most
      const box = make('div', { className: 'counts' });
      const draw = () => box.replaceChildren(...Array.from({ length: r.most() + 1 }, (_, i) => { const b = make('button', { textContent: i, className: values[r.k] >>> i & 1 ? 'on' : '', onclick: () => { values[r.k] = (values[r.k] ^ (1 << i)) >>> 0; draw(); later(); } }); b.setAttribute('aria-pressed', !!(values[r.k] >>> i & 1)); return b; }));
      draw();
      return make('div', { className: 'row' }, label, box);
    }
    const show = make('output', { textContent: r.show?.(values[r.k]) ?? values[r.k] });
    const input = make('input', { type: 'range', min: r.from, max: r.to, step: 1, value: values[r.k] });
    input.setAttribute('aria-label', say(r.name));
    const set = v => { v = Math.max(r.from, Math.min(r.to, v)); values[r.k] = v; input.value = v; show.textContent = r.show?.(v) ?? v; later(); };
    input.addEventListener('input', () => set(+input.value));
    show.title = host.english ? 'Tap to type a number' : '数を入力';
    show.addEventListener('click', e => { // Or it is typed
      e.preventDefault();
      const typed = make('input', { type: 'number', inputMode: r.from < 0 ? 'text' : 'numeric', min: r.from, max: r.to, step: 1, value: values[r.k], className: 'typed' });
      typed.setAttribute('aria-label', say(r.name));
      let over = false;
      const end = keep => { if (over) return; over = true; if (keep && typed.value.trim() !== '' && Number.isFinite(+typed.value)) set(Math.round(+typed.value)); typed.replaceWith(show); };
      typed.addEventListener('keydown', k => { if (k.key === 'Enter') end(true); if (k.key === 'Escape') end(false); });
      typed.addEventListener('blur', () => end(true));
      show.replaceWith(typed); typed.focus(); typed.select();
    });
    const nudge = (by, w) => { const b = make('button', { textContent: by < 0 ? '−' : '+', className: 'nudge', onclick: () => set(values[r.k] + by) }); b.setAttribute('aria-label', `${say(r.name)} ${w}`); return b; };
    return make('div', { className: 'row slide' }, label, show, nudge(-1, 'less'), gentle(input), nudge(1, 'more'));
  }
  function open(panel) { // { title, rows, values, change(values), done(values), cancel(), ok }
    now = panel;
    draw();
    $('panel').hidden = false;
    document.body.classList.add('adjusting');
    $('panelrows').scrollTop = 0;
    later();
  }
  let living = []; // What shows how something goes on
  const live = () => { for (const set of living) set(); };
  function draw() { // Again, after the rows have changed
    const top = $('panelrows').scrollTop;
    $('panelname').textContent = say(now.title);
    $('panelok').hidden = !now.done;
    $('panelok').textContent = say(now.ok ?? ['決める', 'Keep']);
    $('panelno').textContent = say(now.done ? ['やめる', 'Cancel'] : ['閉じる', 'Close']);
    living = [];
    $('panelrows').replaceChildren(...(typeof now.rows === 'function' ? now.rows(now.values) : now.rows).map(r => row(r, now.values)));
    $('panelrows').scrollTop = top;
  }
  function close() { cancelAnimationFrame(due); due = 0; now = null; $('panel').hidden = true; document.body.classList.remove('adjusting'); }
  $('panelok').addEventListener('click', () => { const p = now; if (due) { cancelAnimationFrame(due); due = 0; p.change?.(p.values); } close(); p.done(p.values); });
  $('panelno').addEventListener('click', () => { const p = now; close(); p.cancel?.(); });
  // Locked, it can only be scrolled. And whatever is touched to stop it from scrolling isn't meant
  let scrolled = 0;
  $('panelrows').addEventListener('scroll', () => { scrolled = performance.now(); }, { passive: true });
  $('panelrows').addEventListener('click', e => { if (e.isTrusted && performance.now() - scrolled < 180) { e.preventDefault(); e.stopPropagation(); } }, true);
  $('panellock').addEventListener('click', () => {
    const on = $('panel').classList.toggle('locked');
    $('panellock').setAttribute('aria-pressed', on);
    host.tell(on ? ['鍵を掛けました。動かせるのは画面だけです。', 'Locked. It only scrolls now.'] : ['鍵を外しました。', 'Unlocked.']);
  });
  return { open, close, draw, live, later, top() { $('panelrows').scrollTop = 0; }, get isOpen() { return !!now; }, back() { $('panelno').click(); } };
}

function makeWorkshop(host) {
  const panel = makePanel(host), { bench } = host;
  const E = () => host.engine;
  const materialRow = (k, name, extra = []) => ({ type: 'choice', k, name, options: [...extra, ...host.materials.map((w, i) => [i, w, host.colorOf(i)]).slice(1)] });
  const words = which => { const at = E()._vox_words_of(which) >> 2; return E().HEAPU32.slice(at, at + E()._vox_word_count()); };
  const levels = which => E()._vox_levels_of(which);
  const takeIn = (which, w, l) => { E().HEAPU32.set(w, E()._vox_incoming(w.length) >> 2); return E()._vox_take_in(which, l); };
  const putText = text => { const b = new TextEncoder().encode(text); E().HEAPU8.set(b, E()._vox_text(b.length)); };
  const getText = () => { const at = E()._vox_text(-1); return new TextDecoder().decode(E().HEAPU8.slice(at, at + E()._vox_text_length())); };
  const box = which => { const at = E()._vox_bounds(which) >> 2; return Array.from(E().HEAP32.slice(at, at + 6)); };
  const empty = w => !w || w[0] === 0;
  const preview = fine => host.look(words(1), levels(1), fine);
  // Something from the shelf, with voxels as small as those here, or the other way round
  function alike(tool) { const f = tool.fine ?? 0; if (f > bench.fine) host.finer(f); return takeIn(3, tool.words, tool.levels + bench.fine - f); }
  const back = () => host.refresh();
  const kb = n => n < 1000 ? `${n}` : `${(n / 1000).toFixed(1)}k`;

  // Grows a recipe as a model. Gives its words, or null after saying what is wrong
  function grow(text, seed = 1, least = 5) {
    putText(text);
    const r = E()._vox_part(seed, least);
    if (r === 1) return { words: words(1), levels: levels(1) };
    host.tell([getText(), `${r < -1 ? `Line ${-1 - r}: ` : ''}${getText()}`]);
    return null;
  }

  // --- growing something from a recipe with sliders
  function part(text) {
    const title = /^\s*name\s+(.+)$/im.exec(text)?.[1] ?? ['育てる', 'Grow'];
    let seed = bench.text === text ? bench.seed ?? 1 : 1;
    const found = Sliders.find(text), values = Object.fromEntries(found.map(s => [s.k, s.value]));
    const stuff = s => s.from === 1 && s.to === host.materials.length - 1; // From the first material to the last is a colour
    const rows = found.map(s => stuff(s) ? materialRow(s.k, s.name) : s.from === 0 && s.to === 1 ? { type: 'choice', k: s.k, name: s.name, options: [[0, ['なし', 'off']], [1, ['あり', 'on']]] } : { k: s.k, name: s.name, from: s.from, to: s.to });
    if (/\bany\s*\(|\bgrow\b|\bsprout\b|\brooms\b|\bseed\b/.test(text)) rows.push({ type: 'button', name: ['ほかの育ち方', 'Another one'], act: () => { seed = seed % 999 + 1; panel.later(); } });
    rows.push({ type: 'button', name: ['言葉を見る', 'See its words'], act: () => { panel.close(); back(); host.writeRecipe(text); } });
    panel.open({
      title, rows, values,
      change(v) {
        for (const s of found) text = Sliders.set(text, s.k, v[s.k]);
        const made = grow(text, seed);
        if (made) { host.look(made.words, made.levels, 0); host.frame(made.words, made.levels); }
      },
      done() {
        const made = grow(text, seed);
        if (!made) return back();
        host.replace({ ...made, text, seed, name: null });
        host.tell(['育ちました。', `Grown from ${text.length} characters.`]);
      },
      cancel: back
    });
  }

  // --- importing
  async function bring(files) {
    let model;
    host.tell(['読んでいます。', 'Reading it.']);
    try { model = await importModel(files); }
    catch (error) { console.warn(error); return host.tell(error.said ?? ['読めません。', "It can't be read."]); }
    const e = E(), n = model.triangles;
    if (!n) return bringMoves(model); // Nothing but a motion
    e.HEAPF32.set(model.places, e._vox_model_room(0, n) >> 2);
    if (model.all.length) { e.HEAPF32.set(model.onPicture, e._vox_model_room(1, n) >> 2); e.HEAP32.set(model.pictures, e._vox_model_room(3, n) >> 2); }
    e.HEAPU32.set(model.colors, e._vox_model_room(2, n) >> 2);
    for (const p of model.all) e.HEAPU32.set(p.pixels, e._vox_model_picture(p.wide, p.tall) >> 2);
    let good = false, was = 0, skeleton = null;
    e.HEAPU32.set(model.boneOf, e._vox_bone_room(n) >> 2);
    const bones = !!model.take && giveBones(model.take, null);
    host.tell(['下で細かさを選べます。', 'Choose how fine it is.']);
    panel.open({
      title: [model.name, model.name], values: { size: 64, solid: 1, up: model.up, turn: 0, bones: bones ? 1 : 0, fine: 0, only: 0 },
      rows: v => [
        ...(bones ? [{ type: 'choice', k: 'bones', name: ['骨', 'Bones'], options: [[1, ['残す', 'keep them']], [0, ['形だけ', 'only the shape']]], then: () => panel.draw() }] : []),
        { k: 'size', name: ['細かさ', 'Resolution'], from: 8, to: 128 },
        { type: 'choice', k: 'fine', name: ['ボクセルの大きさ', 'Voxels'], options: [[0, ['普通', 'usual']], [1, '½'], [2, '¼']], then: () => panel.draw() },
        ...(v.fine && v.bones ? [{ type: 'choice', k: 'only', name: ['細かくする所', 'As small as that'], options: [[0, ['全部', 'everywhere']], [1, ['頭と手だけ', 'only the head and hands']]] }] : []),
        { type: 'choice', k: 'solid', name: ['中身', 'Inside'], options: [[1, ['詰まる', 'solid']], [0, ['空', 'hollow']]] },
        { type: 'choice', k: 'up', name: ['上', 'Which way is up'], options: [[1, 'y'], [2, 'z'], [0, 'x']] },
        { type: 'choice', k: 'turn', name: ['向き', 'Turned'], options: [[0, '0°'], [1, '90°'], [2, '180°'], [3, '270°']] },
        { type: 'note', name: [`三角 ${n.toLocaleString('en')} 枚`, `${n.toLocaleString('en')} triangles. Colours become the closest material.`] }
      ],
      change(v) {
        good = !!(v.bones ? e._vox_bones_model(v.size, v.solid, v.up, v.turn, v.fine, v.only) : e._vox_voxelize(v.size, v.solid, v.up, v.turn, v.fine));
        if (good && v.bones) { skeleton = JSON.parse(getText()); e._vox_pieces_show(); }
        if (!good) return host.tell([getText(), getText()]);
        preview(v.fine);
        host.tell([`${kb(words(1).length * 4)} バイト`, `${kb(words(1).length * 4)} bytes${v.bones && skeleton ? `, ${skeleton.names.length} bones` : ''}.`]);
        if (levels(1) !== was) { was = levels(1); host.frame(words(1), was); }
      },
      done(v) {
        if (good && v.bones) {
          const pieces = lentWords(), l = e._vox_piece_levels();
          e._vox_model_forget();
          host.replace({ words: pieces[0], levels: l, text: null, name: model.name, pieces, links: skeleton.links, names: skeleton.names, fine: v.fine });
          host.tell([`骨のある部品 ${pieces.length} 個になりました。`, `Now it is voxels, with ${pieces.length} bones.`]);
          return model.take.clips.length ? moves(model) : joints();
        }
        e._vox_model_forget(); if (!good) return back(); host.replace({ words: words(1), levels: levels(1), text: null, name: model.name, fine: v.fine }); host.tell(['ボクセルになりました。', 'Now it is voxels.']); },
      cancel() { e._vox_model_forget(); back(); }
    });
  }

  // --- skeletons and motions (see VoxMotion.hpp). bench.names says which bone each piece is, and bench.motions has the
  // words of its own motions.
  const lentWords = () => Array.from({ length: E()._vox_pieces_count() }, (_, i) => { const at = E()._vox_piece_words(i) >> 2; return E().HEAPU32.slice(at, at + E()._vox_word_count()); });
  function giveBones(take, clip) { // To the engine. clip: how they move, or null for only what they are
    const c = clip?.take() ?? { rate: 30, frames: 0, all: [] };
    putText(take.bones.map(b => b.join(' ').replace(/\n/g, ' ')).join('\n'));
    const at = E()._vox_take_room(take.bones.length, c.frames, c.rate) >> 2;
    E().HEAPF32.set(take.rest, at);
    E().HEAPF32.set(c.all, at + take.rest.length);
    E()._vox_take_done();
    return c.frames || true;
  }
  function person(look = 3) { // One of the people of the town
    E()._vox_bones_person(look);
    const { names, links } = JSON.parse(getText()), pieces = lentWords();
    host.replace({ words: pieces[0], levels: E()._vox_piece_levels(), text: null, name: null, pieces, links, names });
  }
  const PEOPLE = [['店長', 'manager'], ['運転手', 'trucker'], ['学生', 'student'], ['カウボーイ', 'cowboy']];
  function bones() {
    if (empty(bench.words)) return host.tell(['何もありません。', 'It needs a model to put bones in.']);
    const before = host.snapshot(), n = 1 << bench.levels;
    if (bench.pieces) { lend(); E()._vox_pieces_show(); host.load({ words: words(1), levels: levels(1) }); }
    const pc = v => `${v}%`, values = { kind: 0, facing: 0, hips: 50, neck: 84, wide: 0, legs: 45, front: 78, back: 22, knees: 50, elbows: 50, count: 8 };
    { const [x0, x1, , , z0, z1] = box(0); values.facing = x1 - x0 > z1 - z0 + 1 ? 1 : 0; } // A person is wider than deep
    const plan = v => E()._vox_bones_plan(v.kind, v.facing, v.kind ? v.legs : v.hips, v.kind ? v.front : v.neck, v.kind ? v.back : v.wide, v.knees, v.elbows, v.count);
    let good = false, plannedNow = null;
    const undo = () => { host.load(bench); back(); };
    panel.open({
      title: ['骨を入れる', 'Bones'], values, ok: ['入れる', 'Put them in'],
      rows: v => [
        { type: 'choice', k: 'kind', name: ['体つき', 'It is like'], options: [[0, ['人', 'a person']], [1, ['四つ足', 'four legs']], [2, ['蛇', 'a snake']]], then: (kind, was) => { const [x0, x1, , , z0, z1] = box(0), wide = x1 - x0 > z1 - z0 + 1; was.facing = kind ? +!wide : +wide; panel.draw(); } },
        { type: 'choice', k: 'facing', name: ['向き', 'Which way it faces'], options: [[0, '→'], [1, '↓'], [2, '←'], [3, '↑']] },
        ...(v.kind === 0 ? [{ k: 'hips', name: ['腰の高さ', 'Hips'], from: 20, to: 80, show: pc }, { k: 'neck', name: ['首の高さ', 'Neck'], from: 40, to: 98, show: pc }, { k: 'wide', name: ['胴の幅', 'Body, without the arms'], from: 0, to: 100, show: v => v ? pc(v) : host.english ? 'guess' : '自動' }, { k: 'elbows', name: ['肘', 'Elbows'], from: 20, to: 80, show: pc }, { k: 'knees', name: ['膝', 'Knees'], from: 20, to: 80, show: pc }]
          : v.kind === 1 ? [{ k: 'legs', name: ['脚の長さ', 'How long the legs are'], from: 10, to: 80, show: pc }, { k: 'front', name: ['前脚', 'Front legs'], from: 50, to: 98, show: pc }, { k: 'back', name: ['後ろ脚', 'Back legs'], from: 2, to: 50, show: pc }, { k: 'knees', name: ['膝', 'Knees'], from: 20, to: 80, show: pc }]
            : [{ k: 'count', name: ['骨の数', 'How many bones'], from: 3, to: 24 }]),
        { type: 'note', name: ['色ごとに一つの骨です。', 'Each colour is a bone. For anything else, cut it into pieces yourself, and name them under Pieces.'] },
        { type: 'button', name: ['町の人を使う', 'Use one of the people of the town'], act: () => { panel.close(); undo(); choosePerson(); } }
      ],
      change(v) { good = !!plan(v); if (!good) return host.tell([getText(), getText()]); plannedNow = JSON.parse(getText()); E()._vox_pieces_colors(); preview(); },
      done(v) {
        if (!plan(v)) return undo();
        const { names, links } = JSON.parse(getText()), pieces = lentWords();
        Object.assign(bench, { pieces, links, names, motions: bench.motions ?? [], active: 0 });
        host.put(pieces[0], bench.levels);
        host.edited(before);
        host.tell([`骨が ${pieces.length} 本入りました。`, `It has ${pieces.length} bones now.`]);
        joints();
      },
      cancel: undo
    });
    look3(() => { const s = plannedNow; return s && { joints: s.links.map(l => ({ at: l.at, from: s.links.find(k => k.b === l.a)?.at ?? null })) }; });
  }
  function choosePerson() {
    const before = host.snapshot();
    panel.open({
      title: ['町の人', 'Someone from the town'], values: { look: 3 }, ok: ['使う', 'Use'],
      rows: [{ type: 'choice', k: 'look', name: ['だれ', 'Who'], options: PEOPLE.map((w, i) => [i, w]) }],
      change(v) { E()._vox_bones_person(v.look); E()._vox_pieces_show(); preview(); host.frame(words(1), levels(1)); },
      done(v) { person(v.look); moves(); },
      cancel: () => host.goTo(before, true)
    });
  }
  // --- the joints, drawn over the model, where a finger can take hold of them. what() gives the places, and
  // take(i) and so on are there only where they can be moved.
  let shownBones = null, bonesTimer = 0;
  function noDots() { cancelAnimationFrame(bonesTimer); shownBones = null; const svg = document.getElementById('bones'); svg.setAttribute('hidden', ''); svg.replaceChildren(); }
  function look3(what, hands = null) {
    cancelAnimationFrame(bonesTimer);
    shownBones = { what, hands, dots: [], held: -1 };
    const svg = document.getElementById('bones'), mine = shownBones;
    let last = '';
    svg.removeAttribute('hidden');
    const tick = () => {
      if (shownBones !== mine || !panel.isOpen) { if (shownBones === mine) { shownBones = null; svg.setAttribute('hidden', ''); svg.replaceChildren(); } return; }
      bonesTimer = requestAnimationFrame(tick);
      const now = mine.what(), view = host.view;
      if (!now || !view) return;
      mine.dots = now.joints.map(j => view.project(j.at));
      const f = n => n.toFixed(1), lines = now.joints.map((j, i) => { if (!j.from) return ''; const a = view.project(j.from), b = mine.dots[i]; return `<line x1="${f(a[0])}" y1="${f(a[1])}" x2="${f(b[0])}" y2="${f(b[1])}"/>`; });
      const on = now.on ?? -1, dots = mine.dots.map((d, i) => `<circle cx="${f(d[0])}" cy="${f(d[1])}" r="${i === on ? 11 : mine.hands ? 7.5 : 5}" class="${i === on ? 'on' : i === now.twin ? 'twin' : ''}"/>`);
      const name = on >= 0 && now.name ? `<text x="${f(mine.dots[on][0] + 15)}" y="${f(mine.dots[on][1] - 9)}">${now.name.replace(/[<&]/g, '')}</text>` : '', all = (now.under ?? '') + lines.join('') + dots.join('') + (on >= 0 ? dots[on] : '') + name;
      if (all !== last) svg.innerHTML = last = all;
    };
    tick();
  }
  function grab(x, y) { // The nearest joint to a finger, if it is near enough
    if (!shownBones?.hands || !panel.isOpen) return false;
    let best = -1, least = 30;
    shownBones.dots.forEach((d, i) => { const far = Math.hypot(d[0] - x, d[1] - y); if (far < least) { least = far; best = i; } });
    if (best < 0) return false;
    shownBones.held = best;
    shownBones.off = [shownBones.dots[best][0] - x, shownBones.dots[best][1] - y]; // It stays as far from the finger as it was
    shownBones.hands.take(best);
    return true;
  }
  function drag(x, y) { if (shownBones?.held >= 0) shownBones.hands.move(shownBones.held, x + shownBones.off[0], y + shownBones.off[1]); }
  function drop(really) { if (shownBones?.held >= 0) { shownBones.held = -1; shownBones.hands.leave(really); } }

  function joints() {
    if (!bench.names || !bench.links.length) return bones();
    const before = host.snapshot(), values = { on: 0, both: 1, cut: 1, colors: 1 }, history = [];
    let at = null, twin = -1, moved = false; // at: where the one in hand is now
    const lent = () => { lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet(); };
    const childOf = i => E()._vox_joint_child(i), nameOf = i => bench.names[childOf(i)] || `${childOf(i) + 1}`;
    const show = () => { lent(); if (values.colors) E()._vox_pieces_colors(); else E()._vox_pieces_show(); preview(); };
    const goes = (i, p) => { // Asks the engine to move it, and takes what comes back
      const pieces = lentWords, was = { pieces: bench.pieces, links: bench.links };
      if (!E()._vox_joint_move(i, ...p, values.cut, values.both)) return host.tell([getText(), getText()]);
      const { links } = JSON.parse(getText());
      history.push(was);
      bench.pieces = pieces();
      bench.links = bench.links.map((l, k) => ({ ...l, at: links[k].at }));
      show();
      host.tell([`${nameOf(i)} の関節を動かしました。`, `Moved the joint of ${nameOf(i)}${values.both && E()._vox_joint_twin(i) >= 0 ? ', on both sides' : ''}.`]);
    };
    const nudge = by => { const l = bench.links[values.on]; goes(values.on, l.at.map((v, k) => v + by[k])); };
    show();
    panel.open({
      title: ['関節', 'Joints'], values,
      rows: v => [
        { type: 'note', name: ['丸を指で動かせます。切り口も一緒に動きます。', 'Drag a dot to move that joint. Drag anywhere else to turn the model.'] },
        { type: 'choice', k: 'on', name: ['関節', 'Joint'], options: bench.links.map((_, i) => [i, nameOf(i)]) },
        { type: 'choice', k: 'both', name: ['左右', 'Left and right'], options: [[1, ['一緒に', 'move together']], [0, ['別々に', 'each by itself']]] },
        { type: 'choice', k: 'cut', name: ['動かすと', 'Moving one'], options: [[1, ['切り直す', 'cuts there instead']], [0, ['軸だけ', 'only moves the hinge']]] },
        { type: 'choice', k: 'colors', name: ['見た目', 'Show'], options: [[1, ['骨ごとの色', 'a colour for each bone']], [0, ['そのまま', 'as it is']]] },
        ...(history.length ? [{ type: 'button', name: ['一つ戻す', 'Take back the last move'], act: () => { Object.assign(bench, history.pop()); show(); panel.draw(); } }] : []),
        { type: 'button', name: ['上へ', 'Up a little'], act: () => { nudge([0, 1, 0]); panel.draw(); } }, { type: 'button', name: ['下へ', 'Down a little'], act: () => { nudge([0, -1, 0]); panel.draw(); } },
        { type: 'button', name: ['どこまで曲がるか', 'How far it goes, and how it rests'], act: () => { const which = childOf(values.on); panel.close(); keepIt(); reach(which); } },
        { type: 'button', name: ['動かしてみる', 'See it move'], act: () => { panel.close(); keepIt(); moves(); } },
        { type: 'button', name: ['骨を入れ直す', 'Start over with new bones'], act: () => { panel.close(); keepIt(); bones(); } }
      ],
      change: show,
      done() { keepIt(); host.tell([`関節 ${bench.links.length} 個です。`, `${bench.links.length} joints, as you left them.`]); },
      cancel() { host.goTo(before, true); }
    });
    function keepIt() { if (history.length) { host.put(bench.pieces[bench.active], bench.levels); host.edited(before); } else back(); }
    look3(() => ({
      on: values.on, twin: values.both ? twin : -1, name: nameOf(values.on),
      joints: bench.links.map((l, i) => { const up = bench.links.findIndex((k, j) => j !== i && childOf(j) === (l.a === childOf(i) ? l.b : l.a)); return { at: at && at.i === i ? at.p : l.at, from: up < 0 ? null : at && at.i === up ? at.p : bench.links[up].at }; })
    }), {
      take(i) { values.on = i; twin = E()._vox_joint_twin(i); at = { i, p: [...bench.links[i].at] }; moved = false; panel.draw(); },
      move(i, x, y) { // In the middle of what is under the finger, or else as deep as it was
        const [ex, ey, ez, ...way] = host.view.ray(x, y), from = bench.links[i].at, k = E()._vox_joint_middle(i, ex, ey, ez, ...way) >> 2, found = E().HEAPF32.slice(k, k + 4);
        if (found[3]) at.p = Array.from(found.subarray(0, 3));
        else { const far = (from[0] - ex) * way[0] + (from[1] - ey) * way[1] + (from[2] - ez) * way[2]; at.p = [ex + way[0] * far, ey + way[1] * far, ez + way[2] * far]; }
        const n = 1 << bench.levels;
        at.p = at.p.map(v => Math.min(n, Math.max(0, v)));
        moved = moved || Math.hypot(...at.p.map((v, a) => v - from[a])) > 0.7;
      },
      leave(really) { const { i, p } = at; at = null; if (really && moved) { goes(i, p); panel.draw(); } }
    });
  }
  // --- how far joints go (see VoxJoints.hpp): the zones as coloured arcs around the joint, with edges that can be dragged
  const WAYS = [['swing', ['前後', 'ahead and back']], ['lean', ['横', 'to the side']], ['twist', ['ひねり', 'twist']]];
  const EDGES = [['rest', ['力を抜いた所', 'where it rests']], ['easy', ['楽な所の始め', 'easy, least']], ['easy', ['楽な所の終わり', 'easy, most']], ['can', ['力で届く始め', 'with effort, least']], ['can', ['力で届く終わり', 'with effort, most']], ['most', ['限界の始め', 'the end, least']], ['most', ['限界の終わり', 'the end, most']]];
  const plainOf = name => name.replace(/\..*$/, '');
  const bent = text => text && bench.bends && !/^free\b/m.test(text) ? text.replace(/^bend .*\n?/gm, '').replace(/\n*$/, '\n') + bench.bends : text; // A motion, for a body like this one
  function bendsOf(text) { // All zones: { shin: [[rest, easy, easy, can, can, most, most], and so for lean and twist] }
    putText(text);
    if (E()._vox_bends()) return null;
    const all = {};
    for (const line of getText().trim().split('\n')) {
      const m = /^bend (\S+) (\S+) rest (\S+) easy (\S+) (\S+) can (\S+) (\S+) most (\S+) (\S+)/.exec(line);
      if (m) (all[m[1]] ??= [])[WAYS.findIndex(w => w[0] === m[2])] = m.slice(3).map(Number);
    }
    return all;
  }
  const bendLine = (name, way, z) => `bend ${name} ${WAYS[way][0]} rest ${z[0]} easy ${z[1]} ${z[2]} can ${z[3]} ${z[4]} most ${z[5]} ${z[6]}\n`;
  function reach(piece = -1) {
    const before = host.snapshot(), big = Math.min(7, bench.levels - bench.fine + 1), people = bendsOf(''), zones = bendsOf(bench.bends) ?? bendsOf('');
    const seen = new Set(), list = bench.links.map((_, i) => E()._vox_joint_child(i)).filter(p => { const n = plainOf(bench.names[p] ?? ''); if (!n || seen.has(n) || /\.l$/.test(bench.names[p])) return false; seen.add(n); return true; });
    if (!list.length) return host.tell(['名前のある骨が要ります。', 'Its bones need names first. That is under pieces.']);
    const like = p => list.find(q => plainOf(bench.names[q]) === plainOf(bench.names[p] ?? '')) ?? list.find(q => plainOf(bench.names[q]) === 'shin') ?? list[0];
    const values = { piece: like(piece), way: 0, edge: 0, angle: 0 };
    const nameOf = p => plainOf(bench.names[p]), zone = () => ((zones[nameOf(values.piece)] ??= [[0, -30, 30, -45, 45, -60, 60], [0, -10, 10, -15, 15, -20, 20], [0, -10, 10, -15, 15, -20, 20]])[values.way]);
    const small = 1 << bench.fine, shift = ((1 << big) - (1 << bench.levels) / small) / 2, into = ([x, y, z]) => [x / small + shift, y / small, z / small + shift];
    const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const about = (v, k, a) => { const c = Math.cos(a), s = Math.sin(a), w = cross(k, v), d = dot(k, v) * (1 - c); return v.map((x, i) => x * c + w[i] * s + k[i] * d); };
    let where = null;
    lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
    // The bone as it is with the joint at that angle, seen from the joint, one long. The other side does the same.
    const aim = angle => {
      const name = nameOf(values.piece), F = where.looks, Z = cross(F, [0, 1, 0]), side = /\.r$/.test(bench.names[values.piece]) ? 1 : /\.l$/.test(bench.names[values.piece]) ? -1 : 1, a = angle * Math.PI / 180;
      const own = /^(foot|toes)$/.test(name) ? F : /^(belly|chest|neck|head)$/.test(name) ? [0, 1, 0] : [0, -1, 0];
      if (values.way === 0) return about(own, Z, a);
      if (values.way === 2) return about(F, [0, 1, 0], a * side);
      return about(/^(foot|toes)$/.test(name) ? [0, 1, 0] : own, F, -a * side);
    };
    const look = () => {
      const w = bench.names[values.piece], both = [w, ...(/\.[lr]$/.test(w) ? [w.replace(/[lr]$/, c => c === 'l' ? 'r' : 'l')] : [])].filter(n => bench.names.includes(n));
      const pose = (angle, up = 0) => { putText(`motion Reach\nseconds 1\nonce\nflies\nmove up ${up}\nbone hips swing 0\n${both.map(n => `bone ${n} ${['swing', 'lean', 'turn'][values.way]} ${angle}\n`).join('')}`); return !E()._vox_motion(); };
      // The body hangs still, however its legs are bent, or the dots would slip away from the finger
      const high = () => E().HEAPF32[(E()._vox_bend_at(root) >> 2) + 1], root = Math.max(0, bench.names.findIndex((_, i) => !bench.links.some((_, k) => E()._vox_joint_child(k) === i)));
      if (!pose(0)) return;
      const y0 = high(); pose(0, 10); const each = (high() - y0) / 10 || 1; pose(values.angle);
      pose(values.angle, Math.max(0, (y0 - high()) / each));
      const at = E()._vox_bend_at(values.piece) >> 2, v = E().HEAPF32.slice(at, at + 5);
      let long = 0;
      for (const l of bench.links) { const mine = bench.links.find((_, i) => E()._vox_joint_child(i) === values.piece); if (mine && l !== mine && (l.a === values.piece || l.b === values.piece)) long = Math.max(long, Math.hypot(...l.at.map((q, i) => q - mine.at[i]))); }
      where = { at: into(v), looks: [v[3], 0, v[4]], long: Math.max(long, (1 << bench.levels) * 0.13) / small };
      E()._vox_motion_show(0, big, bench.fine);
      host.body(big);
    };
    const said = () => { const z = zone(); host.tell([`休み ${z[0]}°・${z[5]} ${z[3]} ${z[1]} … ${z[2]} ${z[4]} ${z[6]}`, `Rests at ${z[0]}°. ${z[5]} ${z[3]} ${z[1]} … ${z[2]} ${z[4]} ${z[6]}`]); };
    const put = (edge, to) => { // Moves one edge, and whatever would be in its way
      const z = zone(), up = edge % 2 === 0;
      to = Math.round(Math.max(-200, Math.min(200, to)));
      if (edge === 0) z[0] = Math.max(z[1], Math.min(z[2], to));
      else {
        z[edge] = up ? Math.max(to, z[up ? 1 : 2] + 1) : Math.min(to, z[2] - 1);
        for (let k = edge + 2; k <= 6; k += 2) z[k] = up ? Math.max(z[k], z[edge]) : Math.min(z[k], z[edge]);
        for (let k = edge - 2; k >= 1; k -= 2) z[k] = up ? Math.min(z[k], z[edge]) : Math.max(z[k], z[edge]);
        z[0] = Math.max(z[1], Math.min(z[2], z[0]));
      }
      values.angle = z[edge];
    };
    const ring = [0.86, 1.12];
    const spot = (angle, r) => host.view.project(where.at.map((v, i) => v + aim(angle)[i] * where.long * r));
    const arcs = () => { // From the end on one side to the other
      if (!where) return '';
      const z = zone(), f = n => n.toFixed(1), parts = [[z[5], z[3], '#d9483b'], [z[3], z[1], '#f2a93b'], [z[1], z[2], '#3fae7d'], [z[2], z[4], '#f2a93b'], [z[4], z[6], '#d9483b']];
      const sector = ([a, b, color]) => { if (b - a < 0.5) return ''; const n = Math.max(1, Math.ceil((b - a) / 6)), line = r => Array.from({ length: n + 1 }, (_, i) => spot(a + (b - a) * i / n, r)); return `<path d="M${[...line(ring[0]), ...line(ring[1]).reverse()].map(p => `${f(p[0])} ${f(p[1])}`).join('L')}Z" fill="${color}" class="zone"/>`; };
      const mark = (a, kind) => { const p = spot(a, ring[0] - 0.08), q = spot(a, ring[1] + 0.08); return `<line x1="${f(p[0])}" y1="${f(p[1])}" x2="${f(q[0])}" y2="${f(q[1])}" class="${kind}"/>`; };
      return parts.map(sector).join('') + mark(z[0], 'rests');
    };
    const reset = () => { const n = nameOf(values.piece); if (people[n]) zones[n][values.way] = [...people[n][values.way]]; else delete zones[n]; };
    const face = () => { // So that the arc is seen from its flat side
      const ahead = Math.atan2(where.looks[2], where.looks[0]);
      host.view.turn = ahead + (values.way === 0 ? 1.25 : values.way === 1 ? 0.3 : 0.7); host.view.tilt = values.way === 2 ? 1.05 : 0.22; host.view.draw();
    };
    const begin = () => { values.edge = 0; values.angle = zone()[0]; look(); face(); said(); };
    values.angle = zone()[0];
    look();
    host.frame(words(1), big);
    host.view.zoom *= 1.15;
    face();
    panel.open({
      title: ['どこまで曲がるか', 'How far joints go'], values, ok: ['残す', 'Keep'],
      rows: v => [
        { type: 'choice', k: 'piece', name: ['関節', 'Joint'], options: list.map(p => [p, nameOf(p)]), then: () => { begin(); panel.draw(); } },
        { type: 'choice', k: 'way', name: ['向き', 'Which way'], options: WAYS.map((w, i) => [i, w[1]]), then: () => { begin(); panel.draw(); } },
        { type: 'note', name: ['緑は楽、黄は力が要る、赤は外からの力だけで届き、痛みます。その先は骨です。白は力を抜いた所。点を引いて変えます。', 'Green goes by itself. Yellow takes effort. Red is only reached when something forces it, and hurts, and at its end is bone. The white line is where it rests. Drag the dots.'] },
        { type: 'choice', k: 'edge', name: ['どの点', 'Which dot'], options: EDGES.map((w, i) => [i, w[1]]), then: e => { v.angle = zone()[e ?? v.edge]; panel.draw(); look(); } },
        { k: 'angle', name: ['角度', 'Angle'], from: -200, to: 200, show: a => `${a}°` },
        { type: 'button', name: ['人と同じに戻す', 'As people have it'], act: () => { reset(); begin(); panel.draw(); } }
      ],
      change(v) { put(v.edge, v.angle); look(); said(); },
      done() {
        const own = Object.entries(zones).flatMap(([n, ways]) => ways.map((z, w) => people[n]?.[w]?.join() === z.join() ? '' : bendLine(n, w, z))).join('');
        noDots();
        host.goTo(before, true);
        bench.bends = own;
        bench.motions = (bench.motions ?? []).map(t => { const long = host.library.long(t); return own ? bent(long) : long.replace(/^bend .*\n?/gm, ''); });
        host.edited(before, true);
        host.tell(own ? ['この体のものとして残しました。新しい練習から効きます。', 'Kept, as this body has it. What it practises from now on feels it.'] : ['人と同じです。', 'Just as people have it.']);
      },
      cancel() { noDots(); host.goTo(before, true); }
    });
    look3(() => where && ({ on: values.edge, name: '', under: arcs(), joints: zone().map(a => ({ at: where.at.map((v, i) => v + aim(a)[i] * where.long * (a === zone()[0] ? 1.2 : 1)), from: null })) }), {
      take(i) { values.edge = i; values.angle = zone()[i]; panel.draw(); },
      move(i, x, y) { // The angle whose place on the arc is nearest to the finger, not too far from where it was
        let best = values.angle, least = 1e9;
        for (let a = -200; a <= 200; a += 2) { const p = spot(a, 1), far = Math.hypot(p[0] - x, p[1] - y) + Math.abs(a - values.angle) * 0.12; if (far < least) { least = far; best = a; } }
        put(i, best); look(); said();
      },
      leave() { panel.draw(); }
    });
    said();
  }

  function gait(text) { // For those who live in the worlds
    const fell = PEOPLE.map((_, look) => { putText(text); return E()._vox_person_trial(look); }), values = { who: -1 }, next = () => { panel.close(); moves({ text }); };
    if (fell.every(n => n < 0)) { host.tell(['この動きでは歩けません。前へ進み、くり返し、練習したものだけです。', "They can't walk like that. It has to go ahead, go round and round, and be learned."]); return next(); }
    const looks = v => v.who < 0 ? [0, 1, 2, 3] : [v.who];
    panel.open({
      title: ['世界の人の歩き方', 'How people walk'], values, ok: ['こう歩かせる', 'Walk like this'],
      rows: v => [
        { type: 'choice', k: 'who', name: ['誰が', 'Who'], options: [[-1, ['みんな', 'everybody']], ...PEOPLE.map((w, i) => [i, w])], then: () => panel.draw() },
        { type: 'note', name: ['店や町や、ほかの世界の人のことです。倒れたら自分で起きます。立つことと起きあがることは、前から知っています。', 'This is for those in the shop, the town and other worlds. They stand and get up as they always did, and only walk like this.'] },
        ...looks(v).map(i => ({ type: 'said', now: () => fell[i] < 0 ? [`${PEOPLE[i][0]}：歩けません。`, `The ${PEOPLE[i][1]} can't.`] : [`${PEOPLE[i][0]}：1 分で ${fell[i]} 回倒れました。`, `The ${PEOPLE[i][1]} fell ${fell[i] === 1 ? 'once' : `${fell[i]} times`} in a minute of trying it.`] })),
        ...(looks(v).some(host.gaitIsOwn) ? [{ type: 'button', name: ['元の歩き方に戻す', 'Walk as they did before'], act: () => { host.setGait(looks(v), null); host.tell(['元に戻しました。', 'As they did before.']); next(); } }] : [])
      ],
      done(v) { if (host.setGait(looks(v).filter(i => fell[i] >= 0), text)) host.tell(['次に世界へ行くと、こう歩きます。', 'They walk like that the next time you go there.']); next(); },
      cancel: next
    });
  }
  function character(text) { // The body, its motions and its nerves, all in one, with a name
    const was = bench.id ? bench.name : null, values = { name: was ?? '' }, next = () => { panel.close(); moves({ text }); };
    panel.open({
      title: ['登場人物', 'Character'], values, ok: ['残す', 'Save'],
      rows: v => [
        { type: 'search', k: 'name', name: ['名前', 'Name'], then: () => panel.draw() },
        { type: 'note', name: [`体と、覚えた動き ${bench.motions.length} つと、その神経をまとめて残します。`, `The body, the ${bench.motions.length === 1 ? 'motion' : `${bench.motions.length} motions`} it knows and the nerves for them, kept together under characters.`] },
        ...(was && v.name.trim() && v.name.trim() !== was ? [{ type: 'note', name: [`「${was}」はそのまま残ります。`, `“${was}” stays as it is, and this is another one.`] }] : [])
      ],
      done(v) { const name = (v.name.trim() || was || (host.english ? 'Somebody' : 'だれか')).slice(0, 40); if (name !== was) bench.id = null; bench.name = name; back(); host.look(shown(), bench.levels, 0); host.save().then(next); },
      cancel: next
    });
  }
  const titleOf = text => /^[ \t]*motion[ \t]+(.+)$/im.exec(text)?.[1].trim() ?? '?';
  function bringMoves(model) { // Only a motion, for whatever is here
    if (model.bvh) { putText(model.bvh); if (!E()._vox_take_bvh()) return host.tell([getText(), getText()]); }
    if (!bench.names) person();
    moves(model);
  }
  // Chooses a motion, fits it, and shows it moving. from: a file with motions in it, or the words of one
  function moves(from = null) {
    noDots();
    if (!bench.names) return bench.pieces || !host.big ? bones() : (host.tell(['まず骨が要ります。', 'It needs bones first.']), bones());
    const clips = from?.bvh ? [{ name: from.name, bvh: true }] : from?.take?.clips ?? [], own = (bench.motions ?? []).map(host.library.long);
    bench.motions = own;
    const first = from?.text ?? own[0] ?? host.motions().find(t => /Relaxed walk$/m.test(t)) ?? host.motions()[0];
    const all = clips.length ? clips.map(clip => ({ clip, name: /^\d+$/.test(clip.name) ? `${from.name}${clips.length > 1 ? ` ${clip.name}` : ''}` : clip.name })) : [{ text: first, name: titleOf(first), mine: own.includes(first) }];
    const before = host.snapshot(), big = Math.min(7, bench.levels - bench.fine + 1), values = { which: 0, speed: 100, loop: 3, close: 30, from: 0, to: 100, exact: 1, place: '', loopNow: -1 };
    let about = null, text = '', off = 0, fallen = 0, given = null, began = performance.now(), running = 0, wasIn = 0, frames = 1;
    lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
    let holding = false;
    const read = t => { putText(t); if (E()._vox_motion()) { host.tell([getText(), getText()]); return null; } return JSON.parse(getText()); };
    const choose = v => {
      const one = all[v.which];
      if (one.clip) {
        if (given !== one.clip) {
          given = one.clip;
          if (one.clip.bvh) { putText(from.bvh); frames = E()._vox_take_bvh(); } else frames = giveBones(from.take, one.clip);
        }
        putText(`${from.name} ${one.clip.bvh || clips.length < 2 ? '' : one.clip.name}`.trim().replace(/[\n#]/g, ' ').slice(0, 60));
        const last = Math.max(1, frames - 1);
        off = E()._vox_take_fit(v.loop, Math.round(last * Math.min(v.from, v.to - 1) / 100), Math.round(last * v.to / 100), v.exact ? 5 : v.close, v.exact);
        if (off < 0) { host.tell([getText(), getText()]); return; }
        text = getText();
      } else text = one.text;
      text = bent(text);
      about = read(text);
      if (about?.free) { useField(null); E()._vox_teach_begin(0); E()._vox_follow_place(0, 0, 0, 0, 1, 0); host.tell([`${text.length} 文字・自分で見つけた動き`, `${text.length} characters. It found this out by itself.`]); }
      else if (about) {
        const missing = about.bones.filter(b => bench.names.includes(b)).length;
        if (about) { const was = loop && [loop.from, loop.to]; loop = null; bar.set(text, about.seconds); if (was && !bar.whole()) setLoop(...was); }
        host.tell(one.clip ? [`${text.length} 文字・ずれ ${Math.round(off)}° まで・骨 ${missing}`, `${text.length.toLocaleString('en')} characters, at most ${Math.round(off)}° off. ${missing} bones move.`] : missing ? [`${text.length} 文字・骨 ${missing} 本が動きます。`, `${text.length} characters. ${missing} of ${bench.names.length} bones move.`] : ['合う骨がありません。', 'None of its bones are in this model. Name them under Pieces.']);
      }
    };
    const tick = now => {
      running = requestAnimationFrame(tick);
      if (!about || now - wasIn < 15 || document.hidden) return;
      const gone = Math.min(12, Math.max(1, Math.round((now - wasIn) * 0.06)));
      wasIn = now;
      if (about.free) { // There is nothing to show but what it does by itself
        const down = E()._vox_follow_show(framed ? gone : 0, big, bench.fine);
        host.body(big);
        if (!framed) { framed = true; host.frame(words(1), big); }
        if (down && (fallen += gone) > 70) { fallen = 0; E()._vox_follow_place(0, 0, 0, Math.random(), 1, 0); }
        return;
      }
      if (!framed) E()._vox_motion_show(0, big, bench.fine);
      if (!framed) { framed = true; host.frame(words(1), big); }
      const it = loop?.about ?? about, t = bar.held !== null ? 0 : ((now - began) / 1000 * values.speed / 100) % (it.seconds + (it.loops ? 0 : 0.6));
      if (bar.held !== null) { if (!holding) { holding = true; read(text); } E()._vox_motion_show(Math.min(about.seconds - 0.001, bar.held / 100 * about.seconds), big, bench.fine); bar.head = bar.held; } // A finger holds it there
      else { if (holding) { holding = false; if (loop) read(loop.text); began = now; } E()._vox_motion_show(t, big, bench.fine); bar.head = loop ? loop.from + (loop.to - loop.from) * Math.min(1, t / it.seconds) : 100 * Math.min(1, t / it.seconds); }
      bar.draw();
      host.body(big);
    };
    // The bar, and what goes round between its marks, if they were moved
    let loop = null, bar = null;
    const setLoop = (from, to) => {
      loop = null;
      about = read(text);
      values.loopNow = -1;
      if (!about || bar.whole()) return void (began = performance.now());
      E()._vox_motion_part(from, to, 1);
      const words_ = getText().replace(/^motion .*$/m, `motion ${plainName(text).map((t, i, w) => `${t}${i || w.length < 2 ? ' loop' : 'の輪'}`).join(' / ')}`), it = read(words_);
      if (!it) return void read(text);
      values.loopNow = loopsOf(text).findIndex(l => Math.abs(l.from - from) + Math.abs(l.to - to) < 0.5); if (values.loopNow < 0) values.loopNow = null;
      loop = { from, to, text: words_, about: it }; began = performance.now();
      host.tell(bar.off() <= FAIR ? [`${it.seconds.toFixed(2)} 秒の輪。`, `A loop of ${it.seconds.toFixed(2)} s. What was left between its ends is spread over it.`] : ['端がまだ離れています。緑の所が合います。', "Its ends are still far apart. They meet where the bar is green."]);
    };
    bar = playBar(setLoop, () => panel.draw());
    const stop = () => { cancelAnimationFrame(running); };
    const keepIt = () => {
      const name = titleOf(text), at = own.findIndex(t => titleOf(t) === name);
      if (values.speed !== 100) text = text.replace(/^([ \t]*seconds[ \t]+)(\S+)/im, (_, a, b) => a + +(b * 100 / values.speed).toFixed(2)).replace(/^([ \t]*go[ \t]+)(\S+)/im, (_, a, b) => a + Math.round(b * values.speed / 100));
      bench.motions = [text, ...own.filter((_, i) => i !== at)].slice(0, 24);
      host.edited(before, true);
    };
    panel.open({
      title: ['動き', 'Motions'], values,
      rows: v => [
        ...(all.length > 1 ? [{ type: 'choice', k: 'which', name: ['動き', 'Motion'], options: all.map((m, i) => [i, m.name]), then: () => { began = performance.now(); panel.draw(); } }] : [{ type: 'said', now: () => [host.said(all[0].name), host.said(all[0].name)] }]),
        ...(about?.free || /^free\b/m.test(all[v.which].text ?? '') ? [] : [{ type: 'stage', stage: bar.el },
          ...(loop ? [
            { type: 'button', name: ['この輪を練習する', 'Practise this loop'], act: () => { const { from, to } = loop; stop(); panel.close(); practise(text, false, false, [from, to]); } },
            ...(loopsOf(text).some(l => Math.abs(l.from - loop.from) + Math.abs(l.to - loop.to) < 0.5) ? [{ type: 'button', name: ['この輪を忘れる', 'Forget this loop'], act: () => { keepLoop(text, { from: loop.from, to: loop.to, gone: true }); values.loopNow = null; panel.draw(); } }] : [{ type: 'button', name: ['この輪を覚えておく', 'Remember this loop'], act: () => { keepLoop(text, { from: loop.from, to: loop.to }); values.loopNow = loopsOf(text).length - 1; host.tell(['動きはそのままで、輪を覚えました。', 'Remembered beside the motion, which stays as it is.']); panel.draw(); } }]),
            { type: 'button', name: ['別の動きとして写す', 'Copy it as a motion of its own'], act: () => { const t = loop.text; stop(); panel.close(); bench.motions = [t, ...own.filter(o => titleOf(o) !== titleOf(t))].slice(0, 24); host.edited(before, true); moves({ text: t }); } }]
            : [{ type: 'button', name: ['輪になる所を探す', 'Find where it goes round best'], act: () => { const r = roundOf(text); if (r) { bar.go(r.from, r.to); panel.draw(); } } }]),
          ...(loopsOf(text).length ? [{ type: 'choice', k: 'loopNow', name: ['覚えた輪', 'Loops you marked'], options: [[-1, ['全部', 'the whole motion']], ...loopsOf(text).map((l, i) => [i, `${((l.to - l.from) / 100 * (about?.seconds ?? 1)).toFixed(2)} s`])], then: i => { const l = loopsOf(text)[i]; if (l) bar.go(l.from, l.to); else bar.go(0, 100); panel.draw(); } }] : [])]),
        { type: 'button', name: ['ほかの動きを選ぶ', 'Choose another motion'], act: () => { stop(); panel.close(); find(from); } },
        ...(all[v.which].clip ? [
          { type: 'choice', k: 'loop', name: ['くり返し', 'Again and again'], options: [[3, ['自動', 'guess']], [1, ['くり返す', 'yes']], [0, ['一度', 'once']], [2, ['輪を探す', 'find a loop in it']]] },
          { k: 'from', name: ['始め', 'Starts at'], from: 0, to: 99, show: a => `${a}%` }, { k: 'to', name: ['終わり', 'Ends at'], from: 1, to: 100, show: a => `${a}%` },
          { type: 'choice', k: 'exact', name: ['残し方', 'Keep it as'], options: [[1, ['記録のまま', 'it was recorded']], [0, ['短い言葉', 'a few words']]], then: () => panel.draw() },
          ...(v.exact ? [] : [{ k: 'close', name: ['許すずれ', 'May be off by'], from: 10, to: 150, show: a => `${(a / 10).toFixed(1)}°` }])] : []),
        { k: 'speed', name: ['速さ', 'Speed'], from: 20, to: 300, show: a => `${a}%` },
        { type: 'heading', name: ['練習', 'Practise'] },
        { type: 'button', name: /^learned /m.test(all[v.which].text ?? '') ? ['もっと練習する', 'Practise it more'] : ['重さのある体で練習する', 'Teach it to do this by itself'], act: () => { stop(); if (!about) return; panel.close(); const one = all[v.which]; practise(text, !!one.mine || one.text === from?.text && own.includes(from?.text)); } },
        { type: 'button', name: ['順番に覚えさせる', 'Teach it step by step, from standing on'], act: () => { stop(); panel.close(); steps(); } },
        { type: 'button', name: ['お手本なしで動き方を見つけさせる', 'Let it find its own way to move'], act: () => { stop(); panel.close(); practise(); } },
        { type: 'heading', name: ['神経', 'Nerves'] },
        { type: 'button', name: [`神経（${nets.length + ours().length}）`, `Nerves (${nets.length + ours().length})`], act: () => { stop(); if (!about) return; const t = all[v.which].clip ? text : all[v.which].text; panel.close(); networks(t, !!all[v.which].mine); } },
        ...(mindOf(all[v.which].text ?? '') ? [{ type: 'button', name: ['練習の歩み', 'What it practised'], act: () => { stop(); if (!about) return; panel.close(); const mind = mindOf(text), self = text; history(mind, host.said(plainName(text).join(' / ')), () => moves({ text: self }), m => m === plainName(self).at(-1) ? self : null); } }] : []),
        ...([all[v.which].text ?? '', ...own].some(mindOf) ? [{ type: 'button', name: ['登場人物として残す', 'Save it as a character'], act: () => { stop(); if (!about) return; panel.close(); keepIt(); character(text); } }] : []),
        ...(mindOf(all[v.which].text ?? '') && about?.loops && about.go >= 25 ? [{ type: 'button', name: ['世界の人をこう歩かせる', 'Let people in the worlds walk like this'], act: () => { stop(); panel.close(); keepIt(); gait(text); } }] : []),
        { type: 'heading', name: ['動きを変える', 'Change the motion'] },
        ...(/^free\b/m.test(all[v.which].text ?? '') ? [] : [{ type: 'button', name: ['手で姿を直す', 'Pose it by hand'], act: () => { stop(); if (!about) return; panel.close(); const one = all[v.which]; pose(text, !!one.mine || one.text === from?.text && own.includes(from?.text)); } }]),
        ...(all[v.which].text && !/^free\b/m.test(all[v.which].text) ? [{ type: 'button', name: ['一部だけの写しを作る', 'Make a copy of a part of it'], act: () => { stop(); if (!about) return; panel.close(); part_(text); } }] : []),
        { type: 'button', name: ['新しい動きを作る', 'Make a new one by hand'], act: () => { stop(); panel.close(); pose(); } },
        { type: 'button', name: ['言葉を見る', 'See its words'], act: () => { stop(); panel.close(); keepIt(); host.writeRecipe(text); } },
        { type: 'heading', name: ['世界で見る', 'Watch it in a world'] },
        { type: 'choice', k: 'place', name: ['どの世界で', 'Which world'], options: [['', ['練習した所', 'where it practised']], ...host.grounds().map(g => [g.id, g.name])] },
        { type: 'button', name: ['見に行く', 'Go and watch'], act: () => { stop(); if (!about) return; panel.close(); keepIt(); host.watch(text, v.place || null); } },
        ...(bench.id || all[v.which].mine ? [{ type: 'heading', name: ['捨てる', 'Throw away'] }] : []),
        ...(all[v.which].mine ? [{ type: 'button', name: ['この動き', 'This motion'], act: () => { stop(); panel.close(); bench.motions = own.filter(t => t !== all[v.which].text); host.edited(before, true); moves(); } }] : []),
        ...(bench.id ? [{ type: 'button', name: [`図書館の「${bench.name}」`, `“${bench.name}”, out of the library`], act: () => { host.throwAway(); if (!bench.id) { stop(); panel.close(); goBack(); } } }] : [])
      ],
      change: choose,
      done() { stop(); if (about) { keepIt(); host.tell([`「${host.said(titleOf(text))}」を覚えました。`, `It knows “${host.said(titleOf(text))}” now.`]); } back(); if (!host.left()) host.frame(bench.pieces ? shown() : bench.words, bench.levels); },
      cancel() { stop(); back(); if (!host.left()) host.frame(shown(), bench.levels); }
    });
    let framed = false;
    running = requestAnimationFrame(tick);
  }

  // --- posing by hand (see VoxPosing.hpp): choose a moment, take hold of a dot, and pull. base: the words of a
  // motion to change, or null to start from standing still.
  function pose(base = null, mine = false) {
    const before = host.snapshot(), own = bench.motions ?? [], big = Math.min(7, bench.levels - bench.fine + 1);
    lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
    let about = { seconds: 1.5, loops: 1 };
    if (base) { putText(base); if (E()._vox_motion()) return host.tell([getText(), getText()]); about = JSON.parse(getText()); }
    E()._vox_posing_begin(base ? 0 : 1);
    const free = n => own.some(t => titleOf(t) === n(1)) ? free(k => n(k + 1)) : n(1);
    const name = !base ? free(k => `動き ${k} / うごき / My motion ${k}`) : mine ? titleOf(base) : free(k => titleOf(base).split(' / ').map(w => `${w} ${k + 1}`).join(' / '));
    const values = { at: 0, both: 0, seconds: Math.round(about.seconds * 10), loops: about.loops ? 1 : 0 };
    let wasAt = 0, held = -1, hold = null, moved = false, stale = true, playing = 0, running = 0, wasIn = 0, text = '', did = 0, handles = [], list = [];
    const now = () => playing ? ((performance.now() - playing) / 100 / values.seconds) % (values.loops ? 1 : 1.25) : values.at / 100;
    const floats = at => { const k = at >> 2, n = E().HEAPF32[k]; return [n, k + 1]; };
    const moments = () => { const [n, k] = floats(E()._vox_posing_moments()); return Array.from(E().HEAPF32.subarray(k, k + n), v => Math.round(v * 100)); };
    // From voxels of the model to those of the box that it is shown in, which has room around it
    const small = 1 << bench.fine, shift = ((1 << big) - (1 << bench.levels) / small) / 2;
    const into = ([x, y, z]) => [x / small + shift, y / small, z / small + shift], outOf = ([x, y, z]) => [(x - shift) * small, y * small, (z - shift) * small];
    const look = u => {
      u = Math.min(1, u);
      E()._vox_posing_show(u, big, bench.fine);
      host.body(big);
      const [n, k] = floats(E()._vox_posing_handles(u)), H = E().HEAPF32;
      handles = Array.from({ length: n }, (_, i) => { const o = k + i * 7; return { piece: H[o], at: into(H.subarray(o + 1, o + 4)), from: into(H.subarray(o + 4, o + 7)) }; });
    };
    const write = () => {
      putText(name);
      const off = E()._vox_posing_write(3), n = moments().length;
      text = getText();
      const some = /^bone|^move/m.test(text);
      host.tell(!some ? ['まだ動きません。点を引いてください。', 'Nothing moves yet. Pull a dot.'] : [`姿 ${n}・${text.length} 文字・ずれ ${Math.round(off)}° まで`, `${n} pose${n > 1 ? 's' : ''}, ${text.length.toLocaleString('en')} characters, at most ${Math.round(off)}° off.`]);
      return some;
    };
    const change = act => { E()._vox_posing_change(); act(); ++did; stop(); stale = true; write(); panel.draw(); };
    const stop = () => { if (playing) { values.at = Math.round(Math.min(1, now()) * 100) % (values.loops ? 100 : 101); playing = 0; stale = true; } };
    const nameOf = i => bench.names[i] || `${i + 1}`, twinOf = i => /\.[lr]$/.test(bench.names[i] ?? '') ? bench.names.indexOf(bench.names[i].replace(/[lr]$/, c => c === 'l' ? 'r' : 'l')) : -1;
    const tick = t => {
      running = requestAnimationFrame(tick);
      if (document.hidden || t - wasIn < (playing ? 15 : 30) || !(stale || playing)) return;
      wasIn = t; stale = false;
      look(now());
    };
    const end = () => cancelAnimationFrame(running);
    look(0);
    host.frame(words(1), big);
    host.view.zoom *= 1.25;
    panel.open({
      title: ['姿勢', 'Pose'], values,
      rows: v => {
        const poses = moments();
        return [
          { k: 'at', name: ['いつ', 'Moment'], from: 0, to: 100, show: a => `${a}%` },
          { type: 'choice', k: 'at', name: ['決めた姿', 'Poses so far'], options: poses.map(p => [p, `${p}%`]), then: () => { playing = 0; panel.draw(); } },
          { type: 'button', name: playing ? ['止める', 'Stop'] : ['動かす', 'Play it'], act: () => { if (playing) stop(); else playing = performance.now() - values.at * values.seconds; panel.draw(); } },
          { type: 'note', name: ['点を引くと体が動きます。腰の点は、足を残して体を動かします。上げすぎると跳びます。', 'Pull a dot. The one at the hips moves the body while the feet stay, and jumps if you pull it high enough. Drag anywhere else to turn the view.'] },
          { type: 'choice', k: 'both', name: ['左右', 'Left and right'], options: [[0, ['別々に', 'each by itself']], [1, ['同じに', 'both alike']]] },
          ...(held >= 0 ? [[15, ['左へひねる', 'to the left']], [-15, ['右へひねる', 'to the right']]].map(([by, w]) => ({ type: 'button', name: [`${nameOf(held)} を${w[0]}`, `Turn ${nameOf(held)} ${w[1]}`], act: () => change(() => E()._vox_posing_twist(held, by, v.at / 100, v.both)) })) : []),
{ type: 'button', name: ['今の姿で決める', 'Keep it as it is at this moment'], act: () => change(() => E()._vox_posing_pin(v.at / 100)) },
          { type: 'button', name: ['この姿を消す', 'Take away the pose of this moment'], act: () => { if (playing || !moments().includes(v.at % (v.loops ? 100 : 101))) return host.tell(['ここに決めた姿はありません。', 'No pose was made at this moment.']); change(() => E()._vox_posing_unpin(v.at / 100)); } },
          ...(v.loops ? [{ type: 'button', name: ['半周あとに左右逆の姿', 'The same half way on, with the sides swapped'], act: () => change(() => { const to = (v.at + 50) % 100; E()._vox_posing_swapped(v.at / 100, to / 100); v.at = to; }) }] : []),
          ...(did ? [{ type: 'button', name: ['一つ戻す', 'Take back the last change'], act: () => { E()._vox_posing_undo(); --did; stop(); stale = true; write(); panel.draw(); } }] : []),
          { k: 'seconds', name: ['長さ', 'How long'], from: 2, to: 100, show: a => host.english ? `${(a / 10).toFixed(1)} s` : `${(a / 10).toFixed(1)} 秒` },
          ...(base ? [] : [{ type: 'choice', k: 'loops', name: ['くり返し', 'Again and again'], options: [[1, ['くり返す', 'yes']], [0, ['一度', 'once']]] }])
        ];
      },
      change(v) {
        if (playing && v.at !== wasAt) { playing = 0; panel.draw(); }
        wasAt = v.at;
        E()._vox_posing_about(v.seconds / 10, v.loops); stale = true; if (!hold) write();
      },
      done() {
        end();
        noDots();
        if (!write()) { back(); return host.frame(shown(), bench.levels); }
        bench.motions = [text, ...own.filter(t => titleOf(t) !== name)].slice(0, 24);
        host.edited(before, true);
        moves({ text });
      },
      cancel() { end(); back(); host.frame(shown(), bench.levels); }
    });
    look3(() => {
      if (!hold) { // Not two on top of each other. Those closer to the hips come first.
        const near = [];
        list = playing ? [] : handles.filter(h => { const [x, y] = host.view.project(h.at); if (near.some(q => Math.hypot(q[0] - x, q[1] - y) < (/\d/.test(nameOf(h.piece)) ? 17 : 9))) return false; near.push([x, y]); return true; });
      } else list = list.map(l => handles.find(h => h.piece === l.piece) ?? l);
      const at = i => list.findIndex(h => h.piece === i);
      return { on: at(held), twin: values.both && held >= 0 ? at(twinOf(held)) : -1, name: held >= 0 ? nameOf(held) : '', joints: list.map(h => ({ at: h.at, from: h.from })) };
    }, {
      take(i) { stop(); held = list[i].piece; hold = list[i].at; moved = false; E()._vox_posing_change(); },
      move(_, x, y) { // As far away as it was when it was taken hold of
        const [ex, ey, ez, ...way] = host.view.ray(x, y), far = (hold[0] - ex) * way[0] + (hold[1] - ey) * way[1] + (hold[2] - ez) * way[2], to = [ex + way[0] * far, ey + way[1] * far, ez + way[2] * far];
        if (!moved && Math.hypot(...to.map((v, a) => v - hold[a])) < 0.5) return;
        moved = true;
        E()._vox_posing_pull(held, ...outOf(to), values.at / 100, values.both);
        stale = true;
      },
      leave() { hold = null; if (moved) { ++did; write(); } else E()._vox_posing_undo(); stale = true; panel.draw(); }
    });
    running = requestAnimationFrame(tick);
  }

  // --- learning to do a motion with weight (see VoxFollow.hpp). Every try is made by someone else at the same time,
  // if this device can do several things at once. What is on the screen is the best so far, trying it for real.
  const HELPER = `
let engine;
onmessage = async ({ data }) => {
  try {
    if (data.pieces) {
      engine = await Voxigen();
      const say = text => { const b = new TextEncoder().encode(text); engine.HEAPU8.set(b, engine._vox_text(b.length)); };
      engine._vox_pieces_clear();
      for (const w of data.pieces) { engine.HEAPU32.set(w, engine._vox_incoming(w.length) >> 2); engine._vox_piece_add(data.levels); }
      engine._vox_links_clear();
      for (const l of data.links) engine._vox_link_add(l.a, l.b, ...l.at, l.holds, l.stiff / 100);
      say(data.names); engine._vox_puppet();
      say(data.motion); if (engine._vox_motion()) throw new Error('motion');
      if (data.field) { engine.HEAPF32.set(data.field, engine._vox_field(data.field.length) >> 2); engine._vox_field_use(1); }
      engine._vox_teach_begin(0);
      engine.loose = data.loose;
      return postMessage({ ready: true });
    }
    if (data.shape) { const b = new TextEncoder().encode(data.shape); engine.HEAPU8.set(b, engine._vox_text(b.length)); if (!engine._vox_teach_take(engine.loose)) throw new Error('shape'); }
    engine.HEAPF32.set(data.numbers, engine._vox_teach_room(data.numbers.length) >> 2);
    engine._vox_teach_become(data.round, data.level);
    const out = data.tries.map(i => { const at = (data.exam ? engine._vox_teach_exam(i, 1.2) : engine._vox_teach_try(i)) >> 2; return [i, engine.HEAPF32[at], engine.HEAPF32[at + 1]]; });
    postMessage({ out });
  } catch (error) { postMessage({ failed: String(error) }); }
};`;
  async function helpers(about) { // As many as there is room for, or none
    const all = [];
    try {
      const code = await (await fetch('voxigen.js')).text(), url = URL.createObjectURL(new Blob([code, HELPER], { type: 'text/javascript' }));
      const many = Math.max(1, Math.min(6, (navigator.hardwareConcurrency || 4) - 2));
      await Promise.all(Array.from({ length: many }, () => new Promise(done => {
        const w = new Worker(url), late = setTimeout(() => { w.terminate(); done(); }, 20000);
        w.onmessage = ({ data }) => { clearTimeout(late); if (data.ready) all.push(w); else w.terminate(); done(); };
        w.onerror = () => { clearTimeout(late); w.terminate(); done(); };
        w.postMessage(about);
      })));
      URL.revokeObjectURL(url);
    } catch (error) { console.warn('It learns alone:', error); }
    return all;
  }
  // Shows a motion on the model, without keeping anything
  function player() {
    const big = Math.min(7, bench.levels - bench.fine + 1);
    let about = null, began = 0, running = 0, wasIn = 0, framed = false;
    const tick = t => {
      running = requestAnimationFrame(tick);
      if (!about || t - wasIn < 15 || document.hidden) return;
      const gone = Math.min(12, Math.max(1, Math.round((t - wasIn) * 0.06)));
      wasIn = t;
      if (about.free) E()._vox_follow_show(gone, big, bench.fine); else E()._vox_motion_show(((t - began) / 1000) % (about.seconds + (about.loops ? 0 : 0.6)), big, bench.fine);
      host.body(big);
      if (!framed) { framed = true; host.frame(words(1), big); }
    };
    return {
      show(text) {
        lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
        putText(text); if (E()._vox_motion()) { about = null; return host.tell([getText(), getText()]); }
        about = JSON.parse(getText()); began = performance.now();
        if (about.free) { useField(null); E()._vox_teach_begin(0); E()._vox_follow_place(0, 0, 0, 0, 1, 0); }
        if (!running) running = requestAnimationFrame(tick);
      },
      stop() { cancelAnimationFrame(running); }
    };
  }
  // --- worlds to practise in: how high their ground is, what it is made of, and where one can start
  const fields = new Map();
  const useField = f => { if (f) E().HEAPF32.set(f, E()._vox_field(f.length) >> 2); E()._vox_field_use(f ? 1 : 0); };
  async function fieldOf(world) { // For the model that the engine has now
    const size = 32 / Math.max(32, 1 << bench.levels - bench.fine) * (bench.levels - bench.fine > 6 ? 1.5 : 1) / (1 << bench.fine), id = `${size} ${E()._vox_puppet_hips()} ${world.text}`;
    if (fields.has(id)) return fields.get(id);
    await host.stock(world.text);
    putText(world.text);
    const steps = E()._vox_place(1);
    if (steps < 0) throw new Error(getText());
    for (let s = 0, since = performance.now(); s < steps;) { s = Math.min(steps, s + Math.max(1, Math.ceil(steps / 60))); E()._vox_place_grow(s); if (performance.now() - since > 60) { await new Promise(done => setTimeout(done, 0)); since = performance.now(); } }
    E()._vox_place_ground(20);
    const n = E()._vox_field_make(size), at = E()._vox_field(0) >> 2, f = E().HEAPF32.slice(at, at + n);
    E()._vox_place_ground(-1);
    if (!n) throw new Error('field');
    if (fields.size > 5) fields.clear();
    fields.set(id, f);
    return f;
  }
  const roundOf = text => { putText(text); if (E()._vox_motion()) return null; const at = E()._vox_motion_round() >> 2, [from, to] = E().HEAPF32.subarray(at, at + 2); return { from: Math.round(from * 10) / 10, to: Math.round(to * 10) / 10 }; };
  const find = from => host.library.choose(text => moves({ text }), () => moves(from), player());
  const goBack = () => { back(); if (!host.left()) host.frame(bench.pieces ? shown() : bench.words, bench.levels); };
  const motions = () => host.library.choose(text => moves({ text }), goBack, player()); // From the menu, straight into them
  const nerves = () => lower.open(); // What they are made of, and how the lower brain is taught. The older ones, for a single motion, are found from there
  // --- the playing bar: where in a motion it is, and two marks. Between them it goes round and round, and the bar shows where that would meet.
  // The motion stays as it is. A loop is only from where to where, and can be remembered beside it.
  const LOOPS = 'graphilator-loops', GOOD = 7, FAIR = 13; // Degrees off
  let loops = {};
  try { const l = JSON.parse(localStorage.getItem(LOOPS)); if (l && typeof l === 'object') loops = l; } catch { /* none yet */ }
  const loopKey = text => `${plainName(text).at(-1)} ${/^seconds ([\d.]+)/m.exec(text)?.[1] ?? ''}`;
  const loopsOf = text => text && Array.isArray(loops[loopKey(text)]) ? loops[loopKey(text)].filter(l => l.from >= 0 && l.to <= 100 && l.from < l.to) : [];
  function keepLoop(text, l) {
    const own = loopsOf(text).filter(o => Math.abs(o.from - l.from) + Math.abs(o.to - l.to) > 0.5);
    loops[loopKey(text)] = l.gone ? own : [...own, l].slice(-12);
    if (!loops[loopKey(text)].length) delete loops[loopKey(text)];
    try { localStorage.setItem(LOOPS, JSON.stringify(loops)); } catch { host.tell(['保存できません。', "There is no room to keep it."]); }
  }
  function playBar(changed, released) { // changed(from, to) while a mark moves, released() after that
    const el = document.createElement('div'), canvas = document.createElement('canvas'), MANY = 241, bar = { el, from: 0, to: 100, head: 0, held: null };
    el.className = 'playbar';
    canvas.setAttribute('role', 'img'); canvas.setAttribute('aria-label', host.english ? 'The motion from start to end, with two marks to make it go round' : '動きの始めから終わり。二つの印で輪にします');
    let text = '', seconds = 1, meets = null, meetsFor = null, moving = null, lit = 99;
    const load = () => { putText(text); return !E()._vox_motion(); };
    function look(at) { if (meetsFor === at || !load()) return; const p = E()._vox_motion_meets(at, MANY) >> 2; meets = E().HEAPF32.slice(p, p + MANY); meetsFor = at; }
    const offAt = v => meets?.[Math.round(v / 100 * (MANY - 1))] ?? 99, least = () => Math.min(50, 25 / seconds); // Percent. A quarter of a second is the shortest loop
    bar.off = () => lit;
    bar.whole = () => bar.from <= 0 && bar.to >= 100;
    function draw() {
      const w = canvas.clientWidth, h = canvas.clientHeight, more = Math.min(3, devicePixelRatio || 1), g = canvas.getContext('2d'), x = v => 14 + v / 100 * (w - 28);
      if (!w) return;
      if (canvas.width !== Math.round(w * more) || canvas.height !== Math.round(h * more)) { canvas.width = Math.round(w * more); canvas.height = Math.round(h * more); }
      g.setTransform(more, 0, 0, more, 0, 0); g.clearRect(0, 0, w, h);
      g.fillStyle = '#26331f22'; g.fillRect(x(0), 16, x(100) - x(0), 22);
      if (meets) for (let i = 0; i < MANY - 1; ++i) { // Where the mark that moves could go: the greener, the better the ends meet
        const v = i / (MANY - 1) * 100, o = meets[i], other = moving === 'from' ? bar.to : bar.from;
        if (Math.abs(v - other) < least() || (moving === 'from' ? v > other : v < other) || o > FAIR * 1.3) continue;
        g.fillStyle = `rgba(23,140,96,${Math.max(0.12, Math.min(1, 1.15 - o / (FAIR * 1.3)))})`; g.fillRect(x(v), 16, (x(100) - x(0)) / (MANY - 1) + 0.6, 22);
      }
      const good = !bar.whole() && lit <= FAIR;
      g.strokeStyle = good ? '#178c60' : '#26331f'; g.lineWidth = good ? 4 : 2; g.strokeRect(x(bar.from), 16, x(bar.to) - x(bar.from), 22);
      if (good) { g.shadowColor = '#35d99a'; g.shadowBlur = lit <= GOOD ? 14 : 6; g.strokeRect(x(bar.from), 16, x(bar.to) - x(bar.from), 22); g.shadowBlur = 0; }
      g.fillStyle = '#b8365a'; g.fillRect(x(bar.head) - 1.5, 10, 3, 34);
      for (const [v, s] of [[bar.from, 1], [bar.to, -1]]) { g.fillStyle = good ? '#178c60' : '#26331f'; g.beginPath(); g.moveTo(x(v), 14); g.lineTo(x(v) - s * 11, 14); g.lineTo(x(v) - s * 11, 40); g.lineTo(x(v), 40); g.closePath(); g.fill(); g.fillRect(x(v) - 1.5, 8, 3, 38); }
      g.fillStyle = '#26331f'; g.font = '13px DotGothic16, monospace'; g.textAlign = 'left'; g.fillText(`${(bar.from / 100 * seconds).toFixed(2)} s`, 2, 62); g.textAlign = 'right'; g.fillText(`${(bar.to / 100 * seconds).toFixed(2)} s`, w - 2, 62);
      g.textAlign = 'center'; g.fillText(bar.whole() ? '' : host.english ? `${((bar.to - bar.from) / 100 * seconds).toFixed(2)} s, ${lit <= FAIR ? `ends meet within ${Math.round(lit)}°` : `ends ${Math.round(lit)}° apart`}` : `${((bar.to - bar.from) / 100 * seconds).toFixed(2)} 秒・ずれ ${Math.round(lit)}°`, w / 2, 62);
    }
    function put(which, v) {
      look(which === 'from' ? bar.to : bar.from);
      moving = which;
      bar[which] = which === 'from' ? Math.max(0, Math.min(bar.to - least(), v)) : Math.min(100, Math.max(bar.from + least(), v));
      lit = bar.whole() ? 99 : offAt(bar[which]);
    }
    function settle() { // To the best place close by, if it nearly meets there
      if (!moving || bar.whole()) return;
      const wide = Math.max(1.5, Math.min(8, 30 / seconds)), at = bar[moving];
      let best = at;
      for (let i = 0; i < MANY; ++i) { const v = i / (MANY - 1) * 100; if (Math.abs(v - at) <= wide && (moving === 'from' ? v <= bar.to - least() : v >= bar.from + least()) && offAt(v) < offAt(best) - 0.2) best = v; }
      if (offAt(best) <= FAIR && !(at <= 0 || at >= 100)) { put(moving, best); host.buzz?.(); }
    }
    const at = e => { const r = canvas.getBoundingClientRect(); return Math.max(0, Math.min(100, (e.clientX - r.left - 14) / (r.width - 28) * 100)); };
    let grabbed = null;
    canvas.addEventListener('pointerdown', e => {
      const v = at(e), r = canvas.getBoundingClientRect(), near = m => Math.abs(m - v) / 100 * (r.width - 28);
      grabbed = Math.min(near(bar.from), near(bar.to)) < 26 ? near(bar.from) < near(bar.to) || (near(bar.from) === near(bar.to) && v < bar.from) ? 'from' : 'to' : 'head';
      canvas.setPointerCapture(e.pointerId); move(e);
    });
    function move(e) {
      if (!grabbed) return;
      if (grabbed === 'head') bar.held = Math.max(bar.from, Math.min(bar.to, at(e))); else { put(grabbed, at(e)); bar.held = bar[grabbed]; load(); }
      draw();
    }
    canvas.addEventListener('pointermove', move);
    for (const n of ['pointerup', 'pointercancel']) canvas.addEventListener(n, () => { if (!grabbed) return; const g = grabbed; grabbed = null; bar.held = null; if (g !== 'head') { settle(); changed(bar.from, bar.to); released(); } draw(); });
    const nudges = document.createElement('div');
    for (const [k, by, w] of [['from', -1, ['始めを少し前へ', 'Start a little earlier']], ['from', 1, ['始めを少し後へ', 'Start a little later']], ['to', -1, ['終わりを少し前へ', 'End a little earlier']], ['to', 1, ['終わりを少し後へ', 'End a little later']]]) {
      const b = document.createElement('button'); b.textContent = by < 0 ? '◂' : '▸'; b.setAttribute('aria-label', w[+host.english]);
      b.addEventListener('click', () => { put(k, bar[k] + by * 100 / 30 / seconds); changed(bar.from, bar.to); released(); draw(); });
      nudges.append(b); if (k === 'from' && by > 0) nudges.append(document.createElement('span'));
    }
    el.append(canvas, nudges);
    Object.assign(bar, {
      draw, set(t, s) { if (t !== text) { text = t; seconds = s; meets = meetsFor = moving = null; bar.from = 0; bar.to = 100; lit = 99; } },
      go(from, to) { bar.from = from; bar.to = to; meetsFor = null; put('to', to); changed(bar.from, bar.to); draw(); }
    });
    return bar;
  }
  function part_(base) { // Cuts a piece out of a motion, or makes it go round. The one it is from stays as it is.
    const own = bench.motions ?? [], before = host.snapshot(), big = Math.min(7, bench.levels - bench.fine + 1), v0 = { from: 0, to: 100, loop: 0 };
    lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
    const title = n => titleOf(base).split(' / ').map(w => `${w.replace(/, learned$|・習得$/, '')} ${host.english || !w.match(/[ぁ-ん]/) ? 'part' : '一部'} ${n}`).join(' / ');
    let n = 1, text = '', about = null, running = 0, wasIn = 0, began = 0, framed = false;
    while (own.some(t => titleOf(t) === title(n))) ++n;
    const tick = t => {
      running = requestAnimationFrame(tick);
      if (!about || t - wasIn < 15 || document.hidden) return;
      wasIn = t;
      E()._vox_motion_show(((t - began) / 1000) % (about.seconds + (about.loops ? 0 : 0.6)), big, bench.fine);
      host.body(big);
      if (!framed) { framed = true; host.frame(words(1), big); }
    };
    const end = () => cancelAnimationFrame(running);
    panel.open({
      title: ['一部の写し', 'A copy of a part'], values: v0, ok: ['残す', 'Keep'],
      rows: () => [
        { k: 'from', name: ['始め', 'Starts at'], from: 0, to: 98, show: a => `${a}%` }, { k: 'to', name: ['終わり', 'Ends at'], from: 2, to: 100, show: a => `${a}%` },
        { type: 'choice', k: 'loop', name: ['くり返し', 'Again and again'], options: [[0, ['一度', 'once']], [1, ['くり返す', 'it goes round']]] },
        { type: 'button', name: ['輪になる所を探す', 'Find where it goes round best'], act: () => { const r = roundOf(base); if (!r) return; Object.assign(v0, r, { loop: 1 }); panel.draw(); panel.later(); } },
        { type: 'note', name: ['くり返すときは、終わりを始めに少しずつ寄せます。元の動きは変わりません。', 'To go round, its end is brought to its start little by little. The one it is from stays as it is.'] }
      ],
      change(v) {
        putText(base); if (E()._vox_motion()) return host.tell([getText(), getText()]);
        E()._vox_motion_part(Math.min(v.from, v.to - 0.5), v.to, v.loop);
        text = getText().replace(/^motion .*$/m, `motion ${title(n)}`);
        putText(text); if (E()._vox_motion()) return host.tell([getText(), getText()]);
        about = JSON.parse(getText()); began = performance.now();
        host.tell([`${about.seconds.toFixed(1)} 秒`, `${about.seconds.toFixed(1)} seconds.`]);
      },
      done() { end(); bench.motions = [text, ...own].slice(0, 24); host.edited(before, true); moves({ text }); },
      cancel() { end(); moves({ text: base }); }
    });
    running = requestAnimationFrame(tick);
  }
  function takeBones() { // As they are in the recording that the engine has now, for looking at
    const n = E()._vox_take_frames(), step = Math.max(1, Math.round(E()._vox_take_rate() / 30), Math.ceil(n / 1800)), b = { rate: E()._vox_take_rate() / step, frames: [], low: 1e9, high: -1e9, wide: 0 };
    for (let f = Math.min(1, n - 1); f < n; f += step) { const at = E()._vox_take_lines(f) >> 2, l = E().HEAPF32.slice(at + 1, at + 1 + 6 * E().HEAPF32[at]); b.frames.push(l); for (let i = 0; i < l.length; i += 3) { b.low = Math.min(b.low, l[i + 1]); b.high = Math.max(b.high, l[i + 1]); b.wide = Math.max(b.wide, Math.abs(l[i]), Math.abs(l[i + 2])); } }
    return b.frames[0]?.length ? b : null;
  }
  async function convert(files, look = false) { // Every motion in a file, as words, exactly as it was recorded. look: with the bones that were in it
    const model = await importModel(files), out = [], loops = 3;
    const fit = clip => { const bones = look ? takeBones() : null; putText(model.name.replace(/[\n#]/g, ' ')); const off = E()._vox_take_fit(loops, 0, -1, 5, 1); if (off < 0) throw Object.assign(new Error(getText()), { said: [getText(), getText()] }); out.push({ text: getText(), clip, bones }); };
    if (model.bvh) { putText(model.bvh); if (E()._vox_take_bvh() < 0) throw Object.assign(new Error(getText()), { said: [getText(), getText()] }); fit(''); }
    else for (const clip of model.take?.clips ?? []) { giveBones(model.take, clip); fit(clip.name); }
    return out;
  }
  // Where it practises, and whether anybody shows it how. text is a motion, or nothing at all: then it finds its own way.
  const GROUNDS = [['flat', ['平ら', 'flat']], ['hills', ['丘', 'hills']], ['steps', ['段々', 'steps']], ['rubble', ['がれき', 'rubble']], ['slope', ['坂', 'a slope']]];
  const USUAL = { grounds: ['flat'], much: 50, gravity: 100, most: 0, shoves: 100, yield: 0, urge: 0, match: 50, grip: 100, sway: 0, wind: 0, carry: 0, pack: 0, dizzy: 0, energy: 140, pain: 50, pace: 12, fidget: 40, hold: -1, limp: 0 };
  function practiceOf(text) { // The words after practice: kinds of ground, how rough they are, and pairs of a name and a number
    const w = /^practice (.+)$/m.exec(text ?? '')?.[1].trim().split(/\s+/), p = { ...USUAL };
    if (!w) return p;
    p.grounds = [];
    for (let i = 0; i < w.length; ++i) { if (GROUNDS.some(g => g[0] === w[i])) p.grounds.push(w[i]); else if (/^-?\d/.test(w[i])) p.much = +w[i]; else p[w[i] === 'to' ? 'most' : w[i]] = +w[++i]; }
    if (!p.grounds.length) p.grounds = ['flat'];
    return p;
  }
  const practiceLine = p => `practice ${p.grounds.join(' ')} ${p.much} gravity ${p.gravity}${p.most > p.gravity ? ` to ${p.most}` : ''} shoves ${p.shoves}${['yield', 'urge', 'match', 'grip', 'sway', 'wind', 'carry', 'pack', 'energy', 'pain', 'pace', 'fidget', 'hold', 'limp', 'dizzy'].map(k => p[k] === USUAL[k] ? '' : ` ${k} ${p[k]}`).join('')}`;
  const placeOf = text => /^in (\S+)/m.exec(text ?? '')?.[1] ?? '';
  const whereOf = (p, i) => {
    const rough = p.grounds.filter(g => g !== 'flat').map(g => GROUNDS.find(o => o[0] === g)[1][i]);
    return [rough.length > 2 ? ['色々な地面', 'many grounds'][i] : rough.join(i ? ' and ' : 'と'), p.most > p.gravity ? (i ? `${p.gravity}-${p.most}% gravity` : `重力${p.gravity}-${p.most}%`) : p.gravity !== 100 ? (i ? `${p.gravity}% gravity` : `重力${p.gravity}%`) : '', p.sway ? ['船の上', 'at sea'][i] : '', p.wind ? ['風の中', 'in the wind'][i] : '', p.carry ? ['物を持って', 'carrying'][i] : '', p.pack ? ['荷物を背負って', 'with a pack'][i] : '', p.dizzy ? ['目が回る', 'dizzy'][i] : '', p.grip < 60 ? ['滑る所', 'slippery'][i] : '', p.yield > 60 ? ['流される', 'adapting'][i] : ''].filter(Boolean);
  };
  const mindOf = text => (text?.match(/^(learned|skill) .*$/gm) ?? []).join('\n'), mindless = text => text.replace(/^(learned|skill) .*\n?/gm, '');
  const plainName = text => titleOf(text).split(' / ').map(w => w.replace(/(, [^,]*)*, learned$|(・[^・]*)*・習得$/, ''));
  const slugOf = text => plainName(text).at(-1).toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_+|_+$/g, '').slice(0, 24) || 'skill';
  function namedFor(text) { // What it does, and where it learned that
    const p = practiceOf(text), w = plainName(text), world = host.grounds().find(g => g.id === placeOf(text)), whereOf = (q, i) => world ? [world.name[i], ...whereIs({ ...q, grounds: ['flat'], gravity: 100, most: 0 }, i)] : whereIs(q, i);
    return w.length > 1 ? w.map((t, i) => i === w.length - 1 ? [t, ...whereOf(p, 1), 'learned'].join(', ') : i ? t : [t, ...whereOf(p, 0), '習得'].join('・')).join(' / ') : [w[0], ...whereOf(p, 1), 'learned'].join(', ');
  }
  const whereIs = (q, i) => whereOf(q, i);
  const FREE = [[0, ['前へ', 'go ahead']], [1, ['横へ', 'go sideways']], [2, ['その場で回る', 'turn around']], [3, ['立つ', 'stand']]];
  // --- networks: what was learned, by itself, with a name. It belongs to the bones it learned with, and not to one motion.
  const NETS = 'graphilator-networks';
  let nets = []; // { id, name, text, bones, motion, place, stays, well, made }
  try { nets = (JSON.parse(localStorage.getItem(NETS)) ?? []).filter(n => typeof n?.text === 'string' && typeof n.name === 'string' && Array.isArray(n.bones)); } catch { /* none yet */ }
  const keepNets = () => { try { localStorage.setItem(NETS, JSON.stringify(nets)); return true; } catch { host.tell(['保存できません。', "There is no room to keep it."]); return false; } };
  // What nerves have practised. It is kept by what they are, so a character that has them has their history too, and once it
  // practises, they are others, with a history that goes on from there. { motion, words, place, stays, well, spends, tries, seconds, made }
  const HISTORY = 'graphilator-histories';
  let histories = {};
  try { const h = JSON.parse(localStorage.getItem(HISTORY)); if (h && typeof h === 'object') histories = h; } catch { /* none yet */ }
  const markOf = mind => { let a = 5381, b = 52711; for (let i = 0; i < mind.length; ++i) { const c = mind.charCodeAt(i); a = Math.imul(a, 33) ^ c; b = Math.imul(b, 31) ^ c; } return (a >>> 0).toString(36) + (b >>> 0).toString(36); };
  function historyOf(mind) {
    const own = histories[markOf(mind)];
    if (Array.isArray(own?.all)) return own.all;
    const from = host.motions().find(t => mindOf(t) === mind); // Those that came with the app say where they learned
    return from ? [{ motion: plainName(from).at(-1), words: practiceLine(practiceOf(from)), place: placeOf(from), stays: null, well: null, made: 0 }] : [];
  }
  function practised(text, before, entry) {
    const mind = mindOf(text);
    if (!mind) return;
    const all = [...(before ? historyOf(before) : [])], last = all.at(-1), same = last && last.motion === entry.motion && last.words === entry.words && last.place === entry.place;
    if (same) all[all.length - 1] = { ...entry, tries: (last.tries ?? 0) + entry.tries, seconds: (last.seconds ?? 0) + entry.seconds }; else all.push(entry);
    histories[markOf(mind)] = { made: Date.now(), all: all.slice(-60) };
    const keys = Object.keys(histories).sort((a, b) => histories[b].made - histories[a].made);
    for (const k of keys.slice(120)) delete histories[k];
    try { localStorage.setItem(HISTORY, JSON.stringify(histories)); } catch { /* It is only for looking at */ }
  }
  // Other places to practise something in, so that it holds anywhere
  const EXERCISES = [
    [['丘', 'On hills'], { grounds: ['flat', 'hills'], much: 40 }], [['段々', 'Over steps'], { grounds: ['flat', 'steps'], much: 40 }], [['がれき', 'Over rubble'], { grounds: ['flat', 'rubble'], much: 40 }], [['坂', 'Up and down a slope'], { grounds: ['flat', 'slope'], much: 40 }],
    [['強く押される', 'Shoved harder'], { shoves: 160 }], [['すべる地面', 'Where it is slippery'], { grip: 45 }], [['軽い所と重い所', 'Lighter and heavier'], { gravity: 60, most: 150 }], [['風', 'In the wind'], { wind: 40 }], [['船の上', 'On a ship'], { sway: 50 }],
    [['目が回る、壁のそばで', 'Dizzy, beside a wall'], { dizzy: 50, hold: 60 }], [['片足が弱い、壁のそばで', 'With a weak leg, beside a wall'], { limp: 50, hold: 60 }], [['物を持って', 'Carrying something'], { carry: 20 }], [['荷物を背負って', 'With a pack'], { pack: 30 }], [['少ない力で', 'With little energy'], { energy: 115 }]];
  const hadExercise = (p, want) => Object.entries(want).every(([k, v]) => k === 'grounds' ? v.every(g => g === 'flat' || p.grounds.includes(g)) : k === 'much' || k === 'most' || (USUAL[k] <= v ? p[k] >= v * 0.75 && p[k] !== USUAL[k] : p[k] <= v * 1.25 && p[k] !== USUAL[k]));
  function history(mind, title, back_, textFor = null) { // Every motion these nerves have practised. textFor(motion): that motion, with them, if it can still be had
    const all = historyOf(mind), motions_ = [...new Set(all.map(e => e.motion))], pc = v => v === null || v === undefined ? '–' : `${Math.round(v * 100)}%`, best = (l, k) => l.reduce((m, e) => Math.max(m, e[k] ?? -1), -1);
    panel.open({
      title: [`${title}の歩み`, `What ${title} practised`], values: {},
      rows: () => [
        ...(all.length ? [{ type: 'note', name: ['動きを選ぶと、どんな練習をして、どれだけできるようになったかが見えます。', 'Choose a motion to see what it took, where they practised it, and how well it went.'] }] : [{ type: 'note', name: ['まだ記録がありません。これからの練習はここに残ります。', 'Nothing is written down yet. Whatever they practise from now on will be here.'] }]),
        ...motions_.map(m => { const l = all.filter(e => e.motion === m), s = best(l, 'stays'); return { type: 'item', folder: true, name: m, about: host.english ? `${l.length} exercise${l.length > 1 ? 's' : ''}${s < 0 ? '' : ` · ${pc(s)}`}` : `練習 ${l.length}${s < 0 ? '' : `・${pc(s)}`}`, act: () => { panel.close(); one(m); } }; })
      ],
      cancel: back_
    });
    function one(m) {
      const l = all.filter(e => e.motion === m), text = textFor?.(m), said = e => { const p = practiceOf(e.words), w = host.grounds().find(g => g.id === e.place); return [0, 1].map(i => [...(w ? [w.name[i]] : []), ...whereOf(p, i), ...(p.shoves > 110 ? [['強く押されて', 'shoved hard'][i]] : [])].filter(Boolean).join(i ? ', ' : '・') || ['平らな所', 'On flat ground'][i]); };
      const last = l.at(-1), p = practiceOf(last.words), done = want => l.some(e => hadExercise(practiceOf(e.words), want));
      panel.open({
        title: [m, m], values: {},
        rows: () => [
          { type: 'heading', name: ['力', 'Energy'] },
          { type: 'note', name: [`動きが要る力の ${p.energy >= 400 ? '何倍でも' : `${p.energy}%`} まで使えます。${last.spends ? `最後は ${pc(last.spends)} 使いました。` : ''}`, `${p.energy >= 400 ? 'It could spend as much as it liked.' : `It could spend up to ${p.energy}% of what the motion takes.`}${last.spends ? ` Lately it spent ${pc(last.spends)}.` : ''}`] },
          { type: 'heading', name: ['した練習', 'Practised'] },
          ...l.map(e => ({ type: 'item', name: host.english ? said(e)[1] : said(e)[0], about: e.stays === null ? (host.english ? 'came with it' : '元から') : host.english ? `up ${pc(e.stays)} · well ${pc(e.well)}` : `立つ ${pc(e.stays)}・形 ${pc(e.well)}`, act: () => host.tell([`${(e.tries ?? 0).toLocaleString('en')} 回、${Math.round(e.seconds ?? 0)} 秒。`, e.tries ? `${e.tries.toLocaleString('en')} tries, in ${Math.round(e.seconds)} s.` : 'They learned this before the app came to you.']) })),
          ...(text ? [{ type: 'heading', name: ['まだの練習', 'To make it hold anywhere'] },
            ...EXERCISES.filter(([, want]) => !done(want)).map(([name, want]) => ({ type: 'button', name, act: () => { panel.close(); practise(text.replace(/^(practice|in) .*\n?/gm, '').replace(/\n*$/, '\n') + practiceLine({ ...USUAL, ...want }) + '\n', false); } }))] : [])
        ],
        cancel() { history(mind, title, back_, textFor); }
      });
    }
  }
  const bonesNow = () => (bench.names ?? []).filter(Boolean);
  function fits(net) { // How its bones differ from those here
    const here = new Set(bonesNow()), had = new Set(net.bones), less = [...had].filter(b => !here.has(b)).length, more = [...here].filter(b => !had.has(b)).length;
    return less + more === 0 ? ['同じ骨', 'the same bones'] : [`骨が${less ? ` ${less} 本少ない` : ''}${more ? ` ${more} 本多い` : ''}`, `this body has ${[less ? `${less} fewer` : '', more ? `${more} more` : ''].filter(Boolean).join(' and ')} bones`];
  }
  function nameIt(text, about, then) { // Asks for a name, and keeps what was learned under it
    const was = nets.find(n => n.text === about.from), values = { name: was?.name ?? about.name };
    panel.open({
      title: ['神経に名前を付ける', 'Name these nerves'], values, ok: ['残す', 'Save'],
      rows: v => [
        { type: 'search', k: 'name', name: ['名前', 'Name'], then: () => panel.draw() },
        { type: 'note', name: ['動きとは別に残ります。同じ骨の体なら、どの動きにも使えます。', 'What it learned is kept by itself, apart from the motion, and can go on with any motion of a body with these bones.'] },
        ...(nets.some(n => n.name === v.name.trim()) ? [{ type: 'note', name: ['同じ名前の神経があります。それを新しくします。', 'There are nerves with this name. They will be brought up to date.'] }] : [])
      ],
      done(v) {
        const name = (v.name.trim() || about.name).replace(/[\n#]/g, ' ').slice(0, 60), at = nets.findIndex(n => n.name === name);
        const net = { id: at < 0 ? `n${Date.now().toString(36)}` : nets[at].id, name, text: mindOf(text), bones: bonesNow(), motion: plainName(text).at(-1), moves: host.library.short(mindless(text)), place: practiceLine(practiceOf(text)), stays: about.stays, well: about.well, made: Date.now() };
        nets = [net, ...nets.filter((_, i) => i !== at)].slice(0, 60);
        if (keepNets()) host.tell([`「${name}」を残しました。`, `Saved “${name}”.`]);
        then();
      },
      cancel: then
    });
  }
  // The nerves that came with a motion of ours, which can be used but not changed
  const ours = () => host.motions().filter(t => mindOf(t) && !/^free\b/m.test(t) && !nets.some(n => n.text === mindOf(t))).map(t => ({ name: host.said(plainName(t).join(' / ')), text: mindOf(t), bones: null, motion: plainName(t).at(-1), moves: t, stays: null, made: 0 }));
  function networks(motion = null, mine = false) { // All of them, those for these bones first
    const same = n => !n.bones ? 2 : fits(n)[1] === 'the same bones' ? 0 : 1, list = [...nets, ...ours()].sort((a, b) => same(a) - same(b) || b.made - a.made), values = { looked: '' };
    const pc = v => v === null || v === undefined ? '' : `${Math.round(v * 100)}%`;
    panel.open({
      title: ['神経', 'Nerves'], values,
      rows: v => [
        { type: 'note', name: ['体が覚えたことです。神経は骨のもので、一つの動きだけのものではありません。選んで練習を続けたり、ほかの動きに使ったりできます。', 'What bodies have learned: small networks that make the bones move. Nerves belong to a set of bones and not to one motion, so you can go on with them, or use them for something else.'] },
        ...(list.length > 6 ? [{ type: 'search', k: 'looked', name: ['探す', 'Search'], then: () => panel.draw() }] : []),
        ...list.filter(n => n.name.toLowerCase().includes(v.looked.trim().toLowerCase())).map(n => ({ type: 'item', name: n.name, about: n.bones ? `${n.bones.length} ${host.english ? 'bones' : '骨'} · ${pc(n.stays)}` : host.english ? 'came with it' : '元から', act: () => { panel.close(); one(n); } })),
        ...(list.length ? [] : [{ type: 'note', name: ['まだありません。何かを練習して「覚える」を押すと、名前を付けて残せます。', 'None yet. Let something practise and press Keep, and you can save what it learned under a name.'] }])
      ],
      cancel() { if (motion) moves({ text: motion }); else goBack(); }
    });
    function one(n) {
      let fit = null;
      const title = motion ? host.said(titleOf(motion)) : '', text = () => mindless(motion).replace(/\n*$/, '\n') + n.text + '\n';
      panel.open({
        title: [n.name, n.name], values: { name: n.name },
        rows: () => [
          ...(n.bones ? [{ type: 'search', k: 'name', name: ['名前', 'Name'], then: v => { if (v.trim()) { n.name = v.trim().replace(/[\n#]/g, ' ').slice(0, 60); keepNets(); } } }] : []),
          { type: 'note', name: !n.bones ? [`「${n.motion}」で習いました。元からあるものです。`, `They learned with “${n.motion}”, and came with the app. Go on practising with them, and what comes of it is yours.`] : [`「${n.motion}」で習いました。骨 ${n.bones.length} 本、網 ${n.text.split('\n').length} 層。最後の試験は ${pc(n.stays)} 立っていました。${fits(n)[0]}。`, `They learned with “${n.motion}”, on ${n.bones.length} bones, in ${n.text.split('\n').length} layer${n.text.includes('\n') ? 's' : ''}. They kept it up ${pc(n.stays)} of the last exam. For the one here: ${fits(n)[1]}.`] },
          ...(motion ? [
            ...(fit === null ? [] : [{ type: 'meter', now: () => [[`「${title}」で立っていられる`, `Stays up doing “${title}”`], fit, pc(fit)] }]),
            { type: 'button', name: [`「${title}」で試す`, `See how well it does “${title}”`], act: () => { fit = tryOn(text()); panel.draw(); } },
            { type: 'button', name: [`「${title}」の練習を続ける`, `Go on practising with “${title}”`], act: () => { panel.close(); practise(text(), false); } },
            { type: 'button', name: [`「${title}」に使う`, `Use it for “${title}”`], act: () => { const before = host.snapshot(), t = text().replace(/^motion .*$/m, `motion ${titleOf(motion).split(' / ').at(-1)}, ${n.name}, learned`), own = (bench.motions ?? []).map(host.library.long); bench.motions = [t, ...own.filter(o => titleOf(o) !== titleOf(t))].slice(0, 24); host.edited(before, true); panel.close(); moves({ text: t }); } }] : []),
          ...(!motion && learnedOf(n) ? [
            { type: 'button', name: [`「${n.motion}」をさせてみる`, `Put them in this body, and see “${n.motion}”`], act: () => { panel.close(); moves({ text: learnedOf(n) }); } },
            { type: 'button', name: ['練習を続ける', 'Go on practising'], act: () => { panel.close(); practise(learnedOf(n), false); } }] : []),
          { type: 'button', name: [`練習の歩み（${historyOf(n.text).length}）`, `What they practised (${historyOf(n.text).length})`], act: () => { panel.close(); history(n.text, n.name, () => one(n), m => m === n.motion ? learnedOf(n) : (t => t && `${mindless(t).replace(/\n*$/, '\n')}${n.text}\n`)(host.motions().find(t => plainName(t).at(-1) === m))); } },
          ...(motion ? [] : [{ type: 'button', name: ['ほかの動きに使う', 'Use them for another motion'], act: () => { panel.close(); host.library.choose(text => { motion = text; one(n); }, () => networks(), player()); } }]),
          ...(n.bones ? [{ type: 'button', name: ['写しを作る', 'Make a copy'], act: () => { nets = [{ ...n, id: `n${Date.now().toString(36)}`, name: `${n.name} 2`, made: Date.now() }, ...nets]; keepNets(); panel.close(); networks(motion, mine); } },
          { type: 'button', name: ['捨てる', 'Throw it away'], act: () => { nets = nets.filter(o => o !== n); keepNets(); panel.close(); networks(motion, mine); } }] : [])
        ],
        cancel() { networks(motion, mine); }
      });
    }
    function learnedOf(n) { // Its own motion, with these nerves
      const own = n.moves ? host.library.long(n.moves) : host.motions().find(t => plainName(t).at(-1) === n.motion);
      return !own || !n.bones ? own : `${mindless(own).replace(/\n*$/, '\n')}${n.text}\n`.replace(/^motion .*$/m, `motion ${n.motion}, ${n.name}, learned`);
    }
    function tryOn(text) { // Eight goes, as in the exam
      lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
      putText(text); if (E()._vox_motion()) { host.tell([getText(), getText()]); return 0; }
      useField(null);
      if (!E()._vox_teach_begin(0)) return 0;
      let sum = 0;
      for (let i = 0; i < 8; ++i) sum += E().HEAPF32[E()._vox_teach_exam(i, 1.2) >> 2] / 8;
      return sum;
    }
  }
  function practise(text = null, mine = false, onTop = false, part = null) { // part: from where to where, to go round there
    noDots();
    if (!bench.names) return moves();
    const isFree = !text || /^free\b/m.test(text), was = practiceOf(text), number = k => +(new RegExp(`^${k} (-?[\\d.]+)`, 'm').exec(text ?? '')?.[1] ?? 0);
    const known = [...new Set([...(text && mindOf(text) ? [text] : []), ...nets.map(n => `motion ${n.name}\n${n.text}\n`), ...(bench.motions ?? []).map(host.library.long), ...host.motions()])].filter(t => mindOf(t)); // What it could start from
    const self = text && mindOf(text) ? 0 : -1, goal = number('turn') ? 2 : number('side') ? 1 : !text || number('go') ? 0 : 3;
    const values = { ...was, places: was.grounds.reduce((n, g) => n | 1 << GROUNDS.findIndex(o => o[0] === g), 0), most: Math.max(was.most, was.gravity), alone: isFree ? 1 : 0, goal, fast: (goal === 2 ? Math.abs(number('turn')) : Math.abs(number('go') || number('side'))) || 100, from: self, top: self < 0 || onTop ? 1 : 0, size: 0, loose: 1, more: 0, world: placeOf(text), clip: part ? 2 : 0, start: part?.[0] ?? 0, stop: part?.[1] ?? 100 };
    const worlds = host.grounds();
    if (!worlds.some(g => g.id === values.world)) values.world = '';
    let field = null, fieldIs = '', loading = false;
    const big = Math.min(7, bench.levels - bench.fine + 1);
    lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
    const wording = v => bent(plainWording(v)), plainWording = v => {
      const p = { ...v, grounds: GROUNDS.filter((_, i) => v.places >>> i & 1).map(g => g[0]) };
      let whole = text ? mindless(text) : '';
      if (v.clip && !v.alone) { // Only a part of it. The motion itself stays as it is.
        putText(whole); E()._vox_motion(); E()._vox_motion_part(Math.min(v.start, v.stop - 0.5), v.stop, v.clip === 2 ? 1 : 0);
        const w = plainName(text); whole = getText().replace(/^motion .*$/m, `motion ${w.map((t, i) => `${t}${i || w.length < 2 ? v.clip === 2 ? ' loop' : ' part' : v.clip === 2 ? 'の輪' : 'の一部'}`).join(' / ')}`);
      }
      let t = v.alone ? `motion ${[v.fast > 140 ? '自分の走り方 / Own run' : '自分の歩き方 / Own walk', '自分の横歩き / Own sidestep', '自分の回り方 / Own turn', '自分の立ち方 / Own stand'][v.goal]}\nseconds ${v.goal === 0 && v.fast > 140 ? 0.7 : v.goal === 3 ? 2 : 0.95}\nloop\n${['go', 'side', 'turn'][v.goal] ? `${['go', 'side', 'turn'][v.goal]} ${v.fast}\n` : ''}free\n` : whole;
      t = t.replace(/^(practice|in) .*\n?/gm, '').replace(/\n*$/, '\n') + practiceLine(p) + '\n' + (v.world ? `in ${v.world}\n` : '');
      return v.from >= 0 ? t + mindOf(known[v.from]) + '\n' : t;
    };
    const ready = v => { putText(wording(v)); if (E()._vox_motion()) { host.tell([getText(), getText()]); return false; } useField(v.world ? field : null); return !!E()._vox_teach_begin(0); };
    async function goTo(id) { // Grows that world, to know its ground
      if (loading) return;
      loading = true;
      host.tell(['世界を育てています。', 'Growing that world, to know its ground.']);
      await new Promise(done => setTimeout(done, 30));
      try { field = await fieldOf(worlds.find(g => g.id === id)); fieldIs = id; host.tell(['準備できました。', 'Ready.']); } catch (error) { console.warn(error); values.world = ''; host.tell(['その世界では練習できません。', "It can't practise in that world."]); }
      loading = false;
      if (panel.isOpen && isMine()) { panel.draw(); panel.later(); }
    }
    let mineNow = true;
    const isMine = () => mineNow;
    const again = () => panel.draw(), pc = a => `${a}%`, planet = a => `${a}%${a === 17 ? host.english ? ' Moon' : ' 月' : a === 38 ? host.english ? ' Mars' : ' 火星' : ''}`;
    const between = (a, words) => { const i = Math.min(words.length - 1, Math.floor(a / 100.01 * words.length)); return host.english ? words[i][1] : words[i][0]; };
    let framed = false, playing = 0, wasIn = 0, began = 0, long_ = 1, goes = true;
    const tick = t => { // A part is shown as it goes, so that one can see what is in it
      playing = requestAnimationFrame(tick);
      if (!values.clip || values.alone || t - wasIn < 15 || document.hidden || loading) return;
      wasIn = t;
      E()._vox_motion_show(((t - began) / 1000) % (long_ + (goes ? 0 : 0.6)), big, bench.fine);
      host.body(big);
    };
    playing = requestAnimationFrame(tick);
    const over_ = () => { mineNow = false; cancelAnimationFrame(playing); };
    panel.open({
      title: ['練習の準備', 'Before it practises'], values, ok: ['始める', 'Start'],
      rows: v => [
        ...(isFree ? [] : [{ type: 'choice', k: 'alone', name: ['お手本', 'Who shows it how'], options: [[0, ['この動き', 'this motion']], [1, ['なし。自分で見つける', 'nobody, it finds out']]], then: again }]),
        ...(v.alone ? [{ type: 'choice', k: 'goal', name: ['目標', 'What it should do'], options: FREE, then: again }, ...(v.goal < 3 ? [{ k: 'fast', name: ['速さ', 'How fast'], from: 20, to: 220, show: a => v.goal === 2 ? `${a}°/s` : pc(a) }] : [])]
          : [{ k: 'match', name: ['大事なこと', 'What counts more'], from: 0, to: 100, show: a => between(a, [['倒れないことだけ', 'only staying up'], ['主に倒れないこと', 'mostly staying up'], ['両方', 'both'], ['主に動きの形', 'mostly the motion'], ['動きの形', 'the motion']]) }]),
        ...(v.alone ? [] : [{ type: 'choice', k: 'clip', name: ['どこを練習するか', 'Which part of it'], options: [[0, ['全部', 'all of it']], [1, ['一部だけ', 'only a part']], [2, ['一部を輪にして', 'a part, round and round']]], then: k => { if (k === 2 && v.start === 0 && v.stop === 100) { const r = roundOf(mindless(text)); if (r) [v.start, v.stop] = [r.from, r.to]; } panel.draw(); } }]),
        ...(v.clip && !v.alone ? [{ k: 'start', name: ['始め', 'Starts at'], from: 0, to: 98, show: a => `${Math.round(a)}%` }, { k: 'stop', name: ['終わり', 'Ends at'], from: 2, to: 100, show: a => `${Math.round(a)}%` },
          ...(v.clip === 2 && loopsOf(text).length ? [{ type: 'choice', k: 'marked', name: ['覚えた輪', 'Loops you marked'], options: loopsOf(text).map((l, i) => [i, `${Math.round(l.from)}–${Math.round(l.to)}%`]), then: i => { const l = loopsOf(text)[i]; v.start = l.from; v.stop = l.to; panel.draw(); panel.later(); } }] : []),
          ...(v.clip === 2 ? [{ type: 'button', name: ['輪になる所を探す', 'Find where it goes round best'], act: () => { const r = roundOf(mindless(text)); if (r) { [v.start, v.stop] = [r.from, r.to]; panel.draw(); panel.later(); } } }] : []),
          { type: 'note', name: ['この練習だけのことです。元の動きは変わりません。後で全部に進めます。', 'Only for this practice. The motion itself stays whole, and what learns this part can go on to all of it afterwards.'] }] : []),
        { type: 'choice', k: 'world', name: ['どの世界で', 'Which world it practises in'], options: [['', ['ただの地面', 'none, only ground']], ...worlds.map(g => [g.id, g.name])], then: again },
        ...(v.world ? [{ type: 'note', name: ['その世界の地面、滑りやすさ、風、揺れ、重力で練習します。試すたびに違う所から始まり、始めはなだらかです。', 'It practises on the ground of that world, with its ice, wind, sway and gravity. Every try starts somewhere else in it, and it is gentle at first.'] }] : []),
        { k: 'yield', name: ['押されたら', 'When something pushes it'], from: 0, to: 100, show: a => between(a, [['こらえる', 'it resists'], ['少し流される', 'gives a little'], ['流されて戻る', 'gives, and comes back'], ['押された方へ', 'goes where it leads'], ['新しい方へ走る', 'runs a new way']]) },
        { k: 'shoves', name: ['押す強さ', 'How hard it is pushed'], from: 0, to: 200, show: pc },
        ...(v.world ? [] : [{ type: 'several', k: 'places', name: ['地面（いくつでも）', 'Ground, as many as you like'], options: GROUNDS.map((g, i) => [i, g[1]]), then: again }]),
        ...(v.places === 1 || v.world ? [] : [{ k: 'much', name: ['荒さ', 'How rough'], from: 5, to: 100, show: pc }]),
        { type: 'choice', k: 'from', name: ['何から始めるか', 'It starts from'], options: [[-1, ['いつもの始まり', 'the usual start']], ...known.map((t, i) => [i, titleOf(t)])], then: again },
        { type: 'choice', k: 'top', name: ['どの神経で', 'What learns it'], options: [[1, ['上に新しい神経', 'new nerves on top']], [0, ['同じ神経のまま', 'the same nerves go on']]], then: again },
        ...(v.top ? [{ type: 'choice', k: 'size', name: ['新しい網の大きさ', 'How large the new one is'], options: [[0, ['育つ（6〜16）', 'it grows, 6 to 16']], [4, '4'], [6, '6'], [10, '10'], [16, '16']] }] : []),
        { type: 'choice', k: 'loose', name: ['下の網', 'Those below it'], options: [[0, ['変えない', 'stay as they are']], [1, ['少し変わる', 'change a little']], [2, ['自由に変わる', 'change freely']]] },
        { k: 'energy', name: ['使える力', 'Energy it gets'], from: 100, to: 400, show: a => a >= 400 ? host.english ? 'as much as it likes' : 'いくらでも' : host.english ? `${a}% of what it takes` : `必要な分の${a}%` },
        { k: 'pain', name: ['痛みに耐える', 'Pain it bears'], from: 5, to: 100, show: a => a >= 100 ? host.english ? 'anything' : '何でも' : between(a, [['すぐやめる', 'hardly any'], ['少し', 'a little'], ['普通', 'as people do'], ['かなり', 'a lot'], ['とても', 'very much']]) },
        { k: 'pace', name: ['速さの幅', 'Speed it must keep'], from: 3, to: 100, show: a => a >= 100 ? host.english ? 'any' : '何でも' : host.english ? `within ${a}%` : `±${a}%` },
        { k: 'fidget', name: ['立つ時のそわそわ', 'Fidgets while it stands'], from: 0, to: 100, show: a => a ? between(a, [['少し', 'a little'], ['普通', 'as people do'], ['かなり', 'a lot']]) : host.english ? 'not at all' : 'なし' },
        { type: 'choice', k: 'hold', name: ['つかまる壁', 'A wall to lean on'], options: [[-1, ['なし', 'none']], [0, ['始めだけ', 'only at first']], [40, ['だんだん減る', 'less and less']], [100, ['いつも', 'always']]], then: again },
        ...(v.hold < 0 ? [] : [{ type: 'note', name: ['立つ練習のためです。始めは必ず壁があり、できるようになるほど減ります。ふらつくと手をつきます。', 'For learning to stand. There is always one at first, and then less often the better it stands. It puts a hand there whenever it feels unsteady.'] }]),
        { k: 'limp', name: ['弱い足', 'A weak leg'], from: 0, to: 100, show: a => a ? between(a, [['少し', 'a little'], ['かなり', 'quite'], ['とても', 'very']]) : host.english ? 'neither' : 'なし' },
        { type: 'note', name: ['動く、持ち上げる、手足を伸ばしたままにする、こする。どれも力を使います。力は少しずつ戻ります。関節の無理、肌のこすれ、強い着地は痛みます。力が尽きるか、痛すぎるか、速さがしばらく大きくずれると、その回は終わりです。それまでは、近いほど点が高くなります。', 'Moving, lifting, holding a limb out and rubbing all cost energy, which comes back little by little. Bent joints, chafing and hard landings hurt. A try ends when the energy is gone, it hurts too much, or it is far off its speed for a while. Short of that, closer just scores better.'] },
        { type: 'choice', k: 'more', name: ['体と世界', 'Body and world'], options: [[0, ['普通', 'usual']], [1, ['決める', 'choose']]], then: again },
        ...(v.more || ['gravity', 'grip', 'sway', 'wind', 'carry', 'pack', 'dizzy', 'urge'].some(k => was[k] !== USUAL[k]) ? [
          ...(v.world ? [] : [{ k: 'gravity', name: ['重力・最低', 'Gravity, at least'], from: 10, to: 250, show: planet }, { k: 'most', name: ['重力・最高', 'Gravity, at most'], from: 10, to: 250, show: a => a <= v.gravity ? host.english ? 'the same' : '同じ' : planet(a) }]),
          { k: 'grip', name: ['足の滑りにくさ', 'Grip'], from: 5, to: 150, show: a => `${a}%${a < 25 ? host.english ? ' ice' : ' 氷' : ''}` },
          { k: 'sway', name: ['船の揺れ', 'The ground tips, like a ship'], from: 0, to: 100, show: pc },
          { k: 'wind', name: ['風', 'Wind, in gusts'], from: 0, to: 100, show: a => a ? between(a, [['そよ風', 'a breeze'], ['強い風', 'strong'], ['嵐', 'a storm']]) : host.english ? 'none' : 'なし' },
          { k: 'carry', name: ['手に持つ重さ', 'Weight in a hand, at most'], from: 0, to: 60, show: a => a ? host.english ? `${a}% of its own` : `体重の${a}%` : host.english ? 'nothing' : 'なし' },
          { k: 'pack', name: ['背負う重さ', 'Weight on its back, at most'], from: 0, to: 80, show: a => a ? host.english ? `${a}% of its own` : `体重の${a}%` : host.english ? 'nothing' : 'なし' },
          { k: 'dizzy', name: ['目が回る', 'Dizzy'], from: 0, to: 100, show: pc },
          { k: 'urge', name: ['必死さ', 'How much it throws itself into it'], from: 0, to: 100, show: a => between(a, [['落ち着いて', 'calm'], ['急いで', 'in a hurry'], ['必死に', 'for its life']]) }] : []),
        ...(v.wind || v.carry || v.pack ? [{ type: 'note', name: ['風と荷物は、試すたびに有ったり無かったりし、強さも変わります。強く設定したものほど大事に練習します。', 'Wind and weights are there in two tries out of three, each time as strong as it happens to be, up to this. So it learns each by itself and all together, and what you set higher counts for more. It feels them in each hand, on its back, and as the wind.'] }] : []),
        { type: 'note', name: ['やさしい所から始めて、できるようになるほど厳しくします。元の動きはそのまま残ります。', 'It starts easy, and gets as hard as this as it learns. Staying up always comes first, then getting there, then being comfortable. What it started from stays as it was, under its own name.'] }
      ],
      change(v) {
        if (loading) return;
        if (v.world && fieldIs !== v.world) return void goTo(v.world);
        if (!ready(v)) return;
        if (v.clip && !v.alone) { const a = JSON.parse(getText()); long_ = a.seconds; goes = a.loops; began = performance.now(); host.tell([`${long_.toFixed(1)} 秒`, `${long_.toFixed(1)} seconds of it.`]); if (!framed) { framed = true; E()._vox_motion_show(0, big, bench.fine); host.frame(words(1), big); } return; }
        E()._vox_follow_place(0, 0, 0, 0.3, 1, 0); E()._vox_follow_show(0, big, bench.fine);
        host.body(big);
        if (!framed) { framed = true; host.frame(words(1), big); }
      },
      done(v) {
        over_();
        if (loading || v.world && fieldIs !== v.world) { const wait = setInterval(() => { if (loading) return; clearInterval(wait); if (v.world && fieldIs !== v.world) return moves(text ? { text } : null); this.done(v); }, 100); if (!loading) goTo(v.world); return; }
        if (!ready(v)) { back(); moves(text ? { text } : null); return host.tell(['立つ足がありません。', 'Nothing in it stands on the ground, so there is no falling to learn about.']); }
        const same = v.from === self && self === 0 && !v.top && practiceLine(practiceOf(wording(v))) === practiceLine(was);
        train(wording(v), { field: v.world ? field : null, whole: v.clip && !v.alone ? wording({ ...v, clip: 0, from: -1 }) : null, mine: mine && same, top: v.top, size: v.size || 6, most: v.size || 16, loose: [0, 0.35, 1][v.loose], level: same ? 0.9 : 0.5 });
      },
      cancel() { over_(); useField(null); back(); moves(text ? { text } : null); }
    });
  }
  // As children do: it stands where that is hard, then turns, steps aside, walks, and so on. It is one network that goes through all of it.
  function steps() {
    const all = host.motions(), of = name => all.find(t => plainName(t).at(-1) === name), hard = 'practice flat 50 gravity 100 shoves 120 sway 50 dizzy 40 grip 70';
    const plan = [['Original breathe', hard], ['Original turn around', 'practice flat 50 gravity 100 shoves 100'], ['Original sidestep', 'practice flat 50 gravity 100 shoves 100'], ['Original walk', 'practice flat 50 gravity 100 shoves 100'], ['Original walk', 'practice flat hills steps rubble 50 gravity 70 to 140 shoves 100']].filter(p => of(p[0]));
    const go = (i, mind) => {
      const [name, line] = plan[i], text = `${mindless(of(name)).replace(/^practice .*\n?/m, '').replace(/\n*$/, '\n')}${line}\n${mind ? `${mind}\n` : ''}`;
      putText(bench.names.join('\n')); lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
      train(text, { top: !mind, size: 8, most: 8, loose: 0.35, level: 0.5, course: { i, of: plan.length, next: i + 1 < plan.length ? kept => go(i + 1, mindOf(kept)) : null } });
    };
    go(0, '');
  }
  function train(base, how = {}) { // how: mine, top, size, most, loose, level, course
    noDots();
    how = { loose: 0.35, most: 0, size: 6, level: 0.9, field: null, ...how };
    useField(how.field);
    const before = host.snapshot(), own = bench.motions ?? [], big = Math.min(7, bench.levels - bench.fine + 1);
    lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet();
    putText(base); if (E()._vox_motion()) return host.tell([getText(), getText()]);
    const about = JSON.parse(getText()), place_ = practiceOf(base), name = how.mine ? titleOf(base) : namedFor(base);
    if (!E()._vox_teach_begin(0)) return (moves({ text: base }), host.tell(['立つ足がありません。', 'Nothing in it stands on the ground, so there is no falling to learn about.']));
    putText(slugOf(base));
    E()._vox_teach_set(how.top ? 1 : 0, how.size, how.most, how.loose, how.level);
    const state = () => { const at = E()._vox_teach_state() >> 2, h = E().HEAPF32; return { tries: h[at], many: h[at + 1], round: h[at + 2], level: h[at + 3], grown: h[at + 4], nets: h[at + 5], neurons: h[at + 6], links: h[at + 7], all: h[at + 8] }; };
    const TRIES = state().tries, shape = () => { E()._vox_teach_shape(); return getText(); };
    let felt = [1, 0, 0, 0, 1], shownIn = 0;
    const feels = () => felt;
    let team = null, on = true, over = false, running = 0, wasIn = 0, due_ = 0, fell = 0, tries = 0, spent = 0, stays = null, well = 0, lock = null, best = null, lastGrown = -1, form = '';
    const numbers = () => { const n = state().many, at = E()._vox_teach_numbers() >> 2; return E().HEAPF32.slice(at, at + n); };
    const pause = ms => new Promise(done => setTimeout(done, ms));
    async function all(which, exam) { // Shares them out, and waits for all of the answers
      const answers = [];
      if (!team.length) {
        let since = performance.now();
        for (const i of which) {
          if (over) break;
          const at = (exam ? E()._vox_teach_exam(i, 1.2) : E()._vox_teach_try(i)) >> 2;
          answers.push([i, E().HEAPF32[at], E().HEAPF32[at + 1]]);
          if (performance.now() - since > 150) { await pause(0); since = performance.now(); } // The screen wants a turn, too
        }
        return answers;
      }
      const { round, level, grown } = state(), mind = numbers(), left = [...which], share = Math.max(1, Math.round(which.length / team.length / 3));
      if (grown !== lastGrown) { lastGrown = grown; form = shape(); for (const w of team) w.form = false; }
      await Promise.all(team.map(w => new Promise(done => {
        const next = () => { if (!left.length || over) return done(); w.postMessage({ numbers: mind, round, level, exam, shape: w.form ? null : form, tries: left.splice(0, share) }); w.form = true; };
        w.onmessage = ({ data }) => { if (data.out) answers.push(...data.out); else if (data.failed) { console.warn(data.failed); return done(); } next(); };
        w.onerror = done;
        next();
      })));
      return answers;
    }
    const exam = async () => {
      const answers = await all([0, 1, 2, 3, 4, 5, 6, 7], true);
      if (over || !answers.length) return;
      stays = answers.reduce((n, a) => n + a[1], 0) / answers.length;
      well = answers.reduce((n, a) => n + a[2], 0) / answers.length;
      if (!best || 2 * stays + well >= 2 * best.stays + best.well) best = { well, stays, // To stay up comes first
        numbers: numbers(), grown: state().grown, text: (E()._vox_teach_know(), E()._vox_teach_write(), getText()) };
    };
    async function learn() {
      team = await helpers({ pieces: (bench.pieces ?? [bench.words]).map(w => w.slice()), levels: bench.levels, links: bench.links, names: bench.names.join('\n'), motion: base, loose: how.loose, field: how.field });
      if (over) return team.forEach(w => w.terminate());
      await exam();
      if (!over) panel.live();
      while (!over) {
        if (!on || document.hidden) { await pause(200); continue; }
        const began = performance.now(), answers = await all(Array.from({ length: TRIES }, (_, i) => i), false);
        if (over) break;
        if (answers.length < TRIES) { team.forEach(w => w.terminate()); team = []; continue; } // Something went wrong with them, so alone then
        const at = E()._vox_teach_room(TRIES) >> 2;
        for (const [i, score] of answers) E().HEAPF32[at + i] = score;
        E()._vox_teach_learn(answers.reduce((n, a) => n + a[2], 0) / TRIES);
        tries += TRIES;
        if (state().round % 6 === 0) await exam();
        spent += performance.now() - began;
        if (over) break;
        panel.live();
        // On to the next step once it can do this one, or has tried for long enough
        if (how.course?.next && (state().level > 1.3 && stays > 0.85 || state().round >= 220)) {
          const text = written();
          end(); panel.close(); keep(text);
          return how.course.next(text);
        }
      }
    }
    const place = () => { E()._vox_follow_place(0, 0, 0, Math.random(), 1, 0); fell = 0; };
    const tick = t => {
      running = requestAnimationFrame(tick);
      if (document.hidden || t - wasIn < 15) return;
      due_ = Math.min(12, due_ + (wasIn ? (t - wasIn) * 0.06 : 0) * E()._vox_field_tempo()); wasIn = t;
      const down = E()._vox_follow_show(Math.floor(due_), big, bench.fine);
      due_ %= 1;
      host.body(big);
      { // What it spends goes up and down all the time, so that is shown as it is on the whole
        const at = E()._vox_follow_feel() >> 2, h = E().HEAPF32;
        felt = [h[at], h[at + 1], h[at + 2] || (h[at + 1] > 0.05 ? felt[2] : 0), felt[3] + (h[at + 3] - felt[3]) * 0.1, h[at + 4]];
        if (t - shownIn > 250) { shownIn = t; panel.live(); }
      }
      if (down && !fell) { fell = t; if (down === 2) host.tell(felt[0] <= 0 ? ['力が尽きました。', 'Out of energy.'] : felt[1] < 1 ? ['速さが合いませんでした。', 'Too far off its speed.'] : ['痛すぎてやめました。', 'It hurt too much, so it stopped.']); }
      if (fell && t - fell > 1100) place();
    };
    const end = () => { over = true; cancelAnimationFrame(running); team?.forEach(w => w.terminate()); lock?.then?.(l => l?.release?.()).catch(() => {}); };
    const worded = () => { // Its words, with the best that it learned
      if (best) return best.text.replace(/^motion .*$/m, `motion ${name}`);
      E()._vox_teach_know(); E()._vox_teach_write();
      return getText().replace(/^motion .*$/m, `motion ${name}`);
    };
    const written = () => { const text = worded(); practised(text, mindOf(base), { motion: plainName(text).at(-1), words: practiceLine(practiceOf(text)), place: placeOf(text), stays: best?.stays ?? stays, well: best?.well ?? well, spends: Math.round((felt?.[3] ?? 0) * 100) / 100 || null, tries, seconds: Math.round(spent / 1000), made: Date.now() }); return text; };
    const keep = text => { const mine = bench.motions ?? []; bench.motions = [text, ...mine.filter(t => titleOf(t) !== name)].slice(0, 24); host.edited(before, true); };
    const pc = v => v === null ? '…' : `${Math.max(0, Math.min(100, Math.round(v * 100)))}%`;
    place();
    E()._vox_follow_show(0, big, bench.fine);
    host.body(big);
    host.frame(words(1), big);
    try { lock = navigator.wakeLock?.request('screen').catch(() => null); } catch { /* It may go dark */ }
    const onward = top => { end(); const text = written(); panel.close(); practise(text, false, top); };
    panel.open({
      title: how.course ? [`練習 ${how.course.i + 1}/${how.course.of}`, `Step ${how.course.i + 1} of ${how.course.of}`] : ['練習', 'Practice'], values: {}, ok: ['覚える', 'Keep'],
      rows: () => [
        ...(how.course ? [{ type: 'note', name: [`今は「${plainName(base)[0]}」。できたら次へ進みます。`, `Now: ${plainName(base).at(-1)}${whereOf(place_, 1).length ? `, ${whereOf(place_, 1).join(', ')}` : ''}. When it can do that, the same nerves go on to the next.`] }] : []),
        { type: 'meter', now: () => [['一人で立っていられる', 'Stays up by itself'], stays ?? 0, stays === null ? '…' : host.english ? `${(stays * 9).toFixed(1)} of 9 s` : `${(stays * 9).toFixed(1)} / 9 秒`] },
        { type: 'meter', now: () => [about.free ? ['うまく進む', 'Gets on well'] : ['うまくできている', 'Does it well'], well, pc(stays === null ? null : well)] },
        { type: 'meter', now: () => { const { level } = state(), much = level < 1 ? level : level - 1; return [level < 1 ? ['手を離していく', 'Learns without being held'] : ['押されても平気', 'Learns to take pushes'], much, pc(much)]; } },
        ...(place_.energy < 400 ? [{ type: 'meter', now: () => { const [left, , , spends] = feels(); return [['力の残り', 'Energy left'], left, host.english ? `spends ${Math.round(spends * 100)}%` : `消費 ${Math.round(spends * 100)}%`]; } }] : []),
        ...(place_.pace < 100 && (Math.abs(about.go ?? 0) > 20 || Math.abs(about.side ?? 0) > 20) ? [{ type: 'meter', now: () => [['速さ', 'Speed'], felt[4], `${Math.round(felt[4] * 100)}%`] }] : []),
        ...(place_.pain < 100 ? [{ type: 'meter', now: () => { const [, hurts, what] = feels(); return [['痛み', 'Pain'], hurts, what ? [['関節', 'a joint'], ['こすれ', 'chafing'], ['着地', 'landing']][what - 1][host.english ? 1 : 0] : '']; } }] : []),
        { type: 'said', now: () => team ? [`${tries.toLocaleString('en')} 回試しました。${Math.round(spent / 1000)} 秒。`, `${tries.toLocaleString('en')} tries in ${Math.round(spent / 1000)} s${team.length > 1 ? `, ${team.length} at a time` : ''}.`] : ['準備中です。', 'Getting ready.'] },
        { type: 'said', now: () => { const s = state(); return s.nets < 2 ? ['神経は一層。', 'One layer of nerves.'] : [`神経は ${s.nets} 層。一番上は ${s.neurons} 個、下の ${s.links} 本とつながる。`, `${s.nets} layers of nerves. The top one has ${s.neurons} cells${s.grown ? `, grown ${s.grown}×` : ''}, and listens to the ${s.links} below that do the most.`]; } },
        { type: 'button', name: on ? ['休む', 'Pause'] : ['続ける', 'Go on'], act: () => { on = !on; panel.draw(); } },
        { type: 'button', name: ['押してみる', 'Shove it'], act: () => { const a = Math.random() * 6.28; E()._vox_follow_push(Math.cos(a) * 14, Math.sin(a) * 14); } },
        ...(how.course?.next ? [{ type: 'button', name: ['次へ進む', 'On to the next step'], act: () => { const text = written(); end(); panel.close(); keep(text); how.course.next(text); } }] : []),
        ...(how.whole ? [{ type: 'button', name: ['動きの全部へ進む', 'Go on to the whole motion'], act: () => { const text = written(); end(); panel.close(); keep(text); train(how.whole + mindOf(text) + '\n', { ...how, whole: null, mine: false, top: false, level: 0.6 }); } }] : []),
        { type: 'button', name: ['ほかの場で練習する', 'Practise something else with it'], act: () => onward(false) },
        ...(state().nets < 6 ? [{ type: 'button', name: ['上に新しい神経を重ねる', 'Put new nerves on top'], act: () => onward(true) }] : [])
      ],
      done() {
        end();
        const text = written();
        keep(text);
        panel.close();
        const p = practiceOf(base), extra = [p.dizzy ? ['ふらふら', 'dizzy'] : null, p.limp ? ['弱い足', 'weak leg'] : null].filter(Boolean).map(w => host.said(w.join(' / ')));
        nameIt(text, { name: [host.said(plainName(text).join(' / ')), ...whereOf(p, host.english ? 1 : 0), ...extra].join(', '), from: mindOf(base), stays: best?.stays ?? stays, well: best?.well ?? well }, () => moves({ text }));
      },
      cancel() { end(); back(); host.frame(shown(), bench.levels); }
    });
    running = requestAnimationFrame(tick);
    learn();
  }
  const shown = () => { lend(); E()._vox_pieces_show(); return words(1); };
  function lendLinks() { E()._vox_links_clear(); for (const l of bench.links) E()._vox_link_add(l.a, l.b, ...l.at, l.holds, l.stiff / 100); }

  // --- cutting
  function cut(tool = null) {
    if (empty(bench.words)) return host.tell(['何もありません。', 'There is nothing to cut.']);
    const was = host.snapshot();
    if (tool) alike(tool);
    const n = 1 << bench.levels, [x0, x1, y0, y1, z0, z1] = box(0), wide = Math.max(4, Math.round((x1 - x0) / 2)), tall = Math.max(4, Math.round((y1 - y0) / 2)), deep = Math.max(4, Math.round((z1 - z0) / 2));
    const names = [['箱', 'box'], ['球', 'ball'], ['筒', 'tube'], ['円錐', 'cone'], ['斜め', 'wedge']];
    const hows = [[0, ['取る', 'take away']], [1, ['残す', 'keep only this']], [2, ['分ける', 'split off']], [3, ['塗る', 'paint']], [4, ['埋める', 'fill']]];
    const act = (v, how) => E()._vox_cut(v.shape, (x0 + x1) / 2 + v.x, y0 + v.y, (z0 + z1) / 2 + v.z, v.w, v.h, v.d, v.turn, v.tilt, how, v.stuff);
    panel.open({
      title: ['切る', 'Cut'], values: { shape: tool ? 5 : 0, how: 0, x: Math.round(wide / 2), y: y1 - y0 - Math.round(tall / 2), z: 0, w: wide, h: tall, d: Math.max(4, z1 - z0 + 2), turn: 0, tilt: 0, stuff: host.maker.material },
      rows: v => [
        { type: 'choice', k: 'shape', name: ['形', 'Cut with'], options: [...names.map((w, i) => [i, w]), ...(tool ? [[5, [tool.name, tool.name]]] : [])] },
        ...(tool ? [] : [{ type: 'button', name: ['図書館の模型で切る', 'Cut with a model from the library'], act: () => { panel.close(); back(); host.choose(['何で切りますか', 'Cut with which?'], cut); } }]),
        { type: 'choice', k: 'how', name: ['どうする', 'What to do'], options: hows, then: () => panel.draw() },
        ...(v.how > 2 ? [materialRow('stuff', ['素材', 'Material'])] : []),
        { k: 'x', name: ['前後', 'Along'], from: -n, to: n }, { k: 'y', name: ['高さ', 'Height'], from: -16, to: n }, { k: 'z', name: ['左右', 'Sideways'], from: -n, to: n },
        { k: 'w', name: ['長さ', 'Length'], from: 1, to: n * 2 }, { k: 'h', name: ['丈', 'Tall'], from: 1, to: n * 2 }, { k: 'd', name: ['幅', 'Width'], from: 1, to: n * 2 },
        { k: 'turn', name: ['回す', 'Turn'], from: -180, to: 180, show: a => `${a}°` }, { k: 'tilt', name: ['傾ける', 'Tilt'], from: -90, to: 90, show: a => `${a}°` }
      ],
      change(v) { act(v, -1); preview(); },
      done(v) {
        const before = was;
        act(v, v.how);
        const left = words(1), off = v.how === 2 ? words(2) : null;
        if (empty(left) && v.how < 3) { back(); return host.tell(['何も残りません。', 'Nothing would be left.']); }
        if (v.how === 2) {
          if (empty(off)) { back(); return host.tell(['何も切れていません。', 'It cut nothing off.']); }
          split(left, off);
        } else host.put(left, bench.levels);
        host.edited(before);
        host.tell(v.how === 2 ? [`${bench.pieces.length} つの部品になりました。`, `Now it is ${bench.pieces.length} pieces. Joints are under Pieces.`] : ['切れました。', 'Done.']);
        if (v.how === 2) pieces();
      },
      cancel: () => host.goTo(was, true)
    });
  }

  // --- pieces: bench.pieces are the words of each, bench.links the joints between them
  function lend() { // All of them to the engine
    const e = E();
    e._vox_pieces_clear();
    for (const w of bench.pieces ?? [bench.words]) { e.HEAPU32.set(w, e._vox_incoming(w.length) >> 2); e._vox_piece_add(bench.levels); }
  }
  function contact(a, b) { const at = E()._vox_contact(a, b) >> 2; return Array.from(E().HEAPF32.slice(at, at + 4)); }
  const joint = (a, b, [x, y, z]) => ({ a, b, at: [x, y, z], holds: 5, stiff: 100 });
  function split(left, off) {
    const mine = bench.active ?? 0;
    bench.pieces ??= [bench.words];
    bench.pieces = [...bench.pieces];
    bench.pieces[mine] = left;
    bench.pieces.push(off);
    if (bench.names) bench.names = [...bench.names, ''];
    const other = bench.pieces.length - 1;
    lend();
    // Whatever hung on what came off goes with it
    bench.links = bench.links.map(l => {
      if (l.a !== mine && l.b !== mine) return l;
      const far = l.a === mine ? l.b : l.a, [, , , here] = contact(far, mine), [x, y, z, there] = contact(far, other);
      return there > here ? { ...l, a: far, b: other, at: [x, y, z] } : l;
    });
    const c = contact(mine, other);
    if (c[3]) bench.links.push(joint(mine, other, c));
    host.put(left, bench.levels);
  }
  function fuse() {
    const before = host.snapshot();
    lend(); E()._vox_pieces_show();
    const all = words(1), l = levels(1);
    Object.assign(bench, { pieces: null, links: [], names: null, motions: [], active: 0 });
    host.put(all, l); host.edited(before);
    host.tell(['一つになりました。', 'One piece again.']);
  }
  const BONES = ['hips', 'belly', 'chest', 'neck', 'head', ...['l', 'r'].flatMap(s => ['collar', 'upperarm', 'forearm', 'hand', 'thigh', 'shin', 'foot', 'toes'].map(b => `${b}.${s}`)), 'tail1', 'tail2', 'tail3'];
  const boneChoices = () => [...new Set(['', ...(bench.names ?? []), ...BONES])];
  function pieces() {
    if (!bench.pieces) return host.tell(['一つだけです。「切る」の「分ける」か「足す」で増えます。', 'It is all one piece. Split it with Cut, or add to it with Join.']);
    const before = host.snapshot(), HOLDS = [0.1, 0.25, 0.5, 1, 2, 3, 5, 8, 12, 20, 40, 0];
    const values = {}, tuck = () => {
      values.active = bench.active;
      values.bone = bench.names?.[bench.active] ?? '';
      bench.links.forEach((l, i) => { values[`h${i}`] = Math.max(0, HOLDS.indexOf(l.holds)); values[`s${i}`] = l.stiff; });
    };
    tuck();
    panel.open({
      title: ['部品', 'Pieces'], values,
      rows: () => [
        { type: 'choice', k: 'active', name: ['どの部品', 'Working on'], options: bench.pieces.map((_, i) => [i, bench.names?.[i] ? `${i + 1} ${bench.names[i]}` : `${i + 1}`]), then: i => { host.activate(i); values.bone = bench.names?.[i] ?? ''; panel.draw(); } },
        { type: 'choice', k: 'bone', name: ['どの骨', 'It is the bone'], options: boneChoices().map(b => [b, b || ['なし', 'none']]), then: b => { bench.names = bench.pieces.map((_, i) => i === bench.active ? b : bench.names?.[i] === b ? '' : bench.names?.[i] ?? ''); if (!bench.names.some(Boolean)) bench.names = null; panel.draw(); } },
        ...bench.links.flatMap((l, i) => l.a === bench.active || l.b === bench.active ? [
          { k: `h${i}`, name: [`${l.a + 1} と ${l.b + 1} の強さ`, `Joint ${l.a + 1}–${l.b + 1} holds`], from: 0, to: HOLDS.length - 1, show: v => HOLDS[v] ? `${HOLDS[v]}×` : '∞' },
          { k: `s${i}`, name: [`${l.a + 1} と ${l.b + 1} の硬さ`, `Joint ${l.a + 1}–${l.b + 1} stiffness`], from: 0, to: 100, show: v => `${v}` },
          { type: 'button', name: [`${l.a + 1} と ${l.b + 1} を離す`, `Undo joint ${l.a + 1}–${l.b + 1}`], act: () => { bench.links = bench.links.filter(k => k !== l); tuck(); panel.draw(); } }] : []),
        { type: 'note', name: ['強さは全体の重さの何倍まで持つか。硬さ0は蝶番のように回ります。', 'Holds: how many times the weight of all of it. Stiffness 0 swings freely, 100 is glued.'] },
        { type: 'button', name: ['手を離す', 'Let it go'], act: () => { panel.close(); host.edited(before, true); lend(); host.letGo(); } },
        { type: 'button', name: ['全部くっつける', 'Make it one piece'], act: () => { panel.close(); fuse(); } }
      ],
      change(v) { bench.links = bench.links.map((l, i) => ({ ...l, holds: HOLDS[v[`h${i}`]] ?? l.holds, stiff: v[`s${i}`] ?? l.stiff })); },
      done() { host.edited(before, true); }
    });
  }

  // --- joining another model to it
  function join(tool) {
    if (!tool) return host.choose(['何を足しますか', 'Join which model?'], join);
    const was = host.snapshot();
    if (!alike(tool)) return host.tell(['開けません。', "It can't be opened."]);
    const f = bench.fine, U = 1 << f, least = Math.max(bench.levels, tool.levels - (tool.fine ?? 0) + f, 5 + f), whole = !bench.pieces;
    const [, , , y1] = box(0);
    let shown = 0;
    if (bench.pieces) { lend(); E()._vox_pieces_show(); } // It rests on all of them
    const all = bench.pieces ? words(1) : bench.words;
    const onAll = work => { if (!bench.pieces) return work(); const mine = bench.words; host.put(all, bench.levels); const said = work(); host.put(mine, bench.levels); return said; };
    const rest = v => onAll(() => E()._vox_rest(v.room, v.x, v.z, v.turn)), act = v => onAll(() => E()._vox_join(v.room, v.x, v.y, v.z, v.turn));
    const values = { room: Math.min(7 + f, least + (y1 + 1 > (1 << least) * 0.6 ? 1 : 0)), x: 0, y: 0, z: 0, turn: 0, as: whole ? 0 : 1 };
    values.y = rest(values);
    panel.open({
      title: [tool.name, tool.name], values,
      rows: [
        { type: 'choice', k: 'as', name: ['つなぎ方', 'As'], options: [[0, ['一体に', 'one piece']], [1, ['関節で', 'a piece with a joint']]] },
        { k: 'x', name: ['前後', 'Along'], from: -64 * U, to: 64 * U }, { k: 'y', name: ['高さ', 'Height'], from: -64 * U, to: 128 * U - 1 }, { k: 'z', name: ['左右', 'Sideways'], from: -64 * U, to: 64 * U },
        { type: 'button', name: ['上に置く', 'Set it down on top'], act: () => { values.y = rest(values); panel.draw(); panel.later(); } },
        { type: 'choice', k: 'turn', name: ['向き', 'Turned'], options: [[0, '0°'], [1, '90°'], [2, '180°'], [3, '270°']] },
        ...(least < 7 + f ? [{ type: 'choice', k: 'room', name: ['広さ', 'Room'], options: [5, 6, 7].map(l => l + f).filter(l => l >= least).map(l => [l, `${1 << (l - f)}`]) }] : [])
      ],
      change(v) { act(v); preview(); if (shown !== v.room) { shown = v.room; host.frame(words(1), v.room); } },
      done(v) {
        const before = was;
        act(v);
        const both = words(1), off = words(2);
        if (empty(off)) { back(); return host.tell(['箱の外です。', 'It is outside of the box.']); }
        host.roomier(v.room);
        if (!v.as && whole) host.put(both, v.room);
        else {
          const mine = bench.active ?? 0;
          bench.pieces = [...(bench.pieces ?? [bench.words]), off];
          if (bench.names) bench.names = [...bench.names, ''];
          lend();
          const other = bench.pieces.length - 1;
          let best = null; // It hangs on whatever it touches most
          for (let i = 0; i < other; ++i) { const c = contact(i, other); if (c[3] && c[3] > (best?.c[3] ?? 0)) best = { i, c }; }
          if (best) bench.links = [...bench.links, joint(best.i, other, best.c)];
          host.put(bench.pieces[mine], v.room);
          host.edited(before);
          host.tell(best ? ['関節でつながりました。', 'Joined where they touch.'] : ['触れていないので、離れたままです。', "They don't touch, so nothing holds them together."]);
          return pieces();
        }
        host.edited(before);
        host.tell(['足しました。', 'Joined.']);
      },
      cancel: () => host.goTo(was, true)
    });
  }

  // --- an automaton of one's own
  const bits = (...all) => all.reduce((m, a) => { const [f, t = f] = [].concat(a); for (let i = f; i <= t; ++i) m |= 1 << i; return m; }, 0) >>> 0;
  const RULES = [ // Starting points. Each number can be changed.
    [['結晶', 'crystal'], 0, bits(1), bits([0, 6])], [['珊瑚', 'coral'], 1, bits(1, 4), bits([0, 26])], [['泡', 'foam'], 1, bits([4, 6]), bits([2, 9])],
    [['命', 'life'], 1, bits(5), bits(4, 5)], [['雲', 'cloud'], 1, bits(13, 14, [17, 19]), bits([13, 26])], [['殻', 'shell'], 1, bits([5, 7]), bits([9, 17])], [['膨らむ', 'swell'], 0, bits([1, 6]), bits([0, 6])]
  ];
  const sayRule = (v, of = 0) => { // The same thing as a step in a recipe
    const n = 1 << v.room, count = v.corners ? '26-near(air)' : '6-side(air)', most = v.corners ? 26 : 6;
    const when = mask => { const out = []; for (let i = 0; i <= most; ++i) if (mask >>> i & 1) { let j = i; while (j < most && mask >>> (j + 1) & 1) ++j; out.push(i === j ? `${count}==${i}` : `(${count}>=${i} & ${count}<=${j})`); i = j; } return out.length ? out.join(' | ') : '0'; };
    const stuff = v.stuff < 0 ? 'crystal1+step%7' : host.names[v.stuff || of || 7], all = bits([0, most]);
    return `live 0:${n} 0:${n} 0:${n} ${v.steps}\n  become ${stuff} if here==air & (${when(v.birth)})${v.chance < 100 ? ` & any(100,x,y,z,step)<${v.chance}` : ''}\n${(v.stay & all) >>> 0 === all ? '' : `  become air if here!=air & !(${when(v.stay)})\n`}end\n`;
  };
  const madeOf = w => { const all = new Set(); for (let i = 0; i < w.length; ++i) if (w[i] & 0x80000000) all.add(w[i] & 0x7fffffff); return [...all]; };
  // A rule says more in less than what it made. So if what it started from has words too, those and
  // the rule are the recipe, once it is sure that they give the same.
  function asRule(v) {
    if (v.chance < 100 || bench.pieces || bench.fine) return null; // Chances are drawn another way in a recipe
    const start = madeOf(bench.words);
    if (!v.stuff && start.length > 1) return null;
    E()._vox_in_box(0, v.room);
    const from = describe(1, 'Grown by a rule');
    if (!from || from.length > 6000) return null;
    const text = from + sayRule(v, start[0]);
    E()._vox_automaton(v.room, v.corners, v.birth, v.stay, v.steps, v.chance, v.stuff, v.seed);
    E()._vox_fit(1);
    const want = words(1), size = levels(1), got = grow(text);
    return got && got.levels === size && got.words.length === want.length && got.words.every((w, i) => w === want[i]) ? { ...got, text } : null;
  }
  function automaton() {
    if (empty(bench.words)) return host.tell(['何もありません。', 'It needs something to start from.']);
    const [, corners, birth, stay] = RULES[0];
    let shown = 0;
    const act = v => E()._vox_automaton(v.room, v.corners, v.birth, v.stay, v.steps, v.chance, v.stuff, v.seed);
    const values = { rule: 0, corners, birth, stay, steps: 6, chance: 100, stuff: 0, room: Math.min(7 + bench.fine, Math.max(bench.levels, 6 + bench.fine)), seed: 1 };
    panel.open({
      title: ['自分のルール', 'Your own rule'], values,
      rows: v => [
        { type: 'choice', k: 'rule', name: ['例', 'Start from'], options: RULES.map((r, i) => [i, r[0]]), then: i => { [, v.corners, v.birth, v.stay] = RULES[i]; panel.draw(); } },
        { k: 'steps', name: ['歩数', 'Steps'], from: 0, to: 60 },
        { type: 'choice', k: 'corners', name: ['隣とは', 'Neighbours are'], options: [[0, ['面で接する6', 'the 6 at its sides']], [1, ['周り26', 'all 26 around it']]], then: () => panel.draw() },
        { type: 'counts', k: 'birth', name: ['生まれる数', 'An empty voxel fills in with'], most: () => v.corners ? 26 : 6 },
        { type: 'counts', k: 'stay', name: ['残る数', 'A full one stays with'], most: () => v.corners ? 26 : 6 },
        { k: 'chance', name: ['確率', 'Chance'], from: 1, to: 100, show: a => `${a}%` },
        materialRow('stuff', ['素材', 'New ones are'], [[0, ['隣と同じ', 'like those beside']], [-1, ['歩ごと', 'by age']]]),
        ...(bench.levels < 7 + bench.fine ? [{ type: 'choice', k: 'room', name: ['広さ', 'Room'], options: [5, 6, 7].map(l => l + bench.fine).filter(l => l >= bench.levels).map(l => [l, `${1 << (l - bench.fine)}`]) }] : []),
        { type: 'button', name: ['ほかの偶然', 'Other chances'], act: () => { v.seed = v.seed % 999 + 1; panel.later(); } },
        { type: 'button', name: ['レシピ用に写す', 'Copy it for a recipe'], act: () => host.copy(sayRule(v, madeOf(bench.words)[0])) }
      ],
      change(v) { if (!act(v)) return host.tell([getText(), getText()]); preview(); if (shown !== v.room) { shown = v.room; host.frame(words(1), v.room); } },
      done(v) {
        const before = host.snapshot();
        if (!act(v)) { back(); return host.tell([getText(), getText()]); }
        const w = words(1);
        if (empty(w)) { back(); return host.tell(['全部消えました。', 'Nothing survived.']); }
        const rule = asRule(v);
        if (rule) { host.replace({ ...rule, seed: 1, name: null }); return host.tell(['育ちました。', `Grown, and kept as ${rule.text.length} characters.`]); }
        host.roomier(v.room);
        host.put(w, v.room);
        host.edited(before);
        host.tell(['育ちました。', 'Grown.']);
      },
      cancel: back
    });
  }

  // --- the words for it: the recipe it was grown from, or the shortest that can be found
  function describe(which = 0, name = 'model', asShape = 0) { putText(name); return E()._vox_describe(which, asShape) ? getText() : ''; }
  function showWords() {
    if (empty(bench.words)) return host.tell(['何もありません。', 'There is nothing here.']);
    if (bench.pieces) { lend(); E()._vox_pieces_show(); }
    const which = bench.pieces ? 1 : 0, voxels = words(which).length * 4, name = (bench.name ?? 'model').replace(/[\n#]/g, ' ');
    const text = !bench.pieces && bench.text || describe(which, name), shape = describe(which, 'model', 1);
    if (!text) return host.tell([`短い言葉が見つかりません（${kb(voxels)} バイト）。`, `No shorter words were found for this. It stays voxels, ${kb(voxels)} bytes.${bench.fine ? ' Words are only for voxels of the usual size.' : ''}`]);
    panel.open({
      title: ['言葉', 'In words'], values: {},
      rows: [
        { type: 'note', name: [`${text.length} 文字（ボクセルでは ${kb(voxels)} バイト）。`, `${text.length.toLocaleString('en')} characters, where the voxels take ${kb(voxels)} bytes. ${!bench.pieces && bench.text ? 'It is kept as the recipe it was grown from.' : 'Found by looking for boxes that repeat, and checked voxel for voxel.'}`] },
        { type: 'button', name: ['レシピとして開く', 'Open it as a recipe'], act: () => { panel.close(); host.writeRecipe(text); } },
        ...(shape ? [{ type: 'button', name: ['形として写す（場所に置ける）', 'Copy it as a shape, to put in a place'], act: () => host.copy(`${shape}\n# put model 32 0 32\n`) }] : [])
      ]
    });
  }

  const school = makeSchool({ host, panel, E, putText, words, back: () => { lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet(); back(); host.frame(shown(), bench.levels); host.returns?.(); } });
  const lower = makeNerves({ host, panel, school, back: () => { lend(); lendLinks(); putText(bench.names.join('\n')); E()._vox_puppet(); goBack(); host.returns?.(); }, saved: () => networks(null, false) });
  return { school: () => school.open(), panel, convert, materialRow, grown: grow, practiceOf, part, bones, joints, reach, grab, drag, drop, moves, motions, nerves, person, bring, cut, pieces, join, automaton, showWords, grow, describe, lend, get busy() { return panel.isOpen; } };
}
