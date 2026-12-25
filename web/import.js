// Reads ordinary 3D models: .glb, .gltf, .obj and .stl, and motions, from .glb, .gltf and .bvh. Gives back lists of triangles, for the engine to cut
// into voxels: { places, onPicture, colors, pictures, all, triangles }. If there are bones, boneOf says which
// one each triangle is on, and take what those are and how they move: { bones: [[above, name]], rest, clips }.
const importModel = (() => {
  const MOST = 1500000;
  const fail = (ja, en) => { throw Object.assign(new Error(en), { said: [ja, en] }); };
  const ending = f => f.name.toLowerCase().replace(/^.*\./, '');
  const pack = (r, g, b) => ((255 << 24) | (Math.round(b) << 16) | (Math.round(g) << 8) | Math.round(r)) >>> 0;
  const asScreen = v => { v = Math.min(1, Math.max(0, v)); return 255 * (v <= 0.0031308 ? 12.92 * v : 1.055 * v ** (1 / 2.4) - 0.055); }; // From light to what a screen is told

  function gather() { // A list of triangles that grows
    let room = 1024, n = 0, places = new Float32Array(room * 9), on = new Float32Array(room * 6), colors = new Uint32Array(room), pictures = new Int32Array(room);
    const wider = (old, k) => { const a = new old.constructor(room * k); a.set(old); return a; };
    return {
      all: [], boneOf: [],
      add(p, w, color, picture, bone = 0) { // Nine numbers, six or nothing, a colour, and which picture
        if (n >= MOST) fail('大きすぎるモデルです。', `This model has more than ${MOST / 1e6} million triangles. Make it simpler first.`);
        if (n === room) { room *= 2; places = wider(places, 9); on = wider(on, 6); colors = wider(colors, 1); pictures = wider(pictures, 1); }
        places.set(p, n * 9); if (w) on.set(w, n * 6); colors[n] = color; pictures[n] = w ? picture : -1; this.boneOf[n] = bone; ++n;
      },
      done(moves) {
        if (!n && !moves) fail('このファイルに形がありません。', 'There is no shape in this file.');
        return { triangles: n, places: places.subarray(0, n * 9), onPicture: on.subarray(0, n * 6), colors: colors.subarray(0, n), pictures: pictures.subarray(0, n), all: this.all, boneOf: this.boneOf };
      }
    };
  }
  async function pixels(blob) { // No bigger than is of use for voxels
    const image = await createImageBitmap(blob), k = Math.min(1, 512 / Math.max(image.width, image.height));
    const c = Object.assign(document.createElement('canvas'), { width: Math.max(1, Math.round(image.width * k)), height: Math.max(1, Math.round(image.height * k)) }), g = c.getContext('2d', { willReadFrequently: true });
    g.drawImage(image, 0, 0, c.width, c.height);
    image.close?.();
    return { wide: c.width, tall: c.height, pixels: new Uint32Array(g.getImageData(0, 0, c.width, c.height).data.buffer) };
  }

  function stl(buffer) {
    const out = gather(), view = new DataView(buffer), grey = pack(180, 188, 203);
    const count = buffer.byteLength >= 84 ? view.getUint32(80, true) : -1;
    if (buffer.byteLength === 84 + count * 50) {
      const p = new Float32Array(9);
      for (let i = 0; i < count; ++i) { for (let k = 0; k < 9; ++k) p[k] = view.getFloat32(84 + i * 50 + 12 + k * 4, true); out.add(p, null, grey, -1); }
      return Object.assign(out.done(), { up: 2 }); // These are nearly always for printing, where z is up
    }
    const numbers = [...new TextDecoder().decode(buffer).matchAll(/vertex\s+(\S+)\s+(\S+)\s+(\S+)/g)].map(m => [+m[1], +m[2], +m[3]]);
    for (let i = 0; i + 2 < numbers.length; i += 3) out.add([...numbers[i], ...numbers[i + 1], ...numbers[i + 2]], null, grey, -1);
    return Object.assign(out.done(), { up: 2 });
  }

  async function obj(text, files) {
    const out = gather(), places = [], ons = [], looks = {}, grey = pack(200, 200, 205);
    let look = null;
    for (const f of files.filter(f => ending(f) === 'mtl')) for (const line of (await f.text()).split('\n')) {
      const [word, ...rest] = line.trim().split(/\s+/);
      if (word === 'newmtl') look = looks[rest.join(' ')] = { color: grey, picture: -1 };
      if (word === 'Kd' && look) look.color = pack(...rest.slice(0, 3).map(v => Math.min(1, Math.max(0, +v || 0)) * 255));
      if (word === 'map_Kd' && look) {
        const name = rest.join(' ').replace(/^.*[\\/]/, '').toLowerCase(), f = files.find(f => f.name.toLowerCase() === name);
        if (f) { look.picture = out.all.push(await pixels(f)) - 1; look.color = 0xffffffff; }
      }
    }
    look = null;
    const at = (list, i) => list[i > 0 ? i - 1 : list.length + i];
    for (const line of text.split('\n')) {
      const c = line.charCodeAt(0);
      if (c !== 118 && c !== 102 && c !== 117) continue; // v, f, u
      const w = line.trim().split(/\s+/);
      if (w[0] === 'v') places.push([+w[1], +w[2], +w[3], w.length > 6 ? pack(...w.slice(4, 7).map(v => Math.min(1, Math.max(0, +v)) * 255)) : 0]);
      else if (w[0] === 'vt') ons.push([+w[1], 1 - +w[2]]);
      else if (w[0] === 'usemtl') look = looks[w.slice(1).join(' ')] ?? null;
      else if (w[0] === 'f') {
        const all = w.slice(1).map(s => s.split('/')), p = all.map(s => at(places, +s[0])), o = all.map(s => s[1] ? at(ons, +s[1]) : null);
        if (p.some(v => !v)) fail('壊れたファイルです。', 'This file is damaged.');
        for (let i = 1; i + 1 < p.length; ++i) {
          const some = [0, i, i + 1], w6 = look?.picture >= 0 && some.every(k => o[k]) ? some.flatMap(k => o[k]) : null;
          out.add(some.flatMap(k => p[k].slice(0, 3)), w6, p[0][3] || (look?.color ?? grey), look?.picture ?? -1);
        }
      }
    }
    return out.done();
  }

  async function gltf(buffer, files) {
    let json, own = null;
    const view = new DataView(buffer);
    if (buffer.byteLength > 20 && view.getUint32(0, true) === 0x46546c67) {
      for (let at = 12; at + 8 <= buffer.byteLength;) {
        const long = view.getUint32(at, true), kind = view.getUint32(at + 4, true), part = buffer.slice(at + 8, at + 8 + long);
        if (kind === 0x4e4f534a) json = JSON.parse(new TextDecoder().decode(part)); else if (kind === 0x004e4942) own = part;
        at += 8 + long;
      }
    } else json = JSON.parse(new TextDecoder().decode(buffer));
    if (json.extensionsRequired?.some(e => /draco|meshopt/i.test(e))) fail('圧縮されたモデルは読めません。圧縮なしで書き出してください。', 'This model is compressed (Draco or meshopt). Export it again without that.');
    const out = gather();
    const bytesOf = async uri => {
      if (uri.startsWith('data:')) return Uint8Array.from(atob(uri.slice(uri.indexOf(',') + 1)), c => c.charCodeAt(0)).buffer;
      const name = decodeURIComponent(uri).replace(/^.*[\\/]/, '').toLowerCase(), f = files.find(f => f.name.toLowerCase() === name);
      if (!f) fail(`「${name}」も一緒に選んでください。`, `Choose “${name}” together with it. A .glb file has everything in one.`);
      return f.arrayBuffer();
    };
    const buffers = [];
    for (const b of json.buffers ?? []) buffers.push(b.uri ? await bytesOf(b.uri) : own);
    const KINDS = { 5120: [1, 'getInt8', 127], 5121: [1, 'getUint8', 255], 5122: [2, 'getInt16', 32767], 5123: [2, 'getUint16', 65535], 5125: [4, 'getUint32', 1], 5126: [4, 'getFloat32', 1] };
    const WIDE = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
    const read = index => {
      const a = json.accessors[index], [size, get, most] = KINDS[a.componentType], wide = WIDE[a.type], data = new Float64Array(a.count * wide);
      if (a.bufferView === undefined) return { data, wide, count: a.count };
      const v = json.bufferViews[a.bufferView], d = new DataView(buffers[v.buffer]), from = (v.byteOffset ?? 0) + (a.byteOffset ?? 0), step = v.byteStride || size * wide;
      for (let i = 0; i < a.count; ++i) for (let k = 0; k < wide; ++k) { const n = d[get](from + i * step + k * size, true); data[i * wide + k] = a.normalized ? n / most : n; }
      return { data, wide, count: a.count };
    };
    const pictures = new Map(), pictureOf = async texture => {
      const t = json.textures?.[texture], source = t?.source ?? t?.extensions?.EXT_texture_webp?.source;
      if (source === undefined) return -1;
      if (!pictures.has(source)) {
        const image = json.images[source];
        let which = -1;
        try {
          const data = image.uri ? await bytesOf(image.uri) : (v => buffers[v.buffer].slice(v.byteOffset ?? 0, (v.byteOffset ?? 0) + v.byteLength))(json.bufferViews[image.bufferView]);
          which = out.all.push(await pixels(new Blob([data], { type: image.mimeType ?? '' }))) - 1;
        } catch (error) { if (error.said) throw error; console.warn(error); }
        pictures.set(source, which);
      }
      return pictures.get(source);
    };
    const times = (a, b) => { const m = new Array(16).fill(0); for (let c = 0; c < 4; ++c) for (let r = 0; r < 4; ++r) for (let k = 0; k < 4; ++k) m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k]; return m; };
    const ONE = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1];
    const own_ = n => {
      if (n.matrix) return n.matrix;
      const [x, y, z, w] = n.rotation ?? [0, 0, 0, 1], [a, b, c] = n.scale ?? [1, 1, 1], [tx, ty, tz] = n.translation ?? [0, 0, 0];
      return [(1 - 2 * (y * y + z * z)) * a, 2 * (x * y + z * w) * a, 2 * (x * z - y * w) * a, 0, 2 * (x * y - z * w) * b, (1 - 2 * (x * x + z * z)) * b, 2 * (y * z + x * w) * b, 0, 2 * (x * z + y * w) * c, 2 * (y * z - x * w) * c, (1 - 2 * (x * x + y * y)) * c, 0, tx, ty, tz, 1];
    };
    const where = new Map(), place = (index, above, deep) => { // Where every node is
      if (deep > 200) fail('壊れたファイルです。', 'This file is damaged.');
      const m = times(above, own_(json.nodes[index]));
      where.set(index, m);
      for (const child of json.nodes[index].children ?? []) place(child, m, deep + 1);
    };
    const move = (m, p) => [0, 1, 2].map(r => m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r]);
    const scene = json.scenes?.[json.scene ?? 0]?.nodes ?? (json.nodes ?? []).map((_, i) => i).filter(i => !json.nodes.some(n => n.children?.includes(i)));
    for (const n of scene) place(n, ONE, 0);
    // The bones: what the skins hang on, or else whatever moves. In the order of the tree, so what they hang on comes first.
    const skinned = new Set((json.skins ?? []).flatMap(s => s.joints)), moved = new Set((json.animations ?? []).flatMap(a => a.channels.map(c => c.target.node)).filter(n => n !== undefined));
    const parent = new Map((json.nodes ?? []).flatMap((n, i) => (n.children ?? []).map(c => [c, i])));
    const bones = moved.size || skinned.size ? [...where.keys()].filter(n => skinned.size ? skinned.has(n) : moved.has(n) || (json.nodes[n].mesh !== undefined && parent.has(n))).slice(0, 250) : [], boneAt = new Map(bones.map((n, i) => [n, i]));
    const boneOver = n => { while (n !== undefined && !boneAt.has(n)) n = parent.get(n); return n === undefined ? -1 : boneAt.get(n); };
    async function visit(index) {
      const node = json.nodes[index], m = where.get(index);
      if (node.mesh !== undefined) for (const part of json.meshes[node.mesh].primitives) {
        if ((part.mode ?? 4) < 4 || part.attributes.POSITION === undefined) continue;
        const p = read(part.attributes.POSITION), index_ = part.indices !== undefined ? read(part.indices).data : Float64Array.from({ length: p.count }, (_, i) => i);
        const look = json.materials?.[part.material]?.pbrMetallicRoughness ?? {}, base = look.baseColorFactor ?? [1, 1, 1, 1], map = look.baseColorTexture;
        const picture = map ? await pictureOf(map.index) : -1, on = picture >= 0 && part.attributes[`TEXCOORD_${map.texCoord ?? 0}`] !== undefined ? read(part.attributes[`TEXCOORD_${map.texCoord ?? 0}`]).data : null;
        const tint = part.attributes.COLOR_0 !== undefined ? read(part.attributes.COLOR_0) : null, at = i => [p.data[i * 3], p.data[i * 3 + 1], p.data[i * 3 + 2]];
        let corner = i => move(m, at(i)), boneFor = () => boneOver(index) + 1;
        const skin = json.skins?.[node.skin];
        if (skin && part.attributes.JOINTS_0 !== undefined && part.attributes.WEIGHTS_0 !== undefined) { // On bones, which say where it is
          const j = read(part.attributes.JOINTS_0).data, w = read(part.attributes.WEIGHTS_0).data, first = skin.inverseBindMatrices === undefined ? null : read(skin.inverseBindMatrices).data;
          const bones = skin.joints.map((b, k) => times(where.get(b) ?? ONE, first ? Array.from(first.subarray(k * 16, k * 16 + 16)) : ONE));
          const which = skin.joints.map(b => boneOver(b) + 1);
          boneFor = three => { const much = new Map(); for (const i of three) for (let k = 0; k < 4; ++k) { const b = which[j[i * 4 + k]] ?? 0; much.set(b, (much.get(b) ?? 0) + w[i * 4 + k]); } return [...much].reduce((a, b) => b[1] > a[1] ? b : a)[0]; };
          corner = i => { const out = [0, 0, 0], a = at(i); for (let k = 0; k < 4; ++k) { const much = w[i * 4 + k]; if (much) move(bones[j[i * 4 + k]] ?? ONE, a).forEach((v, r) => { out[r] += v * much; }); } return out; };
        }
        const plain = pack(...base.slice(0, 3).map(asScreen));
        const mode = part.mode ?? 4, many = mode === 4 ? Math.floor(index_.length / 3) : index_.length - 2;
        for (let t = 0; t < many; ++t) {
          const three = (mode === 4 ? [t * 3, t * 3 + 1, t * 3 + 2] : mode === 5 ? [t, t + 1, t + 2] : [0, t + 1, t + 2]).map(k => index_[k]);
          const color = tint ? pack(...[0, 1, 2].map(k => asScreen(base[k] * three.reduce((sum, i) => sum + tint.data[i * tint.wide + k], 0) / 3))) : plain;
          out.add(three.flatMap(corner), on && three.flatMap(i => [on[i * 2], on[i * 2 + 1]]), color, picture, boneFor(three));
        }
      }
    }
    for (const n of where.keys()) await visit(n);
    // Where a bone is and how it is turned, out of its matrix
    const poseOf = m => {
      const c = [0, 4, 8].map(k => { const v = [m[k], m[k + 1], m[k + 2]], l = Math.hypot(...v) || 1; return v.map(x => x / l); }), [[a, b, d], [e, f, g], [h, i, k]] = c, t = a + f + k;
      const q = t > 0 ? [g - i, h - d, b - e, t + 1] : a > f && a > k ? [1 + a - f - k, b + e, h + d, g - i] : f > k ? [b + e, 1 + f - a - k, g + i, h - d] : [h + d, g + i, 1 + k - a - f, b - e], l = Math.hypot(...q) || 1;
      return [m[12], m[13], m[14], ...q.map(v => v / l)];
    };
    const clips = !bones.length ? [] : (json.animations ?? []).map((a, i) => ({ name: (a.name || `${i + 1}`).slice(0, 40), take: () => {
      const rate = 30, tracks = a.channels.filter(c => c.target.node !== undefined && /^(translation|rotation|scale)$/.test(c.target.path)).map(c => { const s = a.samplers[c.sampler], out = read(s.output); return { node: c.target.node, path: c.target.path, times: read(s.input).data, data: out.data, wide: out.wide, how: s.interpolation ?? 'LINEAR' }; });
      const long = tracks.reduce((most, t) => Math.max(most, t.times.at(-1) ?? 0), 0), frames = Math.min(3600, Math.max(1, Math.round(long * rate) + 1)), all = new Float32Array(frames * bones.length * 7);
      for (let f = 0; f < frames; ++f) {
        const t = f / rate, now = new Map();
        for (const k of tracks) {
          let i = k.i ?? 0;
          while (i + 1 < k.times.length && k.times[i + 1] <= t) ++i;
          k.i = i;
          const cubic = k.how === 'CUBICSPLINE', value = i => { const at = (cubic ? i * 3 + 1 : i) * k.wide; return Array.from(k.data.subarray(at, at + k.wide)); };
          let v = value(i);
          if (i + 1 < k.times.length && t > k.times[i] && k.how !== 'STEP') {
            const u = (t - k.times[i]) / (k.times[i + 1] - k.times[i]), b = value(i + 1), back = k.path === 'rotation' && v.reduce((s, x, j) => s + x * b[j], 0) < 0 ? -1 : 1;
            v = v.map((x, j) => x * (1 - u) + b[j] * back * u);
          }
          if (k.path === 'rotation') { const l = Math.hypot(...v) || 1; v = v.map(x => x / l); }
          const n = json.nodes[k.node], mine = now.get(k.node) ?? { translation: n.translation, rotation: n.rotation, scale: n.scale };
          mine[k.path] = v;
          now.set(k.node, mine);
        }
        const there = new Map();
        for (const n of where.keys()) { const up = parent.get(n), m = times(there.get(up) ?? ONE, own_(now.get(n) ?? json.nodes[n])); there.set(n, m); if (boneAt.has(n)) all.set(poseOf(m), (f * bones.length + boneAt.get(n)) * 7); }
      }
      return { rate, frames, all };
    } }));
    const model = out.done(clips.length);
    if (bones.length > 1) model.take = { bones: bones.map(n => [boneOver(parent.get(n)), json.nodes[n].name ?? `bone${n}`]), rest: bones.flatMap(n => poseOf(where.get(n))), clips };
    return model;
  }

  return async files => {
    files = [...files];
    const main = files.find(f => /^(glb|gltf|obj|stl|bvh)$/.test(ending(f)));
    if (!main) fail(files.some(f => ending(f) === 'fbx') ? '.fbx は読めません。Blender などで .glb に書き出してください。' : '.glb、.gltf、.obj、.stl、.bvh を選んでください。', files.some(f => ending(f) === 'fbx') ? "I can't read .fbx. Save it as .glb first, with Blender for example." : 'Choose a .glb, .gltf, .obj, .stl or .bvh file.');
    if (main.size > 150e6) fail('大きすぎるファイルです。', 'This file is over 150 MB.');
    const kind = ending(main), name = main.name.replace(/\.[^.]*$/, '').slice(0, 40);
    try {
      if (kind === 'bvh') return { name, triangles: 0, bvh: await main.text() };
      const model = kind === 'stl' ? stl(await main.arrayBuffer()) : kind === 'obj' ? await obj(await main.text(), files) : await gltf(await main.arrayBuffer(), files);
      return { up: 1, ...model, name };
    } catch (error) {
      if (error.said) throw error;
      console.error(error);
      fail('このファイルは読めませんでした。', "This file couldn't be read. It may be damaged.");
    }
  };
})();
