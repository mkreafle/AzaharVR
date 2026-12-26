// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Where the 3D Play Space stands and how it is seen: by the headset's eyes (town_renderer.h) and by
// the PC window's camera (spectator_view.h). Pure: unit tested.

#pragma once

#include <array>
#include <cstdint>

#include "frame_xr/input/geometry.h"

namespace FrameXr::Vis {

using Mat = std::array<float, 16>; // columns

Mat Times(const Mat& a, const Mat& b);
/// The way into an eye's space.
Mat ViewOf(const Input::Posef& eye);
/// Vulkan's clip space, y down, depth 0 to 1. The angles are OpenXR's: left and down are negative.
Mat ProjectionOf(float left, float right, float up, float down, float near_m, float far_m);

/// The street runs from the player to the screen. It stays put while the screen moves a little,
/// and turns only for a screen placed elsewhere or a recentre.
struct SceneStand {
    static constexpr float kStanding = 1.5f; ///< the eyes over the ground, at least

    bool placed = false;
    float turn = 0.0f, ground = -kStanding;
    Input::Vec3f middle{};

    void Place(const Input::Vec3f& head, const Input::PanelQuad& screen);
};

/// The PC window's camera: the player's head, without its shakes. It is slow to follow, and level
/// whatever way the head leans.
class SteadyCamera {
public:
    static constexpr float kLagS = 0.18f;    ///< of each of its two steps
    static constexpr float kJumpM = 1.0f;    ///< a head this far off was moved, not walked: go there
    static constexpr int64_t kPauseNs = 1'000'000'000; ///< and after this long without one

    const Input::Posef& Follow(const Input::Posef& head, int64_t now_ns);
    void Reset() {
        last_ns_ = 0;
    }

private:
    struct Look {
        Input::Vec3f at{};
        float yaw = 0.0f, pitch = 0.0f;
    };
    static Look Toward(const Look& from, const Look& to, float part);
    std::array<Look, 2> steps_{};
    Input::Posef pose_{};
    int64_t last_ns_ = 0;
};

} // namespace FrameXr::Vis
