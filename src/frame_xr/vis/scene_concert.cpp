// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The concert (scene_3d.h): the end of a stage's runway in a full arena, the band's things on the
// stage and the band not there. Who took it has put up notices and sent a helicopter. Band, songs
// and pictures are made up for this scene.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

#include "frame_xr/vis/scene_paint.h"

namespace FrameXr::Vis {

using namespace Kit;

namespace {

constexpr TownTile Tile(int n) {
    return static_cast<TownTile>(n);
}
constexpr TownTile kDeck = Tile(0), kNotice = Tile(1), kGrill = Tile(2), kAmp = Tile(3), kCrowd = Tile(4), kLogo = Tile(5), kBanner = Tile(6),
                   kCase = Tile(7), kSide = Tile(8), kTicker = Tile(9), kDisc = Tile(10), kDesk = Tile(11), kDrum = Tile(12);

// The stage is y = 0, metres: the runway the player stands on, the stage it comes from, and the
// floor the crowd stands on.
constexpr float kRun = 2.9f, kRunEnd = 3.6f, kStage = -7.0f, kBack = -29.0f, kWide = 13.0f, kLowest = -1.7f;

// How a part moves: 10 to 15 who jumps, 20 to 25 their arms, 30 what the bass pushes, 40 to 43
// flames, 50 paper that falls, 60 the two discs, 70 to 72 the helicopter
// and its rotors. 1 to 3 are lamps that chase, 5 beats.
constexpr const char* kMove = R"(
float beat = 1.0 - fract(t * 2.0);
if (kind >= 10 && kind < 26) {
    int who = kind % 10;
    float jump = abs(sin(3.1415927 * (t * 2.0 + float(who) * 0.13)));
    p.y += (who < 4 ? 0.16 : 0.05) * jump;
    if (kind >= 20) p.x += (p.y + 0.4) * 0.16 * sin(3.1415927 * t + float(who) * 0.35 + p.z * 0.2);
}
if (kind == 30) p.z += 0.035 * beat * beat;
if (kind >= 40 && kind < 44) { // a jet: its foot stays
    float s = fract(t * 0.125 + float(kind - 40) * 0.25) * 8.0, on = smoothstep(0.0, 0.12, s) * (1.0 - smoothstep(0.7, 1.3, s));
    float h = p.y - 0.12;
    p.x += h * 0.05 * sin(t * 25.132741 + h * 4.0) * on;
    p.y = 0.12 + h * on * (0.9 + 0.1 * sin(t * 37.699112));
    if (on <= 0.0) p.y = -3.0;
}
if (kind == 50) {
    p.xz += 0.35 * vec2(sin(t * 1.2566371 + p.y * 3.0), cos(t * 0.6283185 + p.y * 5.0));
    p.y = mod(p.y - t * 0.9, 9.0) - 1.0;
}
if (kind == 60) {
    float a = t * 0.6283185;
    vec2 c = vec2(sign(p.x) * 9.6, -11.0), q = p.xz - c;
    p.xz = c + vec2(q.x * cos(a) + q.y * sin(a), q.y * cos(a) - q.x * sin(a));
}
if (kind >= 70 && kind < 73) { // around over the crowd in 20 s
    if (kind == 71) {
        float s = t * 18.849556;
        vec2 q = p.xz - vec2(14.0, 2.0);
        p.xz = vec2(14.0, 2.0) + vec2(q.x * cos(s) + q.y * sin(s), q.y * cos(s) - q.x * sin(s));
    }
    if (kind == 72) {
        float s = t * 25.132741;
        vec2 q = p.yz - vec2(14.1, 6.7);
        p.yz = vec2(14.1, 6.7) + vec2(q.x * cos(s) + q.y * sin(s), q.y * cos(s) - q.x * sin(s));
    }
    p.y += (p.x - 14.0) * 0.22 + 0.25 * sin(t * 1.2566371); // it leans into the turn
    float a = t * 0.31415927;
    vec2 q = p.xz - vec2(0.0, 2.0);
    p.xz = vec2(0.0, 2.0) + vec2(q.x * cos(a) + q.y * sin(a), q.y * cos(a) - q.x * sin(a));
}
)";
constexpr const char* kChange = R"(
if (kind >= 1 && kind <= 3) light *= fract(t * 2.0 - float(kind) / 3.0) < 0.4 ? 1.0 : 0.2;
if (kind == 5) light *= 0.35 + 0.65 * (1.0 - fract(t * 2.0));
)";

// Eight lamps in the rig sweep, seen in the air and on what they reach; the wall of light behind
// the drums; the crowd's lighters and cameras; the discs' rainbow; a stage that shines.
constexpr const char* kGloss = R"(
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
vec3 hue(float h) { return clamp(abs(fract(h + vec3(0.0, 0.667, 0.333)) * 6.0 - 3.0) - 1.0, 0.0, 1.0); }
vec3 show(vec2 q, float t) { // what plays on the wall, a new one every ten seconds
    float beat = 1.0 - fract(t * 2.0);
    int part = int(mod(floor(t * 0.1), 4.0));
    vec2 p = (q - 0.5) * vec2(2.2, 1.0);
    float r = length(p), a = atan(p.y, p.x) / 6.2831853;
    if (part == 0) {
        float bar = floor(q.x * 28.0), h = 0.15 + 0.6 * abs(sin(bar * 1.7 + t * 5.0265482) * sin(bar * 0.6 - t * 3.1415927)) * (0.6 + 0.4 * beat);
        float on = step(1.0 - q.y, h) * step(0.18, fract(q.x * 28.0)) * step(0.25, fract(q.y * 26.0));
        return hue(0.55 + (1.0 - q.y) * 0.5) * on * 0.9;
    }
    if (part == 1) return hue(a + t * 0.1) * step(0.5, fract(a * 12.0 + t * 0.4)) * (0.2 + 0.5 * beat) * smoothstep(0.05, 0.3, r);
    if (part == 2) {
        float z = 0.3 / (r + 0.03);
        return hue(z * 0.12 - t * 0.1) * step(0.5, fract(z * 2.0 + t)) * smoothstep(0.02, 0.35, r) * 0.85;
    }
    float w = sin(p.x * 9.0 + t * 2.5132741) + sin(p.y * 11.0 - t * 1.8849556) + sin(r * 16.0 - t * 5.0265482);
    return hue(w * 0.14 + 0.8) * (0.35 + 0.3 * sin(w * 3.0)) * (0.6 + 0.5 * beat);
}
vec3 wall(vec3 at, vec3 r, float t) { // a mirror's look at it
    if (r.z > -0.02) return vec3(0.0);
    vec3 h = at + r * ((-28.0 - at.z) / r.z);
    vec2 q = vec2(h.x / 19.0 + 0.5, 1.0 - (h.y - 1.0) / 8.4);
    vec2 in_ = smoothstep(vec2(0.0), vec2(0.06), q) * smoothstep(vec2(0.0), vec2(0.06), 1.0 - q);
    return show(q, t) * in_.x * in_.y;
}
vec3 gloss(vec3 c, vec3 at, vec3 dir, vec3 n, int tile, vec2 uv, float t) {
    if (tile == 5 && uv.y < 8.0) { // the name over the show, or alone
        vec2 grid = fract(uv * vec2(150.0, 66.0));
        float name = max(c.r, max(c.g, c.b));
        vec3 back = show(uv, t) * (1.0 - smoothstep(0.02, 0.2, name));
        c = (c * 1.5 + back) * (0.75 + 0.25 * step(0.2, grid.x) * step(0.2, grid.y));
    }
    if (tile == 4) {
        vec2 g = vec2(uv.x * 64.0, uv.y * 32.0), cell = floor(g), f = fract(g) - 0.5;
        float who = hash(cell), d = length(f - 0.2 * vec2(sin(t * 1.2566371 + who * 40.0), 0.0));
        if (who > 0.95) c += vec3(1.0, 0.55, 0.15) * smoothstep(0.35, 0.05, d) * (0.7 + 0.3 * sin(t * 12.566371 + who * 99.0));
        if (hash(cell + floor(t * 9.0)) > 0.9985) c += vec3(1.6, 1.7, 2.0) * smoothstep(0.5, 0.0, length(f));
    }
    if (tile == 10) {
        vec2 p = uv - 0.5;
        float a = atan(p.y, p.x), s = pow(abs(cos(a + dir.x * 4.0 + t * 0.6283185)), 14.0);
        c += hue(length(p) * 3.0 + a * 0.3 + t * 0.1) * (0.18 + s) * step(0.1, length(p));
    }
    if (tile == 0) {
        float f = 1.0 - clamp(-dot(dir, n), 0.0, 1.0);
        c += wall(at, reflect(dir, n), t) * (0.06 + 0.8 * f * f * f);
    }
    if (tile == 5 && uv.y < 8.0) n = vec3(0.0); // it makes its own light
    float far = length(at - pc.eye.xyz);
    for (uint left = near_lamps(dir); left != 0u; left &= left - 1u) {
        int i = findLSB(left) * 3; // a lamp: where it hangs, its way and its colour (Lamps below)
        vec3 way = lamps[i + 1].xyz, w = pc.eye.xyz - lamps[i].xyz;
        float b = dot(dir, way), d = dot(dir, w), e = dot(way, w), ww = dot(w, w), den = max(1.0 - b * b, 0.02);
        float along = clamp((b * e - d) / den, 0.0, far); // where the look comes nearest to the beam
        float u = e + along * b, r = 0.10 + 0.05 * u, off = ww + along * (2.0 * d + along) - u * u;
        if (u > 0.01 && off < 4.0 * r * r)
            c += lamps[i + 2].xyz * exp(-2.0 * max(off, 0.0) / (r * r)) * 0.30 / ((1.0 + 0.10 * u) * sqrt(den));
        u = e + far * b; // and where it falls
        r = 0.10 + 0.05 * u;
        off = ww + far * (2.0 * d + far) - u * u;
        if (u > 0.2 && off < 1.5625 * r * r)
            c += (c * 5.0 + 0.03) * lamps[i + 2].xyz * (1.0 - smoothstep(0.55, 1.25, sqrt(max(off, 0.0)) / r)) * max(-dot(n, way), 0.0);
    }
    for (int k = 27; k < 31; k++) { // the flames' light: where, and how much of it now
        if (lamps[k].w > 0.0) {
            vec3 d = lamps[k].xyz - at;
            float dd = dot(d, d);
            c += (c * 3.5 + 0.004) * vec3(1.0, 0.5, 0.15) * lamps[k].w * (0.3 + max(dot(n, d) * inversesqrt(dd), 0.0)) * 14.0 / (6.0 + dd);
        }
    }
    return c;
}
)";

/// A way one can look: a cell's middle, and the cosine and sine of what it takes in around that.
struct LookCell {
    V3 way;
    float cos_r, sin_r;
};
/// The cells as near_lamps() in the shader finds them (scene_draw.cpp).
std::vector<LookCell> MakeLookCells() {
    const auto way = [](float x, float y) { // back from the square
        float u = x / kLookCells * 2.0f - 1.0f, v = y / kLookCells * 2.0f - 1.0f;
        const float up = 1.0f - std::abs(u) - std::abs(v);
        if (up < 0.0f) {
            const float a = (1.0f - std::abs(v)) * (u < 0.0f ? -1.0f : 1.0f);
            v = (1.0f - std::abs(u)) * (v < 0.0f ? -1.0f : 1.0f);
            u = a;
        }
        const float l = std::sqrt(u * u + v * v + up * up);
        return V3{u / l, up / l, v / l};
    };
    std::vector<LookCell> cells;
    for (int y = 0; y < kLookCells; y++) {
        for (int x = 0; x < kLookCells; x++) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            const V3 mid = way(fx + 0.5f, fy + 0.5f);
            float least = 1.0f;
            for (const V3& c : {way(fx, fy), way(fx + 1, fy), way(fx, fy + 1), way(fx + 1, fy + 1)}) {
                least = std::min(least, mid[0] * c[0] + mid[1] * c[1] + mid[2] * c[2]);
            }
            least -= 0.001f;
            cells.push_back({mid, least, std::sqrt(1.0f - least * least)});
        }
    }
    return cells;
}

/// Marks where the beam of lamp `i` may be seen from around `eye`: never too few cells.
void MarkBeam(int i, const V3& from, const V3& way, const V3& eye, SceneLamps& to) {
    static const std::vector<LookCell> cells = MakeLookCells();
    constexpr float kEyes = 0.06f; // an eye from the place between them
    for (float u = 0.0f, step = 0.0f; u < 60.0f; u += step) {
        step = 0.25f + 0.10f * u;
        // A ball around this piece of the beam, as wide as the gloss draws it (twice its radius).
        const float wide = 2.0f * (0.10f + 0.05f * (u + step)), r = std::hypot(wide, step * 0.5f) + kEyes;
        const float mid = u + step * 0.5f;
        const V3 at{from[0] + way[0] * mid - eye[0], from[1] + way[1] * mid - eye[1], from[2] + way[2] * mid - eye[2]};
        if (at[1] + eye[1] + r < kLowest - 0.1f) {
            break; // under the floor
        }
        const float far = std::sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
        if (far <= r) { // around the player
            for (uint32_t& cell : to.near_lamps) {
                cell |= 1u << i;
            }
            return;
        }
        const float s = r / far, c = std::sqrt(1.0f - s * s);
        for (std::size_t k = 0; k < cells.size(); k++) {
            const LookCell& cell = cells[k];
            const float look = (cell.way[0] * at[0] + cell.way[1] * at[1] + cell.way[2] * at[2]) / far;
            if (look >= c * cell.cos_r - s * cell.sin_r) { // nearer than both radii
                to.near_lamps[k] |= 1u << i;
            }
        }
    }
}

/// The gloss's `lamps`: eight in the rig and the helicopter's, three rows each, and four flames.
void Lamps(float t, const V3& eye, SceneLamps& to) {
    const auto put = [&](int row, const V3& v, float w = 0.0f) { to.rows[static_cast<std::size_t>(row)] = {v[0], v[1], v[2], w}; };
    const auto unit = [](const V3& v) { return v * (1.0f / std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])); };
    const auto hue = [](float h) {
        const auto part = [h](float more) {
            const float f = h + more;
            return std::clamp(std::abs((f - std::floor(f)) * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f) * 0.85f + 0.15f;
        };
        return V3{part(0.0f), part(0.667f), part(0.333f)};
    };
    const float bar = std::floor(t * 0.5f);
    for (int i = 0; i < 8; i++) {
        const float k = static_cast<float>(i), x = static_cast<float>(i % 4) - 1.5f, s = t * 0.6283185f * (1.0f + static_cast<float>(i % 2)) + k * 1.7f;
        put(i * 3, {x * 5.2f, 8.3f, i < 4 ? -8.6f : -19.6f});
        put(i * 3 + 1, unit({0.55f * std::sin(s) - x * 0.16f, -1.0f, 0.55f + 0.5f * std::cos(s * 0.5f + k) + (i < 4 ? 0.25f : 0.1f)}));
        put(i * 3 + 2, hue(0.83f + 0.13f * std::fmod(bar + k * 2.0f, 5.0f)));
    }
    const float a = t * 0.31415927f;
    put(24, {14.0f * std::cos(a), 12.6f + 0.25f * std::sin(t * 1.2566371f), 2.0f - 14.0f * std::sin(a)});
    put(25, unit({-0.35f * std::cos(a) + 0.3f * std::sin(t * 0.6283185f), -1.0f, 0.35f * std::sin(a) + 0.3f * std::cos(t * 0.6283185f)}));
    put(26, {0.95f, 1.0f, 1.1f});
    const auto step = [](float from, float into, float v) {
        const float q = std::clamp((v - from) / (into - from), 0.0f, 1.0f);
        return q * q * (3.0f - 2.0f * q);
    };
    for (int k = 0; k < 4; k++) {
        const float turn = t * 0.125f + static_cast<float>(k) * 0.25f, s = (turn - std::floor(turn)) * 8.0f;
        put(27 + k, {k == 0 ? -10.6f : k == 1 ? 10.6f : k == 2 ? -4.6f : 4.6f, 2.0f, k < 2 ? -8.4f : -25.6f}, step(0.0f, 0.12f, s) * (1.0f - step(0.7f, 1.3f, s)));
    }
    for (int i = 0; i < 9; i++) {
        const auto &from = to.rows[static_cast<std::size_t>(i * 3)], &way = to.rows[static_cast<std::size_t>(i * 3 + 1)];
        MarkBeam(i, {from[0], from[1], from[2]}, {way[0], way[1], way[2]}, eye, to);
    }
}

// ---- Its pictures ----

constexpr Rgb kInk{14, 12, 20}, kBone{240, 234, 220}, kPink{255, 64, 160}, kCyan{64, 224, 255}, kGold{255, 196, 56}, kWhite{255, 255, 255}, kPurple{120, 56, 200};

void PaintDeck(Canvas c) { // 4 m of black boards
    for (int i = 0; i < 8; i++) {
        const int d = static_cast<int>(Chance(i, 401) * 10);
        c.Box(static_cast<float>(i) * 32, 0, 32, 256, {52 + d, 48 + d, 58 + d});
        c.Box(static_cast<float>(i) * 32, 0, 1.6f, 256, {20, 18, 24});
        c.Box(static_cast<float>(i) * 32, 20 + Chance(i, 402) * 216, 32, 1.6f, {20, 18, 24});
    }
    for (int i = 0; i < 26; i++) { // scuffs
        const float x = Chance(i, 403) * 256, y = Chance(i, 404) * 256, a = Chance(i, 405) * 6.28f, l = 4 + Chance(i, 406) * 16;
        c.Line({x, y}, {x + std::cos(a) * l, y + std::sin(a) * l}, 1.2f, {112, 106, 118}, 0.4f);
    }
    for (int i = 0; i < 3; i++) { // tape that says where to stand
        const float x = 40 + Chance(i, 407) * 170, y = 40 + Chance(i, 408) * 170;
        const Rgb tape = i == 0 ? kPink : i == 1 ? kCyan : kGold;
        c.Line({x - 7, y - 7}, {x + 7, y + 7}, 3, tape, 0.8f);
        c.Line({x + 7, y - 7}, {x - 7, y + 7}, 3, tape, 0.8f);
    }
    c.Grain(6, 11);
}
constexpr Rgb kWarn{250, 200, 40};
void PaintNotice(Canvas c) { // four that nobody asked for
    const auto paper = [&](float x, float y, Rgb ink) {
        c.Clip(x, y, 128, 128);
        c.Box(x, y, 128, 128, ink);
    };
    paper(0, 0, kWarn);
    c.Box(6, 6, 116, 34, kInk);
    c.Text("NOTICE", 64, 13, 20, 3.6f, kWarn);
    c.Text("NO", 64, 52, 24, 5.4f, kInk);
    c.Text("MUSIC", 64, 88, 24, 5.4f, kInk);
    paper(128, 0, kBone); // a note, struck out
    c.Oval(176, 88, 14, 11, kInk);
    c.Oval(212, 80, 14, 11, kInk);
    c.Line({187, 86}, {187, 34}, 6, kInk);
    c.Line({223, 78}, {223, 26}, 6, kInk);
    c.Line({187, 36}, {223, 28}, 13, kInk);
    c.Ring(192, 64, 50, 11, {214, 32, 40});
    c.Line({157, 29}, {227, 99}, 11, {214, 32, 40});
    paper(0, 128, kInk); // who they are
    for (int i = -1; i < 8; i++) {
        const float x = static_cast<float>(i) * 20;
        for (const float y : {128.0f, 238.0f}) {
            c.Poly({{x, y + 18}, {x + 10, y + 18}, {x + 24, y}, {x + 14, y}}, kWarn);
        }
    }
    c.Text("HUSH", 64, 175, 33, 8, kWarn);
    paper(128, 128, kWarn);
    c.Text("QUIET", 192, 142, 24, 5.4f, kInk);
    c.Text("NO FUN", 192, 182, 20, 4.6f, {190, 30, 30});
    c.Text("NO ENCORES", 192, 220, 12.5f, 2.6f, kInk);
    c.All();
    c.Grain(8, 12);
}
void PaintGrill(Canvas c) { // a speaker's front
    c.Box(0, 0, 256, 256, {30, 30, 36});
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            c.Oval(static_cast<float>(x) * 8 + (y % 2 ? 4.0f : 0.0f) + 2, static_cast<float>(y) * 8 + 4, 2.6f, 2.6f, {12, 12, 16});
        }
    }
    c.Box(0, 0, 256, 10, {64, 64, 74});
    c.Box(0, 246, 256, 10, {64, 64, 74});
    c.Box(0, 0, 10, 256, {64, 64, 74});
    c.Box(246, 0, 10, 256, {64, 64, 74});
    for (const auto& [x, y] : {std::array{5.0f, 5.0f}, std::array{251.0f, 5.0f}, std::array{5.0f, 251.0f}, std::array{251.0f, 251.0f}}) {
        c.Oval(x, y, 3, 3, {160, 160, 170});
    }
}
void PaintAmp(Canvas c) { // above the head with its knobs, below the box
    c.Box(0, 0, 256, 256, {34, 30, 36});
    c.Box(6, 6, 244, 58, {210, 164, 72});
    c.Box(9, 9, 238, 52, {40, 34, 38});
    c.Box(16, 34, 224, 22, {214, 178, 96});
    for (int i = 0; i < 9; i++) {
        const float x = 30 + static_cast<float>(i) * 22, a = Chance(i, 421) * 4.4f - 2.2f;
        c.Oval(x, 45, 7, 7, kInk);
        c.Line({x, 45}, {x + std::sin(a) * 6, 45 - std::cos(a) * 6}, 1.8f, kWhite);
    }
    c.Oval(231, 45, 4, 4, {255, 60, 48});
    c.Text("LOUD", 128, 14, 14, 3, kBone);
    c.Box(6, 74, 244, 176, {210, 164, 72});
    c.Box(9, 77, 238, 170, {58, 52, 56});
    for (int i = 0; i < 60; i++) {
        c.Box(9, 77 + static_cast<float>(i) * 2.84f, 238, 1.2f, {36, 32, 38});
        c.Box(9 + static_cast<float>(i) * 4, 77, 1.2f, 170, {36, 32, 38}, 0.7f);
    }
    for (const auto& [x, y] : {std::array{74.0f, 120.0f}, std::array{182.0f, 120.0f}, std::array{74.0f, 204.0f}, std::array{182.0f, 204.0f}}) {
        c.Oval(x, y, 36, 36, {20, 18, 22}, 0.45f, 6);
        c.Oval(x, y, 13, 13, {76, 70, 76}, 0.5f, 5);
    }
}
void PaintCrowd(Canvas c) { // rows of them, far off
    c.Box(0, 0, 256, 256, {22, 18, 34});
    const std::array<Rgb, 6> shirts{{{104, 40, 84}, {44, 60, 120}, {120, 92, 44}, {46, 46, 60}, {110, 44, 44}, {52, 96, 96}}};
    const std::array<Rgb, 4> skins{{{176, 128, 104}, {128, 88, 68}, {204, 160, 132}, {92, 62, 50}}};
    for (int j = 0; j < 16; j++) {
        const float y = static_cast<float>(j) * 16 + 14;
        c.Box(0, y, 256, 2, {52, 46, 70});
        for (int i = 0; i < 26; i++) {
            const int n = i * 31 + j * 57;
            const float x = static_cast<float>(i) * 9.85f + (Chance(n, 431) - 0.5f) * 4 + (j % 2 ? 4.5f : 0.0f) + 3, up = Chance(n, 432) * 2.4f;
            c.Box(x - 3.4f, y - 7 - up, 6.8f, 9, shirts[static_cast<std::size_t>(Hash(n, 433) % 6)], 1, 2);
            c.Oval(x, y - 9 - up, 2.2f, 2.6f, skins[static_cast<std::size_t>(Hash(n, 434) % 4)]);
            if (Chance(n, 435) < 0.4f) {
                c.Line({x - 3, y - 6 - up}, {x - 4.4f, y - 13 - up}, 1.4f, skins[static_cast<std::size_t>(Hash(n, 434) % 4)]);
                c.Line({x + 3, y - 6 - up}, {x + 4.4f, y - 13 - up}, 1.4f, skins[static_cast<std::size_t>(Hash(n, 434) % 4)]);
            }
        }
    }
}
/// The band's beast, its middle at (x, y), `s` its size, in one ink with eyes that shine.
void Llama(Canvas& c, float x, float y, float s, Rgb ink, Rgb eyes) {
    const auto at = [&](float a, float b) -> P2 { return {x + a * s, y + b * s}; };
    c.Line(at(18, 50), at(10, 0), 26 * s, ink);
    c.Oval(x - 2 * s, y - 16 * s, 24 * s, 17 * s, ink);
    c.Oval(x - 21 * s, y - 10 * s, 14 * s, 10 * s, ink);
    c.Poly({at(2, -26), at(2, -54), at(12, -28)}, ink);
    c.Poly({at(12, -26), at(18, -52), at(21, -22)}, ink);
    for (int i = 0; i < 5; i++) { // wool
        c.Oval(x + (19 + static_cast<float>(i) * 2.4f) * s, y + (-12 + static_cast<float>(i) * 14) * s, 9 * s, 9 * s, ink);
    }
    c.Box(x - 30 * s, y - 25 * s, 38 * s, 10 * s, kInk, 1, 3 * s); // its dark glasses
    c.Line(at(-27, -20), at(-6, -20), 3.4f * s, eyes);
    c.Line(at(-28, -4), at(-14, -3), 2.4f * s, kInk);
}
void PaintLogo(Canvas c) {
    c.Box(0, 0, 256, 256, {0, 0, 0});
    // two rays from its eyes, and the name beside; the amps hide the lowest third
    for (const P2 to : {P2{2, 20}, P2{2, 98}}) {
        c.Line({38, 64}, to, 8, kPink, 0.35f, 7);
        c.Line({38, 64}, to, 3, kWhite);
    }
    Llama(c, 72, 82, 1.1f, {250, 240, 250}, kPink);
    c.Box(0, 148, 256, 108, {0, 0, 0});
    const auto word = [&](std::string_view text, float y, Rgb ink) {
        c.Text(text, 169, y, 26, 11, ink, 0.3f, 8);
        c.Text(text, 169, y, 26, 5.6f, kWhite);
    };
    word("LASER", 58, kPink);
    word("LLAMA", 98, kCyan);
}
void PaintBanner(Canvas c) { // left: the beast; right: the tour
    c.Clip(0, 0, 128, 256);
    c.Fade(0, 0, 128, 256, {240, 48, 96}, {96, 16, 88});
    for (int i = 0; i < 12; i++) {
        const float a = static_cast<float>(i) * 0.5236f;
        c.Poly({{64, 108}, {64 + std::sin(a) * 200, 108 - std::cos(a) * 200}, {64 + std::sin(a + 0.26f) * 200, 108 - std::cos(a + 0.26f) * 200}}, kGold, 0.35f);
    }
    Llama(c, 66, 112, 1.35f, kInk, kGold);
    c.Box(0, 190, 128, 66, kInk);
    c.Text("LASER", 64, 198, 20, 4.4f, kGold);
    c.Text("LLAMA", 64, 226, 20, 4.4f, kGold);
    c.Clip(128, 0, 128, 256);
    c.Fade(128, 0, 128, 256, {24, 20, 48}, {60, 24, 104});
    c.Poly({{204, 10}, {158, 112}, {188, 112}, {172, 196}, {232, 82}, {200, 82}, {224, 10}}, kGold);
    c.Poly({{202, 20}, {166, 106}, {195, 106}, {184, 160}, {224, 88}, {192, 88}, {214, 20}}, {255, 240, 160});
    c.Text("TURN", 192, 198, 20, 4.4f, kWhite);
    c.Text("IT UP", 192, 226, 20, 4.4f, kWhite);
    c.All();
}
void PaintCase(Canvas c) { // a flight case
    c.Box(0, 0, 256, 256, {38, 36, 46});
    c.Grain(7, 13);
    for (const float y : {0.0f, 120.0f, 242.0f}) {
        c.Box(0, y, 256, 14, {150, 154, 166});
        c.Box(0, y + 11, 256, 3, {84, 88, 100});
    }
    for (const float x : {0.0f, 242.0f}) {
        c.Box(x, 0, 14, 256, {150, 154, 166});
    }
    for (const float x : {62.0f, 170.0f}) {
        c.Box(x, 106, 24, 42, {190, 194, 204}, 1, 3);
        c.Box(x + 5, 118, 14, 16, {90, 94, 106}, 1, 2);
    }
    c.Box(80, 170, 96, 44, kBone);
    c.Text("FRAGILE", 128, 185, 13, 2.4f, {190, 40, 40});
    c.Oval(48, 60, 20, 20, kPink);
    c.Text("LL", 48, 53, 14, 3, kWhite);
}
void PaintSide(Canvas c) { // the screens at the sides: hands on a guitar's neck
    c.Fade(0, 0, 256, 256, {60, 16, 96}, {236, 72, 120});
    c.Oval(190, 80, 60, 60, kGold, 0.6f, 40);
    c.Line({-10, 210}, {266, 70}, 44, {60, 30, 26});
    c.Line({-10, 210}, {266, 70}, 36, {112, 62, 40});
    for (int i = 0; i < 8; i++) {
        const float x = 14 + static_cast<float>(i) * 34, y = 198 - static_cast<float>(i) * 17.3f;
        c.Line({x - 8, y - 17}, {x + 8, y + 17}, 2.4f, {220, 210, 190});
    }
    for (int i = -2; i <= 3; i++) {
        const float d = static_cast<float>(i) * 5.4f - 2.6f;
        c.Line({-10, 210 + d}, {266, 70 + d}, 1.2f, {236, 236, 240});
    }
    for (int i = 0; i < 4; i++) { // fingers
        const float x = 100 + static_cast<float>(i) * 17, y = 122 - static_cast<float>(i) * 9;
        c.Way({{x + 8, y + 72}, {x - 2, y + 40}, {x + 6, y + 12}, {x + 14, y + 24}}, 14, {150, 92, 72});
        c.Oval(x + 13, y + 25, 5, 6, {216, 170, 150});
    }
    for (int i = 0; i < 128; i++) {
        c.Box(0, static_cast<float>(i) * 2, 256, 0.8f, kInk, 0.25f);
    }
}
void PaintTicker(Canvas c) { // four lines of lamps
    const auto line = [&](float y, std::string_view text, Rgb ink) {
        c.Box(0, y, 256, 64, {16, 12, 24});
        c.Neon(text, 128, y + 18, 28, 5, ink);
    };
    line(0, "SOLD OUT", kGold);
    line(64, "WORLD TOUR", kCyan);
    line(128, "LOUDER", kPink);
    line(192, "ENCORE", kWhite);
}
void PaintDisc(Canvas c) {
    c.Box(0, 0, 256, 256, {140, 100, 40});
    for (int i = 0; i < 30; i++) {
        c.Ring(128, 128, 38 + static_cast<float>(i) * 3, 1.5f, i % 2 ? Rgb{226, 176, 80} : Rgb{188, 136, 56});
    }
    c.Oval(128, 128, 37, 37, {250, 214, 130});
    c.Oval(128, 128, 26, 26, {180, 124, 48});
    c.Oval(128, 128, 12, 12, kInk);
}
void PaintDesk(Canvas c) { // keys above, a mixing desk below
    c.Box(0, 0, 256, 128, {28, 26, 34});
    c.Box(0, 0, 256, 30, {52, 48, 62});
    for (int i = 0; i < 16; i++) {
        c.Oval(14 + static_cast<float>(i) * 15, 14, 4.4f, 4.4f, i % 5 == 0 ? kPink : Rgb{170, 170, 184});
    }
    for (int i = 0; i < 28; i++) {
        c.Box(static_cast<float>(i) * 9.14f + 0.6f, 34, 8, 92, kBone);
        if (const int k = i % 7; k != 2 && k != 6) {
            c.Box(static_cast<float>(i) * 9.14f + 6.4f, 34, 5.6f, 56, kInk);
        }
    }
    c.Box(0, 128, 256, 128, {44, 44, 56});
    for (int i = 0; i < 24; i++) {
        const float x = 4 + static_cast<float>(i) * 10.5f;
        c.Box(x + 3, 196, 2, 54, kInk);
        c.Box(x, 200 + Chance(i, 441) * 38, 8, 6, i % 6 == 0 ? kPink : kBone);
        for (int j = 0; j < 5; j++) {
            const Rgb lamp = j == 0 ? Rgb{255, 80, 60} : j < 3 ? kGold : Rgb{90, 255, 130};
            c.Oval(x + 4, 136 + static_cast<float>(j) * 11, 3, 3, Chance(i * 5 + j, 442) < 0.6f ? lamp : Rgb{80, 80, 96});
        }
    }
}
void PaintDrum(Canvas c) {
    c.Box(0, 0, 256, 256, {232, 224, 208});
    c.Oval(128, 128, 126, 126, {244, 238, 224});
    for (int i = 0; i < 16; i++) {
        const float a = static_cast<float>(i) * 0.3927f;
        c.Poly({{128, 128}, {128 + std::sin(a) * 180, 128 - std::cos(a) * 180}, {128 + std::sin(a + 0.196f) * 180, 128 - std::cos(a + 0.196f) * 180}}, {240, 72, 120}, 0.8f);
    }
    c.Oval(128, 128, 78, 78, {244, 238, 224});
    Llama(c, 130, 128, 1.15f, kInk, kPink);
    c.Ring(128, 128, 122, 9, kInk);
}

// ---- What stands in it ----

struct Concert {
    Builder& b;
    Maker m;

    void Floor(float x0, float z0, float x1, float z1, float y, TownTile tile, float repeat, float cell) {
        b.cell = cell;
        b.Picture({x0, y, z1}, {x1 - x0, 0, 0}, {0, 0, z0 - z1}, tile, x0 / repeat, z0 / repeat, x1 / repeat, z1 / repeat);
    }
    /// A round thing that looks at +Z from (x, y, z): radius and how far out, from outside in.
    void Round(const V3& at, const std::vector<P2>& line, int around, char ink, float glow = 0) {
        for (std::size_t k = 0; k + 1 < line.size(); k++) {
            const P2 p = line[k], q = line[k + 1];
            m.Surface([=](float u, float v) -> V3 {
                const float a = u * 6.2831853f, r = p[0] + (q[0] - p[0]) * v;
                return {at[0] - std::sin(a) * r, at[1] + std::cos(a) * r, at[2] + p[1] + (q[1] - p[1]) * v};
            }, around, 1, ink, glow);
        }
    }
    /// A picture in a circle that looks at +Z, or away from it.
    void Face(const V3& at, float r, TownTile tile, float glow = 0, bool away = false, int around = 24) {
        for (int i = 0; i < around; i++) {
            const float a0 = static_cast<float>(i) / static_cast<float>(around) * 6.2831853f, a1 = static_cast<float>(i + 1) / static_cast<float>(around) * 6.2831853f;
            // a slice is a narrow strip of the page, so its uv is made from a square of its own
            const auto on = [&](float a, float d) -> V3 { return {at[0] + std::sin(a) * d * (away ? -1.0f : 1.0f), at[1] + std::cos(a) * d, at[2]}; };
            m.Slice(on(0, 0), on(a1, r), on(a0, r), {0.5f, 0.5f}, {0.5f + std::sin(a1) * 0.49f, 0.5f - std::cos(a1) * 0.49f},
                    {0.5f + std::sin(a0) * 0.49f, 0.5f - std::cos(a0) * 0.49f}, tile, glow);
        }
    }

    void Stage() {
        Floor(-kRun, kStage, kRun, kRunEnd, 0, kDeck, 4, 0.55f);
        Floor(-kWide, kBack, kWide, kStage, 0, kDeck, 4, 0.8f);
        const auto [pit_u, pit_v] = b.InkAt('f');
        b.cell = 2.4f;
        b.Picture({-34, kLowest, 44}, {68, 0, 0}, {0, 0, -88}, kPalette, pit_u, pit_v, pit_u, pit_v);
        // its sides, with lamps along the edge
        const auto skirt = [&](const V3& from, const V3& to) {
            const V3 d = to - from;
            b.cell = 0.8f;
            const float len = std::sqrt(Dot(d, d));
            b.Picture({from[0], kLowest, from[2]}, d, {0, -kLowest - 0.12f, 0}, kGrill, 0, 0, len / 1.4f, 1);
            const auto [u, v] = b.InkAt('k');
            b.Picture({from[0], -0.12f, from[2]}, d, {0, 0.12f, 0}, kPalette, u, v, u, v);
            const int n = static_cast<int>(len / 0.28f);
            for (int i = 0; i < n; i++) {
                b.kind = static_cast<uint8_t>(1 + i % 3);
                const V3 at = from + d * ((static_cast<float>(i) + 0.5f) / static_cast<float>(n));
                const V3 out = Unit(Cross(d, {0, 1, 0}));
                m.Ball(at + out * 0.01f + V3{0, -0.06f, 0}, 0.045f, i % 2 ? 'C' : 'P', 1.8f, 5);
            }
            b.kind = 0;
        };
        skirt({-kRun, 0, kStage}, {-kRun, 0, kRunEnd});
        skirt({-kRun, 0, kRunEnd}, {kRun, 0, kRunEnd});
        skirt({kRun, 0, kRunEnd}, {kRun, 0, kStage});
        skirt({-kWide, 0, kStage}, {-kRun, 0, kStage});
        skirt({kRun, 0, kStage}, {kWide, 0, kStage});
        skirt({-kWide, 0, kBack}, {-kWide, 0, kStage});
        skirt({kWide, 0, kStage}, {kWide, 0, kBack});
        // what keeps the crowd off
        const auto fence = [&](V3 from, V3 to, bool ends = true) {
            const V3 d = to - from;
            const int n = std::max(1, static_cast<int>(std::sqrt(Dot(d, d)) / 1.0f));
            for (const float y : {-0.55f, -0.95f}) {
                m.Bar(from + V3{0, y, 0}, to + V3{0, y, 0}, 0.03f, 's', 0, 6);
            }
            for (int i = ends ? 0 : 1; i <= (ends ? n : n - 1); i++) {
                const V3 at = from + d * (static_cast<float>(i) / static_cast<float>(n));
                m.Bar(at + V3{0, kLowest, 0}, at + V3{0, -0.55f, 0}, 0.025f, 's', 0, 5);
            }
        };
        for (const float s : {-1.0f, 1.0f}) {
            fence({s * 4.0f, 0, kStage + 1.1f}, {s * 4.0f, 0, 4.7f});
            fence({s * 4.0f, 0, kStage + 1.1f}, {s * 14.0f, 0, kStage + 1.1f}, false);
        }
        fence({-4.0f, 0, 4.7f}, {4.0f, 0, 4.7f}, false);
    }

    void Rig() {
        // boxes of bars over the stage
        const auto truss = [&](const V3& from, const V3& to) {
            const V3 d = to - from, way = Unit(d), side = Unit(Cross(way, {0, 1, 0})) * 0.22f, up{0, 0.22f, 0};
            const int n = static_cast<int>(std::sqrt(Dot(d, d)) / 0.9f);
            const std::array<V3, 4> corner{side + up, side - up, side * -1.0f - up, side * -1.0f + up};
            for (const V3& c : corner) {
                m.Bar(from + c, to + c, 0.035f, 's', 0, 4);
            }
            for (int i = 0; i < n; i++) {
                const V3 p = from + d * (static_cast<float>(i) / static_cast<float>(n)), q = from + d * (static_cast<float>(i + 1) / static_cast<float>(n));
                for (std::size_t k = 0; k < 4; k++) {
                    m.Bar(p + corner[(k + static_cast<std::size_t>(i)) % 4], q + corner[(k + static_cast<std::size_t>(i) + 1) % 4], 0.018f, 's', 0, 3);
                }
            }
        };
        constexpr float kUp = 9.0f;
        truss({-12.5f, kUp, -8.6f}, {12.5f, kUp, -8.6f});
        truss({-12.5f, kUp, -19.6f}, {12.5f, kUp, -19.6f});
        for (const float s : {-1.0f, 1.0f}) {
            truss({s * 12.5f, kUp, -8.6f}, {s * 12.5f, kUp, -28.0f});
            for (const float z : {-8.6f, -28.0f}) { // its legs
                for (const float dx : {-0.22f, 0.22f}) {
                    for (const float dz : {-0.22f, 0.22f}) {
                        m.Bar({s * 12.5f + dx, 0, z + dz}, {s * 12.5f + dx, kUp + 0.3f, z + dz}, 0.035f, 's', 0, 4);
                    }
                }
                for (int i = 0; i < 9; i++) {
                    const float y = static_cast<float>(i), f = i % 2 ? 0.22f : -0.22f, e = i % 2 ? 0.006f : 0.0f;
                    m.Bar({s * 12.5f - f, y, z + 0.22f + e}, {s * 12.5f + f, y + 1, z + 0.22f + e}, 0.02f, 's', 0, 3);
                    m.Bar({s * (12.28f - e), y, z - f}, {s * (12.28f - e), y + 1, z + f}, 0.02f, 's', 0, 3);
                }
            }
        }
        // the lamps whose light the shader makes, and still ones between
        for (const float z : {-8.6f, -19.6f}) {
            for (int i = 0; i < 4; i++) {
                const float x = (static_cast<float>(i) - 1.5f) * 5.2f;
                m.Box({x - 0.2f, 8.5f, z - 0.2f}, {x + 0.2f, 8.75f, z + 0.2f}, 'k');
                m.Ball({x, 8.36f, z}, 0.24f, 'k', 0, 12);
                m.Ball({x, 8.24f, z + 0.1f}, 0.16f, 'w', 2.0f, 10);
            }
            for (int i = 0; i < 9; i++) {
                const float x = (static_cast<float>(i) - 4.0f) * 2.6f + 1.3f;
                if (i == 8) {
                    break;
                }
                const char ink = "PCYVPCYV"[i];
                m.Lathe({x, 8.35f, z}, {{0.16f, 0}, {0.13f, 0.3f}, {0.06f, 0.38f}}, 10, 'k');
                b.kind = 5;
                m.Ball({x, 8.36f, z}, 0.13f, ink, 1.8f, 8, {1, 0.4f, 1});
                b.kind = 0;
            }
        }
        // two golden discs that turn
        for (const float s : {-1.0f, 1.0f}) {
            m.Bar({s * 9.6f, 8.3f, -11.0f}, {s * 9.6f, 9.0f, -11.0f}, 0.02f, 's', 0, 4);
            b.kind = 60;
            Face({s * 9.6f, 6.9f, -10.99f}, 1.4f, kDisc, 0.75f);
            Face({s * 9.6f, 6.9f, -11.01f}, 1.4f, kDisc, 0.75f, true);
            b.kind = 0;
        }
    }

    void Wall() { // the wall of light, and the screens beside
        b.cell = 2.0f;
        m.Box({-9.8f, 0.7f, -28.6f}, {9.8f, 9.7f, -28.05f}, 'k');
        m.Picture(-9.5f, 1.0f, -28.0f, 19.0f, 8.4f, kLogo, 0, 0, 1, 1, 1.0f);
        for (const float s : {-1.0f, 1.0f}) {
            const float x = s * 17.2f;
            m.Box({x - 3.3f, 1.7f, -14.5f}, {x + 3.3f, 7.1f, -14.05f}, 'k');
            m.Picture(x - 3.1f, 1.9f, -14.0f, 6.2f, 5.0f, kSide, s < 0 ? 0.0f : 1.0f, 0, s < 0 ? 1.0f : 0.0f, 1, 0.85f);
            m.Box({x - 3.3f, 7.3f, -14.5f}, {x + 3.3f, 8.5f, -14.05f}, 'k');
            m.Picture(x - 3.1f, 7.35f, -14.0f, 6.2f, 1.1f, kTicker, 0, s < 0 ? 0.0f : 0.25f, 1, s < 0 ? 0.25f : 0.5f, 1.2f);
            for (const float dx : {-3.0f, 3.0f}) {
                m.Bar({x + dx, kLowest, -14.3f}, {x + dx, 1.8f, -14.3f}, 0.12f, 's', 0, 6);
            }
            // banners at the back
            m.Picture(s * 13.2f - 1.3f, 3.0f, -28.4f, 2.6f, 6.6f, kBanner, s < 0 ? 0.0f : 0.5f, 0, s < 0 ? 0.5f : 1.0f, 1, 0.45f);
            b.Light({x, 3.6f, -11.0f}, {0.7f, 0.25f, 0.45f}, 3.0f);
        }
        b.Light({0, 4.5f, -24.0f}, {0.9f, 0.4f, 1.1f}, 5.5f);
        b.Light({-6.0f, 4.0f, -24.0f}, {0.3f, 0.6f, 1.0f}, 4.0f);
        b.Light({6.0f, 4.0f, -24.0f}, {1.0f, 0.3f, 0.6f}, 4.0f);
    }

    /// A box with one or two cones that the bass moves; `w` wide, its front at `z`.
    void Speaker(float x, float y, float z, float w, float h, int cones) {
        b.cell = 0.7f;
        m.Box({x - w / 2, y, z - 0.9f}, {x + w / 2, y + h, z}, 'k');
        m.Picture(x - w / 2 + 0.03f, y + 0.03f, z + 0.006f, w - 0.06f, h - 0.06f, kGrill, 0, 0, 1, 1);
        const float r = std::min(w * 0.44f, h / static_cast<float>(cones) * 0.42f);
        for (int i = 0; i < cones; i++) {
            const V3 at{x, y + h * (static_cast<float>(i) + 0.5f) / static_cast<float>(cones), z + 0.02f};
            Round(at, {{r * 1.08f, 0.0f}, {r * 1.05f, 0.05f}, {r * 0.94f, 0.055f}}, 20, 's');
            b.kind = 30;
            Round(at, {{r * 0.94f, 0.03f}, {r * 0.82f, 0.05f}, {r * 0.3f, 0.012f}}, 20, 'd');
            Round(at, {{r * 0.32f, 0.012f}, {r * 0.2f, 0.05f}, {0.0f, 0.065f}}, 14, i % 2 ? 'P' : 'C', 0.8f);
            b.kind = 0;
        }
    }
    void Sound() {
        for (const float s : {-1.0f, 1.0f}) {
            // stacks at the front corners
            for (int j = 0; j < 3; j++) {
                Speaker(s * 7.9f, static_cast<float>(j) * 1.55f, -8.2f, 1.7f, 1.5f, 1);
                Speaker(s * 9.75f, static_cast<float>(j) * 1.55f, -8.2f, 1.7f, 1.5f, j == 1 ? 1 : 2);
            }
            Speaker(s * 8.8f, 4.65f, -8.3f, 1.9f, 1.0f, 1);
            // and a curved row that hangs, tipped more the lower it is
            float y = 8.4f, z = -7.6f;
            for (int i = 0; i < 8; i++) {
                const float a = 0.04f + 0.055f * static_cast<float>(i), h = 0.42f, x = s * 12.0f, half = 0.75f - 0.006f * static_cast<float>(i);
                const V3 up{0, std::cos(a), std::sin(a)}, out{0, -std::sin(a), std::cos(a)};
                const V3 top{x, y, z}, foot = top - up * h;
                m.Flat(foot + V3{-half, 0, 0}, {2 * half, 0, 0}, up * (h - 0.03f), kGrill, 0, 0.1f, 1, 0.4f, 0.0f);
                m.Flat(foot + V3{-half, 0, 0} - out * 0.7f, {2 * half, 0, 0}, out * 0.7f, 'k'); // seen from below it is dark
                for (const float side : {-1.0f, 1.0f}) {
                    const V3 q = foot + V3{side * half, 0, 0};
                    m.Flat(side < 0 ? q - out * 0.7f : q, side < 0 ? out * 0.7f : out * -0.7f, up * (h - 0.03f), 'k');
                }
                y = foot[1];
                z = foot[2];
            }
            m.Bar({s * 12.0f, 8.4f, -7.9f}, {s * 12.0f, 9.0f, -8.5f}, 0.03f, 's', 0, 4);
            // amps, two high
            for (int i = 0; i < 4; i++) {
                const float x = s * (3.4f + 1.35f * static_cast<float>(i));
                for (int j = 0; j < 2; j++) {
                    m.Box({x - 0.6f, static_cast<float>(j) * 1.22f + 0.02f, -22.7f}, {x + 0.6f, static_cast<float>(j) * 1.22f + 1.2f, -22.1f}, 'k');
                    m.Picture(x - 0.58f, static_cast<float>(j) * 1.22f + 0.04f, -22.09f, 1.16f, 1.14f, kAmp, 0, 0, 1, 1);
                }
            }
            // wedges that sing back at the band
            for (const auto& [x, z0] : {P2{2.5f, -5.2f}, P2{2.5f, -1.6f}, P2{5.4f, -8.0f}}) {
                m.Shade({s * x - 0.3f, 0, z0 - 0.2f}, {s * x + 0.3f, 0.3f, z0 + 0.2f});
                m.Flat({s * x + 0.33f, 0.04f, z0 - 0.26f}, {-0.66f, 0, 0}, {0, 0.36f, 0.3f}, kGrill, 0, 0, 1, 1);
                m.Flat({s * x - 0.33f, 0.0f, z0 + 0.24f}, {0.66f, 0, 0}, {0, 0.4f, -0.2f}, 'k');
                for (const float e : {-1.0f, 1.0f}) {
                    const float xx = s * x + e * 0.33f;
                    m.Surface([=](float u, float v) -> V3 {
                        const float t = e < 0 ? u : 1.0f - u;
                        return {xx, 0.4f * v, z0 + (-0.26f + 0.5f * t) * (1.0f - v) + 0.04f * v};
                    }, 1, 1, 'k');
                }
            }
        }
    }

    void Microphone(float x, float z, float turn) {
        m.Lathe({x, 0, z}, {{0.16f, 0}, {0.16f, 0.02f}, {0.02f, 0.05f}, {0.014f, 0.06f}, {0.014f, 1.45f}}, 12, 's');
        const V3 head{x + 0.16f * turn, 1.52f, z + 0.14f};
        m.Bar({x, 1.45f, z}, head, 0.02f, 'k', 0, 8);
        m.Ball(head, 0.042f, 's', 0, 10);
        m.Rope({x, 1.3f, z}, {x + 0.5f * turn, 0.01f, z - 0.5f}, 0.007f, 0.3f, 'k', 0, 8);
    }
    /// Looking at +Z, on its stand or in the air; `shape` 0 a V, 1 a star, 2 round.
    void Guitar(const V3& o, int shape, char ink, bool stands = true, float size = 1.0f, float roll = 0.0f) {
        const std::vector<P2> body = shape == 0   ? std::vector<P2>{{0.0f, 0.42f}, {0.10f, 0.40f}, {0.34f, -0.18f}, {0.2f, -0.24f}, {0.0f, 0.08f}, {-0.2f, -0.24f}, {-0.34f, -0.18f}, {-0.10f, 0.40f}}
                                     : shape == 1 ? std::vector<P2>{{0.05f, 0.34f}, {0.3f, 0.42f}, {0.17f, 0.12f}, {0.34f, -0.2f}, {0.0f, -0.06f}, {-0.3f, -0.28f}, {-0.17f, 0.1f}, {-0.34f, 0.3f}, {-0.05f, 0.32f}}
                                                  : std::vector<P2>{{0.05f, 0.34f}, {0.17f, 0.38f}, {0.2f, 0.24f}, {0.14f, 0.12f}, {0.24f, -0.06f}, {0.18f, -0.22f}, {0.0f, -0.27f}, {-0.18f, -0.22f}, {-0.24f, -0.06f}, {-0.14f, 0.12f}, {-0.2f, 0.26f}, {-0.05f, 0.34f}};
        const float co = std::cos(roll) * size, si = std::sin(roll) * size;
        const auto at = [&](const P2& p, float d) -> V3 { return o + V3{p[0] * co - p[1] * si, p[0] * si + p[1] * co, d * size - (stands ? p[1] * 0.12f : 0.0f)}; };
        for (std::size_t i = 0; i < body.size(); i++) { // clockwise as one looks at it
            const P2 p = body[i], q = body[(i + 1) % body.size()];
            m.Surface([&](float u, float v) { const P2 e{p[0] + (q[0] - p[0]) * u, p[1] + (q[1] - p[1]) * u}; return at({e[0] * (1 - v), 0.05f + (e[1] - 0.05f) * (1 - v)}, -0.03f); }, 1, 1, 'k');
            m.Surface([&](float u, float v) { return at({q[0] + (p[0] - q[0]) * u, q[1] + (p[1] - q[1]) * u}, 0.03f - 0.06f * (1 - v)); }, 1, 1, 'w');
            m.Surface([&](float u, float v) { const P2 e{q[0] + (p[0] - q[0]) * u, q[1] + (p[1] - q[1]) * u}; return at({e[0] * (1 - v), 0.05f + (e[1] - 0.05f) * (1 - v)}, 0.03f); }, 1, 1, ink);
        }
        m.Bar(at({0, 0.05f}, 0.045f), at({0, 1.05f}, 0.045f), 0.026f * size, 'N', 0, 6);
        m.Bar(at({0, 1.05f}, 0.045f), at({0.03f, 1.25f}, 0.03f), 0.04f * size, ink, 0, 6);
        for (const float y : {-0.04f, 0.06f}) {
            m.Bar(at({-0.05f, y}, 0.045f), at({0.05f, y}, 0.045f), 0.016f * size, 's', 0, 5);
        }
        if (!stands) { // wires up to the rig
            for (const V3& p : {at({0, 1.1f}, 0.0f), at({0, -0.05f}, 0.0f)}) {
                m.Bar(p, {p[0], 8.8f, p[2]}, 0.008f, 's', 0, 3);
            }
            return;
        }
        const float x = o[0], z = o[2];
        m.Bar({x - 0.16f, 0.0f, z + 0.1f}, {x, 0.6f, z - 0.12f}, 0.014f, 'k', 0, 5);
        m.Bar({x + 0.16f, 0.0f, z + 0.1f}, {x, 0.6f, z - 0.12f}, 0.014f, 'k', 0, 5);
        m.Bar({x, 0.0f, z - 0.35f}, {x, 0.6f, z - 0.12f}, 0.014f, 'k', 0, 5);
    }
    /// The old wooden arch around the wall of light, with its curtains.
    void Arch() {
        constexpr float kZ = -27.3f;
        for (const float s : {-1.0f, 1.0f}) {
            const float x = s * 10.5f;
            m.Box({x - 0.55f, 0, kZ - 0.7f}, {x + 0.55f, 9.7f, kZ - 0.05f}, 'N');
            m.Box({x - 0.75f, 0, kZ - 0.6f}, {x + 0.75f, 0.7f, kZ + 0.42f}, 'N');
            m.Lathe({x, 0.7f, kZ}, {{0.42f, 0}, {0.42f, 0.12f}, {0.3f, 0.3f}, {0.34f, 2.2f}, {0.24f, 7.6f}, {0.42f, 7.9f}, {0.5f, 8.3f}}, 14, 'N');
            for (const float y : {0.86f, 3.1f, 5.6f, 8.45f}) {
                m.Lathe({x, y, kZ}, {{0.3f, 0}, {0.44f, 0.08f}, {0.3f, 0.16f}}, 14, 'g');
            }
            m.Box({x - 0.75f, 9.0f, kZ - 0.6f}, {x + 0.75f, 9.7f, kZ + 0.42f}, 'N');
            // a curtain, held back by a golden cord
            const auto wide = [](float y) { return y < 3.0f ? 0.55f + 0.09f * (3.0f - y) * (3.0f - y) : 0.55f + 2.3f * std::pow((y - 3.0f) / 6.8f, 1.5f); };
            m.Surface([=](float u, float v) -> V3 {
                const float y = 0.02f + 9.75f * v, in = s < 0 ? u : 1.0f - u;
                return {s * (9.95f - in * wide(y)), y, kZ - 0.25f + 0.10f * std::sin(in * 37.7f)};
            }, 36, 8, 'Q');
            m.Bar({s * 9.98f, 3.15f, kZ - 0.08f}, {s * 9.38f, 2.95f, kZ - 0.08f}, 0.06f, 'g', 0, 6);
            m.Ball({s * 9.4f, 2.7f, kZ - 0.06f}, 0.14f, 'g', 0, 8, {0.7f, 1.6f, 0.7f});
        }
        const auto top = [](float x) { return 10.55f + 1.1f * std::pow(std::cos(x * 0.1366f), 2.0f); };
        m.Surface([&](float u, float v) -> V3 {
            const float x = 23.0f * (u - 0.5f);
            return {x, 9.7f + (top(x) - 9.7f) * v, kZ + 0.35f};
        }, 24, 1, 'N');
        for (int i = 0; i < 24; i++) {
            const float x0 = 23.0f * (static_cast<float>(i) / 24.0f - 0.5f), x1 = x0 + 23.0f / 24.0f;
            m.Bar({x0, top(x0), kZ + 0.35f}, {x1, top(x1), kZ + 0.35f}, 0.12f, 'g', 0, 6);
            if (std::abs(x0 + x1) > 3.0f) {
                m.Ball({(x0 + x1) * 0.5f, (9.7f + top(x0)) * 0.5f, kZ + 0.36f}, 0.2f, 'g', 0, 6, {1, 1, 0.5f});
            }
        }
        m.Bar({-11.5f, 9.72f, kZ + 0.36f}, {11.5f, 9.72f, kZ + 0.36f}, 0.1f, 'g', 0, 6);
        Round({0, 10.75f, kZ + 0.4f}, {{0.98f, 0.0f}, {0.94f, 0.14f}, {0.8f, 0.1f}}, 24, 'g');
        Face({0, 10.75f, kZ + 0.5f}, 0.82f, kDrum, 0.8f);
        // the short curtain over all
        const auto low = [](float u) { return 9.65f - 0.45f - 0.5f * std::abs(std::sin(u * 25.1327f)); };
        m.Surface([&](float u, float v) -> V3 { return {19.8f * (u - 0.5f), low(u) + (9.66f - low(u)) * v, kZ + 0.05f + 0.06f * std::sin(u * 150.8f)}; }, 96, 1, 'Q');
        m.Surface([&](float u, float v) -> V3 { return {19.8f * (u - 0.5f), low(u) - 0.09f + 0.1f * v, kZ + 0.06f + 0.06f * std::sin(u * 150.8f)}; }, 96, 1, 'g');
    }

    /// A paper put up askew: which one, its middle, its half width; `x`, `y`: right and up.
    void Paper(int which, const V3& at, float r, const V3& x, const V3& y, float askew, float glow = 0.0f) {
        const V3 right = (x * std::cos(askew) + y * std::sin(askew)) * r, up = (y * std::cos(askew) - x * std::sin(askew)) * r;
        const float u = 0.5f * static_cast<float>(which % 2), v = 0.5f * static_cast<float>(which / 2);
        m.Flat(at - right - up, right * 2.0f, up * 2.0f, kNotice, u + 0.004f, v + 0.004f, u + 0.496f, v + 0.496f, glow);
    }
    void Killjoys() {
        const V3 x{1, 0, 0}, y{0, 1, 0};
        // over the speakers, the amps and the cases
        for (const auto& [which, px, py, pz, r, a] : {std::tuple{0, -8.1f, 0.95f, -8.08f, 0.44f, 0.12f}, std::tuple{1, -9.6f, 2.5f, -8.08f, 0.40f, -0.15f}, std::tuple{3, -7.75f, 3.75f, -8.08f, 0.42f, -0.08f},
                                                   std::tuple{2, 7.75f, 2.2f, -8.08f, 0.46f, -0.1f}, std::tuple{1, 9.9f, 0.8f, -8.08f, 0.40f, 0.14f}, std::tuple{0, 8.05f, 3.95f, -8.08f, 0.42f, 0.1f},
                                                   std::tuple{3, 9.6f, 3.6f, -8.08f, 0.38f, -0.16f}, std::tuple{0, -4.8f, 1.6f, -22.06f, 0.42f, 0.1f}, std::tuple{2, 6.0f, 1.9f, -22.06f, 0.42f, -0.12f},
                                                   std::tuple{3, -11.5f, 0.6f, -13.37f, 0.36f, 0.12f}, std::tuple{0, 11.4f, 0.6f, -12.97f, 0.36f, -0.1f}}) {
            Paper(which, {px, py, pz}, r, x, y, a);
        }
        // boards on the fences, to be read from the stage and from the crowd
        int n = 0;
        for (float z = -4.6f; z < 4.0f; z += 2.6f) {
            for (const float s : {-1.0f, 1.0f}) {
                const int which = n++ % 2 ? 0 : 2;
                Paper(which, {s * 3.94f, -1.02f, z}, 0.46f, {0, 0, s}, y, 0, 0.55f);
                Paper(which, {s * 4.06f, -1.02f, z}, 0.46f, {0, 0, -s}, y, 0, 0.55f);
            }
        }
        // their helicopter, its nose toward -Z; the shader flies it
        const V3 h{14, 13.5f, 2};
        b.cell = 5.0f;
        b.Light(h + V3{-2.5f, -2.0f, -1.0f}, {1.3f, 1.2f, 1.2f}, 4.0f);
        b.Light(h + V3{2.5f, -1.5f, 2.0f}, {0.9f, 0.8f, 1.0f}, 4.0f);
        b.kind = 70;
        m.Ball(h, 1.0f, 'W', 0, 16, {0.8f, 0.85f, 1.8f});
        m.Ball(h + V3{0, 0.14f, -0.72f}, 0.95f, 'k', 0.35f, 14, {0.78f, 0.74f, 1.12f});
        m.Ball(h + V3{0, 0.75f, 0.35f}, 0.5f, 'k', 0.3f, 10, {0.9f, 0.7f, 1.9f});
        m.Bar(h + V3{0, 0.25f, 1.2f}, h + V3{0, 0.5f, 4.8f}, 0.2f, 'W', 0, 8);
        for (const float s : {-1.0f, 1.0f}) {
            const V3 to{0, 0, -s};
            m.Flat(h + V3{s * 0.05f, 0.4f, 4.7f - s * 0.4f * -1.0f}, to * 0.8f, {0, 1.0f, 0.35f}, 'W');
            m.Flat(h + V3{s * 0.83f, -0.42f, 0.75f + s * 0.5f}, to * 1.0f, {0, 1.0f * 0.8f, 0}, kNotice, 0.004f, 0.504f, 0.496f, 0.996f, 0.9f);
            m.Bar(h + V3{s * 0.75f, -1.25f, -1.7f}, h + V3{s * 0.75f, -1.25f, 1.5f}, 0.05f, 's', 0.3f, 5);
            for (const float z : {-0.7f, 0.7f}) {
                m.Bar(h + V3{s * 0.75f, -1.25f, z}, h + V3{s * 0.4f, -0.6f, z}, 0.04f, 's', 0.3f, 5);
            }
        }
        m.Ball(h + V3{0, -0.95f, -0.9f}, 0.2f, 'w', 2.0f, 10);
        m.Ball(h + V3{0, 1.35f, 5.0f}, 0.09f, 'r', 2.0f, 6);
        m.Bar(h + V3{0, 0.9f, 0.1f}, h + V3{0, 1.45f, 0}, 0.07f, 's', 0, 6);
        b.kind = 71;
        for (int i = 0; i < 2; i++) {
            const float y0 = 1.42f + 0.03f * static_cast<float>(i);
            const V3 a = i ? V3{0, 0, -3.2f} : V3{3.2f, 0, 0}, c = i ? V3{-0.13f, 0, 0} : V3{0, 0, -0.13f};
            m.Flat(h + V3{0, y0, 0} - a - c, a * 2.0f, c * 2.0f, 's', 0.45f);
            m.Flat(h + V3{0, y0 - 0.01f, 0} - a + c, a * 2.0f, c * -2.0f, 's', 0.45f);
        }
        b.kind = 72;
        for (const float s : {-1.0f, 1.0f}) {
            m.Flat(h + V3{0.24f, 0.53f, 4.7f + s * 0.7f}, {0, 0, -s * 1.4f}, {0, s * 0.14f, 0}, 's', 0.45f);
            m.Flat(h + V3{0.23f, 0.53f, 4.7f - s * 0.7f}, {0, 0, s * 1.4f}, {0, s * 0.14f, 0}, 's', 0.45f);
        }
        b.kind = 0;
    }
    void Drum(const V3& foot, float r, float h, char ink) {
        m.Lathe(foot, {{r * 1.04f, 0}, {r * 1.04f, 0.03f}, {r, 0.03f}, {r, h - 0.03f}, {r * 1.04f, h - 0.03f}, {r * 1.04f, h}, {r * 0.96f, h}, {0, h - 0.004f}}, 18, ink);
        m.Lathe(foot + V3{0, h - 0.002f, 0}, {{r * 0.96f, 0.0f}, {0, 0.004f}}, 18, 'w');
    }
    void Cymbal(float x, float y, float z, float r) {
        m.Bar({x, 0.6f, z}, {x, y, z}, 0.014f, 's', 0, 5);
        m.Lathe({x, y, z}, {{r, 0.0f}, {r * 0.3f, 0.03f}, {r * 0.16f, 0.07f}, {0, 0.08f}}, 20, 'g');
        m.Lathe({x, y - 0.004f, z}, {{0, 0.03f}, {r, 0}}, 20, 'g');
    }
    void Band() {
        // the drums on their platform
        constexpr float kZ = -26.6f;
        m.Box({-2.3f, 0, kZ - 1.2f}, {2.3f, 0.6f, kZ + 1.35f}, 'k');
        m.Picture(-2.25f, 0.06f, kZ + 1.36f, 4.5f, 0.48f, kTicker, 0, 0.5f, 1, 0.75f, 1.3f);
        const V3 kick{0, 1.12f, kZ + 0.75f};
        Round(kick, {{0.0f, -0.55f}, {0.52f, -0.55f}, {0.52f, 0.0f}, {0.48f, 0.02f}}, 28, 'r');
        Face(kick + V3{0, 0, 0.01f}, 0.48f, kDrum);
        for (const float s : {-1.0f, 1.0f}) {
            Drum({s * 0.3f, 1.62f, kZ + 0.35f}, 0.2f, 0.26f, 'r');
            Drum({s * 0.95f, 0.75f, kZ + 0.3f}, 0.27f, 0.5f, 'r');
            Cymbal(s * 0.85f, 2.05f, kZ + 0.4f, 0.36f);
            Cymbal(s * 1.45f, 1.85f, kZ - 0.1f, 0.4f);
        }
        Drum({0.0f, 1.1f, kZ - 0.35f}, 0.2f, 0.16f, 's');
        m.Lathe({0, 0.6f, kZ - 0.85f}, {{0.03f, 0}, {0.03f, 0.45f}, {0.2f, 0.47f}, {0.2f, 0.55f}, {0, 0.56f}}, 14, 'k');
        // who sings, and their guitars
        Microphone(-2.6f, -8.4f, 1.0f);
        Microphone(2.6f, -8.4f, -1.0f);
        Microphone(-5.6f, -11.0f, 1.0f);
        Guitar({-3.4f, 0.5f, -12.2f}, 0, 'r');
        Guitar({3.4f, 0.5f, -11.6f}, 1, 'b');
        Guitar({4.5f, 0.5f, -12.4f}, 2, 'g');
        Guitar({5.6f, 0.5f, -13.0f}, 0, 'P');
        // keys
        for (int i = 0; i < 2; i++) {
            const float y = 0.85f + 0.3f * static_cast<float>(i), z = -14.6f - 0.25f * static_cast<float>(i);
            m.Box({-6.3f, y - 0.08f, z - 0.22f}, {-4.5f, y, z + 0.22f}, 'k');
            m.Flat({-6.28f, y + 0.006f, z + 0.21f}, {1.76f, 0, 0}, {0, 0, -0.42f}, kDesk, 0, 0, 1, 0.5f, 0.25f);
        }
        for (const float s : {-1.0f, 1.0f}) {
            m.Bar({-5.4f - s * 0.7f, 0, -14.4f}, {-5.4f + s * 0.7f, 1.1f, -14.8f}, 0.025f, 's', 0, 6);
        }
        // more of them in the rig, as in a club
        for (const auto& [x, y, shape, ink, roll] : {std::tuple{-9.4f, 7.0f, 1, 'V', 0.5f}, std::tuple{-6.6f, 6.9f, 0, 'r', -0.45f}, std::tuple{-3.8f, 6.7f, 2, 'g', 0.35f},
                                                   std::tuple{3.8f, 6.7f, 0, 'b', -0.4f}, std::tuple{6.6f, 6.9f, 1, 'o', 0.45f}, std::tuple{9.4f, 7.0f, 2, 'r', -0.5f}}) {
            Guitar({x, y, std::abs(x) > 9.0f ? -8.3f : -8.75f}, shape, ink, false, 1.25f, roll);
        }
        // cases at the wings
        for (const auto& [x, y, z, w, h] : {std::array{-11.4f, 0.0f, -14.0f, 1.6f, 1.1f}, std::array{-11.3f, 1.1f, -14.1f, 1.2f, 0.8f}, std::array{-11.4f, 0.0f, -16.2f, 1.5f, 1.4f},
                                             std::array{11.3f, 0.0f, -13.6f, 1.7f, 1.2f}, std::array{11.4f, 0.0f, -15.8f, 1.4f, 1.6f}}) {
            const float x0 = x - w / 2, x1 = x + w / 2, z0 = z - 0.6f, z1 = z + 0.6f;
            b.Shade({x0, y, z0}, {x1, y + h, z1});
            b.cell = 0.6f;
            b.Picture({x0, y, z1}, {w, 0, 0}, {0, h, 0}, kCase, 0, 0, 1, 1);
            b.Picture({x0, y, z0}, {0, 0, 1.2f}, {0, h, 0}, kCase, 0, 0, 1, 1);
            b.Picture({x1, y, z1}, {0, 0, -1.2f}, {0, h, 0}, kCase, 0, 0, 1, 1);
            b.Picture({x0, y + h, z1}, {w, 0, 0}, {0, 0, -1.2f}, kCase, 0, 0, 1, 0.45f);
        }
        // what the flames come from, and they
        int n = 0;
        for (const auto& [x, z] : {P2{-10.6f, -8.4f + 0.9f}, P2{10.6f, -8.4f + 0.9f}, P2{-4.6f, -25.6f}, P2{4.6f, -25.6f}}) {
            const float zz = n < 2 ? -7.45f : z;
            m.Box({x - 0.22f, 0, zz - 0.22f}, {x + 0.22f, 0.14f, zz + 0.22f}, 's');
            b.kind = static_cast<uint8_t>(40 + n);
            m.Lathe({x, 0.14f, zz}, {{0.10f, 0}, {0.27f, 0.9f}, {0.22f, 2.2f}, {0.12f, 3.6f}, {0.0f, 4.8f}}, 12, 'o', 1.5f);
            m.Lathe({x, 0.14f, zz + 0.3f}, {{0.06f, 0}, {0.18f, 0.9f}, {0.12f, 1.9f}, {0.0f, 3.0f}}, 10, 'Y', 2.0f);
            b.kind = 0;
            n++;
        }
        // paper in the air
        b.kind = 50;
        for (int i = 0; i < 260; i++) {
            const float a = Chance(i, 451) * 6.2831853f, d = 2.9f + 9.0f * std::sqrt(Chance(i, 452)), y = Chance(i, 453) * 9.0f, r = 0.03f + 0.02f * Chance(i, 454);
            const V3 at{std::sin(a) * d, y, std::cos(a) * d - 3.0f};
            if (std::abs(at[0]) < 2.6f) {
                continue;
            }
            const char ink = "PCYwV"[i % 5];
            m.Flat(at, {r * 2, 0, 0}, {0, 0, r * 3}, ink, 0.9f);
            m.Flat(at, {r * 2, 0, 0}, {0, 0, -r * 3}, ink, 0.9f);
        }
        b.kind = 0;
    }

    /// One of them, standing at (x, z), who looks at (0, -6).
    void Fan(float x, float z, int n) {
        const float tall = 1.55f + 0.3f * Chance(n, 461), wide = 0.17f + 0.05f * Chance(n, 462);
        const char skin = "1234"[Hash(n, 463) % 4], shirt = "kkbrPVNge"[Hash(n, 464) % 9], hair = "kkNgkPxC"[Hash(n, 465) % 8];
        const int beat = static_cast<int>(Hash(n, 466) % 6);
        const V3 way = Unit(V3{-x * 0.8f, 0, -5.0f - z}), side{-way[2], 0, way[0]};
        const V3 foot{x, kLowest, z};
        const float neck = tall - 0.27f, head = tall - 0.13f;
        b.kind = static_cast<uint8_t>(10 + beat);
        m.Surface([&](float u, float v) {
            const float a = u * 6.2831853f, w = wide * (v > 0.95f ? 0.4f : v > 0.6f ? 1.18f : v > 0.3f ? 0.86f : 0.8f);
            return foot + side * (std::cos(a) * w * -1.0f) + way * (std::sin(a) * -w * 0.62f) + V3{0, 0.55f + (neck - 0.55f) * v, 0};
        }, 6, 3, shirt);
        const V3 top = foot + V3{0, head, 0};
        m.Ball(top + way * 0.015f, 0.105f, skin, 0, 6, {0.95f, 1.2f, 0.95f});
        m.Ball(top - way * 0.03f + V3{0, 0.035f, 0}, 0.118f, hair, 0, 7, {1, 1.1f, 1});
        b.kind = static_cast<uint8_t>(20 + beat);
        const float shoulder = neck - 0.06f;
        const int pose = static_cast<int>(Hash(n, 467) % 5); // both arms, one, one with a light, a clap
        for (const float s : {-1.0f, 1.0f}) {
            const V3 from = foot + side * (s * wide * 1.05f) + V3{0, shoulder, 0};
            if ((pose == 1 || pose == 2) && s < 0) {
                m.Bar(from, from + side * (s * 0.1f) + way * 0.1f - V3{0, 0.42f, 0}, 0.04f, skin, 0, 4);
                continue;
            }
            const V3 elbow = from + side * (s * 0.13f) + way * 0.1f + V3{0, 0.16f + 0.1f * Chance(n, 468), 0};
            const V3 hand = pose == 3 ? foot + side * (s * 0.085f) + way * 0.2f + V3{0, tall + 0.22f, 0} : elbow + side * (s * 0.04f) + V3{0, 0.3f, 0};
            m.Bar(from, elbow, 0.045f, shirt, 0, 4);
            m.Bar(elbow, hand, 0.034f, skin, 0, 4);
            m.Ball(hand + V3{0, 0.04f, 0}, 0.05f, skin, 0, 4);
            if (pose == 2) { // a stick that glows
                m.Bar(hand + V3{0, 0.02f, 0}, hand + side * 0.05f + V3{0, 0.3f, 0}, 0.018f, "PCYG"[Hash(n, 469) % 4], 1.9f, 4);
            }
        }
        b.kind = 0;
    }
    void Crowd() {
        int n = 0;
        // close together behind the fences, thinner farther off
        for (float z = -5.2f; z < 13.5f; z += 0.78f) {
            for (float x = -12.8f; x < 13.0f; x += 0.74f) {
                n++;
                const float px = x + (Chance(n, 471) - 0.5f) * 0.4f, pz = z + (Chance(n, 472) - 0.5f) * 0.4f;
                if ((std::abs(px) < 4.35f && pz < 5.05f) || Chance(n, 473) < 0.17f + 0.03f * std::max(0.0f, std::hypot(px, pz) - 5.0f)) {
                    continue;
                }
                Fan(px, pz, n);
            }
        }
        // the arena around: rows and rows
        const auto bowl = [&](float in, float out, float y0, float y1, TownTile tile, float every, float glow) {
            m.Surface([=](float u, float v) -> V3 {
                const float a = -u * 6.2831853f, r = in + (out - in) * v, c = std::cos(a), s = std::sin(a);
                const float square = 1.0f / std::pow(std::pow(std::abs(s), 3.0f) + std::pow(std::abs(c), 3.0f), 1.0f / 3.0f);
                return {s * r * square, y0 + (y1 - y0) * v, c * (r + 6.0f) * square - 4.0f};
            }, 56, 4, tile, {0, 0}, {every, 1.0f}, glow);
        };
        bowl(19.0f, 19.1f, kLowest, 0.2f, kGrill, 60, 0.12f);
        bowl(19.1f, 28.0f, 0.2f, 6.0f, kCrowd, 12, 0.42f);
        bowl(28.0f, 28.1f, 6.0f, 7.4f, kGrill, 60, 0.12f);
        bowl(28.1f, 38.0f, 7.4f, 15.0f, kCrowd, 16, 0.26f);
        const auto [u0, v0] = b.InkAt('n');
        m.Surface([](float u, float v) -> V3 { // and its roof
            const float a = -u * 6.2831853f, r = 38.2f * (1.0f - 0.32f * v);
            return {std::sin(a) * r * 1.2f, 14.6f + 3.5f * v, std::cos(a) * (r + 6.0f * (1.0f - v)) * 1.2f - 4.0f};
        }, 40, 2, kPalette, {u0, v0}, {u0, v0}, 0.16f);
        m.Surface([](float u, float v) -> V3 { // open to the night: a dome, as the beams show only on what is there
            const float a = -u * 6.2831853f, e = 0.2f + 1.3708f * v;
            return {std::sin(a) * std::cos(e) * 76.0f, std::sin(e) * 76.0f, std::cos(a) * std::cos(e) * 76.0f};
        }, 24, 5, kPalette, {u0, v0}, {u0, v0}, 0.03f);
        for (int i = 0; i < 150; i++) {
            const float a = Chance(i, 481) * 6.2831853f, up = 0.42f + 1.1f * Chance(i, 482), far = 70.0f, w = 0.10f + 0.16f * Chance(i, 483) * Chance(i, 484);
            const V3 way{std::sin(a) * std::cos(up), std::sin(up), std::cos(a) * std::cos(up)}, side = Unit(Cross(way, {0, 1, 0})), over = Cross(side, way);
            m.Flat(way * far - side * w - over * w, side * (2 * w), over * (2 * w), i % 5 ? 'w' : 'Y', 2.0f);
        }
        // signs between the rings
        for (int turn = 0; turn < 4; turn++) {
            m.place = {turn == 0 ? V3{0, 0, -37.0f} : turn == 1 ? V3{-27.6f, 0, -4} : turn == 2 ? V3{0, 0, 29.0f} : V3{27.6f, 0, -4}, turn};
            for (const float x : {-7.0f, 0.0f, 7.0f}) {
                const float v = 0.25f * static_cast<float>((turn + static_cast<int>(x / 7.0f) + 4) % 4);
                m.Picture(x - 2.6f, 6.15f, 0.0f, 5.2f, 1.1f, kTicker, 0, v, 1, v + 0.25f, 1.1f);
            }
        }
        m.place = {};
        // where the sound is mixed, behind
        constexpr float kZ = 15.2f;
        m.Box({-3.0f, kLowest, kZ}, {3.0f, -0.4f, kZ + 3.2f}, 'k');
        m.Box({-2.6f, -0.4f, kZ + 0.9f}, {2.6f, 0.45f, kZ + 1.8f}, 'd');
        m.Flat({2.55f, 0.46f, kZ + 1.0f}, {-5.1f, 0, 0}, {0, 0.3f, 0.75f}, kDesk, 0, 0.5f, 2, 1, 0.8f);
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {kZ + 0.1f, kZ + 3.1f}) {
                m.Bar({s * 2.9f, -0.4f, z}, {s * 2.9f, 3.0f, z}, 0.05f, 's', 0, 5);
            }
        }
        m.Box({-3.1f, 3.0f, kZ}, {3.1f, 3.15f, kZ + 3.2f}, 'k');
        m.place = {{0, 0, kZ}, 2};
        m.Picture(-2.9f, 2.0f, 0.02f, 5.8f, 0.95f, kTicker, 0, 0.75f, 1, 1, 1.0f);
        m.Picture(-2.9f, kLowest + 0.1f, 0.01f, 5.8f, 1.1f, kGrill, 0, 0, 5, 1);
        m.place = {};
    }
};

} // namespace

Scene3d MakeConcert() {
    SceneLook look;
    look.sun = {0.0f, 1.0f, 0.0f};
    look.sunlight = {0, 0, 0};
    look.from_sky = {0.13f, 0.09f, 0.20f};
    look.from_ground = {0.06f, 0.045f, 0.10f};
    look.sky = {{{0.05f, 0.03f, 0.09f}, {0.02f, 0.018f, 0.06f}, {0.01f, 0.012f, 0.04f}, {0.01f, 0.01f, 0.02f}}};
    look.sun_glow = look.sun_disc = {0, 0, 0};
    look.fog = {0.22f, 0.15f, 0.32f};
    look.fog_thick = 0.32f;
    look.fog_height = 0.22f;
    look.haze = {0.07f, 0.035f, 0.11f};
    look.haze_rate = 0.013f;
    look.move = kMove;
    look.change = kChange;
    look.gloss = kGloss;
    look.lamps = Lamps;
    look.smooth = true;
    Builder b{look};
    for (const auto& [name, colour] : {std::pair{'k', Rgb{34, 32, 42}}, std::pair{'d', Rgb{58, 56, 68}}, std::pair{'n', Rgb{40, 34, 64}}, std::pair{'f', Rgb{40, 38, 50}}, std::pair{'Q', Rgb{172, 20, 44}}, std::pair{'W', Rgb{252, 196, 32}},
                                       std::pair{'s', Rgb{156, 160, 176}}, std::pair{'w', Rgb{250, 248, 244}}, std::pair{'r', Rgb{204, 36, 48}},
                                       std::pair{'b', Rgb{48, 92, 212}}, std::pair{'g', Rgb{228, 172, 68}}, std::pair{'N', Rgb{116, 72, 46}},
                                       std::pair{'e', Rgb{64, 148, 96}}, std::pair{'o', Rgb{255, 124, 32}}, std::pair{'P', Rgb{255, 80, 172}},
                                       std::pair{'C', Rgb{80, 228, 255}}, std::pair{'V', Rgb{148, 88, 255}}, std::pair{'Y', Rgb{255, 220, 96}},
                                       std::pair{'G', Rgb{112, 255, 128}}, std::pair{'x', Rgb{176, 84, 40}}, std::pair{'1', Rgb{232, 184, 152}},
                                       std::pair{'2', Rgb{176, 120, 88}}, std::pair{'3', Rgb{124, 80, 58}}, std::pair{'4', Rgb{84, 56, 44}}}) {
        b.Ink(name, colour);
    }
    // light on the crowd, from the stage and over them
    for (const auto& [at, light, reach] : {std::tuple{V3{-7.0f, 3.2f, -2.0f}, V3{0.9f, 0.25f, 0.7f}, 3.6f}, std::tuple{V3{7.0f, 3.2f, -2.0f}, V3{0.2f, 0.6f, 1.0f}, 3.6f},
                                           std::tuple{V3{-7.0f, 3.4f, 5.0f}, V3{0.3f, 0.45f, 1.0f}, 3.6f}, std::tuple{V3{7.0f, 3.4f, 5.0f}, V3{1.0f, 0.35f, 0.5f}, 3.6f},
                                           std::tuple{V3{0.0f, 3.6f, 9.0f}, V3{0.8f, 0.5f, 0.9f}, 3.6f}, std::tuple{V3{0.0f, 5.0f, -2.0f}, V3{0.6f, 0.5f, 0.7f}, 3.4f},
                                           std::tuple{V3{-6.5f, 4.0f, -13.0f}, V3{1.2f, 0.62f, 0.3f}, 3.8f}, std::tuple{V3{6.5f, 4.0f, -13.0f}, V3{1.2f, 0.55f, 0.35f}, 3.8f},
                                           std::tuple{V3{0.0f, 5.0f, -13.0f}, V3{1.1f, 0.8f, 0.5f}, 3.4f}, std::tuple{V3{-9.2f, 4.5f, -24.5f}, V3{1.6f, 1.0f, 0.55f}, 4.2f},
                                           std::tuple{V3{9.2f, 4.5f, -24.5f}, V3{1.6f, 1.0f, 0.55f}, 4.2f}, std::tuple{V3{0.0f, 9.0f, -24.5f}, V3{1.5f, 1.0f, 0.6f}, 5.0f}, std::tuple{V3{-8.0f, 3.0f, -5.4f}, V3{0.8f, 0.6f, 0.9f}, 2.6f},
                                           std::tuple{V3{8.0f, 3.0f, -5.4f}, V3{0.8f, 0.6f, 0.9f}, 2.6f}}) {
        b.Light(at, light, reach);
    }
    Concert concert{b, Maker{b}};
    concert.Stage();
    concert.Rig();
    concert.Wall();
    concert.Sound();
    concert.Arch();
    concert.Band();
    concert.Killjoys();
    concert.Crowd();
    std::vector<uint8_t> pages = FinePages(b.colours);
    PaintDeck({pages, kDeck});
    PaintNotice({pages, kNotice});
    PaintGrill({pages, kGrill});
    PaintAmp({pages, kAmp});
    PaintCrowd({pages, kCrowd});
    PaintLogo({pages, kLogo});
    PaintBanner({pages, kBanner});
    PaintCase({pages, kCase});
    PaintSide({pages, kSide});
    PaintTicker({pages, kTicker});
    PaintDisc({pages, kDisc});
    PaintDesk({pages, kDesk});
    PaintDrum({pages, kDrum});
    TownMesh mesh = Finish(b, look);
    concert.m.Add(mesh);
    return {std::move(mesh), std::move(pages), look, Canvas::kSide};
}

} // namespace FrameXr::Vis
