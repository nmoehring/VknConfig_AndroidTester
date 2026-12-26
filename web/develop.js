// Building a world by hand, from inside of it. The world stays a text in the language of recipes/LANGUAGE.md
// all the while: whatever is put somewhere is a line at its end, and whoever reads it can change it there, too.
function makeDeveloper(host) {
  const { panel, tell } = host, MARK = '# Placed by hand';
  let on = null; // { id, text, past, mode, thing, moving }
  const E = () => host.engine, world = () => host.world;
  const say = w => w[+host.english];

  // Models are called by their name in a world, in letters it can read
  const slug = name => { const s = name.replace(/作品/g, 'work_').normalize('NFKD').toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_+|_+$/g, '').slice(0, 30); return /^[a-z]/.test(s) ? s : s ? `m_${s}` : ''; };
  function names() { // Of all that is on the shelf. Two of the same name are told apart by a number
    const out = new Map();
    for (const item of [...host.shelf.items].reverse()) { // The oldest keeps its name
      const own = slug(item.name) || `m_${item.id.replace(/[^a-z0-9]/g, '').slice(-6)}`;
      let name = own;
      for (let i = 2; out.has(name) || PARTS[name]; ++i) name = `${own}_${i}`;
      out.set(name, item);
    }
    return out;
  }
  const put = text => { const b = new TextEncoder().encode(text); E().HEAPU8.set(b, E()._vox_text(b.length)); };
  let stocked = new Map(); // What the engine has, and from when it is
  async function stock(text) { // Gives the engine every model that the text asks for
    const wanted = new Set([...text.matchAll(/^[ \t]*model[ \t]+([a-z_]\w*)/gim)].map(m => m[1].toLowerCase()));
    if (!wanted.size) return;
    const all = names();
    for (const name of wanted) {
      const item = all.get(name), stamp = item ? `${item.id} ${item.made}` : 'part';
      if (stocked.get(name) === stamp || !item && !Object.hasOwn(PARTS, name)) continue;
      try {
        const { words, levels } = item ? { words: await host.shelf.unpack(item), levels: item.levels } : host.grown(PARTS[name], 1) ?? {};
        if (!words) continue;
        E().HEAPU32.set(words, E()._vox_incoming(words.length) >> 2);
        put(name);
        if (E()._vox_model_add(levels, item?.fine ?? 0)) stocked.set(name, stamp);
      } catch (error) { console.warn('That model stays away:', name, error); }
    }
  }

  // --- the text
  const NEW = 'name 私の土地 / My land\nworld 256\ngravity 100\nhour 10\nday 0\nlet cover matcha\nlet rough 0\nbox 0:256 0:30 0:256 cover if y<4+(sin(x*3+seed%360, 100)+sin(z*4+seed%77, 100)+200)*rough/1600\nwalk 40 128\n';
  const line = (text, verb) => new RegExp(`^[ \\t]*${verb}[ \\t]+([^\\n#]*)`, 'im').exec(text)?.[1].trim();
  function set(text, verb, value) { // Changes that line, or adds it after the size
    const was = new RegExp(`^([ \\t]*${verb}[ \\t]+)[^\\n#]*`, 'im');
    if (was.test(text)) return text.replace(was, (_, a) => `${a}${value}`);
    return /^[ \t]*world\b.*$/im.test(text) ? text.replace(/^[ \t]*world\b.*$/im, l => `${l}\n${verb} ${value}`) : `${verb} ${value}\n${text}`;
  }
  const add = (text, more) => `${text.replace(/\n*$/, '\n')}${text.includes(MARK) ? '' : `\n${MARK}\norigin 0 0 0\n`}${more}\n`;
  function use(text, remember = true) { // Shows it, if it can be read. The world goes on around you
    const wrong = world().change(text);
    if (wrong) { host.buzz('no'); tell(wrong); return false; }
    if (remember) { on.past.push(on.text); if (on.past.length > 60) on.past.shift(); }
    on.text = text;
    host.keep(on.id, text);
    host.labels();
    return true;
  }

  // --- what can be put somewhere
  const KINDS = { oak: ['樫', 'oak', 'life 46 bare 14 split 5 angle 58 share 92 light 9 wander 9 leaves 7 thick 6'], pine: ['松', 'pine', 'life 78 bare 12 split 2 angle 85 share 34 up -1 light 2 wander 2 leaves 4 thick 5 leaf teal'],
    willow: ['柳', 'willow', 'life 52 bare 26 split 4 angle 65 share 95 up -6 light 3 wander 5 leaves 4 thick 6 leaf mint'], cherry: ['桜', 'cherry', 'life 36 bare 11 split 4 angle 50 around 100 share 93 up 1 light 8 wander 12 leaves 6 thick 6 leaf icing wood chocolate'],
    bush: ['茂み', 'bush', 'life 17 bare 3 split 3 angle 60 share 90 up 2 light 9 wander 8 leaves 5 thick 6'] };
  const LOOKS = [['manager', ['店長', 'manager']], ['trucker', ['運転手', 'trucker']], ['student', ['学生', 'student']], ['cowboy', ['カウボーイ', 'cowboy']]];
  const values = { kind: 'model', model: '', turn: 0, shape: 'box', stuff: 27, wide: 8, deep: 8, high: 8, plant: 'oak', look: 'cowboy' };
  const models = () => [...[...names()].map(([name, item]) => [name, item.name]), ...Object.keys(PARTS).map(k => [k, host.partName(k)])];
  const TURNS = [0, 1, 2, 3].map(i => [i, `${i * 90}°`]);
  function palette() {
    const all = models();
    if (!all.some(m => m[0] === values.model)) values.model = all[0][0];
    panel.open({
      title: ['何を置きますか', 'Place what?'], values, ok: ['置く', 'Place'],
      rows: v => [
        { type: 'choice', k: 'kind', name: ['種類', 'Kind'], options: [['model', ['作品', 'a model']], ['block', ['塊', 'a block']], ['plant', ['木', 'a plant']], ['person', ['人', 'a person']], ['dig', ['掘る', 'a hole']], ['start', ['入り口', 'where you start']]], then: () => panel.draw() },
        ...(v.kind === 'model' ? [{ type: 'choice', k: 'model', name: ['棚の作品と部品', 'From the shelf, and parts'], options: all }, { type: 'choice', k: 'turn', name: ['向き', 'Turned'], options: TURNS }] : []),
        ...(v.kind === 'plant' ? [{ type: 'choice', k: 'plant', name: ['木', 'Plant'], options: Object.entries(KINDS).map(([k, w]) => [k, w]) }] : []),
        ...(v.kind === 'person' ? [{ type: 'choice', k: 'look', name: ['誰', 'Who'], options: LOOKS }] : []),
        ...(v.kind === 'block' ? [{ type: 'choice', k: 'shape', name: ['形', 'Shape'], options: [['box', ['箱', 'box']], ['tube', ['円柱', 'column']], ['ball', ['球', 'ball']]] }, host.materialRow('stuff', ['材料', 'Material'])] : []),
        ...(v.kind === 'block' || v.kind === 'dig' ? [{ k: 'wide', name: ['幅', 'How wide'], from: 1, to: 96 }, ...(v.shape === 'box' || v.kind === 'dig' ? [{ k: 'deep', name: ['奥行き', 'How deep'], from: 1, to: 96 }] : []), ...(v.shape !== 'ball' || v.kind === 'dig' ? [{ k: 'high', name: ['高さ', 'How high'], from: 1, to: 96 }] : [])] : []),
        { type: 'note', name: ['そのあと、置く所に触れます。人の背は 28 です。', 'Then tap where it goes, as often as you like. People are 28 tall.'] }
      ],
      done(v) { on.mode = 'place'; on.moving = null; host.labels(); tell(['置く所に触れてください。', 'Tap where it goes.']); },
      cancel() { host.labels(); }
    });
  }
  function words(v, { at, beside }, text) { // The line for it, at the place that was touched
    const f = world().place.fine, [x, y, z] = beside, half = (c, w) => `${c - Math.floor(w / 2)}:${c - Math.floor(w / 2) + w}`;
    if (v.kind === 'model') return `model ${v.model} ${x} ${y} ${z}${v.turn ? ` turn ${v.turn}` : ''}`;
    if (v.kind === 'plant') return `${new RegExp(`^[ \\t]*kind[ \\t]+${v.plant}\\b`, 'im').test(text) ? '' : `kind ${v.plant} ${KINDS[v.plant][2]}\n`}${/\nsprout [^\n]*\n*$/.test(text) ? 'carve 0:0 0:0 0:0\n' : ''}sprout ${x} ${y} ${z} ${v.plant}`;
    if (v.kind === 'person') return `person ${v.look} ${x} ${z}`;
    if (v.kind === 'start') return `walk ${x} ${z} ${(Math.round(world().walker.turn * 180 / Math.PI) % 360 + 360) % 360}`;
    const [w, d, h] = [v.wide * f, v.deep * f, v.high * f], stuff = host.materials[v.stuff];
    if (v.kind === 'dig') return `carve ${half(x, w)} ${Math.max(0, at[1] - h + 1)}:${at[1] + 1} ${half(z, d)}`;
    if (v.shape === 'ball') return `ball ${x} ${y + Math.floor(w / 2)} ${z} ${w} ${stuff}`;
    if (v.shape === 'tube') return `tube ${x} ${y}:${y + h} ${z} ${w} ${stuff}`;
    return `box ${half(x, w)} ${y}:${y + h} ${half(z, d)} ${stuff}`;
  }

  // --- what was put somewhere: the lines after the mark, and the room each takes
  function things() {
    const lines = on.text.split('\n'), from = lines.findIndex(l => l.startsWith(MARK)), placed = new Map(world().place.about.placed.map(p => [p[0], p.slice(1)])), out = [];
    lines.forEach((l, i) => {
      const w = l.trim().split(/\s+/), pair = t => { const [a, b] = t.split(':').map(Number); return [a, b ?? a + 1]; };
      if (w[0] === 'model' && placed.has(i + 1)) { const p = placed.get(i + 1); return out.push({ i, w, name: w[1], room: [[p[0], p[3]], [p[1], p[4]], [p[2], p[5]]] }); }
      if (from < 0 || i <= from) return;
      if (w[0] === 'box' || w[0] === 'carve') { if (l !== 'carve 0:0 0:0 0:0') out.push({ i, w, name: w[0] === 'box' ? w[4] : 'hole', room: [pair(w[1]), pair(w[2]), pair(w[3])] }); }
      if (w[0] === 'tube' || w[0] === 'ball') { const s = +w[4] / 2, [x, z] = [+w[1], +w[3]]; out.push({ i, w, name: w[5], room: [[x - s, x + s + 1], w[0] === 'tube' ? pair(w[2]) : [+w[2] - s, +w[2] + s + 1], [z - s, z + s + 1]] }); }
      if (w[0] === 'sprout') out.push({ i, w, name: w[4], tree: true, room: [[+w[1] - 4, +w[1] + 5], [+w[2] - 2, +w[2] + 60], [+w[3] - 4, +w[3] + 5]] });
      if (w[0] === 'person') { const n = out.filter(t => t.w[0] === 'person').length, all = world().people; const p = all[n + lines.slice(0, i).filter((k, j) => j <= from && /^\s*person\b/.test(k)).length]; if (p) { const f = world().place.fine, x = p.x * f, z = p.z * f; out.push({ i, w, name: w[1], person: true, room: [[x - 6 * f, x + 6 * f], [0, 1e4], [z - 6 * f, z + 6 * f]] }); } }
    });
    return out;
  }
  function touched(hit) { // The smallest thing that has this voxel in it, the last one first
    const f = world().place.fine, size = t => t.room.reduce((n, [a, b]) => n * (b - a), 1);
    const inside = near => t => t.room.every(([a, b], k) => hit.at[k] >= a - near && hit.at[k] < b + near);
    const through = t => { // Or between its legs
      let from = 0, to = 1e9;
      t.room.forEach(([a, b], k) => { const p = (a - 1 - hit.from[k]) / (hit.way[k] || 1e-9), q = (b + 1 - hit.from[k]) / (hit.way[k] || 1e-9); from = Math.max(from, Math.min(p, q)); to = Math.min(to, Math.max(p, q)); });
      return from < to;
    };
    const all = things().filter(t => t.w[0] !== 'carve');
    for (const test of [inside(0), through, inside(6 * f)]) { const found = all.filter(test).sort((a, b) => size(a) - size(b) || b.i - a.i)[0]; if (found) return found; }
    return things().filter(t => t.w[0] === 'carve' && t.room.every(([a, b], k) => hit.at[k] >= a - 1 && hit.at[k] <= b))[0] ?? null;
  }
  const without = (text, i) => text.split('\n').filter((_, k) => k !== i).join('\n');
  function about(t) {
    const middle = t.room.map(([a, b]) => Math.floor((a + b) / 2)), at = [middle[0], t.room[1][0], middle[2]];
    panel.open({
      title: [`「${t.name}」`, `This ${t.name}`], values: { turn: +(/turn (\d)/.exec(t.w.join(' '))?.[1] ?? 0) },
      rows: () => [
        { type: 'note', name: on.text.split('\n')[t.i].trim() },
        ...(t.w[0] === 'model' ? [{ type: 'choice', k: 'turn', name: ['向き', 'Turned'], options: TURNS }] : []),
        { type: 'button', name: ['動かす', 'Move it'], act: () => { panel.close(); on.mode = 'move'; on.moving = t; host.labels(); tell(['新しい場所に触れてください。', 'Tap where it goes now.']); } },
        { type: 'button', name: ['消す', 'Take it away'], act: () => { panel.close(); if (use(without(on.text, t.i))) tell(['消しました。「戻る」で戻せます。', 'Gone. Undo brings it back.']); } }
      ],
      change(v) {
        if (t.w[0] !== 'model') return;
        const lines = on.text.split('\n'), next = lines[t.i].replace(/\s+turn\s+\d+/, '') + (v.turn ? ` turn ${v.turn}` : '');
        if (lines[t.i] !== next && +(/turn (\d)/.exec(lines[t.i])?.[1] ?? 0) !== v.turn) { lines[t.i] = next; use(lines.join('\n')); }
      },
      cancel() { host.labels(); }
    });
  }
  function moved(t, { beside: [x, y, z] }) {
    const lines = on.text.split('\n'), w = t.w.slice(), keep = (pair, c) => { const [a, b] = pair.split(':').map(Number), wide = (b ?? a + 1) - a; return `${c - Math.floor(wide / 2)}:${c - Math.floor(wide / 2) + wide}`; }, rise = pair => { const [a, b] = pair.split(':').map(Number); return `${y}:${y + (b ?? a + 1) - a}`; };
    if (w[0] === 'model' || w[0] === 'sprout') { const k = w[0] === 'model' ? 2 : 1; w[k] = x; w[k + 1] = y; w[k + 2] = z; }
    if (w[0] === 'person') { w[2] = x; w[3] = z; w.length = 4; }
    if (w[0] === 'box' || w[0] === 'carve') { w[1] = keep(w[1], x); w[2] = rise(w[2]); w[3] = keep(w[3], z); }
    if (w[0] === 'tube') { w[1] = x; w[2] = rise(w[2]); w[3] = z; }
    if (w[0] === 'ball') { w[1] = x; w[2] = y + Math.floor(w[4] / 2); w[3] = z; }
    lines[t.i] = w.join(' ');
    return lines.join('\n');
  }
  async function tap(px, py) {
    const hit = world().pointed(px, py);
    if (!hit || panel.isOpen) return false;
    if (on.mode === 'pick') { const t = touched(hit); if (!t) { tell(['ここには置いた物がありません。', 'Nothing that was placed is here.']); return false; } about(t); return true; }
    if (on.mode === 'move' && on.moving) { const t = on.moving; if (t.w[0] !== 'person' && t.room.every(([a, b], k) => hit.at[k] >= a && hit.at[k] < b)) return false; if (use(moved(t, hit))) { on.mode = 'pick'; on.moving = null; host.labels(); tell(['動かしました。', 'Moved.']); } return true; }
    if (on.mode !== 'place') { palette(); return true; }
    const v = { ...values };
    let text = v.kind === 'start' ? (/^[ \t]*(walk|stand)\b.*$/im.test(on.text) ? on.text.replace(/^[ \t]*(walk|stand)\b.*$/im, words(v, hit, on.text)) : add(on.text, words(v, hit, on.text))) : add(on.text, words(v, hit, on.text));
    if (v.kind === 'model') await stock(text);
    if (use(text)) tell(v.kind === 'start' ? ['ここから始まります。', 'You start here now.'] : [`${on.text.length.toLocaleString('en')} 文字`, `Placed. The world is ${on.text.length.toLocaleString('en')} characters.`]);
    return true;
  }

  // --- the world itself
  const clock = m => `${Math.floor(m / 60)}:${String(m % 60).padStart(2, '0')}`;
  function settings() {
    const place = world().place, [hour, minute] = (line(on.text, 'hour') ?? '').split(/\s+/).map(Number), size = +(/^[ \t]*world[ \t]+(\d+)/im.exec(on.text)?.[1] ?? 128), ours = /^let rough \d+$/m.test(on.text) && /^let cover \w+$/m.test(on.text);
    const day = +(line(on.text, 'day') ?? 0), DAYS = [[0, ['止まっている', 'stands still']], [60, ['1分', '1 minute']], [300, ['5分', '5 minutes']], [1200, ['20分', '20 minutes']], [3600, ['1時間', '1 hour']], [86400, ['本物と同じ', 'as long as a real one']]];
    if (!DAYS.some(d => d[0] === day)) DAYS.splice(1, 0, [day, `${day} s`]);
    const v = { gravity: +(line(on.text, 'gravity') ?? 100), hour: line(on.text, 'hour') === undefined ? -1 : hour * 60 + (minute || 0), day, size, cover: host.materials.indexOf(/^let cover (\w+)$/m.exec(on.text)?.[1]), rough: +(/^let rough (\d+)$/m.exec(on.text)?.[1] ?? 0) }, was = { ...v }, before = { clock: place.clock, hour: place.about.hour, day: place.about.day };
    panel.open({
      title: ['世界の設定', 'Settings of this world'], values: v,
      rows: () => [
        { k: 'gravity', name: ['重力', 'Gravity'], from: 5, to: 300, show: a => `${a}%${a === 17 ? say([' 月', ' Moon']) : a === 38 ? say([' 火星', ' Mars']) : ''}` },
        { k: 'hour', name: ['時刻', 'Time of day'], from: -1, to: 1439, show: a => a < 0 ? say(['決めない', 'not said']) : clock(a) },
        { type: 'choice', k: 'day', name: ['一日の長さ', 'A day takes'], options: DAYS },
        ...(ours ? [host.materialRow('cover', ['地面', 'Ground']), { k: 'rough', name: ['起伏', 'Hills'], from: 0, to: 100, show: a => a ? `${a}%` : say(['平ら', 'flat']) }] : []),
        ...(ours ? [{ type: 'choice', k: 'size', name: ['広さ', 'How wide'], options: [[128, '128'], [256, '256'], [512, '512']] }] : []),
        { type: 'button', name: ['言葉を見る', 'See its words'], act: () => { panel.close(); host.read(on.id); } },
        { type: 'note', name: ['重力は人と、放した作品と、歩き方を覚えた体に働きます。', 'Gravity pulls on people, on models that are let go, and on bodies that learned to move.'] }
      ],
      change(v) { place.about.hour = v.hour; place.about.day = v.hour < 0 ? 0 : v.day; if (v.hour !== was.hour || v.hour >= 0 && before.hour < 0) place.clock = Math.max(0, v.hour); was.hour = v.hour; }, // The sky shows at once
      done(v) {
        let text = on.text;
        text = set(text, 'gravity', v.gravity);
        text = v.hour < 0 ? text.replace(/^[ \t]*(hour|day)\b.*\n?/gim, '') : set(set(text, 'hour', `${Math.floor(v.hour / 60)}${v.hour % 60 ? ` ${v.hour % 60}` : ''}`), 'day', v.day);
        if (ours && v.rough !== was.rough) text = lifted(text, was.rough, v.rough);
        if (ours) text = text.replace(/^let cover \w+$/m, `let cover ${host.materials[Math.max(1, v.cover)]}`).replace(/^let rough \d+$/m, `let rough ${v.rough}`);
        if (ours && v.size !== size) text = text.replace(/^([ \t]*world[ \t]+)\d+/im, `$1${v.size}`).replace(/^box 0:\d+ (0:30) 0:\d+ cover/m, `box 0:${v.size} $1 0:${v.size} cover`);
        if (text !== on.text && use(text)) tell(['設定しました。', 'Settings kept.']);
        host.labels();
      },
      cancel() { Object.assign(place, { clock: before.clock }); Object.assign(place.about, { hour: before.hour, day: before.day }); host.labels(); }
    });
  }

  // When the hills change, what stands on them goes up or down with them
  const heightOf = (rough, seed) => (x, z) => { const s = (d, much) => Math.round(Math.sin(d * Math.PI / 180) * much); return Math.floor((s(x * 3 + seed % 360, 100) + s(z * 4 + seed % 77, 100) + 200) * rough / 1600); };
  function lifted(text, was, now) {
    const lines = text.split('\n'), before = heightOf(was, world().place.seed), after = heightOf(now, world().place.seed), rise = (pair, by) => { const [a, b] = pair.split(':').map(Number); return `${a + by}:${(b ?? a + 1) + by}`; };
    for (const t of things()) {
      const w = t.w.slice(), at = { model: [2, 4], sprout: [1, 3], tube: [1, 3], ball: [1, 3] }[w[0]], x = at ? +w[at[0]] : (t.room[0][0] + t.room[0][1]) / 2, z = at ? +w[at[1]] : (t.room[2][0] + t.room[2][1]) / 2, by = after(x, z) - before(x, z);
      if (w[0] === 'person' || !by || t.i <= lines.findIndex(l => l.startsWith(MARK))) continue;
      if (w[0] === 'model') w[3] = +w[3] + by; else w[2] = w[0] === 'sprout' || w[0] === 'ball' ? +w[2] + by : rise(w[2], by);
      lines[t.i] = w.join(' ');
    }
    return lines.join('\n');
  }

  const MODES = { place: ['置く', 'おく', 'place'], pick: ['選ぶ', 'えらぶ', 'pick'] };
  return {
    stock, NEW, names,
    get on() { return on; },
    start(id, text) { on = { id, text, past: [], mode: '', moving: null }; },
    stop() { if (panel.isOpen) panel.back(); on = null; },
    tap,
    clock: () => { const p = world().place; return p?.about.hour >= 0 ? clock(Math.floor(p.clock) % 1440) : ''; },
    keys: () => [MODES.place, MODES.pick, ['戻る', 'もどる', 'undo'], ['設定', 'せってい', 'settings'], ['終わる', 'おわる', 'done']],
    lit: () => on.mode === 'place' ? 0 : on.mode === 'pick' || on.mode === 'move' ? 1 : -1,
    press(i) {
      if (panel.isOpen) panel.back();
      if (i === 0) palette();
      if (i === 1) { on.mode = on.mode === 'pick' ? '' : 'pick'; on.moving = null; if (on.mode) tell(['置いた物に触れてください。', 'Tap something you placed.']); }
      if (i === 2) { if (!on.past.length) return tell(['これ以上戻れません。', 'Nothing further back.']); const text = on.past.pop(); if (use(text, false)) tell(['戻りました。', 'Back.']); }
      if (i === 3) settings();
    }
  };
}
