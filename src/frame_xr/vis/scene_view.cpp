// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <cmath>

#include "frame_xr/vis/scene_view.h"

namespace FrameXr::Vis {

Mat Times(const Mat& a, const Mat& b) {
    Mat m{};
    for (std::size_t c = 0; c < 4; c++) {
        for (std::size_t r = 0; r < 4; r++) {
            for (std::size_t k = 0; k < 4; k++) {
                m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
            }
        }
    }
    return m;
}

Mat ViewOf(const Input::Posef& p) {
    const Input::Quatf q = Input::Conjugate(p.orientation);
    const Input::Vec3f x = Input::Rotate(q, {1, 0, 0}), y = Input::Rotate(q, {0, 1, 0});
    const Input::Vec3f z = Input::Rotate(q, {0, 0, 1});
    const Input::Vec3f t = Input::Rotate(q, {-p.position.x, -p.position.y, -p.position.z});
    return {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, t.x, t.y, t.z, 1};
}

Mat ProjectionOf(float left, float right, float up, float down, float near_m, float far_m) {
    const float l = std::tan(left), r = std::tan(right);
    const float d = std::tan(down), u = std::tan(up);
    Mat m{};
    m[0] = 2.0f / (r - l);
    m[5] = -2.0f / (u - d);
    m[8] = (r + l) / (r - l);
    m[9] = -(u + d) / (u - d);
    m[10] = -far_m / (far_m - near_m);
    m[11] = -1.0f;
    m[14] = -far_m * near_m / (far_m - near_m);
    return m;
}

void SceneStand::Place(const Input::Vec3f& head, const Input::PanelQuad& screen) {
    const Input::Vec3f& p = screen.pose.position;
    const float way = std::atan2(-(p.x - middle.x), -(p.z - middle.z));
    const float off = std::remainder(way - turn, 6.2831853f);
    if (placed && std::abs(off) < 0.6f) {
        return;
    }
    if (!placed) {
        middle = {head.x, 0.0f, head.z};
    }
    turn = std::atan2(-(p.x - middle.x), -(p.z - middle.z));
    // The picture stands clear of the ground.
    ground = std::max(std::min(head.y - kStanding, p.y - screen.height_m * 0.5f - 0.2f), -4.0f);
    placed = true;
}

SteadyCamera::Look SteadyCamera::Toward(const Look& from, const Look& to, float part) {
    return {from.at + (to.at - from.at) * part,
            from.yaw + std::remainder(to.yaw - from.yaw, 6.2831853f) * part,
            from.pitch + (to.pitch - from.pitch) * part};
}

const Input::Posef& SteadyCamera::Follow(const Input::Posef& head, int64_t now_ns) {
    const Input::Vec3f ahead = Input::Rotate(head.orientation, {0, 0, -1});
    const float level = std::hypot(ahead.x, ahead.z);
    Look to{head.position, steps_[0].yaw, std::atan2(ahead.y, level)};
    if (level > 0.05f) { // else straight up or down: no way to turn to
        to.yaw = std::atan2(-ahead.x, -ahead.z);
    }
    if (last_ns_ == 0 || now_ns < last_ns_ || now_ns - last_ns_ > kPauseNs ||
        Input::Length(head.position - steps_[1].at) > kJumpM) {
        steps_ = {to, to};
    } else {
        const float part =
            1.0f - std::exp(-static_cast<float>(now_ns - last_ns_) * 1e-9f / kLagS);
        steps_[0] = Toward(steps_[0], to, part);
        steps_[1] = Toward(steps_[1], steps_[0], part);
    }
    last_ns_ = now_ns;
    const float y = steps_[1].yaw * 0.5f, p = steps_[1].pitch * 0.5f;
    pose_.position = steps_[1].at;
    pose_.orientation = Input::Multiply({0, std::sin(y), 0, std::cos(y)},
                                        {std::sin(p), 0, 0, std::cos(p)});
    return pose_;
}

} // namespace FrameXr::Vis
