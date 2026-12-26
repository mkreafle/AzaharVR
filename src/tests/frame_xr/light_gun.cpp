// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <catch2/catch_test_macros.hpp>

#include "frame_xr/input/light_gun.h"

using namespace FrameXr::Input;

namespace {
LightGunTarget At(float u, float v) {
    LightGunTarget t;
    t.valid = true;
    t.u = u;
    t.v = v;
    return t;
}
} // namespace

TEST_CASE("Light gun: the controller that pulled last aims", "[frame_xr][light_gun]") {
    LightGun gun;
    const std::array hits{At(0.25f, 0.5f), At(0.75f, 0.5f)};
    auto out = gun.Update(hits, {false, false});
    CHECK(out.hand == 1);
    CHECK(out.state.u == 0.75f);
    CHECK_FALSE(out.shot);
    out = gun.Update(hits, {true, false});
    CHECK(out.hand == 0);
    CHECK(out.shot);
    CHECK(out.state.trigger);
    CHECK(out.state.u == 0.25f);
    out = gun.Update(hits, {true, false}); // held: one shot
    CHECK_FALSE(out.shot);
    CHECK(out.state.trigger);
    out = gun.Update(hits, {false, false}); // and it keeps the aim
    CHECK(out.hand == 0);
    CHECK_FALSE(out.state.trigger);
}

TEST_CASE("Light gun: past the screen's edge is off the screen", "[frame_xr][light_gun]") {
    LightGun gun;
    for (const auto& hit : {At(-0.01f, 0.5f), At(0.5f, 1.01f), LightGunTarget{}}) {
        const auto out = gun.Update({hit, hit}, {false, true});
        CHECK_FALSE(out.state.on_screen);
        CHECK(out.state.trigger); // it still fires: many games reload so
    }
    CHECK(gun.Update({At(0, 0), At(1.0f, 1.0f)}, {false, true}).state.on_screen);
}
