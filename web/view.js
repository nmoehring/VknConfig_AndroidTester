// Draws a Voxigen tree with WebGL 2. The fragment shader walks the tree itself, the same way
// the Vulkan one does. WebGL has no storage buffers, so the tree travels in a texture.
// A frame is only drawn when something changed, to spare the battery.
function makeView(canvas, onLost) {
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
uniform float top;        // Everything above this height is cut away
uniform vec3 palette[12];
uniform int fine;         // Rays along each side of a pixel: 1 while moving, 3 when still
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

// Follows a ray to the first solid voxel. Returns its material, or 0.
uint trace(vec3 from, vec3 dir, out float t, out vec3 normal) {
  float size = float(1 << levels);
  dir = mix(dir, vec3(1e-5), lessThan(abs(dir), vec3(1e-5)));
  vec3 inv = 1.0 / dir;
  vec3 t0 = -from * inv, t1 = (vec3(size, top, size) - from) * inv;
  vec3 enter = min(t0, t1), leave = max(t0, t1);
  t = max(max(enter.x, enter.y), max(enter.z, 0.0));
  float end = min(leave.x, min(leave.y, leave.z));
  normal = vec3(0.0);
  if (t >= end) return 0u;
  if (t == enter.x) normal.x = -sign(dir.x);
  else if (t == enter.y) normal.y = -sign(dir.y);
  else if (t == enter.z) normal.z = -sign(dir.z);

  ivec3 limit = ivec3(int(size) - 1, int(top) - 1, int(size) - 1);
  ivec3 cell = clamp(ivec3(floor(from + dir * t - normal * 0.5)), ivec3(0), limit);
  for (int i = 0; i < 320; ++i) {
    int cubeSize;
    uint ref = lookup(cell, cubeSize);
    if (ref != 0u) return ref & ~LEAF_BIT;
    vec3 low = vec3((cell / cubeSize) * cubeSize);
    vec3 far = low + mix(vec3(0.0), vec3(float(cubeSize)), greaterThan(dir, vec3(0.0)));
    vec3 exits = (far - from) * inv;
    t = min(exits.x, min(exits.y, exits.z));
    ivec3 next = clamp(ivec3(floor(from + dir * t)), ivec3(low), ivec3(low) + cubeSize - 1);
    normal = vec3(0.0);
    if (t == exits.x) { next.x = dir.x > 0.0 ? int(far.x) : int(far.x) - 1; normal.x = -sign(dir.x); }
    else if (t == exits.y) { next.y = dir.y > 0.0 ? int(far.y) : int(far.y) - 1; normal.y = -sign(dir.y); }
    else { next.z = dir.z > 0.0 ? int(far.z) : int(far.z) - 1; normal.z = -sign(dir.z); }
    if (any(lessThan(next, ivec3(0))) || any(greaterThan(next, limit))) return 0u;
    cell = next;
  }
  return 0u;
}

float lineAt(float v, float width) { // 1 on whole numbers, fading over one pixel
  return 1.0 - smoothstep(width * 0.5, width * 1.5, abs(v - floor(v + 0.5)));
}

vec3 look(vec2 point) {
  vec2 uv = (point * 2.0 - screen) / min(screen.x, screen.y);
  vec3 forward = normalize(target - eye);
  vec3 right = normalize(cross(forward, vec3(0.0, 1.0, 0.0)));
  vec3 up = cross(right, forward);
  vec3 dir = normalize(forward * lens + right * uv.x + up * uv.y);

  float t; vec3 normal;
  uint material = trace(eye, dir, t, normal);
  vec3 color = paper;
  float size = float(1 << levels);
  vec3 ignored; float far;

  if (material != 0u) {
    vec3 hit = eye + dir * t;
    float light = max(dot(normal, sun), 0.0);
    if (light > 0.0 && trace(hit + normal * 0.02 + sun * 0.02, sun, far, ignored) != 0u) light *= 0.25;
    color = palette[min(material, 11u)] * (0.66 + 0.10 * abs(normal.x) + 0.42 * light);
    // Faint seams between voxels, once they are big enough on screen to see
    float pixel = t * 2.0 / (lens * min(screen.x, screen.y));
    vec3 seam = abs(fract(hit) - 0.5) * (1.0 - abs(normal));
    float edge = max(seam.x, max(seam.y, seam.z));
    color *= 1.0 - 0.13 * smoothstep(0.5 - 1.5 * pixel, 0.5, edge) * smoothstep(0.34, 0.12, pixel);
  } else if (dir.y < 0.0) {
    // Graph paper under everything, with the two axes through the middle
    float ground = -eye.y / dir.y;
    vec3 at = eye + dir * ground;
    vec2 p = (at.xz - size * 0.5) / 16.0;
    vec2 width = vec2(ground * 2.0 / (lens * min(screen.x, screen.y)) / 16.0 / sqrt(max(-dir.y, 0.05)));
    float fade = smoothstep(9.0, 4.5, length(p));
    float grid = max(lineAt(p.x, width.x), lineAt(p.y, width.y));
    float axis = max(1.0 - smoothstep(width.x, width.x * 2.0, abs(p.x)), 1.0 - smoothstep(width.y, width.y * 2.0, abs(p.y)));
    color = mix(color, vec3(0.62, 0.71, 0.58), grid * fade * 0.7);
    color = mix(color, vec3(0.149, 0.2, 0.122), axis * fade);
    if (length(p) < 9.0 && trace(at + sun * 0.02, sun, far, ignored) != 0u) color *= 0.80;
  }
  return color;
}

// One ray per pixel makes edges jagged, and unevenly so when a voxel is not a whole number
// of pixels wide. Averaging several rays spread over the pixel evens that out.
void main() {
  vec3 sum = vec3(0.0);
  vec2 corner = floor(gl_FragCoord.xy);
  for (int y = 0; y < fine; ++y)
    for (int x = 0; x < fine; ++x) {
      vec3 color = look(corner + (vec2(x, y) + 0.5) / float(fine));
      sum += color * color; // Average light, not screen values
    }
  outColor = vec4(sqrt(sum / float(fine * fine)), 1.0);
}`;

  const gl = canvas.getContext('webgl2', { antialias: false, alpha: false, preserveDrawingBuffer: true });
  if (!gl) return null;
  let program, at, texture, tree = null;

  function setUp() {
    program = gl.createProgram();
    for (const [kind, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) {
      const shader = gl.createShader(kind);
      gl.shaderSource(shader, source);
      gl.compileShader(shader);
      gl.attachShader(program, shader);
      if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(shader));
    }
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(gl.getProgramInfoLog(program));
    gl.useProgram(program);
    at = {};
    for (const name of ['screen', 'eye', 'target', 'lens', 'levels', 'top', 'palette', 'fine']) at[name] = gl.getUniformLocation(program, name);
    gl.bindVertexArray(gl.createVertexArray());
    texture = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, texture);
    for (const p of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, p, gl.NEAREST);
    for (const p of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, p, gl.CLAMP_TO_EDGE);
    if (tree) upload();
  }

  function upload() {
    const rows = Math.ceil(tree.words.length / TEX);
    const padded = new Uint32Array(rows * TEX);
    padded.set(tree.words);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.R32UI, TEX, rows, 0, gl.RED_INTEGER, gl.UNSIGNED_INT, padded);
  }

  // What the camera is doing. Angles in radians, distances in world sizes.
  const view = {
    turn: Math.PI / 4, tilt: 0.56, zoom: 1, cut: 1, height: 0.25,
    draw, setTree, home, lost: false
  };
  function home(to) { Object.assign(view, { turn: Math.PI / 4, tilt: 0.56, zoom: 1, cut: 1 }, to); draw(); }

  function setTree(words, levels, colors) {
    tree = { words, levels, colors: new Float32Array(colors.flat()) };
    if (!view.lost) upload();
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
      paint(detail, 1);
      clearTimeout(settle);
      settle = setTimeout(() => paint(1, 3), 160);
    });
  }

  function paint(scale, fine) {
    if (view.lost) return;
    const sharp = Math.min(devicePixelRatio || 1, 2) * scale;
    const w = Math.max(1, Math.round(canvas.clientWidth * sharp)), h = Math.max(1, Math.round(canvas.clientHeight * sharp));
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    gl.viewport(0, 0, w, h);
    const size = 1 << tree.levels, far = 2.6 * size;
    const target = [size / 2, view.height * size, size / 2];
    gl.uniform2f(at.screen, w, h);
    gl.uniform3f(at.target, ...target);
    gl.uniform3f(at.eye,
      target[0] + Math.cos(view.turn) * Math.cos(view.tilt) * far,
      target[1] + Math.sin(view.tilt) * far,
      target[2] + Math.sin(view.turn) * Math.cos(view.tilt) * far);
    gl.uniform1f(at.lens, 4.3 * view.zoom);
    gl.uniform1i(at.levels, tree.levels);
    gl.uniform1i(at.fine, fine);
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
