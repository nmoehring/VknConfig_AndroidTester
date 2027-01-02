// The land, drawn as triangles. Voxigen grows it; this decides what to draw, and lights it.
function makeWorld(canvas, engine, tell) {
  const VERTEX = `#version 300 es
precision highp float;
layout(location = 0) in uvec4 corner;   // x, y, z in voxels, and which way the face looks
layout(location = 1) in uint material;
${STYLE_CORNER}
uniform mat4 camera;
uniform vec4 place;   // Where the object's pivot is, and its size
uniform vec3 pivot;
uniform vec4 turn;    // How it is turned, as a quaternion
uniform vec2 stretch; // Across, and up
uniform float grow;
out vec3 world;
out vec3 local;
out vec3 own;    // Its place in whatever patterns belong to, in the world's units
out vec3 smoothed;
flat out vec3 side;
flat out vec3 normal;
flat out uint kind;
const vec3 FACES[6] = vec3[](vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, -1, 0), vec3(0, 0, 1), vec3(0, 0, -1));
vec3 spin(vec3 p) { return p + 2.0 * cross(turn.xyz, cross(turn.xyz, p) + turn.w * p); }
void main() {
  local = vec3(corner.xyz);
  world = spin((local - pivot) * stretch.xyx) * place.w + place.xyz;
  own = still > 0.5 ? world : local * place.w;
  side = FACES[corner.w];
  normal = spin(side);
  vec3 faces = side, moved = corners(local, own, 1.0, faces);
  if (moved != local) world = spin((moved - pivot) * stretch.xyx) * place.w + place.xyz;
  smoothed = spin(faces);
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
in vec3 own;
in vec3 smoothed;
flat in vec3 side;
flat in vec3 normal;
flat in uint kind;
uniform vec3 palette[64];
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
${STYLE_PAINT}
vec3 spot; // Where the light is looked at. All of a pixel or a cell has the light of one place
// How much of the sun gets here. The map holds how far each ray from the sun went before it
// hit something. Anything further along that ray is in shadow.
float sunlight() {
  vec2 out_ = abs(spot.xz - shade.xy) / shade.z;
  float edge = max(out_.x, out_.y);
  if (shade.w < 0.5 || edge > 1.0) return 1.0;
  vec4 p = fromSun * vec4(spot + normal * (style > 4 ? 0.7 : 0.35), 1.0);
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
  return mix(base, bright * hue, mix(0.60, 0.88, smoothstep(0.0, 0.5, dark.x)) * smoothstep(0.02, 0.34, d)) * mix(1.15, 0.42, d);
}
// How much of the sun gets here, over a circle on this face as wide as a few voxels. The edge of a
// shadow is then wide enough to go through every colour, and a small thing's shadow never gets
// as dark as a big one's.
float softSunlight() {
  vec2 out_ = abs(spot.xz - shade.xy) / shade.z;
  float edge = max(out_.x, out_.y);
  if (shade.w < 0.5 || edge > 1.0) return 1.0;
  vec3 a = abs(normal.y) > 0.5 ? vec3(1, 0, 0) : vec3(0, 1, 0), b = cross(normal, a);
  vec3 p = (fromSun * vec4(spot + normal * (style > 4 ? 0.7 : 0.35), 1.0)).xyz * 0.5 + 0.5;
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
// Shadows of clouds wander over the land. They are only a breath darker and cooler
uniform vec2 clouds; // How far they have come, and how much they shade
float lump(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)), dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
  return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}
float cloudy() {
  vec2 p = (spot.xz + sun.xz / max(sun.y, 0.3) * (90.0 - spot.y)) / 95.0 + vec2(clouds.x, clouds.x * 0.35);
  return smoothstep(0.50, 0.66, lump(p) * 0.68 + lump(p * 2.3 + 7.0) * 0.32) * clouds.y;
}
// Lamps. Each has a place and how far it reaches, and a colour
uniform vec4 lamps[10];
uniform vec3 glows[10];
uniform int burning;
vec3 lampLight(vec3 at, vec3 n) {
  vec3 sum = vec3(0.0);
  for (int i = 0; i < burning; ++i) {
    vec3 to = lamps[i].xyz - at;
    float far = length(to), left = max(1.0 - far / lamps[i].w, 0.0);
    // Close by it is as bright as can be, and light comes round corners a little, or a wall beside a lamp would be black
    sum += glows[i] * left * left * (1.0 + 3.0 / (1.0 + 0.15 * far * far)) * (0.28 + 0.72 * max(dot(n, to / max(far, 0.01)), 0.0));
    if (far < 1.1) sum += glows[i] * 4.0;
  }
  return sum;
}
// How something of that colour looks there, in all the light and through all the air
vec3 seen(vec3 base, vec3 at, vec3 n) {
  float facing = max(dot(n, sun), 0.0);
  bool coloured = dark.y > 0.5;
  float lit = facing > 0.0 ? facing * (coloured ? softSunlight() : sunlight()) : 0.0;
  if (style == 6) lit = 0.88 * smoothstep(0.20, 0.25, lit);
  vec3 light = dim * (0.72 + 0.28 * n.y + 0.08 * abs(n.x)) + sunColor * lit;
  vec3 toEye = eye - at;
  float far = length(toEye);
  float near_ = max(dot(n, toEye / far), 0.0) * pow(max(1.0 - far / lamp.w, 0.0), 2.0);
  light += lamp.rgb * near_;
  vec3 lamplight = burning > 0 ? lampLight(at, n) : vec3(0.0);
  if (style == 1) lamplight = floor(lamplight * 7.0 + weave) / 7.0;
  else if (style == 6) lamplight = mix(lamplight, floor(lamplight * 3.0 + 0.5) / 3.0, 0.7);
  else if (style > 1) lamplight = vec3(toned(lamplight.r), toned(lamplight.g), toned(lamplight.b));
  float lamped = max(lamplight.r, max(lamplight.g, lamplight.b));
  // In coloured light, things of other colours would turn black. They keep their brightness instead.
  vec3 color;
  if (coloured) {
    float d = (1.0 - min(lit / clamp(sun.y * 0.95, 0.2, 0.38), 1.0)) * (0.90 - 0.10 * n.y);
    d /= mix(1.0, 0.80, smoothstep(0.3, 0.8, n.y)); // The ground under something gets darkest of all
    // By day, shade stops at red and purple. Blue is for the night.
    d *= mix(0.62, 1.0, smoothstep(0.0, 0.28, dark.x));
    d = mix(dark.x, 1.0, d) - 1.5 * lamp.r * near_ * step(0.01, lamp.r) - 0.25 * min(lamped, 1.0);
    d = clamp(d, 0.0, 1.0);
    d = min(1.0, toned(d));
    color = mix(darken(base, d), darken(vec3(0.02), 0.95), dot_);
    // The darker the hour, the less there is to see on things. Dusk keeps all of it. In purple what is far off runs together, and in
    // the blue of the night only shapes are left, of one colour, in front of the light that is still there far away.
    float gone = smoothstep(0.34, 0.76, dark.x) * mix(0.66, 0.95, smoothstep(6.0, 60.0, far));
    gone *= 1.0 - 0.45 * smoothstep(0.15, 0.7, near_) * step(0.01, lamp.r);
    // The shapes are a blue that glows. Dark would be nothing at all on glasses that you see through.
    color = mix(color, mix(vec3(0.150, 0.050, 0.300), vec3(0.052, 0.090, 0.400), smoothstep(0.50, 0.76, dark.x)), gone);
    // By lamplight things have their own colours again, only warmer
    color = mix(color, base * (0.30 + 0.85 * lamplight / max(lamped, 0.01)) * min(1.15, 0.30 + lamped), smoothstep(0.02, 0.55, lamped) * 0.92);
    if (lamped > 6.0) color = lamplight / lamped * 1.2;
  } else {
    light += lamplight;
    base = mix(base, dot(base, vec3(0.30, 0.55, 0.15)) * tint.rgb * 1.5, tint.a);
    light = vec3(toned(light.r), toned(light.g), toned(light.b));
    color = mix(base * light + dim * 0.05 * tint.a, mix(vec3(0.012, 0.006, 0.012), dim * 0.1, tint.a), dot_);
  }

  if (clouds.y > 0.0) {
    float c = cloudy();
    if (style == 6) c = smoothstep(0.45, 0.55, c); else if (style > 0) c = min(1.0, floor(c * 4.0 + (pixelled() ? weave : 0.5)) / 4.0);
    color *= mix(vec3(1.0), vec3(0.66, 0.62, 0.84), c);
  }

  // 3. Water is one more fog, with a flat top. It eats red light first.
  if (at.y < water) {
    float under = (water - at.y) * far / max(eye.y - at.y, 0.01);
    vec3 left = exp(-under * vec3(0.22, 0.075, 0.06));
    color = color * left + (1.0 - left) * vec3(0.015, 0.16, 0.19) * (dim + sunColor * 0.5);
  }
  return sqrt(max(throughAir(color, at), 0.0));
}
void main() {
  vec3 base = palette[kind & 63u], n = style > 4 ? normalize(smoothed) : normal, to = vec3(0.0);
  if (style > 0) styled(base, int(kind), own, side, n, length(world - eye), to);
  spot = world + to;
  base *= base;
  // Faint seams between voxels, while they are big enough on screen to see
  vec3 wide = fwidth(local);
  vec3 near = abs(fract(local) - 0.5);
  vec3 seam = smoothstep(0.5 - 1.5 * wide, vec3(0.5), near) * step(1e-5, wide) * smoothstep(0.3, 0.08, wide);
  base *= 1.0 - 0.16 * max(seam.x, max(seam.y, seam.z)) * (style == 0 ? 1.0 : 0.0);

  outColor = vec4(seen(base, world, n), solid);
}`;

  // An eye is a ball in a hole in the face. It is worked out for every pixel, so it is as round as the screen allows.
  const EYE_AT = `#version 300 es
precision highp float;
uniform mat4 camera;
uniform vec3 eye;
uniform vec4 ball;   // Its middle and how large it is
uniform vec4 head;   // How the head is turned
uniform vec4 blind;  // A colour for the lids, and how far they are closed
out vec3 world, local;
flat out vec3 normal;
flat out uint kind;
vec3 spin(vec3 p) { return p + 2.0 * cross(head.xyz, cross(head.xyz, p) + head.w * p); }
void main() {
  vec2 c = vec2(gl_VertexID == 1 || gl_VertexID == 2, gl_VertexID > 1) * 2.0 - 1.0;
  vec3 to = normalize(eye - ball.xyz), a = normalize(cross(to, vec3(0.03, 1.0, 0.02))), b = cross(a, to);
  world = ball.xyz + (a * c.x + b * c.y) * ball.w * 1.12 + to * ball.w;
  local = vec3(0.0); kind = 0u;
  normal = spin(vec3(1.0, 0.0, 0.0));
  gl_Position = camera * vec4(world, 1.0);
}`;
  const EYEBALL = FRAGMENT.slice(0, FRAGMENT.indexOf('void main() {')) + `
uniform mat4 camera;
uniform vec4 ball, head, blind;
uniform vec3 gaze, iris; // Which way it looks, as the head feels it, and its colour
vec3 spin(vec3 p) { return p + 2.0 * cross(head.xyz, cross(head.xyz, p) + head.w * p); }
vec3 unspin(vec3 p) { return p + 2.0 * cross(-head.xyz, cross(-head.xyz, p) + head.w * p); }
void main() {
  vec3 way = normalize(world - eye), from = eye - ball.xyz;
  float b = dot(from, way), c = dot(from, from) - ball.w * ball.w, d = b * b - c;
  if (d < 0.0) discard;
  vec3 at = eye + way * (-b - sqrt(d)), n = (at - ball.xyz) / ball.w, own = unspin(n);
  if (own.x < 0.15) discard;
  spot = at;
  float off = acos(clamp(dot(own, gaze), -1.0, 1.0)), soft = 0.7 * fwidth(off);
  vec3 base = mix(vec3(0.80, 0.77, 0.74), vec3(0.62, 0.36, 0.34), smoothstep(0.55, 1.25, off) * 0.6); // Warmer towards the corners
  float ring = 0.60, in_ = 1.0 - smoothstep(ring - soft, ring + soft, off);
  float up = clamp(own.y - gaze.y, -0.5, 0.5);
  vec3 coloured_ = iris * iris * (0.75 - 1.1 * up) * (1.0 - 0.55 * smoothstep(ring * 0.72, ring, off)); // Lit from above, it is the lower half that glows
  base = mix(base, coloured_, in_);
  base = mix(base, vec3(0.012, 0.008, 0.02), 1.0 - smoothstep(0.31 - soft, 0.31 + soft, off));
  // The upper lid, and its shade on the ball
  float lid = mix(0.60, -0.85, blind.w) + 0.10 * gaze.y - 0.16 * own.z * own.z, low = -0.72 + 0.10 * blind.w;
  float edge = fwidth(own.y);
  base *= mix(0.42, 1.0, smoothstep(0.0, 0.42, lid - own.y)) * mix(0.62, 1.0, smoothstep(0.0, 0.25, own.y - low));
  float closed = max(smoothstep(lid - edge, lid + edge, own.y), smoothstep(low + edge, low - edge, own.y));
  vec3 skin = blind.rgb * blind.rgb;
  float lash = (1.0 - smoothstep(0.0, 0.16, own.y - lid)) * step(lid - edge, own.y);
  skin = mix(skin * 0.86, vec3(0.02, 0.012, 0.02), lash);
  vec3 shown = seen(mix(base, skin, closed), at, n);
  // What makes an eye alive is that it is wet: the sky is in it, and the sun
  vec3 bounce = reflect(way, n);
  float wet = 1.0 - closed, facing = 0.04 + 0.5 * pow(1.0 - max(dot(-way, n), 0.0), 4.0);
  shown += sqrt(max(sky(vec3(bounce.x, abs(bounce.y), bounce.z)), 0.0)) * facing * 0.35 * wet;
  vec3 lamp_ = normalize(sun * vec3(1.0, 1.0, 1.0) + spin(vec3(0.9, 0.35, 0.0)) * 0.9); // A window's worth of light is never far
  float spark = smoothstep(0.955, 0.975, dot(n, normalize(lamp_ - way * 0.6)));
  float second = smoothstep(0.975, 0.99, dot(n, normalize(-lamp_ * vec3(1.0, 0.4, 1.0) - way * 1.9))) * 0.35;
  if (pixelled()) spark = step(0.5, spark);
  shown = mix(shown, vec3(1.0, 0.98, 0.94), max(spark, second) * wet * (1.0 - 0.35 * dark.x));
  outColor = vec4(shown, solid);
  vec4 clip = camera * vec4(at, 1.0);
  gl_FragDepth = clip.z / clip.w * 0.5 + 0.5;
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
uniform float drift;
${STYLE_PAINT}
bool squares() { return style >= 1 && style <= 3; }
float grain(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float soft(vec2 p, float round_) { // Noise that comes round again after a full turn
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = mod(i.x, round_), b = mod(i.x + 1.0, round_);
  return mix(mix(grain(vec2(a, i.y)), grain(vec2(b, i.y)), f.x), mix(grain(vec2(a, i.y + 1.0)), grain(vec2(b, i.y + 1.0)), f.x), f.y);
}
float puff(vec2 p) { return soft(p, 14.0) * 0.52 + soft(p * 2.0, 28.0) * 0.27 + soft(p * 4.0, 56.0) * 0.14 + soft(p * 8.0, 112.0) * 0.07; }
void main() {
  vec3 dir = normalize(way);
  float seam = 0.0;
  if (style == 4 || style == 5) { // Cells in the sky, as large as those far away
    vec3 seed, id;
    float edge = cellAt(dir * 13.0, seed, id), pixel = 13.0 * length(fwidth(dir));
    dir = normalize(seed);
    seam = (1.0 - smoothstep(0.0, pixel * 1.5 + 0.02, edge)) * (style == 4 ? 0.22 : 0.10) + (hash1(id) - 0.5) * 0.10;
  }
  float turn = atan(dir.z, dir.x) / 6.28318 + 0.5, high = asin(clamp(dir.y, -1.0, 1.0));
  if (squares()) { float k = style == 2 ? 0.66 : style == 3 ? 1.4 : 1.0; turn = floor(turn * 900.0 * k) / (900.0 * k); high = floor(high * 143.0 * k) / (143.0 * k); } // In little squares
  vec3 flat_ = normalize(vec3(-cos(turn * 6.28318) * cos(high), sin(high), -sin(turn * 6.28318) * cos(high)));
  vec3 c = sky(squares() ? vec3(flat_.x, floor(max(flat_.y, 0.0) * 22.0) / 22.0, flat_.z) : dir);
  // Clouds: heaped above, flat below, lit from over there
  vec3 warm = mix(vec3(1.0, 0.86, 0.80), sunColor / max(0.6, max(sunColor.r, sunColor.b)), 0.35) * (0.35 + 0.75 * dot(sunColor, vec3(0.33))) + skyLow * 0.35;
  for (int k = 0; k < 2; ++k) {
    float base = k == 0 ? 0.42 : 0.20, tall = k == 0 ? 0.30 : 0.17, lift = (high - base) / tall;
    if (lift < 0.0 || lift > 1.0) continue;
    vec2 p = vec2(turn * 14.0 + (k == 0 ? 0.0 : 5.3) + drift * (k == 0 ? 0.010 : 0.006), high * (k == 0 ? 5.0 : 8.0) + float(k) * 7.0);
    float here = puff(p) - 0.50 - 0.30 * lift * lift, over = puff(p + vec2(0.10, 0.22)) - 0.50 - 0.30 * lift * lift;
    if (here < 0.0) continue;
    float lit = clamp((here - over) * 5.0 + 0.45 + lift * 0.5, 0.0, 1.0);
    if (style == 6) lit = smoothstep(0.44, 0.50, lit) * 0.75 + 0.25; else if (style > 0) lit = floor(lit * 4.0) / 3.0;
    vec3 body = mix(mix(skyHigh, vec3(0.80, 0.36, 0.55) * (0.3 + dot(skyLow, vec3(0.3))), 0.62), warm, lit);
    c = mix(c, body, style > 0 ? 0.92 : smoothstep(0.0, 0.05, here) * 0.92);
  }
  // Table mountains, in two rows
  for (int k = 0; k < 2; ++k) {
    float n = k == 0 ? 11.0 : 17.0, step_ = floor(soft(vec2(turn * n + float(k) * 3.7, 2.0 + float(k)), n) * 5.0) / 5.0;
    float top = (k == 0 ? 0.10 : 0.045) * step_ * step_ * 1.9 + 0.012 * soft(vec2(turn * 60.0, 9.0), 60.0) + (k == 0 ? -0.004 : -0.01);
    if (high < top) {
      float side = soft(vec2(turn * 90.0, 3.0 + float(k)), 90.0) > 0.5 ? 1.0 : 0.0;
      c = mix(skyLow, vec3(0.30, 0.13, 0.36) * (0.35 + dot(skyLow, vec3(0.3))), (k == 0 ? 0.50 : 0.72) + 0.10 * side);
    }
  }
  if (high < -0.004) c = sky(vec3(dir.x, 0.0, dir.z));
  outColor = vec4(sqrt(max(c * (1.0 - seam), 0.0)), 1.0);
}`;
  // Small pictures made large, each pixel a square, with a dark line around whatever stands out
  const COPY = `#version 300 es
void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }`;
  // Whoever moves has a number in the picture's alpha. Around them the outline is smooth, at the full size of the
  // screen, while everything inside stays as square as it is.
  const RETRO = `#version 300 es
precision highp float;
uniform sampler2D picture;
uniform highp sampler2D depth;
uniform vec4 size;   // Of the picture, and of the screen
uniform vec2 range;  // The nearest and the furthest
uniform vec4 rim;    // The colour of the outline, and how wide it is in pixels of the small picture. 0 for square ones as before
out vec4 outColor;
ivec2 kept(ivec2 p) { return clamp(p, ivec2(0), ivec2(size.xy) - 1); }
float away(ivec2 p) { float d = texelFetch(depth, kept(p), 0).r * 2.0 - 1.0; return 2.0 * range.x * range.y / (range.y + range.x - d * (range.y - range.x)); }
vec4 at(ivec2 p) { return texelFetch(picture, kept(p), 0); }
bool same(float a, float b) { return abs(a - b) < 0.01; }
vec3 lined(ivec2 p, vec4 c) { // With a dark line where something is well in front of what is next to it
  float here = away(p), step_ = 0.0;
  if (here < 150.0) for (int i = 0; i < 4; ++i) {
    ivec2 o = i == 0 ? ivec2(1, 0) : i == 1 ? ivec2(-1, 0) : i == 2 ? ivec2(0, 1) : ivec2(0, -1);
    if (rim.w > 0.0 && c.a < 0.9 && !same(at(p + o).a, c.a)) continue; // That has a better one
    float there = away(p + o), other = away(p - o);
    step_ = max(step_, (there - here) - max(0.0, here - other) * 1.5); // A slope is not an edge
  }
  float line = smoothstep(0.9, 1.6, step_ / (1.0 + here * 0.018)) * (1.0 - smoothstep(90.0, 150.0, here));
  return mix(c.rgb, c.rgb * c.rgb * vec3(0.46, 0.30, 0.52), line * 0.85);
}
void main() {
  vec2 f = gl_FragCoord.xy / size.zw * size.xy;
  ivec2 p = ivec2(f);
  vec4 c = at(p);
  float who = 1.0;
  if (rim.w > 0.0) { // Is anybody near here? Whoever is in front counts
    float nearest = 1e9;
    for (int i = 0; i < 5; ++i) {
      ivec2 q = p + (i == 0 ? ivec2(0) : i == 1 ? ivec2(1, 1) : i == 2 ? ivec2(-1, 1) : i == 3 ? ivec2(1, -1) : ivec2(-1, -1));
      float a = at(q).a;
      if (a < 0.9 && !same(a, who)) { float d = away(q); if (d < nearest) nearest = d, who = a; }
    }
  }
  if (who > 0.9) { outColor = vec4(lined(p, c), 1.0); return; }
  // How much of them is around this point, as a smooth hill over three by three pixels, and which way it falls
  vec2 t = f - vec2(p) - 0.5;
  vec3 wx = vec3(0.5 * (0.5 - t.x) * (0.5 - t.x), 0.75 - t.x * t.x, 0.5 * (0.5 + t.x) * (0.5 + t.x)), wy = vec3(0.5 * (0.5 - t.y) * (0.5 - t.y), 0.75 - t.y * t.y, 0.5 * (0.5 + t.y) * (0.5 + t.y));
  vec3 gx = vec3(t.x - 0.5, -2.0 * t.x, t.x + 0.5), gy = vec3(t.y - 0.5, -2.0 * t.y, t.y + 0.5);
  float much = 0.0, closeIn = 1e9, closeOut = 1e9;
  vec2 falls = vec2(0.0);
  ivec2 in_ = p, out_ = p;
  for (int y = 0; y < 3; ++y) for (int x = 0; x < 3; ++x) {
    ivec2 q = p + ivec2(x, y) - 1;
    float far = dot(vec2(x, y) - 1.0 - t, vec2(x, y) - 1.0 - t);
    if (same(at(q).a, who)) {
      much += wx[x] * wy[y]; falls += vec2(gx[x] * wy[y], wx[x] * gy[y]);
      if (far < closeIn) closeIn = far, in_ = q;
    } else if (far < closeOut) closeOut = far, out_ = q;
  }
  float off = (0.5 - much) / max(length(falls), 0.35), fine = 0.6 * size.x / size.z; // In small pixels, from the outline
  if (closeIn > 1e8 || closeOut > 1e8) { outColor = vec4(lined(p, c), 1.0); return; }
  vec3 color = mix(lined(in_, at(in_)), lined(out_, at(out_)), smoothstep(-fine, fine, off));
  float wide = rim.w * (1.0 - smoothstep(70.0, 200.0, away(in_)) * 0.6);
  float line = smoothstep(-wide - fine, -wide * 0.5, off) * (1.0 - smoothstep(wide - fine, wide + fine, off));
  outColor = vec4(mix(color, rim.rgb, line), 1.0);
}`;
  // What light does between things, guessed from how far away everything is in the small picture. That is so few pixels that
  // it costs next to nothing. Opposite neighbours of a point on something flat are on average exactly as far (in 1 / distance).
  // If they are nearer, it lies in a corner, and less light gets there. If they are further, it is an edge, which catches some.
  const MOOD = `#version 300 es
precision highp float;
uniform sampler2D picture;
uniform highp sampler2D depth;
uniform vec4 size;   // Of the picture, how many pixels a thing of size 1 has at distance 1, and nothing
uniform vec2 range;
uniform vec4 mood;   // How dark corners get, how bright edges, how much bright things glow
uniform vec3 shadeTo; // The colour of the shade
out vec4 outColor;
ivec2 kept(ivec2 p) { return clamp(p, ivec2(0), ivec2(size.xy) - 1); }
float near_(ivec2 p) { float d = texelFetch(depth, kept(p), 0).r * 2.0 - 1.0; return (range.y + range.x - d * (range.y - range.x)) / (2.0 * range.x * range.y); }
float pattern(ivec2 p) { p &= 3; int a = p.x ^ p.y, v = ((a & 1) << 3) | ((p.y & 1) << 2) | ((a >> 1) << 1) | (p.y >> 1); return (float(v) + 0.5) / 16.0; }
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy);
  vec4 c = texelFetch(picture, p, 0);
  float here = 1.0 / near_(p), dark = 0.0, light = 0.0;
  if (here < 400.0) {
    for (int i = 0; i < 8; ++i) {
      float wide = i < 4 ? 2.2 : 6.5, long_ = wide * size.z / here, t = float(i & 3) * 0.7854 + (i < 4 ? 0.0 : 0.39);
      ivec2 o = ivec2(round(vec2(cos(t), sin(t)) * clamp(long_, 1.0, 40.0)));
      float a = near_(p + o), b = near_(p - o), hollow = (0.5 * (a + b) * here - 1.0) * here / wide; // In its own size
      if (i > 3 && (abs(texelFetch(picture, kept(p + o), 0).a - c.a) > 0.01 || abs(texelFetch(picture, kept(p - o), 0).a - c.a) > 0.01)) continue; // Legs that pass by leave no smudges
      // What is far in front has nothing to do with it
      float apart = abs(a - b) * here * here / wide;
      dark += clamp(hollow * 1.6 - 0.14, 0.0, 1.0) * (1.0 - smoothstep(0.8, 1.6, hollow)) * (1.0 - smoothstep(2.0, 5.0, apart)) / 8.0;
      if (i < 4) light += clamp(-hollow * 1.6 - 0.28, 0.0, 1.0) * (1.0 - smoothstep(0.5, 1.2, -hollow)) / 4.0;
    }
    float left = 1.0 - smoothstep(150.0, 400.0, here), q = pattern(p);
    dark = floor(min(1.0, dark * 2.2) * 5.0 * left + q) / 5.0;
    light = floor(min(1.0, light * 2.0) * 3.0 * left + q) / 3.0;
    c.rgb = mix(c.rgb, c.rgb * shadeTo, dark * mood.x);
    c.rgb += c.rgb * light * mood.y;
  }
  if (mood.z > 0.0) { // Light spills over from what is bright
    vec3 spill = vec3(0.0);
    for (int i = 0; i < 12; ++i) {
      float r = 1.5 + float(i) * 0.9, t = float(i) * 2.39996;
      vec3 b = texelFetch(picture, kept(p + ivec2(round(vec2(cos(t), sin(t)) * r))), 0).rgb;
      spill += b * smoothstep(0.80, 1.0, dot(b, vec3(0.3, 0.55, 0.15))) / 12.0;
    }
    c.rgb = 1.0 - (1.0 - min(c.rgb, 1.0)) * (1.0 - spill * mood.z);
  }
  outColor = c;
}`;
  const NOTHING = `#version 300 es
precision mediump float;
void main() {}`;

  const PALETTE = new Float32Array(64 * 3);
  for (let i = 1, c; (c = engine._vox_color(i)) >= 0; ++i) PALETTE.set([c >> 16, c >> 8 & 255, c & 255].map(v => v / 255), i * 3);

  const LIGHTS = {
    day: { sun: [0.5, 0.72, 0.36], sunColor: [0.86, 0.79, 0.67], dim: [0.36, 0.39, 0.47], high: [0.16, 0.42, 0.75], low: [0.72, 0.80, 0.86], lamp: [0, 0, 0, 1], filter: [1, 1, 1, 0], dark: 0 },
    // Glasses that you see through can't show black, only add light. So these get darker by
    // changing colour, as a film does with a filter, and never go below a glow.
    dusk: { sun: [0.62, 0.24, 0.52], sunColor: [1.3, 0.46, 0.26], dim: [0.46, 0.20, 0.17], high: [0.30, 0.05, 0.09], low: [0.95, 0.30, 0.16], lamp: [0, 0, 0, 1], filter: [0.95, 0.42, 0.34, 0.35], dark: 0.28 },
    purple: { sun: [0.70, 0.30, 0.30], sunColor: [0.46, 0.22, 0.62], dim: [0.30, 0.17, 0.48], high: [0.09, 0.025, 0.24], low: [0.42, 0.16, 0.52], lamp: [0.5, 0.25, 0.3, 60], filter: [0.66, 0.40, 1.0, 0.6], dark: 0.55 },
    blue: { sun: [-0.42, 0.62, 0.50], sunColor: [0.04, 0.10, 0.26], dim: [0.12, 0.21, 0.52], high: [0.012, 0.03, 0.17], low: [0.09, 0.22, 0.58], lamp: [0.5, 0.36, 0.22, 60], filter: [0.30, 0.55, 1.0, 0.8], dark: 0.80 }
  };
  LIGHTS.plain = { ...LIGHTS.day, dark: null }; // Where shade is only less light
  // Indoors the sun comes from over your shoulder, or all you see would be in the shade
  const INSIDE = Object.fromEntries(Object.entries(LIGHTS).map(([k, l]) => [k, { ...l, sun: [-Math.abs(l.sun[0]) - 0.1, Math.max(0.62, l.sun[1]), l.sun[2] * 0.45] }]));
  const fogNow = () => { const f = FOGS[world.fog]; return indoors && place.walks ? [f[0] * (world.fog === 'near' ? 1 : Math.max(1, place.n / 190)), f[1], f[2]] : f; }; // The air of a wide place is clearer
  const FOGS = { far: [320, 0, 10], near: [150, 0, 10], mist: [320, 0.022, 9], clear: [560, 0, 10] };
  const PIECE = 64, WATER = 14.5, REACH = 110, EYE = 17;

  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false, powerPreference: 'high-performance' });
  if (!gl) return null;
  let retro, moody, inked, small = null; // The small picture
  let boxes; // To ask whether anything of a box can be seen
  let ball, scene, casting, surface, sky, index, shadowMap, shadowFrame, empty;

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

  function smallPicture(w, h) {
    if (small?.w === w && small.h === h) return small;
    if (small) { gl.deleteFramebuffer(small.after); gl.deleteTexture(small.moody); gl.deleteFramebuffer(small.frame); gl.deleteTexture(small.color); gl.deleteTexture(small.depth); }
    const texture = kind => { const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, kind, w, h); for (const k of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.texParameteri(gl.TEXTURE_2D, k, gl.NEAREST); return t; };
    small = { w, h, color: texture(gl.RGBA8), depth: texture(gl.DEPTH_COMPONENT24), frame: gl.createFramebuffer() };
    gl.bindFramebuffer(gl.FRAMEBUFFER, small.frame);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, small.color, 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, small.depth, 0);
    small.moody = texture(gl.RGBA8); small.after = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, small.after);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, small.moody, 0);
    return small;
  }
  const SHADOW = 2048, MOST = 1 << 16; // Rectangles in one mesh
  function setUp() {
    scene = program(VERTEX, FRAGMENT);
    casting = program(VERTEX, NOTHING);
    ball = program(EYE_AT, EYEBALL);
    boxes = program(`#version 300 es
precision highp float;
uniform mat4 camera;
uniform vec4 box; // Its corner, and how long its sides are
void main() {
  int v = gl_VertexID % 6, side = gl_VertexID / 6, axis = side % 3;
  vec2 q = vec2(v == 1 || v == 2 || v == 4, v == 2 || v == 4 || v == 5);
  float far = float(side / 3);
  vec3 p = axis == 0 ? vec3(far, q) : axis == 1 ? vec3(q.y, far, q.x) : vec3(q, far);
  gl_Position = camera * vec4(box.xyz + p * box.w, 1.0);
}`, NOTHING);
    surface = program(FLAT, SURFACE);
    sky = program(FULL, SKY);
    retro = program(COPY, RETRO);
    moody = program(COPY, MOOD);
    inked = program(COPY, STYLE_INK);
    small = null;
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
    gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE); // Alpha says who it is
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
    gl.enableVertexAttribArray(2);
    gl.vertexAttribPointer(2, 3, gl.UNSIGNED_BYTE, false, 8, 5);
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

  // Building takes time, and a picture has only so much of it. So whatever is only a finer or simpler version of something
  // that is there already waits its turn: what one took is paid back over the next pictures before another begins.
  let debt = 0;
  function build1(name, make) { const began = performance.now(); make(); const mesh = take(); shapes.set(name, mesh); debt += performance.now() - began + 0.2; return mesh; }
  /// The shape, or until it is made, another version of it (the names of those are in others)
  function soon(name, make, others) {
    const mesh = shapes.get(name);
    if (mesh) return mesh;
    if (debt > 0) for (const o of others) { const m = shapes.get(o); if (m) return m; }
    return build1(name, make);
  }

  // --- styles: one for the world, and maybe others for those who are in it
  const OWN = ['cartoon', 'bits8', 'cells', 'bits16', 'mosaic', 'pixels', 'voxels'].map(n => STYLE[n]), LOOKS = ['manager', 'trucker', 'student', 'cowboy'];
  const styleOf = p => world.styles[LOOKS[p.look]] ?? (world.each ? OWN[p.i % OWN.length] : world.style);
  const modelStyle = () => world.styles.model ?? (world.each ? STYLE.cartoon : world.style);
  let present = new Set([0]), softNow = false;
  function restyle() {
    present = new Set([world.style]);
    if (indoors) { for (const p of people) present.add(styleOf(p)); if (place.build) present.add(modelStyle()); }
    const soft = [...present].some(styleSoft);
    if (soft === softNow) return;
    softNow = soft;
    engine._vox_mesh_soft(soft ? 1 : 0);
    // Every shape is made again. What is seen of the land and of a place stays until there is another for it
    for (const [name, mesh] of shapes) if (!name.startsWith('place')) { drop(mesh); shapes.delete(name); }
    faces.clear();
    for (const p of pieces.values()) p.step = -1;
    if (place?.chunks.size) { place.waits = [...new Set([...place.waits, ...place.chunks.keys()])]; place.fresh ??= []; }
    changed = true;
  }
  // Somebody drawn from a few sides only, like a sprite: turned on the spot until what you see is one of those sides
  function sprite(v, each, many, way, sides) {
    const x = v[0], z = v[2], seen = way - Math.atan2(z - eye[2], x - eye[0]), one = 2 * Math.PI / sides, by = Math.round(seen / one) * one - seen;
    const c = Math.cos(by), s = Math.sin(by), qy = -Math.sin(by / 2), qw = Math.cos(by / 2), out = v.slice();
    for (let o = 0; o < each * many; o += each) {
      const dx = v[o] - x, dz = v[o + 2] - z, [a, b, d, w] = v.subarray(o + 3, o + 7);
      out[o] = x + dx * c - dz * s; out[o + 2] = z + dx * s + dz * c;
      out[o + 3] = qw * a + qy * d; out[o + 4] = qw * b + qy * w; out[o + 5] = qw * d - qy * a; out[o + 6] = qw * w - qy * b;
    }
    return out;
  }
  const stirring = (was, now, each, many, dt) => { // 0 to 1: how much they move, with all of their body
    let sum = 0;
    for (let o = 0; o < each * many; o += each) sum += Math.hypot(now[o] - was[o], now[o + 1] - was[o + 1], now[o + 2] - was[o + 2]);
    return Math.min(1, sum / many / Math.max(dt, 0.004) / 32);
  };

  // --- the land around the walker
  const pieces = new Map();
  let recipe = [30, 90, 170, 0], changed = true;
  const middleOf = p => (p + 0.5) * PIECE;
  function tend(budget) { // Grows and meshes the nearest missing pieces, for as long as allowed
    const began = performance.now(), see = fogNow()[0] + 46;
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
      const half = (1 << (made.levels - (made.fine ?? 0))) / 2, r = half > 32 ? 82 + half : 112, wide = Math.asin(Math.min(0.9, (half + 7) / r));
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
    engine._vox_incoming_mesh(made.levels, step, made.fine ?? 0);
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
    const see = fogNow()[0];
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
      if (far > fogNow()[0]) continue;
      const step = detailFor(far, 2), v = l.shown;
      for (let p = 0; p < 9; ++p) {
        const k = p * 10, kind = p ? 2 - (p & 1) : 0;
        out.push({ mesh: shape(`legs${kind},${kind ? 0 : l.load},${step}`, () => engine._vox_walker_mesh(kind, kind ? 0 : l.load, step)),
          x: v[k], y: v[k + 1], z: v[k + 2], turn: v.subarray(k + 3, k + 7), size: step, pivot: [v[k + 7] / step, v[k + 8] / step, v[k + 9] / step], r: 14 });
      }
    }
  }
  function shove(l, x, z, fast = 17) {
    if (l.person) l.hurt = (l.hurt ?? 0) + 1;
    if (l.person) return engine._vox_person_push(l.i, x * fast, 0, z * fast, 2, 1);
    engine._vox_walker_push(l.i, x * fast, 0, z * fast, 2); l.think = 0;
  }
  function poke(px, py) { // Pushes whichever is under a finger, away from the walker
    const way = ray(px, py);
    let best = null, most = indoors ? 130 : 90;
    if (indoors) for (const p of patties) { // Or flips a patty
      const d = [p.x - eye[0], p.y - eye[1], p.z - eye[2]], along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2];
      if (!p.flip && Math.hypot(...d.map((v, i) => v - way[i] * along)) < 4) { p.flip = performance.now() / 1000; return true; }
    }
    if (place?.build?.parts && indoors) {
      let hit = null, least = 200;
      for (const p of place.build.parts) { const d = [p.x - eye[0], p.y - eye[1], p.z - eye[2]], along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2], off = Math.hypot(...d.map((v, i) => v - way[i] * along)); if (along > 0 && off < 12 && off + along * 0.05 < least) { hit = p; least = off + along * 0.05; } }
      if (hit) { const n = Math.hypot(hit.x - eye[0], hit.z - eye[2]) || 1; nudge(hit, (hit.x - eye[0]) / n, (hit.z - eye[2]) / n); return true; }
    }
    for (const l of indoors ? people : legs) {
      const d = [l.x - eye[0], l.y - eye[1], l.z - eye[2]], along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2];
      if (along > 0 && along < most && Math.hypot(...d.map((v, i) => v - way[i] * along)) < 10) { best = l; most = along; }
    }
    if (best) { const n = Math.hypot(best.x - eye[0], best.z - eye[2]); shove(best, (best.x - eye[0]) / n, (best.z - eye[2]) / n); }
    if (!best && indoors && place?.about.taps && built()) return happens(engine._vox_tap(1, eye[0] * place.fine, (eye[1] - LIFT) * place.fine, eye[2] * place.fine, ...way, 130 * place.fine));
    return !!best;
  }

  // --- places grown from a recipe: the burger shop, the town, and whatever anyone writes. They
  // are lifted clear of the water. They build themselves while you watch, and then the people
  // come, who are moved by physics like the ones with four legs.
  let indoors = false, place = null;
  const LIFT = 20, TALL_AS = 26;
  const people = [], patties = [];
  const PARTS = 15, SMALL = 1 / 3; // People are made of smaller voxels
  const seenNear = new Map();
  const skins = look => { // Whose they are, how much finer, and where
    if (!seenNear.has(look)) seenNear.set(look, [0, 1, 2].map(w => { const at = engine._vox_person_skin(w, look) >> 2, [part, finer, ...corner] = engine.HEAPF32.subarray(at, at + 5); return { part, finer, corner }; }));
    return seenNear.get(look);
  };
  function dropPlace() { for (const [name, mesh] of shapes) if (name.startsWith('place')) { drop(mesh); shapes.delete(name); } }
  // Text goes in and out of the engine by way of vox_text
  const put = text => { const bytes = new TextEncoder().encode(text); engine.HEAPU8.set(bytes, engine._vox_text(bytes.length)); };
  const said = () => { const at = engine._vox_text(-1); return new TextDecoder().decode(engine.HEAPU8.slice(at, at + engine._vox_text_length())); };
  function settlers(all, count, long, x, z) { // The people the place speaks of
    for (let i = 0; i < count; ++i) {
      const mine = Int32Array.from(all.subarray(12 + i * 7, 19 + i * 7)), look = mine[0], [px, pz, x0, x1, z0, z1] = [...mine.subarray(1)].map(long), way = Math.atan2(z - pz, x - px);
      people.push({ i, look, person: true, room: [x0, x1, z0, z1], does: 'roam', x: px, z: pz, way, falls: 0, down: 0, goal: null, think: 2 + i, face: null, left: 0.5, right: 0.5 });
    }
  }
  // While a world is being built by hand, its text changes all the time. What is there stays in sight until the
  // new one is ready, and you stay where you are. The answer is what is wrong with it, if anything is.
  function change(text) {
    if (!place?.solid) return ['もう少しで育ちます。', 'Still growing. In a moment.'];
    const who = JSON.stringify(place.about.people), more = built() && text.startsWith(place.text);
    put(text);
    let steps = more ? engine._vox_place_more(place.seed) : -1000000;
    const goesOn = steps !== -1000000;
    if (!goesOn) { put(text); steps = engine._vox_place(place.seed); }
    if (steps < 0) {
      const why = said();
      if (!goesOn) { put(place.text); engine._vox_place(place.seed); engine._vox_place_grow(place.steps); }
      return [why, why];
    }
    const at = engine._vox_place_about() >> 2, all = engine.HEAPU32.slice(at, at + 68), view = Int32Array.from(all);
    if (view[0] / view[1] !== place.n || view[1] !== place.fine) { const kept = { ...walker }; open(text, place.seed); if (kept.x < place.n && kept.z < place.n) Object.assign(walker, kept); return null; }
    engine._vox_about(1);
    const clock = place.about.hour, about = JSON.parse(said());
    about.people = Array.from(all.subarray(12, 12 + view[11] * 7));
    if (!goesOn) for (const step of [1, 4]) { const name = 'place around' + step; drop(shapes.get(name)); shapes.delete(name); }
    place.lamps = null;
    Object.assign(place, { text, about, steps, done: goesOn ? place.done : 0, next: 0, waits: goesOn ? place.waits : [], ready: false, quick: true, anew: !goesOn, all, moved: JSON.stringify(about.people) !== who || !goesOn });
    if (about.hour !== clock) place.clock = Math.max(0, about.hour);
    if (steps === place.done) place.done = Math.max(0, steps - 1); // Even if nothing is new to paint, it has to be gone through
    return null;
  }
  // Throws an iron ball at whatever is there
  function hurl(px, py) {
    if (!place?.solid || !built()) return false;
    const f = place.fine, way = ray(px, py), at = engine._vox_place_look(eye[0] * f, (eye[1] - LIFT) * f, eye[2] * f, ...way, 700 * f) >> 2, v = engine.HEAP32.slice(at, at + 7);
    const to = v[0] ? [(v[1] + 0.5) / f, (v[2] + 0.5) / f + LIFT, (v[3] + 0.5) / f] : eye.map((e, i) => e + way[i] * 160), from = eye.map((e, i) => e + way[i] * 5 - (i === 1 ? 3 : 0));
    engine._vox_ruin_ball(...from, ...to);
    place.ruin ??= new Float32Array(0);
    return true;
  }
  // Where a finger points: what is there in the place's own voxels, and the empty one in front of it
  const ray = (px, py) => {
    const w = canvas.clientWidth, h = canvas.clientHeight, sx = (px / w * 2 - 1) * tall / world.zoom * w / h, sy = (1 - py / h * 2) * tall / world.zoom;
    const c = Math.cos(walker.tilt), s = Math.sin(walker.tilt), a = Math.cos(walker.turn), b = Math.sin(walker.turn);
    return unit([a * c - b * sx - a * s * sy, s + c * sy, b * c + a * sx - b * s * sy]);
  };
  function pointed(px, py) {
    if (!place?.solid) return null;
    const f = place.fine, at = engine._vox_place_look(eye[0] * f, (eye[1] - LIFT) * f, eye[2] * f, ...ray(px, py), 400 * f) >> 2, v = engine.HEAP32.slice(at, at + 7);
    return v[0] ? { at: [...v.subarray(1, 4)], beside: [...v.subarray(4, 7)], from: [eye[0] * f, (eye[1] - LIFT) * f, eye[2] * f], way: ray(px, py) } : null;
  }
  // The light of a world that says what time it is. The sun comes up where you look at the start, on the right.
  function skyAt(minutes) {
    const h = minutes / 60, turn = (h - 6) / 12 * Math.PI, e = Math.sin(turn), mix = (a, b, k) => a.map((v, i) => v + (b[i] - v) * k), soft = (a, b, v) => { const k = Math.max(0, Math.min(1, (v - a) / (b - a))); return k * k * (3 - 2 * k); };
    const day = LIGHTS.day, low = { ...LIGHTS.dusk, filter: [1, 0.72, 0.62, 0.16], dark: 0.14 };
    // The moon is white, with barely any pink in it
    const night = { sunColor: [0.34, 0.31, 0.35], dim: [0.13, 0.15, 0.29], high: [0.012, 0.018, 0.075], low: [0.09, 0.18, 0.46], lamp: [0.5, 0.36, 0.22, 60], filter: [0.42, 0.55, 1, 0.55], dark: 0.74 };
    const up = e > -0.03, toDay = soft(0.05, 0.5, e), toNight = soft(0.04, -0.2, e), out = {};
    for (const k of ['sunColor', 'dim', 'high', 'low', 'lamp', 'filter']) out[k] = mix(mix(low[k], day[k], toDay), night[k], toNight);
    out.dark = (low.dark * (1 - toDay)) * (1 - toNight) + night.dark * toNight;
    // One goes down as the other comes up, and neither throws a shadow while they change places
    out.sunColor = mix(up ? low.sunColor : night.sunColor, up ? day.sunColor : night.sunColor, up ? toDay : 1).map(v => v * soft(0, 0.12, Math.abs(e + 0.03)));
    const side = up ? 1 : -1;
    out.sun = [Math.cos(turn) * side * 0.9, Math.max(0.1, e * side), 0.42];
    return out;
  }
  const lightNow = () => {
    if (!indoors || !(place.about.hour >= 0) || world.light !== 'day') return (indoors ? place.lights : LIGHTS)[world.light];
    const minutes = Math.floor(place.clock * 4) / 4;
    if (place.skyOf !== minutes) { place.skyOf = minutes; place.sky = skyAt(minutes % 1440); }
    return place.sky;
  };
  function open(text, seed = Math.floor(wild() * 1e6), state = null) { // Grown again every time. With a state, it goes on where it was
    if (state) { put(Object.entries(state).map(e => e.join(' ')).join('\n')); engine._vox_given(1); }
    const stays = state && place?.solid ? { ...walker } : null;
    const read = () => { const bytes = new TextEncoder().encode(text); engine.HEAPU8.set(bytes, engine._vox_text(bytes.length)); return engine._vox_place(seed); };
    const steps = read();
    if (steps < 0) throw new Error('This recipe can\'t be read.');
    dropPlace();
    const at = engine._vox_place_about() >> 2, all = engine.HEAPU32.slice(at, at + 68), [wide, fine, ...rest_] = Int32Array.from(all), long = v => v / fine;
    const n = wide / fine, [x, y, z] = rest_.slice(0, 3).map(long), [degrees, walks, grill] = rest_.slice(3, 6), [gx, gy, gz] = rest_.slice(6, 9).map(long), count = rest_[9];
    people.length = patties.length = 0;
    const turn = degrees * Math.PI / 180;
    Object.assign(walker, { x, z, y: LIFT + y + (walks ? TALL_AS : 0), turn, tilt: walks ? -0.05 : -0.2 });
    walker.feet = walks ? LIFT + y : 0;
    if (stays) Object.assign(walker, stays);
    eye = [walker.x, walker.y, walker.z];
    settlers(all, count, long, x, z);
    if (grill) for (let i = 0; i < 4; ++i) patties.push({ x: gx + (i & 2 ? 2.7 : -4.3), y: LIFT + gy + 1, z: gz + (i & 1 ? 3 : -5.5), down: 0, up: 0, flip: 0, turned: 0 });
    // The ground it stands on goes on around it, as far as you can see
    const under = Math.round((walker.y - TALL_AS - LIFT) * fine) - 1; // In its own voxels
    // Over your shoulder, or all you see indoors would be in the shade,
    // or would look into the sun
    const light = k => { const l = INSIDE[k], c = Math.cos(turn), s = Math.sin(turn), [a, b, d] = l.sun; return { ...l, sun: [a * c - d * s, b, a * s + d * c] }; };
    place?.seen.forEach(q => q.query && gl.deleteQuery(q.query));
    engine._vox_about(1);
    const about = JSON.parse(said());
    about.people = Array.from(all.subarray(12, 12 + count * 7));
    place = { clock: Math.max(0, about.hour), text, seed, about, name: '', n, fine, waits: [], chunks: new Map(), seen: new Map(), side: 1, up: 1, walks: !!walks, turn, steps, done: 0, next: 0, under, grill: !!grill, lights: Object.fromEntries(Object.keys(INSIDE).map(k => [k, light(k)])) };
    indoors = true;
    owed = 0;
    changed = true;
  }
  const corner = which => { const long = 64 / place.fine; return [which % place.side * long, LIFT + Math.floor(which / place.side) % place.up * long, Math.floor(which / place.side / place.up) * long]; };
  /// Whether somebody's face and fingers are ready to show. They are made one after another, a little in every picture.
  const faces = new Set();
  function faced(look) {
    if (faces.has(look)) return true;
    const all = skins(look);
    for (const [w, s] of all.entries()) {
      if (![1, 2, 4, 8].some(f => shapes.has(`skin${look},${w},${f}`))) { if (debt <= 0) build1(`skin${look},${w},${s.finer}`, () => engine._vox_person_skin_mesh(w, look, s.finer)); return false; }
      if (!shapes.has(`bare${look},${s.part}`)) { if (debt <= 0) build1(`bare${look},${s.part}`, () => engine._vox_person_bare(s.part, look)); return false; }
    }
    faces.add(look);
    return true;
  }
  function wanted(which) { // How simple a piece may be from here
    const long = 64 / place.fine, at = corner(which), off = [at[0] + long / 2 - eye[0], at[2] + long / 2 - eye[2]].map(v => Math.max(0, Math.abs(v) - long / 2));
    const far = Math.max(1, Math.hypot(...off)) * place.fine;
    return detailFor(softNow ? Math.max(far * 3 - 50 * place.fine, far) : far, 8); // Round shapes have more corners, and round off what is larger as well
  }
  function build(now, dt) { // A few more steps of the recipe at a time, so that it takes about three seconds
    if (!place.waits.length && place.done < place.steps && now >= place.next) {
      place.done = Math.min(place.steps, place.done + Math.max(1, place.quick ? place.steps : Math.ceil(place.steps / (place.n > 128 ? 18 : 36))));
      place.next = now + 0.085;
      const at = engine._vox_place_grow(place.done) >> 2, [many, side, up] = engine.HEAPU32.subarray(at, at + 3);
      Object.assign(place, { side, up, waits: [...engine.HEAPU32.subarray(at + 3, at + 3 + many)] });
      if (place.anew) { place.waits = [...new Set([...place.waits, ...place.chunks.keys()])]; place.anew = false; } // What was taken away may leave nothing behind
      // The ground comes first, before anything stands on it, and it goes on all around
      if (place.walks && !shapes.has('place around1')) { engine._vox_mesh_soft(0); for (const step of [1, 4]) { engine._vox_place_around(place.under, step); shapes.set('place around' + step, take()); } engine._vox_mesh_soft(softNow ? 1 : 0); }
      if (place.done >= place.steps) { // Now it is known where one can stand
        engine._vox_place_ground(LIFT);
        if (place.quick && place.moved) { const [wide, fine, ...rest] = Int32Array.from(place.all), long = v => v / fine; people.length = 0; settlers(place.all, rest[9], long, ...[rest[0], rest[2]].map(long)); }
        if (!place.quick || place.moved) engine._vox_people();
        if (!place.quick || place.moved) for (const p of people) engine._vox_person_place(p.i, p.x, p.z, p.way);
        if (!place.quick || place.moved) for (const p of people) { put(world.gaits?.(p.look) ?? ''); engine._vox_person_walks(p.i, p.look); }
        place.solid = true;
      }
      place.fresh = [];
    }
    // Only what is different is drawn again, a few pieces in each frame, and shown all at once
    for (const began = performance.now(); place.waits.length && performance.now() - began < Math.max(10, dt * 500);) {
      const which = place.waits.pop();
      const want = wanted(which);
      engine._vox_place_chunk(which, want);
      place.fresh.push([which, take(), want]);
    }
    if (place.fresh?.length && (!place.waits.length || place.ruin)) {
      for (const [which, mesh, want] of place.fresh) {
        for (const step of [1, 2, 4, 8]) { const name = `place ${which},${step}`; drop(shapes.get(name)); shapes.delete(name); }
        shapes.set(`place ${which},${want}`, mesh);
        place.chunks.set(which, want);
        if (place.walks && !place.seen.has(which)) place.seen.set(which, { at: corner(which), hidden: false });
      }
      place.fresh = [];
      changed = true;
    }
  }
  const built = () => place.ready ||= place.done >= place.steps && !place.waits.length && place.solid;
  // What its keys do, and what happens when. It may paint, and then some pieces are drawn again.
  let passed = 0;
  function happens(any) {
    if (!any) return false;
    const h = JSON.parse(said());
    if (h.painted) {
      place.footing = null; // What stood there may be gone
      place.lampsOld = true;
      const at = engine._vox_place_grow(0) >> 2, many = engine.HEAPU32[at];
      place.waits = [...new Set([...place.waits, ...engine.HEAPU32.subarray(at + 3, at + 3 + many)])];
      engine._vox_place_ground(LIFT);
    }
    if (h.go) { Object.assign(walker, { x: (h.go[0] + 0.5) / place.fine, z: (h.go[1] + 0.5) / place.fine }); if (h.go[2] >= 0) walker.turn = h.go[2] * Math.PI / 180; }
    Object.assign(place.about, { state: h.state, keys: h.keys });
    if (h.wrong) place.about.lively = 0; // Time stands still, or it would go wrong again and again
    if (h.again) open(place.text, place.seed, h.state);
    world.happened?.(h);
    return true;
  }
  function pressed(key) { if (!built()) return false; put(key); return happens(engine._vox_press(1, -1)); }
  const burning = () => patties.some(p => p.down > 26);
  // In a place with spots to want, everybody decides for themselves, in the engine (see VoxMind.hpp)
  let thought = 0;
  function minds(now) {
    if (now < thought) return;
    thought = now + 0.5;
    const at = engine._vox_minds(walker.x, walker.z, place.walks ? 1 : 0) >> 2, each = 9 + people.length;
    place.minds = !!at;
    if (at) for (const p of people) {
      const v = engine.HEAPF32.slice(at + p.i * each, at + (p.i + 1) * each);
      p.wants = v[0] ? ['water', 'someone', 'place'][v[3]] : '';
      const far = Math.hypot(v[1] - p.x, v[2] - p.z), stop = p.wants === 'someone' ? 15 : 7;
      p.goal = p.does === 'roam' && p.wants && far > stop + (p.goal ? 0 : 4) ? [v[1], v[2]] : null; // Not back and forth for every inch
      Object.assign(p, { thirst: v[4], lonely: v[5], bored: v[6], sore: v[7], wary: v.subarray(8) });
      const near = others(p).reduce((a, b) => Math.hypot(b.x - p.x, b.z - p.z) < Math.hypot(a.x - p.x, a.z - p.z) ? b : a);
      p.face = p.goal ? null : p.wants === 'someone' ? [v[1], v[2]] : Math.hypot(near.x - p.x, near.z - p.z) < 45 ? [near.x, near.z] : null;
    }
  }
  const others = p => (place.walks ? [...people, walker] : people).filter(o => o !== p);
  // The way to a goal, past walls and counters with room for the shoulders, and over an edge only if it is worth it.
  // Returns where to head for now: the farthest point of the way that can be walked to in a straight line.
  const WHOLE = 0.6; // How much of their walk people are asked for. All of it once they have practised that
  const CELL = 5;
  function footing(x, z, from) { // How high the ground is there, or null where there is no room to stand
    const spots = place.footing ??= new Map(), key = `${x},${z},${Math.round(from)}`;
    if (spots.has(key)) return spots.get(key);
    --place.looks;
    const g = (i, j) => engine._vox_ground(x * CELL + i, z * CELL + j, from), here = g(0, 0);
    const room = Math.abs(here - from) < 3.7 && [[-5, 0], [5, 0], [0, -5], [0, 5], [-3.5, -3.5], [3.5, -3.5], [-3.5, 3.5], [3.5, 3.5]].every(([i, j]) => g(i, j) - here < 3.7);
    if (spots.size > 60000) spots.clear();
    spots.set(key, room ? here : null);
    return room ? here : null;
  }
  function route(p) {
    const at = v => Math.round(v / CELL), sx = at(p.x), sz = at(p.z), gx = at(p.goal[0]), gz = at(p.goal[1]), wide = 4096;
    const from = engine._vox_ground(p.x, p.z, p.ground ?? 20), start = sx * wide + sz;
    const seen = new Map([[start, { cost: 0, h: from, back: null }]]), rings = [[start]], done = new Set();
    const guess = (x, z) => Math.hypot(x - gx, z - gz);
    let best = start, least = guess(sx, sz);
    p.ground = from;
    place.looks = 90; // New spots looked at in one go. The rest of the way is found in the next frames, as they are remembered
    for (let ring = 0, looked = 0; ring < rings.length && looked < 1500 && least > 0 && place.looks > 0; ++ring) for (const c of rings[ring] ?? []) {
      if (done.has(c)) continue;
      done.add(c); ++looked;
      const x = Math.floor(c / wide), z = c % wide, me = seen.get(c), left = guess(x, z);
      if (left < least) { least = left; best = c; }
      if (left === 0 || place.looks <= 0) break;
      for (const [i, j] of [[1, 0], [-1, 0], [0, 1], [0, -1], [1, 1], [1, -1], [-1, 1], [-1, -1]]) {
        const h = footing(x + i, z + j, me.h);
        if (h === null || x + i < 0 || z + j < 0) continue;
        const cost = me.cost + (i && j ? 1.41 : 1) + (Math.abs(h - me.h) > 1 ? 8 : 0), next = (x + i) * wide + z + j, old = seen.get(next);
        if (old && old.cost <= cost) continue;
        seen.set(next, { cost, h, back: c });
        (rings[Math.max(ring, Math.floor(cost + guess(x + i, z + j) - guess(sx, sz)))] ??= []).push(next);
      }
    }
    const way = [];
    for (let c = best; c !== null; c = seen.get(c).back) way.push(c);
    way.reverse();
    const straight = c => {
      const x = Math.floor(c / wide) * CELL - p.x, z = (c % wide) * CELL - p.z, n = Math.ceil(Math.hypot(x, z) / 3);
      for (let i = 1, h = from; i <= n; ++i) { const f = footing(at(p.x + x * i / n), at(p.z + z * i / n), h); if (f === null && i > 2) return false; if (f !== null && Math.abs(f - h) > 1) return i > 2 && n - i < 3; h = f ?? h; }
      return true;
    };
    let to = Math.min(1, way.length - 1);
    while (to + 1 < way.length && to < 24 && straight(way[to + 1])) ++to;
    if (least < 2 && to === way.length - 1) return p.goal;
    return [Math.floor(way[to] / wide) * CELL, (way[to] % wide) * CELL];
  }
  function around(p) { // Towards the goal, curving past whoever is near, on the right
    if (!p.via || --p.kept <= 0 || Math.hypot(p.goal[0] - p.aimed[0], p.goal[1] - p.aimed[1]) > 3 || (p.via !== p.goal && Math.hypot(p.via[0] - p.x, p.via[1] - p.z) < 4)) { p.aimed = [...p.goal]; p.via = route(p); p.kept = place.looks > 0 ? 40 : 2; }
    let x = p.via[0] - p.x, z = p.via[1] - p.z;
    const far = Math.hypot(x, z) || 1, [x0, x1, z0, z1] = p.room;
    x /= far; z /= far;
    for (const o of others(p)) {
      const d = Math.hypot(o.x - p.x, o.z - p.z) || 1, near = Math.max(0, (20 - d) / 20) * 1.5 + (p.wary?.[o === walker ? people.length : o.i] ?? 0) * Math.max(0, 1 - d / 60) * 2, ox = (o.x - p.x) / d, oz = (o.z - p.z) / d;
      if (near <= 0) continue;
      const ahead = Math.max(0, ox * x + oz * z);
      x -= (ox * 0.6 + oz * ahead) * near;
      z -= (oz * 0.6 - ox * ahead) * near;
    }
    x += p.x < x0 ? 0.5 : p.x > x1 ? -0.5 : 0; z += p.z < z0 ? 0.5 : p.z > z1 ? -0.5 : 0;
    return [p.x + x * far, p.z + z * far];
  }
  // Eyes don't glide. They jump from one thing to the next, rest there, and close for a moment now and then
  const watching = [];
  const IRIS = [[0.45, 0.62, 0.74], [0.62, 0.50, 0.24], [0.50, 0.30, 0.18], [0.36, 0.58, 0.36]], LIDS = [[0.93, 0.70, 0.53], [0.76, 0.51, 0.33], [0.45, 0.27, 0.17], [0.76, 0.51, 0.33]];
  const undone = (q, v) => { const [x, y, z, w] = [-q[0], -q[1], -q[2], q[3]], c = [y * v[2] - z * v[1] + w * v[0], z * v[0] - x * v[2] + w * v[1], x * v[1] - y * v[0] + w * v[2]]; return [v[0] + 2 * (y * c[2] - z * c[1]), v[1] + 2 * (z * c[0] - x * c[2]), v[2] + 2 * (x * c[1] - y * c[0])]; };
  function watch(p, now, turn, at) {
    const e = p.eyes ??= { gaze: [1, 0, 0], to: null, next: 0, blink: now + wild() * 4 };
    if (now > e.next) {
      const luck = wild(), near = [walker, ...people].filter(o => o !== p && Math.hypot(o.x - p.x, o.z - p.z) < 60);
      const who = near.length && luck < 0.55 ? near[Math.floor(wild() * wild() * near.length)] : null;
      e.to = who ? () => [who.x, who === walker ? eye[1] : (who.shown?.[2 * 10 + 1] ?? at[1]), who.z] : p.goal && luck < 0.8 ? () => [p.goal[0], LIFT + 8, p.goal[1]] : null;
      e.idle = [(wild() - 0.5) * 0.9, (wild() - 0.6) * 0.5];
      e.next = now + (who ? 0.8 + wild() * 2.2 : 0.25 + wild() * 1.3);
      if (wild() < 0.25) e.blink = Math.min(e.blink, now); // They often blink while they jump
    }
    let g = [1, e.idle[1], e.idle[0]];
    if (e.to) { const t = e.to(), v = undone(turn, [t[0] - at[0], t[1] - at[1], t[2] - at[2]]), l = Math.hypot(...v) || 1; if (v[0] / l > 0.35) g = v.map(x => x / l); }
    const side = Math.hypot(g[1] * 1.5, g[2]), most = 0.62 * Math.hypot(...g); // No further than eyes go
    if (side > most) { g[1] *= most / side; g[2] *= most / side; }
    const l = Math.hypot(...g);
    e.gaze = e.gaze.map((x, a) => x + (g[a] / l - x) * 0.65);
    const u = now - e.blink;
    if (u > 0.22) { e.blink = now + 1.6 + wild() * 4.5; e.closed = 0; }
    else e.closed = u < 0 ? 0 : u < 0.07 ? u / 0.07 : u < 0.11 ? 1 : 1 - (u - 0.11) / 0.11;
    if (p.down > 4) e.closed = Math.max(e.closed, 0.45);
    stirred ||= e.closed > 0;
    return e;
  }
  const eyesOf = look => { const at = engine._vox_person_eyes(look) >> 2; return [0, 1].map(k => engine.HEAPF32.slice(at + k * 4, at + k * 4 + 4)); };
  function wish(p, now) { // About once a second or two: where to go, and what to look at
    const crowded = p.does === 'roam' && !p.goal && others(p).some(o => o !== walker && Math.hypot(o.x - p.x, o.z - p.z) < 13);
    if (now < p.think && !crowded) return;
    p.think = now + 1 + wild() * 1.5;
    const [x0, x1, z0, z1] = p.room, me = place.grill && p.i === 0;
    const near = p.goal && Math.hypot(p.goal[0] - p.x, p.goal[1] - p.z) < 6;
    if (p.does === 'stand') p.goal = null;
    else if (me && p.does === 'roam' && burning() && Math.abs(p.z - 64) > 8) p.goal = [40, 64]; // He smells it
    else if (near || !p.goal) {
      if (near && p.does === 'roam' && wild() < 0.75) { p.goal = null; p.think = now + 4 + wild() * 7; }
      else for (let i = 0; i < 8; ++i) { // Somewhere with room, that nobody else is heading for
        p.goal = [x0 + wild() * (x1 - x0), z0 + wild() * (z1 - z0)];
        if (others(p).every(o => Math.hypot(o.x - p.goal[0], o.z - p.goal[1]) > 22 && !(o.goal && Math.hypot(o.goal[0] - p.goal[0], o.goal[1] - p.goal[1]) < 22))) break;
      }
      if (place.grill && p.i && wild() < 0.4 && p.goal) p.goal = [68, 25 + wild() * 60]; // To the counter
    }
    p.face = !p.goal && (me || Math.hypot(p.x - walker.x, p.z - walker.z) < 70) ? [me && !burning() && wild() < 0.4 ? 90 : walker.x, walker.z] : null;
  }
  function serve(now, dt, out) {
    owed = Math.min(owed + dt * 60, 4);
    const steps = Math.floor(owed);
    owed -= steps;
    build(now, dt);
    const n = place.n, size = 1 / place.fine, long = 64 * size;
    debt = Math.max(0, debt - Math.min(6, Math.max(2, dt * 150))); // Milliseconds a frame for simpler or finer pieces, as you walk
    let first = null; // The nearest that should look finer or simpler, and has to be made for that
    for (const [which, last] of place.chunks) {
      const at = corner(which), seen = place.seen.get(which);
      let want = wanted(which);
      if (want !== last && !seen?.hidden) {
        if (!shapes.has(`place ${which},${want}`)) { const off = Math.hypot(at[0] + long / 2 - walker.x, at[2] + long / 2 - walker.z) + (want > last ? 100 : 0); if (!first || off < first.off) first = { which, want, off }; }
        if (shapes.has(`place ${which},${want}`)) place.chunks.set(which, want); else want = last;
      }
      const mesh = shapes.get(`place ${which},${want}`) ?? shapes.get(`place ${which},${last}`);
      out.push({ mesh, seen, x: at[0], y: at[1], z: at[2], size, pivot: [0, 0, 0], way: 0, cx: at[0] + long / 2, cy: at[1] + long / 2, cz: at[2] + long / 2, r: long * 0.87 });
    }
    if (first && built() && debt <= 0) build1(`place ${first.which},${first.want}`, () => engine._vox_place_chunk(first.which, first.want)); // Shown from the next picture on
    if (shapes.has('place around1')) for (let i = -2; i <= 2; ++i) for (let j = -2; j <= 2; ++j) if (i || j) {
      const near = Math.abs(i) < 2 && Math.abs(j) < 2;
      const big = n / Math.min(128, n * place.fine);
      out.push({ mesh: shapes.get('place around' + (near ? 1 : 4)), x: i * n, y: LIFT + (place.under + 1) * size - (near ? 1 : 4) * big, z: j * n, size: big, pivot: [0, 0, 0], way: 0, cx: (i + 0.5) * n, cy: LIFT, cz: (j + 0.5) * n, r: n * 0.72 });
    }
    if (!built()) return;
    if (place.about.lively && now - passed > 0.1) { const gone = Math.min(1000, (now - passed) * 1000); passed = now; if (happens(engine._vox_pass(1, gone, walker.x * place.fine, walker.z * place.fine)) && !built()) return; }
    minds(now);
    const speed = ['x', 'z'].map(k => { const v = dt > 0 ? (walker[k] - (place.last?.[k] ?? walker[k])) / dt : 0; return Math.max(-60, Math.min(60, v)); });
    place.last = { x: walker.x, z: walker.z };
    if (steps) for (const p of people) {
      if (p.down) { engine._vox_person_order(p.i, 0, 0, 0); p.forward = p.turning = 0; continue; }
      if (!place.minds) wish(p, now);
      const turnTo = (x, z) => { const off = Math.atan2(z - p.z, x - p.x) - p.way; return off - Math.round(off / (2 * Math.PI)) * 2 * Math.PI; };
      // Whoever is where they shouldn't be wants to go back in, with their own feet
      const [a0, a1, b0, b1] = p.room, out_ = engine._vox_person_nerved(p.i) && (p.x < a0 - 2 || p.x > a1 + 2 || p.z < b0 - 3 || p.z > b1 + 3);
      if (out_ && !p.goal) p.goal = [Math.max(a0 + 8, Math.min(a1 - 8, p.x)), Math.max(b0 + 8, Math.min(b1 - 8, p.z))];
      const to = p.goal ? around(p) : p.face;
      let forward = 0, turn = 0, look = 0;
      if (to) {
        const off = turnTo(...to);
        turn = Math.abs(off) < (p.goal ? 0.05 : 0.5) ? 0 : Math.max(-0.4, Math.min(0.4, off * 1.3));
        // Whoever learned to walk takes whole steps: they are asked for all of it, and for less only close to where they go
        const all = engine._vox_person_nerved(p.i) ? WHOLE : 0.6; // See WHOLE
        if (p.goal) forward = Math.abs(off) > 1 ? 0 : all * (1 - (all > 0.6 ? 0.6 : 1) * Math.abs(turn)) * Math.cos(off) * Math.min(1, Math.hypot(p.goal[0] - p.x, p.goal[1] - p.z) / 8);
        look = Math.max(-1, Math.min(1, off));
      }
      // Nobody starts or turns all at once
      const ease = (a, b) => a + Math.max(-0.02 * steps, Math.min(0.02 * steps, b - a));
      p.forward = ease(p.forward ?? 0, forward); p.turning = ease(p.turning ?? 0, turn);
      engine._vox_person_order(p.i, p.forward, p.turning, look);
      // Back to where they may go
      const [x0, x1, z0, z1] = p.room, dx = Math.max(0, x0 - 1 - p.x) - Math.max(0, p.x - x1 - 1), dz = Math.max(0, z0 - 2 - p.z) - Math.max(0, p.z - z1 - 2);
      if ((dx || dz) && !engine._vox_person_nerved(p.i)) engine._vox_person_push(p.i, Math.max(-3, Math.min(3, dx)) * 0.02 * steps, 0, Math.max(-3, Math.min(3, dz)) * 0.02 * steps, 0, 0);
    }
    // Where gravity is weaker, everything that stands, walks and falls does so more slowly, by its square root, and is the
    // same otherwise. So people get by on any world with what they know, as long as their time goes by at that rate.
    const rate = Math.sqrt((place.about.gravity ?? 100) / 100);
    place.lives = (place.lives ?? 0) + steps * rate;
    const beats = Math.floor(place.lives);
    place.lives -= beats;
    if (beats) engine._vox_people_step(beats, walker.x, walker.feet || 0, walker.z, ...speed.map(v => v / rate), place.walks ? TALL_AS : 0);
    for (const p of people) {
      const at = engine._vox_person(p.i) >> 2, v_ = engine.HEAPF32.subarray(at, at + PARTS * 10 + 5), more = PARTS * 10;
      Object.assign(p, { x: v_[0], y: v_[1], z: v_[2], way: v_[more + 1], left: p.left + (v_[more + 2] - p.left) * 0.1, right: p.right + (v_[more + 3] - p.right) * 0.1 });
      if (v_[more] && !p.down) { p.down = 1; ++p.falls; } else if (p.down) p.down += steps; // In sixtieths of their own seconds
      if (!v_[more] && p.down) { p.took = p.down / 60; Object.assign(p, { down: 0, goal: null, think: now + 1 }); }
      if (p.down > 1800) { // Stuck somewhere: a hand up
        const [x0, x1, z0, z1] = p.room;
        engine._vox_person_place(p.i, Math.max(x0, Math.min(x1, p.x)), Math.max(z0, Math.min(z1, p.z)), p.way);
        p.helped = (p.helped ?? 0) + 1;
      }
      const style = p.style = styleOf(p), sides = style === STYLE.bits8 ? 8 : style === STYLE.bits16 ? 16 : 0;
      const slow = Math.max(pictures(Math.hypot(p.x - eye[0], p.z - eye[2])), sides === 8 ? 0.11 : sides ? 0.075 : 0);
      if (!p.shown || now - p.when > slow) {
        const all = v_.slice(0, more);
        if (p.shown) p.stir = (p.stir ?? 0) * 0.85 + 0.15 * stirring(p.shown, all, 10, PARTS, now - p.when);
        p.shown = all; p.faced = p.way; p.when = now; stirred = true;
      }
      const v = sides ? sprite(p.shown, 10, PARTS, p.faced, sides) : p.shown;
      const step = detailFor(Math.hypot(p.x - eye[0], p.z - eye[2]) / SMALL * 0.6, 4);
      const near = Math.hypot(p.x - eye[0], p.z - eye[2]) < (isPixels(p.style) ? 75 : 110) * Math.sqrt(world.zoom) && faced(p.look) ? skins(p.look) : null, tag = p.i; // Faces and fingers. Further away nobody could tell
      if (near) for (const [w, s] of near.entries()) {
        const o = s.part * 10, fine = detailFor(Math.hypot(p.x - eye[0], p.z - eye[2]) / SMALL * s.finer * 0.6, s.finer), pivot = [0, 1, 2].map(a => (v[o + 7 + a] - s.corner[a]) * s.finer);
        out.push({ mesh: soon(`skin${p.look},${w},${fine}`, () => engine._vox_person_skin_mesh(w, p.look, fine), [1, 2, 4, 8].map(f => `skin${p.look},${w},${f}`)), x: v[o], y: v[o + 1], z: v[o + 2], turn: v.subarray(o + 3, o + 7), size: SMALL / s.finer, pivot, r: 12, tag, style });
        if (w === 0) { // The head, and its eyes
          const turn = v.subarray(o + 3, o + 7), at = v.subarray(o, o + 3), e = watch(p, now, turn, at), k = SMALL / s.finer;
          for (const b of eyesOf(p.look)) {
            const l = [0, 1, 2].map(a => (b[a] - pivot[a]) * k), there = undone([-turn[0], -turn[1], -turn[2], turn[3]], l);
            watching.push({ at: there.map((x, a) => x + at[a]), size: b[3] * k, turn, gaze: e.gaze, closed: e.closed, iris: IRIS[p.look % 4], lid: LIDS[p.look % 4], tag, style });
          }
        }
      }
      for (let k = 0; k < PARTS; ++k) {
        const o = k * 10, bare = near?.some(s => s.part === k);
        if (bare) { const mesh = shape(`bare${p.look},${k}`, () => engine._vox_person_bare(k, p.look)); if (mesh) out.push({ mesh, x: v[o], y: v[o + 1], z: v[o + 2], turn: v.subarray(o + 3, o + 7), size: SMALL, pivot: [v[o + 7], v[o + 8], v[o + 9]], r: 12, tag, style }); continue; }
        out.push({ mesh: soon(`person${p.look},${k},${step}`, () => engine._vox_person_mesh(k, p.look, step), [1, 2, 4].map(f => `person${p.look},${k},${f}`)), x: v[o], y: v[o + 1], z: v[o + 2], turn: v.subarray(o + 3, o + 7), size: SMALL, pivot: [v[o + 7], v[o + 8], v[o + 9]], r: 12, tag, style });
      }
    }
    // What was hit: pieces fly and fall, and lie down as voxels of the place again
    if (place.ruin && place.solid) {
      if (steps) {
        const at = engine._vox_ruin_step(Math.min(steps, 4), walker.x, walker.feet || 0, walker.z, ...speed, place.walks ? TALL_AS : 0) >> 2, many = engine.HEAPF32[at + 1], different = engine.HEAPF32[at];
        place.ruin = engine.HEAPF32.slice(at + 2, at + 2 + many * 12);
        if (different) { const c = engine._vox_place_grow(0) >> 2, n = engine.HEAPU32[c]; place.waits = [...new Set([...engine.HEAPU32.subarray(c + 3, c + 3 + n), ...place.waits])]; changed = true; place.lampsOld = true; }
        const here = new Set(Array.from({ length: many }, (_, i) => place.ruin[i * 12]));
        for (const [name, mesh] of shapes) if (name.startsWith('ruin') && !here.has(+name.slice(4, name.indexOf(',')))) { drop(mesh); shapes.delete(name); }
        if (many) stirred = true;
      }
      const long = 1 / place.fine;
      for (let i = 0; i < place.ruin.length; i += 12) {
        const v = place.ruin.subarray(i, i + 12), size = 1 << v[11], step = detailFor(Math.hypot(v[1] - eye[0], v[3] - eye[2]) * place.fine, 8);
        for (let z = 0; z < size; z += 128) for (let y = 0; y < size; y += 128) for (let x = 0; x < size; x += 128)
          out.push({ mesh: shape(`ruin${v[0]},${x},${y},${z},${step}`, () => engine._vox_ruin_mesh(v[0], x, y, z, step)), x: v[1], y: v[2], z: v[3], turn: v.subarray(4, 8), size: long, pivot: [v[8] / long - x, v[9] / long - y, v[10] / long - z], r: size * long });
      }
    }
    // A model that was let go: its pieces fall, and its joints hold or don't
    const b = place.build;
    if (b && place.solid) {
      if (!b.parts) letGo();
      if (b.motion?.learned && b.parts.length) { if (steps) byItself(b, steps, speed); }
      else if (b.motion && b.parts.length) perform(b, dt);
      else if (steps && b.parts.length) {
        const many = b.parts.length, at = engine._vox_build_step(steps, walker.x, walker.feet || 0, walker.z, ...speed, place.walks ? TALL_AS : 0) >> 2, all = engine.HEAPF32.slice(at, at + many * 10 + b.links.length);
        b.parts.forEach((p, i) => { p.v = all.subarray(i * 10, i * 10 + 10); [p.x, p.y, p.z] = p.v; });
        b.pulls = b.pulls.map((was, i) => { const v = all[many * 10 + i]; return v < 0 ? -1 : Math.max(v, was * 0.97); }); // Slowly down, or it can't be read
        stirred = true;
      }
      const style = modelStyle(), sides = style === STYLE.bits8 ? 8 : style === STYLE.bits16 ? 16 : 0;
      if (b.parts[0]?.v && !(now - b.when < (sides === 8 ? 0.11 : sides ? 0.075 : 0))) {
        const all = new Float32Array(b.parts.flatMap(p => [...p.v.subarray(0, 10)]));
        if (b.shown?.length === all.length) b.stir = (b.stir ?? 0) * 0.85 + 0.15 * stirring(b.shown, all, 10, b.parts.length, now - b.when);
        b.shown = all; b.when = now;
      }
      const posed = b.shown?.length === b.parts.length * 10 ? sides && b.motion ? sprite(b.shown, 10, b.parts.length, (([x, y, z, w]) => Math.atan2(2 * (x * z - w * y), 1 - 2 * (y * y + z * z)))(b.shown.subarray(3, 7)), sides) : b.shown : null;
      for (const [i, q] of b.parts.entries()) if (q.v && posed) { // Small voxels go first: from a little further away they are drawn as larger ones
        const p = { i: q.i, cubes: q.cubes, x: posed[i * 10], y: posed[i * 10 + 1], z: posed[i * 10 + 2], v: posed.subarray(i * 10, i * 10 + 10) };
        const most = 4 << (b.fine ?? 0), step = detailFor(Math.hypot(p.x - eye[0], p.z - eye[2]) / b.size, most), k = b.size;
        for (const [x, y, z] of p.cubes) out.push({ mesh: shape(`build${p.i},${x},${y},${z},${step}`, () => engine._vox_piece_mesh(b.motion ? 1 : 0, p.i, x, y, z, step)), x: p.x, y: p.y, z: p.z, turn: p.v.subarray(3, 7), size: k, pivot: [p.v[7] / k - x, p.v[8] / k - y, p.v[9] / k - z], r: (1 << b.levels) * b.size, tag: 12, style });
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
      out.push({ mesh: shape(`patty${done(p.down)},${done(p.up)}`, () => engine._vox_patty_mesh(done(p.down), done(p.up))), x: p.x, y: p.y + high, z: p.z, turn: [0, 0, Math.sin(spin / 2), Math.cos(spin / 2)], size: 1, pivot: [3.5, 1, 3.5], r: 6, tag: 13 });
    }
  }

  function letGo() { // Or lift it up and let it go again
    const b = place.build;
    const usual = b.levels - (b.fine ?? 0);
    b.size = 32 / Math.max(32, 1 << usual) * (usual > 6 ? 1.5 : 1) / (1 << (b.fine ?? 0));
    for (const [name, mesh] of shapes) if (name.startsWith('build')) { drop(mesh); shapes.delete(name); }
    const n = b.motion ? engine._vox_pieces_count() : engine._vox_build(b.size, place.n / 2, place.n / 2, 5);
    b.parts = Array.from({ length: n }, (_, i) => ({ i, x: place.n / 2, y: LIFT + 10, z: place.n / 2 }));
    for (const p of b.parts) { const at = engine._vox_piece_cubes(b.motion ? 1 : 0, p.i) >> 2, many = engine.HEAP32[at]; p.cubes = Array.from({ length: many }, (_, i) => Array.from(engine.HEAP32.subarray(at + 1 + i * 3, at + 4 + i * 3))); }
    b.pulls = b.links.map(() => 0);
    changed = true;
  }
  // Whoever is far away gets fewer pictures a second, down to 8, as in an old game
  const pictures = far => world.motion === 'held' ? 0.125 : far < 70 ? 0 : far < 130 ? 1 / 16 : 0.125;
  function perform(b, dt) { // It follows a motion. If that goes somewhere, it goes round and round.
    const m = b.motion, middle = place.n / 2, wide = place.n * 0.22, moving = Math.hypot(m.go, m.side), fast = moving / 100 * engine._vox_puppet_hips() * b.size * m.speed;
    m.time = (m.time ?? 0) + dt * m.speed;
    if (!m.loops && m.time > m.seconds + 1) m.time = 0;
    m.round = (m.round ?? Math.PI) + (moving ? fast * dt / wide : 0);
    if (m.turns) m.spun = (m.spun ?? 0) + dt * m.speed * m.turns * Math.PI / 180;
    if (m.placed) { // Among houses it finds its way round them
      if (m.x === undefined) { engine._vox_field_use(engine._vox_field_make(b.size) ? 1 : 0); const at = engine._vox_field_start(walker.x + Math.cos(walker.turn) * 60, walker.z + Math.sin(walker.turn) * 60, 0) >> 2; [m.x, m.z, m.way] = engine.HEAPF32.slice(at, at + 3); }
      if (moving) { m.way += engine._vox_field_avoid(m.x, m.z, m.way) * 1.6 * Math.min(dt, 0.1); m.x += Math.cos(m.way) * fast * dt; m.z += Math.sin(m.way) * fast * dt; }
    } else if (m.x === undefined) { engine._vox_field_use(0); m.x = 0; }
    const x = m.placed ? m.x : middle + (moving ? Math.cos(m.round) * wide : 0), z = m.placed ? m.z : middle + (moving ? Math.sin(m.round) * wide : 0), way = (m.placed ? m.way - (moving ? Math.atan2(m.side, m.go) : 0) : moving ? m.round + Math.PI / 2 - Math.atan2(m.side, m.go) : Math.PI) + (m.spun ?? 0);
    const at = engine._vox_motion_step(m.time, b.size, x, z, way) >> 2, all = engine.HEAPF32.slice(at, at + b.parts.length * 10);
    b.parts.forEach((p, i) => { p.v = all.subarray(i * 10, i * 10 + 10); [p.x, p.y, p.z] = p.v; });
    stirred = true;
  }
  function byItself(b, steps, speed) { // It has weight, and does what it learned. If it falls, it gets another try.
    const m = b.motion, moves = Math.hypot(m.go, m.side), aside = moves ? Math.atan2(m.side, m.go) : 0, middle = place.n / 2, wide = place.n * 0.26, put = (x, z, way) => { engine._vox_follow_place(x, z, way, 0, b.size, 1); m.way = way; m.fell = 0; };
    if (m.placed) { // In a world that wasn't made for this one: it starts where there is room, and turns away from walls
      if (m.way === undefined) { engine._vox_field_use(engine._vox_field_make(b.size) ? 1 : 0); m.start = (x, z, again) => { const at = engine._vox_field_start(x, z, again) >> 2, [sx, sz, way] = engine.HEAPF32.slice(at, at + 3); put(sx, sz, way - aside); }; m.start(walker.x + Math.cos(walker.turn) * 60, walker.z + Math.sin(walker.turn) * 60, 0); }
      else if (m.fell > 130) m.start(b.parts[0].x, b.parts[0].z, 1);
      else if (!m.fell) m.way += steps * (0.02 * engine._vox_follow_avoid() + (m.turns ?? 0) / 60 * Math.PI / 180);
    } else {
    if (m.way === undefined) engine._vox_field_use(0);
    if (m.way === undefined) { const a = Math.atan2(walker.z - middle, walker.x - middle) + 0.9; moves ? put(middle + Math.cos(a) * wide, middle + Math.sin(a) * wide, a + Math.PI / 2 - aside) : put(middle, middle, Math.PI - aside); } // Past whoever watches, and not into them
    const { x, z } = b.parts[0], far = Math.hypot(x - middle, z - middle), round = Math.atan2(z - middle, x - middle);
    if (m.recorded && !moves && far > place.n * 0.42) put(middle, middle, m.way);
    if (m.fell > 130) put(far > wide * 1.8 ? middle : x, far > wide * 1.8 ? middle : z, m.way);
    if (m.turns && !m.fell) m.way += steps / 60 * m.turns * Math.PI / 180;
    if (moves && !m.fell && m.told) m.way = round - aside + Math.PI / 2 + Math.max(-0.9, Math.min(0.9, (far - wide) / wide * 1.2));
    m.told = true;
    }
    m.steps = Math.min(m.steps ?? 0, 1) + Math.min(steps, 4) * (m.placed ? engine._vox_field_tempo() : 1);
    const some = Math.floor(m.steps);
    m.steps -= some;
    const at = engine._vox_follow_step(some, b.size, m.way, walker.x, walker.feet || 0, walker.z, ...speed, place.walks ? TALL_AS : 0) >> 2, many = b.parts.length * 10, all = engine.HEAPF32.slice(at + 2, at + 2 + many);
    if (engine.HEAPF32[at]) m.fell += steps;
    b.parts.forEach((p, i) => { p.v = all.subarray(i * 10, i * 10 + 10); [p.x, p.y, p.z] = p.v; });
    if ((moves || m.recorded) && performance.now() - (world.looked ?? -1e9) > 4000 && !push.x && !push.y && !held.size) { // The eyes follow whoever walks, unless they are looking at something else
      const to = Math.atan2(b.parts[0].z - walker.z, b.parts[0].x - walker.x), off = to - walker.turn;
      walker.turn += (off - Math.round(off / (2 * Math.PI)) * 2 * Math.PI) * Math.min(1, steps * 0.05);
    }
    stirred = true;
  }
  function nudge(p, x, z) { if (place.build.motion?.learned) return engine._vox_follow_push(x * 26, z * 26); if (place.build.motion) return; engine._vox_build_push(p.i, x * 45, 12, z * 45); }
  // How big a thing's blocks may be: 1, 2, 4 or 8 voxels. Natural keeps them about as small as
  // the eye can pick out on a phone. Blocky lets them be seen, like an old game.
  function detailFor(far, most, now) {
    const across = (isPixels(world.style) && present.size < 2 ? styleRows(world.style) * (indoors ? 1.5 : 1.7) : canvas.clientHeight) / 2 / tall / Math.max(far, 1); // One voxel, in screen units
    let step = 1;
    while (step < most && step * 2 * across < (world.detail === 'blocky' ? 6 : 2.4 * (indoors ? Math.min(coarse, 1.3) : coarse)) * (now > step ? 1.1 : 1)) step *= 2;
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
    if (!place.solid) { going(0, dt); return; } // Nowhere to go yet
    const [dx, dz] = going(38 * dt, dt), feet = walker.feet ?? LIFT, at = engine._vox_ground(walker.x, walker.z, feet);
    walker.feet = at;
    const free = (x, z) => {
      if (x <= 3 || z <= 3 || x >= place.n - 3 || z >= place.n - 3) return false;
      const here = engine._vox_ground(x, z, at); // The step up is from there to here, and here is what the shoulders have to clear
      return here > LIFT && here - at < 3.6 && [[-3, -3], [3, -3], [-3, 3], [3, 3]].every(([i, j]) => { const y = engine._vox_ground(x + i, z + j, here); return y > LIFT && y - here < 3.6; });
    };
    const stuck = !free(walker.x, walker.z), inside = v => Math.max(3, Math.min(place.n - 3, v));
    if (dx && (stuck || free(walker.x + dx, walker.z))) walker.x = inside(walker.x + dx);
    if (dz && (stuck || free(walker.x, walker.z + dz))) walker.z = inside(walker.z + dz);
    walker.y += (engine._vox_ground(walker.x, walker.z, at) + TALL_AS - walker.y) * (1 - Math.exp(-dt * 9));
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
      if (far > fogNow()[0] + t.half) continue;
      const step = Math.min(detailFor(Math.max(1, far - t.half), 2), t.half); // Any coarser and small colours are lost
      list.push({ mesh: shape(`own${t.id},${step}`, () => meshOwn(t, step)), x: t.x, y: t.y, z: t.z, size: 1, pivot: [t.half, 0, t.half], way: t.way, cx: t.x, cy: t.y + t.half, cz: t.z, r: t.half * 1.75 });
    }
    return list;
  }
  let triangles = 0, rows = 0; // rows: how many the picture has
  const gridOf = s => present.size > 1 && isPixels(s) ? rows / styleRows(s) : 1;
  function drawAll(at, list, planes, all) {
    for (const o of list) {
      if (!all && o.seen?.hidden) continue;
      if (!o.mesh.rectangles || !sees(planes, o.cx ?? o.x, o.cy ?? o.y + 5, o.cz ?? o.z, o.r)) continue;
      gl.uniform4f(at.place, o.x, o.y, o.z, o.size);
      gl.uniform3f(at.pivot, ...o.pivot);
      if (o.turn) gl.uniform4f(at.turn, ...o.turn); else gl.uniform4f(at.turn, 0, -Math.sin(o.way / 2), 0, Math.cos(o.way / 2));
      gl.uniform2f(at.stretch, 1 / Math.sqrt(o.tall ?? 1), o.tall ?? 1);
      if (at.solid) gl.uniform1f(at.solid, o.solid ?? (o.tag === undefined ? 1 : (o.tag % 14 + 1) * 8 / 255));
      if (at.dot_) gl.uniform1f(at.dot_, o.dot ?? 0);
      gl.uniform1i(at.style, o.style ?? world.style);
      gl.uniform1f(at.still, o.turn || o.tag !== undefined ? 0 : 1);
      if (at.grid) gl.uniform1f(at.grid, gridOf(o.style ?? world.style));
      gl.bindVertexArray(o.mesh.vao);
      gl.drawElements(gl.TRIANGLES, o.mesh.rectangles * 6, gl.UNSIGNED_INT, 0);
      triangles += o.mesh.rectangles * 2;
    }
  }

  // Most of a town is behind the rest of it. After a picture is drawn, the graphics chip is asked,
  // for some pieces, whether any of the box around them could be seen in it. If not, they are left
  // out of the next pictures, until the answer changes. The answer comes a picture or two later.
  let turnOf = 0;
  function peek(camera, planes) {
    ++turnOf;
    gl.useProgram(boxes.p);
    gl.uniformMatrix4fv(boxes.at.camera, false, camera);
    gl.bindVertexArray(empty);
    gl.colorMask(false, false, false, false); gl.depthMask(false); gl.disable(gl.CULL_FACE);
    const long = 64 / place.fine, wide = long + 1.5;
    for (const [which, q] of place.seen) {
      if (q.asked) {
        if (!gl.getQueryParameter(q.query, gl.QUERY_RESULT_AVAILABLE)) continue;
        q.hidden = !gl.getQueryParameter(q.query, gl.QUERY_RESULT); q.asked = false;
      }
      const [x, y, z] = q.at;
      if (!sees(planes, x + long / 2, y + long / 2, z + long / 2, long * 0.87)) { q.hidden = false; continue; } // It may be there at once when you turn
      if (eye[0] > x - 4 && eye[0] < x + long + 4 && eye[1] > y - 4 && eye[1] < y + long + 4 && eye[2] > z - 4 && eye[2] < z + long + 4) { q.hidden = false; continue; } // In it
      if (!q.hidden && (turnOf + which) % 6) continue; // What is seen is asked about less often than what is hidden
      q.query ??= gl.createQuery();
      gl.uniform4f(boxes.at.box, x - 0.75, y - 0.75, z - 0.75, wide);
      gl.beginQuery(gl.ANY_SAMPLES_PASSED_CONSERVATIVE, q.query);
      gl.drawArrays(gl.TRIANGLES, 0, 36);
      gl.endQuery(gl.ANY_SAMPLES_PASSED_CONSERVATIVE);
      q.asked = true;
    }
    gl.colorMask(true, true, true, true); gl.depthMask(true); gl.enable(gl.CULL_FACE);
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
    drawAll(casting.at, list, sides(shade.matrix), true);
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

  let lantern = 0;
  let sharp = 1, coarse = 1, tall = 0.6; // tall is the tangent of half the view, up and down
  // What everybody is after and what they feel, over their heads. Only what they really go by is shown.
  // What they are after can lie on top of something else: around a corner first, and then on to the water.
  const FEELS = [['thirst', 'のど', 'thirst', '#3b82c4'], ['lonely', 'さびしい', 'lonely', '#c2477f'], ['bored', 'たいくつ', 'bored', '#8a6d1f'], ['sore', '痛い', 'pain', '#c0392b']];
  function after(p) {
    if (p.down) return [['起きあがる', 'get up'], ...after({ ...p, down: 0 })];
    const wants = { water: ['水', 'water'], someone: ['だれか', 'someone'], place: ['あちら', 'somewhere new'] }[p.wants] ?? null, here = !p.goal;
    const aim = p.does === 'stand' ? ['立っている', 'stand'] : place.minds ? !wants ? ['休む', 'rest'] : here ? { water: ['飲む', 'drink'], someone: ['いっしょにいる', 'keep company'], place: ['ながめる', 'look around'] }[p.wants] : [`${wants[0]}へ行く`, `go to ${wants[1]}`] : here ? ['休む', 'rest'] : ['歩く', 'walk over'];
    const way = q => Math.atan2(q[1] - p.z, q[0] - p.x), off = p.goal && p.via ? Math.abs(Math.sin((way(p.via) - way(p.goal)) / 2)) : 0;
    return off > 0.2 ? [['回り道', 'go around'], aim] : [aim]; // Only where that is another way than straight there
  }
  let board = null;
  function tags(camera) {
    const on = world.tags && indoors && people.length;
    if (!on) { if (board) board.hidden = true; return; }
    if (!board) { board = Object.assign(document.createElement('div'), { id: 'tags' }); board.setAttribute('aria-hidden', 'true'); canvas.after(board); }
    board.hidden = false;
    while (board.children.length > people.length) board.lastChild.remove();
    while (board.children.length < people.length) board.append(document.createElement('div'));
    const wide = canvas.clientWidth, high = canvas.clientHeight;
    people.forEach((p, i) => {
      const at = engine._vox_person(p.i) >> 2, tag = board.children[i], [x, y, z] = [engine.HEAPF32[at + 20], engine.HEAPF32[at + 21] + 7, engine.HEAPF32[at + 22]];
      const [u, v, , far] = [0, 1, 2, 3].map(k => camera[k] * x + camera[4 + k] * y + camera[8 + k] * z + camera[12 + k]);
      const seen = far > 4 && far < 220 && Math.abs(u) < far * 1.1 && Math.abs(v) < far * 1.2;
      tag.hidden = !seen;
      if (!seen) return;
      const e = world.english ? 1 : 0, feels = FEELS.map(f => [f, p[f[0]] ?? 0]).filter(f => f[1] > 0.12).sort((a, b) => b[1] - a[1]);
      const text = after(p).map((a, k) => `<${k ? 'i' : 'b'}>${a[e]}</${k ? 'i' : 'b'}>`).join('') + feels.map(([f, much]) => `<span>${f[1 + e]}<u><s style="width:${Math.round(Math.min(1, much) * 10) * 10}%;background:${f[3]}"></s></u></span>`).join('');
      if (tag.said !== text) tag.innerHTML = tag.said = text;
      tag.style.transform = `translate(${((u / far + 1) / 2 * wide).toFixed(1)}px,${((1 - v / far) / 2 * high).toFixed(1)}px) translate(-50%,-100%) scale(${Math.max(0.62, Math.min(1, 75 / far)).toFixed(2)})`;
      tag.style.zIndex = Math.round(1000 - far);
    });
  }
  function paint(now, list, castNow, blurs) {
    const light = lightNow(), fog = fogNow(), pure = present.size < 2 && isPixels(world.style), ink = present.size > 1 || world.style > 1; // pure: nothing but large pixels
    const scale = Math.min(devicePixelRatio || 1, 2) * (pure ? 1 : sharp);
    let w = Math.max(1, Math.round(canvas.clientWidth * scale)), h = Math.max(1, Math.round(canvas.clientHeight * scale));
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    if (castNow) drawShadows(list, light);

    const ty = 0.6 / Math.min(1, w / h * 1.15) / world.zoom, tx = ty * w / h, near = 0.8, far = fog[0] * 1.35 + 60;
    const c = Math.cos(walker.tilt), s = Math.sin(walker.tilt), a = Math.cos(walker.turn), b = Math.sin(walker.turn);
    const on = [a * c, s, b * c], right = [-b, 0, a], up = cross(right, on);
    const camera = times(new Float32Array([1 / tx, 0, 0, 0, 0, 1 / ty, 0, 0, 0, 0, -(far + near) / (far - near), -1, 0, 0, -2 * far * near / (far - near), 0]), looking(eye, right, up, on.map(v => -v)));

    tags(camera);
    tall = ty * world.zoom; // The telescope is for looking closer at what is there
    const W = w, H = h;
    if (pure) {
      const long = Math.max(w, h), k = Math.min(1, styleRows(world.style) / (h > w ? long : long * 0.62));
      w = Math.max(1, Math.round(w * k)); h = Math.max(1, Math.round(h * k));
    }
    if (pure || ink) gl.bindFramebuffer(gl.FRAMEBUFFER, smallPicture(w, h).frame);
    rows = Math.max(w, h) / (h > w ? 1 : 1 / 0.62);
    gl.viewport(0, 0, w, h);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    triangles = 0;
    let lamp = light.lamp;
    if (indoors && place.walks) { // Under a roof they carry a light
      lantern += ((engine._vox_place_roof(eye[0], eye[1] - LIFT, eye[2]) ? 1 : 0) - lantern) * 0.08;
      const l = [0.85, 0.68, 0.48, 85];
      lamp = light.lamp.map((v, i) => i < 3 ? Math.max(v, l[i] * lantern) : Math.max(v, lantern > 0.02 ? l[3] : v));
    }
    // The lamps that matter most from here. They come on one after the other as it gets dark, and flames are never quite still
    const burn = [];
    if (indoors && place.solid && (light.dark ?? 0) > 0.12) {
      if (!place.lamps || place.lampsOld) {
        const at = engine._vox_place_lamps(LIFT) >> 2, many = engine.HEAPF32[at];
        place.lamps = Array.from({ length: many }, (_, i) => { const v = engine.HEAPF32.slice(at + 1 + i * 9, at + 10 + i * 9); return { at: v.slice(0, 3), glow: v.slice(3, 6), reach: v[6], flame: v[7] > 0, on: v[8] > 0, warm: place.lamps?.[i]?.warm ?? 0, late: 0.14 + 0.16 * ((i * 0.618) % 1), i }; });
        place.lampsOld = false;
      }
      for (const l of place.lamps) {
        l.warm += ((l.on && light.dark > l.late ? 1 : 0) - l.warm) * (l.flame ? 0.05 : 0.35);
        if (l.warm < 0.02) continue;
        const x = l.at[0] - eye[0], y = l.at[1] - eye[1], z = l.at[2] - eye[2], far = Math.hypot(x, y, z), ahead = x * on[0] + y * on[1] + z * on[2];
        if (far > fog[0] || ahead < -l.reach) continue;
        const t = now + l.i * 7.3, live = l.warm * (l.flame ? 0.90 + 0.06 * Math.sin(t * 7.1) * Math.sin(t * 2.3) + 0.05 * Math.sin(t * 13.7 + Math.sin(t * 3.1) * 2) : 1);
        burn.push({ l, live, cost: far - l.reach * 1.5 });
      }
      burn.sort((p, q) => p.cost - q.cost);
      burn.length = Math.min(burn.length, 10);
    }
    const lampsAt = burn.flatMap(b => [...b.l.at, b.l.reach]), glowsAt = burn.flatMap(b => [...b.l.glow].map(v => v * v * 2.6 * b.live));
    const lights = of => { // All that decides how something looks
      gl.useProgram(of.p);
      air(of.at, light, fog);
      gl.uniformMatrix4fv(of.at.camera, false, camera);
      gl.uniformMatrix4fv(of.at.fromSun, false, shade.matrix);
      gl.uniform4f(of.at.shade, shade.x, shade.z, REACH, 1);
      gl.uniform3fv(of.at.palette, PALETTE);
      gl.uniform4f(of.at.lamp, ...lamp);
      gl.uniform3f(of.at.dim, ...light.dim);
      gl.uniform4f(of.at.tint, ...light.filter);
      gl.uniform2f(of.at.dark, light.dark ?? 0, light.dark === null ? 0 : 1);
      gl.uniform1i(of.at.shadows, 0);
      gl.uniform1i(of.at.burning, burn.length);
      if (burn.length) { gl.uniform4fv(of.at.lamps, lampsAt); gl.uniform3fv(of.at.glows, glowsAt); }
      gl.uniform2f(of.at.clouds, now % 100000 * 0.022, (indoors && !place.walks ? 0 : 1 - (light.dark ?? 0)));
      gl.uniform1f(of.at.grow, 0.0007 / world.zoom);
    };
    lights(scene);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, shadowMap);
    // Nearest first, so that what they hide costs nothing
    list.sort((p, q) => Math.hypot((p.cx ?? p.x) - eye[0], (p.cz ?? p.z) - eye[2]) - Math.hypot((q.cx ?? q.x) - eye[0], (q.cz ?? q.z) - eye[2]));
    drawAll(scene.at, list, sides(camera));
    if (watching.length) {
      lights(ball);
      gl.bindVertexArray(empty);
      gl.disable(gl.CULL_FACE);
      for (const e of watching) {
        gl.uniform4f(ball.at.ball, ...e.at, e.size);
        gl.uniform4f(ball.at.head, ...e.turn);
        gl.uniform4f(ball.at.blind, ...e.lid, e.closed);
        gl.uniform3f(ball.at.gaze, ...e.gaze);
        gl.uniform3f(ball.at.iris, ...e.iris);
        gl.uniform1i(ball.at.style, e.style ?? world.style);
        gl.uniform1f(ball.at.grid, gridOf(e.style ?? world.style));
        gl.uniform1f(ball.at.solid, (e.tag % 14 + 1) * 8 / 255);
        gl.drawArrays(gl.TRIANGLE_FAN, 0, 4);
      }
      gl.enable(gl.CULL_FACE);
      watching.length = 0;
    }
    if (indoors && place.walks && place.solid) peek(camera, sides(camera));

    gl.bindVertexArray(empty);
    gl.depthFunc(gl.LEQUAL);
    gl.useProgram(sky.p);
    air(sky.at, light, fog);
    gl.uniform4f(sky.at.lens, tx, ty, c, s);
    gl.uniform2f(sky.at.turn, a, b);
    gl.uniform1f(sky.at.drift, now % 10000);
    gl.uniform1i(sky.at.style, world.style);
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
    if (ink) {
      const styles = new Int32Array(16).fill(world.style), stirs = new Float32Array(16);
      if (indoors) for (const p of people) { const i = p.i % 14 + 1; styles[i] = styleOf(p); stirs[i] = Math.max(stirs[i], p.stir ?? 0); }
      if (indoors && place.build) { styles[13] = modelStyle(); stirs[13] = place.build.stir ?? 0; }
      gl.disable(gl.DEPTH_TEST);
      gl.bindVertexArray(empty);
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, W, H);
      gl.useProgram(inked.p);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, small.color);
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, small.depth);
      gl.uniform1i(inked.at.picture, 0); gl.uniform1i(inked.at.depth, 1);
      gl.uniform4f(inked.at.size, w, h, W, H);
      gl.uniform3f(inked.at.range, near, far, h / 2 / ty);
      gl.uniform1f(inked.at.beat, Math.floor(now * 8) % 97);
      gl.uniform1f(inked.at.reach, 150);
      gl.uniform1iv(inked.at.styles, styles); gl.uniform1fv(inked.at.stirs, stirs);
      gl.uniform3f(inked.at.blocks, ...[1, 2, 3].map(s => pure ? +(s === world.style) : present.has(s) ? Math.max(1, rows / styleRows(s)) : 0));
      gl.uniform3fv(inked.at.colors, STYLE_COLORS);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.activeTexture(gl.TEXTURE0);
      gl.enable(gl.DEPTH_TEST);
    } else if (pure) {
      gl.disable(gl.DEPTH_TEST);
      gl.bindVertexArray(empty);
      gl.bindFramebuffer(gl.FRAMEBUFFER, small.after);
      gl.useProgram(moody.p);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, small.color);
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, small.depth);
      gl.uniform1i(moody.at.picture, 0); gl.uniform1i(moody.at.depth, 1);
      gl.uniform4f(moody.at.size, w, h, h / 2 / ty, 0);
      gl.uniform2f(moody.at.range, near, far);
      gl.uniform4f(moody.at.mood, 0.62, 0.14, 0.32, 0);
      gl.uniform3f(moody.at.shadeTo, 0.58, 0.37, 0.58);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, W, H);
      gl.useProgram(retro.p);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, small.moody);
      gl.uniform1i(retro.at.picture, 0); gl.uniform1i(retro.at.depth, 1);
      gl.uniform4f(retro.at.size, w, h, W, H);
      gl.uniform2f(retro.at.range, near, far);
      gl.uniform4f(retro.at.rim, ...[0.10, 0.05, 0.13, 0.3]);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.activeTexture(gl.TEXTURE0);
      gl.enable(gl.DEPTH_TEST);
    }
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
    restyle();
    const now = stamp / 1000, list = gather(), blurs = [];
    if (indoors) serve(now, Math.min(gap, 100) / 1000, list);
    else {
      live(now, list, blurs);
      balance(now, Math.min(gap, 100) / 1000, list);
    }
    // Shadows are only drawn again when something has moved, and at most on every other frame
    const wx = eye[0] + Math.cos(walker.turn) * REACH * 0.62, wz = eye[2] + Math.sin(walker.turn) * REACH * 0.62;
    odd = !odd;
    if (indoors && place.about.day && place.solid) place.clock = (place.clock + Math.min(gap, 1000) / 1000 * 1440 / place.about.day) % 1440;
    const sun = lightNow().sun, turned = Math.hypot(...sun.map((v, i) => v - (shade.sun?.[i] ?? 9))) > 0.012;
    if (turned) shade.sun = [...sun];
    const cast = changed || turned || shade.light !== world.light || Math.hypot(wx - shade.x, wz - shade.z) > 14 || (stirred && odd);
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
    style: STYLE.pixels, styles: {}, each: false, light: 'day', fog: 'far', motion: 'glide', detail: 'natural', zoom: 1, lost: false, walker, held, push, creatures, measure, legs, people, shove, poke, hurl, pressed, pointed, change, happened: null,
    patty() { const p = patties.reduce((a, b) => a.down + a.up > b.down + b.up ? a : b); p.down = p.up = p.flip = 0; }, // The oldest makes way for a fresh one
    load(l, load) { l.load = load; engine._vox_walker_load(l.i, load); },
    leap(l) { engine._vox_walker_jump(l.i); },
    info: () => ({ pieces: engine._vox_land_pieces(), kilobytes: Math.round(engine._vox_land_bytes() / 1024), heap: engine.HEAPU8.length >> 20 }),
    again() { open(place.text); }, // From another seed
    get place() { return indoors ? place : null; },
    start(rules, made, text, let_) { // let_: a model to let go there, whose pieces and joints the engine has
      if (text) { open(text); if (let_) place.build = { ...let_, parts: null, pulls: let_.links.map(() => 0) }; }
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
    letGo() { if (place?.build?.parts) letGo(); },
    follow(motion) { const b = place?.build; if (b) { const { time, round } = b.motion ?? {}; const was = !!b.motion; b.motion = motion && { speed: 1, time, round, ...motion }; if (was !== !!motion) letGo(); } },
    nudge() { const all = place?.build?.parts; if (all?.length) { const p = all[Math.floor(Math.random() * all.length)], a = walker.turn + (Math.random() - 0.5); nudge(p, Math.cos(a), Math.sin(a)); } },
    stop() { cancelAnimationFrame(running); running = 0; held.clear(); push.x = push.y = 0; },
    home() { world.zoom = 1; if (indoors) return; Object.assign(walker, { x: 106, z: 106, turn: Math.PI * 1.25, tilt: -0.06 }); walker.y = engine._vox_land_height(106, 106) + EYE; walk(0); }
  };
  canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); world.lost = true; });
  canvas.addEventListener('webglcontextrestored', () => { world.lost = false; pieces.clear(); shapes.clear(); faces.clear(); setUp(); if (indoors) open(place.text); changed = true; });
  setUp();
  return world;
}
