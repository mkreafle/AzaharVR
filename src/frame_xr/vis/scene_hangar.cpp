// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The secret hangar (scene_3d.h): a base in the desert at night, on alert: a saucer that came down,
// what was found in it, and the post that did not hold. All of it is made up for this scene.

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
constexpr TownTile kFloor = Tile(0), kWall = Tile(1), kRoof = Tile(2), kStrips = Tile(3), kHull = Tile(4), kPanels = Tile(5), kBlast = Tile(6),
                   kCrates = Tile(7), kDesert = Tile(8), kScreens = Tile(9), kTank = Tile(10), kBoards = Tile(11), kSlime = Tile(12);

// The hall, metres: from the open doors to the blast door, its eaves and the top of its roof.
constexpr float kHalf = 12.0f, kFar = -40.0f, kNear = 9.0f, kEaves = 6.0f, kTop = 9.8f;

// How a part changes: 1 to 3 the saucer's lights that chase, 4 a lamp that is not quite well, 5 a
// slow pulse, 6 eyes that blink, 7 what hangs in the tanks, 8 and 9 small lights that blink.
constexpr const char* kChange = R"(
if (kind >= 1 && kind <= 3) light *= fract(t * 0.5 - float(kind) / 3.0) < 0.4 ? 1.0 : 0.25;
if (kind == 4) light *= fract(sin(floor(t * 13.0)) * 43758.5) < 0.4 && fract(t * 0.07) < 0.3 ? 0.2 : 1.0;
if (kind == 5) light *= 0.72 + 0.28 * sin(t * 1.2566371);
if (kind == 6) light *= fract(t * 0.23) < 0.04 || fract(t * 0.23 + 0.09) < 0.03 ? 0.0 : 1.0;
if (kind == 7) uv.y += 0.010 * sin(t * 0.6283185 + p.z);
if (kind == 8) light *= fract(t * 0.7) < 0.5 ? 1.0 : 0.15;
if (kind == 9) light *= fract(t * 1.3 + 0.4) < 0.3 ? 1.0 : 0.15;
)";

// The screens (kScreens, uv.x from 4 on), the bubbles in the tanks, wet concrete, and the red
// lamps that go round: their light falls on everything, from the four corners of the hall.
constexpr const char* kGloss = R"(
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
vec3 monitor(int what, vec2 q, float t) {
    vec3 green = vec3(0.15, 1.0, 0.35), c = vec3(0.0, 0.035, 0.02);
    if (what == 0) { // something comes nearer
        vec2 p = (q - 0.5) * 2.0;
        float d = length(p), a = atan(p.y, p.x), sweep = fract((a - t * 1.5) / 6.2831853);
        c += green * (smoothstep(0.03, 0.0, abs(d - 0.45)) + smoothstep(0.03, 0.0, abs(d - 0.9)) + smoothstep(0.015, 0.0, min(abs(p.x), abs(p.y)))) * 0.3 * step(d, 0.93);
        c += green * sweep * sweep * sweep * 0.7 * step(d, 0.9);
        for (int k = 0; k < 3; k++) {
            float b = float(k) * 2.1 + 0.6, r = 0.8 - 0.6 * fract(t * 0.05 + float(k) * 0.31);
            c += vec3(1.0, 0.35, 0.2) * smoothstep(0.08, 0.04, length(p - r * vec2(cos(b), sin(b)))) * step(0.3, fract(t * 1.5));
        }
    } else if (what == 1) { // lines of a report
        vec2 g = vec2(q.x * 26.0, q.y * 16.0 + floor(t * 3.0));
        float n = hash(vec2(7.0, floor(g.y))), on = step(g.x, 4.0 + n * 20.0) * step(0.22, hash(floor(g))) * step(0.3, fract(g.y));
        c += green * on * 0.75;
    } else if (what == 2) { // a heart that is not one of ours
        float x = fract(q.x - t * 0.25) * 6.0, y = 0.0;
        y = 0.32 * exp(-pow((x - 2.0) * 7.0, 2.0)) - 0.2 * exp(-pow((x - 2.35) * 8.0, 2.0)) + 0.22 * exp(-pow((x - 3.1) * 6.0, 2.0)) + 0.02 * sin(x * 21.0);
        c += vec3(0.0, 0.12, 0.06) * max(step(0.93, fract(q.x * 10.0)), step(0.93, fract(q.y * 8.0)));
        c += vec3(0.3, 1.0, 0.8) * smoothstep(0.03, 0.0, abs(0.55 - q.y - y));
    } else if (what == 3) { // a helix of three strands
        for (int k = 0; k < 3; k++) {
            float w = sin(q.y * 9.0 + t * 1.2566371 + float(k) * 2.094), x = 0.5 + 0.26 * w;
            vec3 one = k == 0 ? vec3(0.3, 0.9, 1.0) : k == 1 ? vec3(0.9, 0.3, 1.0) : green;
            c += one * smoothstep(0.05, 0.02, abs(q.x - x));
            c += one * 0.35 * step(fract(q.y * 12.0), 0.2) * step(min(x, 0.5), q.x) * step(q.x, max(x, 0.5));
        }
    } else { // the alarm
        float on = step(0.5, fract(t));
        vec2 p = q - vec2(0.5, 0.47);
        float edge = max(abs(p.x) * 1.73 + p.y * -1.0, p.y * 1.0 + 0.0);
        c = mix(vec3(0.10, 0.0, 0.0), vec3(1.0, 0.10, 0.05), on);
        float tri = max(abs(p.x) * 1.5 - (p.y + 0.3) * 0.75, p.y - 0.26);
        c = mix(c, on > 0.5 ? vec3(1.0, 0.85, 0.2) : vec3(0.7, 0.3, 0.05), step(tri, 0.0) * step(edge, 9.0));
        c = mix(c, vec3(0.06, 0.0, 0.0), step(abs(p.x), 0.035) * step(abs(p.y - 0.0), 0.11) + step(length(p - vec2(0.0, 0.185)), 0.04));
    }
    vec2 edge = q * (1.0 - q);
    return c * smoothstep(0.0, 0.02, min(edge.x, edge.y)) * (0.85 + 0.15 * step(0.5, fract(q.y * 48.0)));
}
vec3 gloss(vec3 c, vec3 at, vec3 dir, vec3 n, int tile, vec2 uv, float t) {
    if (tile == 9 && uv.x >= 4.0) return monitor(int(uv.x) - 4, vec2(fract(uv.x), uv.y), t) * 1.1;
    if (tile == 10) { // bubbles go up; the glass shines at its sides
        vec2 g = vec2(uv.x * 14.0, uv.y * 9.0 + t * 0.7);
        vec2 cell = floor(g), f = fract(g) - 0.5;
        float r = 0.08 + 0.16 * hash(cell), d = length((f - 0.3 * vec2(sin(t + cell.x * 3.0), 0.0)) * vec2(0.8, 1.0));
        if (hash(cell + 3.0) < 0.35) c += vec3(0.25, 0.7, 0.45) * smoothstep(r, r - 0.05, d) * (0.4 + 0.6 * smoothstep(r - 0.09, r - 0.02, d));
        float rim = 1.0 - abs(dot(dir, n));
        return c + vec3(0.25, 0.9, 0.55) * rim * rim * 0.6;
    }
    if (tile == 0) {
        float wet = smoothstep(0.25, 0.55, sin(at.x * 0.9 + 1.7 * sin(at.z * 0.47)) * sin(at.z * 0.63 + 1.0));
        vec3 r = reflect(dir, n), h = at + r * ((6.2 - at.y) / max(r.y, 0.02));
        vec2 lamp = vec2(abs(h.x) - 5.0, mod(h.z, 6.0) - 3.0);
        float f = 1.0 - clamp(-dot(dir, n), 0.0, 1.0);
        vec3 s = vec3(0.03, 0.04, 0.06) + vec3(1.0, 0.95, 0.8) * smoothstep(0.7, 0.1, length(lamp)) * step(-38.0, h.z) * step(h.z, 8.0);
        s += vec3(0.15, 0.6, 0.3) * smoothstep(5.0, 1.0, length(at.xz + r.xz * 4.0 - vec2(0.0, -31.0)));
        c = mix(c * (1.0 - 0.45 * wet), s, wet * (0.12 + 0.75 * f * f * f));
    }
    if (tile == 4) {
        float f = 1.0 - clamp(-dot(dir, n), 0.0, 1.0);
        c += vec3(0.20, 0.30, 0.34) * f * f * f;
    }
    float red = 0.0;
    for (int k = 0; k < 2; k++) { // one turn in 2.5 s
        vec3 d = vec3(abs(at.x) - 11.5, at.y - 5.3, at.z - (k == 0 ? -7.0 : -25.0));
        float a = t * 2.5132741 + float(k) * 1.9, far = dot(d, d);
        vec2 beam = vec2(cos(a), sin(a));
        float on = max(dot(d.xz, beam) / sqrt(dot(d.xz, d.xz) + 0.2), 0.0);
        on *= on; on *= on; on *= on;
        float side = at.x < 0.0 ? n.x : -n.x; // the hall is mirrored, and so is the side
        float faces = clamp(-(d.x * -side + d.y * n.y + d.z * n.z) / sqrt(far + 0.01) + 0.25, 0.0, 1.0);
        red += on * faces * 16.0 / (1.0 + 0.05 * far);
    }
    return c + (c * vec3(1.3, 0.10, 0.06) + vec3(0.014, 0.0, 0.0)) * red;
}
)";

// ---- Its pictures ----

constexpr Rgb kInk{14, 16, 22}, kSteel{120, 130, 142}, kBone{232, 228, 208}, kYellow{244, 188, 36}, kRed{208, 40, 32}, kGoo{120, 255, 120},
    kArmy{84, 96, 60}, kRust{136, 76, 44}, kWhite{255, 255, 255};

/// Slanted black and yellow.
void Hazard(Canvas& c, float x, float y, float w, float h, float every = 24) {
    c.Clip(x, y, w, h);
    c.Box(x, y, w, h, kYellow);
    for (float a = x - h - every; a < x + w; a += every) {
        c.Poly({{a, y + h}, {a + every * 0.5f, y + h}, {a + every * 0.5f + h, y}, {a + h, y}}, kInk);
    }
    c.All();
}
void Cracks(Canvas& c, int seed, int count, Rgb ink, float alpha) {
    for (int k = 0; k < count; k++) {
        P2 at{20 + Chance(k, seed) * 216, 20 + Chance(k, seed + 1) * 216};
        for (int s = 0; s < 7; s++) {
            const P2 to{at[0] + (Chance(k * 9 + s, seed + 2) - 0.4f) * 24, at[1] + (Chance(k * 9 + s, seed + 3) - 0.5f) * 24};
            c.Line(at, to, 0.9f, ink, alpha);
            at = to;
        }
    }
}

void PaintFloor(Canvas c) { // 6 m
    c.Box(0, 0, 256, 256, {112, 114, 118});
    for (int i = 0; i < 26; i++) {
        c.Oval(Chance(i, 201) * 256, Chance(i, 202) * 256, 14 + Chance(i, 203) * 30, 10 + Chance(i, 204) * 24, i % 2 ? Rgb{92, 94, 100} : Rgb{130, 130, 130}, 0.18f, 22);
    }
    for (int i = 0; i < 6; i++) {
        c.Oval(40 + Chance(i, 205) * 176, 40 + Chance(i, 206) * 176, 6 + Chance(i, 207) * 13, 5 + Chance(i, 208) * 11, {34, 32, 36}, 0.45f, 8);
    }
    Cracks(c, 210, 3, {60, 60, 66}, 0.35f);
    for (const float s : {0.0f, 128.0f}) { // slabs
        c.Box(s, 0, 2.4f, 256, {56, 58, 64});
        c.Box(0, s, 256, 2.4f, {56, 58, 64});
        c.Box(s + 2.4f, 0, 1.2f, 256, {144, 146, 148}, 0.5f);
        c.Box(0, s + 2.4f, 256, 1.2f, {144, 146, 148}, 0.5f);
    }
    c.Grain(9, 3);
}
void PaintWall(Canvas c) { // 4 m wide, from the floor to the eaves
    for (int x = 0; x < 256; x++) {
        const float f = 0.5f + 0.5f * std::sin(static_cast<float>(x) / 256.0f * 6.2831853f * 16);
        const auto lit = [f](float v) { return static_cast<int>(v * (0.62f + 0.38f * f)); };
        c.Box(static_cast<float>(x), 0, 1, 256, {lit(104), lit(120), lit(128)});
    }
    for (int i = 0; i < 26; i++) { // rust runs down
        const float x = Chance(i, 221) * 250, y = 14 + Chance(i, 222) * 130;
        c.Box(x, y, 2 + Chance(i, 223) * 5, 24 + Chance(i, 224) * 60, kRust, 0.3f, 1.5f);
    }
    for (const float y : {0.0f, 84.0f, 168.0f}) {
        c.Box(0, y, 256, 7, {70, 80, 90});
        c.Box(0, y, 256, 2, {150, 162, 170});
        for (int i = 0; i < 16; i++) {
            c.Oval(static_cast<float>(i) * 16 + 8, y + 4, 1.6f, 1.6f, {176, 186, 190});
        }
    }
    c.Fade(0, 176, 256, 80, {58, 70, 66}, {40, 46, 46});
    c.Box(0, 174, 256, 3, {224, 176, 48});
    for (int i = 0; i < 4; i++) {
        c.Box(static_cast<float>(i) * 64, 177, 2, 79, {28, 32, 34});
    }
    c.Grain(8, 4);
}
void PaintRoof(Canvas c) {
    for (int x = 0; x < 256; x++) {
        const float f = 0.5f + 0.5f * std::sin(static_cast<float>(x) / 256.0f * 6.2831853f * 16);
        const auto lit = [f](float v) { return static_cast<int>(v * (0.6f + 0.4f * f)); };
        c.Box(static_cast<float>(x), 0, 1, 256, {lit(66), lit(74), lit(88)});
    }
    c.Box(0, 0, 256, 4, {34, 38, 48});
    c.Box(0, 128, 256, 4, {34, 38, 48});
    c.Grain(7, 5);
}
void PaintStrips(Canvas c) {
    Hazard(c, 0, 0, 256, 64, 64);
    const auto sign = [&](float y, std::string_view text, Rgb ground, Rgb ink, float h) {
        c.Box(0, y, 256, 64, ground);
        c.Box(4, y + 4, 248, 56, ink);
        c.Box(7, y + 7, 242, 50, ground);
        c.Text(text, 128, y + 32 - h * 0.5f, h, h * 0.17f, ink);
    };
    sign(64, "HANGAR 51", {28, 34, 44}, kBone, 24);
    sign(128, "RESTRICTED", kRed, kWhite, 21);
    sign(192, "BIOHAZARD", kYellow, kInk, 24);
    Cracks(c, 230, 6, {60, 50, 44}, 0.35f);
}
void PaintHull(Canvas c) { // once round an eighth of the saucer
    c.Fade(0, 0, 256, 256, {148, 164, 172}, {92, 106, 118});
    for (int i = 0; i < 40; i++) {
        c.Oval(Chance(i, 241) * 256, Chance(i, 242) * 256, 20, 9, i % 2 ? Rgb{184, 198, 204} : Rgb{76, 88, 100}, 0.12f, 14);
    }
    for (const float y : {40.0f, 104.0f, 176.0f, 236.0f}) {
        c.Box(0, y, 256, 2.4f, {38, 46, 56});
        c.Box(0, y + 2.4f, 256, 1.2f, {204, 216, 220}, 0.6f);
    }
    for (int i = 0; i < 6; i++) {
        c.Box(static_cast<float>(i) * 42.67f, i % 2 ? 40.0f : 104.0f, 2, i % 2 ? 64.0f : 72.0f, {38, 46, 56});
    }
    for (int i = 0; i < 9; i++) { // their writing: rings, strokes and dots
        const float x = 16 + static_cast<float>(i) * 28, y = 206;
        const Rgb glyph{120, 240, 200};
        if (i % 3 == 0) {
            c.Ring(x, y, 8, 2.4f, glyph);
            c.Oval(x, y, 2.4f, 2.4f, glyph);
        } else if (i % 3 == 1) {
            c.Way({{x - 7, y + 8}, {x, y - 9}, {x + 7, y + 8}}, 2.4f, glyph);
            c.Oval(x, y + 6, 2, 2, glyph);
        } else {
            c.Line({x - 6, y - 8}, {x - 6, y + 8}, 2.4f, glyph);
            c.Line({x - 6, y}, {x + 7, y - 6}, 2.4f, glyph);
            c.Oval(x + 6, y + 6, 2.2f, 2.2f, glyph);
        }
    }
    for (int i = 0; i < 7; i++) { // scorched
        c.Oval(Chance(i, 245) * 256, Chance(i, 246) * 170, 18, 12, {22, 20, 24}, 0.35f, 16);
    }
    c.Grain(5, 6);
}
void PaintPanels(Canvas c) { // knobs and keys above, racks with small lamps below
    c.Box(0, 0, 256, 128, {78, 88, 92});
    const std::array<Rgb, 4> lamps{{{255, 72, 56}, {255, 200, 64}, {96, 255, 128}, {96, 192, 255}}};
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 12; i++) {
            const float x = 12 + static_cast<float>(i) * 20, y = 12 + static_cast<float>(j) * 24;
            const float n = Chance(i * 7 + j, 251);
            if (j == 3) {
                c.Box(x - 7, y, 14, 12, {32, 36, 42}, 1, 2);
                c.Box(x - 6, y, 12, 8, {180, 184, 176}, 1, 2);
            } else if (n < 0.5f) {
                c.Box(x - 6, y, 12, 10, {28, 30, 36}, 1, 2);
                c.Box(x - 4, y + 2, 8, 6, lamps[static_cast<std::size_t>(n * 8)]);
            } else {
                c.Oval(x, y + 5, 7, 7, {28, 30, 36});
                c.Oval(x, y + 5, 5, 5, {150, 156, 160});
                c.Line({x, y + 5}, {x + 4, y + 1}, 1.6f, kRed);
            }
        }
    }
    c.Box(0, 128, 256, 128, {38, 44, 52});
    for (int j = 0; j < 8; j++) {
        const float y = 130 + static_cast<float>(j) * 16;
        c.Box(4, y, 248, 13, {24, 28, 34});
        c.Box(4, y, 248, 1.4f, {84, 96, 108});
        for (int i = 0; i < 20; i++) {
            const float n = Chance(i * 3 + j * 41, 252);
            if (n < 0.55f) {
                c.Box(12 + static_cast<float>(i) * 12, y + 5, 5, 3.4f, lamps[static_cast<std::size_t>(n * 7.2f)]);
            }
        }
    }
}
void PaintBlast(Canvas c) { // the door in full: 8 x 5 m
    c.Fade(0, 0, 256, 256, {116, 124, 130}, {78, 84, 92});
    for (int i = 0; i < 4; i++) {
        c.Box(static_cast<float>(i) * 64, 0, 5, 256, {52, 58, 66});
        c.Box(static_cast<float>(i) * 64 + 5, 0, 2, 256, {160, 168, 172}, 0.6f);
        for (int j = 0; j < 10; j++) {
            c.Oval(static_cast<float>(i) * 64 + 13, 14 + static_cast<float>(j) * 25, 3, 4, {166, 172, 176});
        }
    }
    c.Box(126, 0, 5, 256, kInk);
    c.Text("51", 128, 66, 112, 27, {40, 44, 52}, 0.8f, 5);
    c.Text("51", 128, 62, 112, 22, kBone);
    Hazard(c, 0, 214, 256, 42, 40);
    for (int i = 0; i < 4; i++) { // something wanted out
        const float x = 164 + static_cast<float>(i) * 13;
        c.Line({x, 34}, {x - 26, 132}, 5, {30, 32, 38});
        c.Line({x + 2, 34}, {x - 24, 132}, 1.6f, {212, 218, 220});
    }
    for (int i = 0; i < 12; i++) {
        c.Box(Chance(i, 261) * 250, Chance(i, 262) * 150, 4, 50, kRust, 0.35f, 1.5f);
    }
    c.Grain(7, 7);
}
void PaintCrates(Canvas c) {
    // left: a crate of boards; right: an army case
    c.Clip(0, 0, 128, 256);
    for (int i = 0; i < 8; i++) {
        const int d = static_cast<int>(Chance(i, 271) * 24);
        c.Box(static_cast<float>(i) * 16, 0, 16, 256, {150 + d, 112 + d, 66 + d});
        c.Box(static_cast<float>(i) * 16, 0, 1.6f, 256, {70, 46, 24});
    }
    for (const float y : {0.0f, 112.0f, 224.0f}) {
        c.Box(0, y, 128, 32, {176, 134, 82});
        c.Box(0, y + 30, 128, 2, {70, 46, 24});
        c.Oval(8, y + 15, 3, 3, {80, 80, 84});
        c.Oval(120, y + 15, 3, 3, {80, 80, 84});
    }
    c.Text("DO NOT", 64, 56, 17, 4, {56, 24, 18});
    c.Text("OPEN", 64, 82, 17, 4, {56, 24, 18});
    c.Clip(128, 0, 128, 256);
    c.Fade(128, 0, 128, 256, {98, 112, 70}, {70, 80, 50});
    for (const float y : {4.0f, 246.0f}) {
        c.Box(128, y, 128, 5, {48, 54, 36});
    }
    c.Box(132, 0, 5, 256, {48, 54, 36});
    c.Box(247, 0, 5, 256, {48, 54, 36});
    c.Text("TOP", 192, 72, 26, 6, kYellow);
    c.Text("SECRET", 192, 110, 21, 5, kYellow);
    c.Box(160, 170, 64, 10, {40, 44, 32}, 1, 4);
    c.All();
    c.Grain(7, 8);
}
void PaintDesert(Canvas c) {
    c.Fade(0, 0, 256, 176, {8, 12, 40}, {64, 60, 108});
    for (int i = 0; i < 150; i++) {
        const float r = 0.5f + Chance(i, 281) * 0.7f;
        c.Oval(Chance(i, 282) * 256, Chance(i, 283) * 130, r, r, i % 4 ? kWhite : Rgb{160, 200, 255}, 0.4f + 0.6f * Chance(i, 284));
    }
    c.Oval(62, 48, 40, 40, {190, 210, 255}, 0.10f, 26);
    c.Oval(62, 48, 15, 15, {236, 240, 232});
    c.Oval(57, 44, 4, 3, {200, 206, 204});
    c.Oval(67, 53, 3, 3, {200, 206, 204});
    c.Poly({{0, 178}, {0, 140}, {34, 138}, {42, 120}, {92, 118}, {100, 150}, {136, 156}, {168, 154}, {176, 128}, {214, 126}, {224, 146}, {256, 140}, {256, 178}}, {34, 30, 62});
    c.Poly({{0, 180}, {30, 164}, {90, 170}, {150, 163}, {210, 170}, {256, 162}, {256, 180}}, {24, 24, 46});
    c.Fade(0, 174, 256, 82, {70, 68, 88}, {104, 98, 104});
    for (int i = 0; i < 40; i++) {
        c.Oval(Chance(i, 285) * 256, 182 + Chance(i, 286) * 70, 4 + Chance(i, 287) * 5, 1.6f, {44, 46, 62}, 0.7f);
    }
    for (int i = 0; i < 26; i++) { // the fence
        c.Box(static_cast<float>(i) * 10, 158, 1.2f, 26, {128, 134, 148});
    }
    for (const float y : {160.0f, 168.0f, 176.0f}) {
        c.Box(0, y, 256, 0.9f, {128, 134, 148}, 0.7f);
    }
    c.Way({{196, 178}, {204, 100}, {212, 178}}, 1.6f, {150, 154, 168}); // a mast
    for (int i = 0; i < 5; i++) {
        const float y = 116 + static_cast<float>(i) * 13, w = 1.6f + static_cast<float>(i) * 1.3f;
        c.Line({204 - w, y}, {204 + w, y}, 1.0f, {150, 154, 168});
    }
    c.Oval(204, 99, 6, 6, kRed, 0.5f, 6);
    c.Oval(204, 99, 2, 2, {255, 120, 100});
}
void PaintTank(Canvas c) { // the front half of a tank; what is in it is its own
    c.Fade(0, 0, 256, 256, {40, 176, 104}, {20, 104, 72});
    c.Oval(128, 120, 90, 110, {130, 255, 170}, 0.25f, 60);
    const Rgb skin{24, 62, 56}, lit{58, 124, 100};
    c.Way({{128, 150}, {126, 190}, {142, 216}, {166, 210}, {162, 190}, {148, 192}}, 11, skin); // a tail that curls
    c.Oval(128, 132, 21, 34, skin);
    for (const float s : {-1.0f, 1.0f}) {
        c.Way({{128 + s * 15, 112}, {128 + s * 38, 130}, {128 + s * 26, 154}}, 7, skin);
        for (int k = -1; k <= 1; k++) {
            c.Line({128 + s * 26, 154}, {128 + s * 24 + static_cast<float>(k) * 6, 170}, 3, skin);
        }
        c.Way({{128 + s * 10, 158}, {128 + s * 24, 180}, {128 + s * 14, 202}}, 8, skin);
    }
    c.Oval(128, 70, 40, 31, skin);
    c.Oval(128, 88, 23, 19, skin);
    c.Oval(116, 52, 17, 8, lit, 0.5f, 8);
    c.Oval(122, 122, 8, 16, lit, 0.4f, 8);
    for (const auto& [x, y, r] : {std::array{108.0f, 78.0f, 9.0f}, std::array{148.0f, 78.0f, 9.0f}, std::array{128.0f, 56.0f, 6.5f}}) { // three eyes
        c.Oval(x, y, r * 1.8f, r * 1.5f, {255, 230, 80}, 0.35f, 9);
        c.Oval(x, y, r, r * 0.8f, {255, 228, 84});
        c.Oval(x, y, r * 0.22f, r * 0.75f, kInk);
    }
    for (int i = 0; i < 5; i++) {
        c.Box(118 + static_cast<float>(i) * 4.6f, 96, 2, 5, lit);
    }
}
void PaintBoards(Canvas c) {
    // a board of cork with the case on it, a map, a board of chalk, and lockers
    c.Box(0, 0, 128, 128, {156, 112, 68});
    c.Clip(0, 0, 128, 128);
    const std::array<P2, 6> notes{{{10, 12}, {52, 8}, {92, 16}, {16, 66}, {58, 58}, {94, 74}}};
    for (std::size_t i = 0; i < notes.size(); i++) {
        const auto [x, y] = notes[i];
        c.Box(x + 2, y + 2, 28, 34, {60, 40, 24}, 0.5f);
        c.Box(x, y, 28, 34, i % 2 ? kBone : Rgb{56, 62, 70});
        if (i % 2) {
            for (int k = 0; k < 6; k++) {
                c.Box(x + 4, y + 6 + static_cast<float>(k) * 4.4f, 14 + Chance(k, 291) * 7, 1.6f, {90, 84, 80});
            }
        } else {
            c.Oval(x + 14, y + 18, 10, 3.4f, {200, 212, 216});
            c.Oval(x + 14, y + 14, 5, 4, {150, 236, 180});
        }
    }
    c.Way({{24, 14}, {66, 10}, {106, 18}, {72, 60}, {30, 68}, {108, 76}}, 1.5f, kRed);
    c.Clip(128, 0, 128, 128);
    c.Box(128, 0, 128, 128, {196, 184, 140});
    for (int k = 0; k < 7; k++) {
        c.Ring(180, 60, 9 + static_cast<float>(k) * 9, 1.2f, {140, 116, 72}, 0.7f);
    }
    c.Line({170, 50}, {190, 70}, 4, kRed);
    c.Line({190, 50}, {170, 70}, 4, kRed);
    c.Line({128, 100}, {256, 84}, 3, {96, 110, 130});
    c.Clip(0, 128, 128, 128);
    c.Box(0, 128, 128, 128, {36, 56, 48});
    c.Text("E MC3", 34, 140, 14, 2, {216, 226, 216});
    c.Ring(88, 164, 20, 1.6f, {216, 226, 216});
    c.Oval(88, 164, 3, 3, {216, 226, 216});
    c.Way({{12, 220}, {30, 190}, {44, 214}, {60, 184}, {78, 226}, {116, 206}}, 1.8f, {250, 220, 120});
    c.Text("WHO", 92, 232, 12, 2, {255, 160, 150});
    c.Clip(128, 128, 128, 128);
    for (int i = 0; i < 3; i++) {
        const float x = 128 + static_cast<float>(i) * 42.7f;
        c.Box(x, 128, 42.7f, 128, {74, 88, 70});
        c.Box(x, 128, 2, 128, {30, 36, 30});
        for (int k = 0; k < 4; k++) {
            c.Box(x + 10, 140 + static_cast<float>(k) * 5, 22, 2, {34, 40, 34});
        }
        c.Box(x + 33, 188, 4, 12, {176, 180, 168});
    }
    c.All();
    c.Grain(5, 9);
}
void PaintSlime(Canvas c) {
    c.Fade(0, 0, 256, 256, {92, 60, 108}, {52, 36, 72});
    for (int i = 0; i < 60; i++) {
        const float x = Chance(i, 301) * 256, y = Chance(i, 302) * 256, r = 8 + Chance(i, 303) * 18;
        c.Oval(x, y, r, r * 0.8f, {40, 24, 56}, 0.7f, 4);
        c.Oval(x - 1, y - 1, r * 0.8f, r * 0.62f, i % 5 ? Rgb{124, 76, 140} : Rgb{104, 200, 112}, 0.75f, 5);
        c.Oval(x - r * 0.3f, y - r * 0.3f, r * 0.25f, r * 0.16f, {228, 200, 236}, 0.7f, 3);
    }
}

// ---- What stands in it ----

struct Hangar {
    Builder& b;
    Maker m;

    /// Height of the roof over x.
    static float Roof(float x) {
        return kEaves + (kTop - kEaves) * std::sqrt(std::max(0.0f, 1.0f - x * x / (kHalf * kHalf)));
    }

    void Hall() {
        const auto quad = [&](const V3& at, const V3& right, const V3& up, TownTile tile, float u, float v, float cell) {
            b.cell = cell;
            b.Picture(at, right, up, tile, 0, 0, u, v);
        };
        quad({-kHalf, 0, 5.0f}, {2 * kHalf, 0, 0}, {0, 0, -21.0f}, kFloor, 4, 3.5f, 0.6f);
        quad({-kHalf, 0, kNear}, {2 * kHalf, 0, 0}, {0, 0, 5.0f - kNear}, kFloor, 4, 0.667f, 0.9f);
        quad({-kHalf, 0, -16.0f}, {2 * kHalf, 0, 0}, {0, 0, -24.0f}, kFloor, 4, 4, 0.9f);
        const float along = (kNear - kFar) / 4.0f;
        quad({-kHalf, 0, kNear}, {0, 0, kFar - kNear}, {0, kEaves, 0}, kWall, along, 1, 0.9f);
        quad({kHalf, 0, kFar}, {0, 0, kNear - kFar}, {0, kEaves, 0}, kWall, along, 1, 0.9f);
        // the ends: beside and over the open doors, and all of the near one
        constexpr float kWide = 9.6f, kHigh = 6.9f;
        quad({-kHalf, 0, kFar}, {kHalf - kWide, 0, 0}, {0, kEaves, 0}, kWall, 1, 1, 0.9f);
        quad({kWide, 0, kFar}, {kHalf - kWide, 0, 0}, {0, kEaves, 0}, kWall, 1, 1, 0.9f);
        quad({kHalf, 0, kNear}, {-2 * kHalf, 0, 0}, {0, kEaves, 0}, kWall, 6, 1, 0.9f);
        for (const float z : {kFar, kNear}) { // the gables, under the roof's bow
            m.Surface([&](float u, float v) -> V3 {
                const float x = (u - 0.5f) * 2 * kHalf * (z < 0 ? 1.0f : -1.0f), foot = z < 0 && std::abs(x) < kWide - 0.01f ? kHigh : kEaves;
                return {x, foot + (std::max(Roof(x), foot) - foot) * v, z};
            }, 24, 2, kRoof, {0, 0}, {6, 1});
        }
        m.Surface([](float u, float v) -> V3 {
            const float a = (u - 0.5f) * 3.1415927f;
            return {std::sin(a) * kHalf, kEaves + std::cos(a) * (kTop - kEaves), kFar + v * (kNear - kFar)};
        }, 16, 30, kRoof, {0, 0}, {8, along});
        // steel bows, each of two chords and what ties them
        for (float z = kFar + 0.37f; z <= kNear; z += 6.05f) {
            const auto on = [&](int i, float in) -> V3 {
                const float a = (static_cast<float>(i) / 12.0f - 0.5f) * 3.1415927f;
                return {std::sin(a) * (kHalf - in), kEaves + std::cos(a) * (kTop - kEaves - in) - (i == 0 || i == 12 ? 0.3f : 0.0f), z};
            };
            for (int i = 0; i < 12; i++) {
                m.Bar(on(i, 0.12f), on(i + 1, 0.12f), 0.07f, 'S', 0, 4);
                m.Bar(on(i, 0.75f), on(i + 1, 0.75f), 0.05f, 'S', 0, 4);
                m.Bar(on(i, i % 2 ? 0.12f : 0.75f), on(i + 1, i % 2 ? 0.75f : 0.12f), 0.03f, 'S', 0, 4);
            }
            for (const float s : {-1.0f, 1.0f}) { // and their feet
                m.Box({s * (kHalf - 0.2f) - 0.18f, 0, z - 0.14f}, {s * (kHalf - 0.2f) + 0.18f, kEaves, z + 0.14f}, 'S');
            }
        }
        // the night outside, and the doors slid to the sides
        b.cell = 4.0f;
        m.Picture(-30.0f, -5.0f, kFar - 26.0f, 60.0f, 24.0f, kDesert, 0, 0, 1, 1, 1.25f);
        quad({-30.0f, -0.02f, kFar}, {60.0f, 0, 0}, {0, 0, -26.0f}, kFloor, 10, 4.3f, 3.0f);
        b.Light({0, 5.0f, kFar - 3.0f}, {0.30f, 0.40f, 0.70f}, 7.0f);
        for (const float s : {-1.0f, 1.0f}) {
            m.Box({s * 10.7f - 1.2f, 0, kFar + 0.15f}, {s * 10.7f + 1.2f, kHigh, kFar + 0.45f}, 'S');
            m.Picture(s * 10.7f - 1.1f, 0.1f, kFar + 0.46f, 2.2f, 0.7f, kStrips, 0, 0, 1, 0.25f);
            for (int i = 1; i < 5; i++) {
                m.Box({s * 10.7f - 1.1f, static_cast<float>(i) * 1.3f, kFar + 0.45f}, {s * 10.7f + 1.1f, static_cast<float>(i) * 1.3f + 0.12f, kFar + 0.52f}, 'D');
            }
        }
        m.Box({-9.7f, kHigh, kFar + 0.05f}, {9.7f, kHigh + 0.35f, kFar + 0.6f}, 'y');
        m.Picture(-3.2f, kHigh + 0.5f, kFar + 0.4f, 6.4f, 1.6f, kStrips, 0, 0.25f, 1, 0.5f, 0.9f);
        // lines on the ground that lead to it
        for (const float s : {-1.0f, 1.0f}) {
            const float x = s * 2.6f;
            for (float z = 4.0f; z > -24.0f; z -= 4.0f) {
                b.cell = 1.0f;
                b.Picture({x + 0.14f, 0.009f, z}, {0, 0, -4.0f}, {-0.28f, 0, 0}, kStrips, 0, 0.02f, 3.0f, 0.23f);
            }
        }
        // lamps in rows
        for (const float s : {-1.0f, 1.0f}) {
            int n = 0;
            for (float z = 6.0f; z > kFar; z -= 6.0f, n++) {
                const V3 at{s * 5.0f, 6.2f, z - 3.0f};
                const bool ill = (n * 2 + (s > 0)) % 5 == 3;
                m.Bar(at + V3{0, 0.3f, 0}, {at[0], Roof(at[0]) - 0.1f, at[2]}, 0.02f, 'k', 0, 4);
                m.Lathe(at, {{0.42f, 0.0f}, {0.36f, 0.12f}, {0.12f, 0.3f}, {0.0f, 0.34f}}, 14, 'k');
                b.kind = ill ? uint8_t{4} : uint8_t{0};
                m.Ball(at + V3{0, 0.03f, 0}, 0.3f, 'l', 1.9f, 12, {1, 0.35f, 1});
                b.kind = 0;
                b.Light(at - V3{0, 1.6f, 0}, ill ? V3{0.35f, 0.34f, 0.32f} : V3{0.80f, 0.70f, 0.50f}, 2.7f);
            }
        }
        // the red lamps; the shader makes their light
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {-7.0f, -25.0f}) {
                m.Box({s * 11.72f - 0.2f, 4.9f, z - 0.2f}, {s * 11.72f + 0.2f, 5.08f, z + 0.2f}, 'k');
                b.kind = 8;
                m.Lathe({s * 11.6f, 5.08f, z}, {{0.16f, 0}, {0.16f, 0.2f}, {0.1f, 0.3f}, {0, 0.32f}}, 12, 'R', 1.8f);
                b.kind = 0;
            }
        }
        // gangways along the walls
        for (const float s : {-1.0f, 1.0f}) {
            const float in = s * 10.3f, out = s * 11.9f;
            m.Box({std::min(in, out), 3.7f, -34.0f}, {std::max(in, out), 3.8f, -1.5f}, 'D');
            for (float z = -34.0f; z <= -1.5f; z += 2.166f) {
                m.Bar({in, 3.8f, z}, {in, 4.8f, z}, 0.025f, 'y', 0, 5);
                if (static_cast<int>((z + 34.0f) / 2.166f) % 3 == 0) {
                    m.Bar({in, 3.7f, z}, {out, 2.6f, z}, 0.05f, 'S', 0, 5);
                }
            }
            for (const float y : {4.3f, 4.8f}) {
                m.Bar({in, y, -34.0f}, {in, y, -1.5f}, 0.025f, 'y', 0, 5);
            }
        }
    }

    // ---- The saucer ----

    /// Its own place: x and z out from its middle, y up; it came down on one side.
    static V3 Ship(const V3& p) {
        constexpr float kTilt = 0.20f, kNod = 0.06f, kBig = 1.35f;
        const float c = std::cos(kTilt), s = std::sin(kTilt), cn = std::cos(kNod), sn = std::sin(kNod);
        const V3 q{p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]};
        return {q[0] * kBig, 3.7f + (q[1] * cn - q[2] * sn) * kBig, -34.2f + (q[1] * sn + q[2] * cn) * kBig};
    }
    void Turned(const std::vector<P2>& line, int around, TownTile tile, float every, float from = 0, float to = 1) {
        for (std::size_t k = 0; k + 1 < line.size(); k++) {
            const P2 p = line[k], q = line[k + 1];
            const float v0 = 1.0f - static_cast<float>(k) / static_cast<float>(line.size() - 1), v1 = 1.0f - static_cast<float>(k + 1) / static_cast<float>(line.size() - 1);
            m.Surface([&](float u, float v) {
                const float a = (from + (to - from) * u) * 6.2831853f, r = p[0] + (q[0] - p[0]) * v;
                return Ship({std::sin(a) * r, p[1] + (q[1] - p[1]) * v, std::cos(a) * r});
            }, std::max(2, static_cast<int>(static_cast<float>(around) * (to - from))), 1, tile, {from * every, v1}, {to * every, v0});
        }
    }
    void Saucer() {
        const std::vector<P2> under{{0.6f, -1.5f}, {2.2f, -1.35f}, {4.6f, -0.65f}, {6.4f, -0.12f}};
        const std::vector<P2> over{{6.4f, 0.12f}, {5.2f, 0.62f}, {3.7f, 1.1f}, {2.3f, 1.5f}};
        // a piece of it is gone, toward the player
        constexpr float kGone0 = 0.94f, kGone1 = 1.06f;
        Turned(under, 48, kHull, 8);
        Turned(over, 48, kHull, 8, kGone1 - 1.0f, kGone0);
        const auto ring = [&](float r0, float y0, float r1, float y1, char ink, float glow) {
            m.Surface([&](float u, float v) {
                const float a = u * 6.2831853f, r = r0 + (r1 - r0) * v;
                return Ship({std::sin(a) * r, y0 + (y1 - y0) * v, std::cos(a) * r});
            }, 48, 1, ink, glow);
        };
        ring(6.4f, -0.12f, 6.4f, 0.12f, 'S', 0);
        ring(2.3f, 1.5f, 2.1f, 1.72f, 'S', 0);
        m.Surface([&](float u, float v) { // its dome
            const float a = u * 6.2831853f, e = v * 1.5707963f;
            return Ship({std::sin(a) * std::cos(e) * 2.05f, 1.72f + std::sin(e) * 1.15f, std::cos(a) * std::cos(e) * 2.05f});
        }, 24, 6, 't', 0.35f);
        m.Surface([&](float u, float v) { // and its floor's opening
            const float a = -u * 6.2831853f, r = 0.6f * (1.0f - v);
            return Ship({std::sin(a) * r, -1.5f, std::cos(a) * r});
        }, 12, 1, 'G', 1.2f);
        // inside: dark ribs, wires, and what drove it, still warm
        m.Surface([&](float u, float v) {
            const float a = (kGone0 - 1.0f + (kGone1 - kGone0) * u) * 6.2831853f;
            return Ship({std::sin(a) * (2.4f + 0.2f * v), -0.6f + 2.0f * v, std::cos(a) * 2.4f});
        }, 6, 3, 'k', 0.05f);
        for (int i = 0; i < 6; i++) {
            const float a = (kGone0 - 1.0f + (kGone1 - kGone0) * (static_cast<float>(i) + 0.5f) / 6.0f) * 6.2831853f;
            const auto at = [&](float r, float y) { return Ship({std::sin(a) * r, y, std::cos(a) * r}); };
            m.Bar(at(2.5f, 1.35f), at(5.0f + 0.7f * Chance(i, 311), 0.35f), 0.05f, 'S', 0, 5);
            m.Bar(at(2.6f, -0.2f), at(5.8f, -0.1f), 0.04f, 'k', 0, 5);
            m.Rope(at(4.4f, 0.8f), at(4.9f + 0.5f * Chance(i, 312), -0.1f), 0.025f, 0.25f, "RGybc"[i % 5]);
        }
        b.kind = 5;
        m.Ball(Ship({0, 0.35f, 3.6f}), 0.55f, 'G', 1.7f, 14);
        b.kind = 0;
        for (int i = 0; i < 24; i++) { // the torn edges, bent out
            const bool left = i % 2;
            const float r = 2.6f + 3.4f * static_cast<float>(i / 2) / 12.0f, a = (left ? kGone0 - 1.0f : kGone1 - 1.0f) * 6.2831853f;
            const float y = r > 5.2f ? 0.12f + (6.4f - r) / 1.2f * 0.5f : r > 3.7f ? 0.62f + (5.2f - r) / 1.5f * 0.48f : 1.1f + (3.7f - r) / 1.4f * 0.4f;
            const float reach = (left ? 1.0f : -1.0f) * (0.25f + 0.35f * Chance(i, 313));
            for (const bool back : {false, true}) {
                m.Surface([&](float u, float v) {
                    const float rr = r + (back == left ? u : 1.0f - u) * 0.3f * (1.0f - v);
                    return Ship({std::sin(a) * rr + reach * v, y + 0.25f * v * v, std::cos(a) * rr + 0.1f * v});
                }, 1, 2, back ? 's' : 'S');
            }
        }
        for (int i = 0; i < 30; i++) { // lamps on its rim
            const float a = (static_cast<float>(i) + 0.5f) / 30.0f * 6.2831853f;
            b.kind = i % 7 == 3 ? uint8_t{4} : static_cast<uint8_t>(1 + i % 3);
            m.Ball(Ship({std::sin(a) * 5.75f, -0.42f, std::cos(a) * 5.75f}), 0.13f, i % 7 == 3 ? 'R' : 'c', 1.8f, 7);
        }
        b.kind = 0;
        b.Light(Ship({0, 0.6f, 5.2f}), {0.25f, 1.5f, 0.5f}, 3.4f);
        b.Light(Ship({0, -2.0f, 0}), {0.15f, 0.8f, 0.35f}, 2.4f);
        // held up on jacks, with a stair to it and lamps on it
        for (const auto& [x, z] : {std::array{-5.6f, -31.6f}, std::array{5.6f, -31.6f}, std::array{-5.0f, -37.6f}, std::array{5.0f, -37.6f}}) {
            const float top = 3.7f + (x > 0 ? 0.35f : -2.1f);
            m.Box({x - 0.5f, 0, z - 0.5f}, {x + 0.5f, 0.2f, z + 0.5f}, 'y');
            m.Box({x - 0.16f, 0.2f, z - 0.16f}, {x + 0.16f, std::max(top, 0.6f), z + 0.16f}, 'S');
        }
        for (const float s : {-1.0f, 1.0f}) {
            const float x = s * 5.6f, z = -23.4f;
            for (int k = 0; k < 3; k++) {
                const float a = static_cast<float>(k) * 2.094f;
                m.Bar({x + std::sin(a) * 0.6f, 0.02f, z + std::cos(a) * 0.6f}, {x, 1.1f, z}, 0.03f, 'k', 0, 5);
            }
            m.Bar({x, 1.0f, z}, {x, 2.9f, z}, 0.035f, 'y', 0, 6);
            m.Box({x - 0.6f, 2.8f, z - 0.1f}, {x + 0.6f, 3.2f, z + 0.12f}, 'k');
            for (const float d : {-0.3f, 0.3f}) {
                m.Flat({x + d + 0.24f, 2.84f, z - 0.11f}, {-0.48f, 0, 0}, {0, 0.32f, 0}, 'w', 2.0f);
            }
            b.Light({x * 0.9f, 3.1f, z - 2.2f}, {1.5f, 1.5f, 1.35f}, 3.0f);
        }
        // what fell off
        for (int i = 0; i < 16; i++) {
            const float x = (i % 2 ? 1.0f : -1.0f) * (2.4f + Chance(i, 321) * 3.4f), z = -21.6f - Chance(i, 322) * 4.0f, r = 0.12f + 0.25f * Chance(i, 323);
            m.Box({x - r, 0, z - r * 0.7f}, {x + r, 0.05f + 0.22f * Chance(i, 324), z + r * 0.7f}, i % 3 ? 's' : 'S');
        }
    }

    // ---- The laboratory, on the left ----

    void Tank(float x, float z, bool broken) {
        constexpr float kR = 0.72f, kFoot = 0.55f, kHead = 2.95f;
        m.Lathe({x, 0, z}, {{1.05f, 0}, {1.05f, 0.18f}, {0.9f, 0.22f}, {0.86f, 0.5f}, {0.8f, kFoot}, {0.0f, kFoot + 0.002f}}, 20, 'S');
        m.Lathe({x, 0.27f, z}, {{0.91f, 0}, {0.91f, 0.07f}}, 20, broken ? 'R' : 'G', 1.6f);
        m.Lathe({x, kHead, z}, {{0.0f, -0.002f}, {0.8f, 0}, {0.86f, 0.05f}, {0.86f, 0.35f}, {0.6f, 0.5f}, {0.25f, 0.55f}, {0.25f, 0.75f}}, 20, 'S');
        m.Shade({x - 0.7f, 0, z - 0.7f}, {x + 0.7f, kFoot, z + 0.7f});
        for (int k = 0; k < 3; k++) { // hoses up to the roof
            const float a = 1.0f + static_cast<float>(k) * 0.7f;
            m.Rope({x - 0.15f, kHead + 0.7f, z + 0.1f * static_cast<float>(k - 1)}, {-9.8f, 5.6f + 0.2f * a, z - 0.8f + a}, 0.05f, 0.5f, k == 1 ? 'y' : 'k');
        }
        if (broken) {
            for (int i = 0; i < 20; i++) { // teeth of glass
                const float a0 = static_cast<float>(i) / 20.0f * 6.2831853f, a1 = a0 + 0.314f, h = 0.12f + 0.55f * Chance(i, 331);
                for (const bool back : {false, true}) {
                    m.Surface([&](float u, float v) -> V3 {
                        const float a = a0 + (a1 - a0) * (0.5f + ((back ? 1.0f - u : u) - 0.5f) * (1.0f - v));
                        return {x + std::sin(a) * kR, kFoot + v * h, z + std::cos(a) * kR};
                    }, 1, 1, 'j', 0.5f);
                }
            }
            Puddle(x + 1.3f, z + 0.1f, 0.75f);
            Puddle(x + 0.7f, z + 0.9f, 0.45f);
            for (int i = 0; i < 6; i++) { // it left, by there
                const float s = i % 2 ? 0.17f : -0.17f, at = 0.7f * static_cast<float>(i);
                Foot(x + 1.9f + 0.12f * at + s * 0.3f, z + 0.8f + at, s);
            }
            return;
        }
        b.kind = 7;
        for (const bool front : {true, false}) { // its picture on both halves
            m.Surface([&](float u, float v) -> V3 {
                const float a = (front ? 0.0f : 3.1415927f) + u * 3.1415927f;
                return {x + std::sin(a) * kR, kFoot + v * (kHead - kFoot), z + std::cos(a) * kR};
            }, 12, 3, kTank, {0, 0}, {1, 1}, 1.15f);
        }
        b.kind = 0;
        b.Light({x + 1.3f, 1.7f, z}, {0.10f, 0.85f, 0.42f}, 2.3f);
    }
    void Puddle(float x, float z, float r) {
        m.Surface([=](float u, float v) -> V3 {
            const float a = u * 6.2831853f, d = r * (1.0f - v) * (1.0f + 0.18f * std::sin(a * 3.0f) + 0.1f * std::sin(a * 5.0f + 1.0f));
            return {x + std::sin(a) * d, 0.012f + 0.006f * v, z + std::cos(a) * d};
        }, 18, 1, 'G', 0.5f);
        b.Light({x, 0.4f, z}, {0.10f, 0.5f, 0.2f}, 0.6f);
    }
    void Foot(float x, float z, float side) {
        for (int k = -1; k <= 1; k++) {
            const float a = static_cast<float>(k) * 0.5f;
            m.Surface([=](float u, float v) -> V3 {
                const float w = (u - 0.5f) * 0.055f * (1.0f - 0.6f * v), d = 0.2f * v;
                return {x + side * 0.2f + std::sin(a) * d - std::cos(a) * w, 0.013f, z + std::cos(a) * d + std::sin(a) * w};
            }, 1, 1, 'G', 0.45f);
        }
    }
    void Desk(float x, float z, int turn, int what, int second) {
        m.place = {{x, 0, z}, turn};
        b.cell = 0.45f;
        m.Box({-0.95f, 0, -0.7f}, {0.95f, 0.82f, 0.0f}, 'D');
        m.Flat({-0.95f, 0.82f, 0.05f}, {1.9f, 0, 0}, {0, 0.16f, -0.42f}, kPanels, 0, 0, 1, 0.42f, 0.5f);
        m.Flat({-0.95f, 0.72f, 0.05f}, {1.9f, 0, 0}, {0, 0.1f, 0}, 'S');
        m.Box({-0.95f, 0.82f, -0.75f}, {0.95f, 1.72f, -0.38f}, 'D');
        for (const auto& [at, n] : {std::pair{-0.46f, what}, std::pair{0.46f, second}}) {
            m.Box({at - 0.42f, 1.02f, -0.38f}, {at + 0.42f, 1.66f, -0.34f}, 'k');
            const float u = 4.0f + static_cast<float>(n);
            m.Picture(at - 0.38f, 1.06f, -0.33f, 0.76f, 0.56f, kScreens, u + 0.002f, 0.002f, u + 0.998f, 0.998f, 1.0f);
        }
        b.Light(m.place.To({0, 1.3f, 0.6f}), what == 4 ? V3{0.5f, 0.1f, 0.06f} : V3{0.08f, 0.32f, 0.16f}, 0.9f);
        m.place = {};
    }
    void Rack(float x, float z, int turn) {
        m.place = {{x, 0, z}, turn};
        m.Box({-0.45f, 0, -0.35f}, {0.45f, 2.1f, 0.32f}, 'k');
        m.Picture(-0.41f, 0.1f, 0.33f, 0.82f, 1.9f, kPanels, 0, 0.5f, 0.5f, 1, 0.75f);
        for (int i = 0; i < 5; i++) {
            b.kind = i % 2 ? uint8_t{8} : uint8_t{9};
            m.Box({-0.3f + 0.13f * static_cast<float>(i), 1.9f, 0.33f}, {-0.24f + 0.13f * static_cast<float>(i), 1.94f, 0.345f}, "RGyGR"[i], 1.8f, false);
        }
        b.kind = 0;
        m.place = {};
    }
    void Laboratory() {
        for (int i = 0; i < 5; i++) {
            Tank(-6.6f, -4.2f - 3.6f * static_cast<float>(i), i == 1);
        }
        Desk(-5.6f, -2.2f, 1, 3, 1);
        Desk(-5.6f, -9.6f, 1, 2, 0);
        Desk(-5.6f, -13.2f, 1, 1, 3);
        Desk(-5.6f, -16.8f, 1, 4, 2);
        for (int i = 0; i < 8; i++) {
            Rack(-11.3f, -3.4f - 2.05f * static_cast<float>(i), 1);
        }
        m.place = {{-kHalf, 0, 0}, 1};
        m.Picture(-1.6f, 1.2f, 0.06f, 2.4f, 1.6f, kBoards, 0, 0.5f, 0.5f, 1, 0.5f);
        m.Picture(1.6f, 1.2f, 0.06f, 1.2f, 1.6f, kBoards, 0, 0, 0.5f, 0.5f, 0.5f);
        m.place = {};
    }

    // ---- The army's side, on the right ----

    void Crate(float x, float z, float w, float h, float d, float y = 0, bool army = false) {
        const float u = army ? 0.5f : 0.0f;
        m.Shade({x - w / 2, y, z - d / 2}, {x + w / 2, y + h, z + d / 2});
        const float x0 = x - w / 2, x1 = x + w / 2, z0 = z - d / 2, z1 = z + d / 2;
        b.cell = 0.5f;
        const auto side = [&](const V3& at, const V3& right, const V3& up) { b.Picture(at, right, up, kCrates, u + 0.004f, 0, u + 0.496f, 1); };
        side({x0, y, z1}, {w, 0, 0}, {0, h, 0});
        side({x0, y, z0}, {0, 0, d}, {0, h, 0});
        side({x1, y, z1}, {0, 0, -d}, {0, h, 0});
        side({x1, y, z0}, {-w, 0, 0}, {0, h, 0});
        side({x0, y + h, z1}, {w, 0, 0}, {0, 0, -d});
    }
    void Barrel(float x, float z, char ink, bool leaks = false) {
        m.Lathe({x, 0, z}, {{0.3f, 0}, {0.3f, 0.3f}, {0.32f, 0.32f}, {0.3f, 0.34f}, {0.3f, 0.62f}, {0.32f, 0.64f}, {0.3f, 0.66f}, {0.3f, 0.92f}, {0.27f, 0.92f}, {0.27f, 0.89f}, {0.0f, 0.89f}}, 16, ink);
        m.Lathe({x, 0.4f, z}, {{0.305f, 0}, {0.305f, 0.16f}}, 16, ink == 'y' ? 'k' : 'y');
        m.Shade({x - 0.25f, 0, z - 0.25f}, {x + 0.25f, 0.92f, z + 0.25f});
        if (leaks) {
            Puddle(x - 0.5f, z + 0.15f, 0.4f);
        }
    }
    void Wheel(float x, float z) { // on an axle along x
        const auto turned = [&](float r0, float x0, float r1, float x1, char ink) {
            m.Surface([&](float u, float v) -> V3 {
                const float a = u * 6.2831853f, r = r0 + (r1 - r0) * v;
                return {x + x0 + (x1 - x0) * v, 0.42f + std::sin(a) * r, z - std::cos(a) * r};
            }, 18, 1, ink);
        };
        turned(0.42f, -0.14f, 0.42f, 0.14f, 'k');
        turned(0.42f, 0.14f, 0.2f, 0.12f, 'k');
        turned(0.2f, 0.12f, 0.0f, 0.15f, 'a');
        turned(0.2f, -0.12f, 0.42f, -0.14f, 'k');
        turned(0.0f, -0.15f, 0.2f, -0.12f, 'a');
    }
    void Jeep(float x, float z) { // its nose toward the player
        b.cell = 0.4f;
        for (const float s : {-1.0f, 1.0f}) {
            Wheel(x + s * 0.78f, z + 1.15f);
            Wheel(x + s * 0.78f, z - 1.15f);
            m.Box({x + s * 0.78f - 0.2f, 0.88f, z + 0.65f}, {x + s * 0.78f + 0.2f, 0.94f, z + 1.68f}, 'a');
            m.Box({x + s * 0.72f - 0.06f, 0.5f, z - 1.7f}, {x + s * 0.72f + 0.06f, 1.12f, z - 0.35f}, 'a');
            m.Ball({x + s * 0.42f, 0.84f, z + 1.71f}, 0.13f, 'l', 1.7f, 12, {1, 1, 0.35f});
            m.Bar({x + s * 0.68f, 1.12f, z + 0.35f}, {x + s * 0.68f, 1.72f, z + 0.12f}, 0.03f, 'k', 0, 5);
            m.Box({x + s * 0.35f - 0.25f, 0.7f, z - 0.75f}, {x + s * 0.35f + 0.25f, 0.88f, z - 0.25f}, 'N');
            m.Box({x + s * 0.35f - 0.25f, 0.88f, z - 0.85f}, {x + s * 0.35f + 0.25f, 1.4f, z - 0.72f}, 'N');
        }
        m.Box({x - 0.58f, 0.45f, z + 0.35f}, {x + 0.58f, 1.08f, z + 1.7f}, 'a');
        m.Box({x - 0.66f, 0.42f, z - 1.7f}, {x + 0.66f, 0.62f, z + 0.35f}, 'a');
        m.Box({x - 0.78f, 0.62f, z - 1.76f}, {x + 0.78f, 1.12f, z - 1.7f}, 'a');
        m.Box({x - 0.8f, 0.42f, z + 1.7f}, {x + 0.8f, 0.58f, z + 1.82f}, 'k');
        for (int i = 0; i < 7; i++) { // its grille
            m.Box({x - 0.24f + 0.07f * static_cast<float>(i), 0.64f, z + 1.7f}, {x - 0.21f + 0.07f * static_cast<float>(i), 0.98f, z + 1.715f}, 'k', 0, false);
        }
        m.Bar({x - 0.68f, 1.72f, z + 0.12f}, {x + 0.68f, 1.72f, z + 0.12f}, 0.03f, 'k', 0, 5);
        m.Bar({x - 0.68f, 1.12f, z + 0.35f}, {x + 0.68f, 1.12f, z + 0.35f}, 0.03f, 'k', 0, 5);
        m.Flat({x - 0.3f, 1.085f, z + 1.3f}, {0.6f, 0, 0}, {0, 0, -0.6f}, 'a');
        std::vector<P2> star; // on its bonnet
        for (int i = 0; i < 10; i++) {
            const float a = static_cast<float>(i) * 0.6283185f, r = i % 2 ? 0.1f : 0.26f;
            star.push_back({std::sin(a) * r, std::cos(a) * r});
        }
        for (std::size_t i = 0; i < 10; i++) {
            const P2 p = star[i], q = star[(i + 1) % 10];
            m.Surface([&](float u, float v) -> V3 {
                const float px = (p[0] + (q[0] - p[0]) * u) * v, pz = (p[1] + (q[1] - p[1]) * u) * v;
                return {x + px, 1.095f, z + 1.0f - pz};
            }, 1, 1, 'w');
        }
        b.Light({x, 0.9f, z + 2.8f}, {0.9f, 0.8f, 0.5f}, 1.5f);
    }
    void Sandbags(float x0, float z0, float x1, float z1, int rows) {
        const float dx = x1 - x0, dz = z1 - z0, len = std::sqrt(dx * dx + dz * dz);
        const int n = std::max(2, static_cast<int>(len / 0.55f));
        for (int j = 0; j < rows; j++) {
            for (int i = 0; i < n - j % 2; i++) {
                const float t = (static_cast<float>(i) + 0.5f + 0.5f * static_cast<float>(j % 2)) / static_cast<float>(n);
                const bool across = std::abs(dx) > std::abs(dz);
                m.Ball({x0 + dx * t, 0.13f + 0.22f * static_cast<float>(j), z0 + dz * t}, 0.3f, (i + j) % 3 ? 'n' : 'N', 0, 10,
                       {across ? 1.0f : 0.62f, 0.46f, across ? 0.62f : 1.0f});
            }
        }
        m.Shade({std::min(x0, x1) - 0.15f, 0, std::min(z0, z1) - 0.15f}, {std::max(x0, x1) + 0.15f, 0.2f * static_cast<float>(rows), std::max(z0, z1) + 0.15f});
    }
    void Army() {
        Jeep(6.0f, -5.6f);
        // the post
        Sandbags(3.3f, -9.6f, 6.6f, -9.6f, 4);
        Sandbags(3.2f, -9.9f, 3.2f, -12.0f, 4);
        for (const auto& [x, z] : {std::array{4.2f, -9.6f}, std::array{3.2f, -11.2f}}) { // helmets left on it
            m.Lathe({x, 0.94f, z}, {{0.2f, 0}, {0.17f, 0.03f}, {0.16f, 0.1f}, {0.09f, 0.18f}, {0, 0.2f}}, 14, 'a');
        }
        Crate(5.2f, -10.9f, 0.9f, 0.55f, 0.6f, 0, true);
        m.Box({4.9f, 0.55f, -11.0f}, {5.2f, 0.78f, -10.85f}, 'a'); // a radio
        m.Bar({5.15f, 0.78f, -10.92f}, {5.25f, 1.7f, -10.92f}, 0.008f, 'k', 0, 4);
        // crates
        Crate(8.9f, -4.0f, 1.5f, 1.5f, 1.5f);
        Crate(10.6f, -4.2f, 1.4f, 1.4f, 1.4f, 0, true);
        Crate(9.6f, -4.1f, 1.3f, 1.3f, 1.3f, 1.5f);
        Crate(9.0f, -6.0f, 1.3f, 1.0f, 1.6f, 0, true);
        Crate(10.7f, -7.2f, 1.6f, 1.9f, 1.6f);
        Crate(8.9f, -8.6f, 1.5f, 1.5f, 1.5f, 0, true);
        Crate(8.8f, -8.6f, 1.0f, 0.8f, 1.0f, 1.5f, true);
        Crate(10.6f, -10.0f, 1.6f, 2.2f, 1.6f, 0, true);
        Crate(9.5f, -12.2f, 1.4f, 1.4f, 1.4f);
        Barrel(3.6f, -2.1f, 'y');
        Barrel(4.3f, -2.5f, 'y');
        Barrel(3.9f, -2.95f, 'r');
        Barrel(4.6f, -13.2f, 'y', true);
        Barrel(5.4f, -13.4f, 'r');
        Barrel(5.0f, -14.0f, 'y');
        m.place = {{kHalf, 0, -12.6f}, 3};
        m.Picture(-1.9f, 1.9f, 0.08f, 3.8f, 0.95f, kStrips, 0, 0.75f, 1, 1, 0.55f);
        m.place = {{kHalf, 0, 0.45f}, 3};
        m.Picture(-1.85f, 2.2f, 0.08f, 3.7f, 0.95f, kStrips, 0, 0.5f, 1, 0.75f, 0.55f);
        m.place = {};
        Nest();
    }
    /// What came in with it has made itself at home, over the crates at the far right.
    void Nest() {
        for (int i = 0; i < 60; i++) {
            const float z = -15.4f - Chance(i, 341) * 8.0f, up = Chance(i, 342), x = 11.4f - Chance(i, 343) * (5.2f - 4.0f * up), y = up * up * 3.6f, r = 0.45f + 0.65f * Chance(i, 344);
            const V3 at{x, y, z};
            m.Surface([&](float u, float v) -> V3 {
                const float a = u * 6.2831853f, e = (v - 0.5f) * 3.1415927f, n = 1.0f + (0.13f * std::sin(a * 3 + static_cast<float>(i)) + 0.08f * std::sin(a * 5 + e * 4)) * std::cos(e);
                return {at[0] + std::sin(a) * std::cos(e) * r * n, at[1] + std::sin(e) * r * 0.75f, at[2] + std::cos(a) * std::cos(e) * r * n};
            }, 14, 8, kSlime, {0, 0}, {4, 2});
        }
        for (int i = 0; i < 9; i++) { // strands up the wall
            const float z = -15.6f - static_cast<float>(i) * 0.95f;
            m.Rope({8.4f + 1.5f * Chance(i, 345), 1.0f, z}, {11.9f, 4.4f + 1.3f * Chance(i, 346), z - 0.6f + Chance(i, 347)}, 0.06f + 0.05f * Chance(i, 348), 0.5f, 'V');
        }
        for (int i = 0; i < 11; i++) { // eggs
            const float x = 5.0f + 3.4f * Chance(i, 351), z = -16.0f - static_cast<float>(i) * 0.62f, h = 0.42f + 0.25f * Chance(i, 352);
            b.kind = 5;
            m.Ball({x, h * 0.85f, z}, h * 0.62f, i % 3 ? 'G' : 'v', 0, 16, {1, 1.45f, 1});
            b.kind = 0;
            for (int k = 0; k < 6; k++) { // veins that glow
                const float a = static_cast<float>(k) * 1.0472f + 0.4f;
                V3 before{x, h * 0.85f + h * 0.62f * 1.47f, z};
                b.kind = 5;
                for (int j = 1; j <= 5; j++) {
                    const float e = static_cast<float>(j) * 0.42f, w = a + 0.2f * std::sin(static_cast<float>(j * 2 + k));
                    const V3 now{x + std::sin(w) * std::sin(e) * h * 0.63f, h * 0.85f + std::cos(e) * h * 0.62f * 1.47f, z + std::cos(w) * std::sin(e) * h * 0.63f};
                    m.Bar(before, now, 0.012f, i % 3 ? 'j' : 'c', 1.2f, 4);
                    before = now;
                }
                b.kind = 0;
            }
            for (int k = 0; k < 5; k++) { // held by roots
                const float a = static_cast<float>(k) * 1.2566f + static_cast<float>(i);
                m.Bar({x + std::sin(a) * h * 0.85f, 0.0f, z + std::cos(a) * h * 0.85f}, {x + std::sin(a) * h * 0.52f, h * 0.8f, z + std::cos(a) * h * 0.52f}, 0.045f, 'V', 0, 5);
            }
        }
        b.Light({5.9f, 1.4f, -17.4f}, {0.55f, 0.95f, 0.55f}, 2.2f);
        b.Light({6.4f, 1.6f, -21.0f}, {0.75f, 0.55f, 0.95f}, 2.4f);
        // and looks out of it
        for (const auto& [x, y, z] : {V3{8.7f, 2.3f, -17.0f}, V3{9.1f, 2.7f, -20.4f}, V3{7.2f, 1.5f, -22.2f}}) {
            Eyes({x, y, z}, {-0.86f, 0, 0.5f}, 0.09f);
            m.Rope({x + 0.2f, y, z - 0.1f}, {x + 2.2f, y - 0.9f, z - 0.4f}, 0.13f, 0.25f, 'V'); // on a stalk
        }
    }
    /// Three of them, looking along `way`.
    void Eyes(const V3& at, const V3& way, float r) {
        const V3 side = Unit(Cross({0, 1, 0}, way));
        m.Ball(at - way * (r * 2.0f), r * 3.4f, 'k', 0.02f, 12);
        b.kind = 6;
        for (const auto& [a, up] : {P2{-1.7f, 0.0f}, P2{1.7f, 0.0f}, P2{0.0f, 1.5f}}) {
            m.Ball(at + side * (a * r) + V3{0, up * r, 0} + way * (r * 0.9f), r * 0.75f, 'Y', 1.8f, 8);
        }
        b.kind = 0;
    }

    // ---- Behind the player ----

    void Behind() {
        m.place = {{0, 0, kNear}, 2};
        b.cell = 0.7f;
        m.Box({-4.5f, 0, 0.02f}, {-4.0f, 4.995f, 0.6f}, 'y');
        m.Box({4.0f, 0, 0.02f}, {4.5f, 4.995f, 0.6f}, 'y');
        m.Box({-4.5f, 5.0f, 0.03f}, {4.5f, 5.5f, 0.7f}, 'y');
        m.Picture(-4.0f, 0, 0.2f, 8.0f, 5.0f, kBlast, 0, 0, 1, 1);
        for (const float s : {-1.0f, 1.0f}) {
            m.Bar({s * 3.4f, 0.0f, 0.3f}, {s * 3.4f, 5.0f, 0.3f}, 0.09f, 'S', 0, 8);
        }
        for (const float x : {-2.0f, 0.0f, 2.0f}) { // red over it
            b.kind = 8;
            m.Ball({x, 5.25f, 0.74f}, 0.12f, 'R', 1.8f, 10);
            b.kind = 0;
        }
        b.Light({0, 4.4f, kNear - 1.6f}, {0.55f, 0.16f, 0.12f}, 2.0f);
        // the guard's place, left in a hurry
        m.place = {};
        Desk(7.2f, 7.6f, 2, 0, 4);
        m.Lathe({6.4f, 0, 6.2f}, {{0.28f, 0}, {0.28f, 0.03f}, {0.04f, 0.06f}, {0.04f, 0.48f}, {0.26f, 0.5f}, {0.27f, 0.57f}, {0, 0.58f}}, 14, 'k');
        m.Lathe({7.9f, 0.995f, 7.35f}, {{0.045f, 0}, {0.05f, 0.11f}, {0.04f, 0.11f}, {0.035f, 0.02f}, {0, 0.02f}}, 12, 'w');
        m.place = {{0, 0, kNear}, 2};
        for (const float x : {8.0f, 9.9f}) { // lockers, to the right when one looks at them
            m.Box({x - 0.9f, 0, 0.05f}, {x + 0.9f, 2.1f, 0.55f}, 'a');
            m.Picture(x - 0.88f, 0.04f, 0.56f, 1.76f, 2.0f, kBoards, 0.5f, 0.5f, 1, 1);
        }
        m.Picture(5.2f, 1.1f, 0.06f, 1.7f, 1.7f, kBoards, 0.5f, 0, 1, 0.5f, 0.5f);
        m.place = {};
        // an air shaft in the wall, and someone in it
        for (const auto& [x, z, turn] : {std::tuple{-kHalf, 4.0f, 1}, std::tuple{kHalf, 3.2f, 3}}) {
            m.place = {{x, 0, z}, turn};
            m.Box({-0.75f, 1.5f, 0.01f}, {0.75f, 2.5f, 0.08f}, 'S');
            m.Box({-0.65f, 1.6f, 0.08f}, {0.65f, 2.4f, 0.09f}, 'k', 0, false);
            for (int i = 0; i < 6; i++) {
                if (turn == 3 && i > 1 && i < 4) {
                    continue; // bent away
                }
                m.Box({-0.65f, 1.64f + 0.13f * static_cast<float>(i), 0.1f}, {0.65f, 1.68f + 0.13f * static_cast<float>(i), 0.14f}, 'D');
            }
            b.kind = 6;
            for (const auto& [a, up] : {P2{-0.12f, 1.95f}, P2{0.12f, 1.95f}, P2{0.0f, 2.07f}}) {
                m.Ball({a, up, 0.1f}, 0.045f, 'Y', 1.8f, 8);
            }
            b.kind = 0;
        }
        m.place = {};
        Crate(-7.6f, 6.6f, 1.5f, 1.5f, 1.5f);
        Crate(-9.3f, 6.9f, 1.5f, 1.3f, 1.5f, 0, true);
        Crate(-8.2f, 6.7f, 1.2f, 1.1f, 1.2f, 1.5f, true);
        Barrel(-6.1f, 7.4f, 'y');
        Barrel(-6.0f, 6.6f, 'r');
        Crate(10.6f, 1.0f, 1.5f, 1.6f, 1.5f);
        Barrel(9.5f, 0.3f, 'y');
        Rack(-11.3f, 2.7f, 1);
    }
};

} // namespace

Scene3d MakeHangar() {
    SceneLook look;
    look.sun = {0.0f, 1.0f, 0.0f};
    look.sunlight = {0, 0, 0};
    look.from_sky = {0.055f, 0.085f, 0.13f};
    look.from_ground = {0.045f, 0.06f, 0.075f};
    look.sky = {{{0.05f, 0.05f, 0.14f}, {0.03f, 0.03f, 0.10f}, {0.015f, 0.02f, 0.07f}, {0.01f, 0.01f, 0.04f}}};
    look.sun_glow = look.sun_disc = {0, 0, 0};
    look.fog = {0.16f, 0.21f, 0.22f};
    look.fog_thick = 0.5f;
    look.fog_height = 0.32f;
    look.haze = {0.04f, 0.055f, 0.075f};
    look.haze_rate = 0.007f;
    look.change = kChange;
    look.gloss = kGloss;
    look.smooth = true;
    Builder b{look};
    for (const auto& [name, colour] : {std::pair{'k', Rgb{26, 28, 34}}, std::pair{'D', Rgb{70, 80, 86}}, std::pair{'S', Rgb{120, 130, 138}},
                                       std::pair{'s', Rgb{176, 192, 198}}, std::pair{'a', Rgb{92, 106, 66}}, std::pair{'y', Rgb{232, 176, 40}},
                                       std::pair{'r', Rgb{188, 48, 36}}, std::pair{'n', Rgb{176, 154, 112}}, std::pair{'N', Rgb{148, 126, 88}},
                                       std::pair{'l', Rgb{255, 240, 200}}, std::pair{'w', Rgb{250, 250, 244}}, std::pair{'R', Rgb{255, 60, 44}},
                                       std::pair{'G', Rgb{104, 255, 120}}, std::pair{'c', Rgb{112, 240, 255}}, std::pair{'t', Rgb{72, 176, 148}},
                                       std::pair{'j', Rgb{168, 240, 208}}, std::pair{'V', Rgb{108, 68, 124}}, std::pair{'v', Rgb{196, 120, 232}},
                                       std::pair{'b', Rgb{64, 112, 224}}, std::pair{'Y', Rgb{255, 224, 72}}}) {
        b.Ink(name, colour);
    }
    Hangar hangar{b, Maker{b}};
    hangar.Hall();
    hangar.Saucer();
    hangar.Laboratory();
    hangar.Army();
    hangar.Behind();
    std::vector<uint8_t> pages = FinePages(b.colours);
    PaintFloor({pages, kFloor});
    PaintWall({pages, kWall});
    PaintRoof({pages, kRoof});
    PaintStrips({pages, kStrips});
    PaintHull({pages, kHull});
    PaintPanels({pages, kPanels});
    PaintBlast({pages, kBlast});
    PaintCrates({pages, kCrates});
    PaintDesert({pages, kDesert});
    PaintTank({pages, kTank});
    PaintBoards({pages, kBoards});
    PaintSlime({pages, kSlime});
    TownMesh mesh = Finish(b, look);
    hangar.m.Add(mesh);
    return {std::move(mesh), std::move(pages), look, Canvas::kSide};
}

} // namespace FrameXr::Vis
