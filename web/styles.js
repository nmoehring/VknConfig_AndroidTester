// The ways to draw that there are. Worlds (world.js) and bodies that move (view.js) share them, and every one of them works
// from the same voxels. What belongs to a style stays on the surface of things, in the world. So it looks right from every
// side, and doesn't swim over things when you look around.
const STYLES = [
  ['voxels', ['ボクセル', 'ボクセル', 'voxels'], ['ボクセルのまま。', 'The voxels as they are.']],
  ['pixels', ['ドット', 'ドット', 'pixels'], ['ボクセルを大きなドットで。', 'Voxels, in large pixels.']],
  ['bits8', ['8ビット', 'はちビット', '8-bit'], ['少ない色とタイル。人は八方向の絵。', 'Few colors, tiles, eight-sided people.']],
  ['bits16', ['16ビット', 'じゅうろくビット', '16-bit'], ['細かいタイルと、もっと多い色。', 'Finer tiles and more colors.']],
  ['mosaic', ['モザイク', 'モザイク', 'mosaic'], ['平らなボロノイ。', 'Flat Voronoi cells.']],
  ['cells', ['結晶', 'けっしょう', '3D cells'], ['立体のボロノイ。', 'Voronoi cells with depth.']],
  ['cartoon', ['漫画', 'まんが', 'cartoon'], ['丸い形と、動くと揺れる線。', 'Round, with lines that shake.']]
];
const STYLE = Object.fromEntries(STYLES.map(([id], i) => [id, i])); // Their numbers, also in the shaders
const styleRows = s => [1e9, 320, 232, 400][s] ?? 1e9; // How many rows of pixels a picture has in it
const styleSoft = s => s === STYLE.cells || s === STYLE.cartoon; // Whether shapes need corners that can move
const isPixels = s => s >= 1 && s <= 3;

const STYLE_SHARED = `
uniform highp int style;
uniform float still;    // 1 for what stands in the world, which has its patterns from there, and 0 for what moves and takes them along
float hash1(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
vec3 hash3(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
`;
// Where a corner really goes, and which way the surface faces there. See softMeshes() in VoxMesh.hpp
const STYLE_CORNER = `
layout(location = 2) in vec3 soft;
${STYLE_SHARED}
vec3 folded(vec2 e) { vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y)); float t = max(-n.z, 0.0); n.x += n.x >= 0.0 ? -t : t; n.y += n.y >= 0.0 ? -t : t; return normalize(n); }
// key: a place that is the same for all who share the corner
vec3 corners(vec3 p, vec3 key, float voxel, inout vec3 faces) {
  if (soft.x < 0.5 || style < 5) return p;
  vec3 n = folded((soft.yz - 1.0) / 127.0 - 1.0);
  if (abs(soft.x - 128.0) < 0.5 && soft.y == 128.0 && soft.z == 128.0) n = faces; // Too thin to have a side
  faces = n;
  float off = (soft.x - 128.0) / 12.0;
  if (style == 6) return p + n * off;
  vec3 m = abs(n);
  if (abs(off) < 0.01 && max(m.x, max(m.y, m.z)) > 0.999) return p; // In the middle of something flat. Its neighbours may be joined, and would leave gaps
  vec3 k = floor(key * 12.0 + 0.5);
  return p + n * (off * 0.8 + (hash1(k + 7.0) - 0.5) * 0.5 * voxel) + (hash3(k) - 0.5) * 0.55 * voxel;
}
`;
const STYLE_PAINT = `
${STYLE_SHARED}
uniform float grid;     // How many pixels of this picture are as wide as one pixel of the style
float bayer(ivec2 p) { p &= 3; int a = p.x ^ p.y, v = ((a & 1) << 3) | ((p.y & 1) << 2) | ((a >> 1) << 1) | (p.y >> 1); return (float(v) + 0.5) / 16.0; }
bool pixelled() { return style >= 1 && style <= 3; }
float weave = 0.5;      // Which part of a pattern of two tones this is
// How light something is, in as many steps as the style has
float toned(float v) {
  if (style == 1) return floor(v * 5.0 + 0.30 + 0.4 * weave) / 5.0;
  if (style == 2) return floor(v * 3.0 + 0.5) / 3.0;
  if (style == 3) return floor(v * 6.0 + 0.25 + 0.5 * weave) / 6.0;
  if (style == 4) return floor(v * 4.0 + 0.5) / 4.0;
  return v;
}
// Cells: every place belongs to the nearest of many points that are strewn about. x is how far it is to the next cell.
float cellAt(vec3 p, out vec3 seed, out vec3 id) {
  vec3 i = floor(p), f = p - i, one = vec3(0.0), two = vec3(0.0);
  float a = 1e9, b = 1e9;
  for (int z = -1; z <= 1; ++z) for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) {
    vec3 o = vec3(x, y, z), r = o + 0.12 + 0.76 * hash3(i + o) - f;
    float d = dot(r, r);
    if (d < a) { b = a; two = one; a = d; one = r; id = i + o; } else if (d < b) { b = d; two = r; }
  }
  seed = p + one;
  return (b - a) / max(2.0 * length(two - one), 1e-4);
}
float tint1(vec2 p) { return hash1(vec3(p, 3.0)); }
// A tile for what something is made of, by its place on it in pixels. Darker below 1, lighter above it.
float tiled(int kind, ivec2 p, int n, bool upward) {
  ivec2 q = ivec2(p.x & (n - 1), p.y & (n - 1)), t = (p - q) / n;
  float h = tint1(vec2(q) + 0.5), light = 1.16, dark = 0.72;
  int half_ = n / 2;
  if (kind == 36) { int row = q.y / half_, x = (q.x + row * half_) & (n - 1); return q.y % half_ == 0 || x == 0 ? 0.55 : q.y % half_ == half_ - 1 ? light : 1.0; } // Brick
  if (kind == 35) { int row = q.y / half_, x = (q.x + row * (half_ / 2)) % half_, y = q.y % half_; return y == 0 || (x == 0 && y < half_ - 1) ? 0.62 : y == half_ - 1 ? light : 1.0; } // Shingles
  if (kind == 27 || kind == 33 || kind == 34) { int x = upward ? q.y : q.x; bool seam = x % half_ == 0; float g = tint1(vec2(x, (upward ? p.x : p.y) / (half_ + x % 3))); return seam ? 0.62 : g > 0.80 ? 0.84 : g < 0.12 ? light : 1.0; } // Wood
  if (kind == 14 || kind == 15 && upward) { // Cobbles
    ivec2 c = ivec2((q.x + (q.y / half_ & 1) * (half_ / 2)) % half_, q.y % half_);
    return c.x == 0 || c.y == 0 ? dark : c.y == half_ - 1 && c.x > 1 ? light : h > 0.9 ? 0.9 : 1.0;
  }
  if (kind == 12 || kind == 5 || kind == 6) return h > 0.86 ? light : h < 0.16 ? 0.76 : 1.0; // Grass and leaves: tufts
  if (kind == 28 || kind == 26 || kind == 38) { int d = (q.x + q.y) & (n - 1); return d == half_ || d == half_ + 1 ? 1.28 : 1.0; } // What shines
  if (kind == 32 || kind == 25 || kind == 31) return ((q.x ^ q.y) & 1) == 0 ? 1.0 : 0.90; // Cloth
  if (tint1(vec2(t) + 9.5) > 0.45) return 1.0; // Most tiles of the ground are plain
  h = tint1(vec2(q) + 0.5 + 31.0 * floor(4.0 * tint1(vec2(t) + 3.5)));
  return h > 0.95 ? 0.84 : h < 0.05 ? 1.12 : 1.0;
}
vec2 flatten(vec3 p, vec3 face) { return abs(face.y) > 0.5 ? p.xz : abs(face.x) > 0.5 ? p.zy : p.xy; }
// What the style makes of this place. base is its colour, own its place in what the pattern belongs to, face the side of the
// voxel and n the way the surface goes. to is how far from here the light has to be looked at instead. far is from the eye.
void styled(inout vec3 base, int kind, vec3 own, vec3 face, inout vec3 n, float far, out vec3 to) {
  to = vec3(0.0);
  weave = bayer(ivec2(gl_FragCoord.xy / max(grid, 1.0)));
  if (style == 2 || style == 3) {
    float texel = style == 2 ? 1.0 : 0.5;
    vec3 wide = fwidth(own) * max(1.0, grid * 0.9), at = (floor(own / texel + 1e-3) + 0.5) * texel;
    float fine = 1.0 - smoothstep(0.6, 1.3, max(wide.x, max(wide.y, wide.z)) / texel);
    if (still > 0.5 && fine > 0.0) {
      to = (at - own) * (1.0 - abs(face)) * step(0.5, fine);
      ivec2 p = ivec2(floor(flatten(at, face) / texel));
      float t = tiled(kind, p + 4096, style == 2 ? 8 : 16, abs(face.y) > 0.5);
      if (style == 2) t = t < 0.9 ? 0.66 : t > 1.1 ? 1.25 : 1.0;
      if (fine >= 0.5) weave = bayer(p);
      base *= mix(1.0, t, fine * (style == 2 ? 0.9 : 0.8));
    }
  } else if (style == 4 || style == 5) {
    // Cells stay about as large on the screen, whatever is far off has larger ones
    float size = (still > 0.5 ? 2.6 : 0.95) * (style == 5 ? 1.15 : 1.0) * exp2(floor(max(0.0, log2(max(far, 1.0) / 62.0)) + 0.5));
    vec3 seed, id, p = own / size + vec3(0.03, 0.41, 0.27);
    float edge = cellAt(p, seed, id), pixel = max(length(fwidth(own)) / size, 1e-4);
    vec3 h = hash3(id + float(kind) * 3.1);
    vec3 off = (seed - p) * size;
    base *= 1.0 + (h.x - 0.5) * (style == 4 ? 0.34 : 0.22);
    float line = 1.0 - smoothstep(0.0, 1.0, (edge - 0.012) / (pixel * 1.1 + 0.022));
    float shown = 1.0 - smoothstep(0.10, 0.30, pixel);
    if (style == 4) { to = (off - face * dot(off, face)) * still; base = mix(base, base * vec3(0.34, 0.26, 0.40), line * 0.75 * shown); }
    else {
      vec3 lean = (h - 0.5) * 1.05, away = -(seed - p);
      n = normalize(n + lean + normalize(away - n * dot(away, n) + 1e-4) * smoothstep(0.16, 0.02, edge) * 0.55); // Its own way, and round at the rim
      base = mix(base, base * vec3(0.42, 0.32, 0.50), line * 0.8 * shown);
    }
  } else if (style == 6) {
    float grey = dot(base, vec3(0.30, 0.55, 0.15));
    base = min(mix(vec3(grey), base, 1.10) * 1.03, vec3(1.0));
  }
}
`;

// The last step of most styles. It takes the picture, and how far away everything in it is, and draws pixels, outlines and
// palettes. Everybody has a number in the picture's alpha, so each can have a style of their own.
const STYLE_INK = `#version 300 es
precision highp float;
uniform sampler2D picture;
uniform highp sampler2D depth;
uniform vec4 size;        // Of the picture, and of the screen
uniform vec3 range;       // The nearest and the furthest, and how many pixels something of size 1 has at distance 1
uniform float beat;       // Changes eight times a second
uniform int styles[16];   // For everybody, by number. 0 is the world itself
uniform float stirs[16];  // How much they move, 0 to 1
uniform vec3 blocks;      // How wide a pixel is in styles 1 to 3
uniform vec3 colors[58];  // All there are in style 2
uniform float reach;      // How far away lines are still drawn
out vec4 outColor;
ivec2 kept(ivec2 p) { return clamp(p, ivec2(0), ivec2(size.xy) - 1); }
vec4 at(ivec2 p) { return texelFetch(picture, kept(p), 0); }
float near_(ivec2 p) { float d = texelFetch(depth, kept(p), 0).r * 2.0 - 1.0; return (range.y + range.x - d * (range.y - range.x)) / (2.0 * range.x * range.y); }
float away(ivec2 p) { return 1.0 / near_(p); }
int who(ivec2 p) { int i = int(at(p).a * 31.875 + 0.5); return i > 15 ? 0 : i; }
float wide(int s) { return s == 1 ? blocks.x : s == 2 ? blocks.y : blocks.z; }
ivec2 middle(vec2 f, int s) { float b = wide(s); return ivec2((floor(f / b) + 0.5) * b); }
float speck(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float drift(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(speck(i), speck(i + vec2(1, 0)), f.x), mix(speck(i + vec2(0, 1)), speck(i + 1.0), f.x), f.y) - 0.5; }
// How much of a line there is at p, looking so many pixels around. x for the edge of something, y for a fold in it
vec2 line(ivec2 p, float around, bool folds) {
  float here = away(p), edge = 0.0, fold = 0.0;
  int me = who(p);
  for (int i = 0; i < 4; ++i) {
    vec2 o = i == 0 ? vec2(1, 0) : i == 1 ? vec2(0, 1) : i == 2 ? vec2(0.71, 0.71) : vec2(0.71, -0.71);
    ivec2 d = ivec2(round(o * around));
    if (d == ivec2(0)) d = ivec2(sign(o));
    float a = away(p + d), b = away(p - d), nearest = min(here, min(a, b));
    if (who(p + d) != me || who(p - d) != me) edge = max(edge, nearest < 240.0 ? 1.0 : 0.0);
    float slope = min(abs(a - here), abs(b - here)), jump = max(abs(a - here), abs(b - here)) - slope * 1.5; // A slope is not an edge
    edge = max(edge, smoothstep(0.8, 1.5, jump / (1.0 + nearest * 0.016)) * step(nearest, reach));
    if (folds) {
      float long_ = max(length(vec2(d)) * here / range.z, 1e-3), bend = (0.5 * (1.0 / a + 1.0 / b) * here - 1.0) * here / long_;
      fold = max(fold, smoothstep(0.30, 0.44, abs(bend)) * (1.0 - smoothstep(0.9, 1.6, abs(bend))));
    }
  }
  return vec2(edge, fold * (1.0 - smoothstep(60.0, 130.0, here)));
}
vec3 eightBit(vec3 c) {
  vec3 best = c; float least = 1e9, grey = 0.9 * (max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b))); // Greys are only for what is grey
  for (int i = 0; i < 58; ++i) { vec3 d = colors[i] - c; float mean = 0.5 * (colors[i].r + c.r), far = (2.0 + mean) * d.r * d.r + 4.0 * d.g * d.g + (3.0 - mean) * d.b * d.b; if (i >= 48 && i < 53) far = far * 1.5 + grey; if (far < least) least = far, best = colors[i]; }
  return best;
}
void main() {
  vec2 f = gl_FragCoord.xy / size.zw * size.xy;
  ivec2 p = ivec2(f);
  int me = who(p), s = styles[me];
  float px = max(1.0, size.y / 900.0);
  // Whoever moves in a drawn world is drawn anew, eight times a second, and never quite the same
  float stir = stirs[me];
  int drawn = s == 6 ? me : -1;
  for (int i = 0; i < 4; ++i) { ivec2 o = ivec2(i == 0 ? 3 : i == 1 ? -3 : 0, i == 2 ? 3 : i == 3 ? -3 : 0) * int(px); int w = who(p + o); if (styles[w] == 6 && stirs[w] > stir) stir = stirs[w], drawn = w; }
  if (drawn >= 0) {
    float again = stir > 0.04 ? beat + float(drawn) * 7.0 : 0.0;
    vec2 k = f / (15.0 * px) + again * 17.3;
    p = ivec2(f + vec2(drift(k), drift(k + 51.7)) * px * (1.1 + 4.2 * stir));
    me = who(p); s = styles[me];
  }
  // A pixel has the colour of its middle, and shows whoever is there, even a little outside of them
  ivec2 q = p; float nearest = away(p); bool over = false;
  for (int k = 1; k <= 3; ++k) {
    if (wide(k) <= 0.0) continue;
    ivec2 m = middle(f, k);
    int w = who(m);
    if (styles[w] == k && (w > 0 || styles[0] == k)) { float d = away(m); if (!over && isnan(d) == false && (s == k || d < nearest)) q = m, nearest = d, over = true; }
  }
  if (!over && s >= 1 && s <= 3) q = middle(f, s); // Their edge: what is behind them
  me = who(q); s = styles[me];
  vec3 c = at(q).rgb;
  if (s >= 1 && s <= 3) {
    int b = max(1, int(wide(s) + 0.5));
    float here = away(q), out_ = 0.0, step_ = 0.0;
    for (int i = 0; i < 4; ++i) {
      ivec2 o = (i == 0 ? ivec2(1, 0) : i == 1 ? ivec2(-1, 0) : i == 2 ? ivec2(0, 1) : ivec2(0, -1)) * b;
      float there = away(q + o), other = away(q - o);
      if (me > 0 && who(q + o) != me && there > here) out_ = 1.0;
      step_ = max(step_, (there - here) - max(0.0, here - other) * 1.5);
    }
    float edge = smoothstep(0.9, 1.6, step_ / (1.0 + here * 0.018)) * (1.0 - smoothstep(90.0, 150.0, here));
    out_ *= 1.0 - smoothstep(110.0, 190.0, here);
    if (s == 1) c = mix(c, c * c * vec3(0.46, 0.30, 0.52), max(edge, out_) * 0.85);
    else if (s == 2) c = eightBit(mix(c * (1.0 - 0.45 * step(0.5, edge)), vec3(0.03, 0.02, 0.06), step(0.5, out_)));
    else { c = mix(c, c * c * vec3(0.50, 0.34, 0.60), max(edge * 0.7, out_ * 0.95)); c = floor(c * 24.0 + 0.5) / 24.0; }
  } else if (s == 6) {
    float here = away(q), thick = px * (1.15 + 0.9 * drift(f / (30.0 * px) + beat * step(0.04, stir)) + 0.5 * stir) * mix(1.35, 0.7, smoothstep(25.0, 130.0, here));
    vec2 l = line(q, thick, true);
    vec3 ink = mix(vec3(0.085, 0.045, 0.11), c * c * 0.45, 0.35);
    c = mix(c, ink, max(l.x * 0.94, l.y * 0.55));
  } else if (s >= 4) {
    vec2 l = line(q, px, false);
    c = mix(c, c * c * vec3(0.36, 0.26, 0.42), l.x * 0.8);
  }
  outColor = vec4(c, 1.0);
}`;

// The colours of the 8-bit style: twelve hues in four strengths, greys, and a few for skin and earth
const STYLE_COLORS = (() => {
  const out = [], hue = (h, s, v) => [5, 3, 1].map(n => { const k = (n + h / 60) % 6; return v - v * s * Math.max(0, Math.min(k, 4 - k, 1)); });
  for (const h of [0, 24, 42, 62, 100, 146, 176, 204, 228, 258, 288, 326]) for (const [s, v] of [[0.82, 0.36], [0.78, 0.66], [0.60, 0.93], [0.26, 1]]) out.push(...hue(h, s, v));
  for (const g of [0.05, 0.28, 0.50, 0.74, 0.98]) out.push(g, g, g * 1.02);
  out.push(0.80, 0.55, 0.42, 0.52, 0.32, 0.24, 0.66, 0.50, 0.62, 0.914, 0.941, 0.863, 0.62, 0.71, 0.58); // and one for shade, and graph paper with its lines
  return new Float32Array(out);
})();
