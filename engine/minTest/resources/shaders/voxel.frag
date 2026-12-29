#version 450
// Follows a ray through a VoxDag. See Voxigen/include/VoxDag.hpp for the layout.
precision highp float;
precision highp int;

layout(set = 0, binding = 0, std430) readonly buffer World { uint words[]; };
layout(push_constant) uniform Push {
    vec2 screen;
    float angle;
    uint levels;
} pc;
layout(location = 0) out vec4 outColor;

const uint LEAF_BIT = 0x80000000u;
// Linear colours, in the order of voxigen::CakeMaterial. The screen converts them to sRGB.
const vec3 palette[12] = vec3[12](
    vec3(0.000, 0.000, 0.000),
    vec3(0.891, 0.405, 0.040),
    vec3(1.000, 0.680, 0.148),
    vec3(0.488, 0.033, 0.101),
    vec3(0.875, 0.128, 0.198),
    vec3(0.005, 0.148, 0.205),
    vec3(0.046, 0.476, 0.442),
    vec3(1.000, 0.883, 0.828),
    vec3(1.000, 0.405, 0.536),
    vec3(0.812, 0.037, 0.076),
    vec3(0.632, 0.723, 0.875),
    vec3(1.000, 1.000, 1.000));

// Finds what fills this voxel, and the size of the cube it belongs to.
uint lookup(ivec3 cell, out int cubeSize) {
    uint ref = words[0];
    cubeSize = 1 << pc.levels;
    while (ref != 0u && (ref & LEAF_BIT) == 0u && cubeSize > 1) {
        cubeSize >>= 1;
        ivec3 side = (cell / cubeSize) & 1;
        ref = words[ref * 8u + uint(side.x | (side.y << 1) | (side.z << 2))];
    }
    return ref;
}

void main() {
    float size = float(1 << pc.levels);
    vec2 uv = (gl_FragCoord.xy * 2.0 - pc.screen) / min(pc.screen.x, pc.screen.y);

    // The camera circles the world and looks slightly down at it.
    vec3 target = vec3(0.5, 0.22, 0.5) * size;
    vec3 eye = target + vec3(cos(pc.angle) * 1.45, 0.95, sin(pc.angle) * 1.45) * size;
    vec3 forward = normalize(target - eye);
    vec3 right = normalize(cross(forward, vec3(0.0, 1.0, 0.0)));
    vec3 up = cross(right, forward);
    vec3 dir = normalize(forward * 1.9 + right * uv.x - up * uv.y);
    dir = mix(dir, vec3(1e-5), lessThan(abs(dir), vec3(1e-5)));

    vec3 color = vec3(0.812, 0.871, 0.716); // The calculator's screen

    vec3 inv = 1.0 / dir;
    vec3 t0 = (vec3(0.0) - eye) * inv;
    vec3 t1 = (vec3(size) - eye) * inv;
    vec3 enter = min(t0, t1);
    vec3 leave = max(t0, t1);
    float t = max(max(enter.x, enter.y), max(enter.z, 0.0));
    float end = min(leave.x, min(leave.y, leave.z));
    vec3 normal = vec3(0.0);
    if (t == enter.x) normal.x = -sign(dir.x);
    else if (t == enter.y) normal.y = -sign(dir.y);
    else normal.z = -sign(dir.z);

    ivec3 limit = ivec3((1 << pc.levels) - 1);
    ivec3 cell = clamp(ivec3(floor(eye + dir * t - normal * 0.5)), ivec3(0), limit);
    for (int i = 0; i < 256 && t < end; ++i) {
        int cubeSize;
        uint ref = lookup(cell, cubeSize);
        if (ref != 0u) {
            vec3 light = normalize(vec3(0.5, 0.9, 0.3));
            float shade = 0.45 + 0.70 * max(dot(normal, light), 0.0) + 0.12 * abs(normal.x);
            color = palette[min(ref & ~LEAF_BIT, 11u)] * shade;
            break;
        }
        // Skip the whole empty cube, then step into the cell on the far side.
        vec3 low = vec3((cell / cubeSize) * cubeSize);
        vec3 far = low + mix(vec3(0.0), vec3(float(cubeSize)), greaterThan(dir, vec3(0.0)));
        vec3 exits = (far - eye) * inv;
        t = min(exits.x, min(exits.y, exits.z));
        vec3 pos = eye + dir * t;
        // Keep the other two axes inside the cube we just crossed, despite rounding.
        ivec3 next = clamp(ivec3(floor(pos)), ivec3(low), ivec3(low) + cubeSize - 1);
        normal = vec3(0.0);
        if (t == exits.x) { next.x = dir.x > 0.0 ? int(far.x) : int(far.x) - 1; normal.x = -sign(dir.x); }
        else if (t == exits.y) { next.y = dir.y > 0.0 ? int(far.y) : int(far.y) - 1; normal.y = -sign(dir.y); }
        else { next.z = dir.z > 0.0 ? int(far.z) : int(far.z) - 1; normal.z = -sign(dir.z); }
        if (any(lessThan(next, ivec3(0))) || any(greaterThan(next, limit))) break;
        cell = next;
    }
    outColor = vec4(color, 1.0);
}
