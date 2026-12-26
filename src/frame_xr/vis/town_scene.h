// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// A Play Space in 3D: the Old West town as a place around the player, the game's screen in its
// street. Made in code: chunky shapes with textures of a few pixels a hand, and the evening sun,
// its shadows and the shade between the houses worked out once and kept in the corners' colours,
// so the headset only draws textured triangles. Pure: unit tested. town_renderer.h draws it.

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace FrameXr::Vis {

/// Metres; the player stands at the origin, the ground is y = 0, the street goes along -Z.
struct TownVertex {
    std::array<float, 3> at;
    std::array<float, 3> uvw;     ///< w: the texture (TownTile)
    std::array<uint8_t, 4> light; ///< baked, half of its strength; a: 255 for a light of its own
};
static_assert(sizeof(TownVertex) == 28);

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
    Sky,   ///< no texture: the shader's own evening sky
    Count
};
inline constexpr int kTownTileSize = 64;
inline constexpr int kTownTextures = static_cast<int>(TownTile::Sky);

struct TownMesh {
    std::vector<TownVertex> vertices;
    std::vector<uint32_t> indices;
    uint32_t solid = 0; ///< of the indices; the fog's sheets come after them
};
TownMesh MakeTown();

/// kTownTextures pictures of kTownTileSize square, RGBA8 (sRGB), one after the other.
std::vector<uint8_t> TownTextures();

/// Toward the evening sun.
inline constexpr std::array<float, 3> kTownSun{-0.62f, 0.33f, -0.71f};

} // namespace FrameXr::Vis
