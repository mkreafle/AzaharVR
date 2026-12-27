// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The theater lobby (scene_3d.h): a picture house of the nineties at night, the game where its
// arcade is. Every picture, name and film here is made up for it.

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
constexpr TownTile kCarpet = Tile(0), kMarble = Tile(1), kWall = Tile(2), kDrape = Tile(3), kFilmsA = Tile(4), kFilmsB = Tile(5),
                   kSigns = Tile(6), kMenu = Tile(7), kCandy = Tile(8), kGames = Tile(9), kSideArt = Tile(10), kStreet = Tile(11),
                   kDoors = Tile(12);

// The room, metres.
constexpr float kHalf = 9.0f, kFar = -27.0f, kNear = 9.0f, kLow = 4.4f, kHigh = 7.0f, kCove = 3.6f;

// How a part changes: 1 to 3 the bulbs that chase, 4 a tube that is not quite well, 6 the claw, 7
// the mirror ball, 10 to 15 the corn.
constexpr const char* kMove = R"(
if (kind >= 10) { // each kernel whole: its time comes from its kind
    float n = t + float(kind - 10) * 0.37 + step(0.0, p.z + 9.0) * 0.21, hop = fract(n);
    p.y += 1.1 * hop * (1.0 - hop) * fract(sin(floor(n) * 12.9 + float(kind)) * 437.5);
}
if (kind == 6) p += vec3(0.16 * sin(t * 0.6283185), 0.0, 0.18 * cos(t * 0.3141593));
if (kind == 7) {
    float a = t * 0.3141593;
    vec2 c = vec2(0.0, -14.0), q = p.xz - c;
    p.xz = c + vec2(q.x * cos(a) - q.y * sin(a), q.x * sin(a) + q.y * cos(a));
}
)";
constexpr const char* kChange = R"(
if (kind >= 1 && kind <= 3) light *= fract(t * 1.2 - float(kind) / 3.0) < 0.42 ? 1.0 : 0.22;
if (kind == 4) light *= fract(sin(floor(t * 11.0)) * 43758.5) < 0.12 && fract(t * 0.05) < 0.25 ? 0.25 : 1.0;
)";

// The arcade's screens are drawn here (kGames, uv.x from 4 on), and what shines mirrors the lights.
constexpr const char* kGloss = R"(
float bar(float d, float w) { return smoothstep(w, w * 0.3, abs(d)); }
vec3 arcade(int game, vec2 q, float t) {
    vec2 p = floor(q * vec2(48.0, 64.0)) / vec2(48.0, 64.0);
    vec3 c = vec3(0.0);
    float row = floor(p.y * 64.0);
    if (game == 0) { // rows of visitors over a small ship
        vec2 s = vec2(p.x * 48.0, p.y * 64.0 + floor(t * 12.0));
        c += vec3(0.5, 0.6, 0.9) * step(0.985, fract(sin(dot(floor(s), vec2(12.9, 78.2))) * 43758.5));
        vec2 g = vec2(p.x + 0.06 * sin(floor(t * 2.0) * 0.8), p.y - 0.14) * vec2(7.0, 11.0);
        vec2 f = abs(fract(g) - 0.5);
        if (g.y > 0.0 && g.y < 4.0 && g.x > 0.6 && g.x < 6.4 && f.x < 0.32 && f.y < 0.28 && !(f.y > 0.12 && f.x < 0.12))
            c = g.y < 1.0 ? vec3(1.0, 0.2, 0.5) : g.y < 2.0 ? vec3(0.2, 0.9, 0.9) : vec3(0.5, 1.0, 0.3);
        float ship = 0.5 + 0.3 * sin(t * 0.7);
        if (abs(p.x - ship) < 0.07 - max(0.0, 0.90 - p.y) && p.y > 0.86 && p.y < 0.93) c = vec3(1.0);
        if (abs(p.x - ship) < 0.012 && fract(p.y * 1.0 + t * 1.3) < 0.05 && p.y < 0.86) c = vec3(1.0, 0.9, 0.2);
    } else if (game == 1) { // a road at sundown
        float h = p.y - 0.42;
        if (h < 0.0) {
            c = mix(vec3(0.15, 0.02, 0.35), vec3(1.0, 0.35, 0.25), clamp(p.y / 0.42, 0.0, 1.0));
            if (length((p - vec2(0.5, 0.36)) * vec2(0.75, 1.0)) < 0.12 && fract(p.y * 24.0) > 0.25) c = vec3(1.0, 0.85, 0.3);
        } else {
            float z = 0.06 / (h + 0.02), x = (p.x - 0.5 - 0.10 * sin(t * 0.5) * z) / (h + 0.03);
            float s = step(0.5, fract(z * 3.0 + t * 2.0));
            c = abs(x) < 0.75 ? mix(vec3(0.10), vec3(0.14), s) : mix(vec3(0.03, 0.22, 0.10), vec3(0.05, 0.32, 0.12), s);
            if (abs(abs(x) - 0.78) < 0.06) c = mix(vec3(0.8, 0.1, 0.1), vec3(0.9), s);
            if (abs(x) < 0.03 && s > 0.5) c = vec3(0.9, 0.9, 0.5);
            vec2 k = p - vec2(0.5 + 0.12 * sin(t * 0.9), 0.86);
            if (abs(k.x) < 0.11 && abs(k.y) < 0.05) c = k.y < -0.01 && abs(k.x) < 0.07 ? vec3(0.2, 0.3, 0.5) : vec3(1.0, 0.1, 0.15);
        }
    } else if (game == 2) { // falling blocks
        vec2 g = floor(vec2(p.x * 10.0, p.y * 16.0));
        float fall = mod(floor(t * 3.0), 11.0), top = 11.0 + floor(3.0 * fract(sin(g.x * 7.3) * 91.7));
        vec2 b = g - vec2(4.0, fall);
        bool on = g.y >= top || (b.y == 0.0 && b.x >= 0.0 && b.x < 3.0) || (b.y == 1.0 && b.x == 1.0);
        vec2 f = fract(vec2(p.x * 10.0, p.y * 16.0));
        vec3 i = 0.55 + 0.45 * cos(6.2831 * (fract(sin(dot(g.y >= top ? g : vec2(3.0), vec2(3.1, 5.7))) * 43.7) + vec3(0.0, 0.33, 0.67)));
        c = on ? i * (f.x < 0.15 || f.y < 0.15 ? 1.2 : 0.8) : vec3(0.02, 0.02, 0.08);
    } else if (game == 3) { // dots in a maze
        vec2 g = vec2(p.x * 9.0, p.y * 12.0), f = fract(g) - 0.5, i = floor(g);
        bool wall = mod(i.x, 2.0) == 1.0 && mod(i.y, 2.0) == 1.0;
        c = wall && max(abs(f.x), abs(f.y)) > 0.3 ? vec3(0.15, 0.3, 1.0) : !wall && length(f) < 0.13 ? vec3(1.0, 0.8, 0.6) : vec3(0.0);
        float way = mod(t * 0.35, 1.4) - 0.2;
        vec2 m = (p - vec2(way, 6.5 / 12.0)) * vec2(0.75, 1.0);
        if (length(m) < 0.055) c = m.x > abs(m.y) * (1.0 + 1.5 * abs(sin(t * 9.0))) ? vec3(0.0) : vec3(1.0, 0.9, 0.1);
        for (int k = 0; k < 3; k++) {
            vec2 e = (p - vec2(way - 0.17 - 0.13 * float(k), 6.5 / 12.0)) * vec2(0.75, 1.0);
            if (abs(e.x) < 0.045 && e.y > -0.05 && e.y < 0.045) c = k == 0 ? vec3(1.0, 0.2, 0.2) : k == 1 ? vec3(0.2, 0.9, 1.0) : vec3(1.0, 0.5, 0.9);
        }
    } else { // targets, and a sight that finds them
        c = mix(vec3(0.05, 0.25, 0.45), vec3(0.5, 0.35, 0.15), step(0.72, p.y));
        for (int k = 0; k < 3; k++) {
            float d = length((p - vec2(fract(0.12 * t + float(k) * 0.37), 0.3 + 0.15 * float(k))) * vec2(0.75, 1.0));
            if (d < 0.075) c = mod(floor(d * 48.0), 2.0) < 1.0 ? vec3(1.0, 0.2, 0.15) : vec3(1.0);
        }
        vec2 a = abs(p - vec2(0.5 + 0.3 * sin(t * 1.1), 0.45 + 0.2 * sin(t * 1.7))) * vec2(0.75, 1.0);
        if (min(a.x, a.y) < 0.008 && max(a.x, a.y) < 0.09) c = vec3(0.3, 1.0, 0.4);
    }
    if (fract(t * 0.6 + float(game) * 0.3) < 0.5 && abs(q.y - 0.96) < 0.012 && abs(q.x - 0.5) < 0.22) c = vec3(1.0, 0.9, 0.3);
    vec2 edge = q * (1.0 - q);
    return c * smoothstep(0.0, 0.012, min(edge.x, edge.y)) * (0.88 + 0.12 * step(0.5, fract(q.y * 64.0)));
}
vec3 around(vec3 at, vec3 r) { // the lights a mirror sees
    vec3 c = vec3(0.035, 0.022, 0.045);
    if (r.y > 0.02) {
        vec3 h = at + r * ((4.4 - at.y) / r.y);
        c += vec3(1.6, 0.25, 1.0) * bar(h.x + 3.6, 0.16) + vec3(0.2, 1.1, 1.7) * bar(h.x - 3.6, 0.16);
        vec2 lamp = vec2(abs(h.x) - 6.2, mod(h.z, 3.0) - 1.5);
        c += vec3(1.6, 1.3, 0.9) * smoothstep(0.34, 0.08, length(lamp)) * step(h.z, 8.0) * step(-26.0, h.z);
    }
    if (r.x < -0.02) {
        vec3 h = at + r * ((-8.9 - at.x) / r.x);
        c += vec3(1.3, 0.95, 0.5) * smoothstep(1.7, 2.3, h.y) * smoothstep(3.6, 3.0, h.y) * smoothstep(-15.6, -14.6, h.z) * smoothstep(-2.6, -3.8, h.z) * 0.8;
    }
    if (r.x > 0.02) {
        vec3 h = at + r * ((4.7 - at.x) / r.x);
        c += vec3(0.7, 0.5, 1.2) * smoothstep(0.8, 1.2, h.y) * smoothstep(2.1, 1.7, h.y) * smoothstep(-13.6, -12.6, h.z) * smoothstep(-1.6, -2.6, h.z);
    }
    return c;
}
vec3 gloss(vec3 c, vec3 at, vec3 dir, vec3 n, int tile, vec2 uv, float t) {
    if (tile == 9 && uv.x >= 4.0) {
        int game = int(uv.x) - 4;
        c = arcade(game, vec2(fract(uv.x), uv.y), t + float(game) * 3.7) * 1.25;
        return c + around(at, reflect(dir, n)) * 0.05;
    }
    if (tile == 1 || tile == 8) {
        float f = 1.0 - clamp(-dot(dir, n), 0.0, 1.0);
        c = mix(c, around(at, reflect(dir, n)), 0.10 + 0.75 * f * f * f * f);
    }
    return c;
}
)";

// ---- Its pictures ----

constexpr Rgb kInk{18, 14, 30}, kCream{255, 236, 200}, kPink{255, 72, 168}, kCyan{64, 224, 255}, kYellow{255, 208, 64}, kRed{216, 32, 48},
    kOrange{255, 136, 40}, kGreen{96, 232, 112}, kViolet{136, 80, 232}, kWhite{255, 255, 255}, kBrown{120, 68, 36};

void PaintCarpet(Canvas c) {
    c.Box(0, 0, 256, 256, {26, 18, 52});
    const auto many = [&](const auto& draw) { // over its edges too, so that it repeats
        for (const float dx : {-256.0f, 0.0f, 256.0f}) {
            for (const float dy : {-256.0f, 0.0f, 256.0f}) {
                draw(dx, dy);
            }
        }
    };
    const std::array<Rgb, 5> ink{{{236, 56, 148}, {48, 196, 224}, {244, 184, 48}, {128, 84, 224}, {96, 208, 104}}};
    for (int i = 0; i < 64; i++) { // confetti
        const float x = Chance(i, 1) * 256.0f, y = Chance(i, 2) * 256.0f, a = Chance(i, 3) * 6.28f;
        c.Line({x, y}, {x + std::cos(a) * 5.0f, y + std::sin(a) * 5.0f}, 2.2f, ink[static_cast<std::size_t>(i % 5)], 0.8f);
    }
    const std::array<std::array<float, 4>, 5> places{{{44, 50, 0, 0}, {172, 36, 1, 2}, {108, 128, 2, 1}, {218, 146, 3, 0}, {52, 206, 4, 2}}};
    for (const auto& [x, y, colour, shape] : places) {
        const Rgb one = ink[static_cast<std::size_t>(colour)], two = ink[static_cast<std::size_t>(colour + 2) % 5];
        many([&, x = x, y = y, shape = shape](float dx, float dy) {
            if (shape == 0) { // a world and its ring
                c.Oval(x + dx, y + dy, 17, 17, one);
                c.Oval(x + dx - 5, y + dy - 5, 7, 6, kWhite, 0.25f, 6);
                std::vector<P2> ring;
                for (int i = 0; i <= 24; i++) {
                    const float a = static_cast<float>(i) / 24.0f * 5.0f - 0.95f;
                    ring.push_back({x + dx + std::cos(a) * 29 - std::sin(a) * 4, y + dy + std::sin(a) * 8 + std::cos(a) * -9});
                }
                c.Way(ring, 3.2f, two);
            } else if (shape == 1) { // a squiggle
                std::vector<P2> way;
                for (int i = 0; i <= 30; i++) {
                    const float t = static_cast<float>(i) / 30.0f;
                    way.push_back({x + dx + (t - 0.5f) * 84, y + dy + std::sin(t * 18.0f) * 12 + (t - 0.5f) * 30});
                }
                c.Way(way, 5.5f, one);
                c.Way(way, 1.6f, kWhite, 0.4f);
            } else { // a star
                std::vector<P2> star;
                for (int i = 0; i < 10; i++) {
                    const float a = static_cast<float>(i) * 0.6283185f + 0.3f, r = i % 2 ? 9.0f : 22.0f;
                    star.push_back({x + dx + std::sin(a) * r, y + dy - std::cos(a) * r});
                }
                c.Poly(star, one);
                c.Ring(x + dx, y + dy, 28, 2.0f, two, 0.8f);
            }
        });
    }
    many([&](float dx, float dy) {
        c.Poly({{150 + dx, 196 + dy}, {186 + dx, 208 + dy}, {160 + dx, 234 + dy}}, ink[1]);
        c.Poly({{157 + dx, 204 + dy}, {176 + dx, 210 + dy}, {162 + dx, 224 + dy}}, {26, 18, 52});
        c.Poly({{4 + dx, 128 + dy}, {30 + dx, 116 + dy}, {26 + dx, 144 + dy}}, ink[0]);
        c.Ring(228 + dx, 90 + dy, 11, 4, ink[2]);
        c.Ring(116 + dx, 78 + dy, 8, 3, ink[4]);
    });
    c.Grain(9.0f, 1);
}

void PaintMarble(Canvas c) {
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 4; i++) {
            const bool dark = (i + j) % 2;
            const float x = static_cast<float>(i) * 64, y = static_cast<float>(j) * 64;
            c.Box(x, y, 64, 64, dark ? Rgb{46, 32, 44} : Rgb{206, 190, 176});
            c.Clip(x + 1, y + 1, 62, 62);
            for (int k = 0; k < 5; k++) {
                const int n = i * 40 + j * 160 + k;
                P2 at{x + Chance(n, 5) * 64, y + Chance(n, 6) * 64};
                for (int s = 0; s < 6; s++) {
                    const P2 to{at[0] + (Chance(n * 7 + s, 8) - 0.35f) * 22, at[1] + (Chance(n * 7 + s, 9) - 0.5f) * 22};
                    c.Line(at, to, 1.0f, dark ? Rgb{140, 104, 116} : Rgb{150, 128, 120}, 0.16f, 2.5f);
                    at = to;
                }
            }
            c.All();
        }
    }
    for (int i = 0; i < 4; i++) {
        c.Box(static_cast<float>(i) * 64, 0, 1.2f, 256, {120, 96, 64}, 0.9f);
        c.Box(0, static_cast<float>(i) * 64, 256, 1.2f, {120, 96, 64}, 0.9f);
    }
}

void PaintWall(Canvas c) { // 2 m wide, from the floor to the ceiling
    c.Fade(0, 0, 256, 256, {74, 20, 52}, {104, 26, 60});
    for (int i = 0; i < 8; i++) {
        c.Box(static_cast<float>(i) * 32, 0, 16, 256, {128, 34, 70}, 0.45f);
    }
    for (int j = 0; j < 4; j++) { // fans, as picture houses had
        for (int i = 0; i < 4; i++) {
            const float x = static_cast<float>(i) * 64 + (j % 2 ? 40.0f : 8.0f), y = 40 + static_cast<float>(j) * 36;
            for (const float size : {15.0f, 10.5f, 6.0f}) { // arcs in arcs, open below
                std::vector<P2> arc;
                for (int k = 0; k <= 12; k++) {
                    const float a = (static_cast<float>(k) / 6.0f - 1.0f) * 1.25f;
                    arc.push_back({x + std::sin(a) * size, y - std::cos(a) * size});
                }
                c.Way(arc, 1.5f, {212, 148, 72}, 0.55f);
                c.Line({x, y}, arc.front(), 1.2f, {212, 148, 72}, 0.3f);
                c.Line({x, y}, arc.back(), 1.2f, {212, 148, 72}, 0.3f);
            }
            c.Oval(x, y, 2, 2, {236, 180, 96}, 0.7f);
        }
    }
    c.Box(0, 0, 256, 12, {198, 140, 62});
    c.Box(0, 12, 256, 3, {96, 58, 30});
    c.Box(0, 172, 256, 6, {212, 156, 72}); // the rail and the panels under it
    c.Box(0, 178, 256, 78, {62, 26, 30});
    for (int i = 0; i < 4; i++) {
        const float x = static_cast<float>(i) * 64;
        c.Box(x + 7, 186, 50, 54, {36, 14, 20});
        c.Box(x + 10, 189, 45, 49, {82, 36, 36});
        c.Box(x + 10, 189, 45, 2, {128, 66, 52});
        c.Box(x + 10, 189, 2, 49, {112, 56, 48});
    }
    c.Box(0, 246, 256, 10, {30, 12, 16});
    c.Grain(4.0f, 2);
}

void PaintDrape(Canvas c) {
    for (int x = 0; x < 256; x++) {
        const float a = static_cast<float>(x) / 256.0f * 6.2831853f;
        const float f = 0.5f + 0.32f * std::sin(a * 6) + 0.18f * std::sin(a * 11 + 1.3f);
        const auto lit = [f](float v) { return static_cast<int>(v * (0.25f + 0.85f * f * f)); };
        c.Box(static_cast<float>(x), 0, 1, 256, {lit(228), lit(28), lit(46)});
    }
    c.Box(0, 232, 256, 8, {226, 172, 72});
    for (int i = 0; i < 64; i++) {
        c.Box(static_cast<float>(i) * 4, 240, 2.4f, 16, {206, 148, 56});
    }
}

/// A film's poster, 120 x 184, its name at its foot.
void PosterFoot(Canvas& c, float x, float y, std::string_view a, std::string_view b, Rgb ink) {
    const float h = b.size() > 6 ? 11.0f : 14.0f;
    c.Text(a, x + 60, y + 132, h, 3.4f, kInk, 0.7f, 5);
    c.Text(a, x + 60, y + 132, h, 3.0f, ink);
    c.Text(b, x + 60, y + 152, h, 3.4f, kInk, 0.7f, 5);
    c.Text(b, x + 60, y + 152, h, 3.0f, ink);
    for (int i = 0; i < 3; i++) {
        c.Box(x + 60 - 38 + static_cast<float>(i * 4), y + 172 + static_cast<float>(i) * 3.5f, 76 - static_cast<float>(i * 8), 1.4f, kCream, 0.55f);
    }
}
void Strip(Canvas& c, std::string_view text, float y, Rgb ink, Rgb ground, float height = 26.0f) {
    c.Box(0, y, 256, 64, ground);
    c.Neon(text, 128, y + 32 - height * 0.5f, height, 4.4f, ink);
}

void PaintFilmsA(Canvas c) {
    c.Box(0, 0, 256, 256, kInk);
    // MOON CRAB
    c.Clip(4, 4, 120, 184);
    c.Fade(4, 4, 120, 184, {12, 16, 56}, {92, 32, 96});
    for (int i = 0; i < 60; i++) {
        c.Oval(4 + Chance(i, 21) * 120, 4 + Chance(i, 22) * 100, 0.9f, 0.9f, kWhite, 0.5f + 0.5f * Chance(i, 23));
    }
    c.Oval(64, 52, 60, 60, {255, 224, 140}, 0.10f, 40);
    c.Oval(64, 50, 38, 38, {250, 232, 176});
    c.Oval(50, 40, 9, 8, {216, 192, 132}, 0.8f);
    c.Oval(78, 62, 12, 10, {216, 192, 132}, 0.8f);
    c.Oval(76, 32, 5, 4, {216, 192, 132}, 0.8f);
    for (const float s : {-1.0f, 1.0f}) {
        for (int k = 0; k < 3; k++) {
            const float kk = static_cast<float>(k);
            c.Way({{64 + s * 22, 104}, {64 + s * (44 + kk * 3), 98 + kk * 10}, {64 + s * (50 + kk * 2), 122 + kk * 5}}, 4, {168, 28, 40});
        }
        c.Way({{64 + s * 24, 94}, {64 + s * 44, 80}, {64 + s * 40, 62}}, 7, {216, 44, 48});
        c.Oval(64 + s * 38, 54, 13, 15, {236, 60, 56});
        c.Poly({{64 + s * 38, 56}, {64 + s * 30, 34}, {64 + s * 46, 36}}, {40, 24, 72});
        c.Line({64 + s * 8, 90}, {64 + s * 11, 76}, 3, {216, 44, 48});
        c.Oval(64 + s * 11, 74, 5.5f, 5.5f, kWhite);
        c.Oval(64 + s * 10, 75, 2.6f, 2.6f, kInk);
    }
    c.Oval(64, 104, 32, 18, {224, 48, 52});
    c.Oval(58, 98, 18, 6, {255, 140, 120}, 0.5f, 6);
    c.Way({{54, 109}, {60, 113}, {68, 113}, {74, 109}}, 2.4f, kInk);
    PosterFoot(c, 4, 4, "MOON", "CRAB", {255, 220, 120});
    // LASER LLAMA
    c.Clip(132, 4, 120, 184);
    c.Fade(132, 4, 120, 100, {36, 12, 84}, {240, 64, 144});
    c.Fade(132, 104, 120, 84, {28, 8, 64}, {8, 4, 24});
    c.Oval(192, 74, 40, 40, {255, 196, 72});
    for (int i = 0; i < 5; i++) {
        const float ii = static_cast<float>(i);
        c.Box(150, 76 + ii * 7, 84, 1.5f + ii * 0.8f, {216, 60, 144});
    }
    for (int i = -6; i <= 6; i++) {
        c.Line({192 + static_cast<float>(i) * 6, 104}, {192 + static_cast<float>(i) * 34, 188}, 1.2f, kCyan, 0.6f);
    }
    for (const float y : {105.0f, 110.0f, 118.0f, 131.0f, 150.0f, 176.0f}) {
        c.Box(132, y, 120, 1.2f, kCyan, 0.6f);
    }
    const Rgb wool{248, 240, 232}, shade{196, 172, 200};
    c.Oval(200, 112, 28, 19, shade);
    c.Oval(198, 109, 27, 18, wool);
    for (const float x : {180.0f, 190.0f, 208.0f, 219.0f}) {
        c.Box(x - 3, 120, 6.5f, 26, x < 200 ? wool : shade);
        c.Box(x - 3, 143, 6.5f, 4, kInk);
    }
    c.Line({178, 104}, {172, 62}, 14, wool);
    c.Oval(168, 54, 14, 10, wool);
    c.Oval(158, 57, 8, 6, wool);
    c.Line({172, 48}, {170, 36}, 5, wool);
    c.Line({179, 49}, {181, 37}, 5, wool);
    c.Box(156, 48, 24, 7, kInk, 1.0f, 2);
    c.Line({158, 51}, {126, 32}, 7, {255, 60, 80}, 0.35f, 5);
    c.Line({158, 51}, {126, 32}, 2.6f, {255, 120, 120});
    c.Line({158, 51}, {126, 32}, 1.0f, kWhite);
    PosterFoot(c, 132, 4, "LASER", "LLAMA", {96, 240, 255});
    c.All();
    Strip(c, "NOW SHOWING", 192, kYellow, {24, 10, 26}, 24);
}

void PaintFilmsB(Canvas c) {
    c.Box(0, 0, 256, 256, kInk);
    // SWAMP ROBOT
    c.Clip(4, 4, 120, 184);
    c.Fade(4, 4, 120, 184, {212, 232, 120}, {24, 72, 64});
    c.Oval(96, 34, 16, 16, {255, 252, 208});
    for (int i = 0; i < 9; i++) {
        const float x = 4 + static_cast<float>(i) * 15, h = 50 + Chance(i, 31) * 40;
        c.Poly({{x - 10, 120}, {x, 120 - h}, {x + 10, 120}}, {52, 112, 84}, 0.75f);
    }
    c.Box(34, 52, 60, 54, {120, 136, 140}, 1, 8);
    c.Box(38, 55, 52, 12, {180, 196, 196}, 0.7f, 5);
    c.Box(40, 68, 48, 16, kInk, 1, 7);
    for (const float x : {52.0f, 76.0f}) {
        c.Oval(x, 76, 14, 14, {255, 88, 40}, 0.25f, 12);
        c.Oval(x, 76, 5.5f, 5.5f, {255, 196, 72});
    }
    for (int i = 0; i < 6; i++) {
        c.Box(43 + static_cast<float>(i) * 7.4f, 90, 4.6f, 10, {52, 60, 68});
    }
    c.Line({64, 52}, {64, 34}, 3, {88, 100, 104});
    c.Oval(64, 32, 5, 5, kRed);
    c.Box(16, 78, 16, 40, {104, 120, 124}, 1, 6);
    c.Box(97, 78, 16, 40, {104, 120, 124}, 1, 6);
    c.Poly({{34, 52}, {52, 52}, {40, 66}, {34, 78}}, {72, 128, 56});
    c.Fade(4, 108, 120, 80, {40, 104, 76}, {8, 32, 36});
    for (int i = 0; i < 7; i++) {
        c.Box(12 + Chance(i, 33) * 80, 112 + static_cast<float>(i) * 8, 26, 1.6f, {160, 216, 140}, 0.4f);
    }
    for (int i = 0; i < 8; i++) {
        const float x = 8 + static_cast<float>(i) * 15 + Chance(i, 35) * 6;
        c.Line({x, 188}, {x + 4, 112 + Chance(i, 36) * 20}, 2.6f, {16, 48, 32});
        c.Oval(x + 4, 114 + Chance(i, 36) * 20, 3, 8, {72, 44, 28});
    }
    PosterFoot(c, 4, 4, "SWAMP", "ROBOT", {236, 255, 144});
    // THE SOCK FROM SPACE
    c.Clip(132, 4, 120, 184);
    c.Fade(132, 4, 120, 184, {8, 8, 32}, {28, 64, 108});
    for (int i = 0; i < 50; i++) {
        c.Oval(132 + Chance(i, 41) * 120, 4 + Chance(i, 42) * 110, 0.9f, 0.9f, kWhite, 0.8f);
    }
    c.Poly({{176, 44}, {208, 44}, {240, 150}, {144, 150}}, {176, 255, 176}, 0.32f);
    c.Oval(192, 32, 18, 14, {168, 232, 255});
    c.Oval(192, 40, 40, 10, {148, 156, 176});
    c.Oval(192, 37, 36, 5, {212, 220, 232});
    for (int i = -2; i <= 2; i++) {
        c.Oval(192 + static_cast<float>(i) * 14, 42, 2.6f, 2.6f, i % 2 ? kYellow : kPink);
    }
    c.Line({184, 68}, {184, 100}, 24, {240, 72, 88});
    c.Line({184, 102}, {210, 110}, 23, {240, 72, 88});
    c.Box(171, 58, 26, 11, {255, 244, 232}, 1, 3);
    c.Box(172, 76, 24, 5, {255, 244, 232});
    c.Box(172, 87, 24, 5, {255, 244, 232});
    c.Oval(214, 111, 9, 11, {255, 244, 232});
    c.Oval(178, 84, 4.5f, 5.5f, kWhite);
    c.Oval(190, 84, 4.5f, 5.5f, kWhite);
    c.Oval(179, 85, 2.2f, 2.6f, kInk);
    c.Oval(191, 85, 2.2f, 2.6f, kInk);
    PosterFoot(c, 132, 4, "THE SOCK", "FROM SPACE", {176, 255, 176});
    c.All();
    Strip(c, "COMING SOON", 192, kCyan, {12, 12, 34}, 24);
}

void PaintSigns(Canvas c) {
    // only the glow behind the tubes: the letters themselves stand before it
    const auto glow = [&](std::string_view text, float y, float height, Rgb ink, Rgb ground) {
        c.Clip(0, y, 256, 64);
        c.Box(0, y, 256, 64, ground);
        c.Text(text, 128, y + 32 - height * 0.5f, height, 5, ink, 0.10f, 26);
        c.Text(text, 128, y + 32 - height * 0.5f, height, 5, ink, 0.22f, 11);
        c.All();
    };
    glow("SNACKS", 0, 36, kPink, {30, 8, 30});
    glow("ARCADE", 64, 36, kCyan, {8, 14, 40});
    glow("TICKETS", 128, 30, kYellow, {34, 16, 14});
    // the halls' numbers, and the way out
    c.Box(0, 192, 256, 64, {20, 10, 20});
    for (int i = 0; i < 4; i++) {
        const float x = 26 + static_cast<float>(i) * 48;
        c.Oval(x, 224, 22, 22, {212, 156, 72});
        c.Oval(x, 224, 19, 19, {120, 20, 40});
        const std::array<char, 1> n{static_cast<char>('1' + i)};
        c.Text({n.data(), 1}, x, 212, 24, 4, kCream);
    }
    c.Box(196, 206, 56, 36, {16, 72, 40}, 1, 4);
    c.Text("EXIT", 224, 217, 13, 2.4f, {216, 255, 224});
}

void PaintMenu(Canvas c) {
    c.Box(0, 0, 256, 256, {20, 10, 18});
    const auto board = [&](float x, float y, Rgb top, std::string_view name, std::string_view price) {
        c.Fade(x + 3, y + 3, 122, 122, top, {static_cast<int>(top.r * 0.45f), static_cast<int>(top.g * 0.4f), static_cast<int>(top.b * 0.5f)});
        c.Box(x + 3, y + 96, 122, 29, {28, 12, 24}, 0.85f);
        c.Text(name, x + 64, y + 101, 9, 1.9f, kCream);
        c.Text(price, x + 64, y + 114, 7.5f, 1.6f, kYellow);
    };
    board(0, 0, {248, 176, 48}, "POPCORN", "2.50");
    for (int i = 0; i < 34; i++) {
        c.Oval(38 + Chance(i, 51) * 52, 22 + Chance(i, 52) * 18, 5.5f, 5, i % 3 ? Rgb{255, 246, 208} : Rgb{255, 222, 128});
    }
    c.Poly({{36, 38}, {92, 38}, {84, 92}, {44, 92}}, kWhite);
    for (int i = 0; i < 4; i++) {
        const float a = static_cast<float>(i) * 14 + 36, t = static_cast<float>(i) * 10 + 44;
        c.Poly({{a, 38}, {a + 7, 38}, {t + 5, 92}, {t, 92}}, kRed);
    }
    board(128, 0, {72, 160, 232}, "SODA", "1.75");
    c.Poly({{168, 34}, {216, 34}, {208, 92}, {176, 92}}, {224, 48, 72});
    c.Poly({{171, 52}, {213, 52}, {210, 74}, {174, 74}}, kWhite);
    c.Box(164, 28, 56, 8, kWhite, 1, 3);
    c.Way({{196, 30}, {200, 10}, {212, 7}}, 4, kYellow);
    board(0, 128, {232, 88, 64}, "HOT DOG", "2.00");
    c.Line({30, 190}, {98, 178}, 30, {232, 168, 92});
    c.Line({24, 186}, {104, 172}, 17, {188, 68, 44});
    c.Line({28, 194}, {100, 182}, 14, {248, 196, 120});
    std::vector<P2> mustard;
    for (int i = 0; i <= 24; i++) {
        const float t = static_cast<float>(i) / 24.0f;
        mustard.push_back({30 + t * 68, 183 - t * 11 + std::sin(t * 26) * 4});
    }
    c.Way(mustard, 3.4f, kYellow);
    board(128, 128, {120, 72, 200}, "NACHOS", "2.25");
    for (int i = 0; i < 9; i++) {
        const float x = 162 + Chance(i, 55) * 52, y = 158 + Chance(i, 56) * 32;
        c.Poly({{x - 13, y + 9}, {x + 12, y + 11}, {x + 2, y - 13}}, i % 2 ? Rgb{255, 200, 80} : Rgb{240, 172, 56});
    }
    c.Oval(192, 172, 22, 8, {255, 156, 32});
    c.Poly({{152, 194}, {232, 194}, {222, 218}, {162, 218}}, {240, 240, 248});
}

void PaintCandy(Canvas c) { // shelves of a lit case
    c.Fade(0, 0, 256, 256, {255, 236, 196}, {220, 176, 132});
    const std::array<Rgb, 7> ink{{kRed, kYellow, {48, 120, 224}, kGreen, kPink, kOrange, kViolet}};
    const std::array<std::string_view, 7> names{"YUM", "ZAP", "GOO", "POP", "BIT", "CHEW", "FIZZ"};
    int n = 0;
    for (int s = 0; s < 3; s++) {
        const float foot = 78 + static_cast<float>(s) * 84;
        for (float x = 5; x < 236; n++) {
            const float w = 24 + Chance(n, 61) * 18, h = 40 + Chance(n, 62) * 20;
            const Rgb one = ink[static_cast<std::size_t>(n * 3 % 7)], two = ink[static_cast<std::size_t>((n * 3 + 2) % 7)];
            const float width = std::min(w, 252 - x);
            c.Box(x + 2, foot - h + 3, width, h, {90, 50, 40}, 0.35f);
            c.Box(x, foot - h, width, h, one, 1, 2);
            c.Box(x + 1, foot - h + 1, width * 0.18f, h - 2, kWhite, 0.25f);
            c.Oval(x + width * 0.5f, foot - h * 0.62f, width * 0.38f, h * 0.17f, two);
            const auto name = names[static_cast<std::size_t>(n % 7)];
            c.Text(name, x + width * 0.5f, foot - h * 0.68f, std::min(7.0f, width / static_cast<float>(name.size()) * 0.85f), 1.5f, kWhite);
            x += width + 3;
        }
        c.Box(0, foot, 256, 6, {196, 200, 208});
        c.Box(0, foot + 6, 256, 6, {110, 70, 54}, 0.5f);
    }
}

void PaintGames(Canvas c) {
    const auto strip = [&](int i, std::string_view name, Rgb a, Rgb b, Rgb ink) {
        const float y = static_cast<float>(i) * 51;
        c.Fade(0, y, 256, 51, a, b);
        c.Clip(0, y, 256, 51);
        for (int k = 0; k < 7; k++) {
            const float x = static_cast<float>(k) * 44 - 20;
            c.Poly({{x, y + 51}, {x + 18, y + 51}, {x + 46, y}, {x + 28, y}}, kWhite, 0.12f);
        }
        c.Text(name, 130, y + 15, 26, 8.5f, kInk);
        c.Text(name, 128, y + 12, 26, 5.5f, ink);
        c.All();
    };
    strip(0, "STAR POST", {40, 16, 104}, {184, 40, 160}, kYellow);
    strip(1, "TURBO CAT", {240, 72, 40}, {255, 196, 56}, kWhite);
    strip(2, "BLOCK JAM", {16, 96, 168}, {40, 208, 192}, kWhite);
    strip(3, "GHOST BUN", {20, 24, 88}, {64, 80, 224}, kYellow);
    strip(4, "DUCK DASH", {20, 112, 64}, {168, 224, 64}, kWhite);
}

void PaintSideArt(Canvas c) {
    c.Clip(0, 0, 128, 256);
    c.Fade(0, 0, 128, 256, {24, 12, 72}, {200, 32, 136});
    for (int i = 0; i < 40; i++) {
        c.Oval(Chance(i, 71) * 128, Chance(i, 72) * 180, 1.2f, 1.2f, kWhite, 0.9f);
    }
    c.Oval(40, 196, 62, 62, kOrange);
    c.Oval(26, 180, 40, 36, kYellow, 0.4f, 30);
    c.Poly({{20, 150}, {116, 40}, {64, 160}}, kCyan);
    c.Poly({{44, 146}, {116, 40}, {64, 160}}, {24, 120, 200});
    c.Poly({{20, 150}, {64, 160}, {22, 188}}, kYellow);
    c.Clip(128, 0, 128, 256);
    c.Fade(128, 0, 128, 256, {255, 196, 48}, {232, 48, 40});
    for (int i = 0; i < 6; i++) {
        const float y = 40 + static_cast<float>(i) * 42;
        c.Poly({{128, y + 40}, {256, y - 40}, {256, y - 22}, {128, y + 58}}, i % 2 ? kWhite : Rgb{24, 24, 40}, 0.85f);
    }
    c.Oval(192, 120, 44, 44, {24, 24, 40});
    c.Oval(192, 120, 37, 37, kCyan);
    c.Poly({{164, 92}, {168, 64}, {186, 88}}, {24, 24, 40});
    c.Poly({{220, 92}, {216, 64}, {198, 88}}, {24, 24, 40});
    c.Oval(178, 114, 7, 10, kWhite);
    c.Oval(206, 114, 7, 10, kWhite);
    c.Oval(180, 116, 3, 6, kInk);
    c.Oval(208, 116, 3, 6, kInk);
    c.Way({{174, 134}, {184, 142}, {192, 136}, {200, 142}, {210, 134}}, 3, kInk);
    c.All();
}

void PaintStreet(Canvas c) { // the other side of the road, by night
    c.Fade(0, 0, 256, 190, {10, 10, 34}, {60, 32, 72});
    for (int i = 0; i < 7; i++) {
        const float x = static_cast<float>(i) * 38 - 6, w = 34 + Chance(i, 81) * 10, h = 70 + Chance(i, 82) * 84;
        const Rgb wall = i % 2 ? Rgb{40, 30, 54} : Rgb{30, 28, 48};
        c.Box(x, 190 - h, w, h, wall);
        for (float y = 196 - h; y < 150; y += 11) {
            for (float a = x + 4; a < x + w - 6; a += 9) {
                const float on = Chance(static_cast<int>(a * 3 + y * 17), 83);
                c.Box(a, y, 5, 6, on > 0.62f ? Rgb{255, 208, 120} : on > 0.55f ? Rgb{136, 196, 255} : Rgb{20, 18, 34});
            }
        }
        c.Box(x + 2, 158, w - 4, 26, i % 3 == 0 ? Rgb{255, 196, 112} : i % 3 == 1 ? Rgb{96, 200, 232} : Rgb{240, 112, 168}, 0.8f);
        c.Box(x + 2, 152, w - 4, 6, i % 2 ? kRed : Rgb{40, 120, 96});
    }
    c.Neon("PIZZA", 58, 134, 11, 2.4f, kOrange);
    c.Neon("RECORDS", 186, 132, 9, 2, kCyan);
    c.Fade(0, 190, 256, 66, {52, 46, 64}, {22, 20, 34});
    for (int i = 0; i < 8; i++) { // wet, with the lights in it
        const float x = 12 + static_cast<float>(i) * 33;
        c.Box(x, 192, 7, 50, i % 3 == 0 ? kOrange : i % 3 == 1 ? kCyan : kPink, 0.16f, 3);
    }
    for (int i = 0; i < 5; i++) {
        c.Box(static_cast<float>(i) * 56 + 6, 222, 30, 3, {232, 208, 120}, 0.8f);
    }
}

void PaintDoors(Canvas c) {
    // left: a hall's door, padded, with a round window; right: the ticket window
    c.Clip(0, 0, 128, 256);
    c.Fade(0, 0, 128, 256, {132, 24, 44}, {84, 14, 32});
    for (int j = 0; j < 9; j++) {
        for (int i = 0; i < 5; i++) {
            const float x = static_cast<float>(i) * 32 + (j % 2 ? 16.0f : 0.0f), y = static_cast<float>(j) * 30 + 8;
            c.Line({x, y}, {x + 16, y + 30}, 1.6f, {60, 8, 24}, 0.7f, 2);
            c.Line({x, y}, {x - 16, y + 30}, 1.6f, {60, 8, 24}, 0.7f, 2);
            c.Oval(x, y, 2.6f, 2.6f, {236, 184, 88});
        }
    }
    c.Oval(64, 72, 27, 27, {226, 172, 80});
    c.Oval(64, 72, 22, 22, {40, 44, 84});
    c.Poly({{44, 80}, {72, 52}, {80, 56}, {48, 90}}, {140, 168, 232}, 0.35f);
    c.Box(4, 128, 34, 46, {226, 172, 80}, 1, 3);
    c.Box(7, 131, 28, 40, {250, 208, 120}, 1, 2);
    c.Box(0, 226, 128, 30, {196, 144, 64});
    for (const float x : {0.0f, 124.0f}) {
        c.Box(x, 0, 4, 256, {40, 10, 18});
    }
    c.Clip(128, 0, 128, 256);
    c.Fade(128, 0, 128, 256, {255, 224, 160}, {240, 172, 104});
    c.Box(140, 20, 104, 44, {40, 20, 44});
    c.Text("ADULT 5.00", 192, 27, 8, 1.6f, kYellow);
    c.Text("CHILD 3.00", 192, 42, 8, 1.6f, kYellow);
    c.Oval(192, 126, 18, 20, {236, 184, 148}); // who sells them
    c.Oval(192, 113, 21, 13, {92, 48, 32});
    c.Oval(185, 128, 2, 2.6f, kInk);
    c.Oval(199, 128, 2, 2.6f, kInk);
    c.Way({{185, 136}, {192, 139}, {199, 136}}, 1.8f, {160, 60, 60});
    c.Box(162, 146, 60, 70, {200, 32, 52}, 1, 14);
    c.Box(188, 148, 8, 60, kCream);
    c.Box(178, 146, 28, 7, kInk, 1, 3);
    c.Box(128, 200, 128, 56, {112, 60, 36});
    c.Box(150, 192, 84, 9, {236, 236, 244});
    c.All();
}

// ---- What stands in it ----

struct Lobby {
    Builder& b;
    Maker m;

    /// Bulbs that chase along a line.
    void Bulbs(const V3& a, const V3& c, float every, float r = 0.036f, float glow = 1.35f) {
        const V3 d = c - a;
        const int n = std::max(1, static_cast<int>(std::lround(std::sqrt(Dot(d, d)) / every)));
        for (int i = 0; i <= n; i++) {
            b.kind = static_cast<uint8_t>(1 + i % 3);
            m.Ball(a + d * (static_cast<float>(i) / static_cast<float>(n)), r, 'l', glow, 4);
        }
        b.kind = 0;
    }
    void BulbFrame(float x0, float y0, float x1, float y1, float z, float every) {
        Bulbs({x0, y0, z}, {x1, y0, z}, every);
        Bulbs({x1, y0 + every, z}, {x1, y1 - every, z}, every);
        Bulbs({x1, y1, z}, {x0, y1, z}, every);
        Bulbs({x0, y1 - every, z}, {x0, y0 + every, z}, every);
    }

    void Room() {
        // The floor: carpet, with stone by the counter and at both ends.
        const auto floor = [&](float x0, float z0, float x1, float z1, TownTile tile, float repeat, float cell, float y = 0.0f) {
            b.cell = cell;
            b.Picture({x0, y, z1}, {x1 - x0, 0, 0}, {0, 0, z0 - z1}, tile, x0 / repeat, z0 / repeat, x1 / repeat, z1 / repeat);
        };
        floor(-3.4f, kFar, kHalf, 5.0f, kCarpet, 3.4f, 0.55f);
        floor(-kHalf, kFar, -3.4f, -16.0f, kCarpet, 3.4f, 0.8f);
        floor(-kHalf, -16.0f, -3.4f, 5.0f, kMarble, 2.4f, 0.55f);
        floor(-kHalf, 5.0f, kHalf, kNear, kMarble, 2.4f, 0.8f);
        for (const auto& [x0, z0, x1, z1] : {std::array{-3.45f, -15.95f, -3.35f, 4.95f}, std::array{-kHalf, -16.05f, -3.35f, -15.95f},
                                            std::array{-3.45f, 4.95f, kHalf, 5.05f}}) {
            const auto [u, v] = b.InkAt('g');
            b.Picture({x0, 0.008f, z1}, {x1 - x0, 0, 0}, {0, 0, z0 - z1}, kPalette, u, v, u, v);
        }
        // The walls; the front has its doors.
        b.cell = 0.9f;
        const auto wall = [&](const V3& at, const V3& right, float w) {
            b.Picture(at, right, {0, kLow, 0}, kWall, 0, 0, w / 2.0f, 1);
        };
        wall({-kHalf, 0, kNear}, {0, 0, kFar - kNear}, kNear - kFar);
        wall({kHalf, 0, kFar}, {0, 0, kNear - kFar}, kNear - kFar);
        wall({-kHalf, 0, kFar}, {2 * kHalf, 0, 0}, 2 * kHalf);
        wall({-4.2f, 0, kNear}, {-(kHalf - 4.2f), 0, 0}, kHalf - 4.2f);
        wall({kHalf, 0, kNear}, {-(kHalf - 4.2f), 0, 0}, kHalf - 4.2f);
        // The ceiling: low at the sides, high over the middle, with tubes of light along its edges.
        b.cell = 1.1f;
        const auto [du, dv] = b.InkAt('d');
        const auto [nu, nv] = b.InkAt('n');
        for (const float s : {-1.0f, 1.0f}) {
            const float x0 = s < 0 ? -kHalf : kCove, w = kHalf - kCove;
            b.Picture({x0, kLow, kFar}, {w, 0, 0}, {0, 0, kNear - kFar}, kPalette, du, dv, du, dv);
            // up to the high part
            b.Picture({s * kCove, kLow, s < 0 ? kNear : kFar}, {0, 0, s < 0 ? kFar - kNear : kNear - kFar}, {0, kHigh - kLow, 0}, kPalette, nu, nv, nu, nv);
            const char ink = s < 0 ? 'P' : 'C';
            m.Bar({s * kCove, kLow - 0.03f, kFar + 0.1f}, {s * kCove, kLow - 0.03f, kNear - 0.1f}, 0.035f, ink, 1.9f, 8);
            m.Bar({s * (kCove - 0.05f), kHigh - 0.35f, kFar + 0.1f}, {s * (kCove - 0.05f), kHigh - 0.35f, kNear - 0.1f}, 0.03f, s < 0 ? 'V' : 'B', 1.7f, 6);
            const V3 light = s < 0 ? V3{0.62f, 0.10f, 0.40f} : V3{0.08f, 0.38f, 0.62f};
            for (float z = kFar + 2.0f; z < kNear; z += 4.0f) {
                b.Light({s * (kCove - 0.5f), kLow + 1.3f, z}, light, 2.4f);
            }
            for (float z = -25.5f; z < 8.0f; z += 3.0f) { // lamps let into it
                m.Lathe({s * 6.2f, kLow - 0.02f, z}, {{0.13f, 0.0f}, {0.16f, 0.02f}}, 12, 's');
                m.Flat({s * 6.2f - 0.11f, kLow - 0.012f, z - 0.11f}, {0.22f, 0, 0}, {0, 0, 0.22f}, 'l', 1.9f);
            }
            for (float z = -24.0f; z < 8.0f; z += 6.0f) {
                b.Light({s * 6.2f, kLow - 0.25f, z}, {0.85f, 0.62f, 0.38f}, 2.2f);
            }
        }
        b.Picture({-kCove, kHigh, kFar}, {2 * kCove, 0, 0}, {0, 0, kNear - kFar}, kPalette, nu, nv, nu, nv);
        for (const float z : {kFar, kNear}) { // the high part's ends
            b.Picture({z < 0 ? -kCove : kCove, kLow, z}, {z < 0 ? 2 * kCove : -2 * kCove, 0, 0}, {0, kHigh - kLow, 0}, kPalette, nu, nv, nu, nv);
        }
        for (int i = 0; i < 420; i++) { // little stars in it
            const float x = (Chance(i, 91) - 0.5f) * 2 * (kCove - 0.2f), z = kFar + 0.4f + Chance(i, 92) * (kNear - kFar - 0.8f), r = 0.012f + 0.02f * Chance(i, 93);
            m.Flat({x - r, kHigh - 0.01f, z - r}, {2 * r, 0, 0}, {0, 0, 2 * r}, i % 5 ? 'w' : 'C', 1.6f);
        }
        // A mirror ball over the middle.
        b.kind = 7;
        const V3 ball{0, kHigh - 0.75f + 0.0f, -14.0f};
        for (int j = 0; j < 12; j++) {
            for (int i = 0; i < 24; i++) { // mirrors, each with its own bit of the room
                const float seen = Chance(i * 31 + j, 97);
                m.Surface([&](float u, float v) -> V3 {
                    const float a = (static_cast<float>(i) + u * 0.92f) * 0.2617994f, e = ((static_cast<float>(j) + v * 0.92f) / 12.0f - 0.5f) * 3.1415927f;
                    return ball + V3{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)} * 0.42f;
                }, 1, 1, seen < 0.08f ? 'w' : seen < 0.2f ? 'P' : seen < 0.32f ? 'C' : seen < 0.6f ? 's' : 'v', seen < 0.08f ? 1.9f : seen < 0.32f ? 0.9f : 0.0f);
            }
        }
        b.kind = 0;
    }

    /// Red velvet between gold.
    void Drape(float x, float w, float h, float z) {
        m.Surface([=](float u, float v) -> V3 {
            return {x + u * w, v * h, z + 0.09f + 0.07f * std::sin(u * w * 13.0f)};
        }, std::max(8, static_cast<int>(w * 12)), 5, kDrape, {0, 0}, {w / 1.6f, 1});
    }

    /// The far end: the way to the halls, a sign over it, films beside.
    void Halls() {
        m.place = {{0, 0, kFar}, 0};
        for (const float s : {-1.0f, 1.0f}) {
            Door(s * 5.4f, s < 0 ? 0 : 1);
        }
        // the grand sign over the middle
        b.cell = 0.6f;
        m.Box({-3.3f, 3.15f, 0.02f}, {3.3f, 4.35f, 0.62f}, 'm');
        m.Box({-3.4f, 4.35f, 0.02f}, {3.4f, 4.5f, 0.72f}, 'g');
        m.Box({-3.4f, 3.02f, 0.02f}, {3.4f, 3.15f, 0.72f}, 'g');
        m.Picture(-3.1f, 3.28f, 0.635f, 6.2f, 0.95f, kFilmsA, 0, 0.75f, 1, 1, 1.5f);
        BulbFrame(-3.2f, 3.22f, 3.2f, 4.28f, 0.68f, 0.2f);
        Drape(-3.3f, 2.2f, 3.0f, 0.05f);
        Drape(1.1f, 2.2f, 3.0f, 0.05f);
        // between them the films of the week
        m.Box({-1.05f, 0, 0.02f}, {1.05f, 3.0f, 0.1f}, 'm');
        Poster(-0.52f, 0.75f, 0.1f, kFilmsA, 0);
        Poster(0.52f, 0.75f, 0.1f, kFilmsB, 1);
        b.Light({0, 2.6f, kFar + 2.4f}, {1.5f, 1.05f, 0.6f}, 2.6f);
        b.Light({-5.4f, 3.2f, kFar + 1.8f}, {1.0f, 0.7f, 0.4f}, 2.0f);
        b.Light({5.4f, 3.2f, kFar + 1.8f}, {1.0f, 0.7f, 0.4f}, 2.0f);
        // and along the walls
        for (const float s : {-1.0f, 1.0f}) {
            m.place = {{s * kHalf, 0, 0}, s < 0 ? 1 : 3};
            const auto x_of = [s](float z) { return s < 0 ? -z : z; };
            for (int i = 0; i < 2; i++) {
                const float x = x_of(-24.2f + static_cast<float>(i) * 1.9f);
                Poster(x, 0.95f, 0.03f, (i + (s < 0)) % 2 ? kFilmsA : kFilmsB, (i + 1) % 2);
            }
            m.Box({x_of(-23.25f) - 1.75f, 2.72f, 0.02f}, {x_of(-23.25f) + 1.75f, 3.3f, 0.22f}, 'm');
            m.Picture(x_of(-23.25f) - 1.7f, 2.76f, 0.23f, 3.4f, 0.5f, s < 0 ? kFilmsB : kFilmsA, 0, 0.75f, 1, 1, 1.4f);
            Bench(x_of(-23.25f), 0.45f);
            Door(x_of(-19.2f), s < 0 ? 2 : 3);
            b.Light({s * 7.6f, 3.0f, -22.4f}, {0.8f, 0.6f, 0.4f}, 1.8f);
        }
        m.place = {};
        // ropes that lead there
        for (const float s : {-1.0f, 1.0f}) {
            for (int i = 0; i < 5; i++) {
                const float z = -17.2f - static_cast<float>(i) * 1.9f;
                Post(s * 2.45f, z);
                if (i) {
                    m.Rope({s * 2.45f, 0.88f, z + 1.9f}, {s * 2.45f, 0.88f, z}, 0.026f, 0.2f, 'r');
                }
            }
        }
        // the one who tears the tickets has gone for a break
        m.Box({2.75f, 0, -17.0f}, {3.35f, 1.05f, -16.6f}, 'N');
        m.Box({2.68f, 1.05f, -17.06f}, {3.42f, 1.11f, -16.54f}, 'g');
        m.Box({2.95f, 1.11f, -16.95f}, {3.2f, 1.35f, -16.7f}, 'r');
        Plant(-8.2f, -16.9f);
        Plant(8.2f, -16.9f);
        Plant(-8.2f, -26.2f);
        Plant(8.2f, -26.2f);
    }
    void Post(float x, float z) {
        m.Lathe({x, 0, z}, {{0.17f, 0}, {0.17f, 0.025f}, {0.05f, 0.05f}, {0.028f, 0.09f}, {0.028f, 0.92f}, {0.05f, 0.94f}, {0.0f, 1.0f}}, 10, 'g');
        m.Shade({x - 0.1f, 0, z - 0.1f}, {x + 0.1f, 0.9f, z + 0.1f});
    }
    void Door(float x, int hall) {
        b.cell = 0.7f;
        m.Box({x - 1.15f, 0, 0.02f}, {x + 1.15f, 2.6f, 0.1f}, 'g');
        for (const float s : {-1.0f, 1.0f}) { // the second one mirrored
            m.Picture(s < 0 ? x - 1.03f : x, 0.0f, 0.115f, 1.03f, 2.48f, kDoors, s < 0 ? 0.5f : 0.0f, 0, s < 0 ? 0.0f : 0.5f, 1);
        }
        const float u = static_cast<float>(hall) * 48.0f / 256.0f + 3.0f / 256.0f;
        m.Box({x - 0.36f, 2.72f, 0.02f}, {x + 0.36f, 3.44f, 0.14f}, 'm');
        m.Picture(x - 0.33f, 2.75f, 0.15f, 0.66f, 0.66f, kSigns, u, 201.0f / 256.0f, u + 46.0f / 256.0f, 247.0f / 256.0f, 1.3f);
    }
    /// A film in a lit case with bulbs around it; `x` its middle, `y` its foot.
    void Poster(float x, float y, float z, TownTile page, int which) {
        constexpr float kW = 0.86f, kH = 1.32f;
        m.Box({x - kW * 0.5f - 0.09f, y - 0.09f, z}, {x + kW * 0.5f + 0.09f, y + kH + 0.09f, z + 0.09f}, 'g');
        const float u = (which ? 132.0f : 4.0f) / 256.0f;
        m.Picture(x - kW * 0.5f, y, z + 0.1f, kW, kH, page, u, 4.0f / 256.0f, u + 120.0f / 256.0f, 188.0f / 256.0f, 1.15f);
        BulbFrame(x - kW * 0.5f - 0.045f, y - 0.045f, x + kW * 0.5f + 0.045f, y + kH + 0.045f, z + 0.1f, 0.145f);
    }
    void Bench(float x, float z) {
        m.Box({x - 0.95f, 0.36f, z - 0.24f}, {x + 0.95f, 0.5f, z + 0.24f}, 'r');
        for (const float s : {-0.8f, 0.8f}) {
            m.Box({x + s - 0.04f, 0, z - 0.2f}, {x + s + 0.04f, 0.36f, z + 0.2f}, 'g');
        }
    }
    void Plant(float x, float z) {
        m.Lathe({x, 0, z}, {{0.2f, 0}, {0.3f, 0.5f}, {0.32f, 0.52f}, {0.28f, 0.52f}, {0.0f, 0.46f}}, 12, 'g');
        m.Shade({x - 0.25f, 0, z - 0.25f}, {x + 0.25f, 0.5f, z + 0.25f});
        for (int i = 0; i < 11; i++) {
            const float a = static_cast<float>(i) * 2.4f, out = 0.35f + 0.35f * Chance(i, 95), up = 1.1f + 0.7f * Chance(i, 96);
            for (const bool back : {false, true}) { // a leaf has two sides
                m.Surface([=](float u, float v) -> V3 {
                    const float w = 0.075f * std::sin(std::min(v * 1.15f, 1.0f) * 3.1f) * (back ? 1.0f - 2.0f * u : 2.0f * u - 1.0f);
                    const float r = out * v * v, y = 0.45f + (up - 0.45f) * v * (1.25f - 0.25f * v * v);
                    return {x + std::sin(a) * r + std::cos(a) * w, y, z + std::cos(a) * r - std::sin(a) * w};
                }, 1, 6, i % 3 ? 'e' : 'E');
            }
        }
    }

    /// The counter on the left, its case of sweets, the corn, the fountain and the boards over it.
    void Snacks() {
        constexpr float kZ0 = -15.0f, kZ1 = -3.2f, kLong = kZ1 - kZ0;
        // looked at from the way: x runs toward -Z, its middle at 0
        m.place = {{-5.0f, 0, (kZ0 + kZ1) * 0.5f}, 1};
        constexpr float kW = kLong * 0.5f;
        b.cell = 0.45f;
        m.Box({-kW, 0, -0.75f}, {kW, 0.14f, -0.02f}, 'k');
        m.Box({-kW, 0.14f, -0.75f}, {kW, 0.3f, 0.03f}, 'r');
        m.Box({-kW, 0.88f, -0.75f}, {kW, 1.0f, 0.03f}, 'g');
        m.Shade({-kW, 0.3f, -0.75f}, {kW, 0.88f, 0.0f});
        for (int i = 0; i < 6; i++) { // cases, with a pillar between
            const float x = -kW + static_cast<float>(i) * kLong / 6.0f;
            m.Picture(x + 0.06f, 0.3f, -0.03f, kLong / 6.0f - 0.12f, 0.58f, kCandy, i % 2 ? 0.0f : 0.02f, 0.0f, i % 2 ? 0.98f : 1.0f, 0.664f, 1.05f);
            m.Box({x - 0.06f, 0.3f, -0.1f}, {x + 0.06f, 0.88f, 0.0f}, 'g', 0, false);
        }
        m.Box({kW - 0.06f, 0.3f, -0.1f}, {kW, 0.88f, 0.0f}, 'g', 0, false);
        m.Flat({-kW - 0.05f, 1.045f, 0.09f}, {kLong + 0.1f, 0, 0}, {0, 0, -0.9f}, kMarble, 0, 0.27f, kLong / 1.4f, 0.47f);
        m.Flat({-kW - 0.05f, 1.0f, 0.09f}, {kLong + 0.1f, 0, 0}, {0, 0.045f, 0}, 's');
        m.Bar({-kW, 0.955f, 0.07f}, {kW, 0.955f, 0.07f}, 0.022f, 'C', 1.6f);
        // what stands on it
        Popcorn(-3.6f);
        Popcorn(1.9f);
        Fountain(-0.7f);
        Till(-2.1f);
        Till(3.9f);
        Cups(0.5f);
        Cups(4.9f);
        Straws(0.95f);
        Straws(-4.9f);
        Bucket({-2.75f, 1.05f, -0.2f}, 0.8f);
        Bucket({3.1f, 1.05f, -0.15f}, 1.0f);
        Bucket({3.38f, 1.05f, -0.28f}, 0.7f);
        // behind it
        m.place = {{-kHalf, 0, (kZ0 + kZ1) * 0.5f}, 1};
        m.Box({-kW, 0, 0.0f}, {kW, 0.95f, 0.62f}, 'N');
        m.Box({-kW, 0.95f, 0.0f}, {kW, 1.0f, 0.66f}, 's');
        for (int i = 0; i < 6; i++) {
            const float x = -kW + 0.98f + static_cast<float>(i) * 1.97f;
            Menu(x, i % 4);
        }
        for (int i = 0; i < 5; i++) { // syrup, boxes, a hot dog's rollers
            const float x = -4.9f + static_cast<float>(i) * 2.4f;
            if (i % 2) {
                m.Box({x - 0.5f, 1.0f, 0.1f}, {x + 0.5f, 1.42f, 0.5f}, 's');
                for (int k = 0; k < 5; k++) {
                    m.Bar({x - 0.42f, 1.46f, 0.14f + 0.08f * static_cast<float>(k)}, {x + 0.42f, 1.46f, 0.14f + 0.08f * static_cast<float>(k)}, 0.03f, 'o', 0, 8);
                }
                b.Light(m.place.To({x, 1.9f, 0.6f}), {0.7f, 0.35f, 0.12f}, 0.7f);
            } else {
                for (int k = 0; k < 4; k++) {
                    const float a = x - 0.45f + 0.3f * static_cast<float>(k);
                    m.Lathe({a, 1.0f, 0.3f}, {{0.075f, 0}, {0.075f, 0.24f}, {0.03f, 0.31f}, {0.03f, 0.36f}, {0, 0.36f}}, 10, "rybG"[k]);
                }
            }
        }
        // the roof over the counter, with its name in tubes
        m.place = {{-5.0f, 0, (kZ0 + kZ1) * 0.5f}, 1};
        b.cell = 0.8f;
        m.Box({-kW - 0.2f, 3.35f, -0.5f}, {kW + 0.2f, kLow - 0.01f, 0.25f}, 'm', 0, false);
        m.Box({-kW - 0.25f, 3.27f, -0.55f}, {kW + 0.25f, 3.35f, 0.3f}, 'g', 0, false);
        Bulbs({-kW - 0.15f, 3.31f, 0.33f}, {kW + 0.15f, 3.31f, 0.33f}, 0.22f);
        m.Picture(-1.95f, 3.4f, 0.26f, 3.9f, 0.95f, kSigns, 0, 0, 1, 0.25f, 0.9f);
        m.Tubes("SNACKS", 0, 3.6f, 0.34f, 0.54f, 0.026f, 'P', 1.95f);
        for (const float s : {-1.0f, 1.0f}) {
            for (int k = 0; k < 3; k++) {
                const float x = s * (2.6f + static_cast<float>(k) * 1.15f);
                Awning(x);
            }
        }
        for (const float x : {-4.4f, -1.5f, 1.5f, 4.4f}) {
            b.Light(m.place.To({x, 2.95f, -1.3f}), {1.25f, 0.92f, 0.52f}, 1.8f);
            b.Light(m.place.To({x, 2.5f, 1.1f}), {0.50f, 0.26f, 0.30f}, 1.6f);
        }
        m.place = {};
        for (const float z : {kZ0 - 0.15f, kZ1 + 0.15f}) { // pillars at its ends
            Pillar(-5.0f, z);
        }
    }
    /// A star of tubes in the counter's roof.
    void Awning(float x) {
        std::vector<P2> star;
        for (int i = 0; i <= 10; i++) {
            const float a = static_cast<float>(i) * 0.6283185f, r = i % 2 ? 0.13f : 0.3f;
            star.push_back({std::sin(a) * r, std::cos(a) * r});
        }
        b.kind = x > 4.5f ? uint8_t{4} : uint8_t{0};
        for (std::size_t i = 0; i + 1 < star.size(); i++) {
            m.Bar({x + star[i][0], 3.86f + star[i][1], 0.3f}, {x + star[i + 1][0], 3.86f + star[i + 1][1], 0.3f}, 0.018f, 'Y', 1.8f, 5);
        }
        b.kind = 0;
    }
    void Pillar(float x, float z) {
        m.Lathe({x, 0, z}, {{0.34f, 0}, {0.34f, 0.16f}, {0.25f, 0.22f}, {0.22f, 0.3f}, {0.22f, 3.9f}, {0.3f, 4.1f}, {0.36f, 4.15f}, {0.36f, kLow}}, 16, 'm');
        for (const float y : {0.25f, 3.95f}) {
            m.Lathe({x, y, z}, {{0.27f, 0}, {0.27f, 0.06f}, {0.2f, 0.09f}}, 16, 'g');
        }
        for (const float y : {1.6f, 1.75f, 1.9f}) {
            m.Lathe({x, y, z}, {{0.225f, 0}, {0.25f, 0.02f}, {0.25f, 0.045f}, {0.225f, 0.065f}}, 16, y == 1.75f ? 'C' : 'P', 1.7f);
        }
        m.Shade({x - 0.2f, 0, z - 0.2f}, {x + 0.2f, kLow, z + 0.2f});
    }
    void Popcorn(float x) {
        const float z = -0.38f, y = 1.05f;
        m.Box({x - 0.36f, y, z - 0.28f}, {x + 0.36f, y + 0.2f, z + 0.28f}, 'r');
        m.Box({x - 0.36f, y + 0.86f, z - 0.28f}, {x + 0.36f, y + 0.98f, z + 0.28f}, 'r');
        m.Lathe({x, y + 0.98f, z}, {{0.36f, 0}, {0.3f, 0.09f}, {0.12f, 0.16f}, {0, 0.17f}}, 4, 'r');
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-1.0f, 1.0f}) {
                m.Bar({x + sx * 0.34f, y + 0.2f, z + sz * 0.26f}, {x + sx * 0.34f, y + 0.86f, z + sz * 0.26f}, 0.016f, 'g');
            }
        }
        m.Flat({x - 0.34f, y + 0.2f, z - 0.27f}, {0.68f, 0, 0}, {0, 0.66f, 0}, 'c', 0.95f); // its lit back
        m.Flat({x - 0.34f, y + 0.855f, z - 0.27f}, {0.68f, 0, 0}, {0, 0, 0.54f}, 'l', 1.6f);
        m.Lathe({x, y + 0.56f, z}, {{0.0f, 0}, {0.11f, 0.02f}, {0.13f, 0.15f}, {0.1f, 0.17f}}, 12, 's'); // the kettle
        m.Bar({x, y + 0.72f, z}, {x, y + 0.86f, z}, 0.012f, 's');
        // the corn: a heap, and some that jumps
        m.Surface([=](float u, float v) -> V3 {
            const float px = x + (u - 0.5f) * 0.66f, pz = z + 0.25f - v * 0.5f;
            const float n = 0.022f * std::sin(px * 61.0f + pz * 23.0f) + 0.018f * std::sin(pz * 71.0f - px * 37.0f);
            return {px, y + 0.24f + 0.16f * std::cos((u - 0.5f) * 2.6f) * std::cos((v - 0.5f) * 2.2f) + n, pz};
        }, 14, 10, 'c');
        m.Flat({x - 0.33f, y + 0.2f, z + 0.25f}, {0.66f, 0, 0}, {0, 0.13f, 0}, 'c', 0.9f);
        for (int i = 0; i < 34; i++) {
            b.kind = i % 2 ? static_cast<uint8_t>(10 + i / 2 % 6) : uint8_t{0};
            const V3 at{x + (Chance(i, 101) - 0.5f) * 0.58f, y + 0.36f + 0.07f * Chance(i, 103), z + (Chance(i, 102) - 0.45f) * 0.42f};
            m.Ball(at, 0.018f + 0.012f * Chance(i, 104), i % 4 ? 'w' : 'y', 1.1f, 4);
        }
        b.kind = 0;
        b.Light(m.place.To({x, y + 0.6f, z + 0.75f}), {0.8f, 0.55f, 0.25f}, 0.8f);
    }
    void Fountain(float x) {
        const float y = 1.045f;
        m.Box({x - 0.62f, y, -0.62f}, {x + 0.62f, y + 0.08f, -0.12f}, 'k');
        m.Box({x - 0.62f, y + 0.08f, -0.62f}, {x + 0.62f, y + 0.86f, -0.36f}, 's');
        m.Box({x - 0.62f, y + 0.55f, -0.36f}, {x + 0.62f, y + 0.86f, -0.16f}, 'k');
        for (int i = 0; i < 5; i++) {
            const float a = x - 0.48f + 0.24f * static_cast<float>(i);
            m.Box({a - 0.09f, y + 0.6f, -0.16f}, {a + 0.09f, y + 0.81f, -0.145f}, "RYGBo"[i], 1.35f, false);
            m.Bar({a, y + 0.44f, -0.25f}, {a, y + 0.55f, -0.25f}, 0.022f, 's');
            m.Box({a - 0.03f, y + 0.4f, -0.22f}, {a + 0.03f, y + 0.5f, -0.19f}, 'k', 0, false);
        }
    }
    void Till(float x) {
        const float y = 1.045f;
        m.Box({x - 0.2f, y, -0.55f}, {x + 0.2f, y + 0.14f, -0.12f}, 'k');
        m.Flat({x - 0.18f, y + 0.142f, -0.14f}, {0.36f, 0, 0}, {0, 0.1f, -0.2f}, 's');
        m.Box({x - 0.15f, y + 0.24f, -0.5f}, {x + 0.15f, y + 0.44f, -0.44f}, 'k');
        m.Picture(x - 0.12f, y + 0.28f, -0.43f, 0.24f, 0.12f, kSigns, 0.02f, 0.02f, 0.06f, 0.04f, 0.6f);
        m.Box({x - 0.1f, y + 0.31f, -0.435f}, {x + 0.1f, y + 0.37f, -0.425f}, 'G', 1.5f, false);
    }
    void Cups(float x) {
        for (int i = 0; i < 3; i++) {
            const float a = x - 0.2f + 0.17f * static_cast<float>(i), h = 0.32f + 0.12f * static_cast<float>(i % 2);
            m.Lathe({a, 1.045f, -0.42f}, {{0.065f, 0}, {0.052f, h}, {0.058f, h}, {0.045f, h - 0.02f}, {0, h - 0.02f}}, 10, i % 2 ? 'w' : 'r');
        }
    }
    void Straws(float x) {
        m.Lathe({x, 1.045f, -0.3f}, {{0.055f, 0}, {0.055f, 0.13f}, {0.045f, 0.13f}, {0, 0.1f}}, 10, 's');
        for (int i = 0; i < 9; i++) {
            const float a = static_cast<float>(i) * 0.7f;
            m.Bar({x + 0.02f * std::sin(a), 1.12f, -0.3f + 0.02f * std::cos(a)}, {x + 0.05f * std::sin(a), 1.34f, -0.3f + 0.05f * std::cos(a)}, 0.005f, i % 2 ? 'r' : 'w', 0, 4);
        }
    }
    /// A striped bucket of corn, `s` its size.
    void Bucket(const V3& at, float s) {
        for (int i = 0; i < 12; i++) {
            m.Surface([=](float u, float v) -> V3 {
                const float a = (static_cast<float>(i) + u) * 0.5235988f, r = s * (0.1f + 0.045f * v);
                return {at[0] + std::sin(a) * r, at[1] + v * 0.27f * s, at[2] + std::cos(a) * r};
            }, 1, 2, i % 2 ? 'r' : 'w');
        }
        m.Ball({at[0], at[1] + 0.25f * s, at[2]}, 0.135f * s, 'c', 0, 10, {1, 0.55f, 1});
        for (int i = 0; i < 22; i++) {
            const float a = static_cast<float>(i) * 2.4f, r = std::sqrt(static_cast<float>(i) / 22.0f) * 0.125f * s;
            m.Ball({at[0] + std::sin(a) * r, at[1] + (0.32f - r * r * 3.0f) * s, at[2] + std::cos(a) * r}, (0.02f + 0.012f * Chance(i, 107)) * s, i % 4 ? 'w' : 'y', 0, 5);
        }
        m.Shade({at[0] - 0.1f * s, at[1], at[2] - 0.1f * s}, {at[0] + 0.1f * s, at[1] + 0.27f * s, at[2] + 0.1f * s});
    }
    void Menu(float x, int which) {
        const float u = which % 2 ? 0.5f : 0.0f, v = which / 2 ? 0.5f : 0.0f;
        m.Box({x - 0.93f, 1.82f, 0.02f}, {x + 0.93f, 3.3f, 0.14f}, 'k', 0, false);
        m.Picture(x - 0.88f, 1.87f, 0.155f, 1.76f, 1.38f, kMenu, u + 0.012f, v + 0.012f, u + 0.488f, v + 0.488f, 1.2f);
    }

    /// The arcade on the right.
    void Arcade() {
        // a lower roof with tubes, its name over the way in
        m.place = {{5.3f, 0, -7.6f}, 3};
        b.cell = 0.8f;
        m.Box({-6.1f, 3.35f, -0.4f}, {6.1f, kLow - 0.01f, 0.35f}, 'n', 0, false);
        m.Box({-6.15f, 3.27f, -0.45f}, {6.15f, 3.35f, 0.4f}, 's', 0, false);
        m.Picture(-1.95f, 3.4f, 0.36f, 3.9f, 0.95f, kSigns, 0, 0.25f, 1, 0.5f, 0.9f);
        m.Tubes("ARCADE", 0, 3.6f, 0.44f, 0.54f, 0.026f, 'C', 1.95f);
        for (const float s : {-1.0f, 1.0f}) { // shapes of the time
            const auto at = [&](float x, float y) -> V3 { return {s * x, y, 0.4f}; };
            m.Bar(at(2.5f, 3.6f), at(3.1f, 4.2f), 0.018f, 'P', 1.8f);
            m.Bar(at(3.1f, 4.2f), at(3.7f, 3.6f), 0.018f, 'P', 1.8f);
            m.Bar(at(3.7f, 3.6f), at(2.5f, 3.6f), 0.018f, 'P', 1.8f);
            for (int k = 0; k < 4; k++) {
                const float x = 4.1f + 0.36f * static_cast<float>(k);
                m.Bar(at(x, k % 2 ? 4.15f : 3.65f), at(x + 0.36f, k % 2 ? 3.65f : 4.15f), 0.018f, 'Y', 1.8f);
            }
        }
        m.Bar({-6.1f, 3.31f, 0.42f}, {6.1f, 3.31f, 0.42f}, 0.022f, 'V', 1.8f);
        // cabinets along the way, looking at it; and a second row at the wall
        for (int i = 0; i < 5; i++) {
            m.place = {{5.55f, 0, -2.6f - 1.02f * static_cast<float>(i)}, 3};
            Cabinet(i % 5, i % 2);
        }
        Claw(5.35f, -8.75f);
        for (int i = 0; i < 3; i++) {
            m.place = {{5.55f, 0, -10.5f - 1.02f * static_cast<float>(i)}, 3};
            Cabinet((i + 2) % 5, (i + 1) % 2);
        }
        for (int i = 0; i < 9; i++) {
            m.place = {{8.85f, 0, -2.4f - 1.25f * static_cast<float>(i)}, 3};
            Cabinet((i * 2 + 1) % 5, (i + 1) % 2);
        }
        m.place = {};
        for (const auto& [x, z, light] : {std::tuple{4.1f, -3.6f, V3{0.40f, 0.34f, 0.85f}}, std::tuple{4.1f, -6.2f, V3{0.70f, 0.30f, 0.45f}},
                                          std::tuple{4.1f, -11.5f, V3{0.28f, 0.50f, 0.80f}}, std::tuple{7.1f, -4.0f, V3{0.75f, 0.25f, 0.70f}},
                                          std::tuple{7.1f, -8.0f, V3{0.25f, 0.55f, 0.85f}}, std::tuple{7.1f, -12.0f, V3{0.65f, 0.35f, 0.80f}}}) {
            b.Light({x, 1.9f, z}, light, 1.5f);
        }
        Pillar(5.1f, -1.5f);
        Pillar(5.1f, -13.75f);
        // gum balls by the pillar, and one that changes notes
        Gum(4.35f, -14.2f, 'r');
        Gum(4.85f, -14.75f, 'b');
        Gum(5.4f, -14.95f, 'G');
        m.place = {{8.95f, 0, -14.6f}, 3};
        m.Box({-0.35f, 0, -0.0f}, {0.35f, 1.5f, 0.4f}, 's');
        m.Box({-0.3f, 1.05f, 0.4f}, {0.3f, 1.42f, 0.42f}, 'Y', 1.1f, false);
        m.Box({-0.12f, 0.75f, 0.4f}, {0.12f, 0.8f, 0.43f}, 'G', 1.6f, false);
        m.Box({-0.2f, 0.3f, 0.4f}, {0.2f, 0.5f, 0.42f}, 'k', 0, false);
        m.place = {};
    }
    /// One that stands up, `game` on its screen; the player's side at z = 0.
    void Cabinet(int game, int art) {
        constexpr float kW = 0.33f; // half
        b.cell = 0.45f;
        const std::vector<P2> front{{0.0f, 0.0f}, {0.86f, 0.0f}, {0.98f, 0.16f}, {1.06f, 0.16f}, {1.14f, -0.12f}, {1.66f, -0.3f}, {1.7f, -0.02f}, {1.94f, 0.0f}, {1.98f, -0.06f}}; // height, z
        constexpr float kBack = -0.72f;
        for (const float s : {-1.0f, 1.0f}) {
            for (std::size_t i = 0; i + 1 < front.size(); i++) {
                const P2 p = front[i], q = front[i + 1];
                const auto side = [&](float a, float v) -> V3 {
                    const float y = p[0] + (q[0] - p[0]) * v, z = p[1] + (q[1] - p[1]) * v;
                    return {s * (kW + 0.02f), y, kBack + (z + 0.03f - kBack) * a};
                };
                const float v0 = 1.0f - p[0] / 2.0f, v1 = 1.0f - q[0] / 2.0f, u = art ? 0.5f : 0.0f;
                m.Surface([&](float a, float v) { return side(s > 0 ? 1.0f - a : a, v); }, 2, 1, kSideArt, {s > 0 ? u + 0.49f : u + 0.01f, v1}, {s > 0 ? u + 0.01f : u + 0.49f, v0});
                // its edge
                m.Flat({s > 0 ? kW : -kW - 0.02f, p[0], p[1] + 0.03f}, {0.02f, 0, 0}, {0, q[0] - p[0], q[1] - p[1]}, art ? 'k' : 'P', art ? 0.0f : 0.5f);
            }
        }
        const auto slab = [&](std::size_t i, char ink, float glow = 0.0f) {
            const P2 p = front[i], q = front[i + 1];
            m.Flat({-kW, p[0], p[1]}, {2 * kW, 0, 0}, {0, q[0] - p[0], q[1] - p[1]}, ink, glow);
        };
        slab(0, 'k');
        slab(1, 'n');
        slab(2, 's');
        slab(3, 'n');
        slab(4, 'k');
        slab(5, 'k');
        slab(7, 'k');
        m.Flat({-kW - 0.02f, 1.98f, -0.06f}, {2 * kW + 0.04f, 0, 0}, {0, 0, kBack + 0.06f}, 'k');
        m.Shade({-kW, 0, kBack}, {kW, 1.95f, -0.1f});
        // its name, lit; the screen a little before its frame
        const float v = static_cast<float>(game) * 51.0f / 256.0f;
        m.Flat({-kW, 1.7f, -0.018f}, {2 * kW, 0, 0}, {0, 0.24f, 0.02f}, kGames, 0, v + 0.004f, 1, v + 0.195f, 1.5f);
        const float g = 4.0f + static_cast<float>(game);
        m.Flat({-0.27f, 1.175f, -0.122f}, {0.54f, 0, 0}, {0, 0.45f, -0.156f}, kGames, g + 0.002f, 0.002f, g + 0.998f, 0.998f, 1.0f);
        // a stick and its buttons on the slope
        const auto on = [](float x, float t, float up) -> V3 { return {x, 1.06f + 0.08f * t + up, 0.16f - 0.28f * t + up * 0.28f}; };
        m.Bar(on(-0.17f, 0.45f, 0), on(-0.17f, 0.45f, 0.08f), 0.009f, 's');
        m.Ball(on(-0.17f, 0.45f, 0.1f), 0.026f, 'r', 0, 8);
        for (int i = 0; i < 6; i++) {
            const V3 at = on(0.02f + 0.085f * static_cast<float>(i % 3), 0.3f + 0.33f * static_cast<float>(i / 3), 0.0f);
            m.Lathe(at - V3{0, 0.01f, 0}, {{0.026f, 0}, {0.026f, 0.022f}, {0.018f, 0.028f}, {0, 0.028f}}, 8, "RYBGPC"[i], 0.9f);
        }
        // where the coins go
        m.Box({-0.13f, 0.36f, 0.0f}, {0.13f, 0.74f, 0.015f}, 'd', 0, false);
        for (const float x : {-0.07f, 0.03f}) {
            m.Box({x, 0.6f, 0.015f}, {x + 0.045f, 0.67f, 0.025f}, 'R', 1.5f, false);
        }
    }
    void Claw(float x, float z) {
        m.place = {{x, 0, z}, 3};
        b.cell = 0.5f;
        m.Box({-0.6f, 0, -1.0f}, {0.6f, 0.8f, 0.1f}, 'P');
        m.Box({-0.62f, 0.8f, -1.02f}, {0.62f, 0.86f, 0.12f}, 's');
        m.Box({-0.62f, 1.95f, -1.02f}, {0.62f, 2.3f, 0.12f}, 'P');
        m.Box({-0.53f, 2.0f, 0.12f}, {0.53f, 2.25f, 0.13f}, 'n', 0, false);
        m.Tubes("PRIZES", 0, 2.05f, 0.145f, 0.15f, 0.011f, 'Y', 1.9f);
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sz : {-0.98f, 0.08f}) {
                m.Bar({sx * 0.59f, 0.86f, sz}, {sx * 0.59f, 1.95f, sz}, 0.025f, 's');
            }
        }
        m.Flat({-0.58f, 0.86f, -0.98f}, {1.16f, 0, 0}, {0, 1.09f, 0}, 'v', 0.7f);
        m.Flat({-0.58f, 1.945f, -0.98f}, {1.16f, 0, 0}, {0, 0, 1.06f}, 'l', 1.3f);
        for (int i = 0; i < 38; i++) { // soft prizes: a head, ears, eyes
            const float r = 0.075f + 0.035f * Chance(i, 111);
            const V3 at{(Chance(i, 112) - 0.5f) * 0.96f, 0.9f + r * 0.6f + 0.16f * Chance(i, 113), -0.9f + 0.84f * Chance(i, 114)};
            const char ink = "rybGovC"[i % 7];
            m.Ball(at, r, ink, 0, 8);
            for (const float s : {-1.0f, 1.0f}) {
                m.Ball(at + V3{s * r * 0.7f, r * 0.8f, 0}, r * 0.38f, ink, 0, 6);
                m.Ball(at + V3{s * r * 0.36f, r * 0.22f, r * 0.88f}, r * 0.15f, 'k', 0.02f, 4);
            }
        }
        b.kind = 6;
        m.Bar({0, 1.5f, -0.45f}, {0, 1.93f, -0.45f}, 0.012f, 's');
        m.Ball({0, 1.5f, -0.45f}, 0.05f, 's', 0, 8);
        for (int i = 0; i < 3; i++) {
            const float a = static_cast<float>(i) * 2.094f + 0.5f, dx = std::sin(a), dz = std::cos(a);
            m.Bar({dx * 0.03f, 1.48f, -0.45f + dz * 0.03f}, {dx * 0.13f, 1.4f, -0.45f + dz * 0.13f}, 0.01f, 's');
            m.Bar({dx * 0.13f, 1.4f, -0.45f + dz * 0.13f}, {dx * 0.05f, 1.29f, -0.45f + dz * 0.05f}, 0.01f, 's');
        }
        b.kind = 0;
        b.Light(m.place.To({0, 1.75f, -0.45f}), {0.9f, 0.6f, 0.8f}, 0.7f);
        BulbFrame(-0.58f, 1.99f, 0.58f, 2.26f, 0.14f, 0.14f);
        m.place = {};
    }
    void Gum(float x, float z, char ink) {
        m.Lathe({x, 0, z}, {{0.15f, 0}, {0.15f, 0.03f}, {0.03f, 0.06f}, {0.03f, 0.6f}, {0.13f, 0.62f}, {0.15f, 0.9f}, {0.1f, 0.92f}}, 12, ink);
        for (int i = 0; i < 46; i++) { // the glass is in the mind
            const float a = static_cast<float>(i) * 2.4f, h = static_cast<float>(i) / 45.0f, r = 0.145f * std::sqrt(std::max(0.05f, 1.0f - (h * 1.5f - 0.75f) * (h * 1.5f - 0.75f)));
            m.Ball({x + std::sin(a) * r, 0.95f + h * 0.22f, z + std::cos(a) * r}, 0.03f, "rybGowP"[i % 7], 0, 5);
        }
        m.Lathe({x, 1.18f, z}, {{0.13f, 0}, {0.12f, 0.04f}, {0.03f, 0.07f}, {0.03f, 0.1f}, {0, 0.1f}}, 12, ink);
        m.Shade({x - 0.12f, 0, z - 0.12f}, {x + 0.12f, 1.2f, z + 0.12f});
    }

    /// Behind the player: the doors to the street, the ticket window, a big cardboard crab.
    void Entrance() {
        m.place = {{0, 0, kNear}, 2};
        b.cell = 1.0f;
        // the street beyond
        m.Picture(-13.0f, -1.2f, -7.0f, 26.0f, 8.2f, kStreet, 0, 0, 2, 1, 0.95f);
        m.Flat({-4.2f, 0.0f, 0.0f}, {8.4f, 0, 0}, {0, 0, -7.0f}, kMarble, 0, 0, 3.5f, 2.9f);
        for (int i = 0; i < 5; i++) {
            const float x = -4.2f + 2.1f * static_cast<float>(i);
            m.Box({x - 0.07f, 0, -0.1f}, {x + 0.07f, 3.395f, 0.05f}, 'g');
            if (i < 4) {
                m.Box({x + 0.07f, 2.4f, -0.08f}, {x + 2.03f, 2.52f, 0.03f}, 'g');
                m.Box({x + 0.07f, 0.0f, -0.08f}, {x + 2.03f, 0.18f, 0.03f}, 'g');
                m.Box({x + 1.0f, 0.18f, -0.06f}, {x + 1.1f, 2.4f, 0.01f}, 'g');
                for (const float a : {0.88f, 1.22f}) {
                    m.Bar({x + a, 0.85f, 0.09f}, {x + a, 1.5f, 0.09f}, 0.02f, 's');
                }
            }
        }
        m.Box({-4.3f, 3.4f, -0.1f}, {4.3f, kLow, 0.12f}, 'm', 0, false);
        m.Picture(-0.5f, 3.62f, 0.13f, 1.0f, 0.62f, kSigns, 196.0f / 256.0f, 206.0f / 256.0f, 252.0f / 256.0f, 242.0f / 256.0f, 1.5f);
        Bulbs({-4.0f, 3.5f, 0.14f}, {4.0f, 3.5f, 0.14f}, 0.25f);
        b.Light({0, 2.2f, kNear - 1.2f}, {0.35f, 0.40f, 0.75f}, 2.2f);
        // tickets
        m.place = {{kHalf, 0, 5.4f}, 3};
        m.Box({-1.5f, 0, 0}, {1.5f, 1.05f, 1.1f}, 'N');
        m.Box({-1.6f, 1.05f, 0}, {1.6f, 1.12f, 1.25f}, 'g');
        m.Box({-1.5f, 2.6f, 0}, {1.5f, 3.6f, 1.1f}, 'm');
        m.Picture(-1.4f, 1.12f, 0.75f, 1.4f, 1.48f, kDoors, 0.505f, 0.0f, 0.995f, 0.78f, 1.1f);
        m.Picture(0.0f, 1.12f, 0.75f, 1.4f, 1.48f, kDrape, 0.0f, 0.0f, 0.8f, 1.0f); // closed
        for (const float x : {-1.45f, 0.0f, 1.45f}) {
            m.Box({x - 0.05f, 1.12f, 0.95f}, {x + 0.05f, 2.6f, 1.08f}, 'g');
        }
        m.Picture(-1.4f, 2.72f, 1.11f, 2.8f, 0.72f, kSigns, 0, 0.5f, 1, 0.75f, 0.9f);
        m.Tubes("TICKETS", 0, 2.92f, 1.17f, 0.34f, 0.018f, 'Y', 1.95f);
        BulbFrame(-1.46f, 2.66f, 1.46f, 3.54f, 1.13f, 0.2f);
        b.Light({kHalf - 2.2f, 2.3f, 5.4f}, {1.1f, 0.8f, 0.45f}, 1.6f);
        Crab();
        // films to come along the near walls, lamps between them
        for (const float s : {-1.0f, 1.0f}) {
            m.place = {{s * kHalf, 0, 0}, s < 0 ? 1 : 3};
            for (int i = 0; i < 2; i++) {
                const float z = (s < 0 ? 0.6f : 3.0f) - 1.9f * static_cast<float>(i), x = s < 0 ? -z : z;
                Poster(x, 0.95f, 0.03f, i ? kFilmsB : kFilmsA, i);
                b.Light(m.place.To({x, 2.7f, 0.9f}), {0.75f, 0.55f, 0.35f}, 1.2f);
            }
        }
        for (const auto& [x, z, turn] : {std::tuple{-kHalf, 1.6f, 1}, std::tuple{-kHalf, 6.6f, 1}, std::tuple{kHalf, 0.0f, 3}, std::tuple{kHalf, 7.6f, 3},
                                         std::tuple{-6.6f, kNear, 2}, std::tuple{6.6f, kNear, 2}}) {
            m.place = {{x, 0, z}, turn};
            m.Lathe({0, 2.05f, 0.13f}, {{0.0f, 0}, {0.05f, 0.02f}, {0.13f, 0.34f}, {0.12f, 0.34f}, {0, 0.25f}}, 12, 'l', 1.5f);
            m.Box({-0.04f, 1.95f, 0.0f}, {0.04f, 2.1f, 0.13f}, 'g');
            b.Light(m.place.To({0, 2.55f, 0.35f}), {0.95f, 0.65f, 0.35f}, 1.1f);
        }
        // someone dropped their corn
        m.place = {};
        for (int i = 0; i < 16; i++) {
            m.Ball({-2.9f + 0.7f * Chance(i, 121), 0.02f, 3.0f + 0.7f * Chance(i, 122)}, 0.022f, i % 3 ? 'w' : 'y', 0, 5);
        }
    }
    /// The film's crab, taller than a player, for photographs.
    void Crab() {
        m.place = {{-6.6f, 0, 4.0f}, 1};
        m.Ball({0, 0.12f, 0}, 0.9f, 'V', 0, 16, {1.2f, 0.14f, 0.7f});
        m.Ball({0, 1.25f, 0}, 0.8f, 'x', 0, 20, {1.1f, 0.66f, 0.62f});
        m.Shade({-0.7f, 0.8f, -0.35f}, {0.7f, 1.6f, 0.35f});
        for (const float s : {-1.0f, 1.0f}) {
            for (int k = 0; k < 3; k++) {
                const float kk = static_cast<float>(k);
                m.Bar({s * 0.55f, 1.1f, 0.15f - kk * 0.18f}, {s * (1.15f + 0.08f * kk), 1.25f - kk * 0.14f, 0.2f - kk * 0.25f}, 0.065f, 'x', 0, 8);
                m.Bar({s * (1.15f + 0.08f * kk), 1.25f - kk * 0.14f, 0.2f - kk * 0.25f}, {s * (1.2f + 0.06f * kk), 0.2f, 0.28f - kk * 0.3f}, 0.05f, 'x', 0, 8);
            }
            m.Bar({s * 0.7f, 1.45f, 0.15f}, {s * 1.2f, 1.75f, 0.35f}, 0.1f, 'x', 0, 10);
            m.Bar({s * 1.2f, 1.75f, 0.35f}, {s * 1.1f, 2.2f, 0.4f}, 0.09f, 'x', 0, 10);
            m.Ball({s * 1.1f, 2.45f, 0.42f}, 0.3f, 'x', 0, 14, {0.85f, 1.0f, 0.55f});
            for (const float t : {-1.0f, 1.0f}) { // the claw's two fingers
                m.Lathe({s * 1.1f + t * 0.15f, 2.6f, 0.42f}, {{0.12f, 0}, {0.09f, 0.25f}, {0.0f, 0.5f}}, 10, 'x');
            }
            m.Bar({s * 0.2f, 1.7f, 0.25f}, {s * 0.26f, 2.05f, 0.32f}, 0.045f, 'x', 0, 8);
            m.Ball({s * 0.26f, 2.12f, 0.33f}, 0.15f, 'w', 0, 14);
            m.Ball({s * 0.25f, 2.12f, 0.44f}, 0.07f, 'k', 0, 10);
        }
        m.Rope({-0.3f, 1.22f, 0.5f}, {0.3f, 1.22f, 0.5f}, 0.025f, 0.12f, 'k', 0, 8); // it smiles
        b.Light(m.place.To({0, 2.6f, 1.9f}), {1.0f, 0.75f, 0.7f}, 1.4f);
        m.place = {};
    }
};

} // namespace

Scene3d MakeLobby() {
    SceneLook look;
    look.sun = {0.0f, 1.0f, 0.0f};
    look.sunlight = {0, 0, 0};
    look.from_sky = {0.15f, 0.10f, 0.19f};
    look.from_ground = {0.17f, 0.09f, 0.13f};
    look.sky = {{{0.03f, 0.02f, 0.05f}, {0.02f, 0.015f, 0.05f}, {0.01f, 0.01f, 0.04f}, {0.01f, 0.01f, 0.03f}}};
    look.sun_glow = look.sun_disc = {0, 0, 0};
    look.fog_thick = 0.0f;
    look.haze = {0.10f, 0.045f, 0.09f};
    look.haze_rate = 0.004f;
    look.move = kMove;
    look.change = kChange;
    look.gloss = kGloss;
    look.smooth = true;
    Builder b{look};
    for (const auto& [name, colour] : {std::pair{'k', Rgb{26, 24, 32}}, std::pair{'d', Rgb{44, 32, 54}}, std::pair{'n', Rgb{30, 26, 66}},
                                       std::pair{'m', Rgb{112, 24, 52}}, std::pair{'N', Rgb{104, 58, 40}}, std::pair{'g', Rgb{222, 164, 76}},
                                       std::pair{'s', Rgb{188, 192, 204}}, std::pair{'w', Rgb{255, 250, 238}}, std::pair{'c', Rgb{255, 224, 144}},
                                       std::pair{'y', Rgb{255, 204, 72}}, std::pair{'r', Rgb{214, 30, 44}}, std::pair{'x', Rgb{232, 60, 52}},
                                       std::pair{'b', Rgb{52, 112, 224}}, std::pair{'o', Rgb{226, 104, 44}}, std::pair{'v', Rgb{168, 120, 232}},
                                       std::pair{'e', Rgb{60, 148, 76}}, std::pair{'E', Rgb{40, 112, 64}}, std::pair{'l', Rgb{255, 226, 168}},
                                       std::pair{'P', Rgb{255, 88, 180}}, std::pair{'C', Rgb{88, 226, 255}}, std::pair{'V', Rgb{150, 92, 255}},
                                       std::pair{'B', Rgb{72, 132, 255}}, std::pair{'Y', Rgb{255, 214, 84}}, std::pair{'G', Rgb{104, 240, 128}},
                                       std::pair{'R', Rgb{255, 76, 76}}}) {
        b.Ink(name, colour);
    }
    Lobby lobby{b, Maker{b}, };
    lobby.Room();
    lobby.Halls();
    lobby.Snacks();
    lobby.Arcade();
    lobby.Entrance();
    std::vector<uint8_t> pages = FinePages(b.colours);
    PaintCarpet({pages, kCarpet});
    PaintMarble({pages, kMarble});
    PaintWall({pages, kWall});
    PaintDrape({pages, kDrape});
    PaintFilmsA({pages, kFilmsA});
    PaintFilmsB({pages, kFilmsB});
    PaintSigns({pages, kSigns});
    PaintMenu({pages, kMenu});
    PaintCandy({pages, kCandy});
    PaintGames({pages, kGames});
    PaintSideArt({pages, kSideArt});
    PaintStreet({pages, kStreet});
    PaintDoors({pages, kDoors});
    TownMesh mesh = Finish(b, look);
    lobby.m.Add(mesh);
    return {std::move(mesh), std::move(pages), look, Canvas::kSide};
}

} // namespace FrameXr::Vis
