// Teaching a whole body, from nothing (VoxSchool.hpp, in body.js). There are as many brains as one likes, each with its own list of steps, which can be put in any
// order, changed, and gone back from. Whoever teaches decides; nothing here knows the right way.
//
// A step: { kind, motion, and what was chosen for it }. A brain: { id, name, mind, steps, log, versions, made }. They are kept in this device's database.
function makeSchool({ host, panel, E, putText, words, back }) {
  const KINDS = ['balance', 'expect', 'copy', 'practise', 'test'];
  const ABOUT = {
    balance: [['釣り合いを求める', 'Work out balance'], ['何をするとどうなるかを、たくさんの小さな試しから求めます。練習用の車輪です。ゼロから始めるならこれが最初です。', 'Many small trials show what comes of what, and from that, what to do in every moment. These are training wheels, and the quickest start from nothing.']],
    expect: [['感じを覚える', 'Get to know how it feels'], ['うまくいっている時、耳、足の裏、筋肉がどう感じるかと、その幅を覚えます。驚きはここから来ます。', 'How ears, soles and muscles feel when all is well, and how much that differs. Surprise comes from this. Each motion needs it once.']],
    copy: [['神経に写して車輪を外す', 'Copy into nerves, wheels off'], ['今できることの全部を、一つの新しい神経に写します。終わると車輪も上の神経も外れます。', 'One new set of nerves learns to say all that it can do now. Afterwards the wheels and whatever was on top are gone.']],
    practise: [['練習する', 'Practise'], ['上に重ねた小さな神経が色々試し、うまくいったことを増やします。', 'A small set of nerves on top tries things, and does more often what went better.']],
    test: [['試験する', 'Test'], ['見たことのない場所で、震えなしで。何も学びません。', 'In places that it has never seen, without trying anything. It learns nothing from this.']]
  };
  const USUAL = { grounds: 1, rough: 100, turns: 0, sway: 30, seconds: 13, tremble: 35, effort: 10, ahead: 98, rate: 30, legs: 0, trunk: 0, arms: 0, head: 0, senses: 127, wide: 128, deep: 64, lives: 60, minutes: 10, rounds: 6, wider: 0, parts: 0, trunkline: 32, wires: 16, size: 100, lead: 50, held: 0, pupil: 0, keeps: 0 };
  const FIRST = { balance: { rounds: 10, lives: 380 }, expect: { rounds: 1, lives: 60 }, copy: { rounds: 24, lives: 50, wide: 256, deep: 128, seconds: 10 }, practise: { minutes: 20 }, test: { rounds: 1, lives: 60, seconds: 60, grounds: 64 } };
  const GROUNDS = [['平ら', 'level'], ['下りの段', 'steps down'], ['上りの段', 'steps up'], ['下り坂', 'downhill'], ['上り坂', 'uphill'], ['でこぼこ', 'bumpy'], ['全部まざった道', 'a course of all']];
  const SENSES = [['関節の曲がり', 'how joints are bent'], ['関節の速さ', 'how they turn'], ['耳と胴', 'inner ear and trunk'], ['足の裏', 'soles'], ['驚き', 'surprise'], ['次の動き', 'what comes next'], ['筋肉の力', 'muscles']];
  const made = (kind, motion, from = {}) => ({ kind, motion, ...USUAL, ...FIRST[kind], ...from });
  const PARTS = [['脊髄', 'cord'], ['脳幹', 'stem'], ['小脳', 'cerebellum'], ['中脳', 'midbrain']];
  // A motion for somebody with these bones and joints. Whoever learned before bones could be chosen has the ones from then
  const OLD = { spine: 3, neck: 2, shoulders: 0, toes: 1, hands: 1 }, NEW = { spine: 3, neck: 2, shoulders: 1, toes: 1, hands: 3 };
  const bare = m => m.replace(/^(bones|bend) .*\n?/gm, '').replace(/\n*$/, '\n');
  const wear = (motion, b) => b.bones ? `${bare(motion)}bones ${Object.entries(b.bones).map(([k, v]) => `${k} ${v}`).join(' ')}\n${b.bends ?? ''}` : bare(motion);
  const plainHands = motion => motion.replace(/^(bones .*hands )\d/m, '$11'); // Nerves aren't told of fingers, so those who only practise go without. It is a third faster
  const line = s => `grounds ${s.grounds} rough ${s.rough / 100} turns ${s.turns} sway ${s.sway / 100} seconds ${s.seconds} tremble ${s.tremble / 1000} effort ${s.effort / 100} ahead ${s.ahead / 100 - (s.ahead === 100 ? 0.005 : 0)} rate ${s.rate / 1e5} legs ${s.legs / 100} trunk ${s.trunk / 100} arms ${s.arms / 100} head ${s.head / 100} senses ${s.senses} wide ${s.wide} deep ${s.deep} parts ${s.parts} trunkline ${s.trunkline} wires ${s.wires} size ${s.size / 100} lead ${s.lead / 100} held ${s.held / 100} pupil ${s.pupil} keeps ${s.keeps}`;
  const say = w => w[host.english ? 1 : 0], title = text => /^motion (.+)$/m.exec(text)?.[1].split(' / ').at(host.english ? -1 : 0).trim() ?? '?';
  const list = bits => GROUNDS.filter((_, i) => bits >>> i & 1).map(say).join(', ');

  // --- what is kept
  const KEY = 'graphilator-minds';
  let base = null, brains = [], ready = null;
  const ask = r => new Promise((done, no) => { r.onsuccess = () => done(r.result); r.onerror = () => no(r.error); });
  const load = () => ready ??= (async () => {
    try {
      base = await new Promise((done, no) => { const r = indexedDB.open(KEY, 1); r.onupgradeneeded = () => r.result.createObjectStore('minds', { keyPath: 'id' }); r.onsuccess = () => done(r.result); r.onerror = () => no(r.error); });
      brains = (await ask(base.transaction('minds').objectStore('minds').getAll())).filter(b => b && typeof b.name === 'string' && Array.isArray(b.steps));
      brains.sort((a, b) => b.made - a.made);
    } catch (error) { console.warn('Brains are only kept until this is closed:', error); base = null; }
  })();
  async function keep(b) {
    if (!brains.includes(b)) brains.unshift(b);
    if (!base) return;
    try { await ask(base.transaction('minds', 'readwrite').objectStore('minds').put(b)); } catch (error) { console.warn(error); host.tell(['この端末に残せませんでした。', "This device couldn't keep it."]); }
  }
  async function forget(b) { brains = brains.filter(o => o !== b); if (base) await ask(base.transaction('minds', 'readwrite').objectStore('minds').delete(b.id)); }
  const fresh = (name, motion) => ({ id: `m${Date.now().toString(36)}${Math.floor(Math.random() * 1e4).toString(36)}`, name, motion, mind: null, steps: [], log: [], versions: [], made: Date.now(), bones: { ...NEW }, bends: '' });

  // --- body.js: one here, to be looked at, and one for each helper. The first helper only learns, all the others live.
  let engine = null;
  const text8 = new TextEncoder(), plain8 = new TextDecoder();
  const wraps = m => ({
    put(t) { const b = typeof t === 'string' ? text8.encode(t) : t, at = m._body_room(b.length); m.HEAPU8.set(b, at); return b.length; }, // Making room can move everything, so that comes first
    said() { const at = m._body_said(); return plain8.decode(m.HEAPU8.slice(at, at + m._body_said_length())); },
    m
  });
  async function wake() {
    if (engine) return engine;
    if (!window.Learner) await new Promise((done, no) => document.head.append(Object.assign(document.createElement('script'), { src: 'body.js', onload: done, onerror: () => no(new Error('body.js')) })));
    return engine = wraps(await Learner());
  }
  const HELPER = `
let m;
const put = t => { const b = typeof t === 'string' ? new TextEncoder().encode(t) : t, at = m._body_room(b.length); m.HEAPU8.set(b, at); return b.length; };
const said = () => { const at = m._body_said(); return new TextDecoder().decode(m.HEAPU8.slice(at, at + m._body_said_length())); };
const mind = () => { const n = m._body_mind_bytes(), at = m._body_mind(); return m.HEAPU8.slice(at, at + n); };
onmessage = async ({ data: d }) => {
  try {
    if (!m) m = await Learner();
    if (d.motion) { if (!m._body_begin(put(d.motion))) throw new Error(said()); }
    if (d.set) m._body_set(put(d.set));
    if (d.mind && !m._body_become(put(d.mind))) throw new Error('mind');
    if (d.forgets) m._body_forgets(d.forgets);
    if (d.begins !== undefined) m._body_begins(d.begins, d.seed);
    if (d.graduates) m._body_graduates();
    if (d.rows) { for (const r of d.rows) { const at = m._body_room(4 * r.length) >> 2; m.HEAPF32.set(r, at); m._body_hears(d.kind, r.length); } }
    if (d.learns) { m._body_learns(d.kind); const s = said(); m._body_about(); return postMessage({ said: s, about: JSON.parse(said()), mind: mind() }); }
    if (d.lives) {
      const rows = d.lives.map(seed => { const at = m._body_lives(d.kind, seed) >> 2; return m.HEAPF32.slice(at, at + m._body_rows()); });
      return postMessage({ rows }, rows.map(r => r.buffer));
    }
    postMessage(d.wants ? { mind: mind() } : { fine: true });
  } catch (error) { postMessage({ failed: String(error?.message ?? error) }); }
};`;
  async function team(many) {
    const code = await (await fetch('body.js')).text(), url = URL.createObjectURL(new Blob([code, HELPER], { type: 'text/javascript' }));
    const all = Array.from({ length: many }, () => {
      const w = new Worker(url);
      let waits = null;
      w.onmessage = ({ data }) => { const d = waits; waits = null; if (data.failed) d?.no(new Error(data.failed)); else d?.done(data); };
      w.onerror = e => { waits?.no(new Error(e.message || 'worker')); waits = null; };
      return { ask: (message, moves = []) => new Promise((done, no) => { waits = { done, no }; w.postMessage(message, moves); }), stop() { w.terminate(); waits?.no(new Error('stopped')); waits = null; } };
    });
    setTimeout(() => URL.revokeObjectURL(url), 60000);
    return all;
  }
  const numbers = said => Object.fromEntries([...said.matchAll(/([a-z]+) (-?[\d.]+(?:e-?\d+)?)/g)].map(m => [m[1], +m[2]]));

  // --- one step after another. on: told what goes on. Gives back a hand to stop it with
  function teach(b, steps, on) {
    const S = { over: false, skip: false, paused: false, step: 0, said: {}, round: 0, began: performance.now(), points: [], mind: b.mind, about: null, left: 1 };
    let all = [];
    const seeds = () => Math.floor(Math.random() * 2e9), pause = ms => new Promise(done => setTimeout(done, ms));
    S.stop = () => { S.over = true; all.forEach(w => w.stop()); };
    S.next = () => { S.skip = true; };
    const lives = async (kind, n) => { // Shared out, a few at a time
      const seed = seeds(), left = Array.from({ length: n }, (_, i) => (seed + i) | 0), out = [], share = Math.max(1, Math.round(n / (all.length - 1) / 4));
      await Promise.all(all.slice(1).map(async w => { while (left.length && !S.over) out.push(...(await w.ask({ kind, lives: left.splice(0, share) })).rows); }));
      return out;
    };
    const one = async (kind, n) => { // One round: everybody lives with this mind, and one learns from it
      await Promise.all(all.slice(1).map(w => w.ask(S.mind ? { mind: S.mind } : { forgets: 15 })));
      const rows = await lives(kind, n);
      return all[0].ask({ kind, rows, learns: true }, rows.map(r => r.buffer));
    };
    const tries = async s => { // A test, in between or as a step of its own
      const set = line({ ...s, seconds: s.kind === 'test' ? s.seconds : 30, grounds: s.kind === 'practise' ? s.grounds : s.grounds });
      const mind = S.mind;
      await Promise.all(all.map(w => w.ask({ set })));
      await Promise.all(all.slice(1).map(w => w.ask({ mind })));
      const judge = all[1], rows = await lives(4, s.kind === 'test' ? s.lives : 40);
      await judge.ask({ set, begins: 4, seed: 1 }); // Not the one who learns: that one is in the middle of something
      const r = numbers((await judge.ask({ kind: 4, rows, learns: true })).said);
      await Promise.all(all.map(w => w.ask({ set: line(s) })));
      return r;
    };
    (async () => {
      const many = Math.max(2, Math.min(7, (navigator.hardwareConcurrency || 4) - (on.light() ? 0 : 1)));
      all = await team(many);
      for (S.step = 0; S.step < steps.length && !S.over; ++S.step) {
        const s = { ...steps[S.step] }, kind = KINDS.indexOf(s.kind), began = performance.now(), done = () => s.kind === 'practise' ? (performance.now() - began) / 60000 / s.minutes : S.round / s.rounds;
        S.skip = false; S.round = 0; S.left = 1; S.now = s; on.changed();
        await Promise.all(all.map(w => w.ask({ motion: plainHands(wear(s.motion, b)), set: line(s) })));
        await all[0].ask(S.mind ? { mind: S.mind } : { forgets: 15 });
        let result = null, best = null;
        if (s.kind === 'test') result = await tries(s);
        else {
          await all[0].ask({ begins: kind, seed: seeds() });
          if (s.kind === 'practise') { const t = await tries(s); best = { every: t.every, mind: S.mind }; S.points.push(t.every); S.tested = t; on.round(); } // Practice never leaves him worse than he was
          while (!S.over && !S.skip && done() < 1) {
            if (S.paused) { await pause(200); continue; }
            const got = await one(kind, s.lives);
            S.mind = got.mind; S.about = got.about; S.said = numbers(got.said); ++S.round;
            if (/^(too|nothing|it came)/.test(got.said)) S.said.trouble = got.said;
            S.left = Math.max(0, 1 - done());
            if (s.kind === 'practise' && (S.round % 15 === 0 || done() >= 1)) { // How it really does, and the best is kept
              const t = await tries(s);
              S.points.push(t.every); S.tested = t;
              if (!best || t.every > best.every) best = { every: t.every, mind: S.mind };
              // Ranges get wider once it copes as well as it is asked to
              if (s.wider && t.every >= s.wider) { s.arms = Math.min(150, s.arms + 5); s.head = Math.min(150, s.head + 5); best = { every: 0, mind: S.mind }; await Promise.all(all.map(w => w.ask({ set: line(s) }))); }
            }
            if (kind === 0 && S.round > 1) { // The last round of balance isn't always the best one. Once nobody falls any more, that is enough
              const t = await tries({ ...s, grounds: 1, parts: 0, pupil: 0, held: 0 });
              S.points.push(t.every); S.tested = t;
              if (!best || t.every > best.every) best = { every: t.every, mind: S.mind };
              if (t.falls === 0) { on.round(); break; }
            }
            on.round();
          }
          if (S.over) break;
          if (s.kind === 'copy' && !s.keeps) { const got = await all[0].ask({ graduates: true, wants: true }); S.mind = got.mind; }
          if (best && best.mind !== S.mind) { S.mind = best.mind; }
          result = s.kind === 'practise' ? S.tested ?? S.said : S.said;
        }
        if (S.over) break;
        await on.stepped(s, S.mind, result, Math.round((performance.now() - began) / 1000));
      }
      all.forEach(w => w.stop());
      if (!S.over) { S.over = true; on.finished(); }
    })().catch(error => { const mine = !S.over; S.over = true; all.forEach(w => w.stop()); if (mine) { console.error(error); on.failed(error); } });
    return S;
  }

  // --- looking at it
  // The motion as it should be, as a pale body: 1 beside him, 0 not at all, 2 right where he is
  const GHOSTS = [[1, ['横に', 'beside him']], [2, ['重ねて', 'over him']], [0, ['無し', 'off']]];
  let ghost = 1;
  const ghostRow = { type: 'choice', k: 'ghost', name: ['お手本の姿', 'How it should look'], options: GHOSTS, then: v => { ghost = v; } };
  let looks = 0, shownMotion = '', seen = null, framed = false, wasIn = 0;
  const big = () => 7;
  function shows(motion, settings, mind) { // mind: bytes, or null for nobody yet
    const e = engine;
    if (motion !== shownMotion) { if (!e.m._body_begin(e.put(motion))) return host.tell([e.said(), e.said()]); shownMotion = motion; putText(motion); E()._vox_learner_bones(); }
    if (settings) e.m._body_set(e.put(settings));
    if (mind) e.m._body_become(e.put(mind)); else e.m._body_forgets(15);
  }
  function look() {
    const m = engine.m, at = m._body_picture([1000, 30, 0][ghost]) >> 2, n = m._body_rows();
    const to = E()._vox_learner(n) >> 2;
    E().HEAPF32.set(m.HEAPF32.subarray(at, at + n), to);
    if (!E()._vox_learner_show(big(), 0)) return;
    host.look(words(1), big(), 0);
    if (!framed) { framed = true; host.frame(words(1), big()); }
    const s = m._body_seen() >> 3; seen = { lasted: m.HEAPF64[s], falls: m.HEAPF64[s + 1], surprise: m.HEAPF64[s + 2] };
  }
  function watch(dark) { // dark(): whether it is too much to draw just now
    cancelAnimationFrame(looks); framed = false; wasIn = 0;
    const tick = t => {
      looks = requestAnimationFrame(tick);
      if (document.hidden || dark() || t - wasIn < 66 || !shownMotion) return;
      engine.m._body_shows(Math.min(6, Math.max(1, Math.round((wasIn ? t - wasIn : 66) * 0.03)))); wasIn = t;
      look();
    };
    looks = requestAnimationFrame(tick);
  }
  const unwatch = () => { cancelAnimationFrame(looks); looks = 0; };
  const leave = () => { unwatch(); back(); };

  // --- the screens
  const ago = s => s < 90 ? `${s} s` : `${Math.round(s / 60)} min`, every = v => v === undefined ? '…' : host.english ? `a fall every ${v < 100 ? v.toFixed(1) : Math.round(v)} s` : `${v < 100 ? v.toFixed(1) : Math.round(v)} 秒に一度転ぶ`;
  const lastTest = b => b.log.findLast(l => l.every !== undefined && ['test', 'practise'].includes(l.kind));
  const people = () => [...new Set([...(host.bench.motions ?? []).map(host.library.long), ...host.motions()])].filter(t => !/^(free|legs)\b/m.test(t) && !/Trot|Slither/.test(title(t)));
  async function open() {
    try { await Promise.all([load(), wake()]); } catch (error) { console.error(error); return host.tell(['この端末では動きません。ブラウザーの部分（WebView）が古いようです。', 'This device can’t run it. Its browser part (WebView) seems too old.']); }
    home();
  }
  function home() {
    unwatch();
    panel.open({
      title: ['全身に教える', 'Teach a whole body'], values: {},
      rows: () => [
        { type: 'note', name: ['重さのある体が、ゼロから動きを覚えます。頭脳はいくつでも持てます。写して別の道を試せます。', 'A body with weight, and bones that you can choose under nerves, learns a motion from nothing. Keep as many brains as you like, and copy one to try another way with it.'] },
        { type: 'button', name: ['新しい頭脳', 'A fresh brain'], act: () => { panel.close(); pick(home, motion => { const b = fresh(`${title(motion)} ${brains.length + 1}`, motion); keep(b); one(b); }); } },
        ...brains.filter(b => !b.lower).map(b => ({ type: 'item', folder: true, name: b.name, about: `${title(b.motion)} · ${b.log.length ? every(lastTest(b)?.every) : say(['まだ何も知らない', 'knows nothing yet'])}`, act: () => { panel.close(); one(b); } }))
      ],
      cancel: leave
    });
  }
  function pick(up, then) { // A motion to learn
    const all = people(), everything = () => { panel.close(); unwatch(); host.library.choose(text => part(text, up, then), () => pick(up, then), player()); };
    panel.open({ title: ['どの動きを', 'Which motion?'], values: {}, rows: () => [{ type: 'note', name: ['同じ動きを何度でも練習できるものと、一度で終わるものがあります。歩きから始めるのが一番です。', 'Some go round and round, others are done once. Walking is the best one to begin with.'] },
      { type: 'button', name: ['記録の図書館から選ぶ（2,500 以上）', 'Choose from the whole library, over 2,500 recordings'], act: everything },
      ...all.map(t => ({ type: 'item', name: title(t), about: /^loop$/m.test(t) ? say(['くり返す', 'goes round']) : say(['一度', 'once']), act: () => { panel.close(); part(t, up, then); } }))], cancel: up });
  }
  // A motion on the learner's body, over and over
  function player() {
    let about = null, began = 0, run = 0, was = 0, framed_ = false;
    const tick = t => {
      run = requestAnimationFrame(tick);
      if (!about || t - was < 80 || document.hidden) return;
      was = t; E()._vox_motion_show(((t - began) / 1000) % (about.seconds + (about.loops ? 0 : 0.6)), big(), 0);
      host.look(words(1), big(), 0);
      if (!framed_) { framed_ = true; host.frame(words(1), big()); }
    };
    return {
      show(text) {
        putText(wear(text, { bones: NEW })); E()._vox_learner_bones(); E()._vox_learner(0);
        putText(text); if (E()._vox_motion()) { about = null; return host.tell([read(), read()]); }
        about = JSON.parse(read()); began = performance.now();
        if (!run) run = requestAnimationFrame(tick);
      },
      stop() { cancelAnimationFrame(run); run = 0; shownMotion = ''; }
    };
  }
  const read = () => { const at = E()._vox_text(-1); return plain8.decode(E().HEAPU8.slice(at, at + E()._vox_text_length())); };
  const LONGEST = 6; // Seconds. Every moment of it needs its own balance, so what is longer takes very long to learn
  function part(text, up, then) { // Only some of a long one, or something that goes round
    const long = +(/^seconds ([\d.]+)/m.exec(text)?.[1] ?? 1), loops = /^loop$/m.test(text);
    if (loops || long <= LONGEST && long < 2.5) return then(text);
    const seen_ = player(), v = { from: 0, to: Math.round(Math.min(long, LONGEST) * 10), round: 0 };
    const cut = () => { putText(wear(text, { bones: NEW })); E()._vox_learner_bones(); E()._vox_learner(0); putText(text); if (E()._vox_motion()) return text; const from = Math.min(v.from, v.to - 5) * 10; E()._vox_motion_part(Math.max(0, from), v.to * 10, v.round); const w = title(text); return read().replace(/^motion .*$/m, `motion ${w} ${(from / 100).toFixed(1)}-${(v.to / 10).toFixed(1)}`); };
    const again = () => { if (v.to - v.from > LONGEST * 10) v.from = v.to - LONGEST * 10; if (v.to - v.from < 5) v.from = Math.max(0, v.to - 5); seen_.show(cut()); };
    panel.open({
      title: [title(text), title(text)], values: v, ok: ['これを習う', 'Learn this'],
      rows: () => [
        { type: 'note', name: [`全部で ${long.toFixed(1)} 秒。習えるのは一度に ${LONGEST} 秒までです。`, `It is ${long.toFixed(1)} s long. Up to ${LONGEST} s can be learned at once, so choose the part that you want.`] },
        { k: 'from', name: ['ここから', 'From'], from: 0, to: Math.max(1, Math.floor(long * 10) - 5), show: a => `${(a / 10).toFixed(1)} s` },
        { k: 'to', name: ['ここまで', 'Until'], from: 5, to: Math.floor(long * 10), show: a => `${(a / 10).toFixed(1)} s` },
        { type: 'choice', k: 'round', name: ['終わったら', 'At its end'], options: [[0, ['止まる', 'it stops']], [1, ['始めに戻る', 'it goes round']]] }
      ],
      change: again,
      done() { const t = cut(); seen_.stop(); then(t); },
      cancel() { seen_.stop(); pick(up, then); }
    });
    again();
  }
  let leaves = null; // Where somebody came from who only wants to change the steps
  function one(b) { // A brain: what it is, what it did, and what it will do
    let about = null, asked = false;
    const tell = () => { shows(wear(b.motion, b), line(made('test', b.motion, { grounds: 1, seconds: 60, ...(b.unfinished ? { pupil: 1, parts: b.unfinished } : {}) })), b.mind); engine.m._body_about(); about = JSON.parse(engine.said()); };
    tell(); watch(() => false);
    const again = () => panel.draw(), over = act => { panel.close(); act(); };
    const shape = a => a.length ? a.join(' → ') : say(['なし', 'none']);
    panel.open({
      title: [b.name, b.name], values: { ghost },
      rows: () => [
        ghostRow,
        { type: 'said', now: () => [`神経 ${shape(about.first)}・上に ${shape(about.top)}・つながり ${about.connections.toLocaleString('en')}・車輪 ${about.wheels ? '有り' : '無し'}・感じ ${about.feels ? '覚えた' : 'まだ'}`, `Nerves ${shape(about.first)}. On top ${shape(about.top)}. ${about.connections.toLocaleString('en')} connections. Training wheels ${about.wheels ? 'on' : 'off'}. ${about.feels ? 'Knows how it feels.' : 'Doesn’t know yet how it feels.'}`] },
        { type: 'heading', name: ['これからの練習', 'What it will do'] },
        ...(b.steps.length ? [] : [{ type: 'note', name: ['まだ何もありません。一つずつ足すか、分かっている道から始めて変えてください。', 'Nothing yet. Add steps one by one, or begin with a way that is known to work and change it.'] }]),
        ...b.steps.map((s, i) => ({ type: 'item', name: [`${i + 1}. ${ABOUT[s.kind][0][0]}`, `${i + 1}. ${ABOUT[s.kind][0][1]}`], about: brief(s), act: () => over(() => edit(b, i)) })),
        { type: 'button', name: ['段階を足す', 'Add a step'], act: () => over(() => kinds(b)) },
        ...(b.steps.length ? [{ type: 'button', name: ['始める', 'Start'], act: () => over(() => run(b)) }] : [{ type: 'button', name: ['分かっている道を入れる', 'Put in the way that is known to work'], act: () => { b.steps = known(b.motion); keep(b); again(); } }]),
        ...(b.log.length ? [{ type: 'heading', name: ['した練習', 'What it did'] }, ...b.log.slice(-12).reverse().map((l, i) => ({ type: 'item', name: ABOUT[l.kind][0], about: [title(l.motion), l.every !== undefined ? every(l.every) : '', ago(l.took)].filter(Boolean).join(' · '), act: () => over(() => past(b, b.log.length - 1 - i)) }))] : []),
        { type: 'heading', name: ['この頭脳', 'This brain'] },
        { type: 'button', name: ['写して別の道を試す', 'Copy it, to try another way'], act: () => over(() => { const c = { ...fresh(`${b.name} +`, b.motion), mind: b.mind, steps: b.steps.map(s => ({ ...s })), log: b.log.slice(), versions: b.versions.slice(-1) }; keep(c); one(c); }) },
        { type: 'button', name: ['名前を変える', 'Rename it'], act: () => over(() => { const v = { name: b.name }; panel.open({ title: ['名前', 'Name'], values: v, ok: ['決める', 'Keep'], rows: () => [{ type: 'search', k: 'name', name: ['名前', 'Name'], then() {} }], done(v) { b.name = v.name.trim().slice(0, 40) || b.name; keep(b); one(b); }, cancel: () => one(b) }); }) },
        ...(about.top.length ? [{ type: 'button', name: ['上の神経を外す', 'Take away what is on top'], act: () => without(1) }] : []),
        ...(about.wheels ? [{ type: 'button', name: ['車輪を外す', 'Take the training wheels off'], act: () => without(2) }] : []),
        { type: 'button', name: asked ? ['本当に消す', 'Yes, delete it for good'] : ['消す', 'Delete'], act: () => { if (!asked) { asked = true; return again(); } over(async () => { await forget(b); home(); }); } }
      ],
      cancel: () => { const l = leaves; leaves = null; if (l) l(); else home(); }
    });
    function without(what) {
      if (!b.mind) return;
      b.versions = [...b.versions, { mind: b.mind, at: b.log.length, why: 'before' }].slice(-6);
      shows(wear(b.motion, b), null, b.mind); engine.m._body_forgets(what);
      const n = engine.m._body_mind_bytes(), at = engine.m._body_mind();
      b.mind = engine.m.HEAPU8.slice(at, at + n); keep(b); tell(); again();
    }
  }
  function past(b, i) { // One thing it did, and the brain as it was then
    const l = b.log[i], v = b.versions.find(v => v.at === i + 1);
    panel.open({
      title: ABOUT[l.kind][0], values: {},
      rows: () => [
        { type: 'note', name: [`${title(l.motion)}・${brief(l)}`, `${title(l.motion)}. ${brief(l)}`] },
        ...(l.every !== undefined ? [{ type: 'note', name: [every(l.every), `${every(l.every)[0].toUpperCase()}${every(l.every).slice(1)}.`] }] : []),
        ...(v ? [{ type: 'button', name: ['この時の頭脳に戻る', 'Go back to the brain as it was then'], act: () => { panel.close(); b.versions = [...b.versions, { mind: b.mind, at: b.log.length, why: 'before' }].slice(-6); b.mind = v.mind; b.log = [...b.log.slice(0, i + 1)]; keep(b); one(b); } }]
          : [{ type: 'note', name: ['この時の頭脳はもう残っていません。最後の六つを残します。', 'The brain as it was then isn’t kept any more. The last six are.'] }]),
        { type: 'button', name: ['同じ段階をもう一度足す', 'Add the same step again'], act: () => { panel.close(); const { every: e, took, watts, ...s } = l; b.steps.push(s); keep(b); edit(b, b.steps.length - 1); } }
      ],
      cancel: () => one(b)
    });
  }
  const known = m => [made('balance', m), made('expect', m), made('copy', m), made('expect', m), made('practise', m, { grounds: 1, minutes: 10 }), made('practise', m, { grounds: 64, minutes: 30, ahead: 99 }), made('test', m)];
  const regions = bits => PARTS.filter((_, i) => bits >>> i & 1).map(say).join(' + ');
  const brief = s => [s.parts ? regions(s.parts) : '', s.kind === 'practise' ? `${s.minutes} min` : s.kind === 'test' ? `${s.lives} × ${s.seconds} s` : `${s.rounds} × ${s.lives}`, ['practise', 'test', 'copy'].includes(s.kind) ? list(s.grounds) : '', s.turns ? `${s.turns}°/s` : '', s.arms || s.head || s.legs || s.trunk ? say(['ゆるめ', 'loose']) : ''].filter(Boolean).join(' · ');
  function kinds(b) {
    panel.open({ title: ['何をする段階ですか', 'What should this step do?'], values: {}, rows: () => KINDS.flatMap(k => [{ type: 'button', name: ABOUT[k][0], act: () => { panel.close(); b.steps.push(made(k, b.steps.at(-1)?.motion ?? b.motion)); keep(b); edit(b, b.steps.length - 1); } }, { type: 'note', name: ABOUT[k][1] }]), cancel: () => one(b) });
  }
  function edit(b, i) { // All there is to choose for a step
    const v = { ...b.steps[i] }, pc = a => `${a}%`, where = act => { b.steps[i] = { ...v }; act(); keep(b); };
    const lives = v.kind !== 'balance' && v.kind !== 'expect', learns = v.kind === 'copy' || v.kind === 'practise';
    unwatch();
    panel.open({
      title: ABOUT[v.kind][0], values: v, ok: ['決める', 'Keep'],
      rows: () => [
        { type: 'note', name: ABOUT[v.kind][1] },
        { type: 'item', folder: true, name: [`動き：${title(v.motion)}`, `Motion: ${title(v.motion)}`], about: say(['変える', 'change']), act: () => { panel.close(); pick(() => edit(b, i), m => { where(() => { b.steps[i].motion = m; }); edit(b, i); }); } },
        ...(v.kind === 'practise' ? [{ k: 'minutes', name: ['長さ', 'For how long'], from: 1, to: 240, show: a => `${a} min` }] : v.kind === 'test' ? [] : [{ k: 'rounds', name: ['何回くり返す', 'Rounds'], from: 1, to: 60 }]),
        { k: 'lives', name: v.kind === 'balance' ? ['一回の試しの束', 'Bundles of trials in a round'] : ['一回に何度生きる', 'Lives in a round'], from: 10, to: 600 },
        ...(lives ? [
          { type: 'heading', name: ['どこで', 'Where'] },
          { type: 'several', k: 'grounds', name: ['地面（いくつでも）', 'Ground, as many as you like'], options: GROUNDS.map((g, n) => [n, g]) },
          { k: 'rough', name: ['荒さ', 'How rough'], from: 0, to: 300, show: pc },
          { k: 'turns', name: ['曲がる速さ、最大', 'Turns, at most'], from: 0, to: 120, show: a => a ? `${a}°/s` : say(['まっすぐ', 'straight ahead']) },
          { k: 'seconds', name: ['一度の長さ', 'How long a life is'], from: 3, to: 90, show: a => `${a} s` },
          { k: 'sway', name: ['始めの揺れ', 'Sway as it begins'], from: 0, to: 300, show: pc }] : []),
        ...(lives ? [
          { type: 'heading', name: ['動きからどれだけ離れてよいか', 'How far it may leave the motion'] },
          { type: 'note', name: ['100% は、歩く時に人がそこでどれだけ違うかです。その中では神経だけが筋肉を動かします。一度に少しずつがよいです。', '100% is how much people differ there when they walk. Inside that, only its own nerves move a muscle. A little at a time works best.'] },
          { k: 'arms', name: ['腕', 'Arms'], from: 0, to: 150, show: pc }, { k: 'head', name: ['首と頭', 'Neck and head'], from: 0, to: 150, show: pc },
          { k: 'trunk', name: ['胴', 'Trunk'], from: 0, to: 150, show: pc }, { k: 'legs', name: ['脚', 'Legs'], from: 0, to: 150, show: pc }] : []),
        ...(v.kind === 'practise' ? [{ k: 'wider', name: ['できたら腕と頭を広げる', 'Widen arms and head once it falls less often than every'], from: 0, to: 180, show: a => a ? `${a} s` : say(['しない', 'never']) }] : []),
        ...(lives ? [{ type: 'heading', name: ['頭脳', 'Its brain'] }, { type: 'several', k: 'senses', name: ['感じられるもの', 'What it can sense'], options: SENSES.map((g, n) => [n, g]) }] : []),
        ...(learns ? [
          { type: 'choice', k: 'parts', name: ['作り', 'How it is built'], options: [[0, ['一つの網', 'one net']], [1, ['脊髄だけ', 'only a cord']], [3, ['＋脳幹', '+ stem']], [7, ['＋小脳', '+ cerebellum']], [15, ['＋中脳', '+ midbrain']]], then: () => panel.draw() },
          ...(v.parts ? [{ k: 'trunkline', name: ['脊髄と脳幹の線', 'Wires between cord and stem'], from: 4, to: 128 }, { k: 'wires', name: ['他の線', 'Wires between the others'], from: 2, to: 64 }, { k: 'size', name: ['神経の数', 'How many neurons'], from: 25, to: 200, show: pc }] : [
          { type: 'choice', k: 'wide', name: ['一段目の神経の数', 'Neurons in the first row'], options: [32, 64, 128, 256, 512].map(n => [n, `${n}`]) },
          { type: 'choice', k: 'deep', name: ['二段目', 'In the second'], options: [16, 32, 64, 128, 256].map(n => [n, `${n}`]) }])] : []),
        ...(v.kind === 'copy' ? [{ k: 'lead', name: ['習う方が自分で動く割合', 'How often who learns has to lead'], from: 0, to: 100, show: pc }, { type: 'choice', k: 'keeps', name: ['終わったら車輪を', 'Afterwards the training wheels'], options: [[0, ['外す', 'come off']], [1, ['残す', 'stay on, for the next step']]] }] : []),
        ...(lives ? [{ k: 'held', name: ['支える手の強さ', 'How firmly a hand holds it'], from: 0, to: 60, show: a => a ? pc(a) : say(['無し', 'not at all']) }] : []),
        ...(v.kind === 'practise' ? [
          { type: 'note', name: ['大きさは、上にまだ何も無い時だけ効きます。', 'The size only counts while there is nothing on top yet.'] },
          { type: 'heading', name: ['学び方', 'How it learns'] },
          { k: 'tremble', name: ['試す大きさ', 'How much it tries things'], from: 5, to: 150, show: a => `${(a / 17.45).toFixed(1)}°` },
          { k: 'effort', name: ['楽に動く大事さ', 'How much effort counts'], from: 0, to: 100, show: pc },
          { k: 'ahead', name: ['どれだけ先を考える', 'How far ahead it cares'], from: 80, to: 100, show: a => `${(1 / (30 * (1 - Math.min(0.995, a / 100)))).toFixed(1)} s` },
          { k: 'rate', name: ['学ぶ速さ', 'How fast it changes'], from: 2, to: 200, show: a => `${a}` }] : []),
        { type: 'heading', name: ['この段階', 'This step'] },
        ...(i ? [{ type: 'button', name: ['前へ動かす', 'Move it earlier'], act: () => { panel.close(); where(() => { [b.steps[i - 1], b.steps[i]] = [b.steps[i], b.steps[i - 1]]; }); edit(b, i - 1); } }] : []),
        ...(i + 1 < b.steps.length ? [{ type: 'button', name: ['後ろへ動かす', 'Move it later'], act: () => { panel.close(); where(() => { [b.steps[i + 1], b.steps[i]] = [b.steps[i], b.steps[i + 1]]; }); edit(b, i + 1); } }] : []),
        { type: 'button', name: ['もう一つ同じもの', 'Another one like it'], act: () => { panel.close(); where(() => b.steps.splice(i + 1, 0, { ...v })); edit(b, i + 1); } },
        { type: 'button', name: ['外す', 'Take it out'], act: () => { panel.close(); b.steps.splice(i, 1); keep(b); one(b); } }
      ],
      done(v) { b.steps[i] = { ...v }; keep(b); one(b); },
      cancel: () => one(b)
    });
  }
  // how: { stage, after(), back() }, for who came here from somewhere else
  function run(b, how = {}) { // It learns, and one can look on
    const home = () => how.back ? how.back() : one(b);
    const steps = b.steps.map(s => ({ ...s })), values = { light: 0, ghost }, graph = Object.assign(document.createElement('canvas'), { width: 600, height: 120, className: 'graph' });
    graph.style.cssText = 'width:100%;height:72px;display:block';
    let lock = null, over = false, trouble = null;
    navigator.wakeLock?.request('screen').then(l => lock = l).catch(() => {});
    const draw = () => {
      const c = graph.getContext('2d'), p = S.points, most = Math.max(10, ...p), ink = getComputedStyle(document.body).color;
      c.clearRect(0, 0, 600, 120);
      c.strokeStyle = c.fillStyle = ink; c.lineWidth = 4; c.font = '22px sans-serif'; c.globalAlpha = 0.6;
      c.fillText(p.length ? `${Math.round(most)} s` : say(['試験はまだ', 'not tested yet']), 4, 24); c.globalAlpha = 1;
      c.beginPath(); p.forEach((v, i) => { const x = 12 + (p.length > 1 ? i / (p.length - 1) : 0.5) * 576, y = 112 - v / most * 80; if (i) c.lineTo(x, y); else c.moveTo(x, y); c.fillRect(x - 4, y - 4, 8, 8); }); c.stroke();
    };
    const end = () => { over = true; lock?.release?.().catch(() => {}); S.stop(); unwatch(); };
    const S = teach(b, steps, {
      light: () => values.light,
      changed() { shows(wear(S.now.motion, b), line(seenAs(S.now)), S.mind); if (panel.isOpen && !over) panel.draw(); },
      round() { if (over) return; if (!values.light) shows(wear(S.now.motion, b), null, S.mind); draw(); panel.live(); },
      async stepped(s, mind, r, took) {
        b.mind = mind; b.motion = bare(s.motion); b.unfinished = s.keeps || s.pupil ? s.parts : 0;
        b.log.push({ ...s, took, ...(r?.every !== undefined && ['test', 'practise'].includes(s.kind) ? { every: r.every, watts: r.watts } : {}) });
        b.versions = [...b.versions, { mind, at: b.log.length }].slice(-6);
        b.steps.shift(); // What was done isn't to be done any more. It is in the log
        await keep(b);
      },
      finished() { if (over) return; end(); panel.close(); host.tell(['練習が終わりました。', 'All of its steps are done.']); how.after?.(); if (!how.after) home(); },
      failed(error) { trouble = String(error.message); if (!over) { end(); panel.draw(); } }
    });
    shows(wear(steps[0].motion, b), line(seenAs(steps[0])), b.mind);
    watch(() => values.light === 1);
    draw();
    panel.open({
      title: ['練習中', 'Learning'], values,
      rows: () => trouble ? [{ type: 'note', name: [`止まりました：${trouble}`, `It stopped: ${trouble}`] }] : [
        { type: 'said', now: () => [`${Math.min(S.step + 1, steps.length)}/${steps.length}：${ABOUT[S.now?.kind ?? steps[0].kind][0][0]}`, `Step ${Math.min(S.step + 1, steps.length)} of ${steps.length}: ${ABOUT[S.now?.kind ?? steps[0].kind][0][1]}`] },
        { type: 'meter', now: () => [['この段階', 'This step'], 1 - S.left, host.english ? `round ${S.round}` : `${S.round} 回`] },
        { type: 'said', now: () => { const r = S.said, k = S.now?.kind; return r.trouble ? [r.trouble, r.trouble] : k === 'practise' && r.every !== undefined ? [`練習中：${every(r.every)}（震えながら）`, `While trying things: ${every(r.every)}.`] : k === 'copy' && r.off !== undefined ? [`まだ ${Math.round(r.off * 100)}% ずれています。`, `Still off by ${Math.round(r.off * 100)}%.`] : r.moments ? [`${r.moments.toLocaleString('en')} の瞬間から。`, `From ${Math.round(r.moments).toLocaleString('en')} moments.`] : ['始めています…', 'Getting ready…']; } },
        { type: 'said', now: () => S.tested ? [`試験：${every(S.tested.every)}`, `Tested in new places: ${every(S.tested.every)}.`] : ['', ''] },
        { type: 'stage', stage: graph },
        { type: 'said', now: () => values.light || !seen ? ['', ''] : [`今の体：${seen.lasted.toFixed(0)} 秒、驚き ${seen.surprise.toFixed(1)}`, `The one you see: up for ${seen.lasted.toFixed(0)} s, surprise ${seen.surprise.toFixed(1)}.`] },
        ghostRow,
        { type: 'choice', k: 'light', name: ['絵', 'Picture'], options: [[0, ['見る', 'on']], [1, ['無し（速い）', 'off, which is faster']]] },
        { type: 'button', name: S.paused ? ['続ける', 'Go on'] : ['休む', 'Pause'], act: () => { S.paused = !S.paused; panel.draw(); } },
        { type: 'button', name: ['この段階はもう十分。次へ', 'Enough of this step. On to the next'], act: () => { S.next(); host.tell(['この回が終わったら次へ。', 'On to the next after this round.']); } },
        { type: 'button', name: ['ここまでを残して止める', 'Stop, and keep it as it is now'], act: async () => { const mind = S.mind, s = S.now; end(); panel.close(); if (mind && s) { b.mind = mind; b.motion = bare(s.motion); b.unfinished = s.keeps || s.kind === 'copy' && s.parts ? s.parts : 0; b.log.push({ ...s, took: Math.round((performance.now() - S.began) / 1000), ...(S.tested && s.kind === 'practise' ? { every: S.tested.every } : {}) }); b.versions = [...b.versions, { mind, at: b.log.length }].slice(-6); await keep(b); } home(); } },
        { type: 'note', name: ['画面を開いたままにしてください。閉じると、終わった段階までが残ります。', 'Keep this open. If it is closed, whatever steps were finished are kept.'] }
      ],
      cancel() { if (!over) end(); home(); }
    });
  }
  // Whoever is still learning is the one to look at, not the training wheels
  const seenAs = s => ({ ...s, seconds: 60, ...(s.parts && (s.keeps || s.kind === 'copy') ? { pupil: 1 } : {}) });
  const copy = b => { const c = { ...fresh(`${b.name} +`, b.motion), ...structuredClone({ mind: b.mind, log: b.log, bones: b.bones, bends: b.bends, lower: b.lower, taught: b.taught, unfinished: b.unfinished }), versions: b.versions.slice(-1) }; keep(c); return c; };
  const ready_ = async () => { try { await Promise.all([load(), wake()]); return true; } catch (error) { console.error(error); host.tell(['この端末では動きません。ブラウザーの部分（WebView）が古いようです。', 'This device can’t run it. Its browser part (WebView) seems too old.']); return false; } };
  return { open, ready: ready_, keep, fresh, copy, made, wear, pick, title, every, lastTest, run, first: () => people().find(t => /Town walk/.test(t)) ?? people()[0],
    one: (b, leave_) => { leaves = leave_; one(b); }, get engine() { return engine; }, get brains() { return brains; } };
}
