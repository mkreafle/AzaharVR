// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The Play Spaces in 3D: a place around the player with the game's screen in it. Made in code:
// chunky shapes with textures of a few pixels a hand. The light, its shadows and the shade between
// things are worked out once and kept in the corners' colours, so the headset only draws textured
// triangles. Pure: unit tested. town_renderer.h draws them; scene_kit.h is what they are made with.

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "common/alt_core_types.h"

namespace FrameXr::Vis {

/// Metres; the player stands at the origin, the ground is y = 0, the screen is along -Z.
struct TownVertex {
    std::array<float, 3> at;
    std::array<float, 3> uvw;     ///< w: the texture
    std::array<uint8_t, 4> light; ///< baked, half of its strength; a: how it moves (SceneLook::move)
};
static_assert(sizeof(TownVertex) == 28);

/// The Old West town's textures. Every scene has kTownTextures, the last one the fog's.
enum class TownTile : int {
    Plank,
    RedPlank,
    PalePlank,
    DarkWood,
    Sand,
    Shingle,
    Window,
    Bars,
    SwingDoor,
    Door,
    SignsA, ///< four signs, one over the other
    SignsB,
    Barrel,
    Cactus,
    Noise, ///< the fog's, tiles without an edge
    Sky,   ///< no texture: the shader's own sky
    Count
};
inline constexpr int kTownTileSize = 64;
inline constexpr int kTownTextures = static_cast<int>(TownTile::Sky);

struct TownMesh {
    std::vector<TownVertex> vertices;
    std::vector<uint32_t> indices;
};

/// The ways one can look, in a square of kLookCells a side (an octahedron folded open).
inline constexpr int kLookCells = 24;

/// What a scene's gloss reads: worked out once a picture, not for each of its pixels.
struct SceneLamps {
    std::array<std::array<float, 4>, 32> rows{}; ///< `lamps`
    /// `near_lamps(dir)`: a bit for each lamp that may be seen that way. Row by row.
    std::array<uint32_t, kLookCells * kLookCells> near_lamps{};
};
static_assert(sizeof(SceneLamps) == (32 + kLookCells * kLookCells / 4) * 16);

/// A scene's light and air; colours in linear light.
struct SceneLook {
    using V3 = std::array<float, 3>;
    V3 sun{-0.62f, 0.33f, -0.71f}; ///< toward it, or the moon
    V3 sunlight{1.75f, 0.98f, 0.50f};
    V3 from_sky{0.60f, 0.52f, 0.72f}, from_ground{0.46f, 0.31f, 0.33f};
    std::array<V3, 4> sky{{{0.95f, 0.42f, 0.13f}, {0.62f, 0.17f, 0.16f}, {0.17f, 0.07f, 0.20f},
                           {0.030f, 0.026f, 0.10f}}}; ///< from the horizon up
    V3 sun_glow{0.55f, 0.22f, 0.05f}, sun_disc{1.0f, 0.86f, 0.45f};
    float sun_height = 0.10f, sun_size = 0.0045f; ///< where it shows, and 1 - cos of its radius
    float stars = 0.0f;                           ///< the share of the sky's cells with one
    bool below = false;                           ///< sky under the player's feet too
    V3 fog{0.58f, 0.42f, 0.47f};
    float fog_thick = 1.05f, fog_height = 0.45f; ///< 0 thick: no fog in this scene
    V3 haze{0.60f, 0.27f, 0.13f};
    float haze_rate = 0.011f; ///< a metre
    float clouds = 0.0f; ///< in the sky, 0 to 1
    /// GLSL: `p` is where the corner is, `kind` its light's fourth number, `t` seconds up to 1000,
    /// so what comes round does it in a part of that.
    const char* move = "";
    /// GLSL, for what changes in place: `light`, `uv`, and `p`, `kind` and `t` as above.
    const char* change = "";
    /// GLSL: vec3 gloss(vec3 c, vec3 at, vec3 dir, vec3 n, int tile, vec2 uv, float t), for each
    /// pixel: its colour, where it is, the way it is looked at and its side. Empty: none.
    const char* gloss = "";
    /// Fills them for `t` and the place between the eyes; none: the gloss has no such numbers.
    void (*lamps)(float t, const V3& eye, SceneLamps& to) = nullptr;
    bool smooth = false; ///< textures drawn as pictures, not as large pixels
};

struct Scene3d {
    TownMesh mesh;
    /// kTownTextures pictures of tile_size square, RGBA8 (sRGB), one after the other.
    std::vector<uint8_t> textures;
    SceneLook look;
    int tile_size = kTownTileSize;
};

using Common::AltCore::PlaySpace;

/// The scene of any play space but None.
Scene3d Make3dScene(PlaySpace space);

Scene3d MakeTown();
Scene3d MakeMeadow();
Scene3d MakeFutureWar();
Scene3d MakeDeepSpace();
Scene3d MakeCity();
Scene3d MakeZombieIsland();
Scene3d MakeFairground();
Scene3d MakeLobby();
Scene3d MakeHangar();
Scene3d MakeConcert();
Scene3d MakeJungle();

} // namespace FrameXr::Vis
