// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Shot Style (Settings::values.vr_gun_shot_style): how a light gun's shots look, and the names both
// menus give them. Their art is shot_art.h's.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace FrameXr::Vis {

/// The saved values: new ones go at the end.
enum class ShotStyle : int {
    None = 0,
    Tracer,
    RayGun,
    Pixels,
    ComicDots,
    Synthwave,
    ColourSplit,
    SpeedLines,
    Lightning,
    DragonBreath,
    Plasma,
    HardLight,
    Paintball,
    Confetti,
    MusicNotes,
    Count
};

inline constexpr std::array<const char*, static_cast<std::size_t>(ShotStyle::Count)>
    kShotStyleNames{"Off", "Tracer", "Ray Gun", "8-Bit", "Comic Dots", "Synthwave", "Color Split", "Speed Lines", "Lightning", "Dragon's Breath", "Plasma", "Hard Light", "Paintball", "Confetti", "Music Notes"};
inline constexpr const char* kShotStyleLabel = "Shot Style";
inline constexpr const char* kShotStyleTip =
    "How your shots look in light gun games, from the gun to where they hit.";
inline constexpr const char* kGunLaserLabel = "Laser Line";
inline constexpr const char* kGunLaserTip =
    "The red line and dot that show where the gun points in light gun games.";
inline constexpr const char* kGunChimesLabel = "Chimes";
inline constexpr const char* kGunChimesTip =
    "Each Music Notes shot plays the next note of a tune. It starts over after a pause.";
inline constexpr const char* kPlaySpaceLabel = "Play Space";
inline constexpr const char* kPlaySpaceTip =
    "Scenery around the screen in the light gun games that have it, such as Duck Hunt, Wild Gunman, T2 and X Zone.";

constexpr ShotStyle ShotStyleFrom(uint32_t setting) {
    return setting < static_cast<uint32_t>(ShotStyle::Count) ? static_cast<ShotStyle>(setting)
                                                             : ShotStyle::None;
}

} // namespace FrameXr::Vis
