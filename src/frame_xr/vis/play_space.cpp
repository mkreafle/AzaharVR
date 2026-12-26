// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string_view>
#include <utility>

#include "frame_xr/vis/play_space.h"

namespace FrameXr::Vis {

namespace {

constexpr int kPixel = 4; ///< art pixels to one of the drawing's
constexpr int kW = kSpaceArtW / kPixel, kH = kSpaceArtH / kPixel;

struct Rgb {
    uint8_t r, g, b;
};
constexpr Rgb kDark{0, 72, 16}, kLeaf{0, 152, 24}, kLight{112, 208, 40}, kBark{120, 64, 8},
    kBarkDark{72, 36, 4}, kBarkLight{184, 112, 40}, kWhite{252, 252, 252}, kShade{168, 212, 252},
    kPetal{248, 88, 120}, kYolk{252, 200, 40};

/// A part of the sheet, in the drawing's pixels, with an empty one on each side.
struct Cell {
    int x, y, w, h;
};
/// The pictures: what stands to the left and to the right of the screen, and the grass under it.
constexpr Cell kLeft{0, 0, 86, 95}, kRight{87, 0, 86, 95}, kFront{0, 96, 86, 20};

/// A `w` x `h` thing in `panel`, from its top left.
constexpr Cell In(const Cell& panel, int x, int y, int w, int h) {
    return {panel.x + x, panel.y + y, w, h};
}
constexpr int kGrassH = 20;
constexpr int kTreeH = 76;

struct Blob {
    float x, y, r;
};

class Sheet {
public:
    Sheet() : px(static_cast<std::size_t>(kW * kH)), on(px.size()) {}

    void Dot(const Cell& c, int x, int y, Rgb col) {
        if (x < 1 || y < 1 || x >= c.w - 1 || y >= c.h - 1) {
            return;
        }
        const auto i = static_cast<std::size_t>((c.y + y) * kW + c.x + x);
        px[i] = col;
        on[i] = true;
    }
    void Box(const Cell& c, int x, int y, int w, int h, Rgb col) {
        for (int j = y; j < y + h; j++) {
            for (int i = x; i < x + w; i++) {
                Dot(c, i, j, col);
            }
        }
    }
    void Framed(const Cell& c, int x, int y, int w, int h, Rgb line, Rgb body) {
        Box(c, x, y, w, h, line);
        Box(c, x + 1, y + 1, w - 2, h - 2, body);
    }
    /// Round clumps as one shape: a dark outline, lit from the top left, dithered below.
    template <std::size_t N>
    void Clumps(const Cell& c, const std::array<Blob, N>& blobs, Rgb line, Rgb body, Rgb light) {
        const auto in = [&](int x, int y) {
            return std::any_of(blobs.begin(), blobs.end(), [&](const Blob& b) {
                return std::hypot(static_cast<float>(x) - b.x, static_cast<float>(y) - b.y) <= b.r + 0.4f;
            });
        };
        for (int y = 0; y < c.h; y++) {
            for (int x = 0; x < c.w; x++) {
                if (!in(x, y)) {
                    continue;
                }
                Rgb col = body;
                float lit = 0.0f, low = 1.0f;
                for (const Blob& b : blobs) {
                    const float dx = (static_cast<float>(x) - b.x) / b.r;
                    const float dy = (static_cast<float>(y) - b.y) / b.r;
                    if (dx * dx + dy * dy <= 1.0f) {
                        lit = std::max(lit, -(dx + dy * 1.4f));
                        low = std::min(low, dy);
                    }
                }
                if (lit > 0.95f || (lit > 0.6f && (x + y) % 2 == 0)) {
                    col = light;
                } else if (low > 0.45f && (x + y) % 2 == 0) {
                    col = line;
                }
                if (!in(x - 1, y) || !in(x + 1, y) || !in(x, y - 1) || !in(x, y + 1)) {
                    col = line;
                }
                Dot(c, x, y, col);
            }
        }
    }
    std::vector<uint8_t> Big() const {
        std::vector<uint8_t> out(static_cast<std::size_t>(kSpaceArtW * kSpaceArtH) * 4, 0);
        for (int y = 0; y < kSpaceArtH; y++) {
            for (int x = 0; x < kSpaceArtW; x++) {
                const auto i = static_cast<std::size_t>(y / kPixel * kW + x / kPixel);
                if (on[i]) {
                    uint8_t* const o = &out[static_cast<std::size_t>(y * kSpaceArtW + x) * 4];
                    o[0] = px[i].r;
                    o[1] = px[i].g;
                    o[2] = px[i].b;
                    o[3] = 255;
                }
            }
        }
        return out;
    }

private:
    std::vector<Rgb> px;
    std::vector<bool> on;
};

void DrawTree(Sheet& s, const Cell& c) {
    for (int y = 30; y < c.h; y++) {
        const int half = y > 68 ? 4 + (y - 68) / 2 : 4;
        for (int x = 20 - half; x < 20 + half; x++) {
            const bool edge = x == 20 - half || x == 20 + half - 1;
            const bool grain = (y / 3 + x * 2) % 7 == 0;
            s.Dot(c, x, y, edge || grain ? kBarkDark : x < 19 ? kBarkLight : kBark);
        }
    }
    for (int i = 0; i < 9; i++) { // a branch to each side
        for (int t = 0; t < 3; t++) {
            s.Dot(c, 23 + i, 46 - i + t, t == 2 ? kBarkDark : kBark);
            s.Dot(c, 16 - i, 52 - i + t, t == 2 ? kBarkDark : kBarkLight);
        }
    }
    s.Clumps(c,
             std::array<Blob, 8>{{{20, 12, 11}, {10, 20, 9}, {30, 20, 9}, {20, 26, 11},
                                  {8, 31, 7}, {32, 31, 7}, {33, 38, 5}, {7, 42, 5}}},
             kDark, kLeaf, kLight);
}

void DrawGrass(Sheet& s, const Cell& c) {
    for (int x = 0; x < c.w; x++) {
        // blades of a few heights, the same at both ends so that strips join
        static constexpr std::array<int, 11> kTips{7, 3, 8, 5, 9, 2, 6, 9, 4, 8, 5};
        const int tip = kTips[static_cast<std::size_t>(x * 7 % 11)];
        for (int y = tip; y < c.h; y++) {
            const int in = y - tip;
            const bool dark = in == 0 || (y > 10 && (x * 5 + y * 3) % 11 == 0) ||
                              (y > 15 && (x + y) % 2 == 0);
            s.Dot(c, x, y, dark ? kDark : in < 4 || (x * 3 + y) % 13 == 0 ? kLight : kLeaf);
        }
    }
}

void DrawFlowers(Sheet& s, const Cell& c) {
    for (const auto& [x, y] : {std::pair{5, 6}, std::pair{12, 3}, std::pair{18, 8}}) {
        for (int i = y; i < c.h; i++) {
            s.Dot(c, x, i, kLeaf);
        }
        s.Dot(c, x + 1, y + 7, kLight);
        s.Dot(c, x + 2, y + 6, kLight);
        s.Dot(c, x - 1, y + 5, kLight);
        for (int d = -2; d <= 2; d++) {
            for (int e = -2; e <= 2; e++) {
                if (std::abs(d) + std::abs(e) <= 2) {
                    s.Dot(c, x + d, y + e, kPetal);
                }
            }
        }
        s.Dot(c, x, y, kYolk);
    }
}

// ---- The Old West town: dusty wood in the evening sun ----

constexpr Rgb kPlank{188, 116, 60}, kPlankDark{140, 80, 36}, kInk{52, 28, 20},
    kRedPlank{172, 68, 44}, kRedDark{120, 40, 28}, kCream{252, 224, 168}, kGlow{252, 184, 64},
    kDust{216, 160, 96}, kDustDark{168, 112, 60}, kDustLight{244, 200, 136}, kCactus{56, 136, 64},
    kCactusDark{24, 80, 48}, kCactusLight{128, 188, 88}, kIron{104, 104, 120},
    kIronLight{176, 176, 192};

/// Boards one over the other, with a gap and a nail here and there.
void Boards(Sheet& s, const Cell& c, int x, int y, int w, int h, Rgb body, Rgb dark) {
    s.Framed(c, x, y, w, h, kInk, body);
    for (int j = 1; j < h - 1; j++) {
        for (int i = 1; i < w - 1; i++) {
            const bool gap = j % 5 == 0;
            const bool joint = (i + j / 5 * 11) % 23 == 0;
            if (gap || joint || (i * 7 + j * 13) % 41 == 0) {
                s.Dot(c, x + i, y + j, dark);
            }
        }
    }
}

void Write(Sheet& s, const Cell& c, int x, int y, std::string_view text, Rgb col) {
    static constexpr std::string_view kLetters = "ABIJLNOS";
    static constexpr std::array<std::array<uint8_t, 7>, 8> kRows{{
        {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
        {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110},
        {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
        {0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100},
        {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111},
        {0b10001, 0b11001, 0b10101, 0b10101, 0b10011, 0b10001, 0b10001},
        {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
        {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110},
    }};
    for (const char letter : text) {
        const auto& rows = kRows[kLetters.find(letter)];
        for (int j = 0; j < 7; j++) {
            for (int i = 0; i < 5; i++) {
                if (rows[static_cast<std::size_t>(j)] >> (4 - i) & 1) {
                    s.Dot(c, x + i, y + j, col);
                }
            }
        }
        x += 6;
    }
}

/// A window with the lamp lit inside; `bars`: the jail's.
void Window(Sheet& s, const Cell& c, int x, int y, int w, int h, bool bars) {
    s.Framed(c, x, y, w, h, kInk, bars ? kInk : kGlow);
    for (int i = 2; i < w - 2; i++) {
        for (int j = 2; j < h - 2; j++) {
            if (bars) {
                if (i % 3 == 0) {
                    s.Dot(c, x + i, y + j, kIronLight);
                }
            } else if (i == w / 2 || j == h / 2) {
                s.Dot(c, x + i, y + j, kInk);
            } else if (i < w / 2 && j < h / 2) {
                s.Dot(c, x + i, y + j, kCream);
            }
        }
    }
}

/// A saguaro, `h` high on its foot, with an arm to each side.
void DrawCactus(Sheet& s, const Cell& c) {
    const auto limb = [&](int x, int y, int w, int h) {
        for (int j = 0; j < h; j++) {
            for (int i = 0; i < w; i++) {
                if (j == 0 && (i == 0 || i == w - 1)) {
                    continue; // a round top
                }
                const bool line = i == 0 || i == w - 1 || j == 0;
                s.Dot(c, x + i, y + j,
                      line                              ? kCactusDark
                      : i == 1 || (i % 3 == 1 && j % 4) ? kCactusLight
                                                        : kCactus);
            }
        }
    };
    const int mid = c.w / 2, third = c.h / 3;
    limb(1, third - 2, 5, c.h / 3);
    limb(1, third - 2 + c.h / 3 - 4, mid - 2, 5);
    limb(c.w - 6, third / 2, 5, c.h / 3 + 3);
    limb(mid, third / 2 + c.h / 3 - 1, c.w - mid - 1, 5);
    limb(mid - 4, 1, 8, c.h - 1);
}

void DrawBarrel(Sheet& s, const Cell& c) {
    for (int y = 1; y < c.h - 1; y++) {
        const int in = y < 3 || y > c.h - 4 ? 1 : 0;
        for (int x = 1 + in; x < c.w - 1 - in; x++) {
            const bool side = x == 1 + in || x == c.w - 2 - in || y == 1 || y == c.h - 2;
            const bool hoop = y == 4 || y == c.h - 5;
            s.Dot(c, x, y,
                  side       ? kInk
                  : hoop     ? kIron
                  : x % 4 == 0 ? kPlankDark
                  : x < c.w / 2 ? kDustDark
                                : kPlank);
        }
    }
}

void DrawSaloon(Sheet& s, const Cell& c) {
    // The front with its stepped top
    Boards(s, c, 6, 1, c.w - 12, 12, kRedPlank, kRedDark);
    Boards(s, c, 1, 11, c.w - 2, 32, kRedPlank, kRedDark);
    s.Framed(c, 8, 5, c.w - 16, 13, kInk, kCream);
    Write(s, c, c.w / 2 - 17, 8, "SALOON", kRedDark);
    Window(s, c, 6, 23, 11, 14, false);
    Window(s, c, c.w / 2 - 6, 23, 12, 14, false);
    Window(s, c, c.w - 17, 23, 11, 14, false);
    // The porch: a roof on posts, dark behind, the swing doors
    Boards(s, c, 3, 46, c.w - 6, c.h - 46, kRedDark, kInk);
    s.Framed(c, 1, 41, c.w - 2, 6, kInk, kPlank);
    s.Box(c, 2, 43, c.w - 4, 1, kPlankDark);
    const int door = c.w / 2 - 8;
    s.Framed(c, door, 52, 16, c.h - 52, kInk, kGlow);
    for (const int x : {door + 1, door + 8}) {
        s.Framed(c, x, 58, 7, 13, kInk, kPlank);
        for (int j = 60; j < 70; j += 2) {
            s.Box(c, x + 2, j, 3, 1, kPlankDark);
        }
    }
    Window(s, c, 7, 53, 10, 12, false);
    Window(s, c, c.w - 17, 53, 10, 12, false);
    for (const int x : {2, c.w - 5}) {
        s.Framed(c, x, 46, 3, c.h - 46, kInk, kPlank);
    }
}

void DrawJail(Sheet& s, const Cell& c) {
    Boards(s, c, 1, 1, c.w - 2, 18, kPlank, kPlankDark);
    s.Framed(c, c.w / 2 - 15, 4, 30, 11, kInk, kCream);
    Write(s, c, c.w / 2 - 11, 6, "JAIL", kInk);
    Boards(s, c, 3, 18, c.w - 6, c.h - 18, kPlank, kPlankDark);
    s.Framed(c, 1, 17, c.w - 2, 5, kInk, kPlankDark);
    Window(s, c, 6, 27, 14, 12, true);
    s.Framed(c, c.w - 19, 27, 12, c.h - 27, kInk, kPlankDark); // the door, with a star
    s.Box(c, c.w - 9, 41, 1, 2, kGlow);
    for (const auto& [x, y, w] : {std::array{5, 0, 1}, std::array{4, 1, 3}, std::array{2, 2, 7},
                                  std::array{3, 3, 5}, std::array{3, 4, 5}, std::array{2, 5, 2},
                                  std::array{7, 5, 2}}) {
        s.Box(c, c.w - 19 + x, 31 + y, w, 1, kGlow);
    }
}

/// A water tower on four legs.
void DrawTower(Sheet& s, const Cell& c) {
    for (int i = 0; i < 9; i++) { // the roof
        const int half = 2 + i * (c.w / 2 - 3) / 8;
        s.Box(c, c.w / 2 - half, 1 + i, half * 2 + c.w % 2, 1, kInk);
        s.Box(c, c.w / 2 - half + 1, 1 + i, half * 2 + c.w % 2 - 2, 1, i % 3 == 2 ? kRedDark : kRedPlank);
    }
    s.Framed(c, 3, 10, c.w - 6, 26, kInk, kPlank);
    for (int x = 6; x < c.w - 4; x += 4) {
        s.Box(c, x, 11, 1, 24, kPlankDark);
    }
    for (const int y : {15, 29}) {
        s.Box(c, 4, y, c.w - 8, 1, kIron);
    }
    s.Framed(c, 1, 35, c.w - 2, 4, kInk, kPlankDark);
    for (int j = 39; j < c.h; j++) {
        const int t = (j - 39) % 20;
        const int in = (c.w - 10) * t / 20;
        s.Box(c, 5 + in, j, 1, 1, kPlankDark); // the braces
        s.Box(c, c.w - 6 - in, j, 1, 1, kPlankDark);
        for (const int x : {3, c.w - 6}) {
            s.Dot(c, x, j, kInk);
            s.Dot(c, x + 1, j, kPlank);
            s.Dot(c, x + 2, j, kInk);
        }
    }
}

/// Dusty ground from row `top` down, with stones and dry grass.
void DrawDust(Sheet& s, const Cell& c, int top) {
    for (int x = 0; x < c.w; x++) {
        const int from = top + (x * 5 % 7 == 0 || x % 11 < 4 ? 0 : 1);
        for (int y = from; y < c.h; y++) {
            const bool stone = (x / 2 * x / 2 * 3 + y / 2 * 29) % 47 == 5;
            const bool dark = y == c.h - 2 || (y > c.h - 6 && (x + y) % 2 == 0);
            s.Dot(c, x, y,
                  y == from ? kDustLight : dark ? kDustDark : stone ? kIronLight : kDust);
        }
    }
    for (int x = 9; x < c.w - 6; x += 19) {
        for (const auto& [dx, up] : {std::pair{0, 2}, std::pair{1, 4}, std::pair{2, 1},
                                     std::pair{3, 3}, std::pair{4, 2}}) {
            s.Box(c, x + dx, top - up + 1, 1, up + 1, dx % 2 ? kPlank : kPlankDark);
        }
    }
}

void DrawFence(Sheet& s, const Cell& c) {
    for (const int y : {5, 9}) {
        s.Box(c, 0, y, c.w, 1, kPlank);
        s.Box(c, 0, y + 1, c.w, 1, kPlankDark);
    }
    for (int x = 4; x < c.w - 3; x += 15) {
        s.Framed(c, x, 2, 4, 11, kInk, kPlank);
    }
}

/// A point `s` metres to the right of the screen's middle, along it and then along the wings that
/// go on from its sides towards the player, and the way to the right there.
struct Spot {
    Input::Vec3f at;
    float turn = 0.0f; ///< radians, positive with the right end towards the player
};

constexpr float kWing = 0.6f; ///< radians the wings turn in

Spot Along(const Input::PanelQuad& screen, float s) {
    const float half = screen.width_m * 0.5f, r = screen.curve_radius;
    const float side = s < 0.0f ? -1.0f : 1.0f;
    const float a = r > 0.0f ? half / r : 0.0f;
    const Input::Vec3f edge{side * (r > 0.0f ? r * std::sin(a) : half), 0.0f,
                            r > 0.0f ? r * (1.0f - std::cos(a)) : 0.0f};
    const float turn = std::min(a + kWing, 1.4f), past = std::abs(s) - half;
    return {{edge.x + side * past * std::cos(turn), 0.0f, edge.z + past * std::sin(turn)},
            side * turn};
}

} // namespace

std::vector<uint8_t> PlaySpaceArt(PlaySpace space) {
    Sheet s;
    if (space == PlaySpace::DuckHunt) {
        constexpr std::array<Blob, 5> cloud{{{7, 10, 5}, {15, 7, 6}, {24, 7, 5}, {32, 10, 5},
                                             {20, 11, 4}}};
        constexpr int kGround = kLeft.h - 7; ///< where things stand, behind the grass
        s.Clumps(In(kLeft, 2, 7, 40, 16), cloud, kShade, kWhite, kWhite);
        DrawTree(s, In(kLeft, 39, kGround - kTreeH, 40, kTreeH));
        s.Clumps(In(kLeft, 7, kGround - 18, 30, 18),
                 std::array<Blob, 4>{{{7, 12, 6}, {15, 8, 7}, {23, 12, 6}, {15, 15, 8}}}, kDark,
                 kLeaf, kLight);
        s.Clumps(In(kRight, 12, 0, 40, 16), cloud, kShade, kWhite, kWhite);
        s.Clumps(In(kRight, 5, kGround - 26, 44, 26),
                 std::array<Blob, 6>{{{9, 18, 8}, {18, 11, 9}, {29, 10, 8}, {36, 18, 7},
                                      {22, 21, 9}, {30, 22, 8}}},
                 kDark, kLeaf, kLight);
        DrawFlowers(s, In(kRight, 54, kGround - 18, 24, 18));
        for (const Cell& panel : {kLeft, kRight}) {
            DrawGrass(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH));
        }
        DrawGrass(s, kFront);
    } else if (space == PlaySpace::OldWest) {
        constexpr int kGround = kLeft.h - 8;
        DrawSaloon(s, In(kLeft, 26, kGround - 80, 58, 80));
        DrawCactus(s, In(kLeft, 3, kGround - 40, 21, 40));
        DrawBarrel(s, In(kLeft, 25, kGround - 14, 13, 16));
        DrawTower(s, In(kRight, 53, kGround - 82, 31, 82));
        DrawJail(s, In(kRight, 3, kGround - 60, 48, 60));
        DrawBarrel(s, In(kRight, 45, kGround - 14, 13, 16));
        DrawBarrel(s, In(kRight, 55, kGround - 12, 13, 16));
        DrawCactus(s, In(kRight, 67, kGround - 26, 17, 28));
        for (const Cell& panel : {kLeft, kRight}) {
            DrawDust(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH), 10);
        }
        DrawFence(s, kFront);
        DrawDust(s, kFront, 10);
    }
    return s.Big();
}

std::vector<SceneQuad> PlaySpaceScene(PlaySpace space, const Input::PanelQuad& screen) {
    std::vector<SceneQuad> out;
    const float W = screen.width_m, H = screen.height_m;
    if (space == PlaySpace::None || W <= 0.0f || H <= 0.0f) {
        return out;
    }
    const float px = H / 66.0f; ///< metres to one of the drawing's pixels
    const float grass_h = static_cast<float>(kGrassH) * px;
    /// Everything's bottom: the grass's tips (its top two rows are empty) meet the screen's bottom.
    const float ground = -H * 0.5f - grass_h + px * 2.0f;
    // `at`: the middle, from the screen's; `out_m`: towards the player
    const auto put = [&](const Cell& c, const Spot& spot, float out_m, float width, float height) {
        const Input::Quatf q{0.0f, std::sin(-spot.turn * 0.5f), 0.0f, std::cos(spot.turn * 0.5f)};
        const Input::Vec3f p = Input::Vec3f{spot.at.x, ground + height * 0.5f, spot.at.z} +
                               Input::Rotate(q, {0.0f, 0.0f, out_m});
        out.push_back({c.x * kPixel, c.y * kPixel, c.w * kPixel, c.h * kPixel,
                       {Input::Multiply(screen.pose.orientation, q),
                        screen.pose.position + Input::Rotate(screen.pose.orientation, p)},
                       width, height});
    };
    const float wing = static_cast<float>(kLeft.w) * px;
    const float middle = W * 0.5f + wing * 0.5f - px * 2.0f;
    for (const float side : {-1.0f, 1.0f}) {
        put(side < 0.0f ? kLeft : kRight, Along(screen, side * middle), 0.03f, wing,
            static_cast<float>(kLeft.h) * px);
    }
    // Under the picture, from one side's edge to the other's (in front of a bent screen's middle).
    const Spot edge = Along(screen, W * 0.5f);
    put(kFront, {{0.0f, 0.0f, edge.at.z}, 0.0f}, 0.05f, edge.at.x * 2.0f + px * 2.0f, grass_h);
    return out;
}

} // namespace FrameXr::Vis
