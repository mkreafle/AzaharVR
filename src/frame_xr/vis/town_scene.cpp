// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <cmath>
#include <string_view>

#include "frame_xr/vis/town_scene.h"

namespace FrameXr::Vis {

namespace {

using V3 = std::array<float, 3>;

V3 operator+(const V3& a, const V3& b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
V3 operator-(const V3& a, const V3& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
V3 operator*(const V3& a, float s) {
    return {a[0] * s, a[1] * s, a[2] * s};
}
float Dot(const V3& a, const V3& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
V3 Cross(const V3& a, const V3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
V3 Unit(const V3& a) {
    return a * (1.0f / std::max(std::sqrt(Dot(a, a)), 1e-6f));
}

constexpr float kTexels = 20.0f; ///< of a wall's texture, to a metre
constexpr float kTileM = static_cast<float>(kTownTileSize) / kTexels;

class Builder {
public:
    struct Box {
        V3 lo, hi;
    };
    struct Quad {
        V3 at, right, up; ///< a corner and the two sides; it faces Cross(right, up)
        float u0, v0, u1, v1;
        TownTile tile;
        float cell; ///< metres between the corners that are lit
        float glow; ///< a light of its own
    };

    /// `right` x `up` faces the viewer. The texture `u0`.. from its left top.
    void Picture(const V3& at, const V3& right, const V3& up, TownTile tile, float u0, float v0,
                 float u1, float v1, float glow = 0.0f) {
        quads.push_back({at, right, up, u0, v0, u1, v1, tile, 0.8f, glow});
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
            quads.push_back({at, right, up, 0.0f, 0.0f, w / kTileM, h / kTileM, t, 0.8f, 0.0f});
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
    void Ground() {
        // fine where the shadows fall, coarse beyond
        const auto patch = [&](float x0, float z0, float x1, float z1, float cell) {
            quads.push_back({{x0, 0, z1}, {x1 - x0, 0, 0}, {0, 0, z0 - z1}, x0 / kTileM,
                             z0 / kTileM, x1 / kTileM, z1 / kTileM, TownTile::Sand, cell, 0.0f});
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
        const V3 to = Unit(kTownSun);
        if (Dot(to, n) > 0.0f) {
            for (const float o : {-0.045f, -0.015f, 0.015f, 0.045f}) {
                sun += Blocked(from, Unit(to + V3{o, o * 0.6f, -o}), 80.0f) ? 0.0f : 0.25f;
            }
            sun *= Dot(to, n);
        }
        return {open / kRays, sun};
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
                        const auto [open, sun] = See(in, n);
                        const float up = 0.5f + 0.5f * n[1];
                        const V3 sky = V3{0.46f, 0.31f, 0.33f} * (1.0f - up) +
                                       V3{0.60f, 0.52f, 0.72f} * up;
                        light = sky * (0.12f + 0.88f * open) + V3{1.75f, 0.98f, 0.50f} * sun;
                    }
                    for (std::size_t c = 0; c < 3; c++) {
                        v.light[c] = static_cast<uint8_t>(
                            std::clamp(light[c] * 0.5f, 0.0f, 1.0f) * 255.0f + 0.5f);
                    }
                    v.light[3] = q.glow > 0.0f ? 255 : 0;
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

    std::vector<Quad> quads;
    std::vector<Box> boxes;
};

/// One side of the street: `s` is -1 for the left. Fronts face the street, at |x| = kFront.
constexpr float kFront = 5.0f;

struct Side {
    Builder& b;
    float s;

    /// A part of the front plane: `z` its end nearest the player, `w` along the street away from
    /// them, `out` metres into the street.
    void Front(float z, float y, float w, float h, float out, TownTile tile, float u0, float v0,
               float u1, float v1, float glow = 0.0f) const {
        const float x = s * (kFront - out);
        if (s < 0) { // seen from the street, its left end is the one nearer the player
            b.Picture({x, y, z}, {0, 0, -w}, {0, h, 0}, tile, u0, v0, u1, v1, glow);
        } else {
            b.Picture({x, y, z - w}, {0, 0, w}, {0, h, 0}, tile, u0, v0, u1, v1, glow);
        }
    }
    void Whole(float z, float y, float w, float h, float out, TownTile tile,
               float glow = 0.0f) const {
        Front(z, y, w, h, out, tile, 0, 0, 1, 1, glow);
    }
    void Box(float x0, float x1, float y0, float y1, float z, float w, TownTile tile, TownTile top,
             bool under = false) const {
        const float a = s * x0, c = s * x1;
        b.Solid({std::min(a, c), y0, z - w}, {std::max(a, c), y1, z}, tile, top, under);
    }
    void Sign(float z, float y, float w, int n) const {
        const float h = w * 0.25f;
        Box(kFront - 0.16f, kFront - 0.06f, y - 0.08f, y + h + 0.08f, z + 0.08f, w + 0.16f,
            TownTile::DarkWood, TownTile::DarkWood, true);
        const float v = static_cast<float>(n % 4) * 0.25f;
        Front(z, y, w, h, 0.18f, n < 4 ? TownTile::SignsA : TownTile::SignsB, 0, v, 1, v + 0.25f);
    }
    /// The same sign small, across the boardwalk under its roof: read from down the street.
    void HangingSign(float z, int n) const {
        const float x0 = std::min(s * (kFront - 0.2f), s * (kFront - 1.4f));
        const float v = static_cast<float>(n % 4) * 0.25f;
        const TownTile tile = n < 4 ? TownTile::SignsA : TownTile::SignsB;
        b.Solid({x0, 2.26f, z - 0.05f}, {x0 + 1.2f, 2.58f, z}, TownTile::DarkWood,
                TownTile::DarkWood, true);
        b.Picture({x0, 2.26f, z + 0.01f}, {1.2f, 0, 0}, {0, 0.32f, 0}, tile, 0, v, 1, v + 0.25f);
        b.Picture({x0 + 1.2f, 2.26f, z - 0.06f}, {-1.2f, 0, 0}, {0, 0.32f, 0}, tile, 0, v, 1,
                  v + 0.25f);
    }
    /// A house with its tall false front, a boardwalk and a roof over it on posts.
    void House(float z, float w, float wall, float front, float deep, TownTile tile) const {
        Box(kFront, kFront + deep, 0, wall, z, w, tile, TownTile::Shingle);
        Box(kFront - 0.06f, kFront + 0.2f, wall - 0.05f, front, z + 0.1f, w + 0.2f, tile,
            TownTile::DarkWood);
        Box(kFront - 0.2f, kFront + 0.25f, front, front + 0.18f, z + 0.2f, w + 0.4f,
            TownTile::DarkWood, TownTile::DarkWood, true);
        Box(kFront - 1.7f, kFront, 0, 0.22f, z, w, TownTile::DarkWood, TownTile::Plank);
        Box(kFront - 1.9f, kFront, 2.75f, 2.9f, z + 0.1f, w + 0.2f, TownTile::DarkWood,
            TownTile::Shingle, true);
        const int posts = std::max(2, static_cast<int>(w / 2.6f) + 1);
        for (int i = 0; i < posts; i++) {
            const float at = z - 0.1f - (w - 0.32f) * static_cast<float>(i) / static_cast<float>(posts - 1);
            Box(kFront - 1.66f, kFront - 1.52f, 0.22f, 2.75f, at, 0.14f, TownTile::DarkWood,
                TownTile::DarkWood);
        }
    }
};

void Barrel(Builder& b, float x, float z, float y = 0.0f) {
    // eight sides
    constexpr float kR = 0.33f, kH = 0.95f;
    for (int i = 0; i < 8; i++) {
        const float a0 = static_cast<float>(i) * 0.7853982f, a1 = a0 + 0.7853982f;
        const V3 p{x + std::sin(a0) * kR, y, z + std::cos(a0) * kR};
        const V3 q{x + std::sin(a1) * kR, y, z + std::cos(a1) * kR};
        b.Picture(p, q - p, {0, kH, 0}, TownTile::Barrel, static_cast<float>(i) / 8, 0,
                  static_cast<float>(i + 1) / 8, 1);
    }
    b.Solid({x - 0.23f, y + kH - 0.06f, z - 0.23f}, {x + 0.23f, y + kH - 0.02f, z + 0.23f},
            TownTile::DarkWood, TownTile::DarkWood);
}

void Cactus(Builder& b, float x, float z, float h) {
    // Two boxes across each other make a limb round enough; the arms go out both ways, so some show
    // from every side.
    const auto limb = [&](float ax, float y0, float az, float y1, float r) {
        for (const float n : {1.0f, 0.62f}) {
            const float rx = r * n, rz = r * (1.62f - n);
            const float in = n < 1.0f ? 0.03f : 0.0f; // their ends not at the same height
            b.Solid({x + ax - rx, y0 - in, z + az - rz}, {x + ax + rx, y1 - in, z + az + rz}, TownTile::Cactus,
                    TownTile::Cactus, true);
        }
    };
    const auto arm = [&](float dx, float dz, float at, float top) {
        const float r = 0.12f, out = 0.6f, from = 0.13f; // from inside the middle one
        const auto low = [&](float d) { return d == 0.0f ? -r : std::min(d * from, d * out); };
        const auto high = [&](float d) { return d == 0.0f ? r : std::max(d * from, d * out); };
        const float x0 = low(dx), x1 = high(dx), z0 = low(dz), z1 = high(dz);
        b.Solid({x + x0, at, z + z0}, {x + x1, at + 0.24f, z + z1}, TownTile::Cactus, TownTile::Cactus,
                true);
        limb(dx * out, at + 0.2f, dz * out, top, 0.15f);
    };
    limb(0, 0, 0, h, 0.23f);
    arm(-1, 0, h * 0.42f, h * 0.76f);
    arm(1, 0, h * 0.55f, h * 0.9f);
    arm(0, 1, h * 0.36f, h * 0.68f);
    arm(0, -1, h * 0.5f, h * 0.82f);
}

void Fence(Builder& b, float x0, float z0, float x1, float z1) {
    const float len = std::hypot(x1 - x0, z1 - z0);
    const int n = std::max(1, static_cast<int>(len / 1.8f));
    for (int i = 0; i <= n; i++) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        const float x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        b.Solid({x - 0.07f, 0, z - 0.07f}, {x + 0.07f, 1.15f, z + 0.07f}, TownTile::DarkWood,
                TownTile::DarkWood);
    }
    for (const float y : {0.45f, 0.88f}) {
        b.Solid({std::min(x0, x1) - 0.03f, y, std::min(z0, z1) - 0.03f},
                {std::max(x0, x1) + 0.03f, y + 0.12f, std::max(z0, z1) + 0.03f}, TownTile::Plank,
                TownTile::Plank, true);
    }
}

void Lamp(const Side& s, float z) {
    s.Box(kFront - 1.72f, kFront - 1.46f, 2.32f, 2.36f, z + 0.13f, 0.26f, TownTile::DarkWood,
          TownTile::DarkWood, true);
    s.Box(kFront - 1.72f, kFront - 1.46f, 2.66f, 2.72f, z + 0.13f, 0.26f, TownTile::DarkWood,
          TownTile::DarkWood, true);
    const float x = s.s * (kFront - 1.59f);
    for (int i = 0; i < 4; i++) {
        const float a = static_cast<float>(i) * 1.5707963f;
        const V3 n{std::sin(a), 0, std::cos(a)}, r{std::cos(a), 0, -std::sin(a)};
        s.b.Picture(V3{x, 2.36f, z} + n * 0.1f - r * 0.1f, r * 0.2f, {0, 0.3f, 0}, TownTile::Window,
                    0.6f, 0.6f, 0.85f, 0.85f, 1.5f);
    }
}

void Hitching(const Side& s, float z, float w) {
    for (const float at : {z, z - w}) {
        s.Box(kFront - 2.5f, kFront - 2.38f, 0, 1.0f, at, 0.12f, TownTile::DarkWood,
              TownTile::DarkWood);
    }
    // the rail wider than the posts, or their sides fight for the same place
    s.Box(kFront - 2.53f, kFront - 2.35f, 0.86f, 0.98f, z + 0.15f, w + 0.4f, TownTile::Plank,
          TownTile::Plank, true);
}

void WaterTower(Builder& b, float x, float z) {
    for (const float i : {-1.1f, 1.1f}) {
        for (const float j : {-1.1f, 1.1f}) {
            b.Solid({x + i - 0.12f, 0, z + j - 0.12f}, {x + i + 0.12f, 4.6f, z + j + 0.12f},
                    TownTile::DarkWood, TownTile::DarkWood);
        }
        b.Solid({x - 1.2f, 2.2f, z + i - 0.07f}, {x + 1.2f, 2.36f, z + i + 0.07f},
                TownTile::DarkWood, TownTile::DarkWood, true);
        b.Solid({x + i - 0.07f, 2.18f, z - 1.2f}, {x + i + 0.07f, 2.34f, z + 1.2f},
                TownTile::DarkWood, TownTile::DarkWood, true);
    }
    b.Solid({x - 1.7f, 4.6f, z - 1.7f}, {x + 1.7f, 4.8f, z + 1.7f}, TownTile::DarkWood,
            TownTile::DarkWood, true);
    b.Solid({x - 1.45f, 4.8f, z - 1.45f}, {x + 1.45f, 7.4f, z + 1.45f}, TownTile::Plank,
            TownTile::Shingle);
    b.Solid({x - 1.5f, 5.3f, z - 1.5f}, {x + 1.5f, 5.42f, z + 1.5f}, TownTile::DarkWood,
            TownTile::DarkWood, true);
    b.Solid({x - 1.5f, 6.7f, z - 1.5f}, {x + 1.5f, 6.82f, z + 1.5f}, TownTile::DarkWood,
            TownTile::DarkWood, true);
    for (int i = 0; i < 4; i++) { // the roof, in steps
        const float r = 1.75f - 0.42f * static_cast<float>(i);
        const float y = 7.4f + 0.3f * static_cast<float>(i);
        b.Solid({x - r, y, z - r}, {x + r, y + 0.3f, z + r}, TownTile::RedPlank, TownTile::RedPlank,
                true);
    }
}

void Church(Builder& b, float x, float z) {
    b.Solid({x - 3.2f, 0, z - 9}, {x + 3.2f, 4.6f, z}, TownTile::PalePlank, TownTile::Shingle);
    for (int i = 0; i < 6; i++) {
        const float r = 3.5f - 0.58f * static_cast<float>(i);
        const float y = 4.6f + 0.45f * static_cast<float>(i);
        b.Solid({x - r, y, z - 9.2f}, {x + r, y + 0.45f, z + 0.2f}, TownTile::PalePlank,
                TownTile::Shingle, true);
    }
    b.Solid({x - 1.1f, 0, z - 0.4f}, {x + 1.1f, 9.4f, z + 1.6f}, TownTile::PalePlank,
            TownTile::Shingle);
    for (int i = 0; i < 6; i++) {
        const float r = 1.25f - 0.21f * static_cast<float>(i);
        const float y = 9.4f + 0.62f * static_cast<float>(i);
        b.Solid({x - r, y, z + 0.6f - r}, {x + r, y + 0.62f, z + 0.6f + r}, TownTile::RedPlank,
                TownTile::RedPlank, true);
    }
    b.Solid({x - 0.06f, 13.1f, z + 0.54f}, {x + 0.06f, 14.4f, z + 0.66f}, TownTile::DarkWood,
            TownTile::DarkWood);
    b.Solid({x - 0.4f, 13.8f, z + 0.52f}, {x + 0.4f, 13.92f, z + 0.68f}, TownTile::DarkWood,
            TownTile::DarkWood, true);
    b.Whole({x - 0.65f, 0, z + 1.63f}, {1.3f, 0, 0}, {0, 2.4f, 0}, TownTile::Door);
    b.Whole({x - 0.5f, 6.6f, z + 1.63f}, {1.0f, 0, 0}, {0, 1.6f, 0}, TownTile::Window, 1.3f);
}

// ---- The textures ----

struct Rgb {
    int r, g, b;
};
constexpr Rgb kPlank{188, 116, 60}, kPlankDark{140, 80, 36}, kInk{52, 28, 20},
    kRedPlank{172, 68, 44}, kRedDark{120, 40, 28}, kCream{252, 224, 168}, kGlow{252, 184, 64},
    kDust{216, 160, 96}, kDustDark{186, 132, 76}, kDustLight{238, 190, 126}, kCactus{56, 136, 64},
    kCactusDark{24, 80, 48}, kCactusLight{128, 188, 88}, kIron{104, 104, 120},
    kIronLight{176, 176, 192}, kPale{214, 206, 190}, kPaleDark{158, 148, 140};

constexpr int kN = kTownTileSize;

uint32_t Hash(int x, int y) {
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
        static constexpr std::string_view kLetters = "ABEHIJKLNORST";
        static constexpr std::array<std::array<uint8_t, 7>, 13> kRows{{
            {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
            {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110},
            {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111},
            {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
            {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
            {0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100},
            {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001},
            {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111},
            {0b10001, 0b11001, 0b10101, 0b10101, 0b10011, 0b10001, 0b10001},
            {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
            {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001},
            {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110},
            {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100},
        }};
        for (const char letter : text) {
            const auto& rows = kRows[kLetters.find(letter)];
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
float Clouds(int x, int y) {
    float sum = 0.0f, part = 0.55f;
    for (int cells = 4; cells <= 16; cells *= 2) {
        const float fx = static_cast<float>(x) / kN * static_cast<float>(cells);
        const float fy = static_cast<float>(y) / kN * static_cast<float>(cells);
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

} // namespace

TownMesh MakeTown() {
    Builder b;
    b.Ground();
    const Side left{b, -1.0f}, right{b, 1.0f};
    // The left side: the saloon, the store, the hotel.
    left.House(-2.5f, 9.0f, 5.6f, 7.0f, 8, TownTile::RedPlank);
    left.Sign(-4.4f, 5.2f, 5.2f, 0);
    left.Whole(-6.0f, 0.22f, 2.0f, 2.25f, 0.03f, TownTile::SwingDoor);
    for (const float z : {-3.5f, -9.4f}) {
        left.Whole(z, 0.95f, 1.6f, 1.45f, 0.03f, TownTile::Window, 1.25f);
    }
    for (const float z : {-3.2f, -6.3f, -9.4f}) {
        left.Whole(z, 3.35f, 1.5f, 1.55f, 0.09f, TownTile::Window, 1.25f);
    }
    Lamp(left, -4.6f);
    Lamp(left, -9.2f);
    left.House(-13.5f, 6.5f, 3.6f, 4.9f, 7, TownTile::PalePlank);
    left.Sign(-14.6f, 3.6f, 4.2f, 2);
    left.Whole(-16.1f, 0.22f, 1.2f, 2.2f, 0.03f, TownTile::Door);
    left.Whole(-14.0f, 0.9f, 1.6f, 1.4f, 0.03f, TownTile::Window, 1.1f);
    left.Whole(-17.9f, 0.9f, 1.6f, 1.4f, 0.03f, TownTile::Window, 1.1f);
    left.House(-21.5f, 8.0f, 6.0f, 7.2f, 8, TownTile::Plank);
    left.Sign(-23.2f, 5.6f, 4.6f, 3);
    left.Whole(-24.9f, 0.22f, 1.2f, 2.2f, 0.03f, TownTile::Door);
    for (const float z : {-22.1f, -25.0f, -27.4f}) {
        left.Whole(z, 3.4f, 1.3f, 1.5f, 0.09f, TownTile::Window, 1.1f);
    }
    // The right side: the jail, the water tower, the bank, the stable.
    right.House(-3.0f, 7.0f, 3.5f, 4.7f, 7, TownTile::Plank);
    right.Sign(-4.5f, 3.45f, 4.0f, 1);
    right.Whole(-7.4f, 0.22f, 1.2f, 2.2f, 0.03f, TownTile::Door);
    right.Whole(-3.9f, 1.0f, 1.7f, 1.3f, 0.03f, TownTile::Bars);
    Lamp(right, -6.2f);
    WaterTower(b, 7.6f, -13.1f);
    right.House(-16.5f, 7.0f, 4.6f, 6.0f, 8, TownTile::PalePlank);
    right.Sign(-17.8f, 4.6f, 4.4f, 4);
    right.Whole(-19.4f, 0.22f, 1.2f, 2.2f, 0.03f, TownTile::Door);
    right.Whole(-17.1f, 0.9f, 1.5f, 1.4f, 0.03f, TownTile::Bars);
    right.Whole(-21.3f, 0.9f, 1.5f, 1.4f, 0.03f, TownTile::Bars);
    right.House(-25.5f, 9.0f, 4.4f, 5.8f, 9, TownTile::RedPlank);
    right.Sign(-27.5f, 4.4f, 4.6f, 5);
    for (const auto& [z, n] : {std::pair{-2.9f, 0}, std::pair{-13.9f, 2}, std::pair{-21.9f, 3}}) {
        left.HangingSign(z, n);
    }
    for (const auto& [z, n] : {std::pair{-3.4f, 1}, std::pair{-16.9f, 4}, std::pair{-25.9f, 5}}) {
        right.HangingSign(z, n);
    }
    // Behind the player.
    left.House(11.5f, 7.0f, 3.8f, 5.0f, 7, TownTile::Plank);
    left.Whole(9.0f, 0.22f, 1.2f, 2.2f, 0.03f, TownTile::Door);
    left.Whole(11.0f, 0.9f, 1.5f, 1.4f, 0.03f, TownTile::Window, 1.1f);
    right.House(9.5f, 6.0f, 4.4f, 5.6f, 7, TownTile::RedPlank);
    right.Whole(7.2f, 0.22f, 1.2f, 2.2f, 0.03f, TownTile::Door);
    right.Whole(5.6f, 0.9f, 1.5f, 1.4f, 0.03f, TownTile::Window, 1.1f);
    // In the street.
    Church(b, -1.5f, -42.0f);
    Hitching(left, -5.0f, 3.0f);
    Hitching(left, -15.0f, 2.6f);
    Hitching(right, -4.6f, 2.8f);
    Barrel(b, -3.6f, -10.3f, 0.22f);
    Barrel(b, -2.8f, -11.3f);
    Barrel(b, -3.5f, -11.9f);
    Barrel(b, 3.7f, -9.4f, 0.22f);
    Barrel(b, 4.6f, -10.9f);
    Barrel(b, 5.3f, -11.4f);
    b.Solid({3.7f, 0, -12.4f}, {4.7f, 0.9f, -11.45f}, TownTile::Plank, TownTile::Plank);
    b.Solid({4.0f, 0.9f, -12.2f}, {4.65f, 1.5f, -11.6f}, TownTile::Plank, TownTile::Plank);
    Fence(b, 4.6f, -15.4f, 10.5f, -15.4f);
    Fence(b, -11.0f, -1.2f, -4.8f, -1.2f);
    Cactus(b, 8.6f, -1.2f, 3.0f);
    Cactus(b, 5.6f, 0.4f, 2.1f);
    Cactus(b, -6.6f, 0.9f, 2.6f);
    Cactus(b, 14.5f, -14.0f, 3.4f);
    Cactus(b, -9.0f, -34.5f, 3.6f);
    Cactus(b, 8.0f, -41.0f, 3.2f);
    Cactus(b, -15.0f, -44.0f, 4.0f);
    // Table mountains on the horizon.
    for (const auto& [x, z, w, h] :
         {std::array{-62.0f, -92.0f, 34.0f, 17.0f}, std::array{-44.0f, -100.0f, 20.0f, 11.0f},
          std::array{30.0f, -98.0f, 40.0f, 14.0f}, std::array{52.0f, -90.0f, 22.0f, 23.0f},
          std::array{92.0f, -10.0f, 20.0f, 16.0f}, std::array{-95.0f, 20.0f, 24.0f, 13.0f},
          std::array{20.0f, 98.0f, 44.0f, 15.0f}, std::array{-40.0f, 94.0f, 26.0f, 21.0f}}) {
        for (int i = 0; i < 3; i++) {
            const float r = w * (0.5f - 0.07f * static_cast<float>(i));
            const float y = h * static_cast<float>(i) / 3.0f;
            b.Solid({x - r, y, z - r * 0.5f}, {x + r, y + h / 3.0f, z + r * 0.5f},
                    TownTile::RedPlank, TownTile::Sand, false, false);
        }
    }
    TownMesh m = b.Bake();
    // The sky: a box far around, its directions all the shader needs.
    const auto quad = [&m](const V3& at, const V3& right_side, const V3& up, float tile, float v,
                           float w) {
        const auto base = static_cast<uint32_t>(m.vertices.size());
        for (const auto& [s, t] : {std::pair{0.0f, 0.0f}, std::pair{1.0f, 0.0f},
                                   std::pair{0.0f, 1.0f}, std::pair{1.0f, 1.0f}}) {
            m.vertices.push_back(
                {at + right_side * s + up * t, {s * w, v + t * w, tile}, {128, 128, 128, 255}});
        }
        for (const uint32_t k : {0u, 1u, 3u, 0u, 3u, 2u}) {
            m.indices.push_back(base + k);
        }
    };
    constexpr float kR = 150.0f, kD = 2 * kR;
    constexpr auto kSky = static_cast<float>(TownTile::Sky);
    quad({-kR, -20, -kR}, {kD, 0, 0}, {0, kR, 0}, kSky, 0, 1);
    quad({kR, -20, kR}, {-kD, 0, 0}, {0, kR, 0}, kSky, 0, 1);
    quad({kR, -20, -kR}, {0, 0, kD}, {0, kR, 0}, kSky, 0, 1);
    quad({-kR, -20, kR}, {0, 0, -kD}, {0, kR, 0}, kSky, 0, 1);
    quad({-kR, kR - 20, -kR}, {kD, 0, 0}, {0, 0, kD}, kSky, 0, 1);
    m.solid = static_cast<uint32_t>(m.indices.size());
    // The fog's sheets, lowest first; their texture the fog's clouds.
    for (const float y : {0.18f, 0.38f, 0.62f}) {
        quad({-26, y, 16}, {52, 0, 0}, {0, 0, -52}, static_cast<float>(TownTile::Noise), y * 3.7f, 6);
    }
    return m;
}

std::vector<uint8_t> TownTextures() {
    std::vector<uint8_t> all(static_cast<std::size_t>(kTownTextures * kN * kN) * 4, 255);
    Page(all, TownTile::Plank).Boards(kPlank, kPlankDark);
    Page(all, TownTile::RedPlank).Boards(kRedPlank, kRedDark);
    Page(all, TownTile::PalePlank).Boards(kPale, kPaleDark);
    Page(all, TownTile::DarkWood).Boards({122, 74, 42}, {76, 42, 26});
    Page sand(all, TownTile::Sand), shingle(all, TownTile::Shingle), noise(all, TownTile::Noise);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const float c = Clouds(x, y);
            const uint32_t h = Hash(x, y) % 40;
            sand.Dot(x, y, h == 0 ? kDustDark : h == 1 ? kDustLight : kDust,
                     static_cast<int>(c * 5.0f) * 7 - 16);
            const int row = y / 8, along = (x + row % 2 * 4) % 8;
            const bool gap = y % 8 == 7 || along == 7;
            shingle.Dot(x, y, gap ? Rgb{58, 38, 40} : Rgb{118, 78, 70},
                        gap ? 0 : static_cast<int>(Hash((x + row % 2 * 4) / 8 % 8, row) % 30) - 15);
            const int v = static_cast<int>(c * 255.0f);
            noise.Dot(x, y, {v, v, v});
        }
    }
    Page window(all, TownTile::Window);
    window.Framed(0, 0, kN, kN, kInk, kPlankDark, 3);
    window.Framed(5, 5, 54, 54, kInk, kGlow, 2);
    window.Box(7, 7, 24, 24, kCream);
    window.Box(30, 5, 4, 54, kInk);
    window.Box(5, 30, 54, 4, kInk);
    Page bars(all, TownTile::Bars);
    bars.Framed(0, 0, kN, kN, kInk, kPlankDark, 3);
    bars.Box(6, 6, 52, 52, {34, 22, 26});
    for (int x = 10; x < 56; x += 10) {
        bars.Box(x, 6, 4, 52, kIron);
        bars.Box(x, 6, 1, 52, kIronLight);
    }
    Page swing(all, TownTile::SwingDoor);
    swing.Framed(0, 0, kN, kN, kInk, kGlow, 3);
    swing.Box(4, 40, 56, 21, {214, 140, 52});
    for (const int x : {4, 33}) {
        swing.Framed(x, 16, 27, 34, kInk, kPlank);
        for (int y = 21; y < 46; y += 5) {
            swing.Box(x + 5, y, 17, 2, kPlankDark);
        }
    }
    Page door(all, TownTile::Door);
    door.Framed(0, 0, kN, kN, kInk, kPlankDark, 3);
    door.Framed(8, 6, 48, 22, kInk, kPlank);
    door.Framed(8, 33, 48, 26, kInk, kPlank);
    door.Box(50, 29, 6, 4, kGlow);
    const std::array<std::string_view, 6> kSigns{"SALOON", "JAIL", "STORE", "HOTEL", "BANK",
                                                 "STABLE"};
    for (std::size_t i = 0; i < 8; i++) {
        Page page(all, i < 4 ? TownTile::SignsA : TownTile::SignsB);
        const int y = static_cast<int>(i % 4) * 16;
        page.Framed(0, y, kN, 16, kInk, kCream, 1);
        if (i < kSigns.size()) {
            const int w = static_cast<int>(kSigns[i].size()) * 7 - 2;
            page.Write((kN - w) / 2, y + 5, kSigns[i], kRedDark);
        }
    }
    Page barrel(all, TownTile::Barrel), cactus(all, TownTile::Cactus);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const bool hoop = (y > 10 && y < 16) || (y > 47 && y < 53);
            barrel.Dot(x, y, hoop ? kIron : x % 8 == 0 ? kInk : x % 8 < 4 ? kPlank : kPlankDark);
            const int rib = x % 8;
            cactus.Dot(x, y, rib == 0 ? kCactusDark : rib == 4 ? kCactusLight : kCactus);
        }
    }
    return all;
}

} // namespace FrameXr::Vis
