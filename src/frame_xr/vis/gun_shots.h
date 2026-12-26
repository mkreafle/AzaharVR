// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// A light gun's shots in the air (Shot Style, shot_art.h): each flies from the gun to where it
// pointed when the trigger went down, then its hit shows there. They are layers only: the game
// takes the shot at once, whatever is drawn. Pure: unit tested.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "frame_xr/input/geometry.h"
#include "frame_xr/vis/shot_art.h"

namespace FrameXr::Vis {

/// A quad of the shot art: its picture in it (pixels), and where it is.
struct ShotQuad {
    int x = 0, y = 0, w = 0, h = 0;
    Input::Posef pose;
    float width = 0.0f, height = 0.0f;
};

class GunShots {
public:
    static constexpr int kFlying = 2, kHits = 2; ///< at once; a further shot takes the oldest's
    static constexpr float kMuzzle = 0.08f;      ///< metres ahead of the hand a shot starts

    /// One of each at once, where the frame has few layers left (Play Space).
    void SetFew(bool few);

    void Fire(const Input::Vec3f& hand, const Input::Vec3f& at, ShotStyle style, int64_t now_ns);

    /// What shows now, hits first. A shot keeps its place in the list while another before it ends
    /// (that one's quad is shrunk to nothing): SteamVR shows a quad that changes places wrongly
    /// for a refresh (layer_slots.h).
    std::vector<ShotQuad> Current(const Input::Posef& head, int64_t now_ns);

    void Clear() {
        flying_ = {};
        hits_ = {};
    }

private:
    struct Shot {
        Input::Vec3f from{}, to{};
        ShotStyle style = ShotStyle::None;
        int64_t start_ns = 0; ///< of its flight, or of its hit
        uint32_t serial = 0;
    };
    struct Slot {
        std::optional<Shot> shot;
        ShotQuad last; ///< as last drawn
    };
    void Land(const Shot& shot, int64_t at_ns);

    std::array<Slot, kFlying> flying_{};
    std::array<Slot, kHits> hits_{};
    uint32_t serial_ = 0;
    bool few_ = false;
};

} // namespace FrameXr::Vis
