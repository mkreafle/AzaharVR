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
                    PlaySpace::City, PlaySpace::Zombies, PlaySpace::Fair);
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
    for (std::uint32_t i = 0; i < m.indices.size(); i++) {
        const auto& p = m.vertices[m.indices[i]].at;
        if (p[1] > 0.011f && std::abs(p[0]) < 2.0f && p[2] < 2.0f && p[2] > -25.0f) {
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
    const auto t = Make3dScene(Any()).textures;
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
    };
    std::map<std::tuple<int, bool, int, int>, std::vector<Side>> planes; // and how they move
    for (std::uint32_t i = 0; i + 5 < m.indices.size(); i += 6) {
        std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        for (std::uint32_t k = i; k < i + 6; k++) {
            for (std::size_t c = 0; c < 3; c++) {
                lo[c] = std::min(lo[c], m.vertices[m.indices[k]].at[c]);
                hi[c] = std::max(hi[c], m.vertices[m.indices[k]].at[c]);
            }
        }
        const auto& a = m.vertices[m.indices[i]].at;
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
                .push_back({lo[u], hi[u], lo[v], hi[v], lo[n]});
        }
    }
    int fights = 0;
    for (const auto& [key, sides] : planes) {
        for (std::size_t i = 0; i < sides.size(); i++) {
            for (std::size_t j = i + 1; j < sides.size(); j++) {
                const Side &a = sides[i], &b = sides[j];
                const float u = std::min(a.u1, b.u1) - std::max(a.u0, b.u0);
                const float v = std::min(a.v1, b.v1) - std::max(a.v0, b.v0);
                if (u > 0.01f && v > 0.01f && std::abs(a.at - b.at) < 0.004f) {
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
