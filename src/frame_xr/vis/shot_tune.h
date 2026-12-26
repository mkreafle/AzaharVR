// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// The tune of Music Notes' shots (Settings::values.vr_gun_chimes): one note a shot, from the start
// again after a pause. Ode to Joy (Beethoven, 1824).

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace FrameXr::Vis {

class ChimeTune {
public:
    /// Half steps over C.
    static constexpr std::array<int, 62> kNotes{
        4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 4, 2, 2,          //
        4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 2, 0, 0,          //
        2, 2, 4, 0, 2, 4, 5, 4, 0, 2, 4, 5, 4, 2, 0, 2, -5,   //
        4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 2, 0, 0};
    static constexpr int64_t kPauseNs = 4'000'000'000;

    /// The note for a shot now.
    int Next(int64_t now_ns) {
        if (now_ns - last_ns_ > kPauseNs || now_ns < last_ns_) {
            at_ = 0;
        }
        last_ns_ = now_ns;
        const int note = kNotes[at_];
        at_ = (at_ + 1) % kNotes.size();
        return note;
    }

private:
    int64_t last_ns_ = 0;
    std::size_t at_ = 0;
};

} // namespace FrameXr::Vis
