// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The looks of a light gun's shot (Shot Style): the pictures of its flight and of its hit, drawn
// on the CPU once when the style is chosen. A shot is two quads that take them from the atlas, as
// the beam does (beam.h), so it costs the game no GPU work. Pure: unit tested.

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "frame_xr/vis/shot_style.h"

namespace FrameXr::Vis {


/// How a style moves. A travelling shot is `length_m` long and flies from the muzzle to the hit
/// in `flight_ms`; one that is not reaches all the way at once and stays for that time.
struct ShotLook {
    bool travels;
    float length_m, width_m;
    int flight_ms;
    float hit_m; ///< the hit's picture, across
    int hit_ms;
};
const ShotLook& LookOf(ShotStyle style);

inline constexpr int kFlightFrames = 4, kFlightW = 64, kFlightH = 512; ///< side by side
inline constexpr int kHitFrames = 8, kHitSize = 128;                   ///< four in a row
inline constexpr int kShotArtW = 768, kShotArtH = 512; ///< flight at the left, hits to its right

/// Premultiplied RGBA8, kShotArtW x kShotArtH, rows top down; a flight's front is at the top.
std::vector<uint8_t> ShotArt(ShotStyle style);

/// Which of the pictures shows `age_ms` into the flight, and `t` (0 to 1) through the hit, of the
/// `serial`th shot. A paintball's are its four colours, one a shot, not steps in time.
int FlightFrame(ShotStyle style, float age_ms, uint32_t serial);
int HitFrame(ShotStyle style, float t, uint32_t serial);

} // namespace FrameXr::Vis
