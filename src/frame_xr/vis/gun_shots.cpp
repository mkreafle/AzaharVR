// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>

#include "frame_xr/vis/beam.h"
#include "frame_xr/vis/gun_shots.h"

namespace FrameXr::Vis {

namespace {

constexpr float kDrawnFor = 2.0f; ///< the styles' sizes and times are for a screen this far

float Far(const Input::Vec3f& a, const Input::Vec3f& b) {
    return Input::Length(b - a);
}

float FlightMs(const ShotLook& look, float metres) {
    return static_cast<float>(look.flight_ms) *
           (look.travels ? std::clamp(metres / kDrawnFor, 0.6f, 1.8f) : 1.0f);
}

/// The free slot nearest the front, else the one that began first.
template <typename Slots>
auto& Take(Slots& slots, bool few) {
    const auto end = few ? slots.begin() + 1 : slots.end();
    for (auto s = slots.begin(); s != end; ++s) {
        if (!s->shot) {
            return *s;
        }
    }
    return *std::min_element(slots.begin(), end, [](const auto& a, const auto& b) {
        return a.shot->start_ns < b.shot->start_ns;
    });
}

template <typename Slots>
void Append(const Slots& slots, std::vector<ShotQuad>& out) {
    std::size_t used = slots.size();
    while (used > 0 && !slots[used - 1].shot) {
        used--;
    }
    for (std::size_t i = 0; i < used; i++) {
        ShotQuad q = slots[i].last;
        if (!slots[i].shot) {
            q.width *= 1e-5f;
            q.height *= 1e-5f;
        }
        if (q.w > 0) {
            out.push_back(q);
        }
    }
}

} // namespace

void GunShots::Land(const Shot& shot, int64_t at_ns) {
    Slot& slot = Take(hits_, few_);
    slot.shot = shot;
    slot.shot->start_ns = at_ns;
}

void GunShots::SetFew(bool few) {
    if (few == few_) {
        return;
    }
    Clear();
    few_ = few;
}

void GunShots::Fire(const Input::Vec3f& hand, const Input::Vec3f& at, ShotStyle style,
                    int64_t now_ns) {
    const float metres = Far(hand, at);
    if (style == ShotStyle::None || metres < kMuzzle * 2.0f) {
        return;
    }
    const Shot shot{hand + (at - hand) * (kMuzzle / metres), at, style, now_ns, serial_++};
    Slot& slot = Take(flying_, few_);
    if (slot.shot && LookOf(slot.shot->style).travels) {
        Land(*slot.shot, now_ns); // cut short, but it hits
    }
    slot.shot = shot;
    if (!LookOf(style).travels) {
        Land(shot, now_ns);
    }
}

std::vector<ShotQuad> GunShots::Current(const Input::Posef& head, int64_t now_ns) {
    for (Slot& slot : flying_) {
        if (!slot.shot) {
            continue;
        }
        const Shot& s = *slot.shot;
        const ShotLook& look = LookOf(s.style);
        const float all = Far(s.from, s.to), flight = FlightMs(look, all);
        const float age = static_cast<float>(now_ns - s.start_ns) * 1e-6f;
        if (age >= flight) {
            if (look.travels) {
                Land(s, now_ns);
            }
            slot.shot.reset();
            continue;
        }
        const Input::Vec3f way = (s.to - s.from) * (1.0f / all);
        const float front =
            look.travels ? std::max(all * std::max(age, 0.0f) / flight, 0.05f) : all;
        const float back = look.travels ? std::max(front - look.length_m, 0.0f) : 0.0f;
        const float wide = look.width_m * std::clamp(all / kDrawnFor, 0.7f, 2.0f);
        const auto beam = PlaceBeam(s.from + way * back, s.from + way * front, head, wide);
        if (!beam) {
            slot.last.width = slot.last.height = 0.0f;
            continue;
        }
        slot.last = {FlightFrame(s.style, age, s.serial) * kFlightW, 0, kFlightW, kFlightH,
                     beam->pose, beam->width, beam->length};
    }
    for (Slot& slot : hits_) {
        if (!slot.shot) {
            continue;
        }
        const Shot& s = *slot.shot;
        const ShotLook& look = LookOf(s.style);
        const float t = static_cast<float>(now_ns - s.start_ns) * 1e-6f / static_cast<float>(look.hit_ms);
        if (t >= 1.0f) {
            slot.shot.reset();
            continue;
        }
        const int frame = HitFrame(s.style, std::max(t, 0.0f), s.serial);
        const float across = look.hit_m * std::clamp(Far(s.from, s.to) / kDrawnFor, 0.7f, 3.0f);
        slot.last = {kFlightFrames * kFlightW + frame % 4 * kHitSize, frame / 4 * kHitSize, kHitSize,
                     kHitSize,
                     {Input::FaceViewer(s.to, head.position, {0.0f, 1.0f, 0.0f}), s.to},
                     across, across};
    }
    std::vector<ShotQuad> out;
    Append(hits_, out);
    Append(flying_, out);
    return out;
}

} // namespace FrameXr::Vis
