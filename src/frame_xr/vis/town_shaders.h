// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The 3D Play Space's shaders (town_renderer.h), compiled at run time as the controllers' are.

#pragma once

namespace FrameXr::Vis::Shaders {

inline constexpr const char* kTownPush = R"(
layout(push_constant) uniform PC {
    mat4 mvp;  // of the town's metres, Vulkan's clip space
    vec4 eye;  // in the town's metres; w: seconds
    vec4 sun;  // toward it
    vec4 fog;  // x: thickness at the ground (0: none), y: how high it lies, z: 1 for the sheets
} pc;
)";

inline constexpr const char* kTownVert = R"(
layout(location = 0) in vec3 a_at;
layout(location = 1) in vec3 a_uvw;
layout(location = 2) in vec4 a_light;
layout(location = 0) out vec3 v_at;
layout(location = 1) out vec2 v_uv;
layout(location = 2) out vec4 v_light;
layout(location = 3) flat out int v_tile;
void main() {
    v_at = a_at;
    v_uv = a_uvw.xy;
    v_tile = int(a_uvw.z + 0.5);
    v_light = vec4(a_light.rgb * 2.0, a_light.a);
    gl_Position = pc.mvp * vec4(a_at, 1.0);
}
)";

inline constexpr const char* kTownFrag = R"(
layout(set = 0, binding = 0) uniform sampler2DArray u_tiles;
layout(location = 0) in vec3 v_at;
layout(location = 1) in vec2 v_uv;
layout(location = 2) in vec4 v_light;
layout(location = 3) flat in int v_tile;
layout(location = 0) out vec4 fragColor;

const float SIZE = 64.0;
const vec3 FOG = vec3(0.58, 0.42, 0.47);   // linear light
const vec3 HAZE = vec3(0.80, 0.36, 0.17);

vec3 linearToSrgb(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

// The large pixels stay sharp, with an edge one screen pixel soft.
vec4 pixels(vec2 uv, int tile) {
    vec2 p = uv * SIZE, w = max(fwidth(p), vec2(1e-5));
    vec2 seam = floor(p + 0.5);
    vec2 at = (seam + clamp((p - seam) / w, -0.5, 0.5)) / SIZE;
    return textureGrad(u_tiles, vec3(at, float(tile)), dFdx(uv), dFdy(uv));
}

float clouds(vec2 at) {
    float t = pc.eye.w;
    return texture(u_tiles, vec3(at * 0.07 + vec2(0.012, 0.006) * t, NOISE)).r * 0.65 +
           texture(u_tiles, vec3(at * 0.19 - vec2(0.010, 0.017) * t, NOISE)).r * 0.35;
}

// The evening sky: bands of colour, as few as an old game's, and the sun low in it.
vec3 sky(vec3 d) {
    float h = clamp(d.y * 1.5, 0.0, 1.0);
    h = floor(h * 14.0 + 0.5) / 14.0;
    vec3 c = mix(vec3(0.95, 0.42, 0.13), vec3(0.62, 0.17, 0.16), smoothstep(0.0, 0.22, h));
    c = mix(c, vec3(0.17, 0.07, 0.20), smoothstep(0.18, 0.55, h));
    c = mix(c, vec3(0.030, 0.026, 0.10), smoothstep(0.5, 1.0, h));
    vec3 flat_sun = normalize(vec3(pc.sun.x, 0.10, pc.sun.z));
    float s = dot(d, flat_sun);
    c += vec3(0.55, 0.22, 0.05) * pow(max(s, 0.0), 24.0);
    c = mix(c, vec3(1.0, 0.86, 0.45), smoothstep(0.9955, 0.9960, s));
    return c;
}

void main() {
    vec3 ray = v_at - pc.eye.xyz;
    float far_m = length(ray);
    vec3 colour;
    float cover = 1.0;
    if (v_tile == SKY) {
        colour = sky(ray / far_m);
    } else if (v_tile == NOISE_TILE) { // a sheet of fog
        float thick = smoothstep(0.42, 0.85, clouds(v_at.xz + v_at.y * 9.0));
        float edge = smoothstep(26.0, 14.0, length(v_at.xz)) * smoothstep(0.4, 2.2, far_m);
        cover = thick * edge * 0.45;
        colour = FOG * 1.15;
    } else {
        colour = pixels(v_uv, v_tile).rgb * v_light.rgb;
        // The air: far things take the evening's colour.
        float air = 1.0 - exp(-far_m * 0.011);
        colour = mix(colour, HAZE * 0.75, air);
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
    fragColor = vec4(o * cover, cover);
}
)";

} // namespace FrameXr::Vis::Shaders
