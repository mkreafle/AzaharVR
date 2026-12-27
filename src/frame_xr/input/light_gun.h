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
/// Except to reload, which many games do by a shot past the screen: the other controller pulled
/// there fires that shot, and the gun, with its laser, stays where it is.
/// In a game with a pedal (Time Crisis) the other controller's trigger is the pedal. It takes the
/// gun over only when it points at the screen and the gun does not.
class LightGun {
public:
    struct Out {
        Common::AltCore::LightGunState state;
        int hand = 1;       ///< the one that aims (0 left, 1 right)
        bool aims = false;  ///< it points at the screen: its laser shows, also while the other
                            ///< controller reloads (state is that one's then)
        bool shot = false;  ///< a trigger went down this frame
        int shot_hand = 1;  ///< whose
        bool pedal = false; ///< the other controller holds the game's pedal
    };

    /// `hit`: where each controller points on the Primary Screen. `trigger`: as the mapper gives
    /// them to the game, so a pull that is a gesture (fast forward) fires nothing.
    Out Update(const std::array<LightGunTarget, kNumHands>& hit,
               const std::array<bool, kNumHands>& trigger, bool has_pedal = false) {
        if (has_pedal) {
            return UpdateWithPedal(hit, trigger);
        }
        pedal_ = false;
        Out out;
        for (int h = 0; h < kNumHands; h++) {
            const auto i = static_cast<std::size_t>(h);
            if (trigger[i] && !was_[i]) {
                const bool reload = h != hand_ && !OnScreen(hit[i]);
                reloading_ = reload ? h : -1;
                if (!reload) {
                    hand_ = h;
                }
                out.shot = true;
                out.shot_hand = h;
            }
            was_[i] = trigger[i];
        }
        const auto i = static_cast<std::size_t>(hand_);
        const LightGunTarget& at = hit[i];
        out.hand = hand_;
        out.aims = OnScreen(at);
        if (reloading_ >= 0) {
            if (trigger[static_cast<std::size_t>(reloading_)]) {
                out.state.trigger = true; // past the screen, wherever the gun points
                return out;
            }
            reloading_ = -1;
        }
        out.state.trigger = trigger[i];
        out.state.on_screen = out.aims;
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
    Out UpdateWithPedal(const std::array<LightGunTarget, kNumHands>& hit,
                        const std::array<bool, kNumHands>& trigger) {
        const auto at = [](int h) { return static_cast<std::size_t>(h); };
        reloading_ = -1;
        const int other = 1 - hand_;
        if (trigger[at(other)] && !was_[at(other)]) {
            if (!trigger[at(hand_)] && OnScreen(hit[at(other)]) && !OnScreen(hit[at(hand_)])) {
                hand_ = other;
                pedal_ = false;
            } else {
                pedal_ = true;
            }
        }
        Out out;
        const auto gun = at(hand_);
        pedal_ = pedal_ && trigger[at(1 - hand_)]; // down until let go, wherever it points
        out.pedal = pedal_;
        out.hand = out.shot_hand = hand_;
        out.shot = trigger[gun] && !was_[gun];
        out.aims = out.state.on_screen = OnScreen(hit[gun]);
        out.state.trigger = trigger[gun];
        if (out.aims) {
            out.state.u = hit[gun].u;
            out.state.v = hit[gun].v;
        }
        was_ = trigger;
        return out;
    }

    static bool OnScreen(const LightGunTarget& at) {
        return at.valid && at.u >= 0.0f && at.u <= 1.0f && at.v >= 0.0f && at.v <= 1.0f;
    }

    int hand_ = 1;
    int reloading_ = -1; ///< the other controller, while it holds a shot past the screen
    bool pedal_ = false; ///< the other controller's trigger went down as the pedal
    std::array<bool, kNumHands> was_{};
};

} // namespace FrameXr::Input
