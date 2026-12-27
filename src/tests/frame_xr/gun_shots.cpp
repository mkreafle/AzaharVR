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
    const PlaySpace space = GENERATE(PlaySpace::DuckHunt, PlaySpace::OldWest, PlaySpace::FutureWar, PlaySpace::Space,
                                     PlaySpace::City, PlaySpace::Zombies, PlaySpace::Fair, PlaySpace::Lobby,
                                     PlaySpace::Hangar, PlaySpace::Concert, PlaySpace::Jungle);
    const auto art = PlaySpaceArt(space);
    REQUIRE(art.size() == static_cast<std::size_t>(kSpaceArtW * kSpaceArtH) * 4);
    CHECK(PlaySpaceScene(PlaySpace::None, {}).empty());
    // the setting: Automatic, Off, then one name for each scene
    CHECK(PlaySpaceFor(0, space) == space);
    CHECK(PlaySpaceFor(0, PlaySpace::None) == PlaySpace::None);
    CHECK(PlaySpaceFor(1, space) == PlaySpace::None);
    CHECK(PlaySpaceFor(static_cast<uint32_t>(space) + 1, PlaySpace::None) == space);
    CHECK(PlaySpaceFor(99, space) == space);
    CHECK(kPlaySpaceNames.size() == static_cast<std::size_t>(PlaySpace::Jungle) + 2);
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

TEST_CASE("Play Space: what drifts under the screen has no end, and nothing else moves",
          "[frame_xr][lightgun]") {
    const PlaySpace space = GENERATE(PlaySpace::FutureWar, PlaySpace::Space, PlaySpace::Zombies);
    const auto art = PlaySpaceArt(space);
    const Input::PanelQuad screen{{{0, 0, 0, 1}, {0, 1.5f, -2.0f}}, 1.6f, 1.2f, true, 0.0f};
    const auto first = PlaySpaceScene(space, screen, 0.0);
    const auto pixel = [&](int x, int y) {
        const auto* const p = &art[static_cast<std::size_t>(y * kSpaceArtW + x) * 4];
        return std::array<int, 4>{p[0], p[1], p[2], p[3]};
    };
    int lowest = kSpaceArtW, highest = 0;
    for (double t = 0.0; t < 90.0; t += 0.05) {
        const auto scene = PlaySpaceScene(space, screen, t);
        REQUIRE(scene.size() == kSceneQuads);
        for (std::size_t i = 0; i < scene.size(); i++) { // only the window moves, never its size
            REQUIRE((scene[i].w == first[i].w && scene[i].h == first[i].h &&
                     scene[i].y == first[i].y && scene[i].width == first[i].width &&
                     scene[i].pose.position.x == first[i].pose.position.x));
            REQUIRE((i == 2 || scene[i].x == first[i].x));
        }
        REQUIRE((scene[2].x >= 0 && scene[2].x + scene[2].w <= kSpaceArtW));
        lowest = std::min(lowest, scene[2].x);
        highest = std::max(highest, scene[2].x);
    }
    CHECK(highest - lowest > 300);
    // The picture is the same again where the window starts over.
    const SceneQuad& strip = first[2];
    const int period = highest - lowest + 1;
    int differ = 0, thin = 0;
    for (int y = strip.y; y < strip.y + strip.h; y++) {
        for (int x = strip.x; x < strip.x + strip.w; x++) {
            differ += pixel(x, y) != pixel(x + period, y);
            const int a = pixel(x, y)[3];
            thin += a > 0 && a < 255;
        }
    }
    CHECK(period == 384);
    CHECK(differ == 0);
    CHECK((space != PlaySpace::FutureWar || thin > 1000)); // see-through smoke
}

TEST_CASE("Play Space: which games have one, by their file's name", "[frame_xr][lightgun]") {
    using FrameCores::PlaySpaceOf;
    for (const char* name : {"Duck Hunt (World)", "duck_hunt",
                             "Super Mario Bros. + Duck Hunt (USA)", "pc_duckh", "claypign", "Yoshi's Safari (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::DuckHunt);
    }
    for (const char* name : {"Wild Gunman (World) (Rev A)", "Mad Dog McCree (U)", "maddog2",
                             "Mad Dog II - The Lost Gold (U)", "Tin Star (USA)",
                             "Lethal Enforcers II - Gun Fighters (USA)", "le2u", "pc_wgnmn", "Lone Ranger, The (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::OldWest);
    }
    for (const char* name : {"T2 - The Arcade Game (USA)", "T2 ; The Arcade Game", "term2",
                             "Terminator 2 - The Arcade Game (USA, Europe)", "Metal Combat - Falcon's Revenge (USA)", "sgunner2"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::FutureWar);
    }
    for (const char* name : {"X Zone (Japan, USA)", "X-Zone", "To the Earth (USA)", "spacegun"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Space);
    }
    for (const char* name : {"Terminator 2 - Judgment Day (USA)", "Terminator, The (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Lobby);
    }
    for (const char* name : {"Lethal Enforcers (USA)", "lethalen", "Hogan's Alley (World)", "Crime Patrol (USA)", "hogalley", "pc_hgaly", "vsgshoe", "undrfiru"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::City);
    }
    for (const char* name : {"Corpse Killer (USA)", "zombraid", "bbusters", "cryptklr"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Zombies);
    }
    for (const char* name : {"ptblank", "lethalj", "carnevil", "zeropnt2", "Super Scope 6 (USA)", "Barker Bill's Trick Shooting (USA)", "Shooting Range (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Fair);
    }
    for (const char* name : {"area51", "area51t", "a51mxr3k", "Area 51", "alien3"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Hangar);
    }
    for (const char* name : {"revx", "revxp5", "Revolution X (USA)"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Concert);
    }
    for (const char* name : {"opwolf", "opwolf3u", "Operation Wolf (USA) (Rev 0A)", "Operation Thunderbolt (USA)", "combat", "jpark"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Jungle);
    }
    // One that is not in the lists waits in the lobby
    for (const char* name : {"", "timecris", "Hunt for Red October, The (USA)", "Duck Tales"}) {
        CHECK(PlaySpaceOf(name) == PlaySpace::Lobby);
    }
}

TEST_CASE("Light gun: only Time Crisis has a pedal", "[frame_xr][gun]") {
    for (const char* name : {"timecris", "timecrisa", "timecrisj"}) {
        CHECK(FrameCores::HasGunPedal(name));
    }
    for (const char* name : {"", "area51", "opwolf3u", "timecrsa"}) {
        CHECK_FALSE(FrameCores::HasGunPedal(name));
    }
}

TEST_CASE("Laser Line: off in the games with a sight of their own", "[frame_xr][gun]") {
    using FrameCores::HasOwnSight;
    for (const char* name : {"alien3", "jpark", "term2", "revx", "opwolf3u", "Corpse Killer (USA) (32X CD)"}) {
        CHECK(HasOwnSight(name));
    }
    // none in play; or one that moves only with a shot
    for (const char* name : {"zombraid", "area51", "sgunner", "", "Duck Hunt (World)",
                             "T2 - The Arcade Game (USA)", "Revolution X (USA)"}) {
        CHECK_FALSE(HasOwnSight(name));
    }
}
