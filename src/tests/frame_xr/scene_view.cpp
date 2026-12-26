// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// AzaharVR spectator: the PC window's camera and the 3D Play Space's place (vis/scene_view.h)

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "frame_xr/vis/scene_view.h"

using namespace FrameXr;
using namespace FrameXr::Vis;
using Catch::Approx;

namespace {
constexpr int64_t kStep = 16'666'667;

Input::Quatf About(const Input::Vec3f& axis, float angle) {
    const float s = std::sin(angle * 0.5f);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle * 0.5f)};
}
Input::Vec3f Ahead(const Input::Posef& p) {
    return Input::Rotate(p.orientation, {0, 0, -1});
}
Input::Vec3f Through(const Mat& m, const Input::Vec3f& p) {
    const auto row = [&](std::size_t r) {
        return m[r] * p.x + m[4 + r] * p.y + m[8 + r] * p.z + m[12 + r];
    };
    return {row(0) / row(3), row(1) / row(3), row(2) / row(3)};
}
} // namespace

TEST_CASE("Full View: the camera starts at the head and settles on it", "[frame_xr][spectator]") {
    SteadyCamera camera;
    Input::Posef head{{0, 0, 0, 1}, {0.1f, 1.6f, 0.2f}};
    int64_t now = kStep;
    CHECK(camera.Follow(head, now).position.y == Approx(1.6f));
    head = {About({0, 1, 0}, 0.8f), {0.3f, 1.5f, 0.2f}};
    const Input::Posef first = camera.Follow(head, now += kStep);
    CHECK(first.position.x < 0.12f); // hardly any of a jerk shows at once
    float last = 0.1f;
    for (int i = 0; i < 180; i++) {
        const float x = camera.Follow(head, now += kStep).position.x;
        CHECK(x >= last - 1e-5f); // and none of it comes back
        last = x;
    }
    const Input::Posef end = camera.Follow(head, now += kStep);
    CHECK(end.position.x == Approx(0.3f).margin(0.001));
    CHECK(Ahead(end).x == Approx(Ahead(head).x).margin(0.002));
}

TEST_CASE("Full View: the camera stays level", "[frame_xr][spectator]") {
    SteadyCamera camera;
    const Input::Quatf look = Input::Multiply(About({0, 1, 0}, 0.4f), About({1, 0, 0}, 0.3f));
    const Input::Posef head{Input::Multiply(look, About({0, 0, 1}, 0.5f)), {0, 1.6f, 0}};
    const Input::Posef seen = camera.Follow(head, kStep);
    CHECK(Input::Rotate(seen.orientation, {1, 0, 0}).y == Approx(0.0f).margin(1e-5));
    CHECK(Input::Length(Ahead(seen) - Ahead(head)) < 1e-4f);
}

TEST_CASE("Full View: the camera turns the short way, and jumps with a recentre",
          "[frame_xr][spectator]") {
    SteadyCamera camera;
    int64_t now = kStep;
    camera.Follow({About({0, 1, 0}, 3.0f), {0, 1.6f, 0}}, now);
    for (int i = 0; i < 60; i++) { // past straight behind: never by way of the front
        const auto p = camera.Follow({About({0, 1, 0}, -3.0f), {0, 1.6f, 0}}, now += kStep);
        CHECK(Ahead(p).z > 0.9f);
    }
    CHECK(camera.Follow({{0, 0, 0, 1}, {0, 1.6f, 3.0f}}, now += kStep).position.z == 3.0f);
    CHECK(Ahead(camera.Follow({{0, 0, 0, 1}, {0, 1.6f, 3.0f}}, now += kStep)).z == Approx(-1.0f));
    // A pause: from where the head is now.
    const auto after = camera.Follow({{0, 0, 0, 1}, {0.5f, 1.6f, 3.0f}},
                                     now + 2 * SteadyCamera::kPauseNs);
    CHECK(after.position.x == 0.5f);
}

TEST_CASE("Full View: what is ahead is in the middle, right is right and up is up",
          "[frame_xr][spectator]") {
    const Input::Posef eye{About({0, 1, 0}, 1.0f), {1, 2, 3}};
    const Mat m = Times(ProjectionOf(-0.7f, 0.7f, 0.5f, -0.5f, 0.05f, 260.0f), ViewOf(eye));
    const Input::Vec3f x = Input::Rotate(eye.orientation, {1, 0, 0});
    const Input::Vec3f at = eye.position + Ahead(eye) * 2.0f;
    const Input::Vec3f mid = Through(m, at);
    CHECK(mid.x == Approx(0.0f).margin(1e-5));
    CHECK(mid.y == Approx(0.0f).margin(1e-5));
    CHECK((mid.z > 0.0f && mid.z < 1.0f));
    CHECK(Through(m, at + x * 0.3f).x > 0.1f);
    CHECK(Through(m, at + Input::Vec3f{0, 0.3f, 0}).y < -0.1f); // Vulkan's y is down
}

TEST_CASE("3D play space: it stays put for a small move and turns for a big one",
          "[frame_xr][spectator]") {
    SceneStand stand;
    Input::PanelQuad screen{{{0, 0, 0, 1}, {0, 1.5f, -2.0f}}, 2.0f, 1.5f, true};
    stand.Place({0, 1.6f, 0}, screen);
    CHECK(stand.placed);
    CHECK(stand.turn == Approx(0.0f).margin(1e-5));
    CHECK(stand.ground <= screen.pose.position.y - 0.75f);
    screen.pose.position = {0.5f, 1.5f, -2.0f};
    stand.Place({0.2f, 1.6f, 0}, screen);
    CHECK(stand.turn == Approx(0.0f).margin(1e-5));
    screen.pose.position = {-2.0f, 1.5f, 0.0f};
    stand.Place({0, 1.6f, 0}, screen);
    CHECK(stand.turn == Approx(1.5708f).margin(1e-3));
}
