// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Play Space (Settings::values.vr_gun_play_space): scenery in the room around the Primary Screen in
// a light gun game: its own (Common::AltCore::PlaySpace), or the one the player chose. Drawn here in the look of an 8-bit
// game, not taken from one. Pure: the art is made once, and the scene is a few layers of it that
// follow the screen. Unit tested.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "common/alt_core_types.h"
#include "frame_xr/input/geometry.h"

namespace FrameXr::Vis {

using Common::AltCore::PlaySpace;

/// The setting's values, by the names both menus show: new ones go at the end.
inline constexpr std::array<const char*, 6> kPlaySpaceNames{
    "Automatic", "Off", "Meadow", "Old West Town", "Future War", "Deep Space"};

/// What the setting shows in a game whose own play space is `own`.
constexpr PlaySpace PlaySpaceFor(uint32_t setting, PlaySpace own) {
    switch (setting) {
    case 1:
        return PlaySpace::None;
    case 2:
        return PlaySpace::DuckHunt;
    case 3:
        return PlaySpace::OldWest;
    case 4:
        return PlaySpace::FutureWar;
    case 5:
        return PlaySpace::Space;
    default:
        return own;
    }
}

/// It is also a place of its own, in 3D (town_scene.h; Settings::values.vr_gun_play_space_3d).
constexpr bool Has3dPlaySpace(PlaySpace space) {
    return space == PlaySpace::OldWest;
}

constexpr int kSpaceArtW = 768;
constexpr int kSpaceArtH = 468;

/// The scenery's pictures: kSpaceArtW x kSpaceArtH, RGBA, premultiplied.
std::vector<uint8_t> PlaySpaceArt(PlaySpace space);

struct SceneQuad {
    int x = 0, y = 0, w = 0, h = 0; ///< in the art, pixels
    Input::Posef pose;
    float width = 0.0f, height = 0.0f;
};

/// The scene around `screen`, the most important first: nothing of it is in front of the picture,
/// and there are always kSceneQuads. Few, as SteamVR takes 16 layers a frame and the screen, the
/// controllers' models, the laser and the shots need most of them.
/// `seconds`: a running clock; drifting smoke is a window that slides over a longer picture, always
/// of the same size.
constexpr std::size_t kSceneQuads = 3;
std::vector<SceneQuad> PlaySpaceScene(PlaySpace space, const Input::PanelQuad& screen,
                                      double seconds = 0.0);

} // namespace FrameXr::Vis
