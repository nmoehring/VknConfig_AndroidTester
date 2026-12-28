// The shelf: voxel trees that have been saved. Each is the numbers flatten() writes, squeezed.
// A skeleton
// also has a name for each piece, and motions, which are words. They are kept with the page, so they are there on any device, with a copy in this browser.
// If words were found that give the same tree back, those are kept instead (text). A model of several
// pieces also keeps each piece, and the joints between them.
function makeShelf(changed, grow) {
  const KEY = 'graphilator-shelf', FORMAT = 1, MOST = 600000; // Characters in one saved tree
  let db = null, items = [];

  const toText = bytes => { let s = ''; for (let i = 0; i < bytes.length; i += 32768) s += String.fromCharCode(...bytes.subarray(i, i + 32768)); return btoa(s); };
  const toBytes = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
  const through = async (bytes, stream) => new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer());
  const pack = async words => toText(await through(new Uint8Array(words.buffer, words.byteOffset, words.byteLength), new CompressionStream('deflate-raw')));
  async function unpack(text) {
    const bytes = await through(toBytes(text), new DecompressionStream('deflate-raw'));
    if (bytes.length % 32) throw new Error('This tree is damaged.');
    return new Uint32Array(bytes.buffer, 0, bytes.length / 4);
  }

  const good = t => t && t.format === FORMAT && Number.isInteger(t.levels) && t.levels >= 1 && t.levels <= 9 && (t.fine === undefined || t.fine === 1 || t.fine === 2) && typeof t.tree === 'string' && typeof t.name === 'string' && Number.isFinite(t.made)
    && (t.text === undefined || typeof t.text === 'string') && (t.pieces === undefined || Array.isArray(t.pieces) && t.pieces.length <= 64 && t.pieces.every(p => typeof p === 'string') && goodLinks(t.links, t.pieces.length))
    && (t.names === undefined || goodWords(t.names, 64, 40)) && (t.motions === undefined || goodWords(t.motions, 24, 60000));
  const goodWords = (all, most, long) => Array.isArray(all) && all.length <= most && all.every(w => typeof w === 'string' && w.length <= long);
  const goodLinks = (all, n) => Array.isArray(all) && all.every(l => [l.a, l.b].every(i => Number.isInteger(i) && i >= 0 && i < n) && Array.isArray(l.at) && l.at.length === 3 && [...l.at, l.holds, l.stiff].every(Number.isFinite));
  const clean = (id, t) => ({ id, format: FORMAT, name: t.name.slice(0, 40), levels: t.levels, ...(t.fine ? { fine: t.fine } : {}), tree: t.tree, made: t.made, picture: /^data:image\/(jpeg|png);base64,[\w+/=]+$/.test(t.picture) ? t.picture : '', ...(t.text ? { text: t.text, seed: t.seed | 0 } : {}), ...(t.pieces ? { pieces: t.pieces, links: t.links.map(({ a, b, at, holds, stiff }) => ({ a, b, at, holds, stiff })), ...(t.names ? { names: t.names, motions: t.motions ?? [], ...(typeof t.bends === 'string' && t.bends.length < 9000 ? { bends: t.bends } : {}) } : {}) } : {}) });
  const order = () => items.sort((a, b) => b.made - a.made);
  function local(mine) { try { if (mine) localStorage.setItem(KEY, JSON.stringify(items)); else return JSON.parse(localStorage.getItem(KEY)) ?? []; } catch { return []; } }

  items = local().filter(t => good(t) && typeof t.id === 'string').map(t => ({ ...clean(t.id, t), waiting: !!t.waiting }));
  order();

  const body = ({ id, waiting, ...rest }) => rest;
  async function send(item) {
    if (!db) return false;
    await db.doc('trees/' + item.id).set(body(item));
    item.waiting = false;
    local(true);
    return true;
  }
  (async () => {
    try { db = await window.claude?.use?.('db') ?? null; } catch { db = null; }
    if (!db) return;
    db.collection('trees').onSnapshot(async snap => {
      const there = new Map(snap.docs.filter(d => good(d.data())).map(d => [d.id, clean(d.id, d.data())]));
      // Anything saved while there was no connection is still waiting to be sent.
      const waiting = items.filter(t => t.waiting && !there.has(t.id));
      if (snap.metadata?.fromCache && !there.size) return;
      items = [...there.values(), ...waiting];
      order();
      local(true);
      changed();
      for (const t of waiting) await send(t).catch(() => {});
    }, () => {});
  })();

  return {
    get items() { return items; },
    unpack: async item => {
      if (!item.text) return unpack(item.tree);
      const made = grow(item.text, item.seed, item.levels);
      if (!made || made.levels !== item.levels) throw new Error('These words give something else now.');
      return made.words;
    },
    pieces: item => Promise.all((item.pieces ?? []).map(unpack)),
    // found is words that give the same tree. They are kept if they are shorter than the tree.
    async save({ id, name, levels, fine = 0, words, picture, found, seed = 1, pieces, links, names, motions, bends }) {
      const packed = await pack(words), short = !pieces && found && found.length < packed.length, tree = short ? '' : packed;
      if (tree.length > MOST) throw new Error('too big');
      const item = { id, format: FORMAT, name, levels, ...(fine ? { fine } : {}), tree, made: Date.now(), picture, waiting: true, ...(short ? { text: found, seed } : {}), ...(pieces ? { pieces: await Promise.all(pieces.map(pack)), links, ...(names ? { names, motions, ...(bends ? { bends } : {}) } : {}) } : {}) };
      if (pieces && item.pieces.reduce((n, p) => n + p.length, tree.length + (motions ?? []).join('').length) > MOST) throw new Error('too big');
      items = [item, ...items.filter(t => t.id !== id)];
      local(true);
      changed();
      let kept = false;
      try { kept = await send(item); } catch (error) { console.warn(error); }
      return { kept, short, bytes: short ? found.length : packed.length, voxels: packed.length };
    },
    async remove(id) {
      items = items.filter(t => t.id !== id);
      local(true);
      changed();
      await db?.doc('trees/' + id).delete();
    }
  };
}
