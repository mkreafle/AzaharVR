// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// 3D Play Spaces (scene_3d.h): the meadow, the future war and deep space.

#include "frame_xr/vis/scene_kit.h"

namespace FrameXr::Vis {

using namespace Kit;

namespace {

constexpr TownTile T(int n) {
    return static_cast<TownTile>(n);
}

/// Specks of three shades over soft patches.
void Earth(Page page, Rgb body, Rgb dark, Rgb light, int every, int soft) {
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const uint32_t h = Hash(x, y) % static_cast<uint32_t>(every);
            page.Dot(x, y, h == 0 ? dark : h == 1 ? light : body,
                     (static_cast<int>(Clouds(x, y) * 5.0f) - 2) * soft);
        }
    }
}

// ---- The meadow ----

constexpr TownTile kGrass = T(0), kWater = T(1), kWood = T(2), kStone = T(3), kRoof = T(4),
                   kPath = T(5);

void Tree(Builder& b, float x, float z, float size, int seed) {
    b.Block(x, 0, z, 0.5f * size, 2.4f * size, 0.5f * size, kWood, kWood);
    const auto leaves = [seed](float i, float j, float k) -> char {
        const float n = Chance(static_cast<int>(i * 5 + 9) + seed * 37,
                               static_cast<int>(j * 5 + 9) * 31 + static_cast<int>(k * 5 + 9));
        return n + j * 0.35f > 0.8f ? 'l' : n - j * 0.3f < 0.25f ? 'd' : 'g';
    };
    const float c = 0.24f * size;
    b.Ball({x, 3.5f * size, z}, 1.55f * size, c, leaves);
    b.Ball({x - 0.95f * size, 2.71f * size, z + 0.437f * size}, 0.95f * size, c * 0.98f, leaves);
    b.Ball({x + 0.913f * size, 2.63f * size, z - 0.323f * size}, 1.0f * size, c * 1.03f, leaves);
    b.Shade({x - 1.2f * size, 2.4f * size, z - 1.2f * size},
            {x + 1.2f * size, 4.6f * size, z + 1.2f * size});
}

void Bush(Builder& b, float x, float z, float r, int seed) {
    const auto leaves = [seed](float i, float j, float k) -> char {
        const float n = Chance(static_cast<int>(i * 4 + 9) + seed * 41,
                               static_cast<int>(j * 4 + 9) * 29 + static_cast<int>(k * 4 + 9));
        return n + j * 0.4f > 0.85f ? 'l' : n < 0.3f ? 'd' : 'g';
    };
    b.Ball({x, r * 0.45f, z}, r, 0.16f, leaves, {1.0f, 0.75f, 0.9f});
    b.Ball({x + r * 0.963f, r * 0.31f, z + r * 0.267f}, r * 0.65f, 0.157f, leaves);
    b.Shade({x - r * 0.7f, 0, z - r * 0.6f}, {x + r * 0.7f, r, z + r * 0.6f});
}

void Cloud(Builder& b, float x, float y, float z, float r) {
    const auto white = [](float, float j, float) -> char { return j < -0.35f ? 's' : 'w'; };
    b.Ball({x, y, z}, r, r * 0.25f, white, {1.0f, 0.55f, 0.7f});
    b.Ball({x - r * 1.1f, y - r * 0.12f, z + r * 0.1f}, r * 0.7f, r * 0.24f, white, {1.0f, 0.55f, 0.7f});
    b.Ball({x + r * 1.05f, y - r * 0.08f, z - r * 0.1f}, r * 0.8f, r * 0.23f, white, {1.0f, 0.5f, 0.7f});
}

} // namespace

Scene3d MakeMeadow() {
    SceneLook look;
    look.sun = {0.45f, 0.72f, 0.50f};
    look.sunlight = {1.10f, 1.00f, 0.74f};
    look.from_sky = {0.52f, 0.64f, 0.80f};
    look.from_ground = {0.34f, 0.42f, 0.24f};
    look.sky = {{{0.52f, 0.77f, 0.95f}, {0.30f, 0.60f, 0.93f}, {0.15f, 0.42f, 0.86f}, {0.07f, 0.26f, 0.72f}}};
    look.sun_glow = {0.25f, 0.22f, 0.10f};
    look.sun_disc = {1.0f, 0.97f, 0.75f};
    look.sun_height = 0.8f;
    look.fog = {0.72f, 0.84f, 0.92f};
    look.fog_thick = 0.32f;
    look.fog_height = 0.35f;
    look.haze = {0.46f, 0.70f, 0.90f};
    look.haze_rate = 0.0055f;
    look.move = R"(
if (kind == 1) p.x += 9.0 * sin(t * 0.0251327);                      // clouds
if (kind == 2) p.y += 0.03 * sin(t * 1.2566371 + p.x * 0.7);         // ducks on the water
if (kind == 3) {                                                     // the mill's sails
    float a = t * 0.3141593;
    vec2 c = vec2(-13.0, 9.0), q = p.xy - c;
    p.xy = c + vec2(q.x * cos(a) - q.y * sin(a), q.x * sin(a) + q.y * cos(a));
})";
    Builder b{look};
    b.Ink('g', {40, 156, 44});
    b.Ink('d', {20, 110, 40});
    b.Ink('l', {132, 212, 64});
    b.Ink('w', {252, 252, 252});
    b.Ink('s', {196, 220, 248});
    b.Ink('p', {248, 96, 136});
    b.Ink('Y', {252, 212, 56});
    b.Ink('v', {160, 104, 232});
    b.Ink('b', {120, 72, 32});
    b.Ink('c', {232, 220, 196});
    b.Ink('k', {24, 28, 36});
    b.Ink('G', {24, 124, 72});
    b.Ink('o', {240, 148, 32});
    b.Ink('B', {140, 100, 68});
    b.Ground(kGrass);
    int seed = 0;
    for (const auto& [x, z, s] : {std::array{-6.6f, -6.5f, 1.25f}, std::array{8.6f, -11.0f, 1.45f},
                                  std::array{-10.0f, -14.5f, 1.6f}, std::array{5.6f, -21.0f, 1.3f},
                                  std::array{-5.4f, -25.5f, 1.2f}, std::array{14.5f, -5.0f, 1.5f},
                                  std::array{-12.0f, 1.5f, 1.4f}, std::array{7.4f, 7.0f, 1.35f},
                                  std::array{-6.2f, 9.5f, 1.3f}, std::array{1.5f, 14.0f, 1.5f},
                                  std::array{17.0f, -22.0f, 1.7f}, std::array{-19.0f, -8.0f, 1.7f}}) {
        Tree(b, x, z, s, seed++);
    }
    for (const auto& [x, z, r] : {std::array{-3.9f, -4.4f, 0.7f}, std::array{4.0f, -7.8f, 0.85f},
                                  std::array{-4.6f, -10.0f, 0.9f}, std::array{5.4f, -14.6f, 0.9f},
                                  std::array{-3.8f, -17.0f, 0.8f}, std::array{4.6f, 2.8f, 0.8f},
                                  std::array{-4.4f, 3.4f, 0.75f}, std::array{-3.2f, -28.0f, 1.1f}}) {
        Bush(b, x + 0.0137f, z + 0.0171f, r, seed++);
    }
    // The pond with its stones, reeds and ducks.
    for (int i = 0; i < 12; i++) { // rows, each as wide as the ring of stones is there
        const float z = -2.633f + 0.4389f * static_cast<float>(i), mid = (z + 0.2194f) / 2.75f;
        const float half = 2.93f * std::sqrt(1.0f - mid * mid);
        b.Solid({6.8f - half, 0, -3.9f + z}, {6.8f + half, 0.012f, -3.9f + z + 0.4389f}, kWater, kWater,
                false, false);
    }
    for (int i = 0; i < 24; i++) {
        const float a = static_cast<float>(i) * 0.2617994f, r = 0.26f + 0.2f * Chance(i, 5);
        const float x = 6.8f + std::cos(a) * 2.95f, z = -3.9f + std::sin(a) * 2.75f;
        b.Block(x, 0, z, r * 1.5f, r, r * 1.2f + 0.01f * static_cast<float>(i), kStone, kStone);
    }
    b.kind = 2;
    const std::vector<std::string_view> duck{"    GG   ", "    GkG  ", "    GGoo ", "    ww   ", "B  BBBB  ",
                                             "BBcccBB  ", " ccccccc ", "  ccccc  "};
    b.Sprite({6.3f, -0.02f, -3.0f}, 0.07f, 4, duck, 0);
    b.Sprite({7.5f, -0.02f, -4.4f}, 0.07f, 4, duck, 2);
    b.Sprite({5.5f, -0.02f, -4.8f}, 0.055f, 4, duck, 0);
    b.kind = 0;
    for (int i = 0; i < 9; i++) {
        const float x = 8.1f + Chance(i, 1) * 1.0f, z = -5.0f - Chance(i, 2) * 0.9f;
        b.Sprite({x, 0, z}, 0.06f + 0.003f * static_cast<float>(i), 1,
                 {"b", "b", "b", "b", "d", "d", "g", "d", "g", "g", "g", "d", "g", "g", "g", "g"});
    }
    // Flowers and tufts, not where the player and the screen are.
    const std::vector<std::vector<std::string_view>> flowers{
        {" p ", "pYp", " p ", " g ", " gl", "lg ", " g "},
        {" w ", "wYw", " w ", " g ", "lg ", " g "},
        {" v ", "vYv", " v ", " gl", " g ", "lg ", " g ", " g "},
        {"l   l ", "g l g ", "gdg gl", "lg dgg", "dggdgd"},
        {" l  l", "lg gg", "gd gd", "dgggd"}};
    for (int i = 0; i < 120; i++) {
        const float x = (Chance(i, 11) - 0.5f) * 20.0f, z = 6.0f - Chance(i, 12) * 30.0f;
        if (std::abs(x) < 2.5f || (x > 3.6f && x < 10.2f && z < -0.6f && z > -7.4f)) {
            continue;
        }
        const auto kind = static_cast<std::size_t>(Chance(i, 13) * 5.99f);
        b.Sprite({x, 0.0003f * static_cast<float>(i), z}, 0.055f + 0.02f * Chance(i, 14), 1, flowers[std::min<std::size_t>(kind, 4)], i % 4);
    }
    // A fence, the windmill, and hills far off.
    for (int i = 0; i < 12; i++) {
        const float x = -17.0f + static_cast<float>(i) * 1.8f;
        if (std::abs(x) < 2.4f) {
            continue;
        }
        b.Block(x, 0, -30.5f, 0.18f, 1.2f, 0.18f, kWood, kWood);
    }
    for (const float y : {0.45f, 0.9f}) {
        b.Solid({-17.3f, y, -30.55f}, {-2.6f, y + 0.12f, -30.45f}, kWood, kWood, true);
    }
    for (int i = 0; i < 6; i++) {
        const float w = 4.6f - 0.36f * static_cast<float>(i);
        b.Block(-13.0f, 1.5f * static_cast<float>(i), -36.0f, w, 1.5f, w, kStone, kRoof);
    }
    for (int i = 0; i < 4; i++) {
        const float w = 3.2f - 0.7f * static_cast<float>(i);
        b.Block(-13.0f, 9.0f + 0.6f * static_cast<float>(i), -36.0f, w, 0.6f, w, kRoof, kRoof, true);
    }
    b.kind = 3;
    b.Cubes({-13.0f - 17 * 0.35f, 9.0f - 17 * 0.35f, -33.9f}, 0.35f, {34, 34, 1}, [](int i, int j, int) -> char {
        const int x = i < 17 ? 16 - i : i - 17, y = j < 17 ? 16 - j : j - 17;
        const bool beam = std::min(x, y) == 0;
        const bool cloth = (i >= 17 && j < 17 && x > 2 && y < 5) || (i < 17 && j >= 17 && x > 2 && y < 5) ||
                           (j >= 17 && i >= 17 && y > 2 && x < 5) || (j < 17 && i < 17 && y > 2 && x < 5);
        return beam ? 'b' : cloth && (x + y) % 4 ? 'c' : char{0};
    });
    b.kind = 0;
    b.cell = 9.0f;
    const auto hill = [](float i, float, float k) -> char {
        return Chance(static_cast<int>(i * 6 + 9), static_cast<int>(k * 6 + 9)) > 0.55f ? 'g' : 'd';
    };
    for (const auto& [x, z, r, h] :
         {std::array{-48.0f, -88.0f, 34.0f, 0.42f}, std::array{12.0f, -108.0f, 44.0f, 0.36f},
          std::array{68.0f, -84.0f, 32.0f, 0.5f}, std::array{98.0f, 8.0f, 30.0f, 0.45f},
          std::array{-100.0f, 0.0f, 36.0f, 0.4f}, std::array{20.0f, 104.0f, 40.0f, 0.4f}}) {
        b.Ball({x, -2.0f - 0.004f * x, z}, r, 2.4f, hill, {1.0f, h, 0.6f});
    }
    b.kind = 1;
    for (const auto& [x, y, z, r] :
         {std::array{-34.0f, 34.0f, -70.0f, 10.0f}, std::array{30.0f, 40.0f, -82.0f, 12.0f},
          std::array{2.0f, 56.0f, -60.0f, 9.0f}, std::array{70.0f, 36.0f, -10.0f, 11.0f},
          std::array{-72.0f, 42.0f, 6.0f, 12.0f}, std::array{10.0f, 44.0f, 74.0f, 12.0f}}) {
        Cloud(b, x, y, z, r);
    }
    b.kind = 0;
    auto pages = Pages(b.colours);
    Earth({pages, kGrass}, {72, 164, 52}, {48, 132, 44}, {124, 200, 72}, 22, 8);
    Earth({pages, kPath}, {200, 164, 108}, {168, 128, 80}, {224, 196, 140}, 30, 7);
    Page(pages, kWood).Boards({150, 100, 58}, {96, 58, 32});
    Page(pages, kRoof).Boards({184, 72, 52}, {128, 44, 36});
    Page water(pages, kWater), stone(pages, kStone);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const float c = Clouds(x, (y * 2) % kN);
            water.Dot(x, y, c > 0.62f ? Rgb{148, 212, 248} : c > 0.5f ? Rgb{72, 152, 224} : Rgb{44, 116, 204});
            const bool gap = y % 16 == 15 || (x + y / 16 % 2 * 11) % 22 == 21;
            stone.Dot(x, y, gap ? Rgb{132, 128, 124} : Rgb{196, 192, 184},
                      static_cast<int>(Hash((x + y / 16 % 2 * 11) / 22, y / 16) % 25) - 12);
        }
    }
    return {Finish(b, look), std::move(pages), look};
}

// ---- The future war ----

namespace {

constexpr TownTile kAsh = T(0), kConcrete = T(1), kHole = T(2), kBurning = T(3), kRust = T(4),
                   kRuin = T(5);

/// What is left of a house between two corners: pillars of many heights, holes for windows on the
/// side to the street.
void Ruined(Builder& b, float x0, float x1, float z0, float z1, float high, int seed) {
    constexpr float kStep = 1.6f;
    const bool left = x1 < 0.0f;
    const int nx = std::max(1, static_cast<int>((x1 - x0) / kStep));
    const int nz = std::max(1, static_cast<int>((z1 - z0) / kStep));
    for (int i = 0; i < nx; i++) {
        for (int k = 0; k < nz; k++) {
            const bool front = left ? i == nx - 1 : i == 0;
            const float edge = static_cast<float>(std::min(k, nz - 1 - k)) / static_cast<float>(nz);
            const float h = high * std::clamp(0.25f + edge * 0.9f + (Chance(seed * 97 + i * 13, k) - 0.35f) * 0.6f,
                                              0.12f, 1.0f);
            const float x = x0 + static_cast<float>(i) * kStep, z = z0 + static_cast<float>(k) * kStep;
            b.Solid({x, 0, z}, {x + kStep, h, z + kStep}, kConcrete, kConcrete);
            for (int f = 0; front && static_cast<float>(f) * 2.7f + 2.6f < h; f++) {
                const float y = 0.8f + static_cast<float>(f) * 2.7f;
                const bool burns = Chance(seed * 31 + k, f + 70) > 0.84f;
                const float at = left ? x + kStep + 0.03f : x - 0.03f;
                b.Whole({at, y, left ? z + kStep - 0.2f : z + 0.2f}, {0, 0, left ? -1.2f : 1.2f}, {0, 1.5f, 0},
                        burns ? kBurning : kHole, burns ? 1.3f : 0.0f);
            }
        }
    }
}

} // namespace

Scene3d MakeFutureWar() {
    SceneLook look;
    look.sun = {0.50f, 0.62f, 0.30f};
    look.sunlight = {0.26f, 0.33f, 0.56f};
    look.from_sky = {0.20f, 0.23f, 0.40f};
    look.from_ground = {0.15f, 0.11f, 0.13f};
    look.sky = {{{0.30f, 0.085f, 0.045f}, {0.11f, 0.045f, 0.085f}, {0.028f, 0.028f, 0.075f}, {0.008f, 0.010f, 0.035f}}};
    look.sun_glow = {0.03f, 0.04f, 0.07f};
    look.sun_disc = {0.62f, 0.68f, 0.82f};
    look.sun_height = 0.5f;
    look.sun_size = 0.003f;
    look.stars = 0.05f;
    look.fog = {0.17f, 0.16f, 0.21f};
    look.fog_thick = 0.85f;
    look.fog_height = 0.6f;
    look.haze = {0.10f, 0.04f, 0.05f};
    look.haze_rate = 0.014f;
    look.move = R"(
if (kind == 1) {                                                     // fire
    p.x += 0.05 * sin(t * 9.424778 + p.y * 5.0);
    p.y += 0.05 * sin(t * 12.566371 + p.x * 3.0);
}
if (kind == 2) {                                                     // the machine on patrol
    float a = t * 0.1256637;
    p.x += 7.0 * sin(a);
    p.y += 0.6 * sin(a * 3.0);
}
if (kind == 3) {
    float a = t * 0.0628319 + 2.0;
    p.x += 24.0 * sin(a);
})";
    Builder b{look};
    b.Ink('y', {252, 224, 96}, 1.9f);
    b.Ink('o', {248, 112, 24}, 1.5f);
    b.Ink('m', {92, 100, 128});
    b.Ink('d', {52, 56, 76});
    b.Ink('l', {150, 160, 188});
    b.Ink('r', {252, 40, 32}, 1.8f);
    b.Ink('c', {140, 220, 252}, 1.7f);
    b.Ink('w', {220, 216, 200});
    b.Ink('k', {22, 20, 28});
    b.Ink('R', {148, 76, 44});
    b.Ink('D', {92, 48, 36});
    b.Ground(kAsh);
    Ruined(b, -12.4f, -6.0f, -13.0f, -1.8f, 11.0f, 1);
    Ruined(b, -13.2f, -6.8f, -27.5f, -16.3f, 14.0f, 2);
    Ruined(b, 6.4f, 12.8f, -12.6f, -3.0f, 8.0f, 3);
    Ruined(b, 5.8f, 12.2f, -29.0f, -16.2f, 13.0f, 4);
    Ruined(b, -13.0f, -6.6f, 3.0f, 12.6f, 7.0f, 5);
    Ruined(b, 6.6f, 13.0f, 2.0f, 13.2f, 9.0f, 6);
    Ruined(b, -7.0f, -0.6f, -44.0f, -39.2f, 9.0f, 7);
    // Wrecks, a tank, barriers and what lies around.
    const std::vector<std::string_view> car{"     DDDDDDD       ", "    D  D   DD      ", "   RD  D    DR     ",
                                            " RRRRRRRRRRRRRRRRR ", "RRRDRRRRRRRRRDRRRRR", "DRkkkRRRRRRRRkkkRRD",
                                            "  kkk        kkk   "};
    b.Sprite({-4.1f, 0, -6.4f}, 0.23f, 8, car, 1);
    b.Sprite({4.3f, 0, -17.2f}, 0.23f, 8, car, 3);
    const std::vector<std::string_view> tank{"         mmmmmm          ", "        mmrmmmmm         ",
                                             "dddddddddmmmmmmmm        ", "      lmmmmmmmmmmmmm     ",
                                             "  lmmmmmmmmmmmmmmmmmmmm  ", " dddddddddddddddddddddd  ",
                                             "dkkdkkdkkdkkdkkdkkdkkddd ", " dddddddddddddddddddddd  "};
    b.Sprite({4.7f, 0, -9.4f}, 0.24f, 10, tank, 1);
    b.Shade({3.6f, 0, -12.0f}, {5.8f, 1.4f, -6.8f});
    b.Shade({-5.0f, 0, -8.4f}, {-3.2f, 1.1f, -4.4f});
    const std::vector<std::string_view> trap{"l     m", " l   m ", "  l m  ", "   d   ", "  m l  ", " m   l ", "m     l"};
    for (const auto& [x, z] : {std::pair{-3.0f, -10.6f}, std::pair{3.1f, -14.0f}, std::pair{-3.4f, -15.2f},
                               std::pair{3.4f, 3.4f}, std::pair{-3.6f, 1.6f}, std::pair{2.8f, -26.0f}}) {
        b.Sprite({x, 0, z}, 0.15f, 1, trap, 0);
        b.Sprite({x + 0.02f, 0.02f, z + 0.02f}, 0.15f, 1, trap, 1);
    }
    for (int i = 0; i < 90; i++) {
        const float side = i % 2 ? 1.0f : -1.0f;
        const float x = side * (2.7f + Chance(i, 21) * 3.0f), z = 5.0f - Chance(i, 22) * 34.0f;
        const float s = 0.14f + 0.4f * Chance(i, 23) * Chance(i, 24);
        if (std::abs(x - 2.8f) < 0.8f && std::abs(z + 26.0f) < 0.8f) {
            continue; // the tank trap there
        }
        b.Block(x, 0, z, s * 1.4f, s * (0.5f + 0.5f * Chance(i, 25)) + 0.0013f * static_cast<float>(i), s, i % 5 == 0 ? kRust : kConcrete, kConcrete);
    }
    const std::vector<std::string_view> skull{" wwwww ", "wwwwwww", "wkkwkkw", "wkkwkkw", "wwwkwww", " wwwww ", " wkwkw "};
    for (const auto& [x, z, t] : {std::tuple{-2.7f, -3.9f, 0}, std::tuple{2.9f, -5.2f, 0}, std::tuple{-3.1f, -8.9f, 1},
                                  std::tuple{3.0f, -21.0f, 3}}) {
        b.Sprite({x, 0, z}, 0.05f, 5, skull, t);
    }
    for (const auto& [x, y, z, s] :
         {std::array{-4.1f, 1.0f, -5.6f, 0.17f}, std::array{4.6f, 0.0f, -13.6f, 0.2f}, std::array{-5.2f, 0.0f, -14.6f, 0.24f},
          std::array{5.2f, 0.0f, -1.2f, 0.16f}, std::array{4.3f, 0.9f, -18.0f, 0.18f}, std::array{-5.0f, 0.0f, 4.2f, 0.2f},
          std::array{-4.0f, 0.0f, -31.0f, 0.4f}}) {
        b.Fire({x, y, z}, s, 1, {1.9f, 0.75f, 0.20f}, 2.6f);
    }
    // The machines overhead.
    const std::vector<std::string_view> flyer{"   dd                 dd   ", " dmmmd             dmmmd ", "dmllmmdddmmmmmmmdddmmllmd",
                                              " dmmmddmmllllllmmmddmmmd ", "  ddd dmrrmmmrrmmd ddd  ", "  ccc  dmmmmmmmmd  ccc  ",
                                              "         ddccdd         "};
    b.kind = 2;
    b.Sprite({3.0f, 13.0f, -34.0f}, 0.34f, 9, flyer, 0);
    b.kind = 3;
    b.Sprite({-6.0f, 26.0f, -62.0f}, 0.5f, 9, flyer, 0);
    b.kind = 0;
    // The dead city on the horizon.
    b.cell = 12.0f;
    for (int i = 0; i < 40; i++) {
        const float a = static_cast<float>(i) * 0.1570796f, r = 62.0f + 34.0f * Chance(i, 31);
        const float w = 6.0f + 7.0f * Chance(i, 32), h = 8.0f + 26.0f * Chance(i, 33) * Chance(i, 34);
        b.Solid({std::sin(a) * r - w * 0.5f, 0, std::cos(a) * r - w * 0.4f},
                {std::sin(a) * r + w * 0.5f, h, std::cos(a) * r + w * 0.4f}, kRuin, kConcrete, false, false);
    }
    auto pages = Pages(b.colours);
    Earth({pages, kAsh}, {104, 100, 116}, {68, 64, 80}, {148, 144, 156}, 16, 9);
    Earth({pages, kConcrete}, {140, 142, 160}, {92, 92, 112}, {176, 178, 192}, 26, 9);
    Earth({pages, kRust}, {148, 80, 48}, {96, 48, 36}, {188, 116, 72}, 12, 10);
    Page concrete(pages, kConcrete), hole(pages, kHole), burning(pages, kBurning), ruin(pages, kRuin);
    for (int i = 0; i < 26; i++) { // cracks
        concrete.Dot(8 + i, 20 + static_cast<int>(Hash(i, 3) % 3) + i / 2, {72, 72, 92});
        concrete.Dot(52 - i / 3, 30 + i, {84, 84, 104});
    }
    for (Page* page : {&hole, &burning}) {
        page->Framed(0, 0, kN, kN, {70, 70, 88}, page == &hole ? Rgb{16, 15, 22} : Rgb{248, 120, 28}, 5);
        page->Box(30, 5, 3, 22, {60, 58, 74});
        page->Box(5, 30, 17, 3, {60, 58, 74});
    }
    for (int x = 5; x < 59; x++) {
        const int h = 18 + static_cast<int>(Hash(x / 4, 9) % 22);
        burning.Box(x, 59 - h, 1, h, {252, 212, 88});
    }
    ruin.Box(0, 0, kN, kN, {60, 56, 76});
    for (int y = 4; y < kN; y += 12) {
        for (int x = 4; x < kN; x += 10) {
            ruin.Box(x, y, 5, 7, Hash(x, y) % 9 == 0 ? Rgb{240, 110, 40} : Rgb{24, 22, 34});
        }
    }
    return {Finish(b, look), std::move(pages), look};
}

// ---- Deep space ----

namespace {

constexpr TownTile kDeck = T(0), kHull = T(1), kPanelTile = T(2), kStripe = T(3), kGrid = T(4);

} // namespace

Scene3d MakeDeepSpace() {
    SceneLook look;
    look.sun = {0.55f, 0.48f, 0.62f};
    look.sunlight = {1.45f, 1.36f, 1.20f};
    look.from_sky = {0.17f, 0.20f, 0.34f};
    look.from_ground = {0.10f, 0.12f, 0.24f};
    look.sky = {{{0.030f, 0.020f, 0.070f}, {0.018f, 0.014f, 0.050f}, {0.010f, 0.010f, 0.034f}, {0.004f, 0.005f, 0.020f}}};
    look.sun_glow = {0.30f, 0.26f, 0.18f};
    look.sun_disc = {1.0f, 0.98f, 0.88f};
    look.sun_height = 0.45f;
    look.sun_size = 0.0018f;
    look.stars = 0.20f;
    look.below = true;
    look.fog_thick = 0.0f;
    look.haze = {0.01f, 0.01f, 0.03f};
    look.haze_rate = 0.0f;
    look.move = R"(
if (kind >= 1 && kind <= 6) {                                        // rocks adrift
    float a = t * 0.1256637 + float(kind) * 1.1;
    p += vec3(0.5 * sin(a), 0.7 * sin(a * 2.0), 0.4 * cos(a));
}
if (kind == 7) {                                                     // the saucer
    float a = t * 0.1884956;
    p += vec3(16.0 * sin(a), 2.0 * sin(a * 2.0), 6.0 * cos(a));
}
if (kind == 8) p.y += 0.12 * sin(t * 18.849556 + p.x * 9.0);         // the engine's flame
)";
    Builder b{look};
    b.Ink('a', {216, 136, 76});
    b.Ink('b', {164, 88, 64});
    b.Ink('c', {248, 204, 136});
    b.Ink('r', {204, 184, 228});
    b.Ink('q', {128, 108, 168});
    b.Ink('m', {160, 172, 188});
    b.Ink('n', {104, 114, 138});
    b.Ink('M', {212, 222, 232});
    b.Ink('s', {48, 116, 220});
    b.Ink('g', {64, 168, 88});
    b.Ink('W', {248, 250, 252});
    b.Ink('k', {140, 116, 108});
    b.Ink('K', {92, 74, 80});
    b.Ink('h', {212, 216, 228});
    b.Ink('H', {132, 140, 168});
    b.Ink('R', {216, 60, 48});
    b.Ink('y', {252, 224, 112}, 1.9f);
    b.Ink('o', {248, 128, 40}, 1.7f);
    b.Ink('l', {120, 240, 160}, 1.7f);
    b.Ink('e', {120, 208, 252}, 1.6f);
    b.Ink('P', {52, 96, 200});
    b.Ink('d', {24, 26, 44});
    // The deck the player stands on, its edge lit, a rail around and masts at its corners.
    b.Solid({-6.0f, -0.5f, -11.0f}, {6.0f, 0, 5.0f}, kHull, kDeck, true);
    b.Solid({-6.4f, -0.9f, -11.4f}, {6.4f, -0.5f, 5.4f}, kStripe, kHull, true);
    for (const float x : {-5.9f, 5.9f}) {
        for (int i = 0; i < 9; i++) {
            b.Block(x, 0, 4.8f - 1.95f * static_cast<float>(i), 0.1f, 1.0f, 0.1f, kHull, kHull);
        }
        b.Solid({x - 0.07f, 1.0f, -11.0f}, {x + 0.07f, 1.1f, 5.0f}, kStripe, kStripe, true);
        for (const float z : {-10.7f, 4.6f}) {
            b.Block(x * 0.97f, 0, z, 0.24f, 3.4f, 0.24f, kHull, kHull);
            b.Cubes({x * 0.97f - 0.21f, 3.4f, z - 0.21f}, 0.14f, {3, 3, 3}, [](int, int, int) -> char { return 'e'; });
            b.Light({x * 0.97f, 3.0f, z}, {0.35f, 0.75f, 1.1f}, 2.2f);
        }
    }
    // Consoles with their lamps, and crates.
    const std::vector<std::string_view> desk{" hhhhhhhhhh ", " heeeedllyh ", " heleedlyoh ", " heeeedyllh ", " hhhhhhhhhh ",
                                             "HHHHHHHHHHHH", " HHdHHHHdHH ", " HHdHHHHdHH ", " HHHHHHHHHH ", " dd      dd "};
    b.Sprite({-4.2f, 0, -5.2f}, 0.12f, 5, desk, 1);
    b.Sprite({4.2f, 0, -6.0f}, 0.12f, 5, desk, 3);
    b.Light({-3.6f, 1.2f, -5.2f}, {0.25f, 0.75f, 0.7f}, 1.2f);
    b.Light({3.6f, 1.2f, -6.0f}, {0.25f, 0.75f, 0.7f}, 1.2f);
    b.Block(4.6f, 0, -9.2f, 1.2f, 1.0f, 1.2f, kPanelTile, kPanelTile);
    b.Block(4.7f, 1.0f, -9.1f, 0.8f, 0.7f, 0.8f, kPanelTile, kPanelTile);
    b.Block(-4.7f, 0, -9.0f, 1.1f, 0.9f, 1.1f, kPanelTile, kPanelTile);
    b.Block(4.7f, 0, 2.4f, 1.2f, 1.0f, 1.2f, kPanelTile, kPanelTile);
    // The rocket beside the deck, about to go.
    const auto rocket = [&](float x, float y, float z, float size) {
        b.Cubes({x - size * 7.5f, y, z - size * 7.5f}, size, {15, 44, 15}, [](int i, int j, int k) -> char {
            const int dx = std::abs(i - 7), dz = std::abs(k - 7);
            const float r = std::hypot(static_cast<float>(dx), static_cast<float>(dz));
            const float body = j < 30 ? 4.6f : 4.6f * std::sqrt(static_cast<float>(44 - j) / 14.0f);
            if (r <= body && j > 1) {
                const bool port = j >= 22 && j < 27 && std::min(dx, dz) < 2 && r > 3.4f;
                return port ? 'e' : j > 32 ? 'R' : j % 11 == 5 ? 'H' : 'h';
            }
            return std::min(dx, dz) == 0 && std::max(dx, dz) <= 7 && std::max(dx, dz) + j / 2 <= 9 ? 'R' : char{0};
        });
    };
    rocket(-11.5f, -1.4f, -15.0f, 0.3f);
    b.kind = 8;
    b.Ball({-11.5f, -2.8f, -15.0f}, 1.0f, 0.25f, [](float, float j, float) -> char { return j > 0.0f ? 'y' : 'o'; },
           {1.0f, 1.8f, 1.0f});
    b.kind = 0;
    // The station.
    const V3 st{17.0f, 9.0f, -34.0f};
    b.Solid(st - V3{13, 0.25f, 0.25f}, st + V3{13, 0.25f, 0.25f}, kHull, kHull, true);
    b.Solid(st - V3{1.4f, 4.0f, 1.4f}, st + V3{1.4f, 4.6f, 1.4f}, kHull, kHull, true);
    b.Solid(st - V3{3.4f, 1.3f, 1.7f}, st + V3{3.4f, 1.3f, 1.7f}, kPanelTile, kHull, true);
    for (const float x : {-11.6f, -7.4f, 7.4f, 11.6f}) {
        for (const float y : {-4.6f, 0.7f}) {
            b.Solid(st + V3{x - 1.7f, y, -0.08f}, st + V3{x + 1.7f, y + 3.9f, 0.08f}, kGrid, kGrid, true);
        }
    }
    b.Ball(st + V3{0, 6.0f, 0}, 1.3f, 0.3f, [](float, float j, float) -> char { return j > 0.6f ? 'R' : 'h'; });
    for (int i = 0; i < 5; i++) {
        b.Whole(st + V3{-2.9f + 1.25f * static_cast<float>(i), -0.4f, 1.74f}, {0.7f, 0, 0}, {0, 0.8f, 0}, kStripe, 1.4f);
    }
    // The worlds.
    b.cell = 6.0f;
    b.Ball({-40.0f, 20.0f, -84.0f}, 20.0f, 1.25f, [](float x, float y, float z) -> char {
        const int band = static_cast<int>(std::floor((y + x * 0.18f + 0.05f * std::sin(z * 6.0f)) * 5.5f + 11.0f)) % 4;
        return band == 0 ? 'c' : band == 2 ? 'b' : 'a';
    });
    b.Cubes({-40.0f - 36.0f, 20.0f - 9.0f, -84.0f - 36.0f}, 1.2f, {60, 15, 60}, [](int i, int j, int k) -> char {
        const float x = static_cast<float>(i) - 29.5f, z = static_cast<float>(k) - 29.5f;
        const float r = std::hypot(x, z);
        if (r < 21.5f || r > 29.5f || (r > 25.0f && r < 26.2f)) {
            return 0;
        }
        return j == static_cast<int>(std::lround(7.0f + x * 0.2f - z * 0.05f)) ? (r < 23.5f ? 'q' : 'r') : char{0};
    });
    b.Ball({30.0f, 38.0f, -78.0f}, 8.5f, 0.8f, [](float x, float y, float z) -> char {
        for (const auto& [cx, cy, r] : {std::array{-0.3f, 0.25f, 0.28f}, std::array{0.35f, -0.3f, 0.32f},
                                        std::array{0.25f, 0.5f, 0.17f}, std::array{-0.45f, -0.45f, 0.2f}}) {
            const float d = std::hypot(x - cx, y - cy);
            if (z > 0.0f && d < r) {
                return d > r * 0.72f ? 'M' : 'n';
            }
        }
        return 'm';
    });
    b.Ball({52.0f, -26.0f, -56.0f}, 22.0f, 1.3f, [](float x, float y, float z) -> char {
        const float n = std::sin(x * 5.0f + 1.0f) + std::sin(y * 6.0f + z * 3.0f) + std::sin(z * 5.0f + x * 2.0f);
        return std::abs(y) > 0.86f || std::sin(x * 9.0f + y * 14.0f) + std::sin(z * 8.0f) > 1.45f ? 'W' : n > 0.75f ? 'g' : 's';
    });
    b.Ball({-60.0f, -30.0f, 60.0f}, 16.0f, 1.3f, [](float, float y, float) -> char {
        return static_cast<int>(std::floor(y * 6.0f + 12.0f)) % 3 == 0 ? 'q' : 'r';
    });
    // Rocks adrift.
    b.cell = 1.5f;
    for (int i = 0; i < 26; i++) {
        const float a = static_cast<float>(i) * 2.3999632f, r = 9.5f + 26.0f * Chance(i, 41);
        const float s = 0.5f + 1.9f * Chance(i, 42) * Chance(i, 43);
        const V3 at{std::sin(a) * r, -7.0f + 16.0f * Chance(i, 44), std::cos(a) * r - 8.0f};
        if (std::abs(at[0]) < 9.0f && at[2] > -14.0f && at[2] < 8.0f) {
            continue;
        }
        if (std::abs(at[0]) < 5.0f && at[2] < 0.0f && at[1] > -3.0f) {
            continue; // not behind the screen
        }
        b.kind = static_cast<uint8_t>(1 + i % 6);
        b.Ball(at, s, s * 0.24f, [i](float x, float y, float z) -> char {
            const float n = Chance(static_cast<int>(x * 3 + 5) + i * 19, static_cast<int>(y * 3 + 5) * 7 + static_cast<int>(z * 3 + 5));
            return x * x + y * y + z * z > 0.62f && n > 0.72f ? char{0} : n < 0.35f ? 'K' : 'k';
        }, {1.0f, 0.75f + 0.3f * Chance(i, 45), 0.85f});
    }
    b.kind = 7;
    b.Ball({0.0f, 15.0f, -46.0f}, 2.6f, 0.32f, [](float x, float, float) -> char {
        return static_cast<int>(std::floor(x * 8.0f + 16.0f)) % 4 == 0 ? 'l' : 'H';
    }, {1.0f, 0.22f, 1.0f});
    b.Ball({0.0f, 15.9f, -46.0f}, 1.2f, 0.3f, [](float, float, float) -> char { return 'e'; });
    b.kind = 0;
    auto pages = Pages(b.colours);
    Page deck(pages, kDeck), hull(pages, kHull), panel(pages, kPanelTile), stripe(pages, kStripe), grid(pages, kGrid);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const bool gap = x % 32 == 0 || y % 32 == 0, light = x % 32 == 1 || y % 32 == 1;
            const bool bolt = (x % 32 == 4 || x % 32 == 28) && (y % 32 == 4 || y % 32 == 28);
            const int tint = static_cast<int>(Hash(x / 32 + 2, y / 32) % 17) - 8;
            deck.Dot(x, y, gap ? Rgb{44, 50, 72} : bolt ? Rgb{72, 80, 108} : light ? Rgb{152, 162, 188} : Rgb{118, 128, 156}, gap ? 0 : tint);
            hull.Dot(x, y, y % 16 == 0 || x % 32 == 0 ? Rgb{128, 136, 160} : Rgb{204, 208, 222}, tint / 2);
            stripe.Dot(x, y, (x + y) / 8 % 2 ? Rgb{252, 200, 48} : Rgb{40, 40, 52});
            const bool line = x % 16 == 0 || y % 16 == 0;
            grid.Dot(x, y, line ? Rgb{20, 28, 60} : (x % 16 + y % 16) < 9 ? Rgb{112, 168, 248} : Rgb{44, 88, 196});
        }
    }
    panel.Framed(0, 0, kN, kN, {52, 60, 88}, {150, 158, 184}, 4);
    panel.Framed(14, 14, 36, 36, {52, 60, 88}, {92, 102, 134}, 3);
    panel.Box(28, 4, 8, 10, {252, 160, 40});
    panel.Box(28, 50, 8, 10, {252, 160, 40});
    return {Finish(b, look), std::move(pages), look};
}

} // namespace FrameXr::Vis
