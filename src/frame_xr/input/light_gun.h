// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#pragma once

#include <array>

#include "common/alt_core_types.h"
#include "frame_xr/input/gyro_aim.h"
#include "frame_xr/input/types.h"

// AzaharVR lightgun: a console's own light gun (the NES's Zapper): games of the cores with
// Capabilities::has_light_gun. Not Kid Icarus: Uprising's Light Gun (gyro_aim.h), which moves
// that game's reticle; both take the ray's hit from LightGunTargetFor.
namespace FrameXr::Input {

/// Either controller is the gun: the one whose trigger was pulled last, the right one at first.
class LightGun {
public:
    struct Out {
        Common::AltCore::LightGunState state;
        int hand = 1;       ///< the one that aims (0 left, 1 right)
        bool shot = false;  ///< its trigger went down this frame
    };

    /// `hit`: where each controller points on the Primary Screen. `trigger`: as the mapper gives
    /// them to the game, so a pull that is a gesture (fast forward) fires nothing.
    Out Update(const std::array<LightGunTarget, kNumHands>& hit,
               const std::array<bool, kNumHands>& trigger) {
        Out out;
        for (int h = 0; h < kNumHands; h++) {
            const auto i = static_cast<std::size_t>(h);
            if (trigger[i] && !was_[i]) {
                hand_ = h;
                out.shot = true;
            }
            was_[i] = trigger[i];
        }
        const auto i = static_cast<std::size_t>(hand_);
        const LightGunTarget& at = hit[i];
        out.hand = hand_;
        out.state.trigger = trigger[i];
        out.state.on_screen =
            at.valid && at.u >= 0.0f && at.u <= 1.0f && at.v >= 0.0f && at.v <= 1.0f;
        if (out.state.on_screen) {
            out.state.u = at.u;
            out.state.v = at.v;
        }
        return out;
    }

    void Reset() {
        *this = {};
    }

private:
    int hand_ = 1;
    std::array<bool, kNumHands> was_{};
};

} // namespace FrameXr::Input
