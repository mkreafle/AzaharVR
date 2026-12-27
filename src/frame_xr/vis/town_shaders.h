// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The 3D Play Space's shaders (town_renderer.h), compiled at run time as the controllers' are,
// with the scene's look (SceneLook) as constants before them.

#pragma once

namespace FrameXr::Vis::Shaders {

inline constexpr const char* kTownPush = R"(
layout(push_constant) uniform PC {
    mat4 mvp;  // of the scene's metres, Vulkan's clip space
    vec4 eye;  // in the scene's metres; w: seconds
    vec4 sun;  // toward it
    vec4 fog;  // x: thickness at the ground (0: none), y: how high it lies
} pc;
)";

inline constexpr const char* kTownVert = R"(
layout(location = 0) in vec3 a_at;
layout(location = 1) in vec3 a_uvw;
layout(location = 2) in vec4 a_light;
layout(location = 0) out vec3 v_at;
layout(location = 1) out vec2 v_uv;
layout(location = 2) out vec3 v_light;
layout(location = 3) flat out int v_tile;
void main() {
    v_at = move(a_at, int(a_light.a * 255.0 + 0.5), pc.eye.w);
    v_uv = a_uvw.xy;
    v_tile = int(a_uvw.z + 0.5);
    v_light = a_light.rgb * 2.0;
    change(v_at, v_light, v_uv, int(a_light.a * 255.0 + 0.5), pc.eye.w);
    gl_Position = pc.mvp * vec4(v_at, 1.0);
}
)";

inline constexpr const char* kTownFrag = R"(
layout(location = 0) in vec3 v_at;
layout(location = 1) in vec2 v_uv;
layout(location = 2) in vec3 v_light;
layout(location = 3) flat in int v_tile;
layout(location = 0) out vec4 fragColor;

vec3 linearToSrgb(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

// The large pixels stay sharp, with an edge one screen pixel soft.
vec4 pixels(vec2 uv, int tile) {
#if SMOOTH
    return texture(u_tiles, vec3(uv, float(tile)));
#else
    vec2 p = uv * SIZE, w = max(fwidth(p), vec2(1e-5));
    vec2 seam = floor(p + 0.5);
    vec2 at = (seam + clamp((p - seam) / w, -0.5, 0.5)) / SIZE;
    return textureGrad(u_tiles, vec3(at, float(tile)), dFdx(uv), dFdy(uv));
#endif
}

float clouds(vec2 at) {
    float t = pc.eye.w;
    return texture(u_tiles, vec3(at * 0.07 + vec2(0.012, 0.006) * t, NOISE)).r * 0.65 +
           texture(u_tiles, vec3(at * 0.19 - vec2(0.010, 0.017) * t, NOISE)).r * 0.35;
}

// Bands of colour, as few as an old game's (a smooth scene has none), the sun or the moon, and the stars.
vec3 sky(vec3 d) {
    float h = clamp((SKY_BELOW ? abs(d.y) : d.y) * 1.5, 0.0, 1.0);
#if !SMOOTH
    h = floor(h * 14.0 + 0.5) / 14.0;
#endif
    vec3 c = mix(SKY_0, SKY_1, smoothstep(0.0, 0.22, h));
    c = mix(c, SKY_2, smoothstep(0.18, 0.55, h));
    c = mix(c, SKY_3, smoothstep(0.5, 1.0, h));
    if (STARS > 0.0) { // a square one in some of a cube's cells
        vec3 a = abs(d);
        float m = max(a.x, max(a.y, a.z));
        vec2 at = (m == a.x ? d.yz : m == a.y ? d.xz : d.xy) / m * 60.0;
        float side = m == a.x ? 1.0 : m == a.y ? 2.0 : 3.0;
        side += m == a.x && d.x < 0.0 || m == a.y && d.y < 0.0 || m == a.z && d.z < 0.0 ? 3.0 : 0.0;
        vec2 cell = floor(at), in_cell = abs(fract(at) - 0.5);
        float n = fract(sin(dot(cell + side * 17.0, vec2(12.9898, 78.233))) * 43758.5453);
        float size = 0.05 + 0.11 * fract(n * 7919.0);
        float s = 1.0 - smoothstep(size - 0.035, size + 0.035, max(in_cell.x, in_cell.y));
        if (n < STARS) {
            vec3 tint = mix(vec3(1.0, 0.75, 0.45), vec3(0.55, 0.75, 1.0), fract(n * 1777.0));
            c += s * tint * smoothstep(0.02, 0.2, h + (SKY_BELOW ? 1.0 : 0.0));
        }
    }
    float s = dot(d, normalize(vec3(pc.sun.x, SUN_HEIGHT, pc.sun.z)));
    c += SUN_GLOW * pow(max(s, 0.0), 24.0);
    if (CLOUDS > 0.0 && d.y > 0.02) { // thin ones, higher up and slow
        vec2 at = d.xz / (d.y + 0.25) * 9.0 + pc.eye.w * 0.01;
        float n = clouds(at) * 0.65 + clouds(at * 2.7 + 9.0) * 0.35;
        c = mix(c, mix(SKY_0, vec3(1.0), 0.6), CLOUDS * smoothstep(0.17, 0.45, n) * smoothstep(0.02, 0.25, d.y));
    }
    return mix(c, SUN_DISC, smoothstep(1.0 - SUN_SIZE, 1.0 - SUN_SIZE * 0.9, s));
}

void main() {
    vec3 ray = v_at - pc.eye.xyz;
    float far_m = length(ray);
    vec3 colour;
    if (v_tile == SKY) {
        colour = sky(ray / far_m);
    } else {
        colour = pixels(v_uv, v_tile).rgb * v_light;
#ifdef HAS_GLOSS
        vec3 side = normalize(cross(dFdx(v_at), dFdy(v_at)));
        colour = gloss(colour, v_at, ray / far_m, dot(side, ray) > 0.0 ? -side : side, v_tile, v_uv,
                       pc.eye.w);
#endif
        // The air: far things take the evening's colour.
        float air = 1.0 - exp(-far_m * HAZE_RATE);
        colour = mix(colour, HAZE, air);
        if (pc.fog.x > 0.0) {
            // What lies along the way: thinner with height, so its sum has a formula.
            float low = max(v_at.y, 0.0), high = max(pc.eye.y, 0.0), up = high - low;
            float a = exp(-low / pc.fog.y), b = exp(-high / pc.fog.y);
            float mean = abs(up) > 0.01 ? (a - b) * pc.fog.y / up : a;
            // The clouds where the way goes into it, near the top of the thick part.
            float into = clamp((pc.fog.y - low) / max(up, 0.05), 0.0, 1.0);
            float drift = clouds(mix(v_at.xz, pc.eye.xz, into));
            float thick = pc.fog.x * mean * min(far_m + 3.0, 45.0) * smoothstep(0.22, 0.80, drift) * 1.6;
            colour = mix(colour, FOG, (1.0 - exp(-thick)) * 0.92);
        }
    }
    vec3 o = OUT_LINEAR ? clamp(colour, 0.0, 1.0) : linearToSrgb(colour);
    fragColor = vec4(o, 1.0);
}
)";

} // namespace FrameXr::Vis::Shaders
