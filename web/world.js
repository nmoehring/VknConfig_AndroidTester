// The land, drawn as triangles. Voxigen grows it; this decides what to draw, and lights it.
function makeWorld(canvas, engine, tell) {
  const VERTEX = `#version 300 es
precision highp float;
layout(location = 0) in uvec4 corner;   // x, y, z in voxels, and which way the face looks
layout(location = 1) in uint material;
uniform mat4 camera;
uniform vec4 place;   // Where the object's pivot is, and its size
uniform vec3 pivot;
uniform vec4 turn;    // How it is turned, as a quaternion
uniform vec2 stretch; // Across, and up
uniform float grow;
out vec3 world;
out vec3 local;
flat out vec3 normal;
flat out uint kind;
const vec3 FACES[6] = vec3[](vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, -1, 0), vec3(0, 0, 1), vec3(0, 0, -1));
vec3 spin(vec3 p) { return p + 2.0 * cross(turn.xyz, cross(turn.xyz, p) + turn.w * p); }
void main() {
  local = vec3(corner.xyz);
  world = spin((local - pivot) * stretch.xyx) * place.w + place.xyz;
  normal = spin(FACES[corner.w]);
  kind = material;
  gl_Position = camera * vec4(world, 1.0);
  // Where one long edge meets several short ones, rounding can leave pinholes. Growing every
  // rectangle by a fraction of a pixel closes them.
  int c = gl_VertexID & 3, d = int(corner.w) / 2;
  if ((corner.w & 1u) == 1u) c = 3 - c;
  vec3 out_ = vec3(0.0);
  out_[(d + 1) % 3] = c == 1 || c == 2 ? 1.0 : -1.0;
  out_[(d + 2) % 3] = c > 1 ? 1.0 : -1.0;
  gl_Position += camera * vec4(spin(out_) * grow * max(gl_Position.w, 0.0), 0.0);
}`;

  // Light, and everything that takes light away between a thing and the eye.
  const AIR = `
uniform vec3 eye, sun, sunColor, skyHigh, skyLow;
uniform vec3 fog;      // The distance where nothing is left, how thick the mist is, how high it lies
uniform float water;
vec3 sky(vec3 dir) {
  vec3 c = mix(skyLow, skyHigh, smoothstep(0.0, 0.55, dir.y));
  float near = max(dot(dir, sun), 0.0);
  return c + sunColor * (0.10 * pow(near, 8.0) + 0.9 * smoothstep(0.9988, 0.9994, near));
}
// 1. Viewing distance: space itself slowly uses the light up. By fog.x, 2% is left.
// 2. Mist lies low. Its droplets scatter light as well as block it, so it turns pale and
//    glows towards the sun. That is why it hides things sooner than its darkness would.
vec3 throughAir(vec3 color, vec3 at) {
  vec3 way = at - eye;
  float far = length(way);
  vec3 dir = way / far;
  if (fog.y > 0.0) {
    float a = exp(-max(eye.y - water, 0.0) / fog.z), b = exp(-max(at.y - water, 0.0) / fog.z);
    float dy = eye.y - at.y;
    float thick = fog.y * far * (abs(dy) < 0.5 ? a : (b - a) * fog.z / dy);
    vec3 glow = mix(skyLow, vec3(dot(skyLow, vec3(0.3333))), 0.5) * 1.05 + sunColor * 0.22 * pow(max(dot(dir, sun), 0.0), 4.0);
    color = mix(glow, color, exp(-max(thick, 0.0)));
  }
  float left = exp(-4.0 * pow(far / fog.x, 3.0)); // Cubed, so that near things stay clear
  return mix(sky(vec3(dir.x, max(dir.y, 0.0) * 0.4, dir.z)), color, left);
}`;

  const FRAGMENT = `#version 300 es
precision highp float;
precision highp sampler2DShadow;
in vec3 world;
in vec3 local;
flat in vec3 normal;
flat in uint kind;
uniform vec3 palette[32];
uniform vec4 lamp;        // Colour of the lantern the walker carries, and how far it reaches
uniform vec3 dim;         // Light from the whole sky
uniform vec4 tint;        // The colour of the hour, and how far everything takes it on
uniform mat4 fromSun;
uniform vec4 shade;       // Middle of the shadow map on the ground, its reach, and whether to use it
uniform vec2 dark;        // How dark the hour is, and whether darkness is a colour
uniform float dot_;       // 1 when this is so far away that it is only a dark speck
uniform float solid;      // Less than 1 for the blur behind something moving
uniform sampler2DShadow shadows;
out vec4 outColor;
${AIR}
// How much of the sun gets here. The map holds how far each ray from the sun went before it
// hit something. Anything further along that ray is in shadow.
float sunlight() {
  vec2 out_ = abs(world.xz - shade.xy) / shade.z;
  float edge = max(out_.x, out_.y);
  if (shade.w < 0.5 || edge > 1.0) return 1.0;
  vec4 p = fromSun * vec4(world + normal * 0.35, 1.0);
  vec3 q = p.xyz * 0.5 + 0.5;
  if (any(greaterThan(abs(p.xyz), vec3(1.0)))) return 1.0;
  q.z -= 0.0006;
  float px = 0.75 / float(textureSize(shadows, 0).x), sum = 0.0;
  sum += texture(shadows, q + vec3(-px, -px, 0)) + texture(shadows, q + vec3(px, -px, 0));
  sum += texture(shadows, q + vec3(-px, px, 0)) + texture(shadows, q + vec3(px, px, 0));
  return mix(sum * 0.25, 1.0, smoothstep(0.8, 1.0, edge));
}
// Darkness is never black, which glasses that you see through can't show. It is a colour, and the
// darker, the further it goes from the thing's own colour to red, to purple, to blue. Less of it
// is lit as well, so that in the room around you more shows through.
vec3 darken(vec3 base, float d) {
  vec3 hue = d < 0.64 ? mix(vec3(1.0, 0.13, 0.10), vec3(0.40, 0.07, 0.62), smoothstep(0.32, 0.64, d))
                      : mix(vec3(0.40, 0.07, 0.62), vec3(0.03, 0.10, 0.66), smoothstep(0.64, 0.96, d));
  float bright = 0.10 + 1.25 * dot(base, vec3(0.30, 0.55, 0.15));
  return mix(base, bright * hue, 0.88 * smoothstep(0.02, 0.34, d)) * mix(1.15, 0.42, d);
}
// How much of the sun gets here, over a circle on this face as wide as a few voxels. The edge of a
// shadow is then wide enough to go through every colour, and a small thing's shadow never gets
// as dark as a big one's.
float softSunlight() {
  vec2 out_ = abs(world.xz - shade.xy) / shade.z;
  float edge = max(out_.x, out_.y);
  if (shade.w < 0.5 || edge > 1.0) return 1.0;
  vec3 a = abs(normal.y) > 0.5 ? vec3(1, 0, 0) : vec3(0, 1, 0), b = cross(normal, a);
  vec3 p = (fromSun * vec4(world + normal * 0.35, 1.0)).xyz * 0.5 + 0.5;
  vec3 pa = mat3(fromSun) * a * 0.5, pb = mat3(fromSun) * b * 0.5;
  if (any(greaterThan(abs(p - 0.5), vec3(0.49)))) return 1.0;
  p.z -= 0.0006;
  float turned = 0.5 * fract(52.9829 * fract(dot(gl_FragCoord.xy, vec2(0.06711, 0.00584)))), sum = 0.0;
  for (int i = 0; i < 16; ++i) {
    float r = 3.8 * sqrt((float(i) + 0.5) / 16.0), t = turned + float(i) * 2.39996;
    sum += texture(shadows, p + pa * r * cos(t) + pb * r * sin(t));
  }
  return mix(sum / 16.0, 1.0, smoothstep(0.8, 1.0, edge));
}
void main() {
  vec3 base = palette[kind & 31u];
  base *= base;
  // Faint seams between voxels, while they are big enough on screen to see
  vec3 wide = fwidth(local);
  vec3 near = abs(fract(local) - 0.5);
  vec3 seam = smoothstep(0.5 - 1.5 * wide, vec3(0.5), near) * step(1e-5, wide) * smoothstep(0.3, 0.08, wide);
  base *= 1.0 - 0.16 * max(seam.x, max(seam.y, seam.z));

  float facing = max(dot(normal, sun), 0.0);
  bool coloured = dark.y > 0.5;
  float lit = facing > 0.0 ? facing * (coloured ? softSunlight() : sunlight()) : 0.0;
  vec3 light = dim * (0.72 + 0.28 * normal.y + 0.08 * abs(normal.x)) + sunColor * lit;
  vec3 toEye = eye - world;
  float far = length(toEye);
  float near_ = max(dot(normal, toEye / far), 0.0) * pow(max(1.0 - far / lamp.w, 0.0), 2.0);
  light += lamp.rgb * near_;
  // In coloured light, things of other colours would turn black. They keep their brightness instead.
  vec3 color;
  if (coloured) {
    float d = (1.0 - min(lit / clamp(sun.y * 0.95, 0.2, 0.38), 1.0)) * (0.90 - 0.10 * normal.y);
    d /= mix(1.0, 0.80, smoothstep(0.3, 0.8, normal.y)); // The ground under something gets darkest of all
    d = mix(dark.x, 1.0, d) - 0.6 * near_ * step(0.01, lamp.r);
    color = mix(darken(base, clamp(d, 0.0, 1.0)), darken(vec3(0.02), 0.95), dot_);
  } else {
    base = mix(base, dot(base, vec3(0.30, 0.55, 0.15)) * tint.rgb * 1.5, tint.a);
    color = mix(base * light + dim * 0.05 * tint.a, mix(vec3(0.012, 0.006, 0.012), dim * 0.1, tint.a), dot_);
  }

  // 3. Water is one more fog, with a flat top. It eats red light first.
  if (world.y < water) {
    float under = (water - world.y) * far / max(eye.y - world.y, 0.01);
    vec3 left = exp(-under * vec3(0.22, 0.075, 0.06));
    color = color * left + (1.0 - left) * vec3(0.015, 0.16, 0.19) * (dim + sunColor * 0.5);
  }
  outColor = vec4(sqrt(max(throughAir(color, world), 0.0)), solid);
}`;

  const FLAT = `#version 300 es
precision highp float;
layout(location = 0) in uvec4 corner;
uniform mat4 camera;
uniform vec4 place;
out vec3 world;
void main() {
  vec2 c = vec2(gl_VertexID == 1 || gl_VertexID == 2, gl_VertexID > 1) * 2.0 - 1.0;
  world = vec3(place.x + c.x * place.w, place.y, place.z + c.y * place.w);
  gl_Position = camera * vec4(world, 1.0);
}`;
  const SURFACE = `#version 300 es
precision highp float;
in vec3 world;
uniform float beat;
out vec4 outColor;
${AIR}
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
  vec3 way = world - eye;
  float far = length(way);
  way /= far;
  // Each two-voxel tile of water leans its own way, and changes its mind on the beat
  vec2 tile = mod(floor(world.xz / 2.0), 512.0);
  float calm = smoothstep(150.0, 30.0, far);
  vec2 lean = (vec2(hash(tile + beat), hash(tile + beat + 31.0)) - 0.5) * 0.16 * calm;
  vec3 up = normalize(vec3(lean.x, 1.0, lean.y));
  vec3 bounce = reflect(way, up);
  bounce.y = abs(bounce.y);
  float shine = 0.06 + 0.94 * pow(1.0 - max(dot(-way, up), 0.0), 5.0);
  vec3 color = sky(bounce) + sunColor * 0.8 * pow(max(dot(bounce, sun), 0.0), 60.0);
  outColor = vec4(sqrt(max(throughAir(color, world), 0.0)), clamp(shine, 0.0, 0.85));
}`;
  const FULL = `#version 300 es
precision highp float;
uniform vec4 lens;   // tan of half the view across and up, then cos and sin of looking up
uniform vec2 turn;
out vec3 way;
void main() {
  vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
  vec3 v = vec3(p.x * lens.x, p.y * lens.y, 1.0);
  float up = v.y * lens.z + v.z * lens.w, on = v.z * lens.z - v.y * lens.w;
  way = vec3(on * turn.x - v.x * turn.y, up, on * turn.y + v.x * turn.x);
  gl_Position = vec4(p, 1.0, 1.0);
}`;
  const SKY = `#version 300 es
precision highp float;
in vec3 way;
out vec4 outColor;
${AIR}
void main() { outColor = vec4(sqrt(sky(normalize(way))), 1.0); }`;
  const NOTHING = `#version 300 es
precision mediump float;
void main() {}`;

  const PALETTE = new Float32Array(32 * 3);
  for (let i = 1, c; (c = engine._vox_color(i)) >= 0; ++i) PALETTE.set([c >> 16, c >> 8 & 255, c & 255].map(v => v / 255), i * 3);

  const LIGHTS = {
    day: { sun: [0.5, 0.72, 0.36], sunColor: [0.86, 0.79, 0.67], dim: [0.36, 0.39, 0.47], high: [0.16, 0.42, 0.75], low: [0.72, 0.80, 0.86], lamp: [0, 0, 0, 1], filter: [1, 1, 1, 0], dark: 0 },
    // Glasses that you see through can't show black, only add light. So these get darker by
    // changing colour, as a film does with a filter, and never go below a glow.
    dusk: { sun: [0.62, 0.24, 0.52], sunColor: [1.3, 0.46, 0.26], dim: [0.46, 0.20, 0.17], high: [0.30, 0.05, 0.09], low: [0.95, 0.30, 0.16], lamp: [0, 0, 0, 1], filter: [0.95, 0.42, 0.34, 0.35], dark: 0.28 },
    purple: { sun: [0.70, 0.30, 0.30], sunColor: [0.46, 0.22, 0.62], dim: [0.30, 0.17, 0.48], high: [0.09, 0.025, 0.24], low: [0.42, 0.16, 0.52], lamp: [0.5, 0.25, 0.3, 60], filter: [0.66, 0.40, 1.0, 0.6], dark: 0.55 },
    blue: { sun: [-0.42, 0.62, 0.50], sunColor: [0.04, 0.10, 0.26], dim: [0.12, 0.21, 0.52], high: [0.012, 0.03, 0.17], low: [0.06, 0.15, 0.46], lamp: [0.5, 0.36, 0.22, 60], filter: [0.30, 0.55, 1.0, 0.8], dark: 0.80 }
  };
  LIGHTS.plain = { ...LIGHTS.day, dark: null }; // Where shade is only less light
  // Indoors the sun comes from over your shoulder, or all you see would be in the shade
  const INSIDE = Object.fromEntries(Object.entries(LIGHTS).map(([k, l]) => [k, { ...l, sun: [-Math.abs(l.sun[0]) - 0.1, Math.max(0.62, l.sun[1]), l.sun[2] * 0.45] }]));
  const FOGS = { far: [320, 0, 10], near: [150, 0, 10], mist: [320, 0.022, 9] };
  const PIECE = 64, WATER = 14.5, REACH = 110, EYE = 17;

  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false, powerPreference: 'high-performance' });
  if (!gl) return null;
  let scene, casting, surface, sky, index, shadowMap, shadowFrame, empty;

  function program(vertex, fragment) {
    const p = gl.createProgram();
    for (const [kind, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) {
      const s = gl.createShader(kind);
      gl.shaderSource(s, source);
      gl.compileShader(s);
      gl.attachShader(p, s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(s));
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(gl.getProgramInfoLog(p));
    const at = {}, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS) || 0;
    for (let i = 0; i < n; ++i) { const name = gl.getActiveUniform(p, i).name; at[name.replace('[0]', '')] = gl.getUniformLocation(p, name); }
    return { p, at };
  }

  const SHADOW = 2048, MOST = 1 << 16; // Rectangles in one mesh
  function setUp() {
    scene = program(VERTEX, FRAGMENT);
    casting = program(VERTEX, NOTHING);
    surface = program(FLAT, SURFACE);
    sky = program(FULL, SKY);
    empty = gl.createVertexArray();
    // Every mesh is a list of rectangles, so they can all share one list of triangles.
    const list = new Uint32Array(MOST * 6);
    for (let i = 0; i < MOST; ++i) list.set([i * 4, i * 4 + 1, i * 4 + 2, i * 4, i * 4 + 2, i * 4 + 3], i * 6);
    index = gl.createBuffer();
    gl.bindVertexArray(null);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, index);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, list, gl.STATIC_DRAW);
    shadowMap = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, shadowMap);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, SHADOW, SHADOW);
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE], [gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE], [gl.TEXTURE_COMPARE_FUNC, gl.LEQUAL]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    shadowFrame = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFrame);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, shadowMap, 0);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.enable(gl.DEPTH_TEST);
    gl.enable(gl.CULL_FACE);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
  }

  // --- meshes: Voxigen leaves one in its memory, and this moves it to the GPU
  function take() {
    const rectangles = Math.min(engine._vox_mesh_rectangles(), MOST), from = engine._vox_mesh();
    if (!rectangles) return { rectangles: 0 };
    const vao = gl.createVertexArray(), buffer = gl.createBuffer();
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.bufferData(gl.ARRAY_BUFFER, engine.HEAPU8.subarray(from, from + rectangles * 32), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribIPointer(0, 4, gl.UNSIGNED_BYTE, 8, 0);
    gl.enableVertexAttribArray(1);
    gl.vertexAttribIPointer(1, 1, gl.UNSIGNED_BYTE, 8, 4);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, index);
    gl.bindVertexArray(null);
    return { rectangles, vao, buffer };
  }
  function drop(mesh) { if (mesh?.vao) { gl.deleteVertexArray(mesh.vao); gl.deleteBuffer(mesh.buffer); } }

  // Shapes used many times are meshed once for each level of detail.
  const shapes = new Map();
  function shape(name, make) {
    let mesh = shapes.get(name);
    if (!mesh) { make(); shapes.set(name, mesh = take()); }
    return mesh;
  }

  // --- the land around the walker
  const pieces = new Map();
  let recipe = [30, 90, 170, 0], changed = true;
  const middleOf = p => (p + 0.5) * PIECE;
  function tend(budget) { // Grows and meshes the nearest missing pieces, for as long as allowed
    const began = performance.now(), see = FOGS[world.fog][0] + 46;
    const cx = Math.floor(walker.x / PIECE), cz = Math.floor(walker.z / PIECE), r = Math.ceil(see / PIECE);
    const wanted = [];
    for (let pz = cz - r; pz <= cz + r; ++pz)
      for (let px = cx - r; px <= cx + r; ++px) {
        const far = Math.hypot(middleOf(px) - walker.x, middleOf(pz) - walker.z);
        if (far > see) continue;
        const have = pieces.get(px + ',' + pz), step = detailFor(Math.max(1, far - 40), 4, have?.step ?? 1);
        if (!have || have.step !== step) wanted.push({ px, pz, step, far: far + (have ? 100 : 0) });
      }
    for (const [key, p] of pieces)
      if (Math.hypot(middleOf(p.px) - walker.x, middleOf(p.pz) - walker.z) > see + 40) {
        drop(p.mesh); pieces.delete(key); engine._vox_land_forget(p.px, p.pz);
      }
    wanted.sort((a, b) => a.far - b.far);
    for (const w of wanted) {
      const key = w.px + ',' + w.pz, have = pieces.get(key);
      engine._vox_land_mesh(w.px, w.pz, w.step);
      if (have) drop(have.mesh);
      const mesh = take();
      let things = have?.things;
      if (!things) {
        const n = engine._vox_land_things(w.px, w.pz), at = engine._vox_things() >> 2;
        things = Array.from({ length: n }, (_, i) => { const [x, y, z, kind] = engine.HEAPF32.subarray(at + i * 4, at + i * 4 + 4); return { x, y, z, kind }; });
      }
      pieces.set(key, { ...w, mesh, things });
      if (w.far < REACH * 2) changed = true;
      if (performance.now() - began > budget) return;
    }
  }

  // --- the creatures
  // A hop is seven drawings, held for uneven times: long where a creature gathers itself or
  // hangs in the air, short where it is quick. That comes to three or four a second, but
  // each starts on whichever frame it needs to, and every creature keeps its own time.
  const [REST, CROUCH, LEAP, FLOAT, FALL, SQUASH, SETTLE] = [0, 1, 2, 3, 4, 5, 6];
  const AIR_TIME = 0.62, RISE = 11, READY = 0.2, LAND = 0.13, SPRING = 0.12;
  const TALL = [1, 0.72, 1.16, 1, 1.08, 0.68, 1.07];
  const creatures = [];
  const wild = () => Math.random();
  function settle(c, near) {
    for (let i = 0; i < 12; ++i) {
      const a = wild() * 7, d = near ? 45 + wild() * 120 : 110 + wild() * 120;
      const x = walker.x + Math.cos(a) * d, z = walker.z + Math.sin(a) * d;
      const y = engine._vox_land_height(x, z);
      if (y > WATER && !blocked(x, z, 6)) { Object.assign(c, { x, z, y, toX: x, toZ: z, toY: y, kind: +(wild() < 0.4), way: wild() * 6.28, from: 0, start: -1 }); return; }
    }
    Object.assign(c, { x: walker.x + 9999, z: walker.z, y: 0, toX: walker.x + 9999, toZ: walker.z, toY: 0, kind: 0, way: 0, from: 0, start: -1 });
  }
  // What people have made stands in a ring round the first cake, each a tree like any other.
  let own = [];
  function setOwn(list) {
    for (const [name, mesh] of shapes) if (name.startsWith('own')) { drop(mesh); shapes.delete(name); }
    own = [];
    const reach = [0.5, 0.5]; // How far round the ring is taken, on either side of the way in
    for (const made of list) {
      const half = (1 << made.levels) / 2, r = half > 32 ? 82 + half : 112, wide = Math.asin(Math.min(0.9, (half + 7) / r));
      const side = reach[0] <= reach[1] ? 0 : 1;
      if (reach[side] + wide * 2 > 3.1) continue;
      const a = Math.PI / 4 + (side ? 1 : -1) * (reach[side] + wide);
      reach[side] += wide * 2;
      const x = Math.round(Math.cos(a) * r), z = Math.round(Math.sin(a) * r);
      own.push({ ...made, x, z, y: engine._vox_land_height(x, z), half, way: a - Math.PI / 2 });
    }
    changed = true;
  }
  function meshOwn(made, step) {
    const at = engine._vox_incoming(made.words.length) >> 2;
    engine.HEAPU32.set(made.words, at);
    engine._vox_incoming_mesh(made.levels, step);
  }
  function blocked(x, z, wide) {
    if (own.some(t => Math.hypot(t.x - x, t.z - z) < wide + t.half * 0.7)) return true;
    const px = Math.floor(x / PIECE), pz = Math.floor(z / PIECE);
    for (let j = -1; j <= 1; ++j) for (let i = -1; i <= 1; ++i)
      for (const t of pieces.get((px + i) + ',' + (pz + j))?.things ?? [])
        if (Math.hypot(t.x - x, t.z - z) < wide + (t.kind ? 3 : 64)) return true;
    return false;
  }
  function plan(c, now) { // Lands where the last hop ended, waits a while, and picks the next spot
    c.x = c.toX; c.y = c.toY; c.z = c.toZ; c.from = c.way;
    c.start = now;
    c.wait = 0.12 + wild() * wild() * 1.6;
    c.air = 0;
    for (let i = 0; i < 6; ++i) {
      const way = c.way + (wild() - 0.5) * (i ? 2.5 * i : 0.7), far = 15 + wild() * 12;
      const x = c.x + Math.cos(way) * far, z = c.z + Math.sin(way) * far, y = engine._vox_land_height(Math.floor(x), Math.floor(z));
      if (y > WATER && Math.abs(y - c.y) < 15 && Math.hypot(x - walker.x, z - walker.z) > 20 && !blocked(x, z, 6) && !legs.some(l => Math.hypot(l.x - x, l.z - z) < 18)) {
        Object.assign(c, { way, toX: x, toY: y, toZ: z, air: AIR_TIME });
        break;
      }
    }
    c.length = c.air ? c.wait + READY + AIR_TIME + LAND + SPRING : c.wait + 0.6;
  }
  // Which drawing shows at a moment of the hop, when it began, and the moment it is a picture of
  function drawingAt(c, t) {
    const jump = c.wait + READY, land = jump + AIR_TIME;
    if (!c.air || t < c.wait) return [REST, 0, 0];
    if (t < jump) return [CROUCH, c.wait, c.wait];
    if (t < jump + AIR_TIME * 0.24) return [LEAP, jump, jump + AIR_TIME * 0.17];
    if (t < jump + AIR_TIME * 0.74) return [FLOAT, jump + AIR_TIME * 0.24, jump + AIR_TIME * 0.5];
    if (t < land) return [FALL, jump + AIR_TIME * 0.74, jump + AIR_TIME * 0.86];
    return t < land + LAND ? [SQUASH, land, land] : [SETTLE, land + LAND, land + LAND];
  }
  // Steady along the ground, and pulled down by the same gravity all the way: a parabola
  function placeAt(c, t) {
    const a = c.air ? Math.min(1, Math.max(0, (t - c.wait - READY) / AIR_TIME)) : 0;
    return [c.x + (c.toX - c.x) * a, c.y + (c.toY - c.y) * a + 4 * RISE * a * (1 - a), c.z + (c.toZ - c.z) * a];
  }
  function tallAt(c, t) { // The same poses, moving through each other instead of held
    if (!c.air) return 1;
    const blend = (k, a, b) => { k = Math.min(1, Math.max(0, k)); return a + (b - a) * k * k * (3 - 2 * k); };
    const u = t - c.wait, a = (u - READY) / AIR_TIME, v = u - READY - AIR_TIME;
    if (u < 0) return 1;
    if (a < 0) return blend(u / READY, 1, 0.72);
    if (a < 0.12) return blend(a / 0.12, 0.72, 1.16);
    if (a < 0.5) return blend((a - 0.12) / 0.38, 1.16, 1);
    if (v < 0) return blend((a - 0.5) * 2, 1, 1.08);
    return v < LAND ? blend(v / LAND * 2, 1.08, 0.68) : blend((v - LAND) / SPRING, 0.68, 1);
  }
  let stirred = false; // Whether something that casts a shadow has moved
  function live(now, out, blurs) {
    const see = FOGS[world.fog][0];
    for (const c of creatures) {
      if (Math.hypot(c.x - walker.x, c.z - walker.z) > Math.max(see * 0.95, 200)) settle(c);
      if (c.start < 0) { plan(c, now); c.start -= wild() * c.wait; }
      while (now - c.start > c.length) plan(c, now - c.start > 3 ? now : c.start + c.length);
      let t = now - c.start;
      const far = Math.hypot(c.x - eye[0], c.z - eye[2]);
      if (far > see) continue;
      // Things further away move in coarser steps of time: 60 a second, then 15, then 6
      const rate = far < 90 ? 0 : far < 150 ? 15 : 6;
      if (rate) t = Math.min(t, Math.max(0, Math.floor(now * rate) / rate - c.start));
      const [drawing, began, moment] = drawingAt(c, t);
      const held = world.motion === 'held', smooth = world.motion === 'smooth';
      const shown = held ? moment : t;
      const [x, y, z] = placeAt(c, shown);
      const turning = Math.min(1, Math.max(0, held ? +(drawing > REST) : (t - c.wait) / READY));
      const way = c.from + (c.way - c.from) * turning;
      const step = detailFor(far, 8), dot = world.detail === 'blocky' && far > see * 0.72;
      const pose = smooth ? (drawing === FLOAT || drawing === LEAP || drawing === FALL ? FLOAT : REST) : drawing;
      const high = smooth ? tallAt(c, t) : 1;
      const size = dot ? 4 : step, half = dot ? 1 : 16 / step;
      const thing = { mesh: dot ? shape('dot', () => engine._vox_hop_mesh(0, 0, 32)) : shape(`hop${c.kind},${pose},${step}`, () => engine._vox_hop_mesh(c.kind, pose, step)),
        x, y, z, size, pivot: [half, 0, half], way, tall: high, dot: +dot, r: 22 };
      out.push(thing);
      if (far < REACH * 1.5 && (c.seen !== drawing || (!held && c.air && t > c.wait))) stirred = true;
      c.seen = drawing;

      // The blur. A camera's shutter is only open for part of each frame, so the trail covers
      // part of the way back and never reaches the last drawing. It is many faint copies along
      // the real path: they overlap most near the creature, so it thins out by itself.
      if (far > 130 || dot) continue;
      let span = 0.075, strength = 0.8;
      if (held) {
        const before = drawing > REST && began > 0 ? drawingAt(c, began - 1e-4)[2] : moment;
        span = (moment - before) * 0.55;
        strength *= Math.exp(-(t - began) / 0.09); // While a drawing is held, its blur clears
      }
      const back = placeAt(c, shown - span), long = Math.hypot(back[0] - x, back[1] - y, back[2] - z);
      if (long < 0.4 || strength < 0.05) continue;
      const copies = Math.min(14, Math.ceil(long * 1.6)), alpha = 1 - Math.pow(1 - strength, 1 / copies);
      for (let i = copies; i > 0; --i) {
        const [gx, gy, gz] = placeAt(c, shown - span * i / copies);
        blurs.push({ ...thing, x: gx, y: gy, z: gz, solid: alpha, far });
      }
    }
  }
  // --- the ones with weight. Voxigen moves their parts by physics, and their legs share one tiny
  // network. What they want to do is decided here, about once a second: a place to go, or a rest.
  const LEGS = 3, legs = []; // The first is the one that takes orders
  let owed = 0;
  function level(x, z, r) { // How uneven the ground is
    let low = 99, high = 0;
    for (const [i, j] of [[0, 0], [r, 0], [-r, 0], [0, r], [0, -r]]) { const y = engine._vox_land_height(Math.floor(x + i), Math.floor(z + j)); low = Math.min(low, y); high = Math.max(high, y); }
    return low <= WATER ? 99 : high - low;
  }
  const good = (x, z) => level(x, z, 7) <= 3 && !blocked(x, z, 12);
  function spot(ahead, wide, near, deep) { // A place to stand, in front of the walker
    for (let i = 0; i < 40; ++i) {
      const a = walker.turn + ahead + (wild() - 0.5) * (wide + i * 0.1), d = near + wild() * deep, x = walker.x + Math.cos(a) * d, z = walker.z + Math.sin(a) * d;
      if (good(x, z)) return [x, z];
    }
    return null;
  }
  function standUp(l, at) {
    if (at) { l.x = at[0]; l.z = at[1]; }
    engine._vox_walker_place(l.i, l.x, l.z, l.way);
    if (!at) engine._vox_walker_push(l.i, 0, 14, 0, 0); // Up again, with a little spring
    Object.assign(l, { down: 0, goal: null, think: 0 });
  }
  function bring() {
    engine._vox_walkers(LEGS);
    legs.length = 0;
    for (let i = 0; i < LEGS; ++i) {
      const l = { i, load: 0, does: 'roam', way: walker.turn + Math.PI * (i ? wild() * 2 : 0.8), forward: 0, turn: 0, falls: 0 };
      legs.push(l);
      standUp(l, spot(i ? (i === 1 ? -0.45 : 0.45) : 0, 0.1, i ? 48 : 30, i ? 14 : 2) ?? [walker.x + 30, walker.z + 30 + i * 20]);
    }
    owed = 0;
  }
  function decide(l, now) {
    if (now < l.think) return;
    l.think = now + 0.7 + wild() * 0.8;
    const there = l.goal && Math.hypot(l.goal[0] - l.x, l.goal[1] - l.z) < 9;
    const ahead = [l.x + Math.cos(l.way) * 12, l.z + Math.sin(l.way) * 12];
    const barred = l.forward > 0.1 && !good(...ahead);
    if (l.does === 'stand') { l.goal = null; return; }
    if (there && l.does === 'roam' && wild() < 0.6) { l.goal = null; l.think = now + 1.5 + wild() * 2.5; return; }
    if (!l.goal || there || barred) l.goal = spot([0, -0.55, 0.55][l.i], 0.7, 28, 40);
    else if (l.does === 'roam' && wild() < 0.12) engine._vox_walker_jump(l.i);
  }
  function steer(l) { // Towards the goal, slower while it is not in front
    if (!l.goal) { l.forward = l.turn = 0; }
    else {
      let off = Math.atan2(l.goal[1] - l.z, l.goal[0] - l.x) - l.way;
      off -= Math.round(off / (2 * Math.PI)) * 2 * Math.PI;
      l.turn = Math.max(-1, Math.min(1, off * 1.4));
      l.forward = Math.max(0.15, Math.cos(off)) * (0.75 + 0.1 * l.i);
    }
    engine._vox_walker_order(l.i, l.forward, l.turn);
  }
  function balance(now, dt, out) {
    owed = Math.min(owed + dt * 60, 4);
    const steps = Math.floor(owed);
    owed -= steps;
    for (const l of legs) {
      const far = Math.hypot(l.x - eye[0], l.z - eye[2]);
      if (far > 210) { const at = spot(0, 3, 60, 50); if (at) standUp(l, at); }
      if (steps && !l.down) { decide(l, now); steer(l); }
      // They lean away from each other, and from the walker, before they touch
      if (steps) for (const o of [...legs, walker]) {
        const dx = l.x - o.x, dz = l.z - o.z, d = Math.hypot(dx, dz);
        if (o !== l && d > 0.1 && d < 17) { const k = (17 - d) * 0.09 * steps / d; engine._vox_walker_push(l.i, dx * k, 0, dz * k, 0); if (o === l.met) continue; l.met = o; l.goal = null; l.think = 0; }
      }
      const at = engine._vox_walker_step(l.i, steps) >> 2, now_ = engine.HEAPF32.subarray(at, at + 95);
      l.x = now_[0]; l.y = now_[1]; l.z = now_[2]; l.way = now_[92]; l.mass = now_[90]; l.effort = now_[93];
      if (now_[91] && !l.down) { l.down = now; ++l.falls; engine._vox_walker_order(l.i, 0, 0); }
      if (l.down && now - l.down > 1.6) standUp(l, blocked(l.x, l.z, 8) || level(l.x, l.z, 4) > 6 ? spot(0, 1, 30, 30) : null);
      // Drawn from life, or, where movement is held, eight times a second like the others
      if (world.motion !== 'held' || !l.shown || now - l.when > 0.125) { l.shown = now_.slice(0, 90); l.when = now; if (far < REACH * 1.5) stirred = true; }
      if (far > FOGS[world.fog][0]) continue;
      const step = detailFor(far, 2), v = l.shown;
      for (let p = 0; p < 9; ++p) {
        const k = p * 10, kind = p ? 2 - (p & 1) : 0;
        out.push({ mesh: shape(`legs${kind},${kind ? 0 : l.load},${step}`, () => engine._vox_walker_mesh(kind, kind ? 0 : l.load, step)),
          x: v[k], y: v[k + 1], z: v[k + 2], turn: v.subarray(k + 3, k + 7), size: step, pivot: [v[k + 7] / step, v[k + 8] / step, v[k + 9] / step], r: 14 });
      }
    }
  }
  function shove(l, x, z, fast = 17) {
    if (l.person) return engine._vox_person_push(l.i, x * fast, 0, z * fast, 2);
    engine._vox_walker_push(l.i, x * fast, 0, z * fast, 2); l.think = 0;
  }
  function poke(px, py) { // Pushes whichever is under a finger, away from the walker
    const w = canvas.clientWidth, h = canvas.clientHeight, sx = (px / w * 2 - 1) * tall / world.zoom * w / h, sy = (1 - py / h * 2) * tall / world.zoom;
    const c = Math.cos(walker.tilt), s = Math.sin(walker.tilt), a = Math.cos(walker.turn), b = Math.sin(walker.turn);
    const way = unit([a * c - b * sx - a * s * sy, s + c * sy, b * c + a * sx - b * s * sy]);
    let best = null, most = indoors ? 130 : 90;
    if (indoors) for (const p of patties) { // Or flips a patty
      const d = [p.x - eye[0], p.y - eye[1], p.z - eye[2]], along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2];
      if (!p.flip && Math.hypot(...d.map((v, i) => v - way[i] * along)) < 4) { p.flip = performance.now() / 1000; return true; }
    }
    for (const l of indoors ? people : legs) {
      const d = [l.x - eye[0], l.y - eye[1], l.z - eye[2]], along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2];
      if (along > 0 && along < most && Math.hypot(...d.map((v, i) => v - way[i] * along)) < 10) { best = l; most = along; }
    }
    if (best) { const n = Math.hypot(best.x - eye[0], best.z - eye[2]); shove(best, (best.x - eye[0]) / n, (best.z - eye[2]) / n); }
    return !!best;
  }

  // --- places grown from a recipe: the burger shop, the town, and whatever anyone writes. They
  // are lifted clear of the water. They build themselves while you watch, and then the people
  // come, who are moved by physics like the ones with four legs.
  let indoors = false, place = null;
  const LIFT = 20, TALL_AS = 26;
  const people = [], patties = [];
  const KINDS = [0, 1, 2, 3, 1, 2, 3, 7, 7, 9]; // Left and right limbs are the same shape
  function dropPlace() { for (const [name, mesh] of shapes) if (name.startsWith('place')) { drop(mesh); shapes.delete(name); } }
  function open(text, seed = Math.floor(wild() * 1e6)) { // Grown again every time
    const read = () => { const bytes = new TextEncoder().encode(text); engine.HEAPU8.set(bytes, engine._vox_text(bytes.length)); return engine._vox_place(seed); };
    if (read() < 0) throw new Error('This recipe can\'t be read.');
    dropPlace();
    // Once all at once, to know the ground, and then again from nothing
    engine._vox_place_grow(1e6);
    engine._vox_place_ground(LIFT);
    const at = engine._vox_place_about() >> 2, all = engine.HEAPU32.slice(at, at + 67), [n, x, y, z, degrees, walks, grill, gx, gy, gz, count] = Int32Array.from(all);
    engine._vox_people();
    people.length = patties.length = 0;
    const turn = degrees * Math.PI / 180;
    Object.assign(walker, { x, z, y: walks ? engine._vox_ground(x, z) + TALL_AS : LIFT + y, turn, tilt: walks ? -0.05 : -0.2 });
    eye = [walker.x, walker.y, walker.z];
    for (let i = 0; i < count; ++i) {
      const [look, px, pz, x0, x1, z0, z1] = Int32Array.from(all.subarray(11 + i * 7, 18 + i * 7)), way = Math.atan2(z - pz, x - px);
      people.push({ i, look, person: true, room: [x0, x1, z0, z1], does: 'roam', x: px, z: pz, way, falls: 0, down: 0, goal: null, think: 2 + i, face: null, left: 0.5, right: 0.5 });
      engine._vox_person_place(i, px, pz, way);
    }
    if (grill) for (let i = 0; i < 4; ++i) patties.push({ x: gx + (i & 2 ? 2.7 : -4.3), y: LIFT + gy + 1, z: gz + (i & 1 ? 3 : -5.5), down: 0, up: 0, flip: 0, turned: 0 });
    // The ground it stands on goes on around it, as far as you can see
    const under = Math.round(walker.y - TALL_AS) - 1 - LIFT;
    if (walks) for (const step of [1, Math.min(4, n / 4)]) { engine._vox_place_around(under, step); shapes.set('place around' + step, take()); }
    const steps = read();
    // Over your shoulder, or all you see indoors would be in the shade,
    // or would look into the sun
    const light = k => { const l = INSIDE[k], c = Math.cos(turn), s = Math.sin(turn), [a, b, d] = l.sun; return { ...l, sun: [a * c - d * s, b, a * s + d * c] }; };
    place = { text, name: '', n, walks: !!walks, turn, steps, done: 0, next: 0, under, grill: !!grill, lights: Object.fromEntries(Object.keys(INSIDE).map(k => [k, light(k)])) };
    indoors = true;
    owed = 0;
    changed = true;
  }
  function build(now) { // A few more steps of the recipe, about ten times a second
    if (place.done >= place.steps || now < place.next) return;
    place.done = Math.min(place.steps, place.done + Math.max(1, Math.ceil(place.steps / 18)));
    place.next = now + 0.085;
    const old = shapes.get('place');
    engine._vox_place_grow(place.done);
    shapes.set('place', take());
    drop(old);
    changed = true;
  }
  const burning = () => patties.some(p => p.down > 26);
  function wish(p, now) { // About once a second or two: where to go, and what to look at
    if (now < p.think) return;
    p.think = now + 1 + wild() * 1.5;
    const [x0, x1, z0, z1] = p.room, me = place.grill && p.i === 0;
    const near = p.goal && Math.hypot(p.goal[0] - p.x, p.goal[1] - p.z) < 6;
    if (p.does === 'stand') p.goal = null;
    else if (me && p.does === 'roam' && burning() && Math.abs(p.z - 64) > 8) p.goal = [40, 64]; // He smells it
    else if (near || !p.goal) {
      if (near && p.does === 'roam' && wild() < 0.75) { p.goal = null; p.think = now + 4 + wild() * 7; }
      else p.goal = [x0 + wild() * (x1 - x0), z0 + wild() * (z1 - z0)];
      if (place.grill && p.i && wild() < 0.4 && p.goal) p.goal = [68, 25 + wild() * 60]; // To the counter
    }
    p.face = !p.goal && (me || Math.hypot(p.x - walker.x, p.z - walker.z) < 70) ? [me && !burning() && wild() < 0.4 ? 90 : walker.x, walker.z] : null;
  }
  function serve(now, dt, out) {
    owed = Math.min(owed + dt * 60, 4);
    const steps = Math.floor(owed);
    owed -= steps;
    build(now);
    const n = place.n, piece = (mesh, i, j, y, r) => out.push({ mesh, x: i * n, y, z: j * n, size: 1, pivot: [0, 0, 0], way: 0, cx: (i + 0.5) * n, cy: LIFT + (r > n ? n / 2 : 0), cz: (j + 0.5) * n, r });
    if (shapes.has('place')) piece(shapes.get('place'), 0, 0, LIFT, n * 1.01);
    if (place.walks) for (let i = -2; i <= 2; ++i) for (let j = -2; j <= 2; ++j)
      if (i || j) piece(shapes.get('place around' + (Math.abs(i) < 2 && Math.abs(j) < 2 ? 1 : Math.min(4, n / 4))), i, j, LIFT + place.under - (Math.abs(i) < 2 && Math.abs(j) < 2 ? 0 : Math.min(4, n / 4) - 1), n * 0.72);
    if (place.done < place.steps) return;
    for (const p of people) {
      if (steps && !p.down) {
        wish(p, now);
        const turnTo = (x, z) => { const off = Math.atan2(z - p.z, x - p.x) - p.way; return off - Math.round(off / (2 * Math.PI)) * 2 * Math.PI; };
        const to = p.goal ?? p.face;
        let forward = 0, turn = 0, look = 0;
        if (to) {
          const off = turnTo(...to);
          turn = Math.abs(off) < (p.goal ? 0.05 : 0.5) ? 0 : Math.max(-0.25, Math.min(0.25, off * 1.3));
          if (p.goal) forward = Math.abs(off) > 1 ? 0 : (0.5 - 2 * turn * turn) * Math.cos(off) * Math.min(1, Math.hypot(p.goal[0] - p.x, p.goal[1] - p.z) / 8);
          look = Math.max(-1, Math.min(1, off));
        }
        // Turning is where they lose their balance most. Eased into, and slowly, they fall a third as often.
        const ease = (a, b) => a + Math.max(-0.01 * steps, Math.min(0.01 * steps, b - a));
        p.forward = ease(p.forward ?? 0, forward); p.turning = ease(p.turning ?? 0, turn);
        engine._vox_person_order(p.i, p.forward, p.turning, look);
        // Room between people, and between them and the furniture
        let dx = 0, dz = 0;
        for (const o of place.walks ? [...people, walker] : people) { const x = p.x - o.x, z = p.z - o.z, d = Math.hypot(x, z); if (o !== p && d > 0.1 && d < 13) { dx += x / d * (13 - d); dz += z / d * (13 - d); } }
        const [x0, x1, z0, z1] = p.room;
        dx += Math.max(0, x0 - 1 - p.x) - Math.max(0, p.x - x1 - 1); dz += Math.max(0, z0 - 2 - p.z) - Math.max(0, p.z - z1 - 2);
        if (dx || dz) engine._vox_person_push(p.i, Math.max(-3, Math.min(3, dx)) * 0.2 * steps, 0, Math.max(-3, Math.min(3, dz)) * 0.2 * steps, 0);
      }
      const at = engine._vox_person_step(p.i, steps) >> 2, v_ = engine.HEAPF32.subarray(at, at + 105);
      Object.assign(p, { x: v_[0], y: v_[1], z: v_[2], way: v_[101], left: p.left + (v_[102] - p.left) * 0.1, right: p.right + (v_[103] - p.right) * 0.1 });
      if (v_[100] && !p.down) { p.down = now; ++p.falls; engine._vox_person_order(p.i, 0, 0, 0); }
      if (p.down && now - p.down > 2) {
        const [x0, x1, z0, z1] = p.room;
        engine._vox_person_place(p.i, Math.max(x0, Math.min(x1, p.x)), Math.max(z0, Math.min(z1, p.z)), p.way);
        Object.assign(p, { down: 0, goal: null, think: now + 1, forward: 0, turning: 0 });
      }
      if (world.motion !== 'held' || !p.shown || now - p.when > 0.125) { p.shown = v_.slice(0, 100); p.when = now; stirred = true; }
      const v = p.shown;
      for (let k = 0; k < 10; ++k) {
        const o = k * 10, kind = KINDS[k];
        out.push({ mesh: shape(`person${p.look},${kind}`, () => engine._vox_person_mesh(kind, p.look)), x: v[o], y: v[o + 1], z: v[o + 2], turn: v.subarray(o + 3, o + 7), size: 1, pivot: [v[o + 7], v[o + 8], v[o + 9]], r: 12 });
      }
    }
    // The patties cook on the side that is down, for as long as they are down
    const done = t => t < 7 ? 0 : t < 15 ? 1 : t < 26 ? 2 : 3;
    for (const p of patties) {
      let high = 0, spin = 0;
      if (p.flip) {
        const t = (now - p.flip) / 0.55;
        if (t >= 1) { p.flip = 0; [p.down, p.up] = [p.up, p.down]; } else { high = 34 * t * (1 - t); spin = t * Math.PI; stirred = true; }
      } else p.down += dt;
      out.push({ mesh: shape(`patty${done(p.down)},${done(p.up)}`, () => engine._vox_patty_mesh(done(p.down), done(p.up))), x: p.x, y: p.y + high, z: p.z, turn: [0, 0, Math.sin(spin / 2), Math.cos(spin / 2)], size: 1, pivot: [3.5, 1, 3.5], r: 6 });
    }
  }

  // How big a thing's blocks may be: 1, 2, 4 or 8 voxels. Natural keeps them about as small as
  // the eye can pick out on a phone. Blocky lets them be seen, like an old game.
  function detailFor(far, most, now) {
    const across = canvas.clientHeight / 2 / tall / Math.max(far, 1); // One voxel, in screen units
    let step = 1;
    while (step < most && step * 2 * across < (world.detail === 'blocky' ? 6 : 2.4 * coarse) * (now > step ? 1.1 : 1)) step *= 2;
    return step;
  }

  // --- the walker
  const walker = { x: 106, z: 106, y: 50, turn: Math.PI * 1.25, tilt: -0.06 };
  let eye = [0, 0, 0];
  const held = new Set(), push = { x: 0, y: 0 }; // Arrow keys, and a thumb
  function going(speed, dt) { // Where the keys and the thumb want to go
    if (held.has('left')) walker.turn -= 1.7 * dt;
    if (held.has('right')) walker.turn += 1.7 * dt;
    const on = (held.has('up') ? 1 : 0) - (held.has('down') ? 1 : 0);
    const ahead = Math.min(1, Math.max(-1, on - push.y)) * speed, aside = push.x * speed;
    return [Math.cos(walker.turn) * ahead - Math.sin(walker.turn) * aside, Math.sin(walker.turn) * ahead + Math.cos(walker.turn) * aside];
  }
  // On the ground of a place: as wide as shoulders, up steps of three voxels, and not off the edge
  function stroll(dt) {
    const [dx, dz] = going(38 * dt, dt), at = engine._vox_ground(walker.x, walker.z);
    const free = (x, z) => x > 3 && z > 3 && x < place.n - 3 && z < place.n - 3 && [[-3, -3], [3, -3], [-3, 3], [3, 3]].every(([i, j]) => { const y = engine._vox_ground(x + i, z + j); return y > LIFT && y - at < 3.5; });
    const stuck = !free(walker.x, walker.z), inside = v => Math.max(3, Math.min(place.n - 3, v));
    if (dx && (stuck || free(walker.x + dx, walker.z))) walker.x = inside(walker.x + dx);
    if (dz && (stuck || free(walker.x, walker.z + dz))) walker.z = inside(walker.z + dz);
    walker.y += (engine._vox_ground(walker.x, walker.z) + TALL_AS - walker.y) * (1 - Math.exp(-dt * 9));
    eye = [walker.x, walker.y, walker.z];
  }
  function walk(dt) {
    if (indoors && place.walks) return stroll(dt);
    if (indoors) { // Only the head turns
      if (held.has('left')) walker.turn -= 1.2 * dt;
      if (held.has('right')) walker.turn += 1.2 * dt;
      if (held.has('up')) walker.tilt += 0.8 * dt;
      if (held.has('down')) walker.tilt -= 0.8 * dt;
      walker.turn = Math.max(place.turn - 1.1, Math.min(place.turn + 1.1, walker.turn));
      walker.tilt = Math.max(-0.9, Math.min(0.5, walker.tilt));
      return;
    }
    const [dx, dz] = going(62 * dt, dt);
    const stuck = blocked(walker.x, walker.z, 4);
    if (dx && (stuck || !blocked(walker.x + dx, walker.z, 4))) walker.x += dx;
    if (dz && (stuck || !blocked(walker.x, walker.z + dz, 4))) walker.z += dz;
    const ground = Math.max(WATER - 4, engine._vox_land_height(Math.floor(walker.x), Math.floor(walker.z)));
    walker.y += (ground + EYE - walker.y) * (1 - Math.exp(-dt * 7));
    eye = [walker.x, walker.y, walker.z];
  }

  // --- matrices, column by column
  const times = (a, b) => { const o = new Float32Array(16); for (let c = 0; c < 4; ++c) for (let r = 0; r < 4; ++r) o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3]; return o; };
  const looking = (from, right, up, back) => new Float32Array([
    right[0], up[0], back[0], 0, right[1], up[1], back[1], 0, right[2], up[2], back[2], 0,
    -right.reduce((s, v, i) => s + v * from[i], 0), -up.reduce((s, v, i) => s + v * from[i], 0), -back.reduce((s, v, i) => s + v * from[i], 0), 1]);
  const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const unit = a => { const l = Math.hypot(...a); return a.map(v => v / l); };
  // The six sides of what a camera sees
  function sides(m) {
    const row = r => [m[r], m[4 + r], m[8 + r], m[12 + r]], w = row(3), out = [];
    for (let r = 0; r < 3; ++r) for (const s of [1, -1]) { const p = row(r).map((v, i) => w[i] + s * v), l = Math.hypot(p[0], p[1], p[2]); out.push(p.map(v => v / l)); }
    return out;
  }
  const sees = (planes, x, y, z, r) => planes.every(p => p[0] * x + p[1] * y + p[2] * z + p[3] > -r);

  // --- drawing
  // The land's pieces, the cakes, the trees and the creatures all go in one list.
  function gather() {
    const list = [];
    if (indoors) return list;
    for (const p of pieces.values()) {
      list.push({ mesh: p.mesh, x: p.px * PIECE, y: 0, z: p.pz * PIECE, size: 1, pivot: [0, 0, 0], way: 0, cx: middleOf(p.px), cy: 32, cz: middleOf(p.pz), r: 56 });
      for (const t of p.things) {
        const far = Math.hypot(t.x - eye[0], t.z - eye[2]);
        const step = detailFor(far * (t.kind ? 1.4 : 1), 4); // Trees have many small faces, so they simplify sooner
        const mesh = t.kind ? shape(`tree${t.kind},${step}`, () => engine._vox_tree_mesh(t.kind, step))
          : shape(`cake${step}`, () => engine._vox_cake_mesh(...recipe, step));
        const half = t.kind ? 16 : 64;
        list.push({ mesh, x: t.x, y: t.y, z: t.z, size: 1, pivot: [half, 0, half], way: 0, cx: t.x, cy: t.y + half * 0.7, cz: t.z, r: half * 1.5 });
      }
    }
    for (const t of own) {
      const far = Math.hypot(t.x - eye[0], t.z - eye[2]);
      if (far > FOGS[world.fog][0] + t.half) continue;
      const step = Math.min(detailFor(Math.max(1, far - t.half), 2), t.half); // Any coarser and small colours are lost
      list.push({ mesh: shape(`own${t.id},${step}`, () => meshOwn(t, step)), x: t.x, y: t.y, z: t.z, size: 1, pivot: [t.half, 0, t.half], way: t.way, cx: t.x, cy: t.y + t.half, cz: t.z, r: t.half * 1.75 });
    }
    return list;
  }
  let triangles = 0;
  function drawAll(at, list, planes) {
    for (const o of list) {
      if (!o.mesh.rectangles || !sees(planes, o.cx ?? o.x, o.cy ?? o.y + 5, o.cz ?? o.z, o.r)) continue;
      gl.uniform4f(at.place, o.x, o.y, o.z, o.size);
      gl.uniform3f(at.pivot, ...o.pivot);
      if (o.turn) gl.uniform4f(at.turn, ...o.turn); else gl.uniform4f(at.turn, 0, -Math.sin(o.way / 2), 0, Math.cos(o.way / 2));
      gl.uniform2f(at.stretch, 1 / Math.sqrt(o.tall ?? 1), o.tall ?? 1);
      if (at.solid) gl.uniform1f(at.solid, o.solid ?? 1);
      if (at.dot_) gl.uniform1f(at.dot_, o.dot ?? 0);
      gl.bindVertexArray(o.mesh.vao);
      gl.drawElements(gl.TRIANGLES, o.mesh.rectangles * 6, gl.UNSIGNED_INT, 0);
      triangles += o.mesh.rectangles * 2;
    }
  }

  const shade = { x: 1e9, z: 1e9, matrix: null, light: '' };
  function drawShadows(list, light) {
    const ahead = REACH * 0.62, sun = unit(light.sun);
    // Snapped to whole voxels, so that shadows don't shimmer as you walk
    shade.x = Math.round((eye[0] + Math.cos(walker.turn) * ahead) / 4) * 4;
    shade.z = Math.round((eye[2] + Math.sin(walker.turn) * ahead) / 4) * 4;
    const right = unit(cross([0, 1, 0], sun)), up = cross(sun, right);
    const m = looking([shade.x + sun[0] * 260, 30 + sun[1] * 260, shade.z + sun[2] * 260], right, up, sun), w = REACH * 1.42;
    shade.matrix = times(new Float32Array([1 / w, 0, 0, 0, 0, 1 / w, 0, 0, 0, 0, -2 / 560, 0, 0, 0, -1, 1]), m);
    gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFrame);
    gl.viewport(0, 0, SHADOW, SHADOW);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.useProgram(casting.p);
    gl.uniformMatrix4fv(casting.at.camera, false, shade.matrix);
    gl.enable(gl.POLYGON_OFFSET_FILL);
    gl.polygonOffset(1.5, 2);
    drawAll(casting.at, list, sides(shade.matrix));
    gl.disable(gl.POLYGON_OFFSET_FILL);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  function air(at, light, fog) {
    gl.uniform3f(at.eye, ...eye);
    gl.uniform3f(at.sun, ...unit(light.sun));
    gl.uniform3f(at.sunColor, ...light.sunColor);
    gl.uniform3f(at.skyHigh, ...light.high);
    gl.uniform3f(at.skyLow, ...light.low);
    gl.uniform3f(at.fog, ...fog);
    gl.uniform1f(at.water, WATER);
  }

  let sharp = 1, coarse = 1, tall = 0.6; // tall is the tangent of half the view, up and down
  function paint(now, list, castNow, blurs) {
    const light = (indoors ? place.lights : LIGHTS)[world.light], fog = FOGS[world.fog];
    const scale = Math.min(devicePixelRatio || 1, 2) * sharp;
    const w = Math.max(1, Math.round(canvas.clientWidth * scale)), h = Math.max(1, Math.round(canvas.clientHeight * scale));
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    if (castNow) drawShadows(list, light);

    const ty = 0.6 / Math.min(1, w / h * 1.15) / world.zoom, tx = ty * w / h, near = 0.8, far = fog[0] * 1.35 + 60;
    const c = Math.cos(walker.tilt), s = Math.sin(walker.tilt), a = Math.cos(walker.turn), b = Math.sin(walker.turn);
    const on = [a * c, s, b * c], right = [-b, 0, a], up = cross(right, on);
    const camera = times(new Float32Array([1 / tx, 0, 0, 0, 0, 1 / ty, 0, 0, 0, 0, -(far + near) / (far - near), -1, 0, 0, -2 * far * near / (far - near), 0]), looking(eye, right, up, on.map(v => -v)));

    tall = ty * world.zoom; // The telescope is for looking closer at what is there
    gl.viewport(0, 0, w, h);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    triangles = 0;
    gl.useProgram(scene.p);
    air(scene.at, light, fog);
    gl.uniformMatrix4fv(scene.at.camera, false, camera);
    gl.uniformMatrix4fv(scene.at.fromSun, false, shade.matrix);
    gl.uniform4f(scene.at.shade, shade.x, shade.z, REACH, 1);
    gl.uniform3fv(scene.at.palette, PALETTE);
    gl.uniform4f(scene.at.lamp, ...light.lamp);
    gl.uniform3f(scene.at.dim, ...light.dim);
    gl.uniform4f(scene.at.tint, ...light.filter);
    gl.uniform2f(scene.at.dark, light.dark ?? 0, light.dark === null ? 0 : 1);
    gl.uniform1i(scene.at.shadows, 0);
    gl.uniform1f(scene.at.grow, 0.0007 / world.zoom);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, shadowMap);
    // Nearest first, so that what they hide costs nothing
    list.sort((p, q) => Math.hypot((p.cx ?? p.x) - eye[0], (p.cz ?? p.z) - eye[2]) - Math.hypot((q.cx ?? q.x) - eye[0], (q.cz ?? q.z) - eye[2]));
    drawAll(scene.at, list, sides(camera));

    gl.bindVertexArray(empty);
    gl.depthFunc(gl.LEQUAL);
    gl.useProgram(sky.p);
    air(sky.at, light, fog);
    gl.uniform4f(sky.at.lens, tx, ty, c, s);
    gl.uniform2f(sky.at.turn, a, b);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.depthFunc(gl.LESS);

    gl.enable(gl.BLEND);
    if (!indoors) {
      gl.disable(gl.CULL_FACE);
      gl.useProgram(surface.p);
      air(surface.at, light, fog);
      gl.uniformMatrix4fv(surface.at.camera, false, camera);
      gl.uniform4f(surface.at.place, eye[0], WATER, eye[2], fog[0] * 1.2);
      gl.uniform1f(surface.at.beat, Math.floor(now * 3) % 97);
      gl.drawArrays(gl.TRIANGLE_FAN, 0, 4);
      gl.enable(gl.CULL_FACE);
    }

    if (blurs.length) { // Furthest creature first, and oldest copy first
      blurs.sort((p, q) => q.far - p.far);
      gl.useProgram(scene.p);
      gl.depthMask(false);
      drawAll(scene.at, blurs, sides(camera));
      gl.depthMask(true);
    }
    gl.disable(gl.BLEND);
    gl.bindVertexArray(null);
  }

  // --- time
  let odd = false, running = 0, last = 0, frames = 0, since = 0, slow = 0;
  function frame(stamp) {
    running = requestAnimationFrame(frame);
    if (world.lost) return;
    const gap = last ? stamp - last : 16;
    last = stamp;
    walk(Math.min(gap, 100) / 1000);
    if (!indoors) tend(pieces.size < 12 ? 60 : 5);
    const now = stamp / 1000, list = gather(), blurs = [];
    if (indoors) serve(now, Math.min(gap, 100) / 1000, list);
    else {
      live(now, list, blurs);
      balance(now, Math.min(gap, 100) / 1000, list);
    }
    // Shadows are only drawn again when something has moved, and at most on every other frame
    const wx = eye[0] + Math.cos(walker.turn) * REACH * 0.62, wz = eye[2] + Math.sin(walker.turn) * REACH * 0.62;
    odd = !odd;
    const cast = changed || shade.light !== world.light || Math.hypot(wx - shade.x, wz - shade.z) > 14 || (stirred && odd);
    if (cast) { changed = stirred = false; shade.light = world.light; }
    paint(now, list, cast, blurs);

    // If the phone can't keep up, draw simpler distant things first, and then fewer pixels.
    ++frames;
    if (stamp - since > 1000) {
      const fps = frames * 1000 / (stamp - since);
      if (since && frames > 1) {
        slow = fps < 40 ? slow + 1 : fps > 56 ? slow - 1 : 0;
        if (slow > 1) { if (coarse < 2.2) coarse *= 1.5; else sharp = Math.max(0.4, sharp * 0.85); slow = 0; }
        if (slow < -6) { sharp = Math.min(1, sharp * 1.1); slow = 0; }
        tell({ fps, triangles, sharp, kilobytes: indoors ? 0 : engine._vox_land_bytes() / 1024, pieces: indoors ? 0 : engine._vox_land_pieces() });
      }
      frames = 0; since = stamp;
    }
  }

  // The screen never shows more than 60 or 120 pictures a second, so to see what a picture really
  // costs, draw many at full sharpness and wait for each to finish.
  function measure() {
    const now = performance.now() / 1000, list = gather(), blurs = [], pixel = new Uint8Array(4), kept = sharp;
    if (indoors) serve(now, 0, list); else { live(now, list, blurs); balance(now, 0, list); }
    sharp = 1;
    const time = (n, cast) => { paint(now, list, cast, blurs); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, pixel); const began = performance.now(); for (let i = 0; i < n; ++i) { paint(now, list, cast, blurs); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, pixel); } return (performance.now() - began) / n; };
    const one = time(1, false), n = Math.max(2, Math.min(40, Math.round(400 / one)));
    const plain = time(n, false), both = time(n, true);
    sharp = kept;
    return { picture: plain, shadows: Math.max(0, both - plain), triangles };
  }

  const world = {
    light: 'day', fog: 'far', motion: 'glide', detail: 'natural', zoom: 1, lost: false, walker, held, push, creatures, measure, legs, people, shove, poke,
    patty() { const p = patties.reduce((a, b) => a.down + a.up > b.down + b.up ? a : b); p.down = p.up = p.flip = 0; }, // The oldest makes way for a fresh one
    load(l, load) { l.load = load; engine._vox_walker_load(l.i, load); },
    leap(l) { engine._vox_walker_jump(l.i); },
    info: () => ({ pieces: engine._vox_land_pieces(), kilobytes: Math.round(engine._vox_land_bytes() / 1024), heap: engine.HEAPU8.length >> 20 }),
    again() { open(place.text); }, // From another seed
    get place() { return indoors ? place : null; },
    start(rules, made, text) {
      if (text) open(text);
      else if (indoors) { indoors = false; dropPlace(); engine._vox_place_ground(-1); if (pieces.size) world.home(); }
      if (text) { /* nothing outside is needed */ }
      else if (rules.join() !== recipe.join() || !pieces.size) {
        recipe = rules;
        engine._vox_land(...recipe);
        for (const p of pieces.values()) drop(p.mesh);
        pieces.clear();
        for (const [name, mesh] of shapes) if (name.startsWith('cake')) { drop(mesh); shapes.delete(name); }
        world.home();
        tend(150);
        setOwn(made);
        creatures.length = 0;
        for (let i = 0; i < 44; ++i) { const c = {}; settle(c, true); creatures.push(c); }
      }
      else setOwn(made);
      if (!text) bring();
      held.clear();
      last = since = frames = 0;
      changed = true;
      if (!running) running = requestAnimationFrame(frame);
    },
    stop() { cancelAnimationFrame(running); running = 0; held.clear(); push.x = push.y = 0; },
    home() { world.zoom = 1; if (indoors) return; Object.assign(walker, { x: 106, z: 106, turn: Math.PI * 1.25, tilt: -0.06 }); walker.y = engine._vox_land_height(106, 106) + EYE; walk(0); }
  };
  canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); world.lost = true; });
  canvas.addEventListener('webglcontextrestored', () => { world.lost = false; pieces.clear(); shapes.clear(); setUp(); if (indoors) open(place.text); changed = true; });
  setUp();
  return world;
}
