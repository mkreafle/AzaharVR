// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The jungle outpost (scene_3d.h): a camp by a river in the first sun, its towers, its jeep and its
// boat, an old temple in the trees and a waterfall behind. All of it is made up for this scene.

#include <cmath>
#include <string_view>
#include <vector>

#include "frame_xr/vis/scene_paint.h"

namespace FrameXr::Vis {

using namespace Kit;

namespace {

constexpr TownTile Tile(int n) {
    return static_cast<TownTile>(n);
}
constexpr TownTile kEarth = Tile(0), kThatch = Tile(1), kPlanks = Tile(2), kTin = Tile(3), kCamo = Tile(4), kGoods = Tile(5), kBroad = Tile(6),
                   kFrond = Tile(7), kLeaves = Tile(8), kBark = Tile(9), kWater = Tile(10), kForest = Tile(11), kStone = Tile(12);

constexpr float kPi = 3.1415927f;

// How a part moves: 1 what the wind sways, more the higher it is, 2 leaves near the ground, 4 the
// flag, 5 the helicopter's rotor, 7 flames, 8 what floats, 10 and 11 the birds and their wings, 12
// a small light that blinks. A loop fits in the clock's 1000 s.
constexpr const char* kMove = R"(
if (kind == 1) {
    float h = max(p.y - 1.0, 0.0);
    p.xz += h * h * 0.0022 * vec2(sin(t * 1.2566371 + p.x * 0.15 + p.z * 0.1), cos(t * 0.9424778 + p.z * 0.13));
    p.y += h * 0.006 * sin(t * 2.5132741 + p.x * 1.3 + p.z * 1.1);
}
if (kind == 2) p.xz += max(p.y, 0.0) * 0.035 * vec2(sin(t * 1.8849556 + p.x * 0.9 + p.z * 0.6), cos(t * 1.5707963 + p.z * 0.8));
if (kind == 4) {
    float d = max(p.x + 3.55, 0.0);
    p.z += d * 0.10 * sin(d * 4.5 - t * 5.0265482);
    p.y += d * 0.05 * sin(d * 3.0 - t * 3.7699112);
}
if (kind == 5) {
    vec2 c = vec2(1.0, 14.0), q = p.xz - c;
    float a = t * 0.62831853;
    p.xz = c + vec2(q.x * cos(a) + q.y * sin(a), q.y * cos(a) - q.x * sin(a));
}
if (kind == 7) {
    float h = max(p.y - 0.2, 0.0);
    p.xz += h * 0.16 * vec2(sin(t * 12.566371 + h * 9.0), cos(t * 10.053096 + h * 8.0));
    p.y += h * 0.22 * sin(t * 15.707963 + p.x * 9.0);
}
if (kind == 8) p.y += 0.035 * sin(t * 1.2566371 + p.z * 0.35) + 0.014 * sin(t * 1.8849556 + p.x * 0.8);
if (kind == 10 || kind == 11) { // three in a row, around in 25 s
    float one = floor(p.x / 3.0 + 0.5), side = p.x - one * 3.0;
    if (kind == 11) p.y += abs(side) * (0.25 + 0.95 * sin(t * 15.079645 + one * 1.7));
    p.y += 0.35 * sin(t * 1.2566371 + one * 2.0);
    float a = t * 0.25132741;
    vec2 q = vec2(p.x * 0.6 + 17.0, p.z + one * 1.4);
    p.xz = vec2(0.0, -13.0) + vec2(q.x * cos(a) + q.y * sin(a), q.y * cos(a) - q.x * sin(a));
}
)";
constexpr const char* kChange = R"(
if (kind == 7) light *= 0.85 + 0.15 * sin(t * 18.849556 + p.y * 5.0);
if (kind == 12) light *= fract(t * 0.5) < 0.5 ? 1.0 : 0.12;
)";

// The earth's grass and ruts, the river and the fall, light that comes through leaves and lies in
// patches under them, and the sun's rays in the mist.
constexpr const char* kGloss = R"(
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float cloud(vec2 p) { return sqrt(texture(u_tiles, vec3(p, NOISE)).r); } // drawn before: cheaper than two of noise()
float river(float z) { return 16.5 + 2.5 * sin(z * 0.07 + 0.6); }
vec3 gloss(vec3 c, vec3 at, vec3 dir, vec3 n, int tile, vec2 uv, float t) {
    vec3 sun = normalize(pc.sun.xyz);
    float sway = 0.01 * sin(t * 0.6283185);
    float ground = cloud(at.xz * 0.15), shade = cloud((at.xz - sun.xz / sun.y * at.y) * 0.105 + sway);
    if (tile == 0) {
        float road = at.x - 0.6 * sin(at.z * 0.12), rough = ground;
        float bare = min(abs(road) * 0.42, min(length((at.xz - vec2(-6.0, -8.0)) * vec2(0.16, 0.13)), length((at.xz - vec2(1.0, 14.0)) * 0.16)));
        float grass = smoothstep(0.85, 1.25, bare + rough * 0.7);
        vec3 soil = vec3(1.0, 0.70, 0.42);
        float rut = smoothstep(0.24, 0.10, abs(abs(road) - 0.82)) * (0.65 + 0.35 * step(0.5, fract(at.z * 4.0 + abs(road) * 2.0)));
        soil *= 1.0 - 0.38 * rut * smoothstep(-4.0, -6.0, at.z);
        c *= mix(soil, vec3(0.42, 0.72, 0.16), grass);
        c *= mix(1.0, 0.45, smoothstep(-0.05, -0.28, at.y)); // wet by the river
    }
    if (tile == 10) {
        if (uv.x >= 4.0) { // the fall
            float a = noise(vec2(uv.x * 26.0, uv.y * 3.0 - t * 2.2)), b = noise(vec2(uv.x * 60.0, uv.y * 7.0 - t * 4.0));
            c = mix(vec3(0.18, 0.40, 0.42), vec3(0.95, 1.0, 0.98), smoothstep(0.25, 0.8, a * 0.6 + b * 0.4));
            return c * 0.9;
        }
        vec2 q = vec2(at.x - river(at.z), at.z - t * 0.9);
        vec2 w = vec2(noise(q * 1.3 + t * 0.3) - 0.5, noise(q * 1.3 + 17.0 - t * 0.25) - 0.5) * 0.16;
        w += vec2(noise(q * 4.1 - t * 0.5) - 0.5, noise(q * 4.1 + 31.0) - 0.5) * 0.10;
        vec3 up = normalize(vec3(w.x, 1.0, w.y)), r = reflect(dir, up);
        float f = 0.04 + 0.96 * pow(1.0 - clamp(-dot(dir, up), 0.0, 1.0), 5.0);
        float trees = 0.24 + 0.10 * noise(vec2(atan(r.x, r.z) * 14.0, 1.0));
        vec3 back = mix(vec3(0.05, 0.10, 0.035), mix(vec3(0.80, 0.74, 0.50), vec3(0.20, 0.46, 0.52), smoothstep(0.1, 0.45, r.y)), smoothstep(trees - 0.05, trees + 0.05, r.y));
        c = mix(vec3(0.035, 0.085, 0.055), back, clamp(f * 1.3 + 0.06, 0.0, 1.0));
        c += vec3(1.0, 0.8, 0.45) * pow(max(dot(r, sun), 0.0), 180.0) * 2.5;
        float edge = abs(q.x), foam = noise(q * 3.0);
        c = mix(c, vec3(0.75, 0.78, 0.70), 0.35 * smoothstep(5.2, 6.3, edge + foam * 0.7) + smoothstep(-37.0, -44.0, at.z) * (0.25 + 0.6 * foam));
        return c;
    }
    float open = 1.0;
    if (tile != 11) { // patches of sun under the trees
        open = smoothstep(0.34, 0.62, shade);
        c *= mix(0.60, 1.14, open);
    }
    if (tile == 6 || tile == 7 || tile == 8) { // the sun behind a leaf
        float through = max(dot(dir, sun), 0.0);
        c += c * vec3(1.3, 1.5, 0.35) * through * through * (0.5 + open);
    }
    float far = length(at - pc.eye.xyz);
    float b = dot(dir, sun), den = max(1.0 - b * b, 0.03), glow = 0.0;
    const vec3 feet[5] = vec3[5](vec3(-7.5, -12.0, 0.68), vec3(5.0, -15.0, 0.69), vec3(-3.5, -22.0, 0.79), vec3(9.5, -8.0, 0.63), vec3(-13.0, -4.0, 0.72));
    for (int i = 0; i < 5; i++) { // rays: x and z of where one falls, and how wide it is
        vec3 w = pc.eye.xyz - vec3(feet[i].x, 0.0, feet[i].y);
        float d = dot(dir, w), e = dot(sun, w), along = clamp((b * e - d) / den, 0.0, far), u = e + along * b;
        float off = (dot(w, w) + along * (2.0 * d + along) - u * u) / (feet[i].z * feet[i].z);
        if (off < 4.5 && u > 0.0 && u < 15.0) glow += exp(-max(off, 0.0) * 1.6) * smoothstep(0.0, 1.0, u) * (1.0 - smoothstep(5.0, 15.0, u)) * (0.7 + 0.3 * sin(t * 0.6283185 + float(i) * 2.0));
    }
    c += vec3(1.0, 0.80, 0.42) * glow * 0.11 * inversesqrt(den);
    return c;
}
)";

// ---- Its pictures ----

constexpr Rgb kInk{22, 24, 20}, kOlive{96, 104, 60}, kOliveDark{62, 70, 42}, kBone{232, 224, 196}, kYellow{236, 184, 48}, kWhite{255, 255, 255};

float Rand(int n, int m, float from, float to) {
    return from + (to - from) * Chance(n, m);
}

void PaintEarth(Canvas c) { // grey: the shader gives it soil's colour or grass's
    c.Box(0, 0, 256, 256, {176, 172, 164});
    for (int i = 0; i < 70; i++) {
        const float x = Rand(i, 501, 0, 256), y = Rand(i, 502, 0, 256), r = Rand(i, 503, 8, 26);
        for (const float dx : {-256.0f, 0.0f, 256.0f}) {
            for (const float dy : {-256.0f, 0.0f, 256.0f}) {
                c.Oval(x + dx, y + dy, r, r * 0.7f, i % 2 ? Rgb{150, 146, 138} : Rgb{200, 196, 188}, 0.30f, 12);
            }
        }
    }
    for (int i = 0; i < 700; i++) { // blades and straw
        const float x = Rand(i, 504, 0, 256), y = Rand(i, 505, 0, 256), a = Rand(i, 506, 0, 6.28f), l = Rand(i, 507, 3, 8);
        c.Line({x, y}, {x + std::cos(a) * l, y + std::sin(a) * l}, 1.3f, i % 3 ? Rgb{206, 202, 192} : Rgb{130, 126, 118}, 0.45f);
    }
    for (int i = 0; i < 46; i++) { // stones
        const float x = Rand(i, 508, 6, 250), y = Rand(i, 509, 6, 250), r = Rand(i, 510, 0.9f, 2.7f);
        c.Oval(x + 0.6f, y + 0.9f, r, r * 0.8f, {112, 108, 102});
        c.Oval(x, y, r, r * 0.8f, {206, 204, 198});
    }
    c.Grain(12, 21);
}
void PaintThatch(Canvas c) {
    c.Box(0, 0, 256, 256, {120, 92, 48});
    for (int j = 0; j < 8; j++) {
        const float y = static_cast<float>(j) * 32;
        c.Fade(0, y, 256, 32, {176, 140, 78}, {104, 78, 42});
        for (int i = 0; i < 90; i++) {
            const float x = Rand(i + j * 90, 511, 0, 256), l = Rand(i + j * 90, 512, 14, 36);
            c.Line({x, y}, {x + Rand(i + j * 90, 513, -4, 4), y + l}, 1.8f, i % 3 == 0 ? Rgb{84, 62, 34} : i % 3 == 1 ? Rgb{206, 170, 100} : Rgb{160, 124, 66}, 0.8f);
        }
    }
}
void PaintPlanks(Canvas c) {
    for (int i = 0; i < 8; i++) {
        const int d = static_cast<int>(Chance(i, 514) * 26) - 13;
        const float x = static_cast<float>(i) * 32;
        c.Box(x, 0, 32, 256, {140 + d, 106 + d, 70 + d});
        for (int k = 0; k < 14; k++) {
            const float gx = x + Rand(i * 14 + k, 515, 3, 29), y = Rand(i * 14 + k, 516, 0, 256);
            c.Line({gx, y}, {gx + Rand(k, 517, -2, 2), y + Rand(i * 14 + k, 518, 20, 80)}, 1.2f, {92, 66, 42}, 0.5f);
        }
        c.Box(x, 0, 2.4f, 256, {48, 34, 24});
        const float joint = Rand(i, 519, 30, 226);
        c.Box(x, joint, 32, 2.4f, {48, 34, 24});
        for (const float dx : {9.0f, 24.0f}) {
            c.Oval(x + dx, joint - 7, 2, 2, {60, 56, 52});
            c.Oval(x + dx, joint + 9, 2, 2, {60, 56, 52});
        }
    }
    c.Grain(8, 22);
}
void PaintTin(Canvas c) { // sheets with waves, and rust
    for (int x = 0; x < 256; x++) {
        const int v = static_cast<int>(34.0f * std::sin(static_cast<float>(x) * kPi / 8.0f));
        c.Box(static_cast<float>(x), 0, 1, 256, {146 + v, 150 + v, 142 + v});
    }
    for (int i = 0; i < 46; i++) {
        const float x = Rand(i, 521, 0, 256), y = Rand(i, 522, 0, 256);
        c.Oval(x, y, Rand(i, 523, 5, 22), Rand(i, 524, 10, 44), {150, 82, 44}, 0.28f, 12);
    }
    for (const float y : {0.0f, 128.0f}) {
        c.Box(0, y, 256, 3, {64, 58, 52});
        for (int i = 0; i < 16; i++) {
            c.Oval(static_cast<float>(i) * 16 + 4, y + 9, 2, 2, {70, 62, 56});
        }
    }
    c.Grain(8, 23);
}
void PaintCamo(Canvas c) {
    c.Box(0, 0, 256, 256, {112, 116, 70});
    const std::array<Rgb, 3> inks{{{66, 82, 46}, {92, 70, 44}, {40, 48, 34}}};
    for (int i = 0; i < 40; i++) {
        const float x = Rand(i, 525, 0, 256), y = Rand(i, 526, 0, 256);
        for (int k = 0; k < 4; k++) {
            const float ox = x + Rand(i * 4 + k, 527, -24, 24), oy = y + Rand(i * 4 + k, 528, -12, 12), rx = Rand(i * 4 + k, 529, 9, 24), ry = Rand(i * 4 + k, 530, 6, 14);
            for (const float dx : {-256.0f, 0.0f, 256.0f}) {
                for (const float dy : {-256.0f, 0.0f, 256.0f}) {
                    c.Oval(ox + dx, oy + dy, rx, ry, inks[static_cast<std::size_t>(i % 3)]);
                }
            }
        }
    }
    c.Grain(9, 24);
}
/// Four halves: a crate, a box of shells; below a sign as wide as the page, and a map and a radio.
void PaintGoods(Canvas c) {
    c.Clip(0, 0, 128, 128);
    c.Box(0, 0, 128, 128, {164, 124, 76});
    for (int i = 0; i < 6; i++) {
        c.Box(0, static_cast<float>(i) * 21.3f, 128, 2, {78, 54, 34});
    }
    for (const float at : {0.0f, 112.0f}) {
        c.Box(at, 0, 16, 128, {190, 148, 94});
        c.Box(0, at, 128, 16, {190, 148, 94});
        c.Box(at ? at - 2 : 16, 16, 2, 96, {78, 54, 34});
        c.Box(16, at ? at - 2 : 16, 96, 2, {78, 54, 34});
    }
    c.Text("RATIONS", 64, 44, 15, 2.8f, kInk, 0.85f);
    c.Text("KEEP DRY", 64, 72, 11, 2.2f, {150, 36, 28}, 0.85f);
    c.Clip(128, 0, 128, 128);
    c.Box(128, 0, 128, 128, kOlive);
    c.Box(128, 0, 128, 10, kOliveDark);
    c.Box(128, 118, 128, 10, kOliveDark);
    c.Box(184, 18, 16, 20, {150, 152, 140}, 1, 3);
    c.Text("FLARES", 192, 54, 17, 3.2f, kYellow, 0.9f);
    c.Text("LOT 7", 192, 86, 12, 2.4f, kYellow, 0.9f);
    c.Clip(0, 128, 256, 64);
    c.Box(0, 128, 256, 64, {112, 76, 46});
    c.Box(0, 149, 256, 2, {66, 42, 28});
    c.Box(0, 170, 256, 2, {66, 42, 28});
    c.Text("TIGER CAMP", 128, 145, 28, 5.0f, kBone);
    c.Clip(0, 192, 128, 64);
    c.Box(0, 192, 128, 64, {214, 196, 146});
    for (int i = 0; i < 5; i++) { // hills, the river and where they are
        c.Ring(34, 222, 6 + static_cast<float>(i) * 6, 1, {150, 120, 78});
    }
    c.Way({{70, 188}, {82, 208}, {74, 226}, {92, 242}, {88, 260}}, 7, {92, 144, 168});
    c.Line({52, 240}, {60, 248}, 3, {190, 40, 32});
    c.Line({60, 240}, {52, 248}, 3, {190, 40, 32});
    c.Way({{56, 238}, {60, 218}, {100, 206}, {116, 212}}, 1.6f, {190, 40, 32});
    c.Clip(128, 192, 128, 64);
    c.Box(128, 192, 128, 64, kOliveDark);
    c.Box(134, 198, 60, 34, {40, 40, 34}, 1, 3);
    for (int i = 0; i < 7; i++) {
        c.Box(139, 202 + static_cast<float>(i) * 4, 50, 1.6f, {90, 92, 76});
    }
    c.Box(200, 198, 50, 14, {240, 200, 110});
    c.Line({224, 212}, {232, 199}, 1.6f, {180, 30, 24});
    for (int i = 0; i < 4; i++) {
        c.Oval(206 + static_cast<float>(i) * 13, 226, 5, 5, {190, 188, 170});
        c.Line({206 + static_cast<float>(i) * 13, 226}, {208 + static_cast<float>(i) * 13, 221}, 1.4f, kInk);
    }
    c.Box(134, 240, 116, 3, kInk);
    c.All();
    c.Grain(6, 25);
}
void PaintBroad(Canvas c) { // a banana's leaf, its foot below
    c.Fade(0, 0, 256, 256, {124, 176, 56}, {60, 122, 44});
    for (int i = 0; i < 26; i++) {
        const float y = static_cast<float>(i) * 11 - 10;
        for (const float s : {-1.0f, 1.0f}) {
            c.Line({128, y + 30}, {128 + s * 136, y - 6}, 2.4f, i % 2 ? Rgb{44, 98, 36} : Rgb{150, 200, 78}, 0.55f, 2);
        }
    }
    for (int i = 0; i < 9; i++) { // where the wind tore it
        const float y = Rand(i, 531, 20, 230), s = i % 2 ? 1.0f : -1.0f;
        c.Poly({{128 + s * 128, y - 12}, {128 + s * 128, y - 3}, {128 + s * Rand(i, 532, 50, 90), y + 12}}, {28, 62, 26});
    }
    c.Box(122, 0, 12, 256, {190, 214, 116}, 1, 4);
}
void PaintFrond(Canvas c) { // a palm's: ribs and the dark between
    c.Box(0, 0, 256, 256, {26, 58, 28});
    for (int i = 0; i < 24; i++) {
        const float y = static_cast<float>(i) * 12;
        for (const float s : {-1.0f, 1.0f}) {
            c.Line({128, y + 26}, {128 + s * 132, y - 14}, 7.4f, i % 3 ? Rgb{86, 146, 52} : Rgb{118, 172, 62});
            c.Line({128, y + 24}, {128 + s * 132, y - 16}, 1.6f, {168, 208, 92}, 0.7f);
        }
    }
    c.Box(123, 0, 10, 256, {172, 160, 82}, 1, 4);
}
void PaintLeaves(Canvas c) { // a crown of them, tiles
    c.Box(0, 0, 256, 256, {28, 56, 26});
    const std::array<Rgb, 5> inks{{{46, 92, 34}, {64, 118, 40}, {84, 142, 48}, {110, 166, 58}, {150, 194, 78}}};
    for (int i = 0; i < 620; i++) {
        const float x = Rand(i, 533, 0, 256), y = Rand(i, 534, 0, 256), a = Rand(i, 535, 0, 6.28f), l = Rand(i, 536, 7, 13);
        const Rgb ink = inks[std::min<std::size_t>(4, static_cast<std::size_t>(i / 140) + Hash(i, 537) % 2)];
        for (const float dx : {-256.0f, 0.0f, 256.0f}) {
            for (const float dy : {-256.0f, 0.0f, 256.0f}) {
                const P2 p{x + dx, y + dy}, q{x + dx + std::cos(a) * l, y + dy + std::sin(a) * l};
                if (p[0] > -20 && p[0] < 276 && p[1] > -20 && p[1] < 276) {
                    c.Line(p, q, 6.5f, ink);
                    c.Line(p, q, 1.0f, {28, 60, 28}, 0.4f);
                }
            }
        }
    }
}
void PaintBark(Canvas c) {
    c.Box(0, 0, 256, 256, {112, 90, 66});
    for (int i = 0; i < 150; i++) {
        const float x = Rand(i, 541, 0, 256), y = Rand(i, 542, 0, 256), l = Rand(i, 543, 20, 70);
        for (const float dy : {-256.0f, 0.0f, 256.0f}) {
            c.Way({{x, y + dy}, {x + Rand(i, 544, -5, 5), y + dy + l * 0.5f}, {x + Rand(i, 545, -5, 5), y + dy + l}}, Rand(i, 546, 2, 5), i % 2 ? Rgb{72, 56, 42} : Rgb{146, 122, 92}, 0.7f, 2);
        }
    }
    for (int i = 0; i < 26; i++) {
        c.Oval(Rand(i, 547, 0, 256), Rand(i, 548, 0, 256), Rand(i, 549, 8, 24), Rand(i, 550, 8, 20), {84, 116, 52}, 0.35f, 9);
    }
    c.Grain(10, 26);
}
void PaintForest(Canvas c) { // a wall of trees, as wide as it is tall, goes on sideways
    c.Fade(0, 0, 256, 256, {74, 122, 48}, {14, 34, 18});
    const auto around = [&](const auto& draw) {
        for (const float dx : {-256.0f, 0.0f, 256.0f}) {
            draw(dx);
        }
    };
    for (int i = 0; i < 15; i++) { // trunks
        const float x = Rand(i, 551, 0, 256), w = Rand(i, 552, 3, 8);
        around([&](float dx) { c.Way({{x + dx, 40}, {x + dx + Rand(i, 553, -8, 8), 150}, {x + dx, 260}}, w, i % 2 ? Rgb{92, 84, 60} : Rgb{48, 52, 38}, 0.85f, 2); });
    }
    for (int row = 0; row < 9; row++) {
        const float y = 4 + static_cast<float>(row) * 21;
        const int fade = row * 9;
        for (int i = 0; i < 13; i++) {
            const int n = row * 13 + i;
            if (row > 3 && Chance(n, 554) < 0.10f * static_cast<float>(row)) {
                continue;
            }
            const float x = Rand(n, 555, 0, 256), r = Rand(n, 556, 12, 24);
            around([&](float dx) {
                c.Oval(x + dx, y + 5, r, r * 0.7f, {std::max(22, 52 - fade), std::max(44, 92 - fade), std::max(20, 38 - fade / 2)}, 1, 4);
                c.Oval(x + dx - 3, y, r * 0.8f, r * 0.5f, {std::max(30, 104 - fade), std::max(60, 156 - fade), std::max(26, 58 - fade / 2)}, 0.85f, 7);
            });
        }
    }
    for (int i = 0; i < 10; i++) { // what hangs
        const float x = Rand(i, 557, 0, 256), y = Rand(i, 558, 50, 110);
        around([&](float dx) { c.Way({{x + dx, y}, {x + dx + 8, y + 40}, {x + dx + 4, y + 90}}, 1.6f, {84, 116, 52}, 0.8f); });
    }
    for (int i = 0; i < 26; i++) { // ferns at the foot
        const float x = Rand(i, 559, 0, 256);
        for (int k = -3; k <= 3; k++) {
            const float a = static_cast<float>(k) * 0.42f;
            around([&](float dx) { c.Line({x + dx, 256}, {x + dx + std::sin(a) * 26, 256 - std::cos(a) * Rand(i, 560, 18, 40)}, 3.4f, i % 2 ? Rgb{42, 84, 34} : Rgb{62, 112, 40}); });
        }
    }
}
void PaintStone(Canvas c) { // courses of blocks with moss
    c.Box(0, 0, 256, 256, {62, 62, 50});
    for (int j = 0; j < 4; j++) {
        for (int i = -1; i < 3; i++) {
            const int d = static_cast<int>(Chance(j * 4 + (i + 3) % 3, 561) * 34) - 17;
            const float x = static_cast<float>(i) * 85.33f + (j % 2 ? 42.0f : 0.0f), y = static_cast<float>(j) * 64;
            c.Box(x + 2, y + 2, 81, 60, {146 + d, 142 + d, 122 + d}, 1, 6);
            c.Box(x + 5, y + 4, 75, 7, {186 + d, 180 + d, 156 + d}, 0.5f, 3);
        }
    }
    for (int i = 0; i < 54; i++) {
        const float x = Rand(i, 562, 0, 256), y = Rand(i, 563, 0, 256);
        c.Oval(x, y, Rand(i, 564, 6, 24), Rand(i, 565, 5, 14), i % 2 ? Rgb{74, 112, 46} : Rgb{54, 82, 42}, 0.5f, 8);
    }
    c.Grain(14, 27);
}

// ---- What stands in it ----

/// The river's middle, as in the shader.
float River(float z) {
    return 16.5f + 2.5f * std::sin(z * 0.07f + 0.6f);
}
float Ease(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
float Land(float x, float z) {
    const float d = std::abs(x - River(z)), bed = 1.2f * Ease(7.2f, 4.6f, d);
    return Ease(River(z) + 6.0f, River(z) + 12.0f, x) * 0.8f + 1.5f * Ease(24.0f, 40.0f, -x) - bed;
}

struct Jungle {
    Builder& b;
    Maker m;

    /// A leaf from `at`, out along `a` (0: -Z, on to +X), rising and then hanging; both its sides.
    void Leaf(const V3& at, float a, float length, float wide, float rise, float hang, TownTile tile, int parts, bool cut) {
        const V3 out{std::sin(a), 0, -std::cos(a)}, side{std::cos(a), 0, std::sin(a)};
        const auto point = [=](float u, float v) -> V3 {
            const float s = (u - 0.5f) * 2.0f;
            float w = wide * std::pow(std::max(std::sin(kPi * std::clamp(0.06f + 0.94f * v, 0.0f, 1.0f)), 0.0f), 0.7f);
            if (cut && static_cast<int>(std::lround(v * static_cast<float>(parts))) % 2) {
                w *= 0.62f;
            }
            return at + out * (length * (v - 0.22f * v * v * std::min(hang / length, 1.0f))) + side * (s * w) +
                   V3{0, rise * v - hang * v * v - std::abs(s) * w * (cut ? 0.45f : -0.22f), 0};
        };
        m.Surface(point, 2, parts, tile, {0, 0}, {1, 1});
        m.Surface([=](float u, float v) { return point(1.0f - u, v); }, 2, parts, tile, {1, 0}, {0, 1});
    }
    void Palm(float x, float z, float tall, int n) {
        const float y = Land(x, z) - 0.1f, lean = Rand(n, 601, 0.3f, 1.5f), way = Rand(n, 602, 0, 6.28f);
        const auto stem = [=](float v) -> V3 { return {x + std::sin(way) * lean * v * v, y + tall * v, z + std::cos(way) * lean * v * v}; };
        b.kind = 1;
        m.Surface([=](float u, float v) -> V3 {
            const float a = u * 2 * kPi, r = 0.21f - 0.09f * v + 0.12f * std::exp(-v * 14.0f);
            return stem(v) + V3{std::sin(a) * r, 0, std::cos(a) * r};
        }, 7, 7, kBark, {0, 0}, {1, tall * 0.5f});
        const V3 top = stem(1.0f);
        const int fronds = 11;
        for (int i = 0; i < fronds; i++) {
            const float a = (static_cast<float>(i) + Rand(n * 20 + i, 603, -0.3f, 0.3f)) * 2 * kPi / static_cast<float>(fronds), low = i % 2 ? 0.0f : 1.0f;
            Leaf(top, a, Rand(n * 20 + i, 604, 2.6f, 3.4f), 0.46f, 1.5f - 1.0f * low, Rand(n * 20 + i, 605, 2.0f, 2.7f), kFrond, 9, true);
        }
        for (int i = 0; i < 3; i++) {
            m.Ball(top + V3{0.22f * std::sin(static_cast<float>(i) * 2.1f), -0.2f, 0.22f * std::cos(static_cast<float>(i) * 2.1f)}, 0.15f, 'n', 0, 6);
        }
        b.kind = 0;
        b.Shade({x - 0.15f, y, z - 0.15f}, {x + 0.15f, y + tall, z + 0.15f});
        b.Shade({top[0] - 1.3f, top[1], top[2] - 1.3f}, {top[0] + 1.3f, top[1] + 0.3f, top[2] + 1.3f});
    }
    /// Broad leaves that rise from one foot.
    void Banana(float x, float z, float size, int n) {
        const float y = Land(x, z);
        b.kind = 2;
        const int leaves = 7;
        for (int i = 0; i < leaves; i++) {
            const float a = (static_cast<float>(i) + Rand(n * 9 + i, 611, -0.3f, 0.3f)) * 2 * kPi / static_cast<float>(leaves);
            Leaf({x + std::sin(a) * 0.08f, y + 0.25f * size, z - std::cos(a) * 0.08f}, a, size * Rand(n * 9 + i, 612, 1.1f, 1.5f), size * 0.24f, size * Rand(n * 9 + i, 613, 1.5f, 2.3f), size * 1.0f, kBroad, 5, false);
        }
        m.Lathe({x, y, z}, {{0.10f * size, 0}, {0.07f * size, 0.4f * size}}, 6, 'l');
        b.kind = 0;
    }
    void Fern(float x, float z, float size, int n) {
        const float y = Land(x, z);
        b.kind = 2;
        for (int i = 0; i < 7; i++) {
            const float a = (static_cast<float>(i) + Rand(n * 11 + i, 621, -0.3f, 0.3f)) * 2 * kPi / 7.0f;
            Leaf({x, y, z}, a, size * Rand(n * 11 + i, 622, 0.8f, 1.1f), size * 0.15f, size * Rand(n * 11 + i, 623, 0.8f, 1.2f), size * 0.8f, kFrond, 4, false);
        }
        b.kind = 0;
    }
    void Crown(const V3& at, float r, float flat, int n) {
        m.Surface([=](float u, float v) -> V3 {
            const float a = u * 2 * kPi, e = (v - 0.5f) * kPi;
            const float bump = 1.0f + 0.16f * std::sin(a * 3 + static_cast<float>(n)) * std::cos(e * 4) + 0.10f * std::sin(a * 5 + static_cast<float>(n) * 2 + e * 3);
            return at + V3{std::sin(a) * std::cos(e) * r * bump, std::sin(e) * r * flat * bump, std::cos(a) * std::cos(e) * r * bump};
        }, 11, 7, kLeaves, {0, 0}, {4, 2});
    }
    void Tree(float x, float z, float tall, int n) {
        const float y = Land(x, z) - 0.1f;
        m.Surface([=](float u, float v) -> V3 { // roots that stand out like walls
            const float a = u * 2 * kPi, r = 0.42f - 0.14f * v + 0.9f * std::exp(-v * 9.0f) * std::pow(0.5f + 0.5f * std::cos(a * 5 + static_cast<float>(n)), 2.0f);
            return {x + std::sin(a) * r + 0.5f * v * std::sin(static_cast<float>(n)), y + tall * v, z + std::cos(a) * r};
        }, 20, 8, kBark, {0, 0}, {3, tall * 0.35f});
        b.Shade({x - 0.4f, y, z - 0.4f}, {x + 0.4f, y + tall, z + 0.4f});
        b.kind = 1;
        for (int i = 0; i < 5; i++) {
            const float a = static_cast<float>(i) * 1.257f + static_cast<float>(n), d = i == 0 ? 0.0f : Rand(n * 6 + i, 631, 1.6f, 2.8f), r = Rand(n * 6 + i, 632, 1.7f, 2.5f);
            const V3 at{x + std::sin(a) * d, y + tall + (i == 0 ? 1.0f : Rand(n * 6 + i, 633, -0.8f, 0.6f)), z + std::cos(a) * d};
            Crown(at, r, 0.55f, n * 6 + i);
            b.Shade(at - V3{r * 0.6f, r * 0.2f, r * 0.6f}, at + V3{r * 0.6f, r * 0.2f, r * 0.6f});
        }
        for (int i = 0; i < 4; i++) {
            const float a = static_cast<float>(i) * 1.7f + static_cast<float>(n), d = Rand(n * 6 + i, 634, 1.2f, 2.6f);
            const V3 p{x + std::sin(a) * d, y + tall - 0.6f, z + std::cos(a) * d};
            m.Bar(p, p - V3{0, Rand(n * 6 + i, 635, 1.5f, 3.6f), 0}, 0.025f, 'l', 0, 3);
        }
        b.kind = 0;
    }

    void Ground() {
        const auto patch = [&](float x0, float z0, float x1, float z1, float cell) {
            m.Surface([=](float u, float v) -> V3 {
                const float x = x0 + (x1 - x0) * u, z = z1 + (z0 - z1) * v;
                return {x, Land(x, z), z};
            }, static_cast<int>(std::ceil((x1 - x0) / cell)), static_cast<int>(std::ceil((z1 - z0) / cell)), kEarth, {x0 / 2.8f, z0 / 2.8f}, {x1 / 2.8f, z1 / 2.8f});
        };
        patch(-8, -24, 6.4f, 8, 0.8f);
        patch(-50, -56, -8, 44, 2.4f);
        patch(6.4f, -56, 50, 44, 1.6f);
        patch(-8, -56, 6.4f, -24, 2.4f);
        patch(-8, 8, 6.4f, 44, 1.6f);
        m.Surface([](float u, float v) -> V3 {
            const float z = 44.0f - 92.0f * v;
            return {River(z) + (u - 0.5f) * 14.4f, -0.42f, z};
        }, 6, 40, kWater, {0, 0}, {1, 1}, 1.0f);
        // the trees all around, one row behind the other, and hills
        const auto ring = [&](float r, float foot, float top, float wave, int around, float every, int n) {
            m.Surface([=](float u, float v) -> V3 {
                const float a = -u * 2 * kPi, k = std::round(u * static_cast<float>(around));
                const float up = top + wave * (std::sin(k * 1.9f + static_cast<float>(n)) * 0.5f + std::sin(k * 0.53f) * 0.7f + std::sin(k * 3.7f) * 0.3f);
                const float far = r + 13.0f * Ease(0.35f, 0.75f, -std::cos(a));
                return {std::sin(a) * far, foot + (up - foot) * v, std::cos(a) * far - 6.0f};
            }, around, 1, kForest, {0, 0}, {every, 1});
        };
        ring(39, -1.5f, 9.5f, 1.3f, 120, 22, 1);
        ring(48, 0, 16, 1.9f, 110, 18, 2);
        const auto hills = [&](float r, float top, float wave, char ink, int n) {
            m.Surface([=](float u, float v) -> V3 {
                const float a = -u * 2 * kPi, up = top + wave * (std::sin(a * 4 + static_cast<float>(n)) + 0.6f * std::sin(a * 9 + static_cast<float>(n) * 2) + 0.25f * std::sin(a * 23));
                return {std::sin(a) * r, up * v, std::cos(a) * r - 6.0f};
            }, 90, 1, ink);
        };
        hills(92, 26, 5, 'h', 1);
        hills(125, 44, 9, 'H', 4);
    }

    void Falls() { // the rock the river comes from
        const float x = River(-46.0f);
        m.Surface([=](float u, float v) -> V3 {
            const float s = (u - 0.5f) * 2.0f, a = s * 1.25f;
            const float r = 1.0f + 0.10f * std::sin(u * 31.0f + v * 6.0f) + 0.07f * std::sin(v * 19.0f + u * 9.0f);
            return {x + std::sin(a) * 15.0f * r, -1.2f + 15.5f * v * (1.0f - 0.35f * s * s) , -48.5f + (1.0f - std::cos(a)) * 9.0f * r - 2.5f * v};
        }, 26, 9, kBark, {0, 0}, {5, 1.4f});
        m.Surface([=](float u, float v) -> V3 {
            const float w = 2.6f + 0.5f * (1.0f - v);
            return {x + (u - 0.5f) * 2 * w, -0.5f + 14.4f * v, -46.6f - 2.2f * v + 0.9f * v * v * v * v * -2.0f};
        }, 6, 10, kWater, {4, 0}, {5, 4}, 1.0f);
        for (int i = 0; i < 9; i++) { // boulders at its foot
            const float a = Rand(i, 641, -5, 5);
            m.Ball({x + a, -0.4f, -44.0f + Rand(i, 642, -1.5f, 2.0f)}, Rand(i, 643, 0.5f, 1.2f), 'q', 0, 7, {1.2f, 0.8f, 1});
        }
        // and stones along the river
        for (int i = 0; i < 26; i++) {
            const float z = Rand(i, 644, -40, 24), s = i % 2 ? 1.0f : -1.0f;
            m.Ball({River(z) + s * Rand(i, 645, 5.6f, 6.6f), -0.45f, z}, Rand(i, 646, 0.2f, 0.6f), 'q', 0, 6, {1.2f, 0.7f, 1});
        }
    }

    void Temple() { // to the left, its stairs down to the camp
        const auto at = [](float across, float y, float out) -> V3 { return {-24.0f + out, y, -14.0f - across}; };
        const auto block = [&](const V3& lo, const V3& hi, TownTile tile, bool under) {
            const V3 p = at(hi[0], lo[1], lo[2]), q = at(lo[0], hi[1], hi[2]);
            b.Solid(p, q, tile, tile, under);
        };
        b.cell = 1.2f;
        for (int i = 0; i < 6; i++) {
            const float w = 7.5f - 1.15f * static_cast<float>(i), y = 1.5f * static_cast<float>(i);
            block({-w, y - 0.2f, -w}, {w, y + 1.5f, w}, kStone, false);
        }
        for (int i = 0; i < 18; i++) {
            const float y = 0.5f * static_cast<float>(i), out = 8.7f - 0.385f * static_cast<float>(i);
            block({-1.2f, y + 0.04f, out - 2.4f}, {1.2f, y + 0.54f, out}, kStone, false);
        }
        block({-1.7f, 9.0f, -1.6f}, {1.7f, 11.4f, 0.9f}, kStone, false);
        block({-2.0f, 11.4f, -1.9f}, {2.0f, 11.9f, 1.2f}, kStone, true);
        m.Flat(at(-0.55f, 9.0f, 0.92f), {0, 0, -1.1f}, {0, 1.8f, 0}, 'k');
        for (const float s : {-1.0f, 1.0f}) { // two stone heads at the foot
            const auto on = [&](float across, float y, float out) { return at(s * 2.7f + across, 1.1f + y, 9.2f + out); };
            m.Ball(on(0, 0, 0), 0.95f, 'q', 0, 12, {0.85f, 1.15f, 0.85f});
            m.Ball(on(0, -0.05f, 0.75f), 0.2f, 'q', 0, 6, {1, 1.5f, 0.8f});
            for (const float e : {-0.32f, 0.32f}) {
                m.Ball(on(e, 0.22f, 0.66f), 0.13f, 'k', 0, 6, {0.7f, 0.8f, 1.3f});
            }
            m.Ball(on(0, -0.55f, 0.6f), 0.3f, 'k', 0, 6, {0.6f, 0.3f, 1});
            m.Lathe(on(0, 0.95f, 0), {{0.85f, 0}, {0.95f, 0.3f}, {0.6f, 0.5f}, {0, 0.55f}}, 12, 'q');
        }
        b.kind = 1;
        for (int i = 0; i < 14; i++) { // what grows over it
            const float w = 7.5f - 1.15f * static_cast<float>(i % 5), across = Rand(i, 651, 0.25f, 1.0f) * w * (i % 2 ? 1.0f : -1.0f);
            Crown(at(across, 1.5f * static_cast<float>(i % 5) + 1.4f, w - 0.3f), Rand(i, 652, 0.6f, 1.1f), 0.6f, i);
        }
        b.kind = 0;
    }

    void Bags(const V3& at, float from, float to, float r, int rows) { // a wall of sandbags, part of a circle
        const int n = static_cast<int>(std::abs(to - from) * r / 0.62f);
        for (int j = 0; j < rows; j++) {
            for (int i = 0; i < n - (j % 2); i++) {
                const float a = from + (to - from) * (static_cast<float>(i) + (j % 2 ? 1.0f : 0.5f)) / static_cast<float>(n);
                const V3 p = at + V3{std::sin(a) * r, 0.13f + 0.21f * static_cast<float>(j), -std::cos(a) * r}, along{std::cos(a), 0, std::sin(a)}, out{std::sin(a), 0, -std::cos(a)};
                m.Surface([=](float u, float v) -> V3 {
                    const float t = -u * 2 * kPi, e = (v - 0.5f) * kPi, c = std::pow(std::max(std::cos(e), 0.0f), 0.6f);
                    return p + along * (std::sin(t) * c * 0.35f) + out * (std::cos(t) * c * 0.21f) + V3{0, std::sin(e) * 0.13f, 0};
                }, 8, 4, (i + j) % 3 ? 'a' : 'A');
            }
        }
        b.Shade(at + V3{std::sin((from + to) * 0.5f) * r - 0.3f, 0, -std::cos((from + to) * 0.5f) * r - 0.2f}, at + V3{std::sin((from + to) * 0.5f) * r + 0.3f, 0.2f * static_cast<float>(rows), -std::cos((from + to) * 0.5f) * r + 0.2f});
    }
    /// On its three legs, toward -Z turned by `a`.
    void BigGun(const V3& at, float a) {
        const V3 out{std::sin(a), 0, -std::cos(a)}, side{std::cos(a), 0, std::sin(a)}, top = at + V3{0, 0.95f, 0};
        for (const V3& leg : {out * 0.55f, out * -0.4f + side * 0.5f, out * -0.4f - side * 0.5f}) {
            m.Bar(top, at + leg, 0.028f, 'k', 0, 6);
        }
        const V3 up{0, 0.08f, 0};
        m.Bar(top + up - out * 0.45f, top + up + out * 0.35f, 0.075f, 'k', 0, 8);
        m.Bar(top + up + out * 0.35f, top + up + out * 1.25f, 0.035f, 'd', 0, 8);
        m.Bar(top + up + out * 0.4f, top + up + out * 0.95f, 0.052f, 'k', 0, 8);
        m.Bar(top + up + out * 1.18f, top + up + out * 1.32f, 0.05f, 'k', 0, 8);
        for (const float s : {-1.0f, 1.0f}) {
            m.Bar(top + up - out * 0.42f + side * (s * 0.09f), top - out * 0.62f + side * (s * 0.09f) + V3{0, 0.16f, 0}, 0.022f, 'N', 0, 6);
        }
        for (int i = 0; i < 9; i++) { // its belt
            const float t = static_cast<float>(i) / 8.0f;
            const V3 p = top + up + side * (-0.09f - 0.24f * t) - V3{0, 0.30f * t * t, 0};
            m.Bar(p - out * 0.06f, p + out * 0.06f, 0.018f, 'Y', 0, 5);
        }
        m.Bar(top + side * -0.42f - V3{0, 0.62f, 0}, top + side * -0.26f - V3{0, 0.62f, 0}, 0.13f, 'v', 0, 4);
    }
    void Crate(float x, float y, float z, float w, float h, int turn, bool army) {
        m.place = {{x, y, z}, turn};
        b.cell = 0.6f;
        const float r = w * 0.5f, d = army ? w * 0.32f : r;
        const float u = army ? 0.5f : 0.0f;
        m.Shade({-r, 0, -d}, {r, h, d});
        m.Picture(-r, 0, d, w, h, kGoods, u + 0.004f, 0.004f, u + 0.496f, 0.496f);
        m.Flat({r, 0, -d}, {-w, 0, 0}, {0, h, 0}, kGoods, u + 0.004f, 0.004f, u + 0.496f, 0.496f);
        m.Flat({r, 0, d}, {0, 0, -2 * d}, {0, h, 0}, kGoods, u + 0.004f, 0.28f, u + 0.496f, 0.496f);
        m.Flat({-r, 0, -d}, {0, 0, 2 * d}, {0, h, 0}, kGoods, u + 0.004f, 0.28f, u + 0.496f, 0.496f);
        m.Flat({-r, h, d}, {w, 0, 0}, {0, 0, -2 * d}, kGoods, u + 0.004f, 0.30f, u + 0.496f, 0.496f);
        m.place = {};
    }
    void Drum(float x, float z, char ink, float y = 0) {
        m.Lathe({x, y, z}, {{0.29f, 0}, {0.29f, 0.29f}, {0.31f, 0.31f}, {0.29f, 0.33f}, {0.29f, 0.58f}, {0.31f, 0.60f}, {0.29f, 0.62f}, {0.29f, 0.88f}, {0.27f, 0.88f}, {0.27f, 0.85f}, {0, 0.85f}}, 14, ink);
        b.Shade({x - 0.22f, y, z - 0.22f}, {x + 0.22f, y + 0.88f, z + 0.22f});
    }

    void Tower(float x, float z, int n) {
        constexpr float kUp = 5.0f, kR = 1.35f;
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-1.0f, 1.0f}) {
                m.Bar({x + sx * (kR + 0.35f), -0.1f, z + sz * (kR + 0.35f)}, {x + sx * (kR - 0.1f), kUp, z + sz * (kR - 0.1f)}, 0.10f, 'N', 0, 7);
                m.Bar({x + sx * (kR - 0.1f), kUp, z + sz * (kR - 0.1f)}, {x + sx * (kR - 0.1f), kUp + 2.4f, z + sz * (kR - 0.1f)}, 0.07f, 'N', 0, 6);
            }
        }
        for (int i = 0; i < 2; i++) { // braces
            const float y0 = 0.3f + 2.3f * static_cast<float>(i), y1 = y0 + 2.2f, w0 = kR + 0.33f - 0.09f * y0, w1 = kR + 0.33f - 0.09f * y1;
            for (const float s : {-1.0f, 1.0f}) {
                m.Bar({x - w0, y0, z + s * (w0 + 0.05f)}, {x + w1, y1, z + s * (w1 + 0.05f)}, 0.05f, 'N', 0, 5);
                m.Bar({x + w0, y0, z + s * (w0 + 0.10f)}, {x - w1, y1, z + s * (w1 + 0.10f)}, 0.05f, 'N', 0, 5);
                m.Bar({x + s * (w0 + 0.05f), y0, z - w0}, {x + s * (w1 + 0.05f), y1, z + w1}, 0.05f, 'N', 0, 5);
            }
        }
        b.cell = 0.7f;
        b.Solid({x - kR - 0.25f, kUp, z - kR - 0.25f}, {x + kR + 0.25f, kUp + 0.14f, z + kR + 0.25f}, kPlanks, kPlanks, true);
        for (const float s : {-1.0f, 1.0f}) { // boards around it, and canvas
            b.Solid({x - kR, kUp + 0.3f, z + s * kR - 0.04f}, {x + kR, kUp + 1.0f, z + s * kR + 0.04f}, kPlanks, kPlanks, true);
            b.Solid({x + s * kR - 0.04f, kUp + 0.3f, z - kR + 0.05f}, {x + s * kR + 0.04f, kUp + 1.0f, z + kR - 0.05f}, kPlanks, kPlanks, true);
        }
        // a roof of tin, seen from below as well
        constexpr float kEave = 1.95f;
        const float y = kUp + 2.35f, top = kUp + 3.15f;
        b.Shade({x - 1.7f, y + 0.1f, z - 1.7f}, {x + 1.7f, y + 0.3f, z + 1.7f});
        for (const float s : {-1.0f, 1.0f}) {
            m.Flat({x - s * kEave, y, z + s * kEave}, {s * 2 * kEave, 0, 0}, {0, top - y, -s * kEave}, kTin, 0, 0, 2, 1);
            m.Flat({x + s * kEave, y - 0.02f, z + s * kEave}, {-s * 2 * kEave, 0, 0}, {0, top - y, -s * kEave}, kTin, 0, 0, 2, 1);
            m.Slice({x + s * (kEave - 0.1f), y, z + s * (kEave - 0.1f)}, {x + s * (kEave - 0.1f), y, z - s * (kEave - 0.1f)}, {x + s * (kEave - 0.1f), top - 0.05f, z}, {0, 1}, {1, 1}, {0.5f, 0.6f}, kPlanks);
        }
        // the ladder, on the side to the camp
        const float lx = x + (x < 0 ? 0.6f : -0.6f);
        for (const float s : {-0.22f, 0.22f}) {
            m.Bar({lx + s, 0, z + kR + 1.25f}, {lx + s, kUp + 0.7f, z + kR + 0.28f}, 0.035f, 'N', 0, 5);
        }
        for (int i = 1; i < 15; i++) {
            const float t = static_cast<float>(i) / 15.0f;
            m.Bar({lx - 0.22f, t * (kUp + 0.7f), z + kR + 1.25f - 0.97f * t}, {lx + 0.22f, t * (kUp + 0.7f), z + kR + 1.25f - 0.97f * t}, 0.022f, 'N', 0, 4);
        }
        // a searchlight that is off by day, and a gun
        const V3 lamp{x + (x < 0 ? 0.8f : -0.8f), kUp + 1.25f, z + kR + 0.1f};
        m.Bar(lamp - V3{0, 0.3f, 0}, lamp, 0.03f, 'k', 0, 5);
        m.Bar(lamp + V3{0, 0.1f, -0.28f}, lamp + V3{0, 0.06f, 0.12f}, 0.24f, 'v', 0, 12);
        m.Ball(lamp + V3{0, 0.06f, 0.12f}, 0.23f, 'g', 0.75f, 10, {1, 1, 0.3f});
        if (n == 0) {
            BigGun({x - 0.5f, kUp + 0.45f, z - 0.4f}, kPi);
        }
        for (int i = 0; i < 4; i++) {
            m.Ball({x - 0.95f + 0.63f * static_cast<float>(i), kUp + 1.1f, z + kR}, 0.34f, i % 2 ? 'a' : 'A', 0, 8, {1, 0.38f, 0.6f});
        }
    }

    void Tent(float x, float z, float half, float deep, float tall) { // open to +Z
        const auto side = [&](float s, bool in) {
            m.Surface([=](float u, float v) -> V3 {
                const float w = (s > 0) != in ? 1.0f - u : u, sag = 0.14f * std::sin(v * kPi) + 0.05f * std::sin(w * kPi * 3) * std::sin(v * kPi);
                return {x + s * (half * (1.0f - v) - sag * 0.7f - (in ? 0.03f : 0.0f)), 0.04f + tall * v - sag * 0.5f - (in ? 0.02f : 0.0f), z - deep * 0.5f + deep * w};
            }, 8, 6, kCamo, {0, 0}, {2, 1.2f});
        };
        for (const float s : {-1.0f, 1.0f}) {
            side(s, false);
            side(s, true);
            m.Bar({x + s * (half + 0.8f), 0, z + deep * 0.5f - 0.3f}, {x + s * half * 0.5f, tall * 0.5f, z + deep * 0.5f - 0.1f}, 0.012f, 'a', 0, 3);
            // the flaps, tied back
            m.Surface([=](float u, float v) -> V3 {
                const float edge = s * half * (1.0f - v), in = s * half * (1.0f - v) * (0.55f + 0.35f * v), w = s < 0 ? u : 1.0f - u;
                return {x + edge + (in - edge) * w, 0.04f + (tall - 0.05f) * v, z + deep * 0.5f + 0.12f * std::sin(w * 3.0f)};
            }, 4, 5, kCamo, {0, 0}, {0.5f, 1});
        }
        m.Slice({x + half, 0.02f, z - deep * 0.5f}, {x - half, 0.02f, z - deep * 0.5f}, {x, tall, z - deep * 0.5f}, {0, 1}, {1, 1}, {0.5f, 0}, kCamo);
        m.Slice({x - half, 0.02f, z - deep * 0.5f + 0.03f}, {x + half, 0.02f, z - deep * 0.5f + 0.03f}, {x, tall, z - deep * 0.5f + 0.03f}, {0, 1}, {1, 1}, {0.5f, 0}, kCamo);
        m.Bar({x, 0, z + deep * 0.5f - 0.1f}, {x, tall + 0.25f, z + deep * 0.5f - 0.1f}, 0.045f, 'N', 0, 6);
        b.Shade({x - half * 0.55f, 0.6f, z - deep * 0.5f}, {x + half * 0.55f, tall * 0.75f, z + deep * 0.4f});
        // a bed inside
        m.Box({x - half * 0.7f, 0.4f, z - deep * 0.4f}, {x - half * 0.25f, 0.48f, z + deep * 0.25f}, 'v');
        m.Ball({x - half * 0.47f, 0.55f, z - deep * 0.3f}, 0.2f, 'W', 0, 7, {1, 0.4f, 0.7f});
    }

    void Post() { // where the player's side keeps watch, to the left
        Bags({-4.3f, 0, -3.6f}, -1.7f, 1.75f, 1.55f, 4);
        BigGun({-4.3f, 0, -4.1f}, 0.12f);
        Crate(-3.1f, 0, -2.0f, 0.8f, 0.42f, 1, true);
        Crate(-3.1f, 0.42f, -2.05f, 0.8f, 0.42f, 1, true);
        Crate(-5.4f, 0, -1.9f, 0.95f, 0.85f, 0, false);
        Drum(-6.6f, -2.4f, 'v');
        Drum(-7.2f, -2.0f, 'o');
        // the radio under a roof of net
        m.Box({-5.5f, 0.72f, -9.9f}, {-3.7f, 0.78f, -9.0f}, 'N');
        for (const float x : {-5.4f, -3.8f}) {
            for (const float z : {-9.8f, -9.1f}) {
                m.Bar({x, 0, z}, {x, 0.73f, z}, 0.035f, 'N', 0, 5);
            }
        }
        m.Box({-5.3f, 0.79f, -9.75f}, {-4.4f, 1.25f, -9.3f}, 'v');
        m.Picture(-5.28f, 0.80f, -9.29f, 0.86f, 0.44f, kGoods, 0.502f, 0.754f, 0.998f, 0.996f);
        b.kind = 12;
        m.Ball({-4.5f, 1.29f, -9.4f}, 0.035f, 'R', 1.8f, 6);
        b.kind = 0;
        m.Bar({-5.2f, 1.25f, -9.6f}, {-5.25f, 3.6f, -9.7f}, 0.012f, 'k', 0, 4);
        m.Flat({-4.3f, 0.79f, -9.1f}, {0.55f, 0, 0.0f}, {0, 0, -0.42f}, kGoods, 0.004f, 0.754f, 0.496f, 0.996f);
        m.Box({-6.15f, 0.8f, -10.65f}, {-3.05f, 2.4f, -10.58f}, 'N');
        m.Picture(-5.9f, 1.0f, -10.57f, 2.6f, 1.25f, kGoods, 0.004f, 0.754f, 0.496f, 0.996f);
        for (const float x : {-6.4f, -2.9f}) {
            m.Bar({x, 0, -8.3f}, {x, 2.65f, -8.3f}, 0.05f, 'N', 0, 6);
            m.Bar({x, 0, -10.8f}, {x, 2.95f, -10.8f}, 0.05f, 'N', 0, 6);
        }
        for (const bool in : {false, true}) {
            m.Surface([=](float u, float v) -> V3 {
                const float x = -6.7f + 4.1f * (in ? 1.0f - u : u);
                return {x, 2.62f + 0.32f * v - 0.22f * std::sin(kPi * u) * std::sin(kPi * v) - (in ? 0.02f : 0.0f), -8.0f - 3.0f * v};
            }, 8, 6, kCamo, {0, 0}, {1.6f, 1.2f});
        }
        b.Shade({-6.5f, 2.6f, -10.8f}, {-2.8f, 2.7f, -8.2f});
        m.Lathe({-3.5f, 0, -8.7f}, {{0.18f, 0}, {0.18f, 0.42f}, {0.0f, 0.43f}}, 10, 'N');
        // stores
        for (const auto& [x, y, z, w, h, turn, army] : {std::tuple{-3.6f, 0.0f, -12.6f, 1.0f, 0.9f, 0, false}, std::tuple{-4.7f, 0.0f, -12.7f, 1.0f, 0.9f, 1, false}, std::tuple{-4.1f, 0.9f, -12.65f, 0.9f, 0.8f, 0, false},
                                                       std::tuple{-3.2f, 0.0f, -14.2f, 0.9f, 0.45f, 0, true}, std::tuple{-3.2f, 0.45f, -14.2f, 0.9f, 0.45f, 0, true}, std::tuple{6.3f, 0.0f, -9.3f, 0.9f, 0.45f, 3, true}}) {
            Crate(x, y, z, w, h, turn, army);
        }
        for (int i = 0; i < 5; i++) {
            Drum(-6.3f - 0.62f * static_cast<float>(i % 3), -12.4f - 0.6f * static_cast<float>(i / 3), i % 2 ? 'v' : 'o');
        }
        Tent(-10.6f, -6.6f, 2.0f, 4.4f, 2.5f);
        Tent(-10.8f, -14.0f, 2.0f, 4.4f, 2.5f);
        Tent(-7.6f, 9.5f, 2.0f, 4.2f, 2.5f);
        // the flag: a tiger's stripes
        m.Bar({-3.6f, 0, -19.0f}, {-3.6f, 7.6f, -19.0f}, 0.05f, 'W', 0, 7);
        m.Ball({-3.6f, 7.65f, -19.0f}, 0.1f, 'Y', 0, 8);
        b.kind = 4;
        for (int i = 0; i < 6; i++) {
            for (const bool back : {false, true}) {
                const float x0 = -3.55f + 0.32f * static_cast<float>(i);
                m.Surface([=](float u, float v) -> V3 { return {x0 + 0.32f * (back ? 1.0f - u : u), 6.3f + 1.15f * v, -19.0f}; }, 2, 2, i % 2 ? 'k' : 'O');
            }
        }
        b.kind = 0;
    }

    void Wheel(const V3& at, float r, float w) { // its axle along x of the place
        for (const float s : {-1.0f, 1.0f}) {
            m.Surface([=](float u, float v) -> V3 { // its side, to the rim
                const float a = u * 2 * kPi * s, d = r * (0.55f + 0.42f * v);
                return at + V3{s * (w * 0.5f - 0.03f * v * v), std::cos(a) * d, std::sin(a) * d};
            }, 16, 2, 'k');
            m.Surface([=](float u, float v) -> V3 {
                const float a = u * 2 * kPi * s, d = r * 0.55f * v;
                return at + V3{s * (w * 0.5f - 0.05f * v * (2 - v) + 0.02f), std::cos(a) * d, std::sin(a) * d};
            }, 12, 2, 'v');
        }
        m.Surface([=](float u, float v) -> V3 {
            const float a = -u * 2 * kPi, d = r * (0.97f + 0.03f * std::sin(v * kPi));
            return at + V3{w * (v - 0.5f) * 0.94f, std::cos(a) * d, std::sin(a) * d};
        }, 18, 2, 'k');
    }
    /// A box whose upper edges are cut, in the place.
    void Body(const V3& lo, const V3& hi, float cut, char ink) {
        const float y = hi[1] - cut;
        const V3 a{lo[0] + cut, hi[1], lo[2] + cut}, c{hi[0] - cut, hi[1], hi[2] - cut};
        m.Flat({lo[0], lo[1], hi[2]}, {hi[0] - lo[0], 0, 0}, {0, y - lo[1], 0}, ink);
        m.Flat({hi[0], lo[1], lo[2]}, {lo[0] - hi[0], 0, 0}, {0, y - lo[1], 0}, ink);
        m.Flat({hi[0], lo[1], hi[2]}, {0, 0, lo[2] - hi[2]}, {0, y - lo[1], 0}, ink);
        m.Flat({lo[0], lo[1], lo[2]}, {0, 0, hi[2] - lo[2]}, {0, y - lo[1], 0}, ink);
        m.Flat({lo[0], lo[1], lo[2]}, {hi[0] - lo[0], 0, 0}, {0, 0, hi[2] - lo[2]}, ink);
        m.Flat({a[0], hi[1], c[2]}, {c[0] - a[0], 0, 0}, {0, 0, a[2] - c[2]}, ink);
        const auto edge = [&](const V3& p, const V3& q, const V3& r, const V3& s) {
            m.Surface([=](float u, float v) { return (p + (q - p) * u) * (1.0f - v) + (s + (r - s) * u) * v; }, 1, 1, ink);
        };
        edge({lo[0], y, hi[2]}, {hi[0], y, hi[2]}, {c[0], hi[1], c[2]}, {a[0], hi[1], c[2]});
        edge({hi[0], y, lo[2]}, {lo[0], y, lo[2]}, {a[0], hi[1], a[2]}, {c[0], hi[1], a[2]});
        edge({hi[0], y, hi[2]}, {hi[0], y, lo[2]}, {c[0], hi[1], a[2]}, {c[0], hi[1], c[2]});
        edge({lo[0], y, lo[2]}, {lo[0], y, hi[2]}, {a[0], hi[1], c[2]}, {a[0], hi[1], a[2]});
        m.Shade(lo + V3{0.05f, 0.05f, 0.05f}, hi - V3{0.05f, 0.05f, 0.05f});
    }
    void Jeep(const V3& at, int turn) { // it looks at +Z of its place
        m.place = {at, turn};
        b.cell = 0.45f;
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {-1.05f, 1.15f}) {
                Wheel({s * 0.70f, 0.38f, z}, 0.38f, 0.24f);
            }
            Body({s > 0 ? 0.56f : -0.84f, 0.78f, 0.62f}, {s > 0 ? 0.84f : -0.56f, 0.88f, 1.72f}, 0.03f, 'v'); // mudguards
            m.Bar({s * 0.36f, 0.86f, 1.60f}, {s * 0.36f, 0.86f, 1.70f}, 0.10f, 'd', 0, 12);
            m.Ball({s * 0.36f, 0.86f, 1.70f}, 0.09f, 'g', 0.8f, 10, {1, 1, 0.35f});
            Body({s * 0.34f - 0.22f, 0.62f, -0.42f}, {s * 0.34f + 0.22f, 0.80f, 0.05f}, 0.04f, 'a'); // seats
            Body({s * 0.34f - 0.22f, 0.80f, -0.52f}, {s * 0.34f + 0.22f, 1.22f, -0.40f}, 0.04f, 'a');
            m.Bar({s * 0.62f, 1.0f, 0.58f}, {s * 0.60f, 1.52f, 0.44f}, 0.025f, 'v', 0, 6);
            m.Bar({s * 0.60f, 0.95f, -1.5f}, {s * 0.60f, 1.55f, -1.45f}, 0.03f, 'v', 0, 6);
        }
        Body({-0.55f, 0.45f, 0.55f}, {0.55f, 1.02f, 1.62f}, 0.07f, 'v'); // the bonnet
        for (int i = 0; i < 7; i++) {
            m.Flat({-0.225f + 0.065f * static_cast<float>(i), 0.58f, 1.624f}, {0.03f, 0, 0}, {0, 0.32f, 0}, 'k');
        }
        Body({-0.68f, 0.38f, -1.62f}, {0.68f, 0.60f, 0.56f}, 0.02f, 'v'); // the floor and the sides
        for (const float s : {-1.0f, 1.0f}) {
            m.Box({s * 0.66f - 0.03f, 0.60f, -1.62f}, {s * 0.66f + 0.03f, 0.98f, -0.55f}, 'v');
            m.Box({s * 0.66f - 0.03f, 0.60f, 0.2f}, {s * 0.66f + 0.03f, 1.0f, 0.56f}, 'v');
        }
        m.Box({-0.63f, 0.60f, -1.64f}, {0.63f, 0.98f, -1.58f}, 'v');
        m.Box({-0.63f, 0.80f, 0.46f}, {0.63f, 1.03f, 0.54f}, 'v');
        m.Box({-0.78f, 0.42f, 1.74f}, {0.78f, 0.56f, 1.84f}, 'k');
        m.Bar({-0.61f, 1.52f, 0.44f}, {0.61f, 1.52f, 0.44f}, 0.025f, 'v', 0, 6);
        m.Bar({-0.60f, 1.55f, -1.45f}, {0.60f, 1.55f, -1.45f}, 0.03f, 'v', 0, 6);
        // the wheel to steer, the spare one, a can and a white star
        for (int i = 0; i < 14; i++) {
            const float a = static_cast<float>(i) / 14.0f * 2 * kPi, c = static_cast<float>(i + 1) / 14.0f * 2 * kPi;
            const auto on = [](float t) -> V3 { return {0.34f + 0.19f * std::sin(t), 1.06f + 0.16f * std::cos(t), 0.30f - 0.10f * std::cos(t)}; };
            m.Bar(on(a), on(c), 0.016f, 'k', 0, 5);
        }
        m.Bar({0.34f, 1.06f, 0.30f}, {0.34f, 0.95f, 0.5f}, 0.018f, 'k', 0, 5);
        for (int i = 0; i < 5; i++) {
            const float a = static_cast<float>(i) * 1.2566f, c = 0.6283f;
            const V3 o{0, 1.026f, 1.08f};
            const P2 white = m.Colour('W');
            const auto on = [&](float t, float r) -> V3 { return o + V3{std::sin(t) * r, 0, std::cos(t) * r}; };
            m.Slice(o, on(a - c, 0.085f), on(a, 0.22f), white, white, white, kPalette);
            m.Slice(o, on(a, 0.22f), on(a + c, 0.085f), white, white, white, kPalette);
        }
        m.place = {m.place.To({0, 0.98f, -1.78f}), turn + 1};
        Wheel({0, 0, 0}, 0.36f, 0.2f);
        m.place = {at, turn};
        Body({0.42f, 0.62f, -1.95f}, {0.66f, 1.02f, -1.68f}, 0.04f, 'v');
        m.place = {};
    }

    void Boat(const V3& at) { // it lies along Z, its bow to -Z
        m.place = {at, 0};
        b.kind = 8;
        const auto half = [](float v) { return 1.35f * std::pow(1.0f - std::pow(std::clamp((v - 0.35f) / 0.65f, 0.0f, 1.0f), 2.2f), 0.7f) * (0.92f + 0.08f * Ease(0, 0.3f, v)) + 0.02f; };
        constexpr float kLong = 8.4f;
        const auto z = [](float v) { return kLong * (0.42f - v); };
        const auto rail = [](float v) { return 0.85f + 0.55f * v * v; };
        for (const float s : {-1.0f, 1.0f}) {
            const auto hull = [=](float u, float v) -> V3 { // from the keel up to the rail
                const float along = s < 0 ? u : 1.0f - u, w = half(along) * (0.55f + 0.45f * std::pow(v, 0.6f));
                return {s * w, -0.45f + (rail(along) + 0.45f) * v, z(along) - (along > 0.6f ? 0.5f * v * (along - 0.6f) : 0.0f)};
            };
            m.Surface([=](float u, float v) { return hull(1.0f - u, v); }, 18, 4, 'v');
            m.Surface([=](float u, float v) { const V3 p = hull(u, 0.62f + 0.38f * v); return p - V3{s * 0.05f, 0, 0}; }, 18, 1, 'V');
        }
        m.Surface([=](float u, float v) -> V3 { return {(u - 0.5f) * 1.94f * half(v), 0.45f + 0.35f * v * v, z(v)}; }, 2, 14, kPlanks, {0, 0}, {1, 3});
        m.Flat({-1.26f, -0.45f, z(0)}, {2.52f, 0, 0}, {0, 1.3f, 0}, 'v');
        // its cabin
        Body({-0.82f, 0.4f, -1.0f}, {0.82f, 1.55f, 0.9f}, 0.05f, 'V');
        Body({-0.95f, 2.15f, -1.25f}, {0.95f, 2.28f, 1.15f}, 0.04f, 'v');
        for (const float s : {-1.0f, 1.0f}) {
            for (const float zz : {-0.95f, 0.85f}) {
                m.Bar({s * 0.78f, 1.5f, zz}, {s * 0.78f, 2.2f, zz}, 0.035f, 'v', 0, 5);
            }
            m.Bar({s * 1.18f, 0.9f, 3.0f}, {s * 1.18f, 1.5f, 3.0f}, 0.025f, 's', 0, 5);
            for (int i = 0; i < 2; i++) { // old tyres at its side
                const V3 o{s * 1.40f, 0.35f, 1.6f - 2.0f * static_cast<float>(i)};
                for (int k = 0; k < 10; k++) {
                    const float a = static_cast<float>(k) * 0.6283f, c = a + 0.6283f;
                    m.Bar(o + V3{0, std::cos(a) * 0.26f, std::sin(a) * 0.26f}, o + V3{0, std::cos(c) * 0.26f, std::sin(c) * 0.26f}, 0.08f, 'k', 0, 6);
                }
            }
        }
        m.Picture(-0.70f, 1.0f, 0.905f, 1.4f, 0.42f, kGoods, 0.004f, 0.504f, 0.996f, 0.746f);
        m.Bar({0, 2.28f, 0.2f}, {0, 3.9f, 0.3f}, 0.03f, 's', 0, 5);
        m.Bar({-0.45f, 3.3f, 0.26f}, {0.45f, 3.3f, 0.26f}, 0.02f, 's', 0, 4);
        m.Ball({0.5f, 2.42f, -0.9f}, 0.15f, 'd', 0, 8);
        BigGun({0, 0.55f, -2.6f}, 0.3f);
        Bags({0, 0.5f, -2.6f}, -1.2f, 1.2f, 0.95f, 2);
        b.kind = 0;
        m.place = {};
    }

    void Shore() {
        Jeep({4.6f, 0, -7.3f}, 3);
        // the landing stage
        const float z = -9.8f, x1 = River(z) - 3.6f;
        for (float x = 7.4f; x < x1; x += 0.30f) {
            b.cell = 0.7f;
            const float w = 0.03f * Rand(static_cast<int>(x * 10), 661, -1, 1);
            b.Solid({x, 0.10f, z - 0.9f + w}, {x + 0.25f, 0.17f, z + 0.9f + w}, kPlanks, kPlanks, true, false);
        }
        b.Shade({7.4f, 0.1f, z - 0.9f}, {x1, 0.16f, z + 0.9f});
        for (float x = 7.6f; x < x1 + 0.2f; x += 1.5f) {
            for (const float s : {-1.0f, 1.0f}) {
                m.Bar({x, -1.4f, z + s * 0.98f}, {x, 0.75f, z + s * 0.98f}, 0.085f, 'N', 0, 7);
                m.Ball({x, 0.75f, z + s * 0.98f}, 0.09f, 'a', 0, 7, {1, 0.35f, 1});
            }
        }
        Crate(8.6f, 0.17f, z - 0.45f, 0.7f, 0.6f, 0, false);
        Drum(x1 - 0.8f, z - 0.5f, 'o', 0.17f);
        Boat({x1 + 1.75f, -0.42f, z - 0.2f});
        m.Rope({x1 - 0.4f, 0.65f, z + 0.98f}, {x1 + 0.6f, 0.7f, z + 2.6f}, 0.022f, 0.15f, 'a', 0, 7);
        // a hut on legs
        const float hx = 7.6f, hz = -18.0f;
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-1.0f, 1.0f}) {
                m.Bar({hx + sx * 1.6f, -1.2f, hz + sz * 1.5f}, {hx + sx * 1.6f, 3.6f, hz + sz * 1.5f}, 0.09f, 'N', 0, 7);
            }
        }
        b.cell = 0.7f;
        b.Solid({hx - 1.9f, 1.1f, hz - 1.7f}, {hx + 1.9f, 1.22f, hz + 2.6f}, kPlanks, kPlanks, true);
        b.Solid({hx - 1.7f, 1.22f, hz - 1.6f}, {hx + 1.7f, 3.3f, hz + 1.2f}, kThatch, kThatch, false);
        m.Flat({hx - 0.9f, 1.23f, hz + 1.215f}, {0.95f, 0, 0}, {0, 1.6f, 0}, 'k');
        m.Flat({hx + 0.5f, 2.0f, hz + 1.215f}, {0.75f, 0, 0}, {0, 0.6f, 0}, 'k');
        m.Flat({hx - 1.715f, 2.0f, hz - 0.6f}, {0, 0, 0.9f}, {0, 0.6f, 0}, 'k');
        for (const float s : {-1.0f, 1.0f}) {
            m.Surface([=](float u, float v) -> V3 { // its roof, thick at the eaves
                const float zz = s < 0 ? hz - 2.2f + 5.0f * u : hz + 2.8f - 5.0f * u;
                return {hx + s * 2.6f * (1.0f - v), 2.9f + 1.9f * v - 0.18f * std::sin(v * kPi) + 0.03f * std::sin(u * 40.0f), zz};
            }, 14, 4, kThatch, {0, 0}, {2, 1});
            m.Surface([=](float u, float v) -> V3 {
                const float zz = s > 0 ? hz - 2.2f + 5.0f * u : hz + 2.8f - 5.0f * u;
                return {hx + s * 2.6f * (1.0f - v), 2.86f + 1.85f * v - 0.18f * std::sin(v * kPi), zz};
            }, 4, 4, kThatch, {0, 0}, {2, 1});
        }
        m.Slice({hx - 2.1f, 3.25f, hz + 1.22f}, {hx + 2.1f, 3.25f, hz + 1.22f}, {hx, 4.65f, hz + 1.22f}, {0, 1}, {1, 1}, {0.5f, 0.3f}, kThatch);
        b.Shade({hx - 2.0f, 3.3f, hz - 2.0f}, {hx + 2.0f, 3.7f, hz + 2.6f});
        for (int i = 0; i < 6; i++) { // steps to it
            m.Box({hx - 0.9f, 0.18f * static_cast<float>(i) + 0.06f, hz + 3.9f - 0.24f * static_cast<float>(i)}, {hx + 0.1f, 0.18f * static_cast<float>(i) + 0.12f, hz + 4.1f - 0.24f * static_cast<float>(i)}, 'N', 0, false);
        }
        // breakfast
        const V3 f{4.4f, 0, -13.0f};
        for (int i = 0; i < 9; i++) {
            const float a = static_cast<float>(i) * 0.698f;
            m.Ball(f + V3{std::sin(a) * 0.55f, 0.06f, std::cos(a) * 0.55f}, 0.14f, 'q', 0, 6);
        }
        for (int i = 0; i < 4; i++) {
            const float a = static_cast<float>(i) * 0.785f;
            m.Bar(f + V3{std::sin(a) * 0.4f, 0.06f, std::cos(a) * 0.4f}, f + V3{-std::sin(a) * 0.4f, 0.14f, -std::cos(a) * 0.4f}, 0.055f, 'N', 0, 6);
        }
        b.kind = 7;
        for (int i = 0; i < 5; i++) { // tongues
            const float a = static_cast<float>(i) * 1.257f, h = Rand(i, 662, 0.35f, 0.62f), d = i == 0 ? 0.0f : 0.17f;
            m.Lathe(f + V3{std::sin(a) * d, 0.08f, std::cos(a) * d}, {{0.06f, 0}, {0.13f, h * 0.22f}, {0.07f, h * 0.62f}, {0, h}}, 7, 'O', 1.7f);
        }
        m.Lathe(f + V3{0.02f, 0.08f, 0.05f}, {{0.06f, 0}, {0.16f, 0.14f}, {0.09f, 0.32f}, {0, 0.55f}}, 8, 'Y', 2.0f);
        b.kind = 0;
        b.Light(f + V3{0, 0.6f, 0}, {1.6f, 0.75f, 0.25f}, 1.3f);
        for (const float s : {-1.0f, 1.0f}) {
            m.Bar(f + V3{s * 0.8f, 0, 0}, f + V3{s * 0.75f, 1.25f, 0}, 0.03f, 'N', 0, 5);
        }
        m.Bar(f + V3{-0.8f, 1.2f, 0}, f + V3{0.8f, 1.2f, 0}, 0.025f, 'k', 0, 5);
        m.Bar(f + V3{0, 1.2f, 0}, f + V3{0, 1.0f, 0}, 0.012f, 'k', 0, 4);
        m.Lathe(f + V3{0, 0.78f, 0}, {{0.0f, 0}, {0.14f, 0.01f}, {0.17f, 0.1f}, {0.16f, 0.22f}, {0.13f, 0.22f}, {0, 0.18f}}, 12, 'k');
        for (const auto& [x, zz, a] : {std::array{3.4f, -12.2f, 0.7f}, std::array{5.5f, -12.3f, -0.8f}}) {
            const V3 way{std::cos(a) * 0.7f, 0, std::sin(a) * 0.7f};
            m.Bar(V3{x, 0.18f, zz} - way, V3{x, 0.18f, zz} + way, 0.18f, 'n', 0, 8);
            m.Ball(V3{x, 0.18f, zz} - way, 0.18f, 'a', 0, 8, {0.4f, 1, 0.8f});
            m.Ball(V3{x, 0.18f, zz} + way, 0.18f, 'a', 0, 8, {0.4f, 1, 0.8f});
        }
        // who watches from the water
        const V3 c{River(-3.0f) - 2.2f, -0.42f, -3.0f};
        b.kind = 8;
        m.Ball(c, 0.55f, 'c', 0, 10, {0.5f, 0.18f, 1.9f});
        m.Ball(c + V3{0, 0.04f, 1.15f}, 0.35f, 'c', 0, 8, {0.6f, 0.3f, 1.6f});
        for (const float s : {-1.0f, 1.0f}) {
            m.Ball(c + V3{s * 0.14f, 0.15f, 0.82f}, 0.085f, 'c', 0, 7);
            m.Ball(c + V3{s * 0.15f, 0.17f, 0.88f}, 0.045f, 'Y', 1.0f, 6);
        }
        for (int i = 0; i < 6; i++) {
            m.Lathe(c + V3{0, 0.07f, 0.5f - 0.24f * static_cast<float>(i)}, {{0.07f, 0}, {0, 0.1f}}, 5, 'c');
        }
        b.kind = 0;
    }

    void Gate() { // the way out ahead: a fence of bamboo and the camp's name over the road
        constexpr float kZ = -24.0f;
        int n = 0;
        for (float x = -23.0f; x < 10.0f; x += 0.27f, n++) {
            if (std::abs(x) < 3.0f) {
                continue;
            }
            const float y = Land(x, kZ), h = Rand(n, 671, 2.3f, 2.8f), bent = Rand(n, 672, -0.05f, 0.05f);
            m.Bar({x, y - 0.2f, kZ + 0.05f * static_cast<float>(n % 2)}, {x + bent, y + h, kZ + 0.05f * static_cast<float>(n % 2)}, 0.10f, n % 3 ? 'B' : 'y', 0, 5);
        }
        for (const float s : {-1.0f, 1.0f}) {
            const float x0 = s < 0 ? -23.0f : 3.0f, x1 = s < 0 ? -3.0f : 10.0f;
            for (const float y : {0.7f, 1.8f}) {
                m.Bar({x0, y, kZ + 0.17f}, {x1, y, kZ + 0.17f}, 0.05f, 'N', 0, 5);
            }
            m.Bar({s * 3.0f, -0.1f, kZ}, {s * 3.0f, 7.4f, kZ}, 0.20f, 'N', 0, 9);
            m.Bar({s * 2.95f, 6.4f, kZ + 0.02f}, {s * 1.6f, 7.1f, kZ + 0.02f}, 0.08f, 'N', 0, 6);
            Bags({s * 4.4f, 0, kZ + 2.4f}, -1.1f, 1.1f, 1.1f, 3);
        }
        for (const float y : {6.95f, 7.25f}) {
            m.Bar({-3.7f, y, kZ}, {3.7f, y, kZ}, 0.13f, 'N', 0, 8);
        }
        b.cell = 0.6f;
        m.Box({-1.9f, 5.85f, kZ + 0.16f}, {1.9f, 6.82f, kZ + 0.24f}, 'N');
        m.Picture(-1.88f, 5.87f, kZ + 0.25f, 3.76f, 0.93f, kGoods, 0.004f, 0.504f, 0.996f, 0.746f);
        for (const float s : {-1.5f, 1.5f}) {
            m.Bar({s, 6.8f, kZ + 0.2f}, {s, 7.0f, kZ + 0.1f}, 0.02f, 'k', 0, 4);
        }
        Tower(-6.4f, -19.0f, 0);
        Tower(5.6f, -28.2f, 1);
    }

    void Helicopter() { // behind, on its pad, its nose to -X
        for (int i = 0; i < 28; i++) {
            const float a = static_cast<float>(i) * 2 * kPi / 28.0f;
            m.Ball({1.0f + std::sin(a) * 4.6f, 0.02f, 14.0f + std::cos(a) * 4.6f}, 0.16f, 'W', 0, 6);
        }
        m.place = {{1.0f, 0, 14.0f}, 3};
        const V3 h{0, 1.75f, 0};
        b.cell = 0.7f;
        const auto shell = [&](const V3& at, float wide, float tall, float back, float nose, char ink) { // longer behind than before
            m.Surface([=](float u, float v) -> V3 {
                const float a = u * 2 * kPi, e = (v - 0.5f) * kPi, c = std::pow(std::max(std::cos(e), 0.0f), 0.75f), zz = std::cos(a) * c;
                return at + V3{std::sin(a) * c * wide, std::sin(e) * tall, zz * (zz > 0 ? nose : back)};
            }, 20, 10, ink);
        };
        shell(h, 1.0f, 1.0f, 2.6f, 2.0f, 'v');
        shell(h + V3{0, 0.18f, 0.72f}, 0.90f, 0.80f, 0.8f, 1.26f, 'G');
        shell(h + V3{0, 0.95f, -0.5f}, 0.5f, 0.42f, 1.5f, 0.9f, 'V');
        m.Surface([=](float u, float v) -> V3 {
            const float a = u * 2 * kPi, r = 0.36f - 0.22f * v;
            return h + V3{std::cos(a) * r, 0.30f + 0.35f * v + std::sin(a) * r, -1.9f - 4.4f * v};
        }, 10, 3, 'v');
        for (const float s : {-1.0f, 1.0f}) {
            m.Flat(h + V3{s * 0.05f, 0.4f, -5.8f - s * 0.42f}, {0, 0, s * 0.85f}, {0, 1.35f, -0.5f}, 'v');
            m.Flat(h + V3{0.05f, 0.62f, -5.2f}, {s * 1.1f, 0, 0}, {0, 0, s > 0 ? -0.45f : 0.45f}, 'v');
            m.Bar(h + V3{s * 0.95f, -1.62f, -1.7f}, h + V3{s * 0.95f, -1.62f, 1.7f}, 0.055f, 'k', 0, 6);
            m.Bar(h + V3{s * 0.95f, -1.62f, 1.7f}, h + V3{s * 0.95f, -1.40f, 2.1f}, 0.055f, 'k', 0, 6);
            for (const float z : {-0.9f, 0.9f}) {
                m.Bar(h + V3{s * 0.95f, -1.62f, z}, h + V3{s * 0.55f, -0.75f, z}, 0.045f, 'k', 0, 6);
            }
            // the open door, and its white star
            m.Surface([=](float u, float v) -> V3 { const float w = s > 0 ? 1.0f - u : u; return h + V3{s * (1.012f - 0.20f * std::pow(std::abs(v * 1.3f - 0.65f), 2.0f)), -0.62f + 1.15f * v, -1.0f + 1.15f * w}; }, 2, 4, 'k');
        }
        m.Bar(h + V3{0, 1.25f, 0}, h + V3{0, 1.75f, 0}, 0.09f, 'd', 0, 8);
        m.place = {};
        b.kind = 5;
        const V3 hub{1.0f, 3.52f, 14.0f};
        for (int i = 0; i < 2; i++) {
            const V3 a = i ? V3{0, 0, -5.0f} : V3{5.0f, 0, 0}, c = i ? V3{-0.17f, 0, 0} : V3{0, 0, -0.17f}, up{0, 0.03f * static_cast<float>(i), 0};
            m.Flat(hub + up - a - c, a * 2.0f, c * 2.0f, 'k');
            m.Flat(hub + up - V3{0, 0.012f, 0} - a + c, a * 2.0f, c * -2.0f, 'k');
        }
        m.Ball(hub, 0.16f, 'd', 0, 8, {1, 0.6f, 1});
        b.kind = 0;
        for (int i = 0; i < 4; i++) {
            Drum(-3.4f - 0.64f * static_cast<float>(i % 2), 8.4f + 0.62f * static_cast<float>(i / 2), i % 2 ? 'o' : 'v');
        }
        Crate(5.6f, 0, 8.4f, 1.0f, 0.9f, 2, false);
        Crate(5.6f, 0.9f, 8.45f, 0.9f, 0.45f, 2, true);
        Crate(6.0f, 0, 9.7f, 1.0f, 0.9f, 1, false);
    }

    void Birds() {
        for (int i = -1; i <= 1; i++) {
            const float x = 3.0f * static_cast<float>(i);
            const char ink = i > 0 ? 'U' : 'R';
            const V3 p{x, 9.0f, 0};
            b.kind = 10;
            m.Ball(p, 0.17f, ink, 0, 8, {0.75f, 0.75f, 1.9f});
            m.Ball(p + V3{0, 0.09f, -0.34f}, 0.12f, ink, 0, 7);
            m.Ball(p + V3{0, 0.06f, -0.47f}, 0.06f, 'k', 0, 5, {0.7f, 1, 1.2f});
            for (const float s : {1.0f, -1.0f}) {
                m.Surface([=](float u, float v) -> V3 { return p + V3{(u - 0.5f) * s * 0.12f * (1 - 0.5f * v), 0.02f, 0.25f + 0.75f * v}; }, 1, 2, i > 0 ? 'Y' : 'U');
            }
            b.kind = 11;
            for (const float s : {-1.0f, 1.0f}) {
                for (const float side : {-1.0f, 1.0f}) {
                    m.Surface([=](float u, float v) -> V3 {
                        const float w = side * s > 0 ? v : 1.0f - v;
                        return p + V3{s * (0.06f + 0.72f * u), 0.04f, -0.18f + 0.10f * u * u + (0.42f - 0.24f * u) * w};
                    }, 3, 1, i > 0 ? 'U' : 'Y');
                }
            }
        }
        b.kind = 0;
    }

    /// Whether a plant may stand there.
    static bool Free(float x, float z) {
        const auto in = [&](float x0, float z0, float x1, float z1) { return x > x0 && x < x1 && z > z0 && z < z1; };
        return std::abs(x) > 3.0f && std::abs(x - River(z)) > 6.4f && !in(-13.2f, -17.0f, -2.0f, -0.5f) && !in(2, -15, 7, -4.5f) && !in(6, -11.2f, 16, -8.4f) && !in(-33, -23, -13.8f, -5) &&
               std::hypot(x - 1.0f, z - 14.0f) > 6.0f && !in(-10.5f, 6.5f, -5, 12.5f) && !in(-9, -21.6f, -3, -16.4f) && !in(3, -31, 8.2f, -25.5f) && !in(4.8f, -20.8f, 10.4f, -13.8f) &&
               std::abs(z + 24.0f) > 0.8f;
    }
    void Green() {
        int n = 0;
        for (const auto& [x, z, h] : {std::array{-7.6f, -16.0f, 7.6f}, std::array{-9.0f, -1.8f, 7.2f}, std::array{8.4f, -1.6f, 7.0f}, std::array{8.0f, -13.4f, 7.8f}, std::array{-15.0f, -24.6f, 8.6f},
                                      std::array{-8.6f, -27.5f, 8.4f}, std::array{9.8f, -24.0f, 8.8f}, std::array{8.6f, 3.4f, 7.4f}, std::array{-9.6f, 5.2f, 8.0f}, std::array{9.0f, 14.0f, 8.6f},
                                      std::array{-7.4f, 17.0f, 7.8f}, std::array{25.5f, -9.0f, 9.0f}, std::array{25.0f, -20.0f, 8.2f}, std::array{24.0f, 2.0f, 8.8f}, std::array{2.5f, 23.5f, 8.8f}}) {
            Palm(x, z, h, n++);
        }
        for (const auto& [x, z, h] : {std::array{-14.5f, -27.5f, 11.0f}, std::array{-17.0f, 0.5f, 12.0f}, std::array{-15.0f, 9.0f, 11.0f}, std::array{27.0f, -15.0f, 12.0f}, std::array{27.0f, -2.0f, 11.0f},
                                      std::array{-5.5f, -33.0f, 12.5f}, std::array{9.0f, -36.0f, 13.0f}, std::array{26.0f, -31.0f, 13.0f}, std::array{8.4f, 22.5f, 12.0f}, std::array{-6.0f, 25.0f, 12.0f},
                                      std::array{-14.0f, -36.0f, 13.0f}, std::array{26.0f, 12.0f, 12.0f}}) {
            Tree(x, z, h, n++);
        }
        for (const auto& [x, z, s] : {std::array{-7.4f, -4.4f, 1.0f}, std::array{-13.0f, -4.0f, 1.3f}, std::array{-7.6f, -10.3f, 1.05f}, std::array{8.8f, -7.0f, 0.8f}, std::array{6.6f, -2.0f, 1.0f},
                                      std::array{-8.0f, -21.6f, 1.2f}, std::array{4.6f, -20.4f, 1.0f}, std::array{10.2f, -15.0f, 1.2f}, std::array{-7.0f, 3.4f, 1.1f}, std::array{6.9f, 5.8f, 1.2f},
                                      std::array{-13.4f, -17.6f, 1.4f}, std::array{24.6f, -5.0f, 1.5f}, std::array{24.4f, -13.0f, 1.4f}, std::array{-4.2f, -29.0f, 1.4f}, std::array{8.6f, -30.0f, 1.4f},
                                      std::array{-11.4f, 13.0f, 1.3f}, std::array{8.0f, 18.5f, 1.3f}, std::array{-3.0f, 21.0f, 1.3f}}) {
            Banana(x, z, s, n++);
        }
        for (int i = 0; i < 200; i++) { // ferns where nobody walks
            const float a = Rand(i, 681, 0, 6.28f), d = Rand(i, 682, 4.5f, 26.0f), x = std::sin(a) * d, z = std::cos(a) * d - 7.0f;
            if (!Free(x, z)) {
                continue;
            }
            Fern(x, z, Rand(i, 683, 0.7f, 1.4f), i);
        }
        for (const auto& [x, z, s] : {std::array{-2.9f, -6.4f, 0.55f}, std::array{3.0f, -3.4f, 0.5f}, std::array{2.9f, -11.0f, 0.5f}, std::array{-2.8f, -16.4f, 0.6f}, std::array{3.0f, -17.2f, 0.65f},
                                      std::array{-6.3f, -5.8f, 0.7f}, std::array{6.4f, -10.9f, 0.7f}, std::array{-8.6f, -9.7f, 0.8f}, std::array{3.3f, 2.6f, 0.6f}, std::array{-3.4f, 2.2f, 0.65f}}) {
            Fern(x, z, s, 200 + n++);
        }
        b.kind = 2;
        for (int i = 0; i < 760; i++) { // tufts of grass
            const float a = Rand(i, 691, 0, 6.28f), d = 2.6f + 17.0f * std::pow(Rand(i, 692, 0, 1), 1.4f), x = std::sin(a) * d, z = std::cos(a) * d - 3.0f;
            const bool camp = x > -12.5f && x < -2.6f && z > -17.0f && z < -0.5f;
            if (std::abs(x) < 2.3f || std::abs(x - River(z)) < 6.6f || (camp && i % 4) || std::hypot(x - 1.0f, z - 14.0f) < 5.0f || z < -16.0f) {
                continue;
            }
            const float y = Land(x, z) - 0.02f;
            for (int k = 0; k < 4; k++) {
                const float t = Rand(i * 4 + k, 693, 0, 6.28f), h = Rand(i * 4 + k, 694, 0.12f, 0.34f), o = Rand(i * 4 + k, 695, 0, 0.1f);
                const V3 foot{x + std::sin(t) * o, y, z + std::cos(t) * o}, wide{std::cos(t) * 0.022f, 0, -std::sin(t) * 0.022f}, tip = foot + V3{std::sin(t) * h * 0.6f, h, std::cos(t) * h * 0.6f};
                const P2 ink = m.Colour(k % 2 ? 'l' : 'L');
                m.Slice(foot - wide, foot + wide, tip, ink, ink, ink, kPalette);
                m.Slice(foot + wide, foot - wide, tip, ink, ink, ink, kPalette);
            }
        }
        b.kind = 0;
        for (int i = 0; i < 125; i++) { // the thicket before the trees
            const float a = Rand(i, 696, 0, 6.28f), d = Rand(i, 697, 21, 36), x = std::sin(a) * d, z = std::cos(a) * d - 6.0f;
            if (Free(x, z) && !(std::abs(x) < 4.5f && z < 0)) {
                const float r = Rand(i, 698, 1.0f, 2.3f);
                Crown({x, Land(x, z) + r * 0.3f, z}, r, 0.75f, i);
            }
            if (i % 3 == 0) {
                const float bx = std::sin(a + 0.1f) * (d - 6), bz = std::cos(a + 0.1f) * (d - 6) - 6.0f;
                if (Free(bx, bz)) {
                    Banana(bx, bz, Rand(i, 699, 1.1f, 1.7f), 300 + i);
                }
            }
        }
        // reeds in the shallows
        b.kind = 2;
        for (int i = 0; i < 110; i++) {
            const float z = Rand(i, 684, -38, 20), s = i % 4 ? -1.0f : 1.0f, x = River(z) + s * Rand(i, 685, 5.7f, 6.5f);
            if (z > -12.4f && z < -7.6f && s < 0) {
                continue;
            }
            const float h = Rand(i, 686, 0.7f, 1.5f), y = Land(x, z) - 0.05f;
            m.Bar({x, y, z}, {x + Rand(i, 687, -0.15f, 0.15f), y + h, z}, 0.018f, 'l', 0, 3);
            if (i % 3 == 0) {
                m.Bar({x, y + h * 0.9f, z}, {x, y + h * 0.9f + 0.2f, z}, 0.04f, 'n', 0, 5);
            }
        }
        b.kind = 0;
    }
};

} // namespace

Scene3d MakeJungle() {
    SceneLook look;
    look.sun = {0.50f, 0.52f, -0.78f};
    look.sunlight = {2.5f, 1.75f, 0.95f};
    look.from_sky = {0.52f, 0.62f, 0.62f};
    look.from_ground = {0.26f, 0.28f, 0.15f};
    look.sky = {{{0.95f, 0.76f, 0.46f}, {0.72f, 0.72f, 0.56f}, {0.32f, 0.54f, 0.62f}, {0.13f, 0.32f, 0.52f}}};
    look.sun_glow = {0.55f, 0.36f, 0.12f};
    look.sun_disc = {1.0f, 0.95f, 0.75f};
    look.sun_height = 0.55f;
    look.sun_size = 0.0012f;
    look.clouds = 0.55f;
    look.fog = {0.72f, 0.68f, 0.48f};
    look.fog_thick = 0.20f;
    look.fog_height = 0.5f;
    look.haze = {0.52f, 0.60f, 0.40f};
    look.haze_rate = 0.0072f;
    look.move = kMove;
    look.change = kChange;
    look.gloss = kGloss;
    look.smooth = true;
    Builder b{look};
    for (const auto& [name, colour] : {std::pair{'W', Rgb{236, 230, 212}}, std::pair{'k', Rgb{38, 40, 36}}, std::pair{'d', Rgb{84, 86, 80}}, std::pair{'s', Rgb{160, 164, 160}},
                                       std::pair{'v', Rgb{100, 110, 62}}, std::pair{'V', Rgb{74, 84, 50}}, std::pair{'N', Rgb{118, 84, 54}}, std::pair{'n', Rgb{92, 68, 46}},
                                       std::pair{'a', Rgb{196, 174, 124}}, std::pair{'A', Rgb{170, 150, 104}}, std::pair{'l', Rgb{104, 150, 60}}, std::pair{'L', Rgb{72, 118, 44}}, std::pair{'q', Rgb{134, 134, 118}},
                                       std::pair{'h', Rgb{70, 104, 62}}, std::pair{'H', Rgb{84, 112, 92}}, std::pair{'B', Rgb{186, 162, 92}}, std::pair{'y', Rgb{146, 150, 76}},
                                       std::pair{'o', Rgb{178, 74, 40}}, std::pair{'Y', Rgb{250, 206, 72}}, std::pair{'O', Rgb{248, 132, 32}}, std::pair{'R', Rgb{226, 40, 34}},
                                       std::pair{'U', Rgb{36, 96, 220}}, std::pair{'g', Rgb{236, 232, 206}}, std::pair{'G', Rgb{70, 96, 104}}, std::pair{'c', Rgb{70, 88, 48}}}) {
        b.Ink(name, colour);
    }
    Jungle jungle{b, Maker{b}};
    jungle.Ground();
    jungle.Falls();
    jungle.Temple();
    jungle.Post();
    jungle.Shore();
    jungle.Gate();
    jungle.Helicopter();
    jungle.Birds();
    jungle.Green();
    std::vector<uint8_t> pages = FinePages(b.colours);
    PaintEarth({pages, kEarth});
    PaintThatch({pages, kThatch});
    PaintPlanks({pages, kPlanks});
    PaintTin({pages, kTin});
    PaintCamo({pages, kCamo});
    PaintGoods({pages, kGoods});
    PaintBroad({pages, kBroad});
    PaintFrond({pages, kFrond});
    PaintLeaves({pages, kLeaves});
    PaintBark({pages, kBark});
    PaintForest({pages, kForest});
    PaintStone({pages, kStone});
    TownMesh mesh = Finish(b, look);
    jungle.m.Add(mesh);
    return {std::move(mesh), std::move(pages), look, Canvas::kSide};
}

} // namespace FrameXr::Vis
