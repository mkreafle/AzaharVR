// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// 3D Play Spaces (scene_3d.h): the city street, the zombie island and the fairground, all by night.

#include <string>

#include "frame_xr/vis/scene_kit.h"

namespace FrameXr::Vis {

using namespace Kit;

namespace {

constexpr TownTile T(int n) {
    return static_cast<TownTile>(n);
}

void Specks(Page page, Rgb body, Rgb dark, Rgb light, int every, int soft) {
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const uint32_t h = Hash(x, y) % static_cast<uint32_t>(every);
            page.Dot(x, y, h == 0 ? dark : h == 1 ? light : body,
                     (static_cast<int>(Clouds(x, y) * 5.0f) - 2) * soft);
        }
    }
}

/// Four signs, one over the other, in one texture.
void Signs(std::vector<uint8_t>& all, TownTile tile, const std::array<std::string_view, 4>& names,
           const std::array<Rgb, 4>& colours, Rgb back) {
    Page page(all, tile);
    for (int i = 0; i < 4; i++) {
        const auto n = static_cast<std::size_t>(i);
        page.Framed(0, i * 16, kN, 16, colours[n], back, 1);
        const int w = static_cast<int>(names[n].size()) * 7 - 2;
        page.Write((kN - w) / 2, i * 16 + 5, names[n], colours[n]);
    }
}

// ---- The city street ----

constexpr TownTile kAsphalt = T(0), kBrick = T(1), kBrownstone = T(2), kPaving = T(3), kLit = T(4),
                   kDark = T(5), kShop = T(6), kNeonA = T(7), kNeonB = T(8), kSkyline = T(9),
                   kSteel = T(10), kDoor = T(11), kAwning = T(12);
constexpr float kFace = 6.0f; ///< the houses' fronts, |x|

struct Street {
    Builder& b;
    float s; ///< -1 the left side

    /// On the front's plane, from its end nearer the player.
    void On(float z, float y, float w, float h, float out, TownTile tile, float v0, float v1,
            float glow = 0.0f) const {
        const float x = s * (kFace - out);
        if (s < 0) {
            b.Picture({x, y, z}, {0, 0, -w}, {0, h, 0}, tile, 0, v0, 1, v1, glow);
        } else {
            b.Picture({x, y, z - w}, {0, 0, w}, {0, h, 0}, tile, 0, v0, 1, v1, glow);
        }
    }
    void Box(float x0, float x1, float y0, float y1, float z, float w, TownTile tile, TownTile top,
             bool under = false) const {
        const float a = s * x0, c = s * x1;
        b.Solid({std::min(a, c), y0, z - w}, {std::max(a, c), y1, z}, tile, top, under);
    }
    void House(float z, float w, int floors, TownTile wall, int neon, int seed) const {
        const float h = 3.4f + 2.9f * static_cast<float>(floors) + 0.6f;
        Box(kFace, kFace + 8.0f, 0, h, z, w, wall, kPaving);
        Box(kFace - 0.18f, kFace + 0.3f, h - 0.01f, h + 0.3f, z + 0.05f, w + 0.1f, kPaving, kPaving, true);
        Box(kFace - 0.12f, kFace + 0.1f, 3.25f, 3.45f, z - 0.02f, w - 0.04f, kPaving, kPaving, true);
        // the shop: windows, a door, an awning, its sign in neon
        const float shop = w - 2.4f;
        On(z - 0.4f, 0.6f, shop * 0.5f - 0.1f, 1.9f, 0.03f, kShop, 0, 1, 1.05f);
        On(z - 0.4f - shop * 0.5f, 0.6f, shop * 0.5f - 0.1f, 1.9f, 0.03f, kShop, 0, 1, 1.05f);
        On(z - shop - 0.7f, 0.15f, 1.2f, 2.3f, 0.03f, kDoor, 0, 1);
        Box(kFace - 1.1f, kFace, 2.6f, 2.78f, z - 0.3f, shop, kAwning, kAwning, true);
        b.Light({s * (kFace - 0.7f), 1.7f, z - shop * 0.5f}, {1.0f, 0.72f, 0.36f}, 1.7f);
        if (neon >= 0) {
            const float v = static_cast<float>(neon % 4) * 0.25f;
            Box(kFace - 0.2f, kFace - 0.05f, 3.6f, 4.55f, z - 0.5f, 3.6f, kSteel, kSteel, true);
            On(z - 0.6f, 3.68f, 3.4f, 0.8f, 0.22f, neon < 4 ? kNeonA : kNeonB, v, v + 0.25f, 1.6f);
            static constexpr std::array<V3, 4> kGlow{{{1.3f, 0.25f, 0.6f}, {0.2f, 0.9f, 1.2f}, {1.2f, 0.8f, 0.2f}, {0.4f, 1.2f, 0.4f}}};
            b.Light({s * (kFace - 1.0f), 4.0f, z - 2.2f}, kGlow[static_cast<std::size_t>(neon % 4)], 1.6f);
        }
        const int across = static_cast<int>((w - 0.6f) / 1.9f);
        for (int f = 0; f < floors; f++) {
            for (int i = 0; i < across; i++) {
                if (neon >= 0 && f == 0 && i < 2) {
                    continue; // the sign is there
                }
                const bool lit = Chance(seed * 53 + i, f) > 0.52f;
                On(z - 0.5f - 1.9f * static_cast<float>(i), 4.3f + 2.9f * static_cast<float>(f), 1.15f, 1.6f, 0.03f,
                   lit ? kLit : kDark, 0, 1, lit ? 0.9f + 0.4f * Chance(seed, i + f * 7) : 0.0f);
            }
        }
    }
    void Lamp(float z) const {
        const float x = s * 3.55f;
        b.Block(x, 0.14f, z, 0.24f, 0.4f, 0.24f, kSteel, kSteel);
        b.Block(x, 0.54f, z, 0.1f, 3.7f, 0.1f, kSteel, kSteel);
        b.Solid({std::min(x, x - s * 0.88f), 4.24f, z - 0.06f}, {std::max(x, x - s * 0.88f), 4.34f, z + 0.06f}, kSteel, kSteel, true);
        b.Cubes({x - s * 0.75f - 0.15f, 4.08f, z - 0.15f}, 0.1f, {3, 2, 3}, [](int, int j, int) -> char { return j ? 'k' : 'y'; });
        b.Light({x - s * 0.75f, 4.0f, z}, {1.7f, 1.25f, 0.65f}, 3.2f);
    }
};

} // namespace

Scene3d MakeCity() {
    SceneLook look;
    look.sun = {-0.4f, 0.6f, 0.4f};
    look.sunlight = {0.10f, 0.13f, 0.26f};
    look.from_sky = {0.15f, 0.17f, 0.34f};
    look.from_ground = {0.14f, 0.12f, 0.17f};
    look.sky = {{{0.16f, 0.075f, 0.15f}, {0.060f, 0.040f, 0.13f}, {0.020f, 0.022f, 0.080f}, {0.006f, 0.008f, 0.035f}}};
    look.sun_glow = {0.02f, 0.03f, 0.05f};
    look.sun_disc = {0.80f, 0.82f, 0.86f};
    look.sun_height = 0.45f;
    look.sun_size = 0.002f;
    look.stars = 0.04f;
    look.fog = {0.26f, 0.24f, 0.33f};
    look.fog_thick = 0.55f;
    look.fog_height = 0.38f;
    look.haze = {0.07f, 0.04f, 0.09f};
    look.haze_rate = 0.013f;
    look.move = R"(
if (kind == 1) p.x += 30.0 * sin(t * 0.0628319);                     // the airship
)";
    Builder b{look};
    b.Ink('y', {255, 232, 160}, 1.9f);
    b.Ink('k', {30, 30, 42});
    b.Ink('r', {204, 48, 44});
    b.Ink('R', {140, 28, 36});
    b.Ink('b', {52, 104, 200});
    b.Ink('B', {32, 64, 140});
    b.Ink('Y', {244, 188, 40});
    b.Ink('O', {184, 128, 24});
    b.Ink('g', {112, 152, 188});
    b.Ink('l', {255, 240, 190}, 1.7f);
    b.Ink('t', {252, 60, 48}, 1.6f);
    b.Ink('G', {72, 224, 112}, 1.6f);
    b.Ink('s', {168, 172, 188});
    b.Ink('d', {96, 100, 120});
    b.Ink('w', {228, 228, 232});
    b.Ink('p', {248, 88, 168}, 1.5f);
    b.Ground(kAsphalt);
    const Street left{b, -1.0f}, right{b, 1.0f};
    for (const Street& side : {left, right}) {
        side.Box(3.3f, kFace, 0, 0.14f, 16.0f, 62.0f, kPaving, kPaving);
    }
    left.House(-1.5f, 8.4f, 3, kBrick, 0, 1);
    left.House(-10.3f, 7.0f, 4, kBrownstone, 1, 2);
    left.House(-17.7f, 9.0f, 2, kBrick, 5, 3);
    left.House(-27.1f, 8.0f, 5, kBrownstone, 6, 4);
    right.House(-2.6f, 7.2f, 2, kBrownstone, 2, 5);
    right.House(-10.2f, 8.6f, 4, kBrick, 3, 6);
    right.House(-19.2f, 7.4f, 3, kBrownstone, 4, 7);
    right.House(-27.0f, 9.0f, 5, kBrick, 7, 8);
    left.House(14.0f, 8.0f, 3, kBrownstone, 6, 9);
    left.House(5.4f, 6.4f, 2, kBrick, -1, 10);
    right.House(13.0f, 9.0f, 4, kBrick, 1, 11);
    right.House(3.6f, 5.6f, 3, kBrownstone, -1, 12);
    for (const float z : {-3.4f, -13.0f, -23.0f, 6.0f}) {
        left.Lamp(z);
        right.Lamp(z - 4.0f);
    }
    // The street's lines, a crossing, and a wall of houses where it ends.
    for (int i = 0; i < 9; i++) {
        b.Solid({-0.08f, 0, -8.0f - 3.4f * static_cast<float>(i)}, {0.08f, 0.01f, -6.4f - 3.4f * static_cast<float>(i)}, kPaving, kPaving, false, false);
    }
    b.Solid({-14.0f, 0, -52.0f}, {-4.6f, 21.0f, -46.0f}, kSkyline, kPaving);
    b.Solid({-4.6f, 0, -53.0f}, {5.0f, 30.0f, -47.0f}, kSkyline, kPaving);
    b.Solid({5.0f, 0, -52.0f}, {15.0f, 17.0f, -46.4f}, kSkyline, kPaving);
    // Cars at the kerb.
    const auto car = [&](float x, float z, int turn, bool taxi, char body, char dark) {
        std::vector<std::string> rows{"      KKKKKKKK        ", "     KggKggggKK       ", "    KgggKggggKgK      ",
                                      " KKKKKKKKKKKKKKKKKKK  ", "lKKKKKKKKKKKKKKKKKKKKt", "KKDkkkDKKKKKKKDkkkDKKK",
                                      "   kkk         kkk    "};
        std::vector<std::string_view> view;
        for (auto& row : rows) {
            std::replace(row.begin(), row.end(), 'K', body);
            std::replace(row.begin(), row.end(), 'D', dark);
            view.push_back(row);
        }
        b.Sprite({x, 0, z}, 0.2f, 8, view, turn);
        if (taxi) {
            b.Cubes({x - 0.2f, 1.4f, z - 0.3f}, 0.1f, {4, 2, 6}, [](int, int, int) -> char { return 'y'; });
        }
        b.Shade({x - 0.8f, 0.2f, z - 2.1f}, {x + 0.8f, 1.2f, z + 2.1f});
    };
    car(-2.95f, -9.0f, 1, true, 'Y', 'O');
    car(2.95f, -14.5f, 3, false, 'r', 'R');
    car(-2.95f, -19.0f, 1, false, 'b', 'B');
    car(2.95f, -24.0f, 3, true, 'Y', 'O');
    car(2.95f, 5.0f, 3, false, 'b', 'B');
    car(-2.95f, 8.0f, 1, false, 'r', 'R');
    // What stands on the pavement.
    const std::vector<std::string_view> hydrant{" rr ", "rrrr", " rr ", "RrrR", " rr ", " rr ", "rrrr"};
    b.Sprite({3.7f, 0.14f, -4.2f}, 0.11f, 3, hydrant, 0);
    b.Sprite({-3.7f, 0.14f, -15.4f}, 0.11f, 3, hydrant, 0);
    const std::vector<std::string_view> bin{"ssssss", "dddddd", "sdsdsd", "sdsdsd", "sdsdsd", "sdsdsd", "sdsdsd"};
    for (const auto& [x, z] : {std::pair{-5.5f, -10.0f}, std::pair{-4.8f, -10.05f}, std::pair{5.5f, -10.0f},
                               std::pair{5.4f, -18.9f}, std::pair{-5.4f, -17.4f}}) {
        b.Sprite({x, 0.14f, z}, 0.1f, 6, bin, 0);
        b.Shade({x - 0.3f, 0, z - 0.3f}, {x + 0.3f, 0.8f, z + 0.3f});
    }
    const std::vector<std::string_view> post{"rrrrrr", "rwwwwr", "rwbbwr", "rwwwwr", "rrrrrr", "rrrrrr", "rrrrrr", " RRRR "};
    b.Sprite({4.4f, 0.14f, -12.6f}, 0.13f, 4, post, 3);
    const std::vector<std::string_view> light{"kkkk", "kttk", "kttk", "kOOk", "kGGk", "kGGk", "kkkk"};
    for (const float s : {-1.0f, 1.0f}) {
        b.Block(s * 3.45f, 0.14f, -34.0f, 0.12f, 3.4f, 0.12f, kSteel, kSteel);
        b.Sprite({s * 3.45f, 3.54f, -34.0f}, 0.15f, 3, light, 0);
    }
    // An airship over the roofs, and the skyline.
    b.kind = 1;
    b.cell = 4.0f;
    b.Ball({0.0f, 40.0f, -80.0f}, 9.0f, 0.75f, [](float x, float y, float) -> char {
        return std::abs(y) < 0.2f && std::abs(x) < 0.7f ? 'p' : x > 0.8f ? 'R' : 's';
    }, {1.0f, 0.36f, 0.36f});
    b.Block(0.0f, 35.6f, -80.0f, 4.0f, 1.4f, 1.6f, kSteel, kSteel, true);
    b.kind = 0;
    b.cell = 14.0f;
    for (int i = 0; i < 44; i++) {
        const float a = static_cast<float>(i) * 0.1427997f, r = 66.0f + 30.0f * Chance(i, 51);
        const float w = 8.0f + 7.0f * Chance(i, 52), h = 16.0f + 34.0f * Chance(i, 53) * Chance(i, 54);
        b.Solid({std::sin(a) * r - w * 0.5f, 0, std::cos(a) * r - w * 0.4f},
                {std::sin(a) * r + w * 0.5f, h, std::cos(a) * r + w * 0.4f}, kSkyline, kPaving, false, false);
    }
    auto pages = Pages(b.colours);
    Specks({pages, kAsphalt}, {84, 86, 104}, {60, 62, 80}, {116, 118, 136}, 14, 6);
    Page brick(pages, kBrick), brown(pages, kBrownstone), paving(pages, kPaving), steel(pages, kSteel), awning(pages, kAwning);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const int row = y / 4, along = (x + row % 2 * 4) % 8;
            const bool gap = y % 4 == 3 || along == 7;
            const int tint = static_cast<int>(Hash((x + row % 2 * 4) / 8 % 8, row) % 41) - 20;
            brick.Dot(x, y, gap ? Rgb{92, 58, 60} : Rgb{176, 84, 68}, gap ? 0 : tint);
            brown.Dot(x, y, y % 16 == 15 || (x + y / 16 % 2 * 16) % 32 == 31 ? Rgb{88, 76, 84} : Rgb{156, 136, 132},
                      static_cast<int>(Hash((x + y / 16 % 2 * 16) / 32, y / 16) % 25) - 12);
            paving.Dot(x, y, x % 32 == 0 || y % 32 == 0 ? Rgb{100, 100, 116} : Rgb{150, 150, 162},
                       static_cast<int>(Clouds(x, y) * 5) * 6 - 14);
            steel.Dot(x, y, x % 16 == 0 ? Rgb{52, 58, 76} : Rgb{84, 92, 116});
            awning.Dot(x, y, x / 8 % 2 ? Rgb{236, 228, 212} : Rgb{196, 48, 52});
        }
    }
    Page lit(pages, kLit), dark(pages, kDark), shop(pages, kShop), door(pages, kDoor), sky(pages, kSkyline);
    for (Page* page : {&lit, &dark}) {
        page->Framed(0, 0, kN, kN, {60, 52, 60}, page == &lit ? Rgb{252, 208, 116} : Rgb{44, 54, 88}, 5);
        page->Box(5, 30, 54, 4, {60, 52, 60});
    }
    lit.Box(6, 6, 14, 24, {220, 150, 84});
    lit.Box(44, 6, 14, 24, {220, 150, 84});
    dark.Box(12, 10, 6, 14, {92, 108, 152});
    dark.Box(20, 10, 3, 14, {92, 108, 152});
    shop.Framed(0, 0, kN, kN, {48, 44, 56}, {252, 220, 140}, 3);
    shop.Box(3, 44, 58, 3, {160, 100, 56});
    for (int i = 0; i < 6; i++) {
        const std::array<Rgb, 3> kGoods{{{216, 72, 72}, {72, 132, 208}, {92, 176, 104}}};
        shop.Box(6 + i * 9, 32 + i % 2 * 3, 6, 12 - i % 2 * 3, kGoods[static_cast<std::size_t>(i % 3)]);
        shop.Box(8 + i * 9, 49, 5, 10, kGoods[static_cast<std::size_t>((i + 1) % 3)]);
    }
    door.Framed(0, 0, kN, kN, {40, 36, 48}, {84, 64, 72}, 4);
    door.Framed(10, 8, 44, 28, {40, 36, 48}, {200, 160, 96}, 2);
    door.Box(50, 40, 5, 4, {228, 196, 96});
    Signs(pages, kNeonA, {"HOTEL", "ARCADE", "DINER", "PAWN"}, {{{255, 84, 168}, {72, 224, 255}, {255, 204, 72}, {112, 255, 128}}}, {24, 18, 40});
    Signs(pages, kNeonB, {"VIDEO", "BOOKS", "PIZZA", "JAZZ"}, {{{255, 84, 168}, {72, 224, 255}, {255, 204, 72}, {112, 255, 128}}}, {24, 18, 40});
    sky.Box(0, 0, kN, kN, {52, 48, 76});
    for (int y = 3; y < kN; y += 8) {
        for (int x = 3; x < kN; x += 8) {
            sky.Box(x, y, 4, 5, Hash(x, y) % 3 == 0 ? Rgb{255, 214, 128} : Rgb{30, 30, 54});
        }
    }
    return {Finish(b, look), std::move(pages), look};
}

// ---- The zombie island ----

namespace {

constexpr TownTile kMud = T(0), kCrypt = T(1), kBoards = T(2), kThatch = T(3), kSea = T(4),
                   kIron = T(5), kCave = T(6);

void DeadTree(Builder& b, float x, float z, float size, int turn) {
    static const std::vector<std::string_view> kA{"t      t    t  ", " t   t t  t    ", "  t  t  tt   t ", "   tt   t   t  ",
                                                 " t  t  t  tt   ", "  t tttt tt    ", "   tt ttt t    ", "     tttt     t",
                                                 "  t   ttt   tt ", "   t  ttt tt   ", "    ttttt      ", "      ttt      ",
                                                 "      ttt      ", "      ttT      ", "     ttTT      ", "     ttTTt     ", "    tttTTtt    "};
    b.Sprite({x, 0, z}, size, 2, kA, turn);
    b.Sprite({x + 0.02f, -0.04f, z + 0.02f}, size * 0.97f, 2, kA, (turn + 1) % 4);
    b.Shade({x - size * 1.5f, 0, z - size * 1.5f}, {x + size * 1.5f, size * 9, z + size * 1.5f});
}

void Palm(Builder& b, float x, float z, float h, int seed) {
    const float lean = (Chance(seed, 3) - 0.5f) * 0.24f;
    const int n = static_cast<int>(h / 0.5f);
    for (int i = 0; i < n; i++) {
        const float w = 0.36f - 0.012f * static_cast<float>(i);
        const float at = lean * static_cast<float>(i) + 0.003f * static_cast<float>(i);
        b.Block(x + at, 0.5f * static_cast<float>(i), z + at * 0.4f, w, 0.52f, w, kBoards, kBoards, true);
    }
    const float tx = x + lean * static_cast<float>(n), tz = z + lean * 0.4f * static_cast<float>(n);
    b.Cubes({tx - 13 * 0.16f, h - 0.95f, tz - 13 * 0.16f}, 0.16f, {27, 9, 27}, [](int i, int j, int k) -> char {
        const int dx = std::abs(i - 13), dz = std::abs(k - 13);
        const int out = std::max(dx, dz);
        const bool frond = std::min(dx, dz) <= (out > 9 ? 0 : 1) || (std::abs(dx - dz) <= (out > 6 ? 0 : 1) && out < 10);
        const int height = 7 - out * out / 22;
        return frond && (j == height || (j == height - 1 && out > 4)) ? ((i + k) % 3 ? 'f' : 'F') : char{0};
    });
}

} // namespace

Scene3d MakeZombieIsland() {
    SceneLook look;
    look.sun = {0.45f, 0.60f, -0.70f};
    look.sunlight = {0.34f, 0.56f, 0.44f};
    look.from_sky = {0.17f, 0.27f, 0.23f};
    look.from_ground = {0.09f, 0.15f, 0.09f};
    look.sky = {{{0.10f, 0.22f, 0.11f}, {0.045f, 0.12f, 0.085f}, {0.016f, 0.045f, 0.055f}, {0.005f, 0.012f, 0.028f}}};
    look.sun_glow = {0.10f, 0.20f, 0.11f};
    look.sun_disc = {0.84f, 1.0f, 0.74f};
    look.sun_height = 0.36f;
    look.sun_size = 0.006f;
    look.stars = 0.03f;
    look.fog = {0.13f, 0.25f, 0.10f};
    look.fog_thick = 1.7f;
    look.fog_height = 0.62f;
    look.haze = {0.04f, 0.10f, 0.05f};
    look.haze_rate = 0.014f;
    look.move = R"(
if (kind == 1) {                                                     // fire
    p.x += 0.04 * sin(t * 9.424778 + p.y * 6.0);
    p.y += 0.04 * sin(t * 12.566371 + p.x * 3.0);
}
if (kind >= 2 && kind <= 5) {                                        // the dead sway where they stand
    float a = t * 0.9424778 + float(kind) * 1.7;
    p.x += 0.09 * sin(a) * p.y;
    p.z += 0.04 * sin(a * 2.0) * p.y;
}
if (kind == 6) p += vec3(9.0 * sin(t * 0.1884956), 0.7 * sin(t * 1.256637), 5.0 * cos(t * 0.1884956)); // bats
)";
    Builder b{look};
    b.Ink('y', {252, 224, 96}, 1.9f);
    b.Ink('o', {248, 120, 28}, 1.5f);
    b.Ink('t', {92, 76, 72});
    b.Ink('T', {60, 48, 52});
    b.Ink('f', {60, 128, 60});
    b.Ink('F', {36, 88, 52});
    b.Ink('s', {156, 164, 164});
    b.Ink('d', {100, 108, 116});
    b.Ink('m', {80, 132, 68});
    b.Ink('z', {132, 180, 104});
    b.Ink('Z', {84, 128, 76});
    b.Ink('b', {68, 80, 128});
    b.Ink('B', {92, 68, 60});
    b.Ink('r', {252, 52, 36}, 1.8f);
    b.Ink('k', {24, 24, 32});
    b.Ink('w', {216, 220, 196});
    b.Ink('W', {164, 172, 148});
    b.Ground(kMud);
    // The graves.
    const std::vector<std::vector<std::string_view>> stones{
        {"  ssss  ", " ssssss ", "ssddddss", "ssssssss", "ssddddss", "ssssssss", "sssssmss", "smsssmms", "mmssmmmm"},
        {"   ss   ", "   ss   ", " ssssss ", " ssssss ", "   ss   ", "   ss   ", "   sd   ", "   ss   ", "  mssm  ", " mmssmm "},
        {" ssss   ", "ssssss  ", "ssddsss ", "sssssss ", "ssddds  ", "sssssss ", "smssssm ", "mmsssmm "}};
    int n = 0;
    for (const auto& [x, z] : {std::pair{-3.2f, -4.0f}, std::pair{-5.0f, -4.6f}, std::pair{-3.6f, -7.2f}, std::pair{-5.6f, -8.2f},
                               std::pair{-3.0f, -10.8f}, std::pair{-5.0f, -11.6f}, std::pair{3.4f, -5.2f}, std::pair{5.2f, -5.8f},
                               std::pair{3.1f, -8.6f}, std::pair{4.9f, -9.4f}, std::pair{3.6f, -12.6f}, std::pair{5.6f, -13.2f},
                               std::pair{-3.4f, 3.0f}, std::pair{3.8f, 3.6f}, std::pair{-7.2f, -6.0f}, std::pair{7.0f, -8.0f},
                               std::pair{-3.4f, -15.0f}, std::pair{3.0f, -17.0f}}) {
        const float size = 0.12f + 0.03f * Chance(n, 61);
        b.Sprite({x, 0, z}, size, 2, stones[static_cast<std::size_t>(n % 3)], 0);
        b.Shade({x - size * 3.5f, 0, z - size}, {x + size * 3.5f, size * 8, z + size});
        if (n % 2 == 0) { // the earth before it
            b.Block(x, 0, z + 1.0f, 0.8f, 0.14f, 1.5f, kMud, kMud);
        }
        n++;
    }
    // A crypt, a hut on the other side, and the iron fence.
    b.Solid({-13.4f, 0, -15.0f}, {-7.4f, 3.6f, -9.4f}, kCrypt, kCrypt);
    for (int i = 0; i < 4; i++) {
        const float in = 0.72f * static_cast<float>(i);
        b.Solid({-13.8f + in, 3.6f + 0.4f * static_cast<float>(i), -15.4f}, {-7.0f - in, 4.0f + 0.4f * static_cast<float>(i), -9.0f}, kCrypt, kCrypt, true);
    }
    for (const float z : {-14.6f, -10.3f}) {
        b.Block(-7.05f, 0, z, 0.5f, 3.6f, 0.5f, kCrypt, kCrypt);
    }
    b.Whole({-7.37f, 0, -11.4f}, {0, 0, -2.0f}, {0, 2.7f, 0}, kCave);
    b.Solid({7.6f, 0.9f, -23.0f}, {13.0f, 3.7f, -17.4f}, kBoards, kBoards, true);
    for (const float x : {7.9f, 12.7f}) {
        for (const float z : {-22.7f, -17.7f}) {
            b.Block(x, 0, z, 0.3f, 0.9f, 0.3f, kBoards, kBoards);
        }
    }
    for (int i = 0; i < 6; i++) {
        const float in = 0.55f * static_cast<float>(i);
        b.Solid({6.9f + in, 3.7f + 0.36f * static_cast<float>(i), -23.7f}, {13.7f - in, 4.06f + 0.36f * static_cast<float>(i), -16.7f}, kThatch, kThatch, true);
    }
    b.Whole({7.57f, 0.9f, -20.8f}, {0, 0, 1.3f}, {0, 2.2f, 0}, kCave);
    b.Whole({8.2f, 1.8f, -17.37f}, {1.3f, 0, 0}, {0, 1.1f, 0}, kIron, 0.0f);
    for (int i = 0; i < 24; i++) {
        for (const float s : {-1.0f, 1.0f}) {
            const float z = 3.0f - 1.4f * static_cast<float>(i);
            if (s < 0 ? z < -9.0f && z > -15.8f : z < -16.4f && z > -24.2f) {
                continue;
            }
            b.Block(s * 8.7f, 0, z, 0.08f, 1.7f + 0.2f * static_cast<float>(i % 2), 0.08f, kIron, kIron);
            b.Block(s * 8.7f, 0, z - 0.7f, 0.05f, 1.4f, 0.05f, kIron, kIron);
            for (const float y : {0.4f, 1.2f}) {
                b.Solid({s * 8.7f - 0.02f, y, z - 1.4f}, {s * 8.7f + 0.02f, y + 0.06f, z}, kIron, kIron, true, false);
            }
        }
    }
    int turn = 0;
    for (const auto& [x, z, s] : {std::array{-6.4f, -17.6f, 0.3f}, std::array{6.4f, -3.0f, 0.27f}, std::array{-9.8f, -3.4f, 0.32f},
                                  std::array{4.6f, -20.6f, 0.26f}, std::array{-6.6f, 5.5f, 0.3f}, std::array{8.0f, 6.0f, 0.3f}}) {
        DeadTree(b, x, z, s, turn++ % 4);
    }
    for (const auto& [x, z, h] : {std::array{11.4f, -10.5f, 6.0f}, std::array{-12.4f, -22.0f, 7.0f}, std::array{6.8f, -28.0f, 6.5f},
                                  std::array{-7.8f, -29.0f, 5.5f}, std::array{15.4f, -2.0f, 6.5f}, std::array{-14.0f, 2.0f, 6.0f},
                                  std::array{2.8f, 13.0f, 6.0f}, std::array{-5.0f, 15.0f, 7.0f}}) {
        Palm(b, x, z, h, turn++);
    }
    // The dead.
    const std::vector<std::string_view> front{"  kkkk  ", " kzzzzk ", " zrzzrz ", " zzzzzz ", "  zwwz  ", " BBBBBB ",
                                              "zBBZBBBz", "zBBBBBBz", "zBBBZB z", "z BBBB  ", "  bbbb  ", "  bbbb  ",
                                              "  bb bb ", "  bb bb ", "  bb  z ", " zz  zz "};
    n = 0;
    for (const auto& [x, z, t] : {std::tuple{-4.4f, -13.8f, 0}, std::tuple{4.4f, -15.4f, 0}, std::tuple{-6.2f, -10.2f, 1},
                                  std::tuple{6.4f, -11.0f, 3}, std::tuple{-3.4f, -21.0f, 0}, std::tuple{3.2f, -24.0f, 0},
                                  std::tuple{-5.0f, 7.0f, 2}, std::tuple{5.4f, 8.6f, 2}, std::tuple{0.6f, -30.0f, 0}}) {
        b.kind = static_cast<uint8_t>(2 + n % 4);
        b.Sprite({x, 0, z}, 0.115f, 3, front, t);
        n++;
    }
    b.kind = 6;
    const std::vector<std::string_view> bat{"k       k", "kk  k  kk", "kkkkkkkkk", " k krk k "};
    for (const auto& [x, y, z] : {std::tuple{-3.0f, 7.5f, -38.0f}, std::tuple{1.0f, 9.0f, -40.0f}, std::tuple{5.0f, 8.0f, -37.0f}}) {
        b.Sprite({x, y, z}, 0.16f, 1, bat, 0);
    }
    b.kind = 0;
    // Torches.
    for (const auto& [x, z] : {std::pair{-2.8f, -5.6f}, std::pair{2.8f, -6.8f}, std::pair{-6.6f, -9.5f}, std::pair{6.9f, -16.6f},
                               std::pair{-2.9f, -18.4f}, std::pair{3.0f, 5.6f}}) {
        b.Block(x, 0, z, 0.1f, 1.7f, 0.1f, kBoards, kBoards);
        b.Fire({x, 1.68f, z}, 0.065f, 1, {1.8f, 0.85f, 0.25f}, 1.9f);
    }
    // The skull mountain over the island, its eyes lit; the sea around.
    const std::vector<std::string_view> skull{
        "      wwwwwwwww      ", "    wwwwwwwwwwwww    ", "   wwwwwwwwwwwwwww   ", "  wwwwwwwwwwwwwwwww  ", " wwwwwwwwwwwwwwwwwww ",
        " wwwwwwwwwwwwwwwwwww ", " wwWWWWWwwwwwWWWWWww ", " wWkkkkkWwwwWkkkkkWw ", " wWkkrrkWwwwWkrrkkWw ", " wWkkrrkWwwwWkrrkkWw ",
        " wwWkkkWwwkwwWkkkWww ", "  wwWWWwwkkkwwWWWww  ", "   wwwwwwkkkwwwwww   ", "    wwwwwwwwwwwww    ", "    wWwWwWwWwWwWw    ",
        "    wkwkwkwkwkwkw    ", "    wWwWwWwWwWwWw    ", "     wwwwwwwwwww     "};
    b.cell = 5.0f;
    b.Sprite({0.0f, 6.0f, -84.0f}, 1.6f, 6, skull, 0);
    const auto rock = [](float x, float, float z) -> char {
        return Chance(static_cast<int>(x * 6 + 9), static_cast<int>(z * 6 + 9)) > 0.5f ? 'F' : 'T';
    };
    b.Ball({0.0f, -4.0f, -92.0f}, 34.0f, 2.2f, rock, {1.0f, 0.4f, 0.5f});
    b.Ball({-56.0f, -3.0f, -70.0f}, 24.0f, 2.2f, rock, {1.0f, 0.5f, 0.6f});
    b.Ball({58.0f, -3.0f, -66.0f}, 26.0f, 2.2f, rock, {1.0f, 0.4f, 0.6f});
    b.Ball({-40.0f, -3.0f, 84.0f}, 28.0f, 2.2f, rock, {1.0f, 0.4f, 0.6f});
    for (const float x : {-119.0f, 40.0f}) {
        b.Solid({x, 0, -58.0f}, {x + 79.0f, 0.05f, 60.0f}, kSea, kSea, false, false);
    }
    auto pages = Pages(b.colours);
    Specks({pages, kMud}, {92, 96, 68}, {60, 64, 48}, {120, 140, 84}, 9, 9);
    Page(pages, kBoards).Boards({120, 92, 72}, {72, 52, 48});
    Page crypt(pages, kCrypt), thatch(pages, kThatch), sea(pages, kSea), iron(pages, kIron), cave(pages, kCave);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            const int row = y / 12, at = (x + row % 2 * 10) % 21;
            const bool gap = y % 12 == 11 || at == 20;
            crypt.Dot(x, y, gap ? Rgb{72, 80, 84} : Clouds(x, y) > 0.66f ? Rgb{88, 124, 84} : Rgb{140, 148, 148},
                      static_cast<int>(Hash((x + row % 2 * 10) / 21, row) % 21) - 10);
            thatch.Dot(x, y, y % 10 > 7 ? Rgb{88, 72, 44} : Rgb{164, 140, 80}, static_cast<int>(Hash(x, y / 10) % 50) - 25);
            sea.Dot(x, y, Clouds(x, y * 2 % kN) > 0.6f ? Rgb{72, 132, 116} : Rgb{28, 72, 80});
            iron.Dot(x, y, x % 8 == 0 ? Rgb{40, 44, 56} : Rgb{64, 70, 84});
        }
    }
    cave.Framed(0, 0, kN, kN, {64, 60, 56}, {10, 14, 14}, 5);
    for (int x = 12; x < 56; x += 10) {
        cave.Box(x, 5, 3, 54, {40, 46, 50});
    }
    return {Finish(b, look), std::move(pages), look};
}

// ---- The fairground ----

namespace {

constexpr TownTile kTurf = T(0), kStripes = T(1), kStall = T(2), kGold = T(3), kFairA = T(5),
                   kFairB = T(6), kPlanks = T(7);

/// A round tent with stripes, its roof a cone.
void Tent(Builder& b, float x, float z, float r, float wall, float roof, char one, char two) {
    const float size = r / 13.0f;
    const int low = static_cast<int>(wall / size), high = static_cast<int>(roof / size);
    b.Cubes({x - 14.5f * size, 0, z - 14.5f * size}, size, {29, low + high + 5, 29}, [&](int i, int j, int k) -> char {
        const float dx = static_cast<float>(i - 14), dz = static_cast<float>(k - 14);
        const float d = std::hypot(dx, dz);
        const float edge = j < low ? 12.4f : 14.4f * std::pow(1.0f - static_cast<float>(j - low) / static_cast<float>(high), 1.25f);
        if (j >= low + high) {
            return (i == 14 && k == 14) || (j > low + high + 1 && k == 14 && i > 14 && i < 19) ? 'r' : char{0};
        }
        if (d > edge) {
            return 0;
        }
        if (j == low || j == low + 1) {
            return (i + k + j) % 4 < 2 ? 'Y' : one; // its fringe
        }
        const int part = static_cast<int>(std::floor((std::atan2(dx, dz) + 3.1415927f) * 2.546479f));
        return part % 2 ? one : two;
    });
    b.Shade({x - r * 0.8f, 0, z - r * 0.8f}, {x + r * 0.8f, wall + roof * 0.4f, z + r * 0.8f});
}

} // namespace

Scene3d MakeFairground() {
    SceneLook look;
    look.sun = {-0.5f, 0.55f, 0.5f};
    look.sunlight = {0.16f, 0.14f, 0.34f};
    look.from_sky = {0.27f, 0.21f, 0.44f};
    look.from_ground = {0.24f, 0.17f, 0.20f};
    look.sky = {{{0.56f, 0.20f, 0.30f}, {0.25f, 0.10f, 0.33f}, {0.065f, 0.042f, 0.19f}, {0.014f, 0.014f, 0.075f}}};
    look.sun_glow = {0.05f, 0.04f, 0.08f};
    look.sun_disc = {0.95f, 0.92f, 0.80f};
    look.sun_height = 0.5f;
    look.sun_size = 0.0028f;
    look.stars = 0.07f;
    look.fog = {0.34f, 0.23f, 0.40f};
    look.fog_thick = 0.42f;
    look.fog_height = 0.35f;
    look.haze = {0.24f, 0.09f, 0.18f};
    look.haze_rate = 0.008f;
    look.move = R"(
if (kind == 1 || kind >= 10) {                                       // the big wheel, its cabins upright
    float a = t * 0.1256637;
    vec2 c = vec2(9.0, 12.5);
    if (kind == 1) {
        vec2 q = p.xy - c;
        p.xy = c + vec2(q.x * cos(a) - q.y * sin(a), q.x * sin(a) + q.y * cos(a));
    } else {
        a += float(kind - 10) * 0.6283185;
        p.xy += 10.4 * vec2(cos(a), sin(a));
    }
}
if (kind == 2) {                                                     // the carousel
    float a = t * 0.3141593;
    vec2 c = vec2(-9.6, -20.0), q = p.xz - c;
    p.xz = c + vec2(q.x * cos(a) - q.y * sin(a), q.x * sin(a) + q.y * cos(a));
}
if (kind == 3) p.xy += vec2(0.06, 0.05) * sin(t * 1.256637 + p.z) * p.y * 0.4;  // balloons
if (kind == 4) p.z += 0.75 * sin(t * 0.6283185);                     // ducks along their shelf
)";
    Builder b{look};
    b.Ink('r', {224, 52, 60});
    b.Ink('w', {248, 240, 224});
    b.Ink('Y', {252, 204, 64});
    b.Ink('b', {60, 116, 220});
    b.Ink('g', {64, 180, 100});
    b.Ink('p', {240, 104, 172});
    b.Ink('v', {140, 88, 208});
    b.Ink('k', {36, 28, 48});
    b.Ink('s', {184, 188, 208});
    b.Ink('l', {255, 224, 140}, 1.9f);
    b.Ink('R', {255, 84, 84}, 1.6f);
    b.Ink('B', {104, 188, 255}, 1.6f);
    b.Ink('n', {168, 108, 64});
    b.Ink('N', {112, 68, 48});
    b.Ink('o', {248, 144, 40});
    b.Ink('c', {252, 224, 160});
    b.Ground(kTurf);
    Tent(b, -7.6f, -10.6f, 3.0f, 2.6f, 3.0f, 'r', 'w');
    Tent(b, 9.4f, -20.0f, 3.6f, 3.0f, 3.8f, 'b', 'w');
    Tent(b, -6.4f, 10.0f, 3.0f, 2.6f, 3.0f, 'v', 'w');
    Tent(b, 8.0f, 11.0f, 3.2f, 2.8f, 3.2f, 'g', 'w');
    Tent(b, -4.0f, -44.0f, 6.0f, 4.6f, 6.4f, 'r', 'w');
    // The stalls: a counter, a striped roof, its sign and what stands on the shelves.
    const auto stall = [&](float s, float z, float w, int sign, bool range) {
        const auto box = [&](float x0, float x1, float y0, float y1, float z0, float d, TownTile tile, TownTile top, bool under = false) {
            const float a = s * x0, c = s * x1;
            b.Solid({std::min(a, c), y0, z0 - d}, {std::max(a, c), y1, z0}, tile, top, under);
        };
        const auto on = [&](float x, float y, float h, float z0, float d, TownTile tile, float v0, float v1, float glow) {
            if (s < 0) {
                b.Picture({s * x, y, z0}, {0, 0, -d}, {0, h, 0}, tile, 0, v0, 1, v1, glow);
            } else {
                b.Picture({s * x, y, z0 - d}, {0, 0, d}, {0, h, 0}, tile, 0, v0, 1, v1, glow);
            }
        };
        box(3.5f, 3.9f, 0, 1.0f, z, w, kStall, kPlanks);                    // the counter
        box(6.4f, 6.6f, 0, 3.0f, z, w, range ? kPlanks : kStall, kPlanks);  // the back
        box(3.93f, 6.4f, 0, 2.95f, z - w + 0.12f, 0.12f, kStall, kPlanks);
        box(3.93f, 6.4f, 0, 2.95f, z, 0.12f, kStall, kPlanks);
        box(3.2f, 6.8f, 2.95f, 3.15f, z + 0.15f, w + 0.3f, kStripes, kStripes, true);
        box(3.1f, 3.2f, 2.6f, 3.3f, z + 0.15f, w + 0.3f, kStripes, kStripes, true);
        box(3.3f, 3.42f, 3.3f, 4.2f, z - w * 0.5f + 1.7f, 3.4f, kGold, kGold, true);
        const float v = static_cast<float>(sign % 4) * 0.25f;
        on(3.27f, 3.36f, 0.78f, z - w * 0.5f + 1.6f, 3.2f, sign < 4 ? kFairA : kFairB, v, v + 0.25f, 1.5f);
        for (const float y : {1.1f, 1.9f}) {
            box(6.0f, 6.4f, y - 0.06f, y, z - 0.14f, w - 0.28f, kPlanks, kPlanks, true);
        }
        b.Light({s * 4.6f, 2.6f, z - w * 0.3f}, {1.5f, 1.05f, 0.55f}, 1.8f);
        b.Light({s * 4.6f, 2.6f, z - w * 0.75f}, {1.5f, 1.05f, 0.55f}, 1.8f);
        const std::vector<std::string_view> duck{"  YY  ", " oYkY ", "  YY  ", "YYYYYY", " YYYY "};
        const std::vector<std::string_view> target{" rrrr ", "rwwwwr", "rwrrwr", "rwrrwr", "rwwwwr", " rrrr "};
        const std::vector<std::string_view> bear{"nn  nn", "nnnnnn", "nknnkn", " cccc ", " nnnn ", "nnccnn", "nnccnn", " nnnn ", "nn  nn"};
        const std::vector<std::string_view> rabbit{"p  p", "p  p", "pppp", "kppk", "pwwp", " pp ", "pwwp", "pwwp", "p  p"};
        const int turn = s < 0 ? 1 : 3;
        const int many = static_cast<int>((w - 1.4f) / 0.85f);
        for (int i = 0; i < many; i++) {
            const float at = z - 1.1f - (w - 2.2f) * static_cast<float>(i) / static_cast<float>(std::max(1, many - 1));
            if (range) {
                b.kind = 4;
                b.Sprite({s * 6.2f, 1.1f, at}, 0.075f, 2, duck, turn);
                b.kind = 0;
                b.Sprite({s * 6.2f, 1.9f, at}, 0.085f, 1, target, turn);
            } else {
                b.Sprite({s * 6.2f, 1.1f, at}, 0.07f, 4, i % 2 ? bear : rabbit, turn);
                b.Sprite({s * 6.2f, 1.9f, at}, 0.07f, 4, i % 2 ? rabbit : bear, turn);
            }
        }
        const std::vector<std::string_view> cork{"kk        ", " NNkkkkkkk", "NNN  k    "};
        if (range) {
            for (const float at : {0.3f, 0.7f}) {
                b.Sprite({s * 3.7f, 1.0f, z - w * at}, 0.07f, 1, cork, turn);
            }
        }
    };
    stall(1.0f, -2.2f, 6.4f, 0, true);
    stall(-1.0f, -1.6f, 5.4f, 1, false);
    stall(1.0f, -9.6f, 5.6f, 2, false);
    stall(-1.0f, -14.6f, 5.2f, 3, true);
    // The big wheel.
    const V3 hub{9.0f, 12.5f, -40.0f};
    b.cell = 3.0f;
    b.kind = 1;
    b.Cubes(hub - V3{10.92f, 10.92f, 0.14f}, 0.28f, {78, 78, 1}, [](int i, int j, int) -> char {
        const float x = static_cast<float>(i) - 38.5f, y = static_cast<float>(j) - 38.5f;
        const float r = std::hypot(x, y), a = std::atan2(y, x) / 0.6283185f;
        const float off = std::abs(a - std::round(a)) * 0.6283185f * r;
        if (r > 36.0f && r < 38.6f) {
            return static_cast<int>(std::floor((a + 5.0f) * 4.0f)) % 2 ? 'l' : 'R';
        }
        if ((r > 23.0f && r < 24.4f) || r < 3.0f) {
            return 's';
        }
        return off < 0.75f && r < 37.0f ? (static_cast<int>(r) % 6 == 0 ? 'B' : 's') : char{0};
    });
    const std::vector<std::string_view> cabin{"   ss   ", " xxxxxx ", "xxxxxxxx", " s    s ", " s    s ", "xxxxxxxx", "xwwwwwwx", "xxxxxxxx", " xxxxxx "};
    for (int i = 0; i < 10; i++) {
        std::vector<std::string> own(cabin.begin(), cabin.end());
        std::vector<std::string_view> rows;
        for (auto& row : own) {
            std::replace(row.begin(), row.end(), 'x', "rbgvo"[i % 5]);
            rows.push_back(row);
        }
        b.kind = static_cast<uint8_t>(10 + i);
        b.Sprite(hub + V3{0, -1.9f, 1.0f}, 0.22f, 6, rows, 0);
    }
    b.kind = 0;
    for (const float z : {-1.0f, 2.2f}) { // its legs
        for (int i = 0; i < 25; i++) {
            const float y = 0.5f * static_cast<float>(i), x = 0.26f * static_cast<float>(24 - i) + 0.3f;
            for (const float s : {-1.0f, 1.0f}) {
                b.Block(hub[0] + s * x, y, hub[2] + z, 0.34f, 0.5f, 0.3f, kGold, kGold, true);
            }
        }
    }
    // The carousel.
    b.cell = 0.9f;
    b.kind = 2;
    const V3 round{-9.6f, 0, -20.0f};
    b.Cubes(round + V3{-3.9f, 0.1f, -3.9f}, 0.26f, {30, 2, 30}, [](int i, int j, int k) -> char {
        const float r = std::hypot(static_cast<float>(i) - 14.5f, static_cast<float>(k) - 14.5f);
        return r < 14.8f ? (j ? 'n' : 'Y') : char{0};
    });
    b.Cubes(round + V3{-4.2f, 3.4f, -4.2f}, 0.28f, {30, 9, 30}, [](int i, int j, int k) -> char {
        const float x = static_cast<float>(i) - 14.5f, z = static_cast<float>(k) - 14.5f, r = std::hypot(x, z);
        if (r > (j < 2 ? 14.8f : 14.8f - static_cast<float>(j - 1) * 1.9f)) {
            return 0;
        }
        if (j < 2) {
            return r > 13.4f && (i + k) % 3 == 0 ? 'l' : 'Y';
        }
        return static_cast<int>(std::floor((std::atan2(x, z) + 3.1415927f) * 1.9098593f)) % 2 ? 'p' : 'w';
    });
    b.Cubes(round + V3{-0.6f, 0.62f, -0.6f}, 0.3f, {4, 10, 4}, [](int, int j, int) -> char { return j % 3 ? 'w' : 'Y'; });
    const std::vector<std::string_view> horse{"       ww  ", "      wwww ", "      wwkw ", "ww   wwwwww", "wwwrrwww ww", "wwwrrwww   ",
                                              " wwwwwww   ", " ww   ww   ", " w     w   ", "ww      w  "};
    for (int i = 0; i < 8; i++) {
        const float a = static_cast<float>(i) * 0.7853982f;
        const float x = round[0] + std::sin(a) * 2.9f, z = round[2] + std::cos(a) * 2.9f;
        b.Block(x, 0.62f, z, 0.08f, 2.78f, 0.08f, kGold, kGold);
        b.Sprite({x, 1.0f + 0.4f * static_cast<float>(i % 2), z}, 0.11f, 3, horse, i % 4 == 0 ? 0 : i % 4 == 2 ? 1 : i % 2 ? (i < 4 ? 0 : 2) : 3);
    }
    b.kind = 0;
    b.Light(round + V3{0, 2.8f, 0}, {1.6f, 1.1f, 0.7f}, 3.5f);
    // Strings of bulbs over the way, on their posts.
    for (const float z : {-1.0f, -8.6f, -15.8f, -26.0f, 5.0f}) {
        for (const float s : {-1.0f, 1.0f}) {
            b.Block(s * 2.9f, 0, z, 0.14f, 4.6f, 0.14f, kGold, kGold);
            b.Cubes({s * 2.9f - 0.15f, 4.6f, z - 0.15f}, 0.1f, {3, 3, 3}, [](int, int, int) -> char { return 'l'; });
            b.Light({s * 2.9f, 4.3f, z + 0.25f}, {1.1f, 0.75f, 0.4f}, 2.0f);
        }
    }
    const auto string = [&](const V3& from, const V3& to) {
        for (int i = 1; i < 12; i++) {
            const float t = static_cast<float>(i) / 12.0f;
            const V3 at = from + (to - from) * t - V3{0, 0.9f * 4.0f * t * (1.0f - t), 0};
            b.Cubes(at, 0.09f, {1, 1, 1}, [i](int, int, int) -> char { return i % 3 == 0 ? 'R' : i % 3 == 1 ? 'l' : 'B'; });
        }
    };
    for (const float s : {-1.0f, 1.0f}) {
        string({s * 2.9f, 4.7f, 5.0f}, {s * 2.9f, 4.7f, -1.0f});
        string({s * 2.9f, 4.7f, -1.0f}, {s * 2.9f, 4.7f, -8.6f});
        string({s * 2.9f, 4.7f, -8.6f}, {s * 2.9f, 4.7f, -15.8f});
        string({s * 2.9f, 4.7f, -15.8f}, {s * 2.9f, 4.7f, -26.0f});
    }
    string({-2.9f, 4.7f, -26.0f}, {2.9f, 4.7f, -26.0f});
    // Balloons, and a popcorn cart.
    b.kind = 3;
    {
        int n = 0;
        for (const auto& [x, z] : {std::pair{-3.1f, -8.2f}, std::pair{3.0f, -17.0f}, std::pair{-3.4f, 3.4f}}) {
            for (int i = 0; i < 6; i++, n++) {
                const float bx = x + (Chance(n, 71) - 0.5f) * 0.8f + 0.0127f * static_cast<float>(i), bz = z + (Chance(n, 72) - 0.5f) * 0.8f;
                const float y = 2.0f + 0.233f * static_cast<float>(i) + 0.0131f * static_cast<float>(n);
                const char c = "rbgpvo"[n % 6];
                b.Ball({bx, y, bz}, 0.24f, 0.08f, [c](float, float, float) -> char { return c; }, {1.0f, 1.2f, 1.0f});
                b.Cubes({bx - 0.01f, 0.9f, bz - 0.01f}, 0.02f, {1, static_cast<int>((y - 1.2f) / 0.02f), 1}, [](int, int, int) -> char { return 'w'; });
            }
        }
    }
    b.kind = 0;
    const std::vector<std::string_view> cart{"rwrwrwrwrwrw", "rwrwrwrwrwrw", " s        s ", " s wwcww  s ", " swcwwcwwws ", " scwwcwwcws ",
                                             "rrrrrrrrrrrr", "rYYYYYYYYYYr", "rrrrrrrrrrrr", "rrrrrrrrrrrr", "  kk    kk  ", "  kk    kk  "};
    b.Sprite({-3.4f, 0, -9.6f}, 0.14f, 6, cart, 1);
    b.Light({-2.6f, 1.6f, -9.6f}, {0.8f, 0.6f, 0.3f}, 1.2f);
    // Far hills, dark against the evening.
    b.cell = 10.0f;
    for (const auto& [x, z, r] : {std::array{-60.0f, -86.0f, 34.0f}, std::array{40.0f, -100.0f, 44.0f}, std::array{92.0f, -10.0f, 32.0f},
                                  std::array{-98.0f, 10.0f, 34.0f}, std::array{0.0f, 100.0f, 44.0f}}) {
        b.Ball({x, -2.0f, z}, r, 2.4f, [](float, float, float) -> char { return 'k'; }, {1.0f, 0.36f, 0.5f});
    }
    auto pages = Pages(b.colours);
    Specks({pages, kTurf}, {150, 128, 96}, {112, 92, 72}, {188, 164, 124}, 14, 8);
    Page(pages, kPlanks).Boards({172, 116, 72}, {112, 70, 48});
    Page(pages, kStall).Boards({216, 84, 80}, {148, 44, 56});
    Page stripes(pages, kStripes), gold(pages, kGold);
    for (int y = 0; y < kN; y++) {
        for (int x = 0; x < kN; x++) {
            stripes.Dot(x, y, x / 8 % 2 ? Rgb{250, 242, 226} : Rgb{220, 48, 56});
            gold.Dot(x, y, (x + y) % 16 < 3 ? Rgb{255, 232, 144} : Rgb{224, 164, 56});
        }
    }
    Signs(pages, kFairA, {"SHOOT", "PRIZES", "TOYS", "DUCKS"}, {{{255, 220, 96}, {255, 120, 168}, {120, 212, 255}, {160, 255, 140}}}, {60, 20, 60});
    Signs(pages, kFairB, {"FUN", "GAMES", "TICKET", "SNACKS"}, {{{255, 220, 96}, {255, 120, 168}, {120, 212, 255}, {160, 255, 140}}}, {60, 20, 60});
    return {Finish(b, look), std::move(pages), look};
}

Scene3d Make3dScene(PlaySpace space) {
    switch (space) {
    case PlaySpace::DuckHunt:
        return MakeMeadow();
    case PlaySpace::FutureWar:
        return MakeFutureWar();
    case PlaySpace::Space:
        return MakeDeepSpace();
    case PlaySpace::City:
        return MakeCity();
    case PlaySpace::Zombies:
        return MakeZombieIsland();
    case PlaySpace::Fair:
        return MakeFairground();
    case PlaySpace::Lobby:
        return MakeLobby();
    case PlaySpace::Hangar:
        return MakeHangar();
    case PlaySpace::Concert:
        return MakeConcert();
    case PlaySpace::Jungle:
        return MakeJungle();
    default:
        return MakeTown();
    }
}

} // namespace FrameXr::Vis
