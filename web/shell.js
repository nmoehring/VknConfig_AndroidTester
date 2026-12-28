// The Graphilator itself: a smooth 3D model, unlike the voxels it shows.
// The page's own layout says where every key goes, so the model fits any phone, and the real
// buttons lie over it, unseen, to be pressed. Its screen is a hole: whatever is behind this
// canvas shows through, so the camera can fly in through it.
//
// Units are the page's pixels, y pointing down, z towards you. The screen's glass is at z = 0.
function makeShell(canvas) {
  const VERTEX = `#version 300 es
precision highp float;
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 direction;
uniform mat4 camera, pose;
uniform vec4 part;    // Middle of the part, and half its size
uniform vec3 press;   // How far it is pushed in, and how it leans
uniform float sink;   // How much of its height above the screen is left
out vec3 at;          // Where on the calculator, before it is turned
out vec3 world;
out vec3 normal;
void main() {
  at = position;
  vec3 p = position;
  if (p.z > 0.0) p.z *= sink;
  p.z -= press.x + dot(position.xy - part.xy, press.yz);
  vec4 w = pose * vec4(p, 1.0);
  world = w.xyz;
  normal = mat3(pose) * normalize(direction + vec3(press.yz, 0.0) * step(0.5, direction.z));
  gl_Position = camera * w;
}`;
  const FRAGMENT = `#version 300 es
precision highp float;
in vec3 at;
in vec3 world;
in vec3 normal;
uniform sampler2D print, shade;
uniform mat4 pose;
uniform vec3 eye, color;
uniform vec2 size;
uniform vec4 part, hole;   // hole: middle and half size of what is cut out of this face
uniform float glow;
uniform float holeRound, rough, dish, kind;   // kind: 0 plastic with shadows on it, 1 a key, 2 glass, 3 dark trim
out vec4 outColor;

float box(vec2 p, vec4 r, float round_) { vec2 q = abs(p - r.xy) - r.zw + round_; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - round_; }

// A photographer's studio: a pale room, a large soft light above to the left, a tall one to the right
vec3 room(vec3 r, float blur) {
  vec3 c = mix(vec3(0.42, 0.30, 0.36), vec3(0.92, 0.88, 0.90), smoothstep(-0.7, 0.9, -r.y));
  float z = max(r.z, 0.06);
  vec2 p = r.xy / z;
  vec2 a = abs(p - vec2(-0.62, -1.05)) - vec2(0.55, 0.42), b = abs(p - vec2(1.35, 0.1)) - vec2(0.16, 1.5);
  float s = 0.05 + blur * 0.9;
  c += vec3(2.3, 2.2, 2.15) * (1.0 - smoothstep(-s, s, max(a.x, a.y)));
  c += vec3(0.95, 0.9, 1.0) * (1.0 - smoothstep(-s, s, max(b.x, b.y)));
  return c;
}
float grain(vec2 p) { return fract(sin(dot(floor(p), vec2(12.9898, 78.233))) * 43758.5453); }

void main() {
  if (hole.z > 0.0 && box(at.xy, hole, holeRound) < 0.0) discard;
  vec3 n = normalize(normal), v = normalize(eye - world);
  if (kind < 0.5 && dot(n, v) < -0.06) discard; // The inside of the far wall is not to be seen through the screen's opening
  vec2 uv = at.xy / size;

  if (kind > 1.5 && kind < 2.5) { // The glass only adds what it reflects
    vec3 r = reflect(-v, n);
    float f = 0.04 + 0.96 * pow(1.0 - max(dot(n, v), 0.0), 5.0);
    vec2 q = (at.xy - part.xy) / part.zw;
    float sheen = smoothstep(0.35, 0.36, q.x * 0.35 - q.y * 0.9 - 0.05) * 0.01;
    // From the side a screen like this gets darker and paler, and the lights of the room slide over it
    float side = 1.0 - max(dot(n, v), 0.0), dim = smoothstep(0.03, 0.75, side) * 0.72;
    vec3 seen = room(r, 0.0), glare = max(seen - 1.1, 0.0) * smoothstep(0.02, 0.2, side) * 0.2;
    outColor = vec4(seen * f * 0.75 + sheen + glare + vec3(0.30, 0.33, 0.31) * dim * 0.45, dim);
    return;
  }

  // Tops of keys are slightly hollow, to hold a fingertip
  float top = smoothstep(0.75, 0.98, normalize(mat3(transpose(pose)) * n).z);
  if (dish > 0.0) n = normalize(n - mat3(pose) * vec3((at.xy - part.xy) / max(part.z, part.w) * dish * top, 0.0));
  n = normalize(n + (vec3(grain(at.xy * 3.0), grain(at.xy * 3.0 + 9.0), 0.0) - 0.5) * 0.012 * rough);

  vec3 base = color * color;
  if (kind < 1.5 && top > 0.0) {
    vec4 ink = texture(print, uv);
    vec3 c = ink.a > 0.0 ? ink.rgb / ink.a : vec3(0.0);
    base = mix(base, c * c, ink.a * step(0.5, top));
  }
  float dark = kind < 0.5 ? texture(shade, uv).a * top : 0.0;

  vec3 sun = normalize(vec3(-0.42, -0.62, 0.95));
  float facing = dot(n, sun), wrap = clamp((facing + 0.25) / 1.25, 0.0, 1.0);
  vec3 sky = mix(vec3(0.36, 0.26, 0.31), vec3(0.56, 0.54, 0.56), 0.5 - 0.5 * n.y);
  vec3 light = sky * (1.0 - dark * 0.62) + vec3(0.62, 0.585, 0.57) * wrap * (1.0 - dark);
  vec3 c = base * light;
  c += base * base * vec3(0.10, 0.03, 0.05) * (1.0 - wrap); // Light that gets into plastic comes out redder

  vec3 h = normalize(sun + v), r = reflect(-v, n);
  float a = rough * rough, nh = max(dot(n, h), 0.0), d = nh * nh * (a * a - 1.0) + 1.0;
  float shine = a * a / (3.14159 * d * d) * 0.05 * max(facing, 0.0);
  float f = 0.04 + 0.5 * (1.0 - rough) * pow(1.0 - max(dot(n, v), 0.0), 4.0);
  c += (min(shine, 2.0) + room(r, rough) * f * (1.0 - rough * 0.75)) * (1.0 - dark * 0.8);
  // A pressed key lights up, most at its edges, as if there were a lamp under it
  vec2 rim = abs(at.xy - part.xy) / max(part.zw, vec2(1.0));
  float pale = smoothstep(0.25, 0.8, dot(color * color, vec3(0.3, 0.55, 0.15))); // Pale keys can't get lighter, so they blush
  c *= mix(vec3(1.0), vec3(1.0, 0.66, 0.78), glow * pale * 0.75);
  c += (base * 0.35 + vec3(0.30, 0.10, 0.16)) * glow * (1.0 - pale) * (0.25 + 0.75 * smoothstep(0.35, 1.0, max(rim.x, rim.y)));
  outColor = vec4(sqrt(clamp(c, 0.0, 1.0)), 1.0);
}`;

  const gl = canvas.getContext('webgl2', { antialias: true, alpha: true, premultipliedAlpha: true });
  if (!gl) return null;
  const hex = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16) / 255);
  let program, at, printed, shaded, parts = [], frame = null;

  function setUp() {
    program = gl.createProgram();
    at = null;
    for (const [kind, source] of [[gl.VERTEX_SHADER, VERTEX], [gl.FRAGMENT_SHADER, FRAGMENT]]) {
      const s = gl.createShader(kind);
      gl.shaderSource(s, source); gl.compileShader(s); gl.attachShader(program, s);
    }
    gl.linkProgram(program);
    printed = gl.createTexture(); shaded = gl.createTexture();
    gl.enable(gl.DEPTH_TEST);
    gl.blendFunc(gl.ONE, gl.ONE);
  }

  function check() { // Waits for the program, so it is left until there is nothing else to do
    if (!gl.getProgramParameter(program, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(gl.getProgramInfoLog(program));
    at = {};
    for (const n of ['camera', 'pose', 'part', 'press', 'print', 'shade', 'eye', 'color', 'size', 'hole', 'holeRound', 'rough', 'dish', 'kind', 'glow', 'sink']) at[n] = gl.getUniformLocation(program, n);
  }

  // --- shapes
  // Goes round a shape whose corners are rounded, giving points and which way is out.
  // corners: [x, y, radius], clockwise on screen. A corner that turns the other way is an inner one.
  function outline(corners) {
    const out = [], n = corners.length, STEPS = 9;
    for (let i = 0; i < n; ++i) {
      const [px, py] = corners[(i + n - 1) % n], [x, y, r] = corners[i], [qx, qy] = corners[(i + 1) % n];
      const a = Math.hypot(x - px, y - py), b = Math.hypot(qx - x, qy - y);
      const ix = (x - px) / a, iy = (y - py) / a, ox = (qx - x) / b, oy = (qy - y) / b, inner = ix * oy - iy * ox < 0;
      const cx = x - ix * r + ox * r, cy = y - iy * r + oy * r; // Middle of the rounding
      for (let k = 0; k <= STEPS; ++k) {
        const t = k / STEPS * Math.PI / 2, c = Math.cos(t), s = Math.sin(t);
        const ux = -ox * c + ix * s, uy = -oy * c + iy * s, side = inner ? -1 : 1;
        out.push([cx + ux * r, cy + uy * r, ux * side, uy * side]);
      }
    }
    return out;
  }
  const rounded = (r, round, low = round) => outline([[r.x, r.y, round], [r.x + r.w, r.y, round], [r.x + r.w, r.y + r.h, low], [r.x, r.y + r.h, low]]);

  // Drags a side view round an outline. Each step of it: how far in, how high, and which way it
  // looks (outwards, and up). The last one is filled in, if there is to be a lid: 1 facing front, -1 back.
  function sweep(edge, side, lid) {
    const v = [], index = [], n = edge.length;
    for (const [inward, z, out_, up] of side) for (const [x, y, ux, uy] of edge) v.push(x - ux * inward, y - uy * inward, z, ux * out_, uy * out_, up);
    for (let s = 0; s + 1 < side.length; ++s) for (let i = 0; i < n; ++i) {
      const a = s * n + i, b = s * n + (i + 1) % n;
      index.push(a, b, a + n, b, b + n, a + n);
    }
    if (lid) {
      const [inward, z] = side[side.length - 1], first = v.length / 6;
      let mx = 0, my = 0;
      for (const [x, y] of edge) { mx += x / n; my += y / n; }
      for (const [x, y, ux, uy] of edge) v.push(x - ux * inward, y - uy * inward, z, 0, 0, Math.sign(+lid));
      v.push(mx, my, z, 0, 0, Math.sign(+lid));
      for (let i = 0; i < n; ++i) index.push(first + i, first + (i + 1) % n, first + n);
    }
    return { v: new Float32Array(v), index: new Uint32Array(index) };
  }
  // A side view that rises, and rounds over at the top
  function rise(from, to, round, taper) {
    const side = [[0, from, 1, 0], [taper * 0.8, to - round, 1, 0.05]];
    for (let k = 1; k <= 7; ++k) { const t = k / 7 * Math.PI / 2; side.push([taper + round * (1 - Math.cos(t)), to - round + round * Math.sin(t), Math.cos(t), Math.sin(t)]); }
    return side;
  }

  function add(mesh, look) {
    const vao = gl.createVertexArray(), buffers = [gl.createBuffer(), gl.createBuffer()];
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffers[0]);
    gl.bufferData(gl.ARRAY_BUFFER, mesh.v, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 24, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 24, 12);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, buffers[1]);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, mesh.index, gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    parts.push({ vao, buffers, count: mesh.index.length, kind: 0, rough: 0.35, dish: 0, hole: null, holeRound: 0, down: 0, goal: 0, speed: 0, glow: 0, since: 0, lean: [0, 0], leanGoal: [0, 0], ...look });
  }

  const FACE = 9; // Height of the front of the body above the screen
  const middle = r => [r.x + r.w / 2, r.y + r.h / 2, r.w / 2, r.h / 2];

  // plan: { w, h, body, glass, lcd, keys: [{ name, rect, kind }], pad, words(context) }
  function build(plan) {
    for (const p of parts) { gl.deleteVertexArray(p.vao); p.buffers.forEach(b => gl.deleteBuffer(b)); }
    parts = [];
    frame = plan;
    const { body, glass, lcd } = plan;
    add(sweep(rounded(body, 30, 40), [[7, -44, 0, -1], [2, -42, 0.7, -0.7], [0, -37, 1, 0], ...rise(-36, FACE, 13, 0).slice(1)], true),
      { color: hex('#f79fc0'), rect: middle(body), hole: middle(glass), holeRound: 17, rough: 0.3, sinks: true });
    // The back, for when it turns round: a lid for the batteries it doesn't need, a thumb rest
    // to open it by, and four rubber feet
    add(sweep(rounded(body, 30, 40), [[7, -44, 0, -1]], -1), { color: hex('#f79fc0'), rect: middle(body), kind: 3, rough: 0.35, back: true });
    const raise = (low, high, round) => { const side = [[0, low, 1, 0]]; for (let k = 0; k <= 5; ++k) { const t = k / 5 * Math.PI / 2; side.push([round * (1 - Math.cos(t)), high + round - round * Math.sin(t), Math.cos(t), -Math.sin(t)]); } return side; };
    const back = (x, y, w_, h_, round, high, color, rough) => { const r = { x: body.x + body.w * x, y: body.y + body.h * y, w: body.w * w_, h: h_ ? body.h * h_ : body.w * w_ }; add(sweep(rounded(r, Math.min(round, r.w / 2 - 0.1, r.h / 2 - 0.1)), raise(-43, -44 - high, Math.min(2, high)), -1), { color: hex(color), rect: middle(r), kind: 3, rough, back: true }); };
    back(0.17, 0.42, 0.66, 0.38, 18, 2.5, '#e888ae', 0.45);
    back(0.42, 0.455, 0.16, 0.022, 9, 4.5, '#8e2453', 0.4);
    for (const x of [0.09, 0.82]) for (const y of [0.06, 0.885]) back(x, y, 0.09, 0, 99, 5, '#4a1a35', 0.8);
    // The rim of the screen: over the edge and down
    const rim = [];
    for (let k = 0; k <= 8; ++k) { const t = k / 8 * Math.PI / 2; rim.push([-3.500 + 4.500 * Math.sin(t), FACE + 0.6 - 4.500 * (1 - Math.cos(t)), -Math.sin(t), Math.cos(t)]); }
    rim.push([1.2, 2, -1, 0.1]);
    add(sweep(rounded(glass, 17), rim, false), { color: hex('#e88bb0'), rect: middle(glass), kind: 3, rough: 0.25, sinks: true });
    add(sweep(rounded(glass, 17), [[0.5, 2, 0, 1]], true), { color: hex('#2b0d1e'), rect: middle(glass), kind: 3, hole: middle(lcd), holeRound: 6, rough: 0.2 });
    add(sweep(rounded(lcd, 6), [[-0.8, 2.1, -0.4, 1], [0.6, 1.4, -0.9, 0.4], [0.8, 0, -1, 0]], false), { color: hex('#4a1a35'), rect: middle(lcd), kind: 3, rough: 0.3 });
    const colors = { f: '#8e2453', d: '#8e2453', o: '#ffd66b', go: '#176b7c', plain: '#fff3f7' };
    for (const { name, rect, kind } of plan.keys) {
      const low = kind === 'f', round = Math.min(12, rect.h * 0.33);
      add(sweep(rounded(rect, round), rise(FACE - 6, FACE + (low ? 6 : 9), 3.2, 1.4), true), { name, color: hex(colors[kind]), rect: middle(rect), kind: 1, dish: low ? 0.05 : 0.13, rough: kind === 'plain' || kind === 'o' ? 0.55 : 0.42, deep: low ? 5 : 7.5 });
    }
    const p = plan.pad, x = [p.x, p.x + p.w * 0.32, p.x + p.w * 0.68, p.x + p.w], y = [p.y, p.y + p.h * 0.27, p.y + p.h * 0.73, p.y + p.h], o = 11, i = 5;
    add(sweep(outline([[x[1], y[0], o], [x[2], y[0], o], [x[2], y[1], i], [x[3], y[1], o], [x[3], y[2], o], [x[2], y[2], i], [x[2], y[3], o], [x[1], y[3], o], [x[1], y[2], i], [x[0], y[2], o], [x[0], y[1], o], [x[1], y[1], i]]),
      rise(FACE - 6, FACE + 10, 3.6, 1), true), { name: 'pad', color: hex('#8e2453'), rect: middle(p), kind: 1, dish: 0.16, rough: 0.42, deep: 3 });
    add(sweep(rounded({ x: glass.x + 1, y: glass.y + 1, w: glass.w - 2, h: glass.h - 2 }, 16), [[0, 3.5, 0, 1]], true), { color: [0, 0, 0], rect: middle(glass), kind: 2 });
    paint();
    shell.draw();
  }

  // What is printed on it, and the shadows the keys throw, each drawn flat and laid on top
  function paint() {
    const { w, h, keys, pad, glass } = frame, dpr = Math.min(devicePixelRatio || 1, 3);
    const sheet = scale => { const c = document.createElement('canvas'); c.width = Math.round(w * scale); c.height = Math.round(h * scale); const g = c.getContext('2d'); g.scale(scale, scale); return [c, g]; };
    const load = (texture, c) => {
      gl.bindTexture(gl.TEXTURE_2D, texture);
      gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, true);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, c);
      gl.generateMipmap(gl.TEXTURE_2D);
      for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    };
    const [ink, g] = sheet(dpr);
    frame.words(g);
    load(printed, ink);
    const SHADOW = 1, [dark, s] = sheet(SHADOW);
    const shapes = path => {
      for (const { rect: r } of keys) path(r.x, r.y, r.w, r.h, Math.min(12, r.h * 0.33));
      path(pad.x + pad.w * 0.32, pad.y, pad.w * 0.36, pad.h, 11);
      path(pad.x, pad.y + pad.h * 0.27, pad.w, pad.h * 0.46, 11);
    };
    const cast = (dx, dy, blur, alpha, grow) => { // Only the shadow lands on the sheet, not the shape
      s.shadowColor = `rgba(0,0,0,${alpha})`; s.shadowBlur = blur * SHADOW; s.shadowOffsetX = (dx + 9999) * SHADOW; s.shadowOffsetY = dy * SHADOW;
      shapes((x, y, w_, h_, r) => { s.beginPath(); s.roundRect(x - 9999 - grow, y - grow, w_ + grow * 2, h_ + grow * 2, r + grow); s.fill(); });
    };
    cast(4, 7, 11, 0.5, 0);
    cast(1, 1.5, 3, 0.75, 1);
    s.shadowOffsetX = s.shadowOffsetY = 0; s.shadowBlur = 5; s.shadowColor = 'rgba(0,0,0,.35)'; s.strokeStyle = 'rgba(0,0,0,.25)'; s.lineWidth = 3;
    s.beginPath(); s.roundRect(glass.x - 2, glass.y - 2, glass.w + 4, glass.h + 4, 18); s.stroke();
    load(shaded, dark);
  }

  // --- the camera
  // At rest it is straight in front, just far enough for the page's pixels to match the model's.
  // near is how many times closer it has come. focus is what it looks at, and it puts that at `to`.
  const view = { near: 1, // Smaller than 1 is further away
    focus: null, to: null, tiltX: 0, tiltY: 0 };
  const FAR = 1150;
  const times = (a, b) => { const o = new Float32Array(16); for (let c = 0; c < 4; ++c) for (let r = 0; r < 4; ++r) o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3]; return o; };
  function look() {
    const { w, h, body } = frame, focus = view.focus ?? [w / 2, h / 2], to = view.to ?? [w / 2, h / 2], far = FAR / view.near;
    // On the plane z = 0, a point lands on the page at to + (point - focus) * near
    const n = Math.max(4, far - 560), f = far + 900;
    const ex = focus[0] - (to[0] - w / 2) / view.near, ey = focus[1] - (to[1] - h / 2) / view.near;
    const sx = 2 * FAR / w, sy = -2 * FAR / h, a = -(f + n) / (f - n), b = -2 * f * n / (f - n);
    const camera = times(new Float32Array([sx, 0, 0, 0, 0, sy, 0, 0, 0, 0, a, -1, 0, 0, b, 0]), new Float32Array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -ex, -ey, -far, 1]));
    const cx = body.x + body.w / 2, cy = body.y + body.h / 2, cz = -16;
    const [ca, sa, cb, sb] = [Math.cos(view.tiltX), Math.sin(view.tiltX), Math.cos(view.tiltY), Math.sin(view.tiltY)];
    const turn = new Float32Array([cb, sa * sb, -ca * sb, 0, 0, ca, sa, 0, sb, -sa * cb, ca * cb, 0, 0, 0, 0, 1]);
    const move = (x, y, z) => new Float32Array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1]);
    return { camera, pose: times(move(cx, cy, cz), times(turn, move(-cx, -cy, -cz))), eye: [ex, ey, far] };
  }

  function render(sharp) {
    if (!frame || gl.isContextLost()) return;
    if (!at) check();
    const w = Math.round(frame.w * sharp), h = Math.round(frame.h * sharp);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    gl.viewport(0, 0, w, h);
    gl.clearColor(0, 0, 0, 0);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    const { camera, pose, eye } = look();
    gl.useProgram(program);
    gl.uniformMatrix4fv(at.camera, false, camera);
    gl.uniformMatrix4fv(at.pose, false, pose);
    gl.uniform3f(at.eye, ...eye);
    gl.uniform2f(at.size, frame.w, frame.h);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, printed); gl.uniform1i(at.print, 0);
    gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, shaded); gl.uniform1i(at.shade, 1);
    // Seen from the side, the face lies lower around the screen, or its rim would hide a part of it
    const turned = Math.min(1, Math.hypot(view.tiltX, view.tiltY) / 0.3), aside = turned * turned * (3 - 2 * turned);
    const behind = !shell.facing; // From in front, the back would show through the screen's opening
    for (const p of parts) {
      if (p.back && !behind) continue;
      gl.uniform4f(at.part, ...p.rect);
      gl.uniform3f(at.press, p.down * (p.deep ?? 0), ...p.lean);
      gl.uniform3f(at.color, ...p.color);
      gl.uniform4f(at.hole, ...(p.hole ?? [0, 0, 0, 0]));
      gl.uniform1f(at.holeRound, p.holeRound);
      gl.uniform1f(at.rough, p.rough);
      gl.uniform1f(at.dish, p.dish);
      gl.uniform1f(at.kind, p.kind);
      gl.uniform1f(at.glow, p.glow);
      gl.uniform1f(at.sink, p.sinks ? 1 - 0.68 * aside : 1);
      if (p.kind === 2) { gl.enable(gl.BLEND); gl.depthMask(false); }
      gl.bindVertexArray(p.vao);
      gl.drawElements(gl.TRIANGLES, p.count, gl.UNSIGNED_INT, 0);
    }
    gl.depthMask(true);
    gl.disable(gl.BLEND);
    gl.bindVertexArray(null);
  }

  // --- moving parts. It is only drawn while something moves.
  let running = 0, last = 0, tiltGoal = null, held = false;
  function step(now) {
    const dt = Math.min(0.05, (now - last) / 1000 || 0.016), k = 1 - Math.exp(-dt * 28);
    last = now;
    let busy = held;
    for (const p of parts) {
      // Down is quick. Back up is a spring, which overshoots a little.
      if (p.goal) { p.down += (p.goal - p.down) * (1 - Math.exp(-dt * 60)); p.speed = 0; }
      else for (let i = 0; i < 4; ++i) { p.speed += (-900 * p.down - 26 * p.speed) * dt / 4; p.down += p.speed * dt / 4; }
      p.glow = p.goal ? 1 : p.glow * Math.exp(-dt * 7);
      for (const i of [0, 1]) p.lean[i] += (p.leanGoal[i] - p.lean[i]) * k;
      if (Math.abs(p.goal - p.down) > 0.004 || Math.abs(p.speed) > 0.05 || (!p.goal && p.glow > 0.01) || Math.abs(p.leanGoal[0] - p.lean[0]) + Math.abs(p.leanGoal[1] - p.lean[1]) > 0.0004) busy = true; else { p.down = p.goal; p.speed = 0; if (!p.goal) p.glow = 0; p.lean = [...p.leanGoal]; }
    }
    if (tiltGoal) {
      const t = 1 - Math.exp(-dt * (held ? 22 : 5));
      view.tiltX += (tiltGoal[0] - view.tiltX) * t; view.tiltY += (tiltGoal[1] - view.tiltY) * t;
      if (!held && Math.abs(view.tiltX) + Math.abs(view.tiltY) < 0.002) { view.tiltX = view.tiltY = 0; tiltGoal = null; } else busy = true;
      shell.onTilt?.();
    }
    render(Math.min(devicePixelRatio || 1, busy ? 2 : 3));
    running = busy ? requestAnimationFrame(step) : 0;
  }

  const shell = {
    view, build,
    get ready() { return !!frame; },
    get facing() { return Math.cos(view.tiltX) * Math.cos(view.tiltY) > 0.05; }, // Whether its front can be seen
    draw() { if (!running) { last = performance.now(); running = requestAnimationFrame(step); } },
    drawNow() { render(Math.min(devicePixelRatio || 1, 2)); },
    press(name, down) {
      const lean = { up: [0, 0.055], down: [0, -0.055], left: [0.045, 0], right: [-0.045, 0] }[name], p = parts.find(q => q.name === (lean ? 'pad' : name));
      if (!p) return;
      const set = () => { p.goal = +down; p.leanGoal = lean && down ? lean.map(v => -v) : [0, 0]; shell.draw(); };
      clearTimeout(p.later);
      if (down) { p.since = performance.now(); set(); }
      else if (p.goal) p.later = setTimeout(set, Math.max(0, 95 - (performance.now() - p.since))); // Even a quick tap can be seen
    },
    tilt(x, y) { held = true; tiltGoal = [Math.max(-0.6, Math.min(0.6, x)), Math.max(-Math.PI, Math.min(Math.PI, y))]; shell.draw(); },
    release() { held = false; if (tiltGoal) tiltGoal = [0, 0]; shell.draw(); },
    // Where something lying on the screen's glass at x, y lands on the page, as a CSS matrix
    lay(x, y) {
      const { camera, pose } = look(), m = times(camera, pose), { w, h } = frame, out = [];
      const page = (cx, cy, cw) => [(cx + cw) * w / 2, (cw - cy) * h / 2, 0, cw];
      for (const c of [0, 4]) out.push(...page(m[c], m[c + 1], m[c + 3]));
      out.push(0, 0, 1, 0);
      out.push(...page(m[0] * x + m[4] * y + m[12], m[1] * x + m[5] * y + m[13], m[3] * x + m[7] * y + m[15]));
      const k = out[15];
      return `matrix3d(${out.map(v => (v / k).toFixed(9)).join(',')})`;
    }
  };
  canvas.addEventListener('webglcontextlost', e => e.preventDefault());
  canvas.addEventListener('webglcontextrestored', () => { parts = []; setUp(); if (frame) build(frame); });
  setUp();
  return shell;
}
