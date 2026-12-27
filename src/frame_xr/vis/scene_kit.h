// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// What the 3D Play Spaces (scene_3d.h) are made with: shapes, small cubes, lamps, the light baked
// into them, and the textures' drawing.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "frame_xr/vis/scene_3d.h"

namespace FrameXr::Vis::Kit {

using V3 = std::array<float, 3>;

inline V3 operator+(const V3& a, const V3& b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
inline V3 operator-(const V3& a, const V3& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
inline V3 operator*(const V3& a, float s) {
    return {a[0] * s, a[1] * s, a[2] * s};
}
inline float Dot(const V3& a, const V3& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline V3 Cross(const V3& a, const V3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline V3 Unit(const V3& a) {
    return a * (1.0f / std::max(std::sqrt(Dot(a, a)), 1e-6f));
}

constexpr float kTexels = 20.0f; ///< of a wall's texture, to a metre
constexpr float kTileM = static_cast<float>(kTownTileSize) / kTexels;

/// The texture with the cubes' colours, eight in a row; not in the town.
inline constexpr auto kPalette = static_cast<TownTile>(13);

struct Rgb {
    int r, g, b;
};

class Builder {
public:
    float cell = 0.8f; ///< of what comes next: metres between the corners that are lit
    uint8_t kind = 0;  ///< of what comes next: how it moves
    std::vector<Rgb> colours;

    struct Box {
        V3 lo, hi;
    };
    struct Quad {
        V3 at, right, up; ///< a corner and the two sides; it faces Cross(right, up)
        float u0, v0, u1, v1;
        TownTile tile;
        float cell;       ///< metres between the corners that are lit
        float glow;       ///< a light of its own
        uint8_t kind = 0; ///< how it moves
    };
    struct Lamp {
        V3 at, light;
        float reach; ///< half as bright this far away
    };
    explicit Builder(const SceneLook& look_) : look{look_} {}

    /// `right` x `up` faces the viewer. The texture `u0`.. from its left top.
    void Picture(const V3& at, const V3& right, const V3& up, TownTile tile, float u0, float v0,
                 float u1, float v1, float glow = 0.0f) {
        quads.push_back({at, right, up, u0, v0, u1, v1, tile, cell, glow, kind});
    }
    void Whole(const V3& at, const V3& right, const V3& up, TownTile tile, float glow = 0.0f) {
        Picture(at, right, up, tile, 0.0f, 0.0f, 1.0f, 1.0f, glow);
    }
    /// A box of `tile`, its texture as large everywhere; `under`: with its bottom.
    void Solid(const V3& lo, const V3& hi, TownTile tile, TownTile top, bool under = false,
               bool shades = true) {
        const V3 d = hi - lo;
        const auto face = [&](const V3& at, const V3& right, const V3& up, TownTile t, float w,
                              float h) {
            quads.push_back({at, right, up, 0.0f, 0.0f, w / kTileM, h / kTileM, t, cell, 0.0f, kind});
        };
        face({lo[0], lo[1], hi[2]}, {d[0], 0, 0}, {0, d[1], 0}, tile, d[0], d[1]);  // +Z
        face({hi[0], lo[1], lo[2]}, {-d[0], 0, 0}, {0, d[1], 0}, tile, d[0], d[1]); // -Z
        face({hi[0], lo[1], hi[2]}, {0, 0, -d[2]}, {0, d[1], 0}, tile, d[2], d[1]); // +X
        face({lo[0], lo[1], lo[2]}, {0, 0, d[2]}, {0, d[1], 0}, tile, d[2], d[1]);  // -X
        face({lo[0], hi[1], hi[2]}, {d[0], 0, 0}, {0, 0, -d[2]}, top, d[0], d[2]);
        if (under) {
            face({lo[0], lo[1], lo[2]}, {d[0], 0, 0}, {0, 0, d[2]}, tile, d[0], d[2]);
        }
        if (shades) {
            boxes.push_back({lo, hi});
        }
    }
    /// Only its shade, for something made of many parts.
    void Shade(const V3& lo, const V3& hi) {
        boxes.push_back({lo, hi});
    }
    void Light(const V3& at, const V3& light, float reach) {
        lamps.push_back({at, light, reach});
    }
    void Ink(char name, Rgb colour, float glow = 0.0f) {
        inks[static_cast<std::size_t>(name) % inks.size()] = {static_cast<int>(colours.size()), glow};
        colours.push_back(colour);
    }
    /// Where an ink's colour is in kPalette.
    std::array<float, 2> InkAt(char name) const {
        const int colour = inks[static_cast<std::size_t>(name) % inks.size()].first;
        return {(static_cast<float>(colour % 8) + 0.5f) / 8.0f, (static_cast<float>(colour / 8) + 0.5f) / 8.0f};
    }
    /// Small cubes, `size` metres each from the corner `at`: `ink(i, j, k)` is a colour's name, or
    /// 0 for air. Sides that touch are left out, and those of one colour are one.
    template <typename F>
    void Cubes(const V3& at, float size, const std::array<int, 3>& n, const F& ink) {
        const auto get = [&](std::array<int, 3> c) -> char {
            for (std::size_t a = 0; a < 3; a++) {
                if (c[a] < 0 || c[a] >= n[a]) {
                    return 0;
                }
            }
            return ink(c[0], c[1], c[2]);
        };
        for (std::size_t a = 0; a < 3; a++) {
            const std::size_t u = (a + 1) % 3, v = (a + 2) % 3;
            const auto nu = static_cast<std::size_t>(n[u]), nv = static_cast<std::size_t>(n[v]);
            for (const int side : {-1, 1}) {
                for (int layer = 0; layer < n[a]; layer++) {
                    if (a == 1 && side < 0 && layer == 0 && kind == 0 && std::abs(at[1]) < 0.05f) {
                        continue; // it stands on the ground
                    }
                    std::vector<char> face(nu * nv, 0);
                    for (std::size_t j = 0; j < nv; j++) {
                        for (std::size_t i = 0; i < nu; i++) {
                            std::array<int, 3> c{};
                            c[a] = layer;
                            c[u] = static_cast<int>(i);
                            c[v] = static_cast<int>(j);
                            const char it = get(c);
                            c[a] += side;
                            face[j * nu + i] = it && !get(c) ? it : 0;
                        }
                    }
                    for (std::size_t j = 0; j < nv; j++) {
                        for (std::size_t i = 0; i < nu;) {
                            const char it = face[j * nu + i];
                            if (!it) {
                                i++;
                                continue;
                            }
                            std::size_t w = 1, h = 1;
                            while (i + w < nu && face[j * nu + i + w] == it) {
                                w++;
                            }
                            const auto same = [&](std::size_t row) {
                                return std::all_of(&face[row * nu + i], &face[row * nu + i] + w,
                                                   [it](char x) { return x == it; });
                            };
                            while (j + h < nv && same(j + h)) {
                                h++;
                            }
                            for (std::size_t y = j; y < j + h; y++) {
                                std::fill_n(&face[y * nu + i], w, char{0});
                            }
                            V3 p = at, right{}, up{};
                            p[a] += static_cast<float>(layer + (side > 0 ? 1 : 0)) * size;
                            p[u] += static_cast<float>(i) * size;
                            p[v] += static_cast<float>(j) * size;
                            right[u] = static_cast<float>(w) * size;
                            up[v] = static_cast<float>(h) * size;
                            if (side < 0) {
                                std::swap(right, up);
                            }
                            const auto [colour, glow] = inks[static_cast<std::size_t>(it) % inks.size()];
                            const float cu = (static_cast<float>(colour % 8) + 0.5f) / 8.0f;
                            const float cv = (static_cast<float>(colour / 8) + 0.5f) / 8.0f;
                            quads.push_back({p, right, up, cu, cv, cu, cv, kPalette, cell, glow, kind});
                            i += w;
                        }
                    }
                }
            }
        }
    }
    /// A picture `deep` cubes thick on its foot `at`, one name a cube and a space for air. `turn`:
    /// it faces +Z, +X, -Z, -X.
    void Sprite(const V3& at, float size, int deep, const std::vector<std::string_view>& rows,
                int turn = 0) {
        const int w = static_cast<int>(rows[0].size()), h = static_cast<int>(rows.size());
        const bool along_x = turn % 2 == 0;
        const std::array<int, 3> n{along_x ? w : deep, h, along_x ? deep : w};
        const V3 corner{at[0] - static_cast<float>(n[0]) * size * 0.5f, at[1],
                        at[2] - static_cast<float>(n[2]) * size * 0.5f};
        Cubes(corner, size, n, [&](int i, int j, int k) -> char {
            const int x = along_x ? i : k;
            const auto& row = rows[static_cast<std::size_t>(h - 1 - j)];
            const auto at_x = static_cast<std::size_t>(turn == 0 || turn == 3 ? x : w - 1 - x);
            return at_x >= row.size() || row[at_x] == ' ' ? char{0} : row[at_x];
        });
    }
    /// A ball of cubes; `ink(x, y, z)` from its middle, -1 to 1.
    template <typename F>
    void Ball(const V3& middle, float radius, float size, const F& ink, const V3& shape = {1, 1, 1}) {
        std::array<int, 3> n{};
        V3 corner{};
        for (std::size_t a = 0; a < 3; a++) {
            n[a] = std::max(1, static_cast<int>(std::lround(radius * shape[a] * 2.0f / size)));
            corner[a] = middle[a] - static_cast<float>(n[a]) * size * 0.5f;
        }
        const auto part = [&](int i, std::size_t a) {
            return (static_cast<float>(i) + 0.5f) / static_cast<float>(n[a]) * 2.0f - 1.0f;
        };
        Cubes(corner, size, n, [&](int i, int j, int k) -> char {
            const float x = part(i, 0), y = part(j, 1), z = part(k, 2);
            return x * x + y * y + z * z <= 1.0f ? ink(x, y, z) : char{0};
        });
    }
    /// A box from its foot's middle.
    void Block(float x, float y, float z, float w, float h, float d, TownTile tile, TownTile top,
               bool under = false) {
        Solid({x - w * 0.5f, y, z - d * 0.5f}, {x + w * 0.5f, y + h, z + d * 0.5f}, tile, top, under);
    }
    /// A flame of cubes on its foot, that lights what is around it: names 'y' and 'o'. `moves`: a
    /// kind of the scene's that flickers.
    void Fire(const V3& at, float size, uint8_t moves, const V3& light, float reach) {
        const uint8_t before = std::exchange(kind, moves);
        Cubes(at - V3{size * 2.5f, 0, size * 2.5f}, size, {5, 8, 5}, [](int i, int j, int k) -> char {
            const int out = std::max(std::abs(i - 2), std::abs(k - 2));
            if (out > (j < 4 ? 2 : j < 6 ? 1 : 0) || (out == 2 && (i + j * 3 + k * 5) % 3 == 0)) {
                return 0;
            }
            return j < 3 && out < 2 ? 'y' : 'o';
        });
        kind = before;
        Light(at + V3{0, size * 5.0f, 0}, light, reach);
    }
    void Ground(TownTile tile) {
        // fine where the shadows fall, coarse beyond
        const auto patch = [&](float x0, float z0, float x1, float z1, float fine) {
            quads.push_back({{x0, 0, z1}, {x1 - x0, 0, 0}, {0, 0, z0 - z1}, x0 / kTileM,
                             z0 / kTileM, x1 / kTileM, z1 / kTileM, tile, fine, 0.0f});
        };
        patch(-6, -46, 6, 16, 0.5f);
        patch(-30, -46, -6, 16, 1.5f);
        patch(6, -46, 30, 16, 1.5f);
        patch(-120, -120, 120, -46, 12.0f);
        patch(-120, 16, 120, 120, 26.0f);
        patch(-120, -46, -30, 16, 14.0f);
        patch(30, -46, 120, 16, 14.0f);
    }

    /// The share of the sky `from` sees, and of the sun.
    std::pair<float, float> See(const V3& from, const V3& n) const {
        static constexpr int kRays = 20;
        const V3 side = Unit(Cross(std::abs(n[1]) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0}, n));
        const V3 other = Cross(n, side);
        float open = 0.0f;
        for (int i = 0; i < kRays; i++) {
            const float r2 = (static_cast<float>(i) + 0.5f) / kRays;
            const float r = std::sqrt(r2), a = static_cast<float>(i) * 2.3999632f;
            const V3 d = side * (r * std::cos(a)) + other * (r * std::sin(a)) +
                         n * std::sqrt(1.0f - r2);
            if (d[1] < 0.0f) {
                open += 0.45f; // the ground, some of the light back
            } else {
                open += Blocked(from, d, 9.0f) ? 0.0f : 1.0f;
            }
        }
        float sun = 0.0f;
        const V3 to = Unit(look.sun);
        if (Dot(to, n) > 0.0f) {
            for (const float o : {-0.045f, -0.015f, 0.015f, 0.045f}) {
                sun += Blocked(from, Unit(to + V3{o, o * 0.6f, -o}), 80.0f) ? 0.0f : 0.25f;
            }
            sun *= Dot(to, n);
        }
        return {open / kRays, sun};
    }

    /// The light that comes to `in` on a side that looks along `n`.
    V3 Lit(const V3& in, const V3& n) const {
        const auto [open, sun] = See(in, n);
        const float up = 0.5f + 0.5f * n[1];
        const V3 sky = look.from_ground * (1.0f - up) + look.from_sky * up;
        V3 light = sky * (0.12f + 0.88f * open) + look.sunlight * sun;
        for (const Lamp& lamp : lamps) {
            const V3 to = lamp.at - in;
            const float d = std::sqrt(Dot(to, to));
            const float facing = Dot(to, n) / std::max(d, 0.01f);
            if (facing > 0.0f && d < lamp.reach * 6.0f && !Blocked(in, to * (1.0f / d), d)) {
                const float far = d / lamp.reach;
                light = light + lamp.light * (facing / (1.0f + far * far));
            }
        }
        return light;
    }

    TownMesh Bake() const {
        TownMesh m;
        for (const Quad& q : quads) {
            const V3 n = Unit(Cross(q.right, q.up));
            const float w = std::sqrt(Dot(q.right, q.right)), h = std::sqrt(Dot(q.up, q.up));
            const int nx = std::max(1, static_cast<int>(std::ceil(w / q.cell)));
            const int ny = std::max(1, static_cast<int>(std::ceil(h / q.cell)));
            const auto base = static_cast<uint32_t>(m.vertices.size());
            for (int j = 0; j <= ny; j++) {
                for (int i = 0; i <= nx; i++) {
                    const float s = static_cast<float>(i) / static_cast<float>(nx);
                    const float t = static_cast<float>(j) / static_cast<float>(ny);
                    const V3 p = q.at + q.right * s + q.up * t;
                    // lit a little inside its corners: those of two walls touch
                    const V3 in = q.at + q.right * std::clamp(s, 0.06f, 0.94f) +
                                  q.up * std::clamp(t, 0.04f, 0.96f) + n * 0.03f;
                    TownVertex v{p,
                                 {q.u0 + (q.u1 - q.u0) * s, q.v1 + (q.v0 - q.v1) * t,
                                  static_cast<float>(q.tile)},
                                 {}};
                    V3 light{q.glow, q.glow, q.glow};
                    if (q.glow <= 0.0f) {
                        light = Lit(in, n);
                    }
                    for (std::size_t c = 0; c < 3; c++) {
                        v.light[c] = static_cast<uint8_t>(
                            std::clamp(light[c] * 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
                    }
                    v.light[3] = q.kind;
                    m.vertices.push_back(v);
                }
            }
            for (int j = 0; j < ny; j++) {
                for (int i = 0; i < nx; i++) {
                    const uint32_t a = base + static_cast<uint32_t>(j * (nx + 1) + i), b = a + 1;
                    const uint32_t c = a + static_cast<uint32_t>(nx) + 1, d = c + 1;
                    for (const uint32_t k : {a, b, d, a, d, c}) {
                        m.indices.push_back(k);
                    }
                }
            }
        }
        return m;
    }

private:
    bool Blocked(const V3& from, const V3& d, float far_m) const {
        return std::any_of(boxes.begin(), boxes.end(), [&](const Box& b) {
            float t0 = 0.001f, t1 = far_m;
            for (std::size_t a = 0; a < 3; a++) {
                if (std::abs(d[a]) < 1e-6f) {
                    if (from[a] < b.lo[a] || from[a] > b.hi[a]) {
                        return false;
                    }
                    continue;
                }
                float n = (b.lo[a] - from[a]) / d[a], f = (b.hi[a] - from[a]) / d[a];
                if (n > f) {
                    std::swap(n, f);
                }
                t0 = std::max(t0, n);
                t1 = std::min(t1, f);
                if (t0 > t1) {
                    return false;
                }
            }
            return true;
        });
    }

    std::array<std::pair<int, float>, 128> inks{};
    SceneLook look;
    std::vector<Quad> quads;
    std::vector<Box> boxes;
    std::vector<Lamp> lamps;
};

constexpr int kN = kTownTileSize;

inline uint32_t Hash(int x, int y) {
    uint32_t n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return n ^ (n >> 16);
}

class Page {
public:
    Page(std::vector<uint8_t>& all, TownTile tile)
        : px(&all[static_cast<std::size_t>(static_cast<int>(tile) * kN * kN * 4)]) {}
    void Dot(int x, int y, Rgb c, int more = 0) {
        if (x < 0 || y < 0 || x >= kN || y >= kN) {
            return;
        }
        uint8_t* p = px + (y * kN + x) * 4;
        const auto part = [more](int v) { return static_cast<uint8_t>(std::clamp(v + more, 0, 255)); };
        p[0] = part(c.r);
        p[1] = part(c.g);
        p[2] = part(c.b);
        p[3] = 255;
    }
    void Box(int x, int y, int w, int h, Rgb c) {
        for (int j = y; j < y + h; j++) {
            for (int i = x; i < x + w; i++) {
                Dot(i, j, c);
            }
        }
    }
    void Framed(int x, int y, int w, int h, Rgb line, Rgb body, int t = 2) {
        Box(x, y, w, h, line);
        Box(x + t, y + t, w - 2 * t, h - 2 * t, body);
    }
    /// Boards 8 pixels high; joints and grain that tile.
    void Boards(Rgb body, Rgb dark) {
        for (int y = 0; y < kN; y++) {
            const int row = y / 8;
            const int tint = static_cast<int>(Hash(row, 7) % 23) - 11;
            const int joint = static_cast<int>(Hash(row, 3) % kN);
            for (int x = 0; x < kN; x++) {
                const bool gap = y % 8 == 7 || x == joint;
                const bool nail = y % 8 == 3 && ((x + kN - joint) % kN == 2 || (joint + kN - x) % kN == 2);
                const bool grain = Hash(x / 5, y) % 6 == 0;
                Dot(x, y, gap || nail ? dark : body, gap || nail ? 0 : tint - (grain ? 14 : 0));
            }
        }
    }
    void Write(int x, int y, std::string_view text, Rgb c) {
        static constexpr std::array<std::array<uint8_t, 7>, 26> kRows{{ // A to Z
            {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
            {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110},
            {0b01111, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b01111},
            {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110},
            {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111},
            {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000},
            {0b01111, 0b10000, 0b10000, 0b10011, 0b10001, 0b10001, 0b01111},
            {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
            {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
            {0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100},
            {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001},
            {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111},
            {0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001},
            {0b10001, 0b11001, 0b10101, 0b10101, 0b10011, 0b10001, 0b10001},
            {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
            {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000},
            {0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101},
            {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001},
            {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110},
            {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100},
            {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
            {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100},
            {0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001},
            {0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001},
            {0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100},
            {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111},
        }};
        for (const char letter : text) {
            if (letter < 'A' || letter > 'Z') {
                x += 7;
                continue;
            }
            const auto& rows = kRows[static_cast<std::size_t>(letter - 'A')];
            for (int j = 0; j < 7; j++) {
                for (int i = 0; i < 5; i++) {
                    if (rows[static_cast<std::size_t>(j)] >> (4 - i) & 1) {
                        Dot(x + i, y + j, c);
                    }
                }
            }
            x += 7;
        }
    }

private:
    uint8_t* px;
};

/// Clouds that tile: value noise of three sizes.
inline float Clouds(float x, float y) {
    float sum = 0.0f, part = 0.55f;
    for (int cells = 4; cells <= 16; cells *= 2) {
        const float fx = x / kN * static_cast<float>(cells);
        const float fy = y / kN * static_cast<float>(cells);
        const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
        const auto at = [&](int i, int j) {
            return static_cast<float>(Hash(i % cells + cells * 31, j % cells) % 1024) / 1023.0f;
        };
        const auto ease = [](float t) { return t * t * (3.0f - 2.0f * t); };
        const float tx = ease(fx - static_cast<float>(ix)), ty = ease(fy - static_cast<float>(iy));
        const float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * tx;
        const float b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * tx;
        sum += part * (a + (b - a) * ty);
        part *= 0.5f;
    }
    return std::clamp(sum / 0.9625f, 0.0f, 1.0f);
}


/// A scene's textures, with the fog's clouds and the cubes' colours in them.
inline std::vector<uint8_t> Pages(const std::vector<Rgb>& colours) {
    std::vector<uint8_t> all(static_cast<std::size_t>(kTownTextures * kN * kN) * 4, 255);
    Page noise(all, TownTile::Noise);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const int v = static_cast<int>(Clouds(static_cast<float>(x), static_cast<float>(y)) * 255.0f);
            noise.Dot(x, y, {v, v, v});
        }
    }
    Page palette(all, kPalette);
    for (std::size_t i = 0; i < std::min<std::size_t>(colours.size(), 64); i++) {
        palette.Box(static_cast<int>(i % 8) * 8, static_cast<int>(i / 8) * 8, 8, 8, colours[i]);
    }
    return all;
}

/// 0 to 1, always the same for `n`.
inline float Chance(int n, int m = 0) {
    return static_cast<float>(Hash(n, m) % 4096) / 4095.0f;
}

/// The baked shapes, and the sky: a box far around, its directions all the shader needs.
inline TownMesh Finish(const Builder& b, const SceneLook& look) {
    TownMesh m = b.Bake();
    constexpr float kR = 150.0f, kD = 2 * kR;
    const float low = look.below ? -130.0f : -20.0f, h = 130.0f - low;
    const auto quad = [&m](const V3& at, const V3& right, const V3& up) {
        const auto base = static_cast<uint32_t>(m.vertices.size());
        for (const auto& [s, t] : {std::pair{0.0f, 0.0f}, std::pair{1.0f, 0.0f},
                                   std::pair{0.0f, 1.0f}, std::pair{1.0f, 1.0f}}) {
            m.vertices.push_back({at + right * s + up * t,
                                  {s, t, static_cast<float>(TownTile::Sky)},
                                  {128, 128, 128, 0}});
        }
        for (const uint32_t k : {0u, 1u, 3u, 0u, 3u, 2u}) {
            m.indices.push_back(base + k);
        }
    };
    quad({-kR, low, -kR}, {kD, 0, 0}, {0, h, 0});
    quad({kR, low, kR}, {-kD, 0, 0}, {0, h, 0});
    quad({kR, low, -kR}, {0, 0, kD}, {0, h, 0});
    quad({-kR, low, kR}, {0, 0, -kD}, {0, h, 0});
    quad({-kR, 130.0f, -kR}, {kD, 0, 0}, {0, 0, kD});
    if (look.below) {
        quad({-kR, low, kR}, {kD, 0, 0}, {0, 0, -kD});
    }
    return m;
}

} // namespace FrameXr::Vis::Kit
