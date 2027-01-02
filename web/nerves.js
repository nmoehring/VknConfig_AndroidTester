// The nerves, without anybody around them: every bone as a strand of nerve, and a small brain on top. A tap on the brain goes into it, to its parts and the wires
// between them, and the arrows go through the stages in which those parts are taught, one after another. Beneath the body are its bones and how far its joints go.
//
// A lower brain is one of the brains of school.js, with lower: { size, trunkline, wires }, bones and bends of its own, and how far its stages are.
function makeNerves({ host, panel, school, back, saved }) {
  const say = w => w[host.english ? 1 : 0];
  const USUAL = { size: 100, trunkline: 32, wires: 16 }, WHOLE = { spine: 3, neck: 2, shoulders: 1, toes: 1, hands: 3 };
  const WAYS = [['前後', 'forward and back'], ['横', 'out to the side'], ['ひねり', 'twist']];
  const EDGES = [['休む所', 'where it rests'], ['楽な端 −', 'easy, one end'], ['楽な端 ＋', 'easy, other end'], ['力で届く −', 'with effort, one end'], ['力で届く ＋', 'with effort, other end'], ['骨の端 −', 'the very end'], ['骨の端 ＋', 'the other end']];
  const BONES = {
    spine: [['背骨', 'Spine'], [[3, ['三つ', 'three parts']], [2, ['二つ', 'two']], [1, ['一つ', 'one']]]],
    neck: [['首', 'Neck'], [[2, ['二つ', 'two parts']], [1, ['一つ', 'one']], [0, ['無し', 'none']]]],
    shoulders: [['肩', 'Shoulders'], [[1, ['鎖骨と肩甲骨', 'collarbone and blade']], [0, ['無し', 'none']]]],
    toes: [['足の指', 'Toes'], [[2, ['親指は別', 'big toe apart']], [1, ['全部一緒', 'all together']]]],
    hands: [['手', 'Hands'], [[3, ['親指・人差し指・残り', 'thumb, pointer, the rest']], [2, ['親指と残り', 'thumb and the rest']], [1, ['一つ', 'one piece']]]]
  };
  const NAMES = { belly: ['腰', 'low back'], spine: ['背中の中', 'middle back'], chest: ['胸', 'chest'], collar: ['肩', 'shoulder blade'], neck: ['首', 'neck'], nape: ['首の上', 'upper neck'], head: ['頭', 'head'], thigh: ['股', 'hip'], shin: ['膝', 'knee'], foot: ['足首', 'ankle'], toes: ['足の指', 'toes'], bigtoe: ['足の親指', 'big toe'], upperarm: ['腕の付け根', 'upper arm'], forearm: ['肘', 'elbow'], hand: ['手首', 'wrist'], thumb1: ['親指', 'thumb'], thumb2: ['親指の先', 'thumb tip'], index1: ['人差し指', 'pointer'], index2: ['人差し指の先', 'pointer tip'], middle1: ['残りの指', 'other fingers'], middle2: ['残りの指先', 'other fingertips'] };
  // Where each place is in the picture, and what goes in and out of it
  const PLACES = {
    cerebrum: { stage: 6, x: 20, y: 8, name: ['大脳', 'Cerebrum'], hears: ['下からの報告。いつか目も。', 'What the lower parts report, later sight.'], says: ['意図。歩く、手を振る。', 'Intent, such as walk or wave.'] },
    midbrain: { bit: 8, stage: 4, x: 20, y: 94, name: ['中脳', 'Midbrain'], hears: ['傾き、体の向き、脳幹と小脳から。いつか目と耳も。', 'Lean and direction, from stem and cerebellum. Later eyes and ears.'], says: ['起き直る、転ぶ前に受け止める。', 'Righting himself, catching a fall.'] },
    stem: { bit: 2, stage: 2, x: 20, y: 180, name: ['脳幹', 'Lower brain stem'], hears: ['内耳、首、胴、足の裏、驚き、脊髄から。', 'Inner ear, neck, trunk, soles, surprise, and the cord.'], says: ['釣り合い、姿勢、頭を水平に。', 'Balance, posture, a level head.'] },
    cord: { bit: 1, stage: 1, x: 20, y: 266, name: ['脊髄', 'Spinal cord'], hears: ['筋肉の曲がり、速さ、力、足の裏、そして動き。', 'How muscles are bent, how fast, how hard they pull, soles, and the motion.'], says: ['すべての筋肉。', 'Every muscle.'] },
    cerebellum: { bit: 4, stage: 3, x: 220, y: 180, name: ['小脳', 'Cerebellum'], hears: ['頼まれたこと、感じたこと、その差。', 'What was asked, what is felt, and how far that is from what was expected.'], says: ['直すこと。', 'Corrections.'] }
  };
  const WIRES = [['cerebrum', 'midbrain', null, 95, 57, 95, 93], ['midbrain', 'stem', 'wires', 95, 143, 95, 179], ['stem', 'cord', 'trunkline', 95, 229, 95, 265], ['stem', 'cerebellum', 'wires', 171, 204, 219, 204], ['cerebellum', 'midbrain', 'wires', 250, 179, 171, 118], ['cord', 'cerebellum', 'wires', 171, 290, 250, 229]];
  const STAGES = [
    [['脊髄：線をつなぎ、手で支えられて動きを真似る', 'Spinal cord: wired up, and led through the motion while a hand holds him'], 1],
    [['脳幹を足す：釣り合い、頭、姿勢', 'Add the brain stem: balance, a level head, posture'], 3],
    [['小脳を足す：筋肉を動かしてもらい、少しずつ手放される', 'Add the cerebellum: his muscles are driven, then let go bit by bit'], 7],
    [['中脳を足す：荒い道で起き直る', 'Add the midbrain: rough ground, righting himself'], 15],
    [['全部一緒に：色々な場所で長く', 'All together: many places, for longer'], 15],
    [['登場人物の練習：大脳と意図。まだ作っていません', 'Character training: the cerebrum and intent. Not built yet'], 15]
  ];
  let b = null, map = null, mode = 'body', stage = 1, place = 'cord', joint = 'thigh', way = 0, edge = 0, turn = 0.5, spots = [], lit = 0;

  const text = () => `bones ${Object.entries(b.bones).map(([k, v]) => `${k} ${v}`).join(' ')}\n${b.bends ?? ''}`;
  function measure() { // The bones as they are now, and all of their joints
    const e = school.engine;
    e.m._body_bones(e.put(text()));
    map = JSON.parse(e.said());
    if (!map.joints[joint]) joint = 'thigh';
  }
  const zone = () => map.joints[joint][way].now;
  function skeleton(angle = null) { // Everything at rest, and the joint that is looked at where its slider is
    const m = school.engine.m, n = map.parts.length, all = new Float32Array(3 * n);
    map.parts.forEach((p, i) => { const own = p.name.split('.')[0], j = map.joints[own]; if (j) for (let w = 0; w < 3; ++w) all[3 * i + w] = own === joint && w === way && angle !== null ? angle : j[w].now[0]; });
    const at = m._body_room(4 * all.length) >> 2; m.HEAPF32.set(all, at);
    const out = m._body_skeleton() >> 2;
    return m.HEAPF32.slice(out, out + 6 * n);
  }
  const stageEl = document.createElement('div');
  stageEl.className = 'nerves';
  const canvas = Object.assign(document.createElement('canvas'), { className: 'strands' }), brain = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  brain.setAttribute('viewBox', '0 0 340 322'); brain.setAttribute('class', 'parts');
  stageEl.append(canvas, brain);
  const H = 300;
  function draw() {
    canvas.hidden = mode !== 'body'; brain.style.display = mode === 'brain' ? '' : 'none';
    if (mode === 'brain') return drawBrain();
    const w = canvas.clientWidth || 360, dpr = Math.min(3, devicePixelRatio || 1);
    canvas.width = w * dpr; canvas.height = H * dpr;
    const g = canvas.getContext('2d'); g.scale(dpr, dpr); g.lineCap = g.lineJoin = 'round';
    const pose = skeleton(edge ? zone()[edge] : null), c = Math.cos(turn), s = Math.sin(turn);
    const flat = (v, i = 0) => [v[i + 2] * c - v[i] * s, v[i + 1]], all = [];
    for (let i = 0; i < pose.length; i += 3) all.push(flat(pose, i));
    const lo = Math.min(...all.map(p => p[1])), hi = Math.max(...all.map(p => p[1])), k = (H - 26) / Math.max(40, hi - lo + 4), mid = all[0][0];
    const to = p => [w / 2 + (p[0] - mid) * k, H - 10 - (p[1] - lo) * k];
    spots = map.parts.map((p, i) => ({ name: p.name, at: to(all[2 * i]), end: to(all[2 * i + 1]), above: p.above }));
    const strand = (a, z, wide, color) => { const [dx, dy] = [z[0] - a[0], z[1] - a[1]]; g.strokeStyle = color; g.lineWidth = wide; g.beginPath(); g.moveTo(...a); g.quadraticCurveTo((a[0] + z[0]) / 2 + dy * 0.06, (a[1] + z[1]) / 2 - dx * 0.06, ...z); g.stroke(); };
    const twigs = (a, z, n, seed, long) => { // Small ones go off to the flesh that isn't there
      const dx = z[0] - a[0], dy = z[1] - a[1], l = Math.hypot(dx, dy); if (l < 6) return;
      for (let i = 0; i < n; ++i) { const f = (i + 0.6) / n, side = (i + seed) % 2 ? 1 : -1, x = a[0] + dx * f, y = a[1] + dy * f, r = long * (0.7 + 0.5 * Math.abs(Math.sin(seed * 7 + i * 3))); strand([x, y], [x + (-dy * side * 0.8 + dx * 0.5) / l * r, y + (dx * side * 0.8 + dy * 0.5) / l * r], 1.1, '#e49ab8'); }
    };
    spots.forEach((p, i) => {
      const own = p.name.split('.')[0], on = own === joint, trunk = /^(belly|spine|chest|neck|nape)$/.test(own), small = /\d$|toe/.test(own), under = spots.filter(o => o.above === i);
      const ends = under.length ? under.map(o => o.at) : own === 'head' ? [] : [p.end];
      for (const z of ends) { twigs(p.at, z, small ? 1 : trunk ? 4 : 5, i, small ? 5 : 11); strand(p.at, z, trunk ? 6 : small ? 2 : 3.6, on ? '#8e2f55' : '#c9527f'); }
    });
    const head = spots.find(p => p.name === 'head'), r = Math.max(13, Math.hypot(head.end[0] - head.at[0], head.end[1] - head.at[1]) * 0.46), x = (head.at[0] + head.end[0]) / 2, y = (head.at[1] + head.end[1]) / 2;
    strand(head.at, [x, y], 5, '#c9527f');
    g.fillStyle = '#b9a2e6'; g.strokeStyle = '#5b4596'; g.lineWidth = 2; g.beginPath(); g.ellipse(x, y, r * 1.25, r, 0, 0, 7); g.fill(); g.stroke();
    g.lineWidth = 1.4; for (const d of [-0.45, 0.02, 0.48]) { g.beginPath(); g.moveTo(x - r * 0.95, y + d * r); g.bezierCurveTo(x - r * 0.4, y + (d - 0.5) * r, x + r * 0.2, y + (d + 0.5) * r, x + r * 0.95, y + (d - 0.1) * r); g.stroke(); }
    spots.brain = { x, y, r: r * 1.25 };
    // The joint, and where it goes: green by itself, yellow with effort, red only when something forces it. The band in blue is what NASA measured
    const i = map.parts.findIndex(p => p.name.split('.')[0] === joint && !p.name.endsWith('.l')), z = zone(), J = spots[i];
    if (J) {
      const long = Math.max(24, Math.min(58, Math.hypot(J.end[0] - J.at[0], J.end[1] - J.at[1]) * 0.9)), point = a => { const q = skeleton(a), h = flat(q, 6 * i), e = flat(q, 6 * i + 3), dx = (e[0] - h[0]) * k, dy = -(e[1] - h[1]) * k, l = Math.hypot(dx, dy) || 1, f = long / Math.max(l, long * 0.35); return [J.at[0] + dx * f, J.at[1] + dy * f]; };
      const arc = (from, till, color, wide) => { if (till - from < 0.5) return; g.strokeStyle = color; g.lineWidth = wide; g.lineCap = 'butt'; g.beginPath(); const n = Math.max(2, Math.ceil((till - from) / 7)); for (let q = 0; q <= n; ++q) { const p = point(from + (till - from) * q / n); if (q) g.lineTo(...p); else g.moveTo(...p); } g.stroke(); g.lineCap = 'round'; };
      arc(z[5], z[3], '#d9483b', 7); arc(z[3], z[1], '#f2a93b', 7); arc(z[1], z[2], '#3fae7d', 7); arc(z[2], z[4], '#f2a93b', 7); arc(z[4], z[6], '#d9483b', 7);
      const [middle, wide] = map.joints[joint][way].nasa; if (wide) arc(middle - wide, middle + wide, '#2f7fa3', 3);
      const mark = (a, color, r) => { const p = point(a); g.fillStyle = color; g.strokeStyle = '#26331f'; g.lineWidth = 1.6; g.beginPath(); g.arc(...p, r, 0, 7); g.fill(); g.stroke(); };
      mark(z[0], '#fff', 4.5); if (edge) mark(z[edge], '#c9527f', 5.5);
    }
    for (const p of spots.slice(1)) { const on = p.name.split('.')[0] === joint; g.fillStyle = on ? '#8e2f55' : '#f7d9e5'; g.strokeStyle = '#8e2f55'; g.lineWidth = 1; g.beginPath(); g.arc(...p.at, on ? 4.5 : 2.4, 0, 7); g.fill(); g.stroke(); }
  }
  function drawBrain() {
    const on = p => PLACES[p].stage <= stage, known = b.taught ?? 0, two = k => say(PLACES[k].name);
    let s = '';
    for (const [a, z, k, x1, y1, x2, y2] of WIRES) {
      const o = on(a) && on(z), n = k ? b.lower[k] : 8;
      s += `<g opacity="${o ? 1 : 0.25}"><line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="#c9527f" stroke-width="${Math.min(9, 1.5 + n / 14)}"/><text x="${x1 === x2 ? 106 : y1 === y2 ? 195 : 216}" y="${x1 === x2 ? (y1 + y2) / 2 + 4 : y1 === y2 ? 197 : y1 < 200 ? 142 : 276}">${n}</text></g>`;
    }
    for (const [k, p] of Object.entries(PLACES)) {
      const w = k === 'cerebellum' ? 112 : 150;
      s += `<g data-k="${k}" role="button" tabindex="0" aria-pressed="${k === place}" opacity="${on(k) ? 1 : 0.35}"><rect x="${p.x}" y="${p.y}" width="${w}" height="48" rx="12" fill="${known >= p.stage ? '#b9a2e6' : '#efe6fb'}" stroke="${k === place ? '#8e2f55' : '#5b4596'}" stroke-width="${k === place ? 3.5 : 1.5}"/><text x="${p.x + w / 2}" y="${p.y + 29}" text-anchor="middle" class="name">${two(k)}</text></g>`;
    }
    brain.innerHTML = s;
  }
  brain.addEventListener('click', e => { const k = e.target.closest('[data-k]')?.dataset.k; if (k) { place = k; panel.draw(); draw(); } });
  brain.addEventListener('keydown', e => { const k = e.target.closest?.('[data-k]')?.dataset.k; if (k && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); place = k; panel.draw(); draw(); brain.querySelector(`[data-k=${k}]`)?.focus(); } });
  let hold = null;
  canvas.addEventListener('pointerdown', e => { hold = { x: e.offsetX, y: e.offsetY, was: turn, id: e.pointerId, moved: false }; });
  canvas.addEventListener('pointermove', e => { if (!hold || e.pointerId !== hold.id) return; const d = e.offsetX - hold.x; if (!hold.moved && Math.abs(d) < 8) return; if (!hold.moved) { hold.moved = true; canvas.setPointerCapture?.(hold.id); } turn = hold.was + d * 0.012; cancelAnimationFrame(lit); lit = requestAnimationFrame(draw); });
  canvas.addEventListener('pointercancel', () => { hold = null; });
  canvas.addEventListener('pointerup', e => {
    const h = hold; hold = null;
    if (!h || h.moved) return;
    const near = spots.brain; if (near && Math.hypot(e.offsetX - near.x, e.offsetY - near.y) < near.r + 10) return zoom(true);
    let best = null, least = 30;
    for (const p of spots.slice(1)) { const d = Math.hypot(p.at[0] - e.offsetX, p.at[1] - e.offsetY); if (d < least) { least = d; best = p; } }
    if (best) { joint = best.name.split('.')[0]; edge = 0; panel.draw(); draw(); }
  });
  const zoom = into => { mode = into ? 'brain' : 'body'; panel.top?.(); panel.draw(); draw(); };
  const go = by => { if (mode === 'body') return zoom(true); stage = Math.max(1, Math.min(6, stage + by)); place = Object.entries(PLACES).find(([, p]) => p.stage === stage)?.[0] ?? place; panel.draw(); draw(); };

  function put(to) { // Moves one edge, and whatever would be in its way
    const z = zone(), up = edge % 2 === 0;
    to = Math.round(Math.max(-200, Math.min(200, to)));
    if (edge === 0) z[0] = Math.max(z[1], Math.min(z[2], to));
    else {
      z[edge] = up ? Math.max(to, z[1] + 1) : Math.min(to, z[2] - 1);
      for (let k = edge + 2; k <= 6; k += 2) z[k] = up ? Math.max(z[k], z[edge]) : Math.min(z[k], z[edge]);
      for (let k = edge - 2; k >= 1; k -= 2) z[k] = up ? Math.min(z[k], z[edge]) : Math.max(z[k], z[edge]);
      z[0] = Math.max(z[1], Math.min(z[2], z[0]));
    }
    keepJoints();
  }
  function keepJoints() {
    b.bends = Object.entries(map.joints).flatMap(([n, ways]) => ways.map((w, i) => w.now.join() === w.people.join() ? '' : `bend ${n} ${['swing', 'lean', 'twist'][i]} rest ${w.now[0]} easy ${w.now[1]} ${w.now[2]} can ${w.now[3]} ${w.now[4]} most ${w.now[5]} ${w.now[6]}\n`)).join('');
    clearTimeout(keepJoints.soon); keepJoints.soon = setTimeout(() => school.keep(b), 400);
  }
  // What a stage is made of. Each can be changed afterwards, like any other list of steps
  function steps(n) {
    const m = school.wear(b.motion, b), own = { trunkline: b.lower.trunkline, wires: b.lower.wires, size: b.lower.size }, made = (kind, more) => school.made(kind, m, { ...own, ...more });
    if (n === 1) return [made('balance', { rounds: 10, lives: 380 }), made('expect', {}), made('copy', { parts: 1, keeps: 1, lead: 0, rounds: 10, seconds: 10 }), made('test', { parts: 1, pupil: 1, held: 5, grounds: 1, seconds: 30, lives: 40 })];
    if (n === 2) return [made('copy', { parts: 3, keeps: 1, lead: 50, rounds: 16, seconds: 10 }), made('test', { parts: 3, pupil: 1, grounds: 1, seconds: 30, lives: 40 })];
    if (n === 3) return [made('copy', { parts: 7, keeps: 1, lead: 50, rounds: 8, seconds: 10 }), made('copy', { parts: 7, keeps: 1, lead: 80, rounds: 10, seconds: 13 }), made('test', { parts: 7, pupil: 1, grounds: 1, seconds: 30, lives: 40 })];
    // Practice goes into a small net on top, which the parts then take in. Practised directly, parts that are connected by few wires lose what they know
    const takesIn = where => [made('copy', { parts: 15, lead: 70, rounds: 10, seconds: 13, grounds: where }), made('expect', {})];
    if (n === 4) return [made('copy', { parts: 15, lead: 90, rounds: 8, seconds: 13 }), made('expect', {}), made('test', { grounds: 1, seconds: 30, lives: 40 }), made('practise', { grounds: 64, minutes: 15, ahead: 99 }), ...takesIn(64), made('test', { grounds: 64, seconds: 60 })];
    if (n === 5) return [made('practise', { grounds: 64, minutes: 40, ahead: 99 }), ...takesIn(64), made('test', { grounds: 64, seconds: 60 })];
    return [];
  }
  const rowsBody = () => {
    const J = map.joints[joint][way], z = J.now, [middle, wide] = J.nasa;
    return [
      { type: 'choice', k: 'joint', name: ['関節（絵を触っても選べます）', 'Joint. Tapping one in the picture works too'], options: Object.keys(map.joints).map(n => [n, NAMES[n] ?? [n, n]]), then: v => { joint = v; edge = 0; panel.draw(); draw(); } },
      { type: 'choice', k: 'way', name: ['向き', 'Which way'], options: WAYS.map((w, i) => [i, w]), then: v => { way = v; edge = 0; panel.draw(); draw(); } },
      { type: 'choice', k: 'edge', name: ['どれを決める', 'What to set'], options: EDGES.map((w, i) => [i, w]), then: v => { edge = v; panel.draw(); draw(); } },
      { k: 'angle', name: ['角度（数字を触ると入力できます）', 'Angle. Tap the number to type it'], from: -200, to: 200, show: a => `${a}°` },
      { type: 'said', now: () => [`緑 ${z[1]}° から ${z[2]}°、力で ${z[3]}° から ${z[4]}°、骨まで ${z[5]}° から ${z[6]}°。${wide ? `青は NASA の休む角度、${middle}° ± ${wide}°。` : ''}`, `Easy ${z[1]}° to ${z[2]}°, with effort ${z[3]}° to ${z[4]}°, the very end ${z[5]}° to ${z[6]}°.${wide ? ` Blue is where NASA saw it rest: ${middle}° ± ${wide}°.` : ''}`] },
      ...(z.join() === J.people.join() ? [] : [{ type: 'button', name: ['この関節を元に戻す', 'This joint as it was'], act: () => { J.now = J.people.slice(); keepJoints(); panel.draw(); draw(); } }]),
      { type: 'heading', name: ['骨', 'Bones'] },
      { type: 'note', name: [`今は ${map.parts.length} 個。簡単にすると練習が速くなります。変えると、それまでに習ったことは合わなくなります。`, `${map.parts.length} of them now. Simpler ones make practice faster. What it has learned so far won’t fit once this is changed.`] },
      ...Object.entries(BONES).map(([k, [name, options]]) => ({ type: 'choice', k: `bones_${k}`, name, options, then: v => changeBones(k, v) }))
    ];
  };
  function changeBones(k, v) {
    if (b.bones[k] === v) return;
    const was = b.bones[k], act = () => { b.bones = { ...b.bones, [k]: v }; if (b.mind && k !== 'hands') { b.versions = []; b.mind = null; b.taught = 0; b.log = []; b.steps = []; } school.keep(b); measure(); panel.draw(); draw(); };
    if (!b.mind || k === 'hands') return act(); // Hands see to their fingers by themselves, so nothing is lost there
    panel.close();
    panel.open({ title: ['骨を変えますか', 'Change its bones?'], values: {}, rows: () => [{ type: 'note', name: ['この脳が習ったことは、新しい骨には合いません。写しを残して変えることもできます。', 'What this brain has learned won’t fit the new bones. You can also keep a copy of it as it is.'] },
      { type: 'button', name: ['写しを残して変える', 'Keep a copy, and change it'], act: () => { school.copy(b); panel.close(); act(); show(); } }, { type: 'button', name: ['そのまま変える', 'Change it, and forget what it learned'], act: () => { panel.close(); act(); show(); } }], cancel: () => { b.bones[k] = was; show(); } });
  }
  const rowsBrain = () => {
    const p = PLACES[place], s = STAGES[stage - 1], known = b.taught ?? 0;
    return [
      { type: 'note', name: [`${p.name[0]}。入る：${p.hears[0]} 出る：${p.says[0]}`, `${p.name[1]}. In: ${p.hears[1]} Out: ${p.says[1]}`] },
      ...(stage === 6 ? [] : [
        { type: 'item', folder: true, name: [`動き：${school.title(b.motion)}`, `Motion: ${school.title(b.motion)}`], about: say(['変える', 'change']), act: () => { panel.close(); school.pick(show, m => { b.motion = m; school.keep(b); show(); }); } },
        ...(stage > known + 1 ? [{ type: 'note', name: [`先に段階 ${known + 1} を教えるのがお勧めです。`, `Best taught after stage ${known + 1}, which isn’t done yet.`] }] : []),
        { type: 'button', name: [`段階 ${stage} を教える`, `Teach stage ${stage}`], act: () => { panel.close(); b.steps = steps(stage); school.keep(b); leave(); school.run(b, { stage, after: () => { b.taught = Math.max(b.taught ?? 0, stage); stage = Math.min(5, stage + 1); place = Object.entries(PLACES).find(([, p]) => p.stage === stage)?.[0] ?? place; school.keep(b); show(); }, back: show }); } },
        { type: 'button', name: ['段階の中身を見て変える', 'Look at its steps, and change them'], act: () => { panel.close(); b.steps = steps(stage); school.keep(b); leave(); school.one(b, show); } }
      ]),
      ...(b.log.length ? [{ type: 'note', name: [`最後の試験：${school.every(school.lastTest(b)?.every)}`, `Last test: ${school.every(school.lastTest(b)?.every)}.`] }] : []),
      { type: 'heading', name: ['つながり', 'Connections'] },
      { type: 'note', name: ['これは始めの値です。習ったあとに変えると、習い直しになります。', 'These are only where it begins. Changing them after it has learned means learning again.'] },
      { k: 'trunkline', name: ['脊髄と脳幹の間の線、片道', 'Wires between cord and stem, each way'], from: 4, to: 128 },
      { k: 'wires', name: ['他の間の線、片道', 'Wires between the others, each way'], from: 2, to: 64 },
      { k: 'size', name: ['神経の数', 'How many neurons'], from: 25, to: 200, show: a => `${a}%` }
    ];
  };
  const stageRow = document.createElement('div');
  stageRow.className = 'stages';
  const arrow = (by, name, d) => { const a = Object.assign(document.createElement('button'), { onclick: () => go(by) }); a.setAttribute('aria-label', say(name)); a.innerHTML = `<svg viewBox="0 0 20 20" width="18" height="18" aria-hidden="true"><path d="${d}" fill="none" stroke="currentColor" stroke-width="3"/></svg>`; return a; }, words = Object.assign(document.createElement('p'), {});
  words.setAttribute('aria-live', 'polite');
  const leave = () => { document.getElementById('panel').classList.remove('tall'); };
  function show() {
    measure();
    document.getElementById('panel').classList.add('tall');
    const values = { angle: 0 };
    stageRow.replaceChildren(arrow(-1, ['前の段階', 'Stage before'], 'M13 3 6 10l7 7'), words, arrow(1, ['次の段階', 'Next stage'], 'M7 3l7 7-7 7'));
    panel.open({
      title: [b.name, b.name], values,
      rows: v => {
        Object.assign(v, { joint, way, edge, angle: zone()[edge], ...b.lower }, Object.fromEntries(Object.entries(b.bones).map(([k, n]) => [`bones_${k}`, n])));
        words.textContent = mode === 'body' ? say(['脳を触るか矢印で中へ。', 'Tap the brain, or an arrow, to go inside.']) : `${say([`段階 ${stage}/6`, `Stage ${stage} of 6`])}: ${say(STAGES[stage - 1][0])}`;
        requestAnimationFrame(draw);
        return [{ type: 'stage', stage: stageEl }, { type: 'stage', stage: stageRow },
          ...(mode === 'brain' ? [{ type: 'button', name: ['← 体全体', '← Whole body'], act: () => zoom(false) }, ...rowsBrain()] : rowsBody()),
          { type: 'heading', name: ['この神経', 'These nerves'] },
          { type: 'button', name: ['他の下の脳', 'Other lower brains'], act: () => { panel.close(); others(); } },
          { type: 'button', name: ['動きごとの古い神経', 'Older nerves, made for one motion each'], act: () => { panel.close(); leave(); saved(); } }];
      },
      change(v) {
        if (mode === 'body') { if (v.angle !== zone()[edge]) { put(v.angle); draw(); } return; }
        const next = { size: v.size, trunkline: v.trunkline, wires: v.wires };
        if (Object.keys(next).some(k => next[k] !== b.lower[k])) { b.lower = next; school.keep(b); drawBrain(); }
      },
      cancel: () => { leave(); back(); }
    });
    draw();
  }
  function others() {
    panel.open({
      title: ['下の脳', 'Lower brains'], values: {},
      rows: () => [{ type: 'button', name: ['新しい下の脳', 'A fresh one'], act: () => { panel.close(); b = make(); show(); } },
        ...mine().map(o => ({ type: 'item', name: o.name, on: o === b, about: `${say(['段階', 'stage'])} ${o.taught ?? 0}/6`, act: () => { panel.close(); b = o; show(); } }))],
      cancel: show
    });
  }
  const mine = () => school.brains.filter(o => o.lower);
  const make = () => { const n = mine().length + 1, o = { ...school.fresh(say([`下の脳 ${n}`, `Lower brain ${n}`]), school.first()), lower: { ...USUAL }, bones: { ...WHOLE }, bends: '', taught: 0 }; school.keep(o); return o; };
  async function open() {
    if (!await school.ready()) return;
    b = mine()[0] ?? make(); mode = 'body'; stage = Math.min(5, (b.taught ?? 0) + 1);
    show();
  }
  return { open };
}
