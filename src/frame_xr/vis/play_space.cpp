// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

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
    }
    return s.Big();
}

std::vector<SceneQuad> PlaySpaceScene(PlaySpace space, const Input::PanelQuad& screen) {
    std::vector<SceneQuad> out;
    const float W = screen.width_m, H = screen.height_m;
    if (space != PlaySpace::DuckHunt || W <= 0.0f || H <= 0.0f) {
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
