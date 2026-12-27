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

TEST_CASE("Light gun: the other controller reloads and the aim stays", "[frame_xr][light_gun]") {
    LightGun gun;
    const std::array hits{At(-0.5f, 0.5f), At(0.75f, 0.5f)}; // the left one points past the screen
    auto out = gun.Update(hits, {true, false});
    CHECK(out.shot);
    CHECK(out.shot_hand == 0);
    CHECK(out.hand == 1); // the laser stays the right one's
    CHECK(out.aims);
    CHECK(out.state.trigger);
    CHECK_FALSE(out.state.on_screen);
    out = gun.Update(hits, {true, false}); // held
    CHECK_FALSE(out.shot);
    CHECK_FALSE(out.state.on_screen);
    CHECK(out.aims);
    out = gun.Update(hits, {false, false});
    CHECK_FALSE(out.state.trigger);
    CHECK(out.state.on_screen);
    CHECK(out.state.u == 0.75f);
    // a pull of the aiming one ends a reload still held
    gun.Update(hits, {true, false});
    out = gun.Update(hits, {true, true});
    CHECK(out.shot_hand == 1);
    CHECK(out.state.trigger);
    CHECK(out.state.on_screen);
    // at the screen, the other one takes over as before
    out = gun.Update({At(0.1f, 0.5f), At(0.75f, 0.5f)}, {false, false});
    out = gun.Update({At(0.1f, 0.5f), At(0.75f, 0.5f)}, {true, false});
    CHECK(out.hand == 0);
    CHECK(out.state.u == 0.1f);
}

TEST_CASE("Light gun: the other trigger is the pedal", "[frame_xr][light_gun]") {
    LightGun gun;
    const std::array both{At(0.25f, 0.5f), At(0.75f, 0.5f)};
    auto out = gun.Update(both, {true, false}, true); // the left one, though it points there too
    CHECK(out.pedal);
    CHECK(out.hand == 1);
    CHECK_FALSE(out.shot);
    CHECK_FALSE(out.state.trigger);
    CHECK(out.state.u == 0.75f);
    out = gun.Update(both, {true, true}, true); // shots with the pedal down
    CHECK(out.pedal);
    CHECK(out.shot);
    CHECK(out.shot_hand == 1);
    CHECK(out.state.trigger);
    CHECK(out.state.on_screen);
    out = gun.Update({At(0.25f, 0.5f), At(1.5f, 0.5f)}, {true, false}, true);
    CHECK(out.pedal); // held, it stays the pedal though the gun left the screen
    CHECK(out.hand == 1);
    CHECK_FALSE(gun.Update(both, {false, false}, true).pedal);

    // a left-handed player: the right one points away
    const std::array left{At(0.25f, 0.5f), LightGunTarget{}};
    out = gun.Update(left, {true, false}, true);
    CHECK(out.hand == 0);
    CHECK(out.shot);
    CHECK_FALSE(out.pedal);
    out = gun.Update(left, {true, true}, true);
    CHECK(out.hand == 0);
    CHECK(out.pedal);
    // neither at the screen: the pedal, and the gun stays
    gun.Update({}, {false, false}, true);
    out = gun.Update({}, {false, true}, true);
    CHECK(out.pedal);
    CHECK(out.hand == 0);
}
