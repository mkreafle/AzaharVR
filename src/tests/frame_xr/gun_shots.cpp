// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// AzaharVR lightgun: Shot Style (vis/shot_art.h, vis/gun_shots.h) and Play Space (vis/play_space.h)

#include <algorithm>
#include <cmath>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "frame_cores/play_space_of.h"
#include "frame_xr/vis/gun_shots.h"
#include "frame_xr/vis/play_space.h"

using namespace FrameXr;
using namespace FrameXr::Vis;
using Input::Vec3f;

namespace {
constexpr int64_t kMs = 1'000'000;
const Input::Posef kHead{{0, 0, 0, 1}, {0, 1.6f, 0}};
const Vec3f kHand{0.2f, 1.2f, -0.3f}, kTarget{0.4f, 1.7f, -2.5f};

/// Whether any pixel of the picture shows.
bool Drawn(const std::vector<uint8_t>& art, int width, int x, int y, int w, int h) {
    for (int i = y; i < y + h; i++) {
        for (int j = x; j < x + w; j++) {
            if (art[static_cast<std::size_t>(i * width + j) * 4 + 3] > 40) {
                return true;
            }
        }
    }
    return false;
}
} // namespace

TEST_CASE("Shot Style: every style has all its pictures", "[frame_xr][lightgun]") {
    for (int i = 1; i < static_cast<int>(ShotStyle::Count); i++) {
        const auto style = static_cast<ShotStyle>(i);
        INFO(kShotStyleNames[static_cast<std::size_t>(i)]);
        const auto art = ShotArt(style);
        REQUIRE(art.size() == static_cast<std::size_t>(kShotArtW * kShotArtH) * 4);
        for (uint32_t serial = 0; serial < 4; serial++) {
            for (float t = 0.0f; t < 1.0f; t += 0.05f) {
                const int hit = HitFrame(style, t, serial);
                CHECK((hit >= 0 && hit < kHitFrames));
                const int fly = FlightFrame(style, t * 500.0f, serial);
                CHECK((fly >= 0 && fly < kFlightFrames));
                CHECK(Drawn(art, kShotArtW, fly * kFlightW, 0, kFlightW, kFlightH));
            }
            CHECK(Drawn(art, kShotArtW, kFlightFrames * kFlightW + HitFrame(style, 0.3f, serial) % 4 * kHitSize,
                        HitFrame(style, 0.3f, serial) / 4 * kHitSize, kHitSize, kHitSize));
        }
    }
    CHECK(ShotStyleFrom(0) == ShotStyle::None);
    CHECK(ShotStyleFrom(99) == ShotStyle::None);
}

TEST_CASE("Shots: one flies to where it was aimed, then its hit shows there",
          "[frame_xr][lightgun]") {
    for (int i = 1; i < static_cast<int>(ShotStyle::Count); i++) {
        const auto style = static_cast<ShotStyle>(i);
        INFO(kShotStyleNames[static_cast<std::size_t>(i)]);
        GunShots shots;
        CHECK(shots.Current(kHead, 0).empty());
        shots.Fire(kHand, kTarget, style, 0);
        const auto first = shots.Current(kHead, 10 * kMs);
        REQUIRE(!first.empty());
        bool hit = false;
        float nearest = 100.0f;
        for (int64_t t = 10; t < 3000; t += 8) {
            for (const ShotQuad& q : shots.Current(kHead, t * kMs)) {
                CHECK((std::isfinite(q.width) && std::isfinite(q.pose.position.z)));
                CHECK((q.x >= 0 && q.x + q.w <= kShotArtW && q.y + q.h <= kShotArtH));
                if (q.w == kHitSize && q.width > 0.001f) {
                    hit = true;
                    CHECK(Input::Length(q.pose.position - kTarget) < 1e-4f);
                } else if (q.width > 0.001f) {
                    nearest = std::min(nearest, Input::Length(q.pose.position - kTarget));
                    // never past the target
                    CHECK(Input::Length(q.pose.position - kHand) <=
                          Input::Length(kTarget - kHand) + 1e-3f);
                }
            }
        }
        CHECK(hit);
        CHECK(nearest < Input::Length(kTarget - kHand));
        CHECK(shots.Current(kHead, 5000 * kMs).empty());
    }
}

TEST_CASE("Shots: they keep their places, and there are never more than four",
          "[frame_xr][lightgun]") {
    const bool few = GENERATE(false, true);
    GunShots shots;
    shots.SetFew(few);
    for (int64_t t = 0; t < 4000; t += 8) {
        if (t % 56 == 0 && t < 2000) {
            shots.Fire(kHand, kTarget, ShotStyle::Tracer, t * kMs);
        }
        const auto now = shots.Current(kHead, t * kMs);
        CHECK(now.size() <= static_cast<std::size_t>(few ? 2 : GunShots::kFlying + GunShots::kHits));
        // hits first, then the shots flying
        CHECK(std::is_partitioned(now.begin(), now.end(),
                                  [](const ShotQuad& q) { return q.w == kHitSize; }));
    }
    shots.Fire(kHand, kTarget, ShotStyle::None, 4000 * kMs);
    shots.Fire(kHand, kHand, ShotStyle::Tracer, 4000 * kMs);
    CHECK(shots.Current(kHead, 4001 * kMs).empty());
}

TEST_CASE("Play Space: the scenery is around the picture, not over it",
          "[frame_xr][lightgun]") {
    const PlaySpace space = GENERATE(PlaySpace::DuckHunt, PlaySpace::OldWest);
    const auto art = PlaySpaceArt(space);
    REQUIRE(art.size() == static_cast<std::size_t>(kSpaceArtW * kSpaceArtH) * 4);
    CHECK(PlaySpaceScene(PlaySpace::None, {}).empty());
    CHECK(PlaySpaceScene(space, {}).empty());
    for (const float curve : {0.0f, 1.2f, 3.0f}) {
        Input::PanelQuad screen{{{0, 0, 0, 1}, {0, 1.5f, -2.0f}}, 1.6f, 1.2f, true, curve};
        const auto scene = PlaySpaceScene(space, screen);
        REQUIRE(scene.size() == kSceneQuads);
        const float half =
            curve > 0.0f ? curve * std::sin(screen.width_m * 0.5f / curve) : screen.width_m * 0.5f;
        for (const SceneQuad& q : scene) {
            CHECK((q.x >= 0 && q.y >= 0 && q.x + q.w <= kSpaceArtW && q.y + q.h <= kSpaceArtH));
            CHECK(Drawn(art, kSpaceArtW, q.x, q.y, q.w, q.h));
            const Vec3f side = Input::Rotate(q.pose.orientation, {q.width * 0.5f, 0, 0});
            const float x0 = q.pose.position.x - side.x, x1 = q.pose.position.x + side.x;
            const float top = q.pose.position.y + q.height * 0.5f;
            const bool beside = x1 <= -half + 0.05f || x0 >= half - 0.05f;
            const bool below = top - q.height * 0.1f <= 1.5f - 0.6f + 1e-3f; // 2 of 20 rows empty
            CHECK((beside || below));
            CHECK(q.pose.position.z > -2.0f); // in front of the screen's plane
        }
    }
}

TEST_CASE("Play Space: which games have one, by their file's name", "[frame_xr][lightgun]") {
    using FrameCores::PlaySpaceOf;
    for (const char* name : {"Duck Hunt (World)", "duck_hunt",
                             "Super Mario Bros. + Duck Hunt (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::DuckHunt);
    }
    for (const char* name : {"Wild Gunman (World) (Rev A)", "Mad Dog McCree (U)", "maddog2",
                             "Mad Dog II - The Lost Gold (U)", "Tin Star (USA)",
                             "Lethal Enforcers II - Gun Fighters (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::OldWest);
    }
    for (const char* name : {"", "Lethal Enforcers (USA)", "Hogan's Alley (World)", "Duck Tales"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::None);
    }
}
