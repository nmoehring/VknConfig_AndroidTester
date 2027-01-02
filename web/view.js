// Draws a Voxigen tree with WebGL 2. The fragment shader walks the tree itself, the same way
// the Vulkan one does. WebGL has no storage buffers, so the tree travels in a texture.
// A frame is only drawn when something changed, to spare the battery.
function makeView(canvas, onLost, onStill) {
  const TEX = 1024; // Words per texture row
  const vertex = `#version 300 es
void main() {
  vec2 corner = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
  gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}`;
  const fragment = `#version 300 es
precision highp float;
precision highp int;
precision highp usampler2D;
uniform usampler2D world;
uniform vec2 screen;
uniform vec3 eye, target;
uniform float lens;       // Bigger is more zoomed in
uniform int levels;
uniform float usual;      // How many voxels are as long as one of the usual size
uniform float top;        // Everything above this height is cut away
uniform vec3 palette[48];
uniform float solid[48];  // How much light one voxel's depth of each material stops, 0 to 1
uniform vec4 cube;        // The see-through cube of a tool: its corner and its size, or no size
uniform vec3 tint;
// SHAPE is filled in below: 0 cubes, 1 truncated octahedra, 2 rhombic dodecahedra, 3 spheres, 4 none
uniform int fine;         // 1 for a single ray while something moves, or 0 to split the pixel as needed
out vec4 outColor;

const uint LEAF_BIT = 0x80000000u;
const vec3 sun = vec3(0.455, 0.819, 0.349);
const vec3 paper = vec3(0.914, 0.941, 0.863);

uint word(uint i) { return texelFetch(world, ivec2(int(i & 1023u), int(i >> 10u)), 0).r; }

uint lookup(ivec3 cell, out int cubeSize) {
  uint ref = word(0u);
  cubeSize = 1 << levels;
  for (int i = 0; i < 12; ++i) {
    if (ref == 0u || (ref & LEAF_BIT) != 0u || cubeSize <= 1) break;
    cubeSize >>= 1;
    ivec3 side = (cell / cubeSize) & 1;
    ref = word(ref * 8u + uint(side.x | (side.y << 1) | (side.z << 2)));
  }
  return ref;
}

uint at(ivec3 cell, out int cubeSize) {
  cubeSize = 1;
  int size = 1 << levels;
  if (any(lessThan(cell, ivec3(0))) || any(greaterThanEqual(cell, ivec3(size)))) return 0u;
  return lookup(cell, cubeSize) & ~LEAF_BIT;
}

// The other shapes that fill space are the regions closest to each point of a lattice.
// Truncated octahedra: points whose coordinates are all even or all odd.
// Rhombic dodecahedra: points whose coordinates add up to an even number.
ivec3 nearest(vec3 p) {
  p -= 0.5;
  if (SHAPE == 1) {
    vec3 even = floor(p * 0.5 + 0.5) * 2.0, odd = floor(p * 0.5) * 2.0 + 1.0;
    vec3 a = p - even, b = p - odd;
    return ivec3(dot(a, a) < dot(b, b) ? even : odd);
  }
  vec3 near = floor(p + 0.5), off = p - near, size = abs(off);
  if ((int(near.x + near.y + near.z) & 1) != 0) {
    vec3 go = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(off, vec3(0.0)));
    if (size.x >= size.y && size.x >= size.z) near.x += go.x;
    else if (size.y >= size.z) near.y += go.y;
    else near.z += go.z;
  }
  return ivec3(near);
}

// One face of a cell: the plane halfway to the neighbour at c + n.
void face(vec3 n, vec3 fromCell, vec3 dir, inout float t, inout vec3 best) {
  float along = dot(n, dir);
  if (along < 0.0) { n = -n; along = -along; }
  if (along < 1e-6) return;
  float d = (dot(n, n) * 0.5 - dot(n, fromCell)) / along;
  if (d < t) { t = d; best = n; }
}

// Moves from one cell to the next one the ray enters. t becomes the point of crossing.
void advance(vec3 from, vec3 dir, vec3 inv, bool empty, int cubeSize, inout ivec3 cell, inout float t, out vec3 normal) {
  vec3 low = vec3((cell / cubeSize) * cubeSize), high = low + float(cubeSize);
  normal = vec3(0.0);
  if (SHAPE == 0 || SHAPE > 2) {
    vec3 far = mix(low, high, greaterThan(dir, vec3(0.0)));
    vec3 exits = (far - from) * inv;
    t = min(exits.x, min(exits.y, exits.z));
    ivec3 next = clamp(ivec3(floor(from + dir * t)), ivec3(low), ivec3(high) - 1);
    if (t == exits.x) { next.x = dir.x > 0.0 ? int(far.x) : int(far.x) - 1; normal.x = -sign(dir.x); }
    else if (t == exits.y) { next.y = dir.y > 0.0 ? int(far.y) : int(far.y) - 1; normal.y = -sign(dir.y); }
    else { next.z = dir.z > 0.0 ? int(far.z) : int(far.z) - 1; normal.z = -sign(dir.z); }
    cell = next;
    return;
  }
  if (empty && cubeSize >= 8) { // Skip the middle of a large empty cube, clear of its neighbours' cells
    vec3 here = from + dir * t;
    if (all(greaterThan(here, low + 1.5)) && all(lessThan(here, high - 1.5))) {
      vec3 exits = (mix(low + 1.5, high - 1.5, greaterThan(dir, vec3(0.0))) - from) * inv;
      t = min(exits.x, min(exits.y, exits.z)) + 1e-3;
      cell = nearest(from + dir * t);
      return;
    }
  }
  vec3 rel = from - (vec3(cell) + 0.5), n = vec3(0.0);
  float out_ = 1e9;
  if (SHAPE == 1) { // 6 square faces and 8 hexagons
    face(vec3(2, 0, 0), rel, dir, out_, n); face(vec3(0, 2, 0), rel, dir, out_, n); face(vec3(0, 0, 2), rel, dir, out_, n);
    face(vec3(1, 1, 1), rel, dir, out_, n); face(vec3(1, 1, -1), rel, dir, out_, n);
    face(vec3(1, -1, 1), rel, dir, out_, n); face(vec3(-1, 1, 1), rel, dir, out_, n);
  } else { // 12 rhombuses
    face(vec3(1, 1, 0), rel, dir, out_, n); face(vec3(1, -1, 0), rel, dir, out_, n); face(vec3(1, 0, 1), rel, dir, out_, n);
    face(vec3(1, 0, -1), rel, dir, out_, n); face(vec3(0, 1, 1), rel, dir, out_, n); face(vec3(0, 1, -1), rel, dir, out_, n);
  }
  t = max(t, out_);
  cell += ivec3(n);
  normal = -normalize(n);
}

// Where the ray crosses the part of the world being shown.
bool enterWorld(vec3 from, inout vec3 dir, out vec3 inv, out float t, out float end, out vec3 normal, out ivec3 cell) {
  float size = float(1 << levels);
  dir = mix(dir, vec3(1e-5), lessThan(abs(dir), vec3(1e-5)));
  inv = 1.0 / dir;
  vec3 t0 = -from * inv, t1 = (vec3(size, top, size) - from) * inv;
  vec3 enter = min(t0, t1), leave = max(t0, t1);
  t = max(max(enter.x, enter.y), max(enter.z, 0.0));
  end = min(leave.x, min(leave.y, leave.z));
  normal = vec3(0.0);
  if (t == enter.x) normal.x = -sign(dir.x);
  else if (t == enter.y) normal.y = -sign(dir.y);
  else if (t == enter.z) normal.z = -sign(dir.z);
  vec3 p = from + dir * t - normal * 1e-3;
  cell = SHAPE == 0 || SHAPE > 2 ? clamp(ivec3(floor(from + dir * t - normal * 0.5)), ivec3(0), ivec3(int(size) - 1, int(top) - 1, int(size) - 1)) : nearest(p);
  return t < end;
}

// What fraction of the sunlight gets through from here.
float sunlight(vec3 from) {
  vec3 dir = sun, inv, normal; float t, end, left = 1.0; ivec3 cell;
  if (!enterWorld(from, dir, inv, t, end, normal, cell)) return 1.0;
  for (int i = 0; i < 600 && t < end; ++i) {
    int cubeSize; float was = t;
    uint m = at(cell, cubeSize);
    advance(from, dir, inv, m == 0u, cubeSize, cell, t, normal);
    if (m != 0u) {
      float s = solid[min(m, 47u)];
      left *= s >= 1.0 ? 0.0 : pow(1.0 - s, min(t, end) - was);
      if (left < 0.03) return 0.0;
    }
  }
  return left;
}

float seen;               // How far away the first thing is that a ray meets

vec3 surface(uint m, vec3 hit, vec3 normal, float t, bool shadow) {
  float light = max(dot(normal, sun), 0.0);
  if (light > 0.0 && shadow) light *= 0.25 + 0.75 * sunlight(hit + normal * (SHAPE == 0 ? 0.02 : 1.2) + sun * 0.02);
  seen = min(seen, t);
  vec3 own = palette[min(m, 47u)], inner = hit - normal * 0.01 - cube.xyz; // What the tool reaches into is tinted
  if (cube.w > 0.0 && all(greaterThan(inner, vec3(0.0))) && all(lessThan(inner, vec3(cube.w)))) own = mix(own, tint, 0.45);
  vec3 color = own * (0.66 + 0.10 * abs(normal.x) + 0.42 * light);
  if (SHAPE == 0) { // Faint seams between voxels, once they are big enough on screen to see
    float pixel = t * 2.0 / (lens * min(screen.x, screen.y));
    vec3 seam = abs(fract(hit) - 0.5) * (1.0 - abs(normal));
    float edge = max(seam.x, max(seam.y, seam.z));
    color *= 1.0 - 0.13 * smoothstep(0.5 - 1.5 * pixel, 0.5, edge) * smoothstep(0.34, 0.12, pixel);
  }
  return color;
}

// No shape at all: each voxel is only a value at a point, and the space between is a blend
// of the eight nearest. The surface is wherever the blend is half full.
float amount(vec3 p) {
  if (p.y > top) return 0.0;
  p -= 0.5;
  ivec3 c = ivec3(floor(p)); vec3 f = p - vec3(c);
  float sum = 0.0; int size;
  for (int i = 0; i < 8; ++i) {
    ivec3 o = ivec3(i & 1, i >> 1 & 1, i >> 2);
    if (at(c + o, size) != 0u) {
      vec3 w = mix(1.0 - f, f, vec3(o));
      sum += w.x * w.y * w.z;
    }
  }
  return sum;
}

uint closest(vec3 p) { // The material here, or that of the nearest full neighbour
  int size;
  uint m = at(ivec3(floor(p)), size);
  if (m != 0u) return m;
  p -= 0.5;
  ivec3 c = ivec3(floor(p)); vec3 f = p - vec3(c);
  float best = -1.0;
  for (int i = 0; i < 8; ++i) {
    ivec3 o = ivec3(i & 1, i >> 1 & 1, i >> 2);
    vec3 w = mix(1.0 - f, f, vec3(o));
    uint n = at(c + o, size);
    if (n != 0u && w.x * w.y * w.z > best) { best = w.x * w.y * w.z; m = n; }
  }
  return m;
}

vec3 slope(vec3 p) {
  const vec2 e = vec2(1.0, 0.0);
  vec3 g = vec3(amount(p - e.xyy) - amount(p + e.xyy), amount(p - e.yxy) - amount(p + e.yxy), amount(p - e.yyx) - amount(p + e.yyx));
  return dot(g, g) < 1e-6 ? vec3(0.0, 1.0, 0.0) : normalize(g);
}

vec3 drift(vec3 from, vec3 dir, out float left) {
  vec3 color = vec3(0.0), normal, inv, skin = vec3(0.0); float t, end; ivec3 cell;
  left = 1.0;
  if (!enterWorld(from, dir, inv, t, end, normal, cell)) return color;
  const float pace = 0.4;
  uint before = 0u; bool first = true;
  for (int i = 0; i < 700 && t < end; ++i) {
    vec3 p = from + dir * t;
    int size;
    if (at(ivec3(floor(p)), size) == 0u && size >= 4) { // Skip the middle of large empty cubes
      vec3 low = floor(p / float(size)) * float(size) + 0.6, high = low + float(size) - 1.2;
      if (all(greaterThan(p, low)) && all(lessThan(p, high))) {
        vec3 exits = (mix(low, high, greaterThan(dir, vec3(0.0))) - from) * inv;
        t = min(exits.x, min(exits.y, exits.z)) + 1e-3;
        continue;
      }
    }
    if (amount(p) > 0.5) {
      uint m = closest(p);
      float s = solid[min(m, 47u)], hit = t;
      if (m != before) {
        if (before == 0u) { // Close in on the exact crossing
          float a = max(t - pace, 0.0), b = t;
          for (int j = 0; j < 5; ++j) { hit = 0.5 * (a + b); if (amount(from + dir * hit) > 0.5) b = hit; else a = hit; }
          hit = b;
        }
        vec3 q = from + dir * hit;
        skin = surface(m, q, p.y > top - 0.5 && top < float(1 << levels) ? vec3(0.0, 1.0, 0.0) : slope(q), hit, first || s >= 1.0);
        first = false;
      }
      if (s >= 1.0) { color += left * skin; left = 0.0; return color; }
      float taken = 1.0 - pow(1.0 - s, pace);
      color += left * taken * skin;
      left *= 1.0 - taken;
      if (left < 0.02) { left = 0.0; return color; }
      before = m;
    } else before = 0u;
    t += pace;
  }
  return color;
}

// Follows a ray until its light is used up. Clear materials take a share of it according to
// how much of them it passes through, and the rest carries on. left is what remains.
vec3 march(vec3 from, vec3 dir, out float left) {
  if (SHAPE == 4) return drift(from, dir, left);
  vec3 color = vec3(0.0), normal, inv, skin = vec3(0.0); float t, end; ivec3 cell;
  left = 1.0;
  if (!enterWorld(from, dir, inv, t, end, normal, cell)) return color;
  uint before = 0u; bool first = true;
  for (int i = 0; i < 900 && t < end; ++i) {
    int cubeSize; float was = t; vec3 facing = normal;
    uint m = at(cell, cubeSize);
    vec3 middle = vec3(cell) + 0.5;
    if (SHAPE == 3 && m != 0u) cubeSize = 1;
    advance(from, dir, inv, m == 0u, cubeSize, cell, t, normal);
    float till = min(t, end);
    if (SHAPE == 3 && m != 0u) { // A ball just touching the sides of its cube
      vec3 rel = from - middle;
      float b = dot(rel, dir), c = b * b - dot(rel, rel) + 0.25;
      if (c <= 0.0) { before = 0u; continue; }
      c = sqrt(c);
      if (-b - c > was) { was = -b - c; facing = (rel + dir * was) * 2.0; before = 0u; }
      till = min(till, -b + c);
      if (till <= was) { before = 0u; continue; }
    }
    if (m != 0u) {
      float s = solid[min(m, 47u)];
      if (m != before) { skin = surface(m, from + dir * was, facing, was, first || s >= 1.0); first = false; }
      if (s >= 1.0) { color += left * skin; left = 0.0; return color; }
      float taken = 1.0 - pow(1.0 - s, till - was);
      color += left * taken * skin;
      left *= 1.0 - taken;
      if (left < 0.02) { left = 0.0; return color; }
    }
    before = m;
  }
  return color;
}

float lineAt(float v, float width) { // 1 on whole numbers, fading over one pixel
  return 1.0 - smoothstep(width * 0.5, width * 1.5, abs(v - floor(v + 0.5)));
}

// The cube of a tool, over what is behind it. Its edges are drawn where they are in front of the model.
vec3 withCube(vec3 color, vec3 dir) {
  vec3 way = mix(dir, vec3(1e-5), lessThan(abs(dir), vec3(1e-5))), a = (cube.xyz - eye) / way, b = (cube.xyz + cube.w - eye) / way;
  vec3 low = min(a, b), high = max(a, b);
  float from = max(low.x, max(low.y, low.z)), to = min(high.x, min(high.y, high.z));
  float wide = 2.4 * 2.0 / (lens * min(screen.x, screen.y) * max(dot(normalize(target - eye), dir), 0.1)) * max(1.0, min(screen.x, screen.y) / 500.0);
  if (from >= to || to <= 0.0) return color;
  for (int i = 1; i >= 0; --i) { // The far side first
    float t = i == 1 ? to : from;
    if (t > seen + 0.05) continue;
    vec3 p = abs((eye + dir * t - cube.xyz) / cube.w - 0.5), edge = step(vec3(0.5 - wide * t / cube.w), p);
    if (edge.x + edge.y + edge.z > 1.5) color = mix(color, vec3(0.149, 0.2, 0.122), i == 1 ? 0.45 : 0.9);
    else color = mix(color, tint, 0.14);
  }
  return color;
}

vec3 paperBehind(vec3 dir, vec3 color, float left);

vec3 look(vec2 point) {
  vec2 uv = (point * 2.0 - screen) / min(screen.x, screen.y);
  vec3 forward = normalize(target - eye);
  vec3 right = normalize(cross(forward, vec3(0.0, 1.0, 0.0)));
  vec3 up = cross(right, forward);
  vec3 dir = normalize(forward * lens + right * uv.x + up * uv.y);

  float left;
  seen = 1e9;
  vec3 color = march(eye, dir, left);
  if (left > 0.0) { float met = seen; color = paperBehind(dir, color, left); seen = met; }
  return cube.w > 0.0 ? withCube(color, dir) : color;
}

vec3 paperBehind(vec3 dir, vec3 color, float left) {

  vec3 behind = paper;
  float size = float(1 << levels);
  if (dir.y < 0.0) {
    // Graph paper under everything, with the two axes through the middle
    float ground = -eye.y / dir.y;
    vec3 at = eye + dir * ground;
    vec2 p = (at.xz - size * 0.5) / (16.0 * usual);
    vec2 width = vec2(ground * 2.0 / (lens * min(screen.x, screen.y)) / (16.0 * usual) / sqrt(max(-dir.y, 0.05)));
    float fade = smoothstep(9.0, 4.5, length(p));
    float grid = max(lineAt(p.x, width.x), lineAt(p.y, width.y));
    float axis = max(1.0 - smoothstep(width.x, width.x * 2.0, abs(p.x)), 1.0 - smoothstep(width.y, width.y * 2.0, abs(p.y)));
    behind = mix(behind, vec3(0.62, 0.71, 0.58), grid * fade * 0.7);
    behind = mix(behind, vec3(0.149, 0.2, 0.122), axis * fade);
    if (length(p) < 9.0) behind *= 0.80 + 0.20 * sunlight(at + sun * 0.02);
  }
  color += left * behind;
  return color;
}

// One ray per pixel makes edges jagged, and unevenly so when a voxel is not a whole number
// of pixels wide. Really a pixel sees a thin prism, and different parts of it end in
// different places. So cut the prism into parts, let each go its own way, and add up what
// they bring back. Light is averaged as light, not as screen values.
void main() {
  vec2 corner = floor(gl_FragCoord.xy);
  vec3 sum = vec3(0.0);
  if (fine > 0) {
    outColor = vec4(look(corner + 0.5), 1.0);
    return;
  }
  // Split as needed: four parts first. Only where they disagree is each cut into four again.
  vec3 low = vec3(9.0), high = vec3(0.0);
  for (int i = 0; i < 4; ++i) {
    vec3 c = look(corner + 0.25 + 0.5 * vec2(i & 1, i >> 1));
    low = min(low, c); high = max(high, c); sum += c * c;
  }
  vec3 spread = high - low;
  float parts = 4.0;
  if (max(spread.r, max(spread.g, spread.b)) > 0.03) {
    sum = vec3(0.0); parts = 16.0;
    for (int i = 0; i < 16; ++i) {
      vec3 c = look(corner + 0.125 + 0.25 * vec2(i & 3, i >> 2));
      sum += c * c;
    }
  }
  outColor = vec4(sqrt(sum / parts), 1.0);
}`;

  const gl = canvas.getContext('webgl2', { antialias: false, alpha: false, preserveDrawingBuffer: true });
  if (!gl) return null;
  let program, at, texture, tree = null, programs = new Map(), plain = null, bodies = null, body = false; // body: one that moves is shown, see bodies.js

  // Each shape of voxel is a program of its own, made when it is first wanted. One that could
  // draw them all would take a phone several times longer to get ready.
  function compile(shape) {
    const made = gl.createProgram();
    const shaders = [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment.replace('#version 300 es\n', `#version 300 es\n#define SHAPE ${shape}\n`)]].map(([kind, source]) => {
      const shader = gl.createShader(kind);
      gl.shaderSource(shader, source);
      gl.compileShader(shader);
      gl.attachShader(made, shader);
      return shader;
    });
    gl.linkProgram(made);
    programs.set(shape, { made, shaders, at: null }); // Asking whether it worked would wait for it, so that comes later
  }
  function use(shape) {
    if (!programs.has(shape)) compile(shape);
    const p = programs.get(shape);
    if (!p.at) {
      if (!gl.getProgramParameter(p.made, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(p.shaders.map(s => gl.getShaderInfoLog(s)).join(' ') + gl.getProgramInfoLog(p.made));
      p.at = {};
      for (const name of ['screen', 'eye', 'target', 'lens', 'levels', 'usual', 'top', 'palette', 'fine', 'solid', 'cube', 'tint']) p.at[name] = gl.getUniformLocation(p.made, name);
    }
    program = p.made;
    at = p.at;
    gl.useProgram(program);
  }

  function setUp() {
    programs = new Map();
    compile(0);
    plain = gl.createVertexArray();
    gl.bindVertexArray(plain);
    texture = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, texture);
    for (const p of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, p, gl.NEAREST);
    for (const p of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, p, gl.CLAMP_TO_EDGE);
    bodies?.setUp();
    if (tree) upload();
  }

  function upload() {
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, texture);
    const rows = Math.ceil(tree.words.length / TEX);
    const padded = new Uint32Array(rows * TEX);
    padded.set(tree.words);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.R32UI, TEX, rows, 0, gl.RED_INTEGER, gl.UNSIGNED_INT, padded);
  }

  // What the camera is doing. Angles in radians, distances in world sizes.
  const view = {
    turn: Math.PI / 4, tilt: 0.56, zoom: 1, cut: 1, height: 0.25,
    shape: 0, // What the shader calls shape, for a still picture
    cube: null, // { from, size, color }, in voxels of the usual size
    draw, setTree, setBody, home, ray, project, lost: false, rough: false
  };
  function camera() {
    const size = 1 << tree.levels, far = 2.6 * size, target = [size / 2, view.height * size, size / 2];
    const eye = [target[0] + Math.cos(view.turn) * Math.cos(view.tilt) * far, target[1] + Math.sin(view.tilt) * far, target[2] + Math.sin(view.turn) * Math.cos(view.tilt) * far];
    return { size, target, eye, lens: 4.3 * view.zoom };
  }
  // The ray through a point on the drawing, the same way the shader works it out
  function ray(x, y) {
    const { target, eye, lens } = camera(), wide = canvas.clientWidth, high = canvas.clientHeight; // x and y are from the corner of the drawing
    const least = Math.min(wide, high), u = (x * 2 - wide) / least, v = (high - y * 2) / least;
    const unit = a => { const l = Math.hypot(...a); return a.map(k => k / l); };
    const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    const on = unit(target.map((k, i) => k - eye[i])), right = unit(cross(on, [0, 1, 0])), up = cross(right, on);
    return [...eye, ...unit(on.map((k, i) => k * lens + right[i] * u + up[i] * v))];
  }
  // And back: where a place in the tree is on the drawing, and how far away
  function project([x, y, z]) {
    const { target, eye, lens } = camera(), wide = canvas.clientWidth, high = canvas.clientHeight, least = Math.min(wide, high);
    const unit = a => { const l = Math.hypot(...a); return a.map(k => k / l); }, dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    const on = unit(target.map((k, i) => k - eye[i])), right = unit(cross(on, [0, 1, 0])), up = cross(right, on), d = [x - eye[0], y - eye[1], z - eye[2]], far = dot(d, on);
    return [(dot(d, right) * lens / far * least + wide) / 2, (high - dot(d, up) * lens / far * least) / 2, far];
  }
  function home(to) { Object.assign(view, { turn: Math.PI / 4, tilt: 0.56, zoom: 1, cut: 1 }, to); draw(); }

  function setTree(words, levels, colors, solid, fine = 0) { // fine: how many of its levels are for voxels smaller than usual
    if (body) { body = false; gl.disable(gl.CULL_FACE); gl.disable(gl.DEPTH_TEST); gl.disable(gl.BLEND); }
    tree = { words, levels, fine, colors: new Float32Array(colors.flat()), solid: new Float32Array(solid) };
    if (!view.lost) upload();
    draw();
  }

  /// The body that the engine shows (see vox_body). It doesn't have to be made into a tree for that
  const shades = new Float32Array(48 * 3);
  function setBody(engine, levels, fine, style) {
    if (view.lost) return;
    if (!shades[3]) for (let i = 1; i < 48; ++i) { const c = Math.max(0, engine._vox_color(i)); shades.set([c >> 16, c >> 8 & 255, c & 255].map(v => v / 255), i * 3); }
    bodies ??= makeBodies(gl);
    bodies.set(engine, levels, style);
    tree = { words: new Uint32Array(8), levels, fine, colors: shades, solid: new Float32Array(48).fill(1) };
    body = true;
    clearTimeout(settle);
    draw();
  }

  // While the picture is moving, slower phones get fewer pixels. It sharpens when it stops.
  let waiting = false, detail = 1, last = 0, settle = 0;
  function draw() {
    if (waiting || !tree || view.lost) return;
    waiting = true;
    requestAnimationFrame(now => {
      waiting = false;
      const gap = now - last;
      last = now;
      if (gap < 400) detail = gap > 40 ? Math.max(0.4, detail * 0.8) : gap < 20 ? Math.min(1, detail * 1.04) : detail;
      if (body) return paintBody(detail);
      paint(detail, 1);
      clearTimeout(settle);
      settle = setTimeout(finish, 160);
    });
  }

  function paintBody(scale) {
    if (view.lost) return;
    const sharp = Math.min(devicePixelRatio || 1, 2) * Math.max(0.5, scale), w = Math.max(1, Math.round(canvas.clientWidth * sharp)), h = Math.max(1, Math.round(canvas.clientHeight * sharp));
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    bodies.paint(camera(), w, h, tree.colors, 1);
  }

  // The still picture can be slow, so it is drawn in strips with room for touches between.
  function finish() {
    if (body || view.lost || view.rough) return; // rough: there is something better to do than polish the picture
    paint(1, 1);
    const strips = 12, h = canvas.height, pixel = new Uint8Array(4);
    let i = 0, took = 0;
    const strip = () => {
      if (view.lost || body) return;
      const began = performance.now(), from = Math.floor(h * i / strips);
      gl.enable(gl.SCISSOR_TEST);
      gl.scissor(0, from, canvas.width, Math.floor(h * (i + 1) / strips) - from);
      paint(1, 0, view.shape);
      gl.disable(gl.SCISSOR_TEST);
      gl.readPixels(0, from, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, pixel); // Waits for the GPU
      took += performance.now() - began;
      if (++i < strips) settle = setTimeout(strip); else onStill(took);
    };
    settle = setTimeout(strip);
  }

  function paint(scale, fine, shape = view.shape === 4 ? 0 : view.shape) { // Blending is too slow to drag, so cubes stand in
    if (view.lost) return;
    const sharp = Math.min(devicePixelRatio || 1, 2) * scale;
    const w = Math.max(1, Math.round(canvas.clientWidth * sharp)), h = Math.max(1, Math.round(canvas.clientHeight * sharp));
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    gl.viewport(0, 0, w, h);
    gl.bindVertexArray(plain);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, texture);
    use(shape);
    const { size, target, eye, lens } = camera();
    gl.uniform2f(at.screen, w, h);
    gl.uniform3f(at.target, ...target);
    gl.uniform3f(at.eye, ...eye);
    gl.uniform1f(at.lens, lens);
    gl.uniform1i(at.levels, tree.levels);
    gl.uniform1f(at.usual, 1 << tree.fine);
    const c = view.cube, k = 1 << tree.fine;
    gl.uniform4f(at.cube, ...(c ? [...c.from.map(v => v * k), c.size * k] : [0, 0, 0, 0]));
    gl.uniform3f(at.tint, ...(c?.color ?? [0, 0, 0]));
    gl.uniform1i(at.fine, fine);
    gl.uniform1fv(at.solid, tree.solid);
    gl.uniform1f(at.top, Math.max(1, Math.round(view.cut * size)));
    gl.uniform3fv(at.palette, tree.colors);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }

  canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); view.lost = true; onLost(true); });
  canvas.addEventListener('webglcontextrestored', () => { view.lost = false; setUp(); onLost(false); draw(); });
  setUp();
  const sizes = new ResizeObserver(draw);
  sizes.observe(canvas);
  return view;
}
