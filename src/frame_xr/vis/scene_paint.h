// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// For the finer 3D Play Spaces (scene_3d.h, SceneLook::smooth): pictures painted with soft edges,
// letters of strokes (painted, or as neon tubes), and smooth shapes beside scene_kit.h's cubes.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

#include "frame_xr/vis/scene_kit.h"

namespace FrameXr::Vis::Kit {

using P2 = std::array<float, 2>;

/// Letters as strokes on a grid 4 wide and 6 high, y down; a digit pair a corner, | lifts the pen.
inline std::string_view Strokes(char c) {
    static constexpr std::array<std::string_view, 26> kLetters{
        "06022042" "46|0444", "00304142330333444536" "0600", "41301001051636" "45",
        "0020424426" "0600", "40000646|0333", "400006|0333", "413010010516364543" "23",
        "0006|4046|0343", "2026", "4045361605", "0006|400346", "000646", "0600234046", "06004640",
        "103041453616050110", "06003041423303", "103041453616050110|3446", "06003041423303|2346",
        "4130100102133344453616" "05", "0040|2026", "000516364540", "002640", "0016223640",
        "0046|4006", "002340|2326", "00400646"};
    static constexpr std::array<std::string_view, 10> kDigits{
        "103041453616050110", "112026|1636", "0110304142" "0646", "01103041423313|334445361605",
        "36300444", "400003334445" "3606", "41301001051636454433" "03", "004016",
        "10304142331302" "0110|13040516364544" "33", "43130201103041453616"};
    if (c >= 'A' && c <= 'Z') {
        return kLetters[static_cast<std::size_t>(c - 'A')];
    }
    if (c >= '0' && c <= '9') {
        return kDigits[static_cast<std::size_t>(c - '0')];
    }
    return c == '-' ? "1333" : c == '.' ? "2526" : c == '!' ? "2024|2526" : "";
}

constexpr float kAdvance = 5.6f; ///< a letter and its gap, of a height of 6

/// Each stroke of `text`: its corners, x from its left and y down from its top, in its height.
inline std::vector<std::vector<P2>> Lettering(std::string_view text, float height) {
    std::vector<std::vector<P2>> out;
    const float s = height / 6.0f;
    float x = 0.0f;
    for (const char c : text) {
        const std::string_view at = Strokes(c);
        std::vector<P2> line;
        for (std::size_t i = 0; i < at.size();) {
            if (at[i] == '|') {
                out.push_back(line);
                line.clear();
                i++;
                continue;
            }
            line.push_back({(x + static_cast<float>(at[i] - '0')) * s, static_cast<float>(at[i + 1] - '0') * s});
            i += 2;
        }
        if (!line.empty()) {
            out.push_back(line);
        }
        x += kAdvance;
    }
    return out;
}
inline float TextWidth(std::string_view text, float height) {
    return (static_cast<float>(text.size()) * kAdvance - 1.6f) * height / 6.0f;
}

/// A picture `kSide` pixels square, in the textures of a scene.
class Canvas {
public:
    static constexpr int kSide = 256;
    static constexpr float kS = static_cast<float>(kSide);

    Canvas(std::vector<uint8_t>& all, TownTile tile)
        : px(&all[static_cast<std::size_t>(static_cast<int>(tile)) * kSide * kSide * 4]) {}

    /// Only here is painted from now on.
    void Clip(float x, float y, float w, float h) {
        clip = {x, y, x + w, y + h};
    }
    void All() {
        clip = {0, 0, kS, kS};
    }
    void Mix(int x, int y, Rgb c, float part) {
        if (x < 0 || y < 0 || x >= kSide || y >= kSide || part <= 0.0f) {
            return;
        }
        uint8_t* p = px + (y * kSide + x) * 4;
        const float a = std::min(part, 1.0f);
        const auto one = [a](uint8_t from, int to) {
            return static_cast<uint8_t>(std::clamp(static_cast<float>(from) + (static_cast<float>(to) - static_cast<float>(from)) * a, 0.0f, 255.0f));
        };
        p[0] = one(p[0], c.r);
        p[1] = one(p[1], c.g);
        p[2] = one(p[2], c.b);
        p[3] = 255;
    }
    /// `inside(x, y)`: how far from its edge, inside less than 0, in pixels; `soft`: its edge.
    template <typename F>
    void Shape(float x0, float y0, float x1, float y1, const F& inside, Rgb c, float alpha = 1.0f,
               float soft = 1.0f) {
        const float grow = soft + 1.0f;
        const int ax = static_cast<int>(std::floor(std::max(x0 - grow, clip[0]))), bx = static_cast<int>(std::ceil(std::min(x1 + grow, clip[2])));
        const int ay = static_cast<int>(std::floor(std::max(y0 - grow, clip[1]))), by = static_cast<int>(std::ceil(std::min(y1 + grow, clip[3])));
        for (int y = ay; y < by; y++) {
            for (int x = ax; x < bx; x++) {
                const float d = inside(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                Mix(x, y, c, std::clamp(0.5f - d / soft, 0.0f, 1.0f) * alpha);
            }
        }
    }
    void Box(float x, float y, float w, float h, Rgb c, float alpha = 1.0f, float round = 0.0f) {
        Shape(x, y, x + w, y + h, [&](float a, float b) {
            const float dx = std::abs(a - x - w * 0.5f) - w * 0.5f + round, dy = std::abs(b - y - h * 0.5f) - h * 0.5f + round;
            return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - round;
        }, c, alpha);
    }
    /// From one colour at the top to another.
    void Fade(float x, float y, float w, float h, Rgb from, Rgb to) {
        for (int j = static_cast<int>(y); j < static_cast<int>(y + h); j++) {
            const float t = (static_cast<float>(j) - y) / std::max(h - 1.0f, 1.0f);
            const auto one = [t](int a, int b) { return static_cast<int>(static_cast<float>(a) + static_cast<float>(b - a) * t); };
            for (int i = static_cast<int>(x); i < static_cast<int>(x + w); i++) {
                if (static_cast<float>(i) >= clip[0] && static_cast<float>(i) < clip[2] && static_cast<float>(j) >= clip[1] && static_cast<float>(j) < clip[3]) {
                    Mix(i, j, {one(from.r, to.r), one(from.g, to.g), one(from.b, to.b)}, 1.0f);
                }
            }
        }
    }
    void Oval(float x, float y, float rx, float ry, Rgb c, float alpha = 1.0f, float soft = 1.0f) {
        Shape(x - rx, y - ry, x + rx, y + ry, [&](float a, float b) {
            return (std::hypot((a - x) / rx, (b - y) / ry) - 1.0f) * std::min(rx, ry);
        }, c, alpha, soft);
    }
    void Ring(float x, float y, float r, float width, Rgb c, float alpha = 1.0f) {
        Shape(x - r - width, y - r - width, x + r + width, y + r + width, [&](float a, float b) {
            return std::abs(std::hypot(a - x, b - y) - r) - width * 0.5f;
        }, c, alpha);
    }
    void Line(P2 a, P2 b, float width, Rgb c, float alpha = 1.0f, float soft = 1.0f) {
        const float r = width * 0.5f, dx = b[0] - a[0], dy = b[1] - a[1], l = std::max(dx * dx + dy * dy, 1e-4f);
        Shape(std::min(a[0], b[0]) - r, std::min(a[1], b[1]) - r, std::max(a[0], b[0]) + r, std::max(a[1], b[1]) + r, [&](float x, float y) {
            const float t = std::clamp(((x - a[0]) * dx + (y - a[1]) * dy) / l, 0.0f, 1.0f);
            return std::hypot(x - a[0] - dx * t, y - a[1] - dy * t) - r;
        }, c, alpha, soft);
    }
    void Way(const std::vector<P2>& points, float width, Rgb c, float alpha = 1.0f, float soft = 1.0f) {
        for (std::size_t i = 0; i + 1 < points.size(); i++) {
            Line(points[i], points[i + 1], width, c, alpha, soft);
        }
    }
    /// A shape with corners, either way around.
    void Poly(const std::vector<P2>& p, Rgb c, float alpha = 1.0f) {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (const P2& q : p) {
            x0 = std::min(x0, q[0]);
            y0 = std::min(y0, q[1]);
            x1 = std::max(x1, q[0]);
            y1 = std::max(y1, q[1]);
        }
        Shape(x0, y0, x1, y1, [&](float x, float y) {
            float near = 1e9f;
            bool in = false;
            for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
                const float dx = p[i][0] - p[j][0], dy = p[i][1] - p[j][1];
                const float t = std::clamp(((x - p[j][0]) * dx + (y - p[j][1]) * dy) / std::max(dx * dx + dy * dy, 1e-4f), 0.0f, 1.0f);
                near = std::min(near, std::hypot(x - p[j][0] - dx * t, y - p[j][1] - dy * t));
                if ((p[i][1] > y) != (p[j][1] > y) && x < dx * (y - p[j][1]) / dy + p[j][0]) {
                    in = !in;
                }
            }
            return in ? -near : near;
        }, c, alpha);
    }
    /// `x`: its middle, `y`: its top.
    void Text(std::string_view text, float x, float y, float height, float width, Rgb c, float alpha = 1.0f, float soft = 1.0f) {
        const float left = x - TextWidth(text, height) * 0.5f;
        for (auto& line : Lettering(text, height)) {
            for (P2& q : line) {
                q = {q[0] + left, q[1] + y};
            }
            Way(line, width, c, alpha, soft);
        }
    }
    /// Lit letters: a wide soft light, then the letters.
    void Neon(std::string_view text, float x, float y, float height, float width, Rgb c) {
        Text(text, x, y, height, width, c, 0.05f, height * 0.9f);
        Text(text, x, y, height, width, c, 0.12f, height * 0.4f);
        Text(text, x, y, height, width, c);
        Text(text, x, y, height, width * 0.4f, {255, 255, 255}, 0.8f);
    }
    /// Uneven, so nothing is flat: up to `much` lighter or darker.
    void Grain(float much, int seed = 0) {
        for (int y = 0; y < kSide; y++) {
            for (int x = 0; x < kSide; x++) {
                uint8_t* p = px + (y * kSide + x) * 4;
                const float d = (static_cast<float>(Hash(x + seed * 71, y) % 1024) / 1023.0f - 0.5f) * 2.0f * much;
                for (int k = 0; k < 3; k++) {
                    p[k] = static_cast<uint8_t>(std::clamp(static_cast<float>(p[k]) + d, 0.0f, 255.0f));
                }
            }
        }
    }

private:
    uint8_t* px;
    std::array<float, 4> clip{0, 0, kS, kS};
};

/// A scene's fine textures, white, with the cubes' colours in kPalette as Kit::Pages has them.
inline std::vector<uint8_t> FinePages(const std::vector<Rgb>& colours) {
    std::vector<uint8_t> all(static_cast<std::size_t>(kTownTextures) * Canvas::kSide * Canvas::kSide * 4, 255);
    Canvas noise(all, TownTile::Noise);
    for (int y = 0; y < Canvas::kSide; y++) {
        for (int x = 0; x < Canvas::kSide; x++) {
            constexpr float kScale = static_cast<float>(kN) / static_cast<float>(Canvas::kSide);
            const int v = static_cast<int>(Clouds(static_cast<float>(x) * kScale, static_cast<float>(y) * kScale) * 255.0f);
            noise.Mix(x, y, {v, v, v}, 1.0f);
        }
    }
    Canvas palette(all, kPalette);
    for (std::size_t i = 0; i < std::min<std::size_t>(colours.size(), 64); i++) {
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                palette.Mix(static_cast<int>(i % 8) * 32 + x, static_cast<int>(i / 8) * 32 + y, colours[i], 1.0f);
            }
        }
    }
    return all;
}

/// Where something stands and which way it looks: x to the right of who looks at it, z toward them.
/// `turn`: it faces +Z, +X, -Z, -X.
struct Place {
    V3 at{};
    int turn = 0;

    V3 Way(const V3& v) const {
        switch (turn & 3) {
        case 1:
            return {v[2], v[1], -v[0]};
        case 2:
            return {-v[0], v[1], -v[2]};
        case 3:
            return {-v[2], v[1], v[0]};
        default:
            return v;
        }
    }
    V3 To(const V3& v) const {
        return at + Way(v);
    }
};

/// Shapes at a Place, some of them round. The round ones are kept until Add.
class Maker {
public:
    explicit Maker(Builder& b_) : b{b_} {}

    Place place;

    P2 Colour(char ink) const {
        return b.InkAt(ink);
    }
    /// A box of one colour; `shades`: it keeps light from others.
    void Box(const V3& lo, const V3& hi, char ink, float glow = 0.0f, bool shades = true, bool under = true) {
        const P2 c = Colour(ink);
        Sides(lo, hi, TownTile(kPalette), c, c, glow, under);
        if (shades) {
            Shade(lo, hi);
        }
    }
    void Shade(const V3& lo, const V3& hi) {
        const V3 p = place.To(lo), q = place.To(hi);
        b.Shade({std::min(p[0], q[0]), std::min(p[1], q[1]), std::min(p[2], q[2])},
                {std::max(p[0], q[0]), std::max(p[1], q[1]), std::max(p[2], q[2])});
    }
    /// A picture that looks at who stands before it, `x` and `y` its left bottom, `w` by `h`.
    void Picture(float x, float y, float z, float w, float h, TownTile tile, float u0, float v0, float u1, float v1, float glow = 0.0f) {
        b.Picture(place.To({x, y, z}), place.Way({w, 0, 0}), {0, h, 0}, tile, u0, v0, u1, v1, glow);
    }
    /// A flat one anywhere: `right` x `up` faces the viewer.
    void Flat(const V3& at, const V3& right, const V3& up, TownTile tile, float u0, float v0, float u1, float v1, float glow = 0.0f) {
        b.Picture(place.To(at), place.Way(right), place.Way(up), tile, u0, v0, u1, v1, glow);
    }
    void Flat(const V3& at, const V3& right, const V3& up, char ink, float glow = 0.0f) {
        const P2 c = Colour(ink);
        Flat(at, right, up, kPalette, c[0], c[1], c[0], c[1], glow);
    }
    /// Any surface: `at(u, v)`, 0 to 1 both; it faces d/du x d/dv.
    template <typename F>
    void Surface(const F& at, int nu, int nv, TownTile tile, const P2& from, const P2& to, float glow = 0.0f) {
        Shape s;
        s.nu = nu;
        s.nv = nv;
        s.tile = tile;
        s.glow = glow;
        s.kind = b.kind;
        for (int j = 0; j <= nv; j++) {
            for (int i = 0; i <= nu; i++) {
                const float u = static_cast<float>(i) / static_cast<float>(nu), v = static_cast<float>(j) / static_cast<float>(nv);
                constexpr float kE = 0.004f;
                const float cu = std::clamp(u, kE * 2, 1.0f - kE * 2), cv = std::clamp(v, kE * 2, 1.0f - kE * 2);
                const V3 du = at(cu + kE, cv) - at(cu - kE, cv), dv = at(cu, cv + kE) - at(cu, cv - kE);
                s.at.push_back(place.To(at(u, v)));
                s.side.push_back(place.Way(Unit(Cross(du, dv))));
                s.uv.push_back({from[0] + (to[0] - from[0]) * u, to[1] + (from[1] - to[1]) * v});
            }
        }
        shapes.push_back(std::move(s));
    }
    template <typename F>
    void Surface(const F& at, int nu, int nv, char ink, float glow = 0.0f) {
        const P2 c = Colour(ink);
        Surface(at, nu, nv, kPalette, c, c, glow);
    }
    /// A flat piece with three corners, each with its place in the page.
    void Slice(const V3& a, const V3& c, const V3& d, const P2& ua, const P2& uc, const P2& ud, TownTile tile, float glow = 0.0f) {
        Shape s;
        s.nu = s.nv = 1;
        s.tile = tile;
        s.glow = glow;
        s.kind = b.kind;
        const V3 side = place.Way(Unit(Cross(c - a, d - a)));
        for (const auto& [at, uv] : {std::pair{a, ua}, std::pair{c, uc}, std::pair{a, ua}, std::pair{d, ud}}) {
            s.at.push_back(place.To(at));
            s.side.push_back(side);
            s.uv.push_back(uv);
        }
        shapes.push_back(std::move(s));
    }
    /// Turned around the upright at `foot`: `line`: radius and height, from the bottom up.
    void Lathe(const V3& foot, const std::vector<P2>& line, int around, char ink, float glow = 0.0f) {
        for (std::size_t k = 0; k + 1 < line.size(); k++) {
            const P2 a = line[k], c = line[k + 1];
            Surface([&](float u, float v) -> V3 {
                const float t = u * 6.2831853f, r = a[0] + (c[0] - a[0]) * v;
                return {foot[0] + std::sin(t) * r, foot[1] + a[1] + (c[1] - a[1]) * v, foot[2] + std::cos(t) * r};
            }, around, 1, ink, glow);
        }
    }
    void Ball(const V3& middle, float r, char ink, float glow = 0.0f, int fine = 8, const V3& shape = {1, 1, 1}) {
        Surface([&](float u, float v) -> V3 {
            const float a = u * 6.2831853f, e = (v - 0.5f) * 3.1415927f;
            return {middle[0] + std::sin(a) * std::cos(e) * r * shape[0], middle[1] + std::sin(e) * r * shape[1], middle[2] + std::cos(a) * std::cos(e) * r * shape[2]};
        }, fine, fine / 2, ink, glow);
    }
    /// A round bar from one place to another.
    void Bar(const V3& a, const V3& c, float r, char ink, float glow = 0.0f, int around = 6) {
        const V3 way = Unit(c - a);
        const V3 side = Unit(Cross(std::abs(way[1]) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0}, way));
        const V3 other = Cross(way, side);
        Surface([&](float u, float v) -> V3 {
            const float t = u * 6.2831853f;
            return a + (c - a) * v + side * (std::cos(t) * r) + other * (std::sin(t) * r);
        }, around, 1, ink, glow);
    }
    /// A hanging rope or a cable, `low` its sag.
    void Rope(const V3& a, const V3& c, float r, float low, char ink, float glow = 0.0f, int parts = 10) {
        V3 before = a;
        for (int i = 1; i <= parts; i++) {
            const float t = static_cast<float>(i) / static_cast<float>(parts);
            const V3 now = a + (c - a) * t - V3{0, 4.0f * low * t * (1.0f - t), 0};
            Bar(before, now, r, ink, glow);
            before = now;
        }
    }
    /// Letters of glass tubes, their middle at `x`, their foot at `y`.
    void Tubes(std::string_view text, float x, float y, float z, float height, float r, char ink, float glow) {
        const float left = x - TextWidth(text, height) * 0.5f;
        for (const auto& line : Lettering(text, height)) {
            for (std::size_t i = 0; i + 1 < line.size(); i++) {
                const V3 p{left + line[i][0], y + height - line[i][1], z}, q{left + line[i + 1][0], y + height - line[i + 1][1], z};
                const V3 more = Unit(q - p) * (r * 0.6f);
                Bar(p - more, q + more, r, ink, glow, 5);
            }
        }
    }
    /// The round shapes, lit, after the others.
    void Add(TownMesh& m) const {
        for (const Shape& s : shapes) {
            const auto base = static_cast<uint32_t>(m.vertices.size());
            for (std::size_t i = 0; i < s.at.size(); i++) {
                const V3 light = s.glow > 0.0f ? V3{s.glow, s.glow, s.glow} : b.Lit(s.at[i] + s.side[i] * 0.04f, s.side[i]);
                TownVertex v{s.at[i], {s.uv[i][0], s.uv[i][1], static_cast<float>(s.tile)}, {}};
                for (std::size_t c = 0; c < 3; c++) {
                    v.light[c] = static_cast<uint8_t>(std::clamp(light[c] * 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
                }
                v.light[3] = s.kind;
                m.vertices.push_back(v);
            }
            for (int j = 0; j < s.nv; j++) {
                for (int i = 0; i < s.nu; i++) {
                    const uint32_t a = base + static_cast<uint32_t>(j * (s.nu + 1) + i), c = a + 1, d = a + static_cast<uint32_t>(s.nu) + 1, e = d + 1;
                    for (const uint32_t k : {a, c, e, a, e, d}) {
                        m.indices.push_back(k);
                    }
                }
            }
        }
    }

private:
    struct Shape {
        int nu = 0, nv = 0;
        TownTile tile{};
        float glow = 0.0f;
        uint8_t kind = 0;
        std::vector<V3> at, side;
        std::vector<P2> uv;
    };
    void Sides(const V3& lo, const V3& hi, TownTile tile, const P2& c0, const P2& c1, float glow, bool under) {
        const V3 d = hi - lo;
        const auto face = [&](const V3& at, const V3& right, const V3& up) {
            Flat(at, right, up, tile, c0[0], c0[1], c1[0], c1[1], glow);
        };
        face({lo[0], lo[1], hi[2]}, {d[0], 0, 0}, {0, d[1], 0});
        face({hi[0], lo[1], lo[2]}, {-d[0], 0, 0}, {0, d[1], 0});
        face({hi[0], lo[1], hi[2]}, {0, 0, -d[2]}, {0, d[1], 0});
        face({lo[0], lo[1], lo[2]}, {0, 0, d[2]}, {0, d[1], 0});
        face({lo[0], hi[1], hi[2]}, {d[0], 0, 0}, {0, 0, -d[2]});
        if (under && place.To(lo)[1] > 0.02f) {
            face({lo[0], lo[1], lo[2]}, {d[0], 0, 0}, {0, 0, d[2]});
        }
    }

    Builder& b;
    std::vector<Shape> shapes;
};

} // namespace FrameXr::Vis::Kit
