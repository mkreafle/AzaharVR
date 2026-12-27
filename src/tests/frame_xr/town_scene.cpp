// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// AzaharVR lightgun: the 3D Play Space's shapes and textures (vis/town_scene.h)

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "frame_xr/vis/play_space.h"
#include "frame_xr/vis/scene_3d.h"

using namespace FrameXr::Vis;

namespace {
PlaySpace Any() {
    return GENERATE(PlaySpace::DuckHunt, PlaySpace::OldWest, PlaySpace::FutureWar, PlaySpace::Space,
                    PlaySpace::City, PlaySpace::Zombies, PlaySpace::Fair, PlaySpace::Lobby,
                    PlaySpace::Hangar, PlaySpace::Concert, PlaySpace::Jungle);
}
} // namespace

TEST_CASE("3D play space: a whole mesh the headset can draw", "[frame_xr][town]") {
    const PlaySpace space = Any();
    INFO("scene " << static_cast<int>(space));
    const TownMesh m = Make3dScene(space).mesh;
    REQUIRE(m.vertices.size() > 1000);
    CHECK(m.indices.size() / 3 < 120'000); // twice a refresh
    REQUIRE(m.indices.size() % 3 == 0);
    CHECK(*std::max_element(m.indices.begin(), m.indices.end()) < m.vertices.size());
    bool numbers = true, tiles = true;
    for (const TownVertex& v : m.vertices) {
        for (const float f : v.at) {
            numbers = numbers && std::isfinite(f) && std::abs(f) <= 320.0f;
        }
        const float w = v.uvw[2];
        tiles = tiles && w == std::floor(w) && w >= 0.0f && w < static_cast<float>(TownTile::Count) &&
                w != static_cast<float>(TownTile::Noise);
    }
    CHECK(numbers);
    CHECK(tiles);
}

TEST_CASE("3D play space: nothing stands where the player and the screen are", "[frame_xr][town]") {
    const PlaySpace space = Any();
    INFO("scene " << static_cast<int>(space));
    const TownMesh m = Make3dScene(space).mesh;
    // (a roof high over them may)
    for (std::uint32_t i = 0; i < m.indices.size(); i++) {
        const auto& p = m.vertices[m.indices[i]].at;
        if (p[1] > 0.011f && p[1] < 5.7f && std::abs(p[0]) < 2.0f && p[2] < 2.0f && p[2] > -25.0f) {
            FAIL("at " << p[0] << ", " << p[1] << ", " << p[2]);
        }
    }
}

TEST_CASE("3D play space: the sun lights the right side, and the houses shade", "[frame_xr][town]") {
    const TownMesh m = MakeTown().mesh;
    // The jail's front looks into the sun, the saloon's away from it. Whole triangles of the wall:
    // a corner may belong to a side the sun does reach.
    int jail = 0, saloon = 0, darkest = 255, brightest = 0;
    for (std::uint32_t i = 0; i < m.indices.size(); i += 3) {
        const auto all = [&](auto&& fits) {
            return fits(m.vertices[m.indices[i]]) && fits(m.vertices[m.indices[i + 1]]) &&
                   fits(m.vertices[m.indices[i + 2]]);
        };
        const TownVertex& v = m.vertices[m.indices[i]];
        const int light = v.light[0];
        const auto tile = static_cast<TownTile>(static_cast<int>(v.uvw[2]));
        if (tile == TownTile::Plank && all([](const TownVertex& c) {
                return std::abs(c.at[0] - 4.94f) < 0.01f && c.at[2] > -10.2f;
            })) {
            jail = std::max(jail, light);
        }
        if (tile == TownTile::RedPlank && all([](const TownVertex& c) {
                return std::abs(c.at[0] + 4.94f) < 0.01f && c.at[2] > -12.0f;
            })) {
            saloon = std::max(saloon, light);
        }
        if (tile == TownTile::Sand && std::abs(v.at[0]) <= 6.0f) {
            darkest = std::min(darkest, light);
            brightest = std::max(brightest, light);
        }
    }
    CHECK(jail > 0);
    CHECK(saloon > 0);
    CHECK(jail > saloon * 3 / 2);
    CHECK(brightest > darkest * 3 / 2);
}

TEST_CASE("3D play space: textures of the size the headset is told", "[frame_xr][town]") {
    const Scene3d scene = Make3dScene(Any());
    const auto& t = scene.textures;
    const int kTownTileSize = scene.tile_size;
    CHECK(t.size() == static_cast<std::size_t>(kTownTextures) * kTownTileSize * kTownTileSize * 4);
    // The fog's clouds go on over the edge: as smooth there as inside.
    const auto fog = [&](int x, int y) {
        return static_cast<int>(t[static_cast<std::size_t>(
            ((static_cast<int>(TownTile::Noise) * kTownTileSize + y) * kTownTileSize + x) * 4)]);
    };
    int inside = 0, edge = 0;
    for (int y = 0; y < kTownTileSize; y++) {
        for (int x = 1; x < kTownTileSize; x++) {
            inside = std::max(inside, std::abs(fog(x, y) - fog(x - 1, y)));
        }
        edge = std::max(edge, std::abs(fog(0, y) - fog(kTownTileSize - 1, y)));
    }
    CHECK(edge <= inside);
}

TEST_CASE("3D play space: no two sides fight for the same place", "[frame_xr][town]") {
    const PlaySpace space = Any();
    INFO("scene " << static_cast<int>(space));
    const TownMesh m = Make3dScene(space).mesh;
    // Sides along the axes that face the same way, by their plane to 4 mm
    struct Side {
        float u0, u1, v0, v1, at;
        const TownVertex* plain; ///< its one colour, or null
        std::uint32_t first;      ///< of its six indices
    };
    std::map<std::tuple<int, bool, int, int>, std::vector<Side>> planes; // and how they move
    const auto same = [](const TownVertex& p, const TownVertex& q) {
        return p.uvw == q.uvw && p.light == q.light;
    };
    for (std::uint32_t i = 0; i + 5 < m.indices.size(); i += 6) {
        std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        for (std::uint32_t k = i; k < i + 6; k++) {
            for (std::size_t c = 0; c < 3; c++) {
                lo[c] = std::min(lo[c], m.vertices[m.indices[k]].at[c]);
                hi[c] = std::max(hi[c], m.vertices[m.indices[k]].at[c]);
            }
        }
        const TownVertex& first = m.vertices[m.indices[i]];
        const bool plain = std::all_of(m.indices.begin() + i, m.indices.begin() + i + 6,
                                       [&](auto k) { return same(m.vertices[k], first); });
        const auto& a = first.at;
        const auto& b = m.vertices[m.indices[i + 1]].at;
        const auto& c = m.vertices[m.indices[i + 2]].at;
        for (std::size_t n = 0; n < 3; n++) {
            const std::size_t u = (n + 1) % 3, v = (n + 2) % 3;
            if (hi[n] - lo[n] > 1e-4f) {
                continue;
            }
            const bool front =
                (b[u] - a[u]) * (c[v] - a[v]) - (b[v] - a[v]) * (c[u] - a[u]) > 0.0f;
            planes[{static_cast<int>(n), front, static_cast<int>(std::lround(lo[n] * 100.0f)),
                    m.vertices[m.indices[i]].light[3]}]
                .push_back({lo[u], hi[u], lo[v], hi[v], lo[n], plain ? &first : nullptr, i});
        }
    }
    // Whether a point is well inside a side's two triangles, which need not be a rectangle
    const auto inside = [&](const Side& s, std::size_t n, float pu, float pv) {
        const std::size_t u = (n + 1) % 3, v = (n + 2) % 3;
        for (std::uint32_t t = s.first; t < s.first + 6; t += 3) {
            const auto& a = m.vertices[m.indices[t]].at;
            const auto& b = m.vertices[m.indices[t + 1]].at;
            const auto& c = m.vertices[m.indices[t + 2]].at;
            const float all = (b[u] - a[u]) * (c[v] - a[v]) - (b[v] - a[v]) * (c[u] - a[u]);
            const float x = ((b[u] - pu) * (c[v] - pv) - (b[v] - pv) * (c[u] - pu)) / all;
            const float y = ((c[u] - pu) * (a[v] - pv) - (c[v] - pv) * (a[u] - pu)) / all;
            if (all != 0.0f && x > 0.002f && y > 0.002f && x + y < 0.998f) {
                return true;
            }
        }
        return false;
    };
    const auto share = [&](const Side& a, const Side& b, std::size_t n) {
        const float u0 = std::max(a.u0, b.u0), u1 = std::min(a.u1, b.u1);
        const float v0 = std::max(a.v0, b.v0), v1 = std::min(a.v1, b.v1);
        for (int k = 0; k < 49; k++) { // off the diagonals
            const float u = u0 + (u1 - u0) * (static_cast<float>(k % 7) + 0.41f) / 7.0f;
            const float v = v0 + (v1 - v0) * (static_cast<float>(k / 7) + 0.57f) / 7.0f;
            if (inside(a, n, u, v) && inside(b, n, u, v)) {
                return true;
            }
        }
        return false;
    };
    int fights = 0;
    for (const auto& [key, sides] : planes) {
        for (std::size_t i = 0; i < sides.size(); i++) {
            for (std::size_t j = i + 1; j < sides.size(); j++) {
                const Side &a = sides[i], &b = sides[j];
                if (a.plain && b.plain && same(*a.plain, *b.plain)) {
                    continue; // the same colour, as where tubes of light meet: nothing to see
                }
                const float u = std::min(a.u1, b.u1) - std::max(a.u0, b.u0);
                const float v = std::min(a.v1, b.v1) - std::max(a.v0, b.v0);
                if (u > 0.01f && v > 0.01f && std::abs(a.at - b.at) < 0.004f &&
                    share(a, b, static_cast<std::size_t>(std::get<0>(key)))) {
                    if (fights++ < 40) {
                        UNSCOPED_INFO("axis " << std::get<0>(key) << " at " << a.at << ": "
                                              << std::max(a.u0, b.u0) << ", " << std::max(a.v0, b.v0)
                                              << " size " << u << " x " << v);
                    }
                }
            }
        }
    }
    CHECK(fights == 0);
}

TEST_CASE("Concert: every lamp a pixel shows is among those near its way", "[frame_xr][town]") {
    const auto look = Make3dScene(PlaySpace::Concert).look;
    REQUIRE(look.lamps);
    uint32_t seed = 7;
    const auto any = [&seed](float from, float to) {
        seed = seed * 1664525u + 1013904223u;
        return from + (to - from) * static_cast<float>(seed >> 8) / 16777216.0f;
    };
    int shown = 0, missed = 0, marked = 0, looks = 0;
    for (int picture = 0; picture < 300; picture++) {
        const std::array<float, 3> middle{any(-1.5f, 1.5f), any(0.6f, 2.0f), any(-1.5f, 1.5f)};
        SceneLamps lamps;
        look.lamps(any(0.0f, 1000.0f), middle, lamps);
        for (int i = 0; i < 1000; i++) {
            const std::array<float, 3> eye{middle[0] + any(-0.03f, 0.03f), middle[1], middle[2] + any(-0.03f, 0.03f)};
            std::array<float, 3> d{any(-1, 1), any(-1, 1), any(-1, 1)};
            const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (l < 0.1f || l > 1.0f) {
                continue;
            }
            d = {d[0] / l, d[1] / l, d[2] / l};
            // To the crowd's floor, or a wall far away
            const float far = d[1] < 0.0f ? std::min(40.0f, (eye[1] + 1.7f) / -d[1]) : 40.0f;
            // As near_lamps() in the shader
            const float sum = std::abs(d[0]) + std::abs(d[1]) + std::abs(d[2]);
            float x = d[0] / sum, y = d[2] / sum;
            if (d[1] < 0.0f) {
                const float a = (1.0f - std::abs(y)) * (x < 0.0f ? -1.0f : 1.0f);
                y = (1.0f - std::abs(x)) * (y < 0.0f ? -1.0f : 1.0f);
                x = a;
            }
            const auto cell = [](float v) {
                return std::clamp(static_cast<int>((v * 0.5f + 0.5f) * kLookCells), 0, kLookCells - 1);
            };
            const uint32_t near = lamps.near_lamps[static_cast<std::size_t>(cell(y) * kLookCells + cell(x))];
            looks++;
            for (std::size_t k = 0; k < 9; k++) {
                marked += (near >> k) & 1u;
                const auto &from = lamps.rows[k * 3], &way = lamps.rows[k * 3 + 1];
                float b = 0, dw = 0, e = 0, ww = 0;
                for (std::size_t c = 0; c < 3; c++) {
                    const float w = eye[c] - from[c];
                    b += d[c] * way[c], dw += d[c] * w, e += way[c] * w, ww += w * w;
                }
                const auto lit = [&](float along, float least, float much) {
                    const float u = e + along * b, r = 0.10f + 0.05f * u;
                    return u > least && ww + along * (2.0f * dw + along) - u * u < much * r * r;
                };
                const float along = std::clamp((b * e - dw) / std::max(1.0f - b * b, 0.02f), 0.0f, far);
                if (lit(along, 0.01f, 4.0f) || lit(far, 0.2f, 1.5625f)) {
                    shown++;
                    missed += !((near >> k) & 1u);
                }
            }
        }
    }
    CAPTURE(shown, marked, looks);
    CHECK(shown > 1000);
    CHECK(missed == 0);
    CHECK(marked < looks * 4); // of nine: else it saves nothing
}
