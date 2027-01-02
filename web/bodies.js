// Draws a body that moves, on the calculator's graph paper. Every piece of it is made into triangles once, and after that it is only
// put somewhere else for every picture, as the people in worlds are. Making the whole body into voxels again each time took ten
// times as long. view.js has the camera, and uses this instead of its own picture as long as a body is shown.
function makeBodies(gl) {
  const program = (vertex, fragment) => {
    const p = gl.createProgram();
    for (const [kind, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) {
      const s = gl.createShader(kind);
      gl.shaderSource(s, source); gl.compileShader(s); gl.attachShader(p, s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(s));
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(gl.getProgramInfoLog(p));
    const at = {}, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS) || 0;
    for (let i = 0; i < n; ++i) { const name = gl.getActiveUniform(p, i).name; at[name.replace('[0]', '')] = gl.getUniformLocation(p, name); }
    return { p, at };
  };
  const VERTEX = `#version 300 es
precision highp float;
layout(location = 0) in uvec4 corner;
layout(location = 1) in uint material;
${STYLE_CORNER}
uniform mat4 camera;
uniform vec3 place, pivot, size;  // size: of a voxel, along each of its axes
uniform vec4 turn;
uniform vec4 shadow;              // Which way the sun is, and 1 to lie flat on the paper as a shadow
uniform vec2 steps;               // Voxels to one of the usual size, for patterns, and nothing
out vec3 world, own, smoothed;
flat out vec3 side, normal;
flat out uint kind;
const vec3 FACES[6] = vec3[](vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, -1, 0), vec3(0, 0, 1), vec3(0, 0, -1));
vec3 spin(vec3 p) { return p + 2.0 * cross(turn.xyz, cross(turn.xyz, p) + turn.w * p); }
void main() {
  vec3 local = vec3(corner.xyz), faces = FACES[corner.w];
  side = faces; normal = spin(faces); kind = material;
  own = local / steps.x;
  vec3 moved = corners(local, local, 1.0, faces);
  world = spin((moved - pivot) * size) + place;
  smoothed = spin(faces);
  if (shadow.w > 0.5) world = vec3(world.x - shadow.x / shadow.y * world.y, 0.02, world.z - shadow.z / shadow.y * world.y);
  gl_Position = camera * vec4(world, 1.0);
}`;
  const FRAGMENT = `#version 300 es
precision highp float;
in vec3 world, own, smoothed;
flat in vec3 side, normal;
flat in uint kind;
uniform vec3 palette[48];
uniform vec3 eye, sun;
uniform vec4 pale;   // A colour over all of it, and how much of that, or as a shadow
uniform float solid, usual;
out vec4 outColor;
${STYLE_PAINT}
void main() {
  if (solid < 0.0) { outColor = pale; return; }
  vec3 base = palette[min(kind, 47u)], n = style > 4 ? normalize(smoothed) : normal, to;
  float far = length(world - eye);
  if (style > 0) styled(base, int(kind), own, side, n, 40.0, to);
  float lit = max(dot(n, sun), 0.0);
  if (style == 6) { lit = smoothstep(0.20, 0.25, lit) * 0.85; n = normalize(n + 0.001); }
  float light = style == 6 ? 0.62 + 0.52 * lit : 0.66 + 0.10 * abs(n.x) + 0.42 * lit;
  if (style > 0 && style < 5) light = 0.60 + 0.56 * toned((light - 0.60) / 0.56);
  vec3 c = base * light;
  if (style == 6) { float rim = 1.0 - max(dot(n, normalize(eye - world)), 0.0); c *= mix(vec3(0.84, 0.74, 0.92), vec3(1.0), min(1.0, lit * 1.2)); c += 0.16 * smoothstep(0.66, 0.70, rim) * lit; }
  c = mix(c, pale.rgb, pale.a);
  outColor = vec4(c, solid);
}`;
  const BACK = `#version 300 es
void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 1.0, 1.0); }`;
  const PAPER = `#version 300 es
precision highp float;
uniform vec2 screen;
uniform vec3 eye, target;
uniform float lens, box, usual;
out vec4 outColor;
float lineAt(float v, float width) { return 1.0 - smoothstep(width * 0.5, width * 1.5, abs(v - floor(v + 0.5))); }
void main() { // The same graph paper as under still models
  vec2 uv = (gl_FragCoord.xy * 2.0 - screen) / min(screen.x, screen.y);
  vec3 on = normalize(target - eye), right = normalize(cross(on, vec3(0.0, 1.0, 0.0))), up = cross(right, on), dir = normalize(on * lens + right * uv.x + up * uv.y);
  vec3 c = vec3(0.914, 0.941, 0.863);
  if (dir.y < 0.0) {
    float ground = -eye.y / dir.y;
    vec2 p = ((eye + dir * ground).xz - box * 0.5) / (16.0 * usual);
    float width = ground * 2.0 / (lens * min(screen.x, screen.y)) / (16.0 * usual) / sqrt(max(-dir.y, 0.05)), fade = smoothstep(9.0, 4.5, length(p));
    c = mix(c, vec3(0.62, 0.71, 0.58), max(lineAt(p.x, width), lineAt(p.y, width)) * fade * 0.7);
    c = mix(c, vec3(0.149, 0.2, 0.122), max(1.0 - smoothstep(width, width * 2.0, abs(p.x)), 1.0 - smoothstep(width, width * 2.0, abs(p.y))) * fade);
  }
  outColor = vec4(c, 1.0);
}`;
  let body, paper, inked, index, empty, target = null;
  const MOST = 1 << 16;
  function setUp() {
    body = program(VERTEX, FRAGMENT); paper = program(BACK, PAPER); inked = program(BACK, STYLE_INK);
    empty = gl.createVertexArray();
    const list = new Uint32Array(MOST * 6);
    for (let i = 0; i < MOST; ++i) list.set([i * 4, i * 4 + 1, i * 4 + 2, i * 4, i * 4 + 2, i * 4 + 3], i * 6);
    index = gl.createBuffer();
    gl.bindVertexArray(null);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, index); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, list, gl.STATIC_DRAW);
    target = null; made.clear(); floor = null;
  }
  function mesh(bytes, kept) { // kept: one to fill again
    const m = kept ?? { vao: gl.createVertexArray(), buffer: gl.createBuffer() };
    m.rectangles = Math.min(MOST, bytes.length / 32);
    gl.bindVertexArray(m.vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, m.buffer);
    gl.bufferData(gl.ARRAY_BUFFER, bytes, kept ? gl.STREAM_DRAW : gl.STATIC_DRAW);
    if (!kept) {
      gl.enableVertexAttribArray(0); gl.vertexAttribIPointer(0, 4, gl.UNSIGNED_BYTE, 8, 0);
      gl.enableVertexAttribArray(1); gl.vertexAttribIPointer(1, 1, gl.UNSIGNED_BYTE, 8, 4);
      gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.UNSIGNED_BYTE, false, 8, 5);
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, index);
    }
    gl.bindVertexArray(null);
    return m;
  }

  // --- what is shown
  const made = new Map(); // The pieces of each body, by its number and whether its corners can move. Only the last few are kept
  let now = null, floor = null, wasAt = null, stir = 0;
  function pieces(engine, which, n, soft) {
    const name = `${which},${soft}`;
    let all = made.get(name);
    if (all) { made.delete(name); made.set(name, all); return all; }
    engine._vox_mesh_soft(soft);
    all = Array.from({ length: n }, (_, p) => {
      const middle = (at => Array.from(engine.HEAPF32.subarray(at, at + 3)))(engine._vox_body_middle(p) >> 2), at = engine._vox_piece_cubes(1, p) >> 2, cubes = Array.from({ length: engine.HEAP32[at] }, (_, i) => Array.from(engine.HEAP32.subarray(at + 1 + i * 3, at + 4 + i * 3)));
      return cubes.map(([x, y, z]) => {
        engine._vox_piece_mesh(1, p, x, y, z, 1);
        const from = engine._vox_mesh(), many = engine._vox_mesh_rectangles();
        return { ...mesh(engine.HEAPU8.subarray(from, from + many * 32)), pivot: [middle[0] - x, middle[1] - y, middle[2] - z] };
      });
    });
    engine._vox_mesh_soft(0);
    made.set(name, all);
    while (made.size > 4) { const [old, list] = made.entries().next().value; for (const m of list.flat()) { gl.deleteVertexArray(m.vao); gl.deleteBuffer(m.buffer); } made.delete(old); }
    return all;
  }
  // The ground, 64 by 64 places over three quarters of the box, as a round piece with sides
  const GROUND = 64, bytes = new Uint8Array(32 * 12288);
  function ground(H, at, box) {
    let n = 0;
    const high = new Uint8Array(GROUND * GROUND), low = 8, inside = (x, z) => x >= 0 && z >= 0 && x < GROUND && z < GROUND && Math.hypot(x + 0.5 - 32, z + 0.5 - 32) < 30.7;
    for (let i = 0; i < GROUND * GROUND; ++i) high[i] = Math.max(1, Math.min(255, Math.round(H[at + 2 * i] / box * 512)));
    const face = (corners, way, what) => { if (n + 32 > bytes.length) return; for (const [x, y, z] of corners) { bytes[n++] = x; bytes[n++] = y; bytes[n++] = z; bytes[n++] = way; bytes[n++] = what; bytes[n++] = 0; bytes[n++] = 0; bytes[n++] = 0; } };
    for (let z = 0; z < GROUND; ++z) for (let x = 0; x < GROUND; ++x) {
      if (!inside(x, z)) continue;
      const i = z * GROUND + x, y = high[i], what = H[at + 2 * i + 1];
      face([[x, y, z], [x, y, z + 1], [x + 1, y, z + 1], [x + 1, y, z]], 2, what);
      for (const [dx, dz, way] of [[1, 0, 0], [-1, 0, 1], [0, 1, 4], [0, -1, 5]]) {
        const to = inside(x + dx, z + dz) ? high[i + dx + dz * GROUND] : Math.max(0, y - low);
        if (to >= y) continue;
        if (way === 0) face([[x + 1, to, z], [x + 1, y, z], [x + 1, y, z + 1], [x + 1, to, z + 1]], way, what);
        if (way === 1) face([[x, to, z], [x, to, z + 1], [x, y, z + 1], [x, y, z]], way, what);
        if (way === 4) face([[x, to, z + 1], [x + 1, to, z + 1], [x + 1, y, z + 1], [x, y, z + 1]], way, what);
        if (way === 5) face([[x, to, z], [x, y, z], [x + 1, y, z], [x + 1, to, z]], way, what);
      }
    }
    if (!floor) floor = mesh(bytes.subarray(0, 32));
    mesh(bytes.subarray(0, n), floor);
  }
  function set(engine, levels, style) {
    const H = engine.HEAPF32, at = engine._vox_body() >> 2, [which, n, small, two, grounded] = H.subarray(at, at + 5), all = H.slice(at + 5, at + 5 + n * 7 * (two ? 2 : 1)), time = performance.now(), box = 1 << levels;
    if (grounded) ground(H, at + 5 + all.length, box);
    if (wasAt?.length === all.length && time - now.time > 1) {
      let sum = 0;
      for (let o = 0; o < n * 7; o += 7) sum += Math.hypot(all[o] - wasAt[o], all[o + 1] - wasAt[o + 1], all[o + 2] - wasAt[o + 2]);
      stir = stir * 0.85 + 0.15 * Math.min(1, sum / n * small / (time - now.time) * 1000 / 96);
    }
    wasAt = all;
    now = { which, n, small, two: !!two, grounded: !!grounded, all, parts: pieces(engine, which, n, styleSoft(style) ? 1 : 0), style, time, box, held: now?.held };
    // Sprites are drawn a few times a second
    const slow = style === STYLE.bits8 ? 110 : style === STYLE.bits16 ? 75 : 0;
    if (!slow || !now.held || now.held.all.length !== all.length || time - now.held.time > slow) now.held = { all, time };
  }

  function frame(w, h) {
    if (target?.w === w && target.h === h) return target;
    if (target) { gl.deleteFramebuffer(target.frame); gl.deleteTexture(target.color); gl.deleteTexture(target.depth); }
    const texture = kind => { const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, kind, w, h); for (const k of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, k, gl.NEAREST); return t; };
    target = { w, h, color: texture(gl.RGBA8), depth: texture(gl.DEPTH24_STENCIL8), frame: gl.createFramebuffer() };
    gl.bindFramebuffer(gl.FRAMEBUFFER, target.frame);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, target.color, 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.TEXTURE_2D, target.depth, 0);
    return target;
  }
  const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], unit = a => { const l = Math.hypot(...a); return a.map(v => v / l); };
  // camera: { eye, target, lens, size }, W and H of the screen, colors: 48 of them, fine: voxels to one of the usual size
  function paint({ eye, target: to, lens, size }, W, H, colors, usual) {
    const { style, all, n, parts, small } = now, pixels = isPixels(style), sun = [0.455, 0.819, 0.349];
    // Its pixels are as large as in worlds, where somebody is this tall
    const k = pixels ? Math.min(1, styleRows(style) * 0.62 / Math.min(W, H)) : 1, w = Math.max(1, Math.round(W * k)), h = Math.max(1, Math.round(H * k));
    const on = unit(to.map((v, i) => v - eye[i])), right = unit(cross(on, [0, 1, 0])), up = cross(right, on), near = size * 0.9, far = size * 7, least = Math.min(w, h);
    const row = (a, k_, e = 0) => [...a.map(v => v * k_), -dot(a, eye) * k_ + e], X = row(right, lens * least / w), Y = row(up, lens * least / h), Z = row(on, (far + near) / (far - near), -2 * far * near / (far - near)), P = row(on, 1);
    const camera = new Float32Array([0, 1, 2, 3].flatMap(i => [X[i], Y[i], Z[i], P[i]]));
    const f = frame(w, h);
    gl.bindFramebuffer(gl.FRAMEBUFFER, f.frame);
    gl.viewport(0, 0, w, h);
    gl.depthMask(true); gl.colorMask(true, true, true, true); gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS); gl.disable(gl.BLEND); gl.enable(gl.CULL_FACE);
    gl.clear(gl.DEPTH_BUFFER_BIT | gl.STENCIL_BUFFER_BIT);
    gl.bindVertexArray(empty);
    gl.useProgram(paper.p);
    gl.disable(gl.DEPTH_TEST);
    gl.uniform2f(paper.at.screen, w, h); gl.uniform3f(paper.at.eye, ...eye); gl.uniform3f(paper.at.target, ...to);
    gl.uniform1f(paper.at.lens, lens); gl.uniform1f(paper.at.box, size); gl.uniform1f(paper.at.usual, usual);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.useProgram(body.p);
    gl.uniformMatrix4fv(body.at.camera, false, camera);
    gl.uniform3fv(body.at.palette, colors); gl.uniform3f(body.at.eye, ...eye); gl.uniform3f(body.at.sun, ...sun);
    gl.uniform1i(body.at.style, style); gl.uniform1f(body.at.still, 0); gl.uniform1f(body.at.grid, 1);
    gl.uniform2f(body.at.steps, small * 1.9, 0);
    const drawn = (poses, from) => {
      for (let p = 0; p < n; ++p) {
        const o = from + p * 7;
        gl.uniform3f(body.at.place, poses[o], poses[o + 1], poses[o + 2]); gl.uniform4f(body.at.turn, poses[o + 3], poses[o + 4], poses[o + 5], poses[o + 6]);
        gl.uniform3f(body.at.size, 1 / small, 1 / small, 1 / small);
        for (const m of parts[p]) { if (!m.rectangles) continue; gl.uniform3f(body.at.pivot, ...m.pivot); gl.bindVertexArray(m.vao); gl.drawElements(gl.TRIANGLES, m.rectangles * 6, gl.UNSIGNED_INT, 0); }
      }
    };
    let poses = now.held.all;
    if (style === STYLE.bits8 || style === STYLE.bits16) { // From a few sides only, like sprites
      const one = 2 * Math.PI / (style === STYLE.bits8 ? 8 : 16), [x, y, z, q] = poses.subarray(3, 7), seen = Math.atan2(2 * (x * z - q * y), 1 - 2 * (y * y + z * z)) - Math.atan2(poses[2] - eye[2], poses[0] - eye[0]), by = Math.round(seen / one) * one - seen;
      const c = Math.cos(by), s = Math.sin(by), qy = -Math.sin(by / 2), qw = Math.cos(by / 2), X0 = poses[0], Z0 = poses[2];
      poses = poses.slice();
      for (let o = 0; o < n * 7; o += 7) {
        const dx = poses[o] - X0, dz = poses[o + 2] - Z0, [a, b, d, e] = poses.subarray(o + 3, o + 7);
        poses.set([X0 + dx * c - dz * s, poses[o + 1], Z0 + dx * s + dz * c, qw * a + qy * d, qw * b + qy * e, qw * d - qy * a, qw * e - qy * b], o);
      }
    }
    // Shadows on the paper. No place gets darker twice
    gl.uniform4f(body.at.shadow, ...sun, 1); gl.uniform1f(body.at.solid, -1); gl.uniform4f(body.at.pale, 0.149, 0.2, 0.122, 0.20);
    gl.enable(gl.BLEND); gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE); gl.disable(gl.CULL_FACE);
    gl.enable(gl.STENCIL_TEST); gl.stencilFunc(gl.EQUAL, 0, 255); gl.stencilOp(gl.KEEP, gl.KEEP, gl.INCR);
    if (!now.grounded) drawn(poses, 0);
    gl.disable(gl.STENCIL_TEST); gl.disable(gl.BLEND); gl.enable(gl.CULL_FACE); gl.enable(gl.DEPTH_TEST);
    gl.uniform4f(body.at.shadow, 0, 1, 0, 0); gl.uniform4f(body.at.pale, 0, 0, 0, 0);
    gl.uniform1f(body.at.solid, 8 / 255);
    drawn(poses, 0);
    if (now.grounded && floor) {
      const wide = size * 0.75 / GROUND;
      gl.uniform1f(body.at.solid, 1);
      gl.uniform3f(body.at.place, size * 0.125, 0, size * 0.125); gl.uniform4f(body.at.turn, 0, 0, 0, 1); gl.uniform3f(body.at.pivot, 0, 0, 0); gl.uniform3f(body.at.size, wide, size / 512, wide);
      gl.bindVertexArray(floor.vao); gl.drawElements(gl.TRIANGLES, floor.rectangles * 6, gl.UNSIGNED_INT, 0);
    }
    if (now.two) { // The pale one: only its front, and what is behind it shows through
      gl.uniform4f(body.at.pale, 0.62, 0.80, 0.90, 0.62);
      gl.colorMask(false, false, false, false); drawn(all, n * 7); gl.colorMask(true, true, true, true);
      gl.depthFunc(gl.EQUAL); gl.enable(gl.BLEND); gl.uniform1f(body.at.solid, 0.5); drawn(all, n * 7);
      gl.disable(gl.BLEND); gl.depthFunc(gl.LESS);
    }
    // Lines and pixels. The plain styles get a thin line too, or a pale body would be hard to tell from paper
    gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE);
    gl.bindVertexArray(empty);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, W, H);
    gl.useProgram(inked.p);
    gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, f.depth);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, f.color);
    gl.uniform1i(inked.at.picture, 0); gl.uniform1i(inked.at.depth, 1);
    gl.uniform4f(inked.at.size, w, h, W, H); gl.uniform3f(inked.at.range, near / 2.6, far / 2.6, lens * least / 2);
    gl.uniform1f(inked.at.beat, Math.floor(performance.now() / 125) % 97); gl.uniform1f(inked.at.reach, 400);
    const styles = new Int32Array(16).fill(style), stirs = new Float32Array(16);
    stirs[1] = stir;
    gl.uniform1iv(inked.at.styles, styles); gl.uniform1fv(inked.at.stirs, stirs);
    gl.uniform3f(inked.at.blocks, ...[1, 2, 3].map(s => +(s === style)));
    gl.uniform3fv(inked.at.colors, STYLE_COLORS);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }
  setUp();
  return { set, paint, setUp, get shown() { return now; } };
}
