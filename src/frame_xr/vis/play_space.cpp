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
/// The drifting smoke's picture, and the drifting rocks', as long as the sheet: it repeats after kDrift of the drawing's
/// pixels, so a window as wide as kFront slides over it without an end.
constexpr Cell kSmoke{0, 96, kW, 20};
constexpr int kDrift = 96;
static_assert(1 + kDrift + kFront.w <= kSmoke.w - 1);
constexpr double kDriftSpeed = 10.0; ///< art pixels a second
constexpr int kGrassH = 20;
constexpr int kTreeH = 76;

struct Blob {
    float x, y, r;
};

class Sheet {
public:
    Sheet() : px(static_cast<std::size_t>(kW * kH)), alpha(px.size()) {}

    void Dot(const Cell& c, int x, int y, Rgb col) {
        if (x < 1 || y < 1 || x >= c.w - 1 || y >= c.h - 1) {
            return;
        }
        const auto i = static_cast<std::size_t>((c.y + y) * kW + c.x + x);
        px[i] = col;
        alpha[i] = 1.0f;
    }
    /// Smoke or light, `a` of 1 thick, over what is there.
    void Haze(const Cell& c, int x, int y, Rgb col, float a) {
        if (x < 1 || y < 1 || x >= c.w - 1 || y >= c.h - 1 || a <= 0.0f) {
            return;
        }
        const auto i = static_cast<std::size_t>((c.y + y) * kW + c.x + x);
        const float under = alpha[i] * (1.0f - a), sum = a + under;
        const auto mix = [&](uint8_t top, uint8_t below) {
            return static_cast<uint8_t>((top * a + below * under) / sum + 0.5f);
        };
        px[i] = {mix(col.r, px[i].r), mix(col.g, px[i].g), mix(col.b, px[i].b)};
        alpha[i] = sum;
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
                if (const float a = alpha[i]; a > 0.0f) {
                    uint8_t* const o = &out[static_cast<std::size_t>(y * kSpaceArtW + x) * 4];
                    const auto part = [a](uint8_t v) { return static_cast<uint8_t>(v * a + 0.5f); };
                    o[0] = part(px[i].r);
                    o[1] = part(px[i].g);
                    o[2] = part(px[i].b);
                    o[3] = part(255);
                }
            }
        }
        return out;
    }

private:
    std::vector<Rgb> px;
    std::vector<float> alpha;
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
    static constexpr std::string_view kLetters = "ABIJLNOSCDEPR";
    static constexpr std::array<std::array<uint8_t, 7>, 13> kRows{{
        {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
        {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110},
        {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
        {0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100},
        {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111},
        {0b10001, 0b11001, 0b10101, 0b10101, 0b10011, 0b10001, 0b10001},
        {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
        {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110},
        {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110},
        {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110},
        {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111},
        {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000},
        {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001},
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

// ---- The future war: a city in ruins at night, lit by its fires ----

constexpr Rgb kNight{24, 26, 52}, kSteel{76, 88, 132}, kSteelDark{46, 54, 90},
    kSteelLight{136, 152, 200}, kFire{252, 120, 32}, kFireDark{208, 48, 24},
    kFireLight{252, 220, 104}, kBone{220, 220, 204}, kBoneDark{140, 140, 148},
    kSmokeCol{150, 156, 184}, kBeamCol{128, 196, 252}, kEye{252, 40, 40},
    kRust{156, 80, 56}, kRustDark{104, 48, 40}, kRustLight{212, 132, 88};

/// Flames on row `foot`, `w` wide and about `h` high.
void DrawFire(Sheet& s, const Cell& c, int x, int foot, int w, int h) {
    static constexpr std::array<int, 8> kTongues{5, 8, 6, 10, 7, 9, 4, 6}; // tenths
    for (int i = 0; i < w; i++) {
        const float side = 1.0f - std::abs(2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(w) - 1.0f);
        const int up = static_cast<int>(static_cast<float>(h * kTongues[static_cast<std::size_t>(i % 8)]) *
                                        0.1f * std::min(1.0f, 0.35f + side));
        for (int j = 0; j < up; j++) {
            s.Dot(c, x + i, foot - j,
                  j >= up - 2 || side < 0.2f ? kFireDark : j > up / 2 || side < 0.45f ? kFire : kFireLight);
        }
    }
}

/// What is left of a tower: `tops`, how far down its top is broken off, four pixels to each.
template <std::size_t N>
void DrawRuin(Sheet& s, const Cell& c, const std::array<int, N>& tops) {
    const auto top = [&](int x) {
        const auto n = static_cast<std::size_t>(std::clamp(x / 4, 0, static_cast<int>(N) - 1));
        return tops[n] + (x * 5 % 3);
    };
    // Bent bars of its frame, over the broken edge
    for (int x = 4; x < c.w - 3; x += 9) {
        const int from = top(x), lean = x % 2 ? 1 : -1;
        for (int j = 0; j < 9; j++) {
            s.Dot(c, x + (j > 4 ? lean * (j - 4) / 2 : 0), from - j, kSteelDark);
        }
    }
    for (int x = 1; x < c.w - 1; x++) {
        for (int y = std::max(1, top(x)); y < c.h; y++) {
            const bool edge = x == 1 || x == c.w - 2 || y <= top(x) + 1;
            const bool rim = x == 2 || (y == top(x) + 2);
            const int wx = (x - 4) % 8, wy = (y + 2) % 11, n = (x - 4) / 8, floor = (y + 2) / 11;
            const bool window = x >= 4 && x < c.w - 4 && wx < 5 && wy >= 2 && wy < 8 && y > top(x) + 3;
            Rgb col = (x * 7 + y * 11) % 29 == 0 || wy == 10 ? kSteelDark : kSteel;
            if (window) {
                const int kind = (n * 5 + floor * 3) % 9;
                col = kind == 0 ? (wy > 5 ? kFireLight : wy > 3 ? kFire : kFireDark)
                      : wx == 0 || wy == 2 ? kSteelDark
                                           : kNight;
            }
            s.Dot(c, x, y, edge ? kNight : rim && !window ? kSteelLight : col);
        }
    }
}

/// A burnt out car on its rims.
void DrawWreck(Sheet& s, const Cell& c) {
    DrawFire(s, c, 9, 15, 17, 15);
    s.Framed(c, 8, 11, 17, 8, kNight, kRustDark);
    s.Box(c, 10, 13, 5, 4, kFire);
    s.Box(c, 17, 13, 6, 4, kFireDark);
    s.Framed(c, 1, 17, c.w - 2, 9, kNight, kRust);
    s.Box(c, 2, 18, c.w - 4, 1, kRustLight);
    s.Box(c, 16, 19, 1, 6, kRustDark);
    for (const int x : {6, c.w - 13}) {
        s.Framed(c, x, 22, 7, 7, kNight, kBoneDark);
        s.Box(c, x + 2, 24, 3, 3, kNight);
    }
}

/// A war machine in the air, with its searchlight on the ruins.
void DrawFlyer(Sheet& s, const Cell& c, int light) {
    for (int j = 0; j < light; j++) {
        const int half = 2 + j / 5;
        for (int i = -half; i <= half; i++) {
            const float fade = 1.0f - static_cast<float>(j) / static_cast<float>(light);
            s.Haze(c, c.w / 2 - j / 4 + i, 17 + j, kBeamCol,
                   std::floor((0.12f + 0.4f * fade) * (std::abs(i) == half ? 0.5f : 1.0f) * 10.0f) * 0.1f);
        }
    }
    const int mid = c.w / 2;
    s.Framed(c, 4, 7, c.w - 8, 4, kNight, kSteelDark); // the wing
    for (const int x : {1, c.w - 11}) {
        s.Framed(c, x, 3, 10, 11, kNight, kSteel); // an engine to each side
        s.Box(c, x + 1, 4, 8, 1, kSteelLight);
        for (int j = 7; j < 12; j += 2) {
            s.Box(c, x + 2, j, 6, 1, kNight);
        }
        s.Box(c, x + 2, 14, 6, 1, kFire);
        s.Box(c, x + 3, 15, 4, 1, kFireLight);
    }
    s.Framed(c, mid - 6, 2, 12, 14, kNight, kSteel);
    s.Framed(c, mid - 4, 1, 8, 4, kNight, kSteelLight);
    s.Box(c, mid - 4, 7, 8, 3, kNight);
    s.Box(c, mid - 3, 8, 2, 1, kEye);
    s.Box(c, mid + 1, 8, 2, 1, kEye);
    s.Framed(c, mid - 3, 14, 6, 4, kNight, kBeamCol);
}

void DrawSkull(Sheet& s, const Cell& c, int x, int y) {
    static constexpr std::array<std::string_view, 8> kRows{" ##### ", "#######", "#######", "#oo#oo#",
                                                           "#oo#oo#", "###o###", " ##### ", " #o#o# "};
    for (std::size_t j = 0; j < kRows.size(); j++) {
        for (std::size_t i = 0; i < kRows[j].size(); i++) {
            if (kRows[j][i] != ' ') {
                s.Dot(c, x + static_cast<int>(i), y + static_cast<int>(j),
                      kRows[j][i] == 'o' ? kNight : i > 4 || j > 5 ? kBoneDark : kBone);
            }
        }
    }
}

/// Broken stone, highest in its middle.
void DrawRubble(Sheet& s, const Cell& c) {
    for (int x = 1; x < c.w - 1; x++) {
        const float t = 2.0f * static_cast<float>(x) / static_cast<float>(c.w) - 1.0f;
        const int top = 1 + static_cast<int>(static_cast<float>(c.h - 3) * t * t) + x / 3 * 5 % 3;
        for (int y = top; y < c.h; y++) {
            const int row = y / 4, at = (x + row * 3) % 7;
            s.Dot(c, x, y,
                  y == top || y % 4 == 0 || at == 0 ? kNight
                  : y % 4 == 1 || y == top + 1      ? kSteelLight
                  : (row + x / 7) % 2               ? kSteel
                                                    : kSteelDark);
        }
    }
}

/// Scorched ground: each row one colour along its length, so that it stands still under a window
/// that slides over it.
void DrawAsh(Sheet& s, const Cell& c, int top) {
    for (int y = top; y < c.h; y++) {
        s.Box(c, 0, y, c.w, 1, y == top ? kSteel : y < top + 5 ? kSteelDark : kNight);
    }
}

/// Thin smoke along the ground, in steps like the drawing's colours. The same again after kDrift.
void DrawSmoke(Sheet& s, const Cell& c, int thickest) {
    constexpr float kTurn = 6.2831853f / static_cast<float>(kDrift);
    for (int y = 1; y < c.h - 1; y++) {
        const auto v = static_cast<float>(y);
        const float level = 1.0f - std::abs(v - static_cast<float>(thickest)) / 10.0f;
        for (int x = 1; x < c.w - 1; x++) {
            const float u = static_cast<float>(x) * kTurn;
            const float puff = 0.5f + 0.26f * std::sin(u * 2.0f + v * 0.35f) +
                               0.18f * std::sin(u * 5.0f - v * 0.5f + 1.0f) +
                               0.12f * std::sin(u * 9.0f + v * 0.8f + 2.0f);
            s.Haze(c, x, y, kSmokeCol,
                   std::clamp(std::floor((puff + level - 0.75f) * 6.0f) * 0.13f, 0.0f, 0.65f));
        }
    }
}

// ---- Deep space: a ringed planet, a rocket, a station and drifting rocks ----

constexpr Rgb kPlanet{216, 132, 72}, kPlanetDark{136, 68, 60}, kPlanetLight{252, 204, 132},
    kPlanetLine{72, 32, 52}, kRing{196, 176, 220}, kRingDark{120, 100, 160}, kMoon{152, 168, 184},
    kMoonDark{92, 104, 128}, kMoonLight{216, 228, 236}, kRock{136, 112, 104},
    kRockDark{76, 60, 68}, kRockLight{196, 172, 148}, kPanel{48, 96, 200},
    kPanelLight{120, 176, 252}, kHull{208, 212, 224}, kHullDark{128, 136, 164}, kCabin{252, 228, 120};

/// Stars of a few colours and sizes. The same again after kDrift.
void DrawStars(Sheet& s, const Cell& c, int every) {
    for (int y = 1; y < c.h - 1; y++) {
        for (int x = 1; x < c.w - 1; x++) {
            uint32_t n = static_cast<uint32_t>(x % kDrift) * 7919u + static_cast<uint32_t>(y) * 104729u;
            n = (n ^ (n >> 13)) * 1274126177u;
            n ^= n >> 16;
            if (n % static_cast<uint32_t>(every) != 0) {
                continue;
            }
            const uint32_t kind = n / static_cast<uint32_t>(every) % 8;
            const Rgb col = kind == 0 ? kCabin : kind < 3 ? kPanelLight : kind < 6 ? kHull : kRingDark;
            s.Dot(c, x, y, col);
            if (kind == 1 || kind == 3) { // a bright one twinkles
                for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1},
                                             std::pair{0, -1}}) {
                    s.Haze(c, x + dx, y + dy, col, 0.45f);
                }
            }
        }
    }
}

/// A planet of radius `r` in bands, lit from the top left, with a ring around it if `ring`.
void DrawPlanet(Sheet& s, const Cell& c, float mx, float my, float r, bool ring) {
    const auto on_ring = [&](int x, int y, bool front) {
        // tilted: its right end is up
        const float dx = static_cast<float>(x) - mx, dy = static_cast<float>(y) - my;
        const float u = dx * 0.95f - dy * 0.31f, v = (dx * 0.31f + dy * 0.95f) * 4.2f;
        const float at = std::hypot(u, v) / r;
        if (at < 1.25f || at > 1.8f || (v > 0.0f) != front) {
            return;
        }
        const bool gap = at > 1.5f && at < 1.57f;
        s.Dot(c, x, y, gap ? kPlanetLine : at < 1.36f || at > 1.7f ? kRingDark : kRing);
    };
    const auto each = [&](const auto& f) {
        for (int y = 0; y < c.h; y++) {
            for (int x = 0; x < c.w; x++) {
                f(x, y);
            }
        }
    };
    if (ring) {
        each([&](int x, int y) { on_ring(x, y, false); });
    }
    each([&](int x, int y) {
        const float dx = (static_cast<float>(x) - mx) / r, dy = (static_cast<float>(y) - my) / r;
        const float d = std::hypot(dx, dy);
        if (d > 1.0f) {
            return;
        }
        const float lit = -(dx * 0.7f + dy * 0.7f);
        const bool dither = (x + y) % 2 == 0;
        const int band = static_cast<int>(std::floor((dy + dx * 0.32f) * 5.0f + 10.0f)) % 3;
        const Rgb body = ring ? (band == 0 ? kPlanetLight : band == 1 ? kPlanet : kPlanetDark) : kMoon;
        const Rgb dark = ring ? kPlanetDark : kMoonDark, light = ring ? kPlanetLight : kMoonLight;
        s.Dot(c, x, y,
              d > 1.0f - 1.2f / r                      ? (ring ? kPlanetLine : kMoonDark)
              : lit < -0.55f || (lit < -0.3f && dither) ? (ring && lit < -0.75f ? kPlanetLine : dark)
              : lit > 0.7f || (lit > 0.5f && dither)    ? light
                                                        : body);
    });
    if (ring) {
        each([&](int x, int y) { on_ring(x, y, true); });
    } else { // craters
        for (const auto& [x, y, size] : {std::array{-0.3f, -0.2f, 0.2f}, std::array{0.3f, 0.25f, 0.24f},
                                         std::array{-0.25f, 0.5f, 0.14f}, std::array{0.35f, -0.45f, 0.13f}}) {
            const float cr = size * r;
            for (int j = -8; j <= 8; j++) {
                for (int i = -8; i <= 8; i++) {
                    const float d = std::hypot(static_cast<float>(i), static_cast<float>(j));
                    if (d <= cr) {
                        s.Dot(c, static_cast<int>(mx + x * r) + i, static_cast<int>(my + y * r) + j,
                              d > cr - 1.0f && i + j > 0 ? kMoonLight : kMoonDark);
                    }
                }
            }
        }
    }
}

/// A rocket on its way up, with its flame.
void DrawRocket(Sheet& s, const Cell& c) {
    const int mid = c.w / 2;
    const auto row = [&](int y, int half, Rgb body) {
        s.Box(c, mid - half - 1, y, 2 * half + 2, 1, kNight);
        s.Box(c, mid - half, y, 2 * half, 1, body);
        s.Box(c, mid + half / 2, y, half - half / 2, 1, body.g > 150 ? kHullDark : kRedDark);
    };
    for (int j = 0; j < 9; j++) {
        row(1 + j, 1 + j / 2, kRedPlank); // the nose
    }
    for (int j = 10; j < 30; j++) {
        row(j, 5, j % 9 == 0 ? kHullDark : kHull);
    }
    for (int j = 0; j < 12; j++) { // the fins
        const int out = 1 + j / 2;
        s.Box(c, mid - 6 - out, 20 + j, out, 1, j == 0 ? kNight : kRedPlank);
        s.Box(c, mid + 6, 20 + j, out, 1, j == 0 ? kNight : kRedDark);
        s.Dot(c, mid - 7 - out, 20 + j, kNight);
        s.Dot(c, mid + 6 + out, 20 + j, kNight);
    }
    s.Framed(c, mid - 3, 13, 6, 6, kNight, kPanelLight); // the window
    s.Box(c, mid - 2, 14, 2, 2, kWhite);
    s.Box(c, mid - 4, 30, 8, 2, kNight);
    for (int j = 0; j < 14; j++) {
        const int half = std::max(1, 4 - j / 3 + (j % 3 == 0 ? 0 : 1) - 1);
        s.Box(c, mid - half, 32 + j, half * 2, 1, j > 9 ? kFireDark : kFire);
        if (j < 8) {
            s.Box(c, mid - half / 2, 32 + j, std::max(1, half / 2 * 2), 1, kFireLight);
        }
    }
}

/// A station: a hub with a wheel's rim seen from the side, sun panels and a dish.
void DrawStation(Sheet& s, const Cell& c) {
    const int mid = c.w / 2, axis = c.h / 2;
    s.Box(c, 3, axis - 1, c.w - 6, 1, kHull); // the beam that carries all
    s.Box(c, 3, axis, c.w - 6, 1, kHullDark);
    for (const int x : {2, 14, c.w - 24, c.w - 12}) { // sun panels
        for (const int y : {axis - 17, axis + 3}) {
            s.Framed(c, x, y, 10, 15, kNight, kPanel);
            for (int j = 1; j < 14; j++) {
                for (int i = 1; i < 9; i++) {
                    if (j % 4 == 0 || i == 4) {
                        s.Dot(c, x + i, y + j, kNight);
                    } else if (i + j < 7) {
                        s.Dot(c, x + i, y + j, kPanelLight);
                    }
                }
            }
            s.Box(c, x + 4, y < axis ? axis - 3 : axis + 1, 2, 2, kHullDark);
        }
    }
    const auto module = [&](int x, int y, int w, int h) {
        s.Framed(c, x, y, w, h, kNight, kHull);
        s.Box(c, x + 1, y + h - 3, w - 2, 2, kHullDark);
    };
    module(mid - 4, 7, 9, c.h - 16); // the hub
    module(mid - 10, axis - 6, 21, 12);
    module(mid - 7, c.h - 13, 15, 8);
    for (int x = mid - 7; x < mid + 8; x += 4) {
        s.Box(c, x, axis - 3, 2, 3, kCabin);
    }
    for (int y = 11; y < axis - 8; y += 4) {
        s.Box(c, mid - 1, y, 3, 2, kCabin);
    }
    for (int i = 0; i < 4; i++) { // the dish
        s.Box(c, mid - 6 + i, 2 + i, 13 - 2 * i, 1, i == 0 ? kNight : i == 1 ? kHull : kHullDark);
    }
    s.Box(c, mid, 1, 1, 3, kEye);
    s.Box(c, mid - 1, c.h - 5, 3, 3, kEye);
}

template <std::size_t N>
void DrawRock(Sheet& s, const Cell& c, const std::array<Blob, N>& shape) {
    s.Clumps(c, shape, kRockDark, kRock, kRockLight);
    const Blob& b = shape[0];
    s.Box(c, static_cast<int>(b.x), static_cast<int>(b.y), b.r > 4.0f ? 2 : 1, 1, kRockDark);
}

/// The belt under the screen. The same again after kDrift.
void DrawBelt(Sheet& s, const Cell& c) {
    DrawStars(s, c, 70);
    for (int round = -kDrift; round < c.w; round += kDrift) {
        const auto rock = [&](float x, float y, float r) {
            const float at = static_cast<float>(round) + x;
            DrawRock(s, c, std::array<Blob, 3>{{{at, y, r}, {at + r * 0.9f, y + r * 0.3f, r * 0.75f},
                                                {at - r * 0.7f, y + r * 0.35f, r * 0.6f}}});
        };
        rock(9, 8, 4.5f);
        rock(25, 13, 2.2f);
        rock(38, 7, 2.8f);
        rock(54, 11, 5.0f);
        rock(70, 5, 1.8f);
        rock(80, 12, 3.4f);
    }
}

// ---- The city street, by night ----

constexpr Rgb kBrick{168, 80, 68}, kBrickDark{112, 48, 52}, kStoneWall{136, 120, 132}, kStoneDark{88, 76, 96},
    kPost{72, 80, 108}, kPostLight{132, 144, 176}, kStreet{84, 84, 108}, kStreetDark{56, 56, 80},
    kKerb{152, 152, 168}, kPink{255, 84, 168}, kCyan{72, 224, 255}, kGlass{92, 108, 156}, kNightBlue{28, 30, 56},
    kCab{244, 188, 40}, kCabDark{180, 120, 24};

/// A house `floors` high with lit and dark windows, a shop under a striped awning and a neon sign.
void DrawHouse(Sheet& s, const Cell& c, Rgb wall, Rgb dark, Rgb neon, int seed) {
    s.Framed(c, 1, 3, c.w - 2, c.h - 3, kNightBlue, wall);
    for (int y = 4; y < c.h; y++) {
        for (int x = 2; x < c.w - 2; x++) {
            if (y % 4 == 0 || (x + y / 4 % 2 * 3) % 6 == 0) {
                s.Dot(c, x, y, dark);
            }
        }
    }
    s.Framed(c, 0, 1, c.w, 4, kNightBlue, kKerb);
    const int shop = c.h - 22;
    int n = seed;
    for (int y = 9; y + 11 < shop - 6; y += 14) {
        for (int x = 5; x + 8 < c.w - 3; x += 11, n++) {
            const bool lit = n * 7 % 5 < 3;
            s.Framed(c, x, y, 8, 10, kNightBlue, lit ? kGlow : kGlass);
            s.Box(c, x + 1, y + 5, 6, 1, kNightBlue);
            s.Box(c, x + 2, y + 2, 2, 2, lit ? kCream : kIronLight);
        }
    }
    s.Framed(c, 4, shop - 8, c.w - 8, 8, neon, kNightBlue); // the sign's tubes
    for (int x = 7; x < c.w - 8; x += 5) {
        s.Box(c, x, shop - 6, 3, 1, neon);
        s.Box(c, x + (x % 2), shop - 5, 1, 3, neon);
    }
    s.Framed(c, 3, shop + 5, c.w - 14, 16, kNightBlue, kGlow);
    s.Box(c, 4, shop + 12, c.w - 16, 1, kPlankDark);
    for (int x = 6; x < c.w - 14; x += 5) {
        s.Box(c, x, shop + 9, 3, 3, x % 2 ? kRedPlank : kPanelLight);
        s.Box(c, x + 1, shop + 15, 3, 4, x % 2 ? kPanel : kCactus);
    }
    s.Framed(c, c.w - 11, shop + 5, 9, 17, kNightBlue, kStoneDark);
    s.Box(c, c.w - 9, shop + 7, 5, 6, kGlow);
    for (int x = 1; x < c.w - 1; x++) {
        s.Box(c, x, shop, 1, 4 + (x / 3 % 2), x / 3 % 2 ? kWhite : kRedPlank);
    }
}

void DrawStreetLamp(Sheet& s, const Cell& c) {
    const int mid = c.w / 2;
    for (int y = 6; y < 26; y++) { // its light
        const int half = 2 + (y - 6) / 3;
        for (int x = mid - half; x <= mid + half; x++) {
            s.Haze(c, x, y, kGlow, 0.35f * (1.0f - static_cast<float>(y - 6) / 20.0f));
        }
    }
    s.Box(c, mid - 1, 7, 2, c.h - 7, kPost);
    s.Box(c, mid - 1, 7, 1, c.h - 7, kPostLight);
    s.Box(c, mid - 2, c.h - 6, 4, 6, kPost);
    s.Framed(c, mid - 4, 1, 8, 6, kNightBlue, kCream);
    s.Box(c, mid - 2, 3, 4, 2, kWhite);
}

void DrawCab(Sheet& s, const Cell& c) {
    s.Box(c, 17, 1, 8, 2, kCream);
    s.Framed(c, 10, 3, 23, 9, kNightBlue, kCab);
    s.Box(c, 12, 5, 8, 5, kGlass);
    s.Box(c, 22, 5, 8, 5, kGlass);
    s.Framed(c, 1, 10, c.w - 2, 9, kNightBlue, kCab);
    s.Box(c, 2, 15, c.w - 4, 3, kCabDark);
    for (int x = 12; x < 32; x += 2) {
        s.Box(c, x, 13, 1, 1, kNightBlue);
    }
    s.Box(c, 1, 12, 2, 2, kEye);
    s.Box(c, c.w - 3, 12, 2, 2, kWhite);
    for (const int x : {7, c.w - 15}) {
        s.Framed(c, x, 15, 8, 8, kNightBlue, kStreetDark);
        s.Box(c, x + 3, 18, 2, 2, kIronLight);
    }
}

void DrawPavement(Sheet& s, const Cell& c, int top) {
    for (int y = top; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const int in = y - top;
            const bool line = in == 0 || in == 5;
            s.Dot(c, x, y,
                  in < 5 ? (line || (x + 40) % 12 == 0 ? kStoneDark : kKerb)
                  : line ? kNightBlue
                  : (x * 7 + y * 13) % 23 == 0 ? kStreetDark
                  : y == c.h - 4 && x / 7 % 2  ? kCab
                                               : kStreet);
        }
    }
}

// ---- The zombie island ----

constexpr Rgb kMoss{72, 112, 64}, kMossDark{36, 64, 44}, kMossLight{124, 164, 84}, kGrave{152, 160, 160},
    kGraveDark{96, 104, 112}, kTooth{216, 220, 196}, kSkin{132, 180, 104}, kSkinDark{84, 128, 76}, kRag{68, 80, 128},
    kBarkGrey{92, 80, 80}, kBarkBlack{48, 40, 48}, kSwamp{104, 176, 84};

void DrawDeadTree(Sheet& s, const Cell& c) {
    const int foot = c.w / 2;
    const auto limb = [&](float x, float y, float dx, float dy, int n, float w) {
        for (int i = 0; i < n; i++) {
            const float at = x + dx * static_cast<float>(i) + 1.4f * std::sin(static_cast<float>(i) * 0.5f + x);
            const float thick = std::max(1.0f, w * (1.0f - static_cast<float>(i) / static_cast<float>(n)));
            for (int k = 0; k < static_cast<int>(thick + 0.5f); k++) {
                s.Dot(c, static_cast<int>(at) + k, static_cast<int>(y + dy * static_cast<float>(i)), k == 0 ? kBarkGrey : kBarkBlack);
            }
        }
    };
    const auto f = static_cast<float>(foot), h = static_cast<float>(c.h);
    limb(f - 3, h - 1, 0.02f, -1.0f, static_cast<int>(h * 0.72f), 8);
    limb(f - 1, h * 0.55f, -0.75f, -0.8f, 20, 4);
    limb(f + 1, h * 0.48f, 0.8f, -0.75f, 19, 4);
    limb(f - 8, h * 0.40f, 0.05f, -1.0f, 14, 2);
    limb(f + 10, h * 0.32f, 0.1f, -1.0f, 13, 2);
    limb(f, h * 0.34f, -0.5f, -1.0f, 15, 3);
    limb(f, h * 0.36f, 0.4f, -1.0f, 17, 3);
}

void DrawGrave(Sheet& s, const Cell& c, bool cross) {
    if (cross) {
        const int mid = c.w / 2;
        s.Framed(c, mid - 3, 1, 6, c.h - 1, kBarkBlack, kGrave);
        s.Framed(c, 1, 5, c.w - 2, 6, kBarkBlack, kGrave);
        s.Box(c, mid - 2, 4, 4, 9, kGrave);
        return;
    }
    for (int y = 1; y < c.h; y++) {
        const int in = std::max(0, 5 - y);
        for (int x = 1 + in; x < c.w - 1 - in; x++) {
            const bool line = x == 1 + in || x == c.w - 2 - in || y == 1 || (y < 6 && (x < 3 + in || x > c.w - 4 - in));
            const bool text = (y == 7 || y == 10) && x > 3 && x < c.w - 4;
            s.Dot(c, x, y, line ? kBarkBlack : text ? kGraveDark : y > c.h - 5 && (x * 5 + y * 3) % 4 ? kMoss : kGrave);
        }
    }
}

void DrawZombie(Sheet& s, const Cell& c) {
    s.Framed(c, 5, 1, 11, 11, kBarkBlack, kSkin);
    s.Box(c, 5, 1, 11, 3, kBarkBlack);
    s.Box(c, 7, 6, 2, 2, kEye);
    s.Box(c, 12, 6, 2, 2, kEye);
    s.Box(c, 8, 9, 5, 1, kBarkBlack);
    s.Box(c, 9, 9, 1, 2, kTooth);
    s.Framed(c, 4, 11, 13, 14, kBarkBlack, kRedDark);
    s.Box(c, 8, 16, 4, 4, kSkinDark);
    s.Framed(c, 15, 12, 10, 4, kBarkBlack, kSkin); // his arms, out before him
    s.Framed(c, 13, 16, 10, 4, kBarkBlack, kSkinDark);
    s.Framed(c, 5, 24, 5, 13, kBarkBlack, kRag);
    s.Framed(c, 11, 24, 5, 11, kBarkBlack, kRag);
    s.Box(c, 11, 34, 6, 3, kSkin);
    s.Box(c, 5, 36, 6, 2, kBarkBlack);
}

void DrawBigMoon(Sheet& s, const Cell& c) {
    const float r = static_cast<float>(c.w) * 0.5f - 2.0f, m = static_cast<float>(c.w) * 0.5f;
    for (int y = 0; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const float dx = (static_cast<float>(x) - m) / r, dy = (static_cast<float>(y) - m) / r;
            const float d = std::hypot(dx, dy);
            if (d <= 1.0f) {
                const bool spot = std::hypot(dx + 0.35f, dy + 0.2f) < 0.22f || std::hypot(dx - 0.3f, dy - 0.35f) < 0.26f;
                s.Dot(c, x, y, spot ? Rgb{176, 204, 140} : Rgb{224, 244, 188});
            }
        }
    }
}

/// Swamp mist over the ground. The same again after kDrift.
void DrawMist(Sheet& s, const Cell& c, int top) {
    for (int y = 1; y < c.h - 1; y++) {
        for (int x = 1; x < c.w - 1; x++) {
            const float a = static_cast<float>(x) * 6.2831853f / static_cast<float>(kDrift);
            const float wave = std::sin(a * 2.0f) * 2.4f + std::sin(a * 5.0f + 1.3f) * 1.5f;
            const float in = static_cast<float>(y - top) + wave;
            if (in > 0.0f) {
                s.Haze(c, x, y, kSwamp, std::floor(std::min(0.55f, in * 0.09f) * 8.0f) / 8.0f);
            }
        }
    }
}

void DrawGraveEarth(Sheet& s, const Cell& c, int top) {
    for (int y = top; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const int n = x % kDrift, tip = top + (n * 7 + 3) % 5 % 4;
            if (y >= tip) {
                s.Dot(c, x, y, y == tip ? kMossLight : (n * 5 + y * 11) % 7 == 0 ? kMossDark : (n + y * 3) % 13 == 0 ? kMossLight : kMoss);
            }
        }
    }
}

// ---- The fairground ----

constexpr Rgb kFairRed{224, 52, 60}, kFairBlue{60, 116, 220}, kFairInk{44, 28, 60}, kFairGold{252, 204, 64},
    kFairPink{240, 104, 172}, kFairGreen{64, 180, 100};

void DrawTent(Sheet& s, const Cell& c, Rgb one, Rgb two) {
    const int mid = c.w / 2, eaves = c.h * 11 / 20;
    s.Box(c, mid, 1, 1, 8, kFairInk);
    s.Box(c, mid + 1, 1, 6, 4, kFairGold);
    for (int y = 8; y < c.h; y++) {
        const float t = static_cast<float>(y - 8) / static_cast<float>(eaves - 8);
        const int half = y < eaves ? std::max(1, static_cast<int>(std::pow(t, 1.35f) * static_cast<float>(mid - 2))) : mid - 5;
        for (int x = mid - half; x <= mid + half; x++) {
            const bool line = x == mid - half || x == mid + half;
            const int part = static_cast<int>(std::floor(static_cast<float>(x - mid) / static_cast<float>(half + 1) * 4.0f + 8.5f));
            s.Dot(c, x, y, line ? kFairInk : part % 2 ? one : two);
        }
    }
    for (int x = 2; x < c.w - 2; x++) { // the fringe
        s.Box(c, x, eaves - 1, 1, 3 + (x / 3 % 2) * 2, x / 3 % 2 ? kFairGold : one);
        s.Dot(c, x, eaves - 2, kFairInk);
    }
    for (int y = eaves + 5; y < c.h; y++) { // the way in
        const int half = std::min(7, (y - eaves - 3) / 2);
        s.Box(c, mid - half, y, half * 2 + 1, 1, kFairInk);
    }
}

void DrawWheel(Sheet& s, const Cell& c) {
    const float m = static_cast<float>(c.w) * 0.5f, r = m - 6.0f;
    const int foot = c.h - 1;
    for (int y = static_cast<int>(m); y < foot; y++) {
        const int out = (y - static_cast<int>(m)) / 3;
        s.Box(c, static_cast<int>(m) - out - 1, y, 2, 1, kIronLight);
        s.Box(c, static_cast<int>(m) + out, y, 2, 1, kIron);
    }
    for (int y = 0; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const float dx = static_cast<float>(x) - m, dy = static_cast<float>(y) - m, d = std::hypot(dx, dy);
            const float a = std::atan2(dy, dx) / 0.7853982f;
            if (std::abs(d - r) < 1.0f) {
                s.Dot(c, x, y, static_cast<int>(std::floor((a + 8.0f) * 3.0f)) % 2 ? kCream : kFairRed);
            } else if (d < r && std::abs(a - std::round(a)) * 0.7853982f * d < 0.6f) {
                s.Dot(c, x, y, kIronLight);
            } else if (std::abs(d - r * 0.55f) < 0.6f || d < 3.0f) {
                s.Dot(c, x, y, kFairGold);
            }
        }
    }
    const std::array<Rgb, 4> cabins{kFairRed, kFairBlue, kFairGreen, kFairPink};
    for (std::size_t i = 0; i < 8; i++) {
        const float a = static_cast<float>(i) * 0.7853982f;
        const int x = static_cast<int>(m + std::cos(a) * r), y = static_cast<int>(m + std::sin(a) * r);
        s.Framed(c, x - 4, y - 1, 8, 8, kFairInk, cabins[i % 4]);
        s.Box(c, x - 3, y + 1, 6, 2, kCream);
    }
}

void DrawBalloons(Sheet& s, const Cell& c) {
    const std::array<Rgb, 5> colours{kFairRed, kFairBlue, kFairGold, kFairGreen, kFairPink};
    for (std::size_t i = 0; i < 5; i++) {
        const auto n = static_cast<float>(i);
        const float x = 7.0f + n * 5.0f, y = 8.0f + (i % 2 ? 6.0f : 0.0f);
        for (int k = static_cast<int>(y); k < c.h; k++) {
            const float t = (static_cast<float>(k) - y) / (static_cast<float>(c.h) - y);
            s.Dot(c, static_cast<int>(x + (static_cast<float>(c.w) * 0.5f - x) * t), k, kCream);
        }
        s.Clumps(c, std::array<Blob, 1>{{{x, y, 5}}}, kFairInk, colours[i], kWhite);
    }
}

void DrawStall(Sheet& s, const Cell& c) {
    s.Framed(c, 3, 12, c.w - 6, c.h - 12, kFairInk, kPlankDark);
    const std::array<Rgb, 4> toys{kFairPink, kFairGold, kFairBlue, kFairGreen};
    for (int row = 0; row < 2; row++) {
        const int y = 17 + row * 10;
        s.Box(c, 4, y + 7, c.w - 8, 1, kPlank);
        for (int x = 6, i = row; x + 6 < c.w - 4; x += 8, i++) { // ducks, then targets
            if (row == 0) {
                s.Framed(c, x, y, 7, 7, kFairInk, kWhite);
                s.Box(c, x + 2, y + 2, 3, 3, kFairRed);
            } else {
                const Rgb col = toys[static_cast<std::size_t>(i % 4)];
                s.Box(c, x + 1, y + 3, 6, 4, col);
                s.Box(c, x + 4, y, 3, 4, col);
                s.Dot(c, x + 7, y + 2, kPlank);
                s.Dot(c, x + 5, y + 1, kFairInk);
            }
        }
    }
    s.Framed(c, 1, c.h - 15, c.w - 2, 15, kFairInk, kFairRed);
    for (int x = 5; x < c.w - 4; x += 8) {
        s.Box(c, x, c.h - 13, 4, 11, kWhite);
    }
    for (int x = 1; x < c.w - 1; x++) { // the awning
        const bool white = x / 4 % 2 == 0;
        s.Box(c, x, 3, 1, 8 + (x % 4 == 1 || x % 4 == 2 ? 2 : 0), white ? kWhite : kFairRed);
        s.Dot(c, x, 2, kFairInk);
    }
}

void DrawBulbs(Sheet& s, const Cell& c, int y0) {
    for (int x = 1; x < c.w - 1; x++) {
        const float t = static_cast<float>(x % 43) / 43.0f;
        const int y = y0 + static_cast<int>(9.0f * 4.0f * t * (1.0f - t));
        s.Dot(c, x, y, kFairInk);
        if (x % 5 == 2) {
            const Rgb col = x / 5 % 3 == 0 ? kFairRed : x / 5 % 3 == 1 ? kFairGold : kPanelLight;
            s.Box(c, x, y + 1, 2, 2, col);
            for (int d = -1; d <= 2; d++) {
                s.Haze(c, x + d, y + 3, col, 0.3f);
                s.Haze(c, x - 1, y + 1 + d, col, 0.3f);
                s.Haze(c, x + 2, y + 1 + d, col, 0.3f);
            }
        }
    }
}

void DrawFairWay(Sheet& s, const Cell& c, int top, bool bunting) {
    for (int y = top; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            s.Dot(c, x, y, y == top ? kDustLight : (x * 7 + y * 11) % 17 == 0 ? kDustDark : (x * 3 + y * 5) % 29 == 0 ? kFairPink : kDust);
        }
    }
    for (int x = 1; bunting && x < c.w - 1; x++) { // little flags on a string
        const int in = x % 8, i = x / 8 % 4;
        const std::array<Rgb, 4> flags{kFairRed, kFairGold, kFairBlue, kFairGreen};
        const int deep = 5 - std::abs(in - 3);
        s.Dot(c, x, 2, kCream);
        if (in < 7 && deep > 0) {
            s.Box(c, x, 3, 1, deep, flags[static_cast<std::size_t>(i)]);
        }
    }
}

// ---- The theater lobby ----

constexpr Rgb kLobbyInk{24, 16, 40}, kVelvet{212, 32, 52}, kVelvetDark{136, 16, 44}, kBrass{228, 172, 80}, kBrassDark{148, 96, 44},
    kNeonPink{255, 96, 184}, kNeonCyan{88, 224, 252}, kButter{255, 226, 140}, kCarpetInk{32, 22, 64}, kJade{88, 208, 112};

/// A sign on a dark board, its letters in tubes that glow.
void DrawNeon(Sheet& s, const Cell& c, std::string_view text, Rgb col) {
    s.Framed(c, 1, 1, c.w - 2, c.h - 2, kBrassDark, kLobbyInk);
    const int x = (c.w - static_cast<int>(text.size()) * 6 + 1) / 2, y = (c.h - 7) / 2;
    for (int j = -2; j < 9; j++) {
        for (int i = -2; i < static_cast<int>(text.size()) * 6 + 1; i++) {
            s.Haze(c, x + i, y + j, col, 0.2f);
        }
    }
    Write(s, c, x, y, text, col);
    for (int i = 2; i < c.w - 2; i += 4) { // bulbs
        s.Dot(c, i, 1, kButter);
        s.Dot(c, i, c.h - 2, kButter);
    }
}

void DrawPopcorn(Sheet& s, const Cell& c) {
    const int w = c.w;
    for (int y = 1; y < 9; y++) { // its roof
        s.Box(c, 9 - y, y, w - 18 + 2 * y, 1, y == 1 || y == 8 ? kLobbyInk : y == 7 ? kBrass : kVelvet);
    }
    s.Framed(c, 3, 9, w - 6, 27, kLobbyInk, kButter);
    s.Box(c, 4, 9, 2, 26, kBrass);
    s.Box(c, w - 6, 9, 2, 26, kBrassDark);
    s.Box(c, w / 2, 9, 1, 4, kIron);
    s.Framed(c, w / 2 - 5, 13, 11, 6, kLobbyInk, kIronLight);
    for (int y = 19; y < 35; y++) {
        for (int x = 6; x < w - 6; x++) {
            const float top = 26.0f + static_cast<float>(std::abs(x - w / 2)) * 0.25f;
            const int n = (x * 5 + y * 3) % 7;
            if (static_cast<float>(y) > top) {
                s.Dot(c, x, y, n < 3 ? kWhite : n == 3 ? kBrass : kCream);
            } else if ((x * 7 + y * 11) % 23 == 0) {
                s.Box(c, x, y, 2, 1, kWhite);
            }
        }
    }
    s.Framed(c, 1, 35, w - 2, c.h - 35, kLobbyInk, kVelvet);
    for (int x = 4; x < w - 4; x += 6) {
        s.Box(c, x, 37, 3, c.h - 39, kWhite);
    }
    s.Box(c, 2, 36, w - 4, 1, kBrass);
}

/// The counter: sweets in a lit case, a cup and a bucket on it.
void DrawCounter(Sheet& s, const Cell& c) {
    constexpr int kTop = 17;
    s.Framed(c, 5, 5, 9, kTop - 4, kLobbyInk, kFairBlue); // a cup and its straw
    s.Box(c, 6, 9, 7, 4, kWhite);
    s.Box(c, 4, 4, 11, 2, kWhite);
    s.Box(c, 10, 1, 1, 4, kVelvet);
    s.Clumps(c, std::array<Blob, 3>{{{22, 6, 3}, {27, 5, 3}, {31, 7, 3}}}, kBrassDark, kButter, kWhite);
    for (int y = 8; y < kTop; y++) {
        for (int x = 19 + (y - 8) / 4; x < 35 - (y - 8) / 4; x++) {
            s.Dot(c, x, y, x / 2 % 2 ? kWhite : kVelvet);
        }
    }
    s.Framed(c, 1, kTop, c.w - 2, c.h - kTop, kLobbyInk, kButter);
    s.Box(c, 1, kTop, c.w - 2, 3, kBrass);
    s.Box(c, 1, kTop + 3, c.w - 2, 1, kNeonCyan);
    const std::array<Rgb, 5> sweets{kFairPink, kFairBlue, kJade, kVelvet, kFairGold};
    for (int row = 0; row < 2; row++) {
        const int y = kTop + 6 + row * 10;
        for (int x = 4, i = row * 2; x + 6 < c.w - 2; x += 8, i++) {
            s.Framed(c, x, y, 7, 8, kLobbyInk, sweets[static_cast<std::size_t>(i % 5)]);
            s.Box(c, x + 2, y + 3, 3, 2, kWhite);
        }
        s.Box(c, 2, y + 8, c.w - 4, 1, kIronLight);
    }
    s.Box(c, 2, c.h - 7, c.w - 4, 6, kVelvetDark);
}

/// An arcade cabinet; `game`: what is on its screen.
void DrawCabinet(Sheet& s, const Cell& c, Rgb body, Rgb trim, int game) {
    const int w = c.w;
    s.Framed(c, 1, 1, w - 2, c.h - 1, kLobbyInk, body);
    s.Box(c, 2, 2, 2, c.h - 3, trim);
    s.Box(c, w - 4, 2, 2, c.h - 3, trim);
    s.Framed(c, 3, 3, w - 6, 9, kLobbyInk, trim); // its lit name
    for (int x = 6; x < w - 7; x++) {
        s.Box(c, x, 6, 1, 3, x % 5 == 0 ? trim : kWhite);
    }
    s.Framed(c, 4, 14, w - 8, 23, kIron, kLobbyInk);
    for (int y = 16; y < 35; y++) {
        for (int x = 6; x < w - 6; x++) {
            const int u = x - 6, v = y - 16;
            Rgb col = kLobbyInk;
            if (game == 0) { // visitors and a ship
                if (v < 11 && v % 4 < 2 && u % 5 < 3 && u > 1 && !(v % 4 == 1 && u % 5 == 1)) {
                    col = v < 4 ? kNeonPink : v < 8 ? kNeonCyan : kJade;
                } else if ((v == 17 && std::abs(u - 8) < 3) || (v == 16 && u == 8)) {
                    col = kWhite;
                } else if (u == 8 && v > 11 && v < 14) {
                    col = kFairGold;
                }
            } else { // targets
                col = v > 13 ? kJade : kFairBlue;
                for (const auto& [tx, ty] : {std::array{5, 5}, std::array{13, 9}}) {
                    const int d = (u - tx) * (u - tx) + (v - ty) * (v - ty);
                    if (d < 14) {
                        col = d < 2 || d > 6 ? kVelvet : kWhite;
                    }
                }
            }
            s.Dot(c, x, y, col);
        }
    }
    s.Framed(c, 1, 39, w - 2, 8, kLobbyInk, kIron); // stick and buttons
    s.Box(c, 7, 37, 1, 5, kIronLight);
    s.Box(c, 6, 36, 3, 3, kVelvet);
    for (int i = 0; i < 3; i++) {
        s.Box(c, w / 2 + 1 + i * 3, 42, 2, 2, i == 0 ? kFairGold : i == 1 ? kNeonCyan : kNeonPink);
    }
    s.Framed(c, w / 2 - 5, 52, 10, 11, kLobbyInk, kIron);
    s.Box(c, w / 2 - 3, 55, 2, 3, kVelvet);
    s.Box(c, w / 2 + 1, 55, 2, 3, kVelvet);
}

void DrawCarpet(Sheet& s, const Cell& c, int top) {
    const std::array<Rgb, 4> bits{kNeonPink, kNeonCyan, kFairGold, kJade};
    for (int y = top; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const int n = x * 11 + y * 17;
            s.Dot(c, x, y, y == top ? kBrass : n % 37 == 0 ? bits[static_cast<std::size_t>((x / 5 + y) % 4)] : kCarpetInk);
        }
    }
    for (int x = 3; x + 7 < c.w; x += 17) { // squiggles
        const Rgb col = bits[static_cast<std::size_t>(x / 17 % 4)];
        for (int i = 0; i < 7; i++) {
            s.Dot(c, x + i, top + 4 + (i % 4 < 2 ? i % 2 : 2 - i % 2), col);
        }
    }
}

/// Velvet ropes between brass posts.
void DrawRopes(Sheet& s, const Cell& c, int foot) {
    constexpr int kEvery = 28;
    for (int x = 1; x < c.w - 1; x++) {
        const float t = static_cast<float>((x + kEvery / 2 - 1) % kEvery) / static_cast<float>(kEvery);
        const int y = 4 + static_cast<int>(4.0f * 5.0f * t * (1.0f - t));
        s.Dot(c, x, y, kVelvet);
        s.Dot(c, x, y + 1, kVelvetDark);
    }
    for (int x = kEvery / 2 + 1; x < c.w; x += kEvery) {
        s.Box(c, x - 1, 3, 2, foot - 3, kBrass);
        s.Box(c, x, 4, 1, foot - 4, kBrassDark);
        s.Box(c, x - 2, 2, 4, 2, kButter);
        s.Box(c, x - 3, foot, 6, 1, kBrass);
    }
}

// ---- The secret hangar ----

constexpr Rgb kGlowGreen{120, 252, 136}, kTankGreen{32, 136, 88}, kTankLight{72, 196, 124}, kPaleSkin{20, 56, 52}, kPlate{124, 136, 148},
    kPlateDark{76, 88, 104}, kConcrete{104, 108, 116}, kConcreteDark{76, 80, 90}, kAlarm{252, 64, 48}, kArmyGreen{88, 104, 64};

/// A red lamp that goes round, with its light on both sides.
void DrawAlarm(Sheet& s, const Cell& c) {
    const int m = c.w / 2;
    for (int y = 0; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const float dx = static_cast<float>(std::abs(x - m)), dy = static_cast<float>(std::abs(y - 7));
            if (dy < dx * 0.3f) {
                s.Haze(c, x, y, kAlarm, 0.5f * (1.0f - dx / static_cast<float>(m)));
            }
        }
    }
    s.Framed(c, m - 3, 3, 7, 8, kInk, kAlarm);
    s.Box(c, m - 1, 5, 2, 3, kWhite);
    s.Framed(c, m - 5, 10, 11, 4, kInk, kIronLight);
}

/// A tank with someone in it.
void DrawTank(Sheet& s, const Cell& c) {
    const int w = c.w, m = w / 2, foot = c.h - 12;
    for (int y = 10; y < foot; y++) {
        for (int x = 3; x < w - 3; x++) {
            const bool edge = x < 5 || x >= w - 5;
            s.Dot(c, x, y, x == 3 || x == w - 4 ? kInk : edge ? kTankLight : (x * 5 + y * 3) % 31 == 0 ? kGlowGreen : kTankGreen);
        }
        s.Dot(c, 7, y, y % 9 < 6 ? kGlowGreen : kTankLight);
    }
    const auto oval = [&](float x, float y, float rx, float ry, Rgb col) {
        for (int j = static_cast<int>(y - ry); j <= static_cast<int>(y + ry); j++) {
            for (int i = static_cast<int>(x - rx); i <= static_cast<int>(x + rx); i++) {
                if (std::hypot((static_cast<float>(i) - x) / rx, (static_cast<float>(j) - y) / ry) <= 1.0f) {
                    s.Dot(c, i, j, col);
                }
            }
        }
    };
    const auto mid = static_cast<float>(m);
    oval(mid, 25, 9, 7, kPaleSkin);
    oval(mid, 30, 5, 5, kPaleSkin);
    oval(mid, 41, 4, 8, kPaleSkin);
    for (const int side : {-1, 1}) { // arms and legs
        for (int k = 0; k < 9; k++) {
            s.Box(c, m + side * (4 + k / 3) - 1, 37 + k, 2, 1, kPaleSkin);
            s.Box(c, m + side * (2 + (k < 5 ? k / 2 : 2)) - 1, 47 + k, 2, 1, kPaleSkin);
        }
        s.Box(c, m + side * 5 - 1, 26, 3, 2, kFairGold);
    }
    s.Box(c, m - 1, 20, 3, 2, kFairGold);
    s.Framed(c, 1, 2, w - 2, 9, kInk, kPlate);
    s.Box(c, 2, 8, w - 4, 1, kPlateDark);
    s.Framed(c, 1, foot, w - 2, 12, kInk, kPlateDark);
    s.Box(c, 3, foot + 3, w - 6, 2, kGlowGreen);
}

void DrawConsole(Sheet& s, const Cell& c) {
    s.Framed(c, 1, 1, c.w - 2, 24, kInk, kPlateDark);
    s.Framed(c, 4, 4, c.w - 8, 18, kInk, kInk);
    for (int x = 6; x < c.w - 6; x++) { // a pulse
        const int in = (x - 6) % 14;
        const int y = in == 5 ? 8 : in == 6 ? 17 : in == 7 ? 11 : 13;
        s.Box(c, x, y, 1, 2, kGlowGreen);
    }
    s.Framed(c, 1, 24, c.w - 2, c.h - 24, kInk, kPlate);
    const std::array<Rgb, 4> lamps{kAlarm, kFairGold, kGlowGreen, kNeonCyan};
    for (int x = 4, i = 0; x + 3 < c.w - 3; x += 5, i++) {
        s.Box(c, x, 28, 3, 2, lamps[static_cast<std::size_t>(i % 4)]);
        s.Box(c, x, 33, 3, 2, lamps[static_cast<std::size_t>((i * 3 + 1) % 4)]);
    }
    s.Box(c, 2, 38, c.w - 4, 1, kPlateDark);
}

/// The saucer, on one side, with a hole in it.
void DrawSaucer(Sheet& s, const Cell& c) {
    const float mx = static_cast<float>(c.w) * 0.5f, my = static_cast<float>(c.h) * 0.5f, r = mx - 3.0f;
    const float ca = std::cos(0.24f), sa = std::sin(0.24f);
    const auto in = [&](int x, int y) { // 0 none, 1 dome, 2 above, 3 below, 4 the rim
        const float dx = static_cast<float>(x) - mx, dy = static_cast<float>(y) - my, a = dx * ca + dy * sa, b = dy * ca - dx * sa;
        if (std::abs(b) < 1.6f && std::abs(a) < r) {
            return 4;
        }
        if (b < 0.0f && b > -10.0f * (1.0f - a * a / (r * r))) {
            return 2;
        }
        if (b > 0.0f && b < 8.0f * (1.0f - a * a / (r * r))) {
            return 3;
        }
        return b <= -6.0f && std::hypot(a / 13.0f, (b + 8.0f) / 11.0f) < 1.0f ? 1 : 0;
    };
    for (int y = 0; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const int what = in(x, y);
            if (what == 0) {
                continue;
            }
            const float dx = static_cast<float>(x) - mx, dy = static_cast<float>(y) - my;
            const float a = dx * ca + dy * sa, b = dy * ca - dx * sa;
            Rgb col = what == 1 ? (a < -4.0f && b < -11.0f ? kGlowGreen : kTankLight) : what == 2 ? (b < -6.0f ? kIronLight : kPlate) : what == 3 ? kPlateDark : kIronLight;
            if (what == 4 && static_cast<int>(a + 100.0f) % 8 < 3) {
                col = static_cast<int>(a + 100.0f) / 8 % 3 == 0 ? kAlarm : kNeonCyan;
            }
            const float hole = std::hypot((a - 14.0f) / 7.0f, (b + 3.5f) / 3.8f) + ((x + y) % 3 == 0 ? 0.15f : 0.0f);
            if (what == 2 && hole < 1.0f) {
                col = hole < 0.55f ? kGlowGreen : kInk;
            }
            if (in(x - 1, y) == 0 || in(x + 1, y) == 0 || in(x, y - 1) == 0 || in(x, y + 1) == 0) {
                col = kInk;
            }
            s.Dot(c, x, y, col);
        }
    }
}

void DrawArmyCrate(Sheet& s, const Cell& c, bool army) {
    s.Framed(c, 1, 1, c.w - 2, c.h - 1, kInk, army ? kArmyGreen : kPlank);
    s.Box(c, 2, 2, c.w - 4, 2, army ? kLeaf : kBarkLight);
    s.Box(c, 2, c.h - 5, c.w - 4, 1, kInk);
    for (int x = 7; x < c.w - 3 && !army; x += 6) {
        s.Box(c, x, 4, 1, c.h - 9, kPlankDark);
    }
    if (army) { // a star
        const int m = c.w / 2, y = c.h / 2;
        s.Box(c, m - 1, y - 4, 2, 8, kWhite);
        s.Box(c, m - 4, y - 2, 8, 2, kWhite);
        s.Box(c, m - 3, y, 6, 2, kWhite);
    }
}

void DrawConcrete(Sheet& s, const Cell& c, int top, bool stripes) {
    for (int y = top; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const int in = y - top;
            Rgb col = in == 0 ? kIronLight : (x * 7 + y * 13) % 31 == 0 || x % 29 == 0 ? kConcreteDark : kConcrete;
            if (stripes && in > 0 && in < 5) {
                col = (x + y) % 8 < 4 ? kFairGold : kInk;
            }
            s.Dot(c, x, y, col);
        }
    }
}

// ---- The jungle outpost ----

constexpr Rgb kCanvasBag{212, 184, 128}, kCanvasBagDark{140, 112, 72}, kStraw{220, 172, 88}, kStrawDark{152, 104, 48}, kTemple{156, 156, 128}, kTempleDark{88, 96, 76};

/// From its foot in the middle to a crown as wide as the cell.
void DrawPalm(Sheet& s, const Cell& c, int lean) {
    const int cx = c.w / 2, top = 17;
    for (int y = top; y < c.h; y++) {
        const int in = lean * (c.h - y) * (c.h - y) / (c.h * c.h), x = cx + in, w = y > c.h - 6 ? 7 : 5;
        s.Box(c, x - w / 2, y, w, 1, kBarkDark);
        s.Box(c, x - w / 2 + 1, y, w - 2, 1, (y / 3) % 2 ? kBark : kBarkLight);
    }
    const float x0 = static_cast<float>(cx + lean), far = static_cast<float>(c.w) * 0.5f - 2.0f;
    for (const auto& [reach, up, down] : {std::array{1.0f, 13.0f, 12.0f}, std::array{0.72f, 5.0f, 24.0f}, std::array{0.80f, 25.0f, 15.0f}, std::array{0.35f, 3.0f, 26.0f}}) {
        for (const float side : {-1.0f, 1.0f}) { // a frond: up, then over, its leaves hanging
            const int steps = static_cast<int>(far * reach);
            for (int i = 0; i <= steps; i++) {
                const float t = static_cast<float>(i) / static_cast<float>(steps);
                const int x = static_cast<int>(x0 + side * far * reach * t);
                const int y = top + static_cast<int>(-up * t + (up + down * 0.55f) * t * t);
                const int leaf = static_cast<int>(8.0f * (1.0f - t * t)) - i % 3;
                s.Box(c, x, y, 1, std::max(leaf, 1), kLeaf);
                s.Dot(c, x, y + std::max(leaf, 1), kDark);
                s.Dot(c, x, y, i % 4 == 3 ? kLeaf : kLight);
                s.Dot(c, x, y - 1, kDark);
            }
        }
    }
    for (const int d : {-4, 1}) {
        s.Framed(c, cx + lean + d, top + 2, 5, 5, kInk, kBark);
    }
}
void DrawLookout(Sheet& s, const Cell& c) {
    const int m = c.w / 2;
    for (int i = 0; i < 9; i++) { // a roof of straw
        const int half = 3 + i * (m - 4) / 8;
        s.Box(c, m - half, 2 + i, half * 2, 1, kInk);
        for (int x = m - half + 1; x < m + half - 1; x++) {
            s.Dot(c, x, 2 + i, (x * 3 + i * 5) % 7 < 2 ? kStrawDark : kStraw);
        }
    }
    s.Box(c, 2, 11, c.w - 4, 1, kInk);
    for (const int x : {5, c.w - 8}) {
        s.Framed(c, x, 11, 3, 16, kInk, kPlank);
    }
    s.Framed(c, 3, 23, c.w - 6, 11, kInk, kPlank);
    for (int x = 7; x < c.w - 4; x += 5) {
        s.Box(c, x, 24, 1, 9, kPlankDark);
    }
    s.Framed(c, m - 4, 17, 8, 7, kInk, kFairGold); // its lamp
    s.Box(c, m - 2, 19, 3, 3, kWhite);
    for (int j = 34; j < c.h; j++) {
        const int out = (j - 34) * 3 / (c.h - 34), t = (j - 34) % 18, in = (c.w - 14) * t / 18;
        s.Box(c, 6 + in, j, 2, 1, kPlankDark);
        s.Box(c, c.w - 8 - in, j, 2, 1, kPlankDark);
        for (const int x : {5 - out, c.w - 9 + out}) {
            s.Box(c, x, j, 4, 1, kInk);
            s.Box(c, x + 1, j, 2, 1, kPlank);
        }
    }
}
void DrawTemple(Sheet& s, const Cell& c) {
    const int m = c.w / 2, steps = 5, high = (c.h - 14) / steps;
    s.Framed(c, m - 9, 3, 18, 13, kInk, kTemple);
    s.Box(c, m - 11, 2, 22, 3, kInk);
    s.Box(c, m - 10, 3, 20, 1, kTemple);
    s.Box(c, m - 3, 8, 6, 8, kInk);
    for (int i = 0; i < steps; i++) {
        const int half = 13 + i * (m - 14) / (steps - 1), y = 14 + i * high;
        s.Framed(c, m - half, y, half * 2, high + 1, kInk, kTemple);
        s.Box(c, m - half + 1, y + 1, half * 2 - 2, 1, kBone);
        for (int x = m - half + 4 + i % 2 * 4; x < m + half - 2; x += 9) {
            s.Box(c, x, y + 2, 1, high - 2, kTempleDark);
        }
        for (int x = m - half + 1; x < m + half - 1; x++) { // moss
            if ((x * 7 + i * 5) % 11 < 4) {
                s.Box(c, x, y + 1, 1, 2 + (x * 3 + i) % 4, x % 3 ? kMoss : kMossLight);
            }
        }
    }
    for (int y = 15; y < c.h; y++) {
        s.Box(c, m - 6, y, 12, 1, kInk);
        s.Box(c, m - 5, y, 10, 1, y % 3 ? kTemple : kTempleDark);
    }
}
void DrawHut(Sheet& s, const Cell& c) {
    const int m = c.w / 2;
    for (const int x : {6, c.w - 10}) {
        s.Framed(c, x, c.h - 18, 4, 18, kInk, kPlank);
    }
    s.Framed(c, 4, 20, c.w - 8, c.h - 34, kInk, kStraw);
    for (int x = 7; x < c.w - 6; x += 3) {
        s.Box(c, x, 21, 1, c.h - 36, kStrawDark);
    }
    s.Box(c, m - 9, c.h - 32, 10, 18, kInk);
    s.Framed(c, m + 5, c.h - 30, 8, 7, kPlankDark, kInk);
    s.Framed(c, 2, c.h - 16, c.w - 4, 4, kInk, kPlank);
    for (int i = 0; i < 21; i++) {
        const int half = 3 + i * (m - 4) / 20;
        s.Box(c, m - half, 2 + i, half * 2, 1, kInk);
        for (int x = m - half + 1; x < m + half - 1; x++) {
            s.Dot(c, x, 2 + i, i % 7 == 6 || (x * 5 + i * 3) % 9 < 2 ? kStrawDark : kStraw);
        }
    }
    s.Box(c, 2, 23, c.w - 4, 1, kInk);
}
/// Rows of bags, their lowest on the cell's last row.
void DrawBags(Sheet& s, const Cell& c, int rows) {
    for (int j = 0; j < rows; j++) {
        const int y = c.h - 7 - j * 6;
        for (int x = 1 + j * 6; x + 13 < c.w - j * 6 + 1; x += 12) {
            s.Box(c, x + 1, y, 11, 7, kInk);
            s.Box(c, x, y + 1, 13, 5, kInk);
            s.Box(c, x + 1, y + 1, 11, 5, kCanvasBag);
            s.Box(c, x + 2, y + 1, 8, 1, kBone);
            s.Box(c, x + 1, y + 5, 11, 1, kCanvasBagDark);
            s.Box(c, x + 9, y + 2, 1, 3, kCanvasBagDark);
        }
    }
}
void DrawFern(Sheet& s, const Cell& c) {
    const int m = c.w / 2;
    for (const auto& [reach, up] : {std::pair{m - 2, c.h - 9}, std::pair{m * 2 / 3, c.h - 3}, std::pair{m / 4, c.h - 2}}) {
        for (const int side : {-1, 1}) {
            for (int i = 0; i <= reach; i++) {
                const float t = static_cast<float>(i) / static_cast<float>(reach);
                const int y = c.h - 2 - static_cast<int>(static_cast<float>(up) * std::sin(t * 2.3f)), x = m + side * i;
                s.Box(c, x, y, 1, i % 3 == 2 ? 2 : 5, i % 2 ? kLeaf : kLight);
                s.Dot(c, x, y + (i % 3 == 2 ? 2 : 5), kDark);
            }
        }
    }
}

// ---- The rock concert ----

constexpr Rgb kBox{40, 36, 52}, kBoxLight{84, 80, 104}, kCone{24, 20, 32}, kNeonViolet{152, 92, 252}, kStageInk{28, 20, 44};

/// Light from a lamp at (x, y) down to `foot`, leaning by `lean` a row.
void DrawBeam(Sheet& s, const Cell& c, int x, int y, int foot, float lean, Rgb col) {
    for (int j = y; j < foot; j++) {
        const float t = static_cast<float>(j - y), mid = static_cast<float>(x) + t * lean, half = 1.0f + t * 0.11f;
        for (int i = static_cast<int>(mid - half); i <= static_cast<int>(mid + half); i++) {
            s.Haze(c, i, j, col, 0.42f * (1.0f - t / static_cast<float>(foot - y) * 0.75f));
        }
    }
    s.Framed(c, x - 3, y - 4, 7, 5, kInk, kBoxLight);
    s.Box(c, x - 1, y, 3, 1, kWhite);
}
void DrawRig(Sheet& s, const Cell& c, int y) {
    for (int x = 1; x < c.w - 1; x++) {
        s.Dot(c, x, y, kIronLight);
        s.Dot(c, x, y + 5, kIron);
        const int in = x % 10;
        s.Dot(c, x, y + (in < 5 ? in : 10 - in), kIron);
    }
}
void DrawSpeaker(Sheet& s, const Cell& c, Rgb glow) {
    s.Framed(c, 1, 1, c.w - 2, c.h - 1, kInk, kBox);
    s.Box(c, 2, 2, c.w - 4, 1, kBoxLight);
    const float mx = static_cast<float>(c.w) * 0.5f - 0.5f, my = static_cast<float>(c.h) * 0.5f, r = std::min(mx, my) - 2.5f;
    for (int y = 0; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const float d = std::hypot(static_cast<float>(x) - mx, static_cast<float>(y) - my);
            if (d < r) {
                s.Dot(c, x, y, d > r - 1.5f ? kIronLight : d < r * 0.32f ? glow : d > r * 0.7f ? kCone : kBoxLight);
            }
        }
    }
}
/// The band's beast in lamps.
void DrawLlamaScreen(Sheet& s, const Cell& c) {
    static constexpr std::array<std::string_view, 15> kRows{
        "...........#..#...", "...........#..##..", "..........##..##..", "......##########..", "...#############..", "..#ooooooooo####..",
        "################..", "################..", ".####..#########..", "..........#######.", "..........#######.", "..........########",
        "...........#######", "...........#######", "...........#######"};
    s.Framed(c, 1, 1, c.w - 2, c.h - 1, kInk, kStageInk);
    for (int x = 3, i = 0; x + 2 < c.w - 2; x += 3, i++) { // bars behind
        const int h = 4 + (i * 7 + i * i * 3) % 13;
        for (int k = 0; k < h; k += 2) {
            s.Box(c, x, c.h - 4 - k, 2, 1, k < 5 ? kNeonCyan : k < 9 ? kNeonViolet : kNeonPink);
        }
    }
    const int x0 = (c.w - 18) / 2 + 3, y0 = 4;
    for (std::size_t j = 0; j < kRows.size(); j++) {
        for (std::size_t i = 0; i < kRows[j].size(); i++) {
            if (const char k = kRows[j][i]; k != '.') {
                s.Dot(c, x0 + static_cast<int>(i), y0 + static_cast<int>(j), k == 'o' ? kNeonPink : kWhite);
            }
        }
    }
    for (int i = 0; i < 10; i++) { // its eyes' rays
        s.Dot(c, x0 - i, y0 + 5 - i / 3, kNeonPink);
        s.Dot(c, x0 - i, y0 + 6 + i / 3, kNeonPink);
    }
}
void DrawGuitar(Sheet& s, const Cell& c, Rgb body) {
    const int m = c.w / 2, foot = c.h - 6;
    for (int k = 0; k < 15; k++) { // a V
        for (const int side : {-1, 1}) {
            const int x = m + side * (k * 6 / 10);
            s.Box(c, x - 2, foot - 14 + k, 5, 1, kInk);
            s.Box(c, x - 1, foot - 14 + k, 3, 1, body);
        }
    }
    s.Box(c, m - 1, 7, 2, foot - 17, kPlankDark);
    s.Box(c, m - 2, 2, 4, 6, body);
    for (int y = 10; y < foot - 12; y += 3) {
        s.Box(c, m - 1, y, 2, 1, kCream);
    }
    s.Box(c, m - 2, foot - 8, 4, 1, kIronLight);
    s.Box(c, m - 5, foot + 1, 1, 5, kIron);
    s.Box(c, m + 5, foot + 1, 1, 5, kIron);
}
void DrawAmps(Sheet& s, const Cell& c) {
    s.Framed(c, 1, 1, c.w - 2, c.h - 1, kInk, kFairGold);
    s.Box(c, 3, 3, c.w - 6, 7, kBox);
    s.Box(c, 3, 11, c.w - 6, c.h - 13, kPlankDark);
    for (int x = 5; x < c.w - 5; x += 3) {
        s.Dot(c, x, 6, kFairGold);
    }
    s.Dot(c, c.w - 5, 6, kAlarm);
    for (int y = 11; y < c.h - 2; y += 2) {
        for (int x = 3 + y / 2 % 2; x < c.w - 3; x += 2) {
            s.Dot(c, x, y, kBox);
        }
    }
}
/// Put up by who wants no music.
void DrawNotice(Sheet& s, const Cell& c) {
    s.Framed(c, 0, 0, 15, 13, kInk, kFairGold);
    s.Box(c, 2, 2, 11, 3, kInk);
    for (const auto& [x, w] : {std::pair{3, 4}, std::pair{8, 4}}) {
        s.Box(c, x, 7, w, 1, kInk);
        s.Box(c, x, 9, w, 1, kInk);
    }
}
void DrawStageFloor(Sheet& s, const Cell& c, int top) {
    const std::array<Rgb, 3> lamps{kNeonPink, kNeonCyan, kFairGold};
    for (int y = top; y < c.h; y++) {
        for (int x = 0; x < c.w; x++) {
            const int in = y - top;
            s.Dot(c, x, y, in == 0 ? kBoxLight : in == 3 && x % 5 == 2 ? lamps[static_cast<std::size_t>(x / 5 % 3)] : x % 17 == 0 ? kInk : kStageInk);
        }
    }
}
/// Who came to see it, from behind, with their hands up.
void DrawFans(Sheet& s, const Cell& c) {
    const std::array<Rgb, 5> shirts{kFairRed, kFairBlue, kNeonViolet, kFairGreen, kBox};
    const std::array<Rgb, 3> skins{{{232, 184, 152}, {176, 120, 88}, {112, 72, 52}}};
    for (int row = 0; row < 2; row++) {
        for (int x = row ? 4 : 9, i = row * 3; x < c.w - 3; x += 10, i++) {
            const int y = 8 + row * 4 + (i * 5) % 3;
            const Rgb skin = skins[static_cast<std::size_t>(i * 7 % 3)];
            s.Box(c, x - 3, y + 3, 7, c.h - y, kInk);
            s.Box(c, x - 2, y + 4, 5, c.h - y, shirts[static_cast<std::size_t>(i * 3 % 5)]);
            s.Box(c, x - 1, y - 1, 3, 4, i % 3 ? kBarkDark : kPlank);
            for (const int side : {-1, 1}) {
                if (side < 0 && i % 3 == 1) {
                    continue;
                }
                s.Box(c, x + side * 4 - (side < 0 ? 0 : 1), y - 3, 2, 8, skin);
            }
            if (i % 3 == 1) {
                s.Box(c, x + 3, y - 7, 1, 4, i % 2 ? kNeonCyan : kGlowGreen);
            }
        }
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
    } else if (space == PlaySpace::FutureWar) {
        constexpr int kGround = kLeft.h - 8;
        DrawRuin(s, In(kLeft, 38, kGround - 76, 46, 78),
                 std::array<int, 12>{26, 22, 12, 14, 9, 10, 18, 30, 27, 36, 34, 42});
        DrawRuin(s, In(kLeft, 3, kGround - 44, 30, 46),
                 std::array<int, 8>{24, 20, 11, 9, 14, 13, 22, 28});
        DrawRubble(s, In(kLeft, 46, kGround - 12, 38, 14));
        DrawWreck(s, In(kLeft, 8, kGround - 31, 36, 30));
        DrawRuin(s, In(kRight, 2, kGround - 52, 38, 54),
                 std::array<int, 10>{36, 28, 30, 18, 12, 9, 11, 20, 17, 26});
        DrawFlyer(s, In(kRight, 42, 2, 42, 72), 50);
        DrawRubble(s, In(kRight, 28, kGround - 17, 54, 19));
        DrawSkull(s, In(kRight, 28, kGround - 17, 54, 19), 14, 6);
        DrawSkull(s, In(kRight, 28, kGround - 17, 54, 19), 33, 8);
        DrawFire(s, kRight, 14, kGround, 12, 15);
        for (const Cell& panel : {kLeft, kRight}) {
            const Cell low = In(panel, 0, panel.h - kGrassH, panel.w, kGrassH);
            DrawAsh(s, low, 11);
            DrawSmoke(s, low, 13);
        }
        DrawAsh(s, kSmoke, 11);
        DrawSmoke(s, kSmoke, 10);
    } else if (space == PlaySpace::Space) {
        DrawStars(s, kLeft, 85);
        DrawStars(s, kRight, 85);
        DrawPlanet(s, kLeft, 48.0f, 34.0f, 20.0f, true);
        DrawRocket(s, In(kLeft, 5, 44, 28, 47));
        DrawRock(s, kLeft, std::array<Blob, 4>{{{62, 77, 7}, {70, 79, 6}, {55, 81, 5}, {64, 83, 6}}});
        DrawStation(s, In(kRight, 14, 26, 68, 48));
        DrawPlanet(s, kRight, 19.0f, 18.0f, 11.0f, false);
        DrawRock(s, kRight, std::array<Blob, 3>{{{18, 78, 6}, {25, 80, 5}, {12, 81, 4}}});
        DrawRock(s, kRight, std::array<Blob, 2>{{{56, 85, 4}, {61, 86, 3}}});
        DrawBelt(s, kSmoke);
    } else if (space == PlaySpace::City) {
        constexpr int kGround = kLeft.h - 9;
        DrawHouse(s, In(kLeft, 40, kGround - 82, 44, 84), kBrick, kBrickDark, kPink, 1);
        DrawHouse(s, In(kLeft, 3, kGround - 66, 37, 68), kStoneWall, kStoneDark, kCyan, 4);
        DrawHouse(s, In(kRight, 2, kGround - 68, 42, 70), kStoneWall, kStoneDark, kFairGold, 2);
        DrawHouse(s, In(kRight, 44, kGround - 84, 40, 86), kBrick, kBrickDark, kCyan, 3);
        DrawPavement(s, In(kLeft, 0, kLeft.h - kGrassH, kLeft.w, kGrassH), 10);
        DrawPavement(s, In(kRight, 0, kRight.h - kGrassH, kRight.w, kGrassH), 10);
        DrawStreetLamp(s, In(kLeft, 32, kGround - 46, 18, 50));
        DrawStreetLamp(s, In(kRight, 36, kGround - 46, 18, 50));
        DrawCab(s, In(kRight, 40, kGround - 14, 42, 23));
        DrawPavement(s, kFront, 9);
    } else if (space == PlaySpace::Zombies) {
        constexpr int kGround = kLeft.h - 9;
        DrawBigMoon(s, In(kRight, 46, 3, 30, 30));
        DrawDeadTree(s, In(kLeft, 34, 6, 50, kGround - 4));
        DrawDeadTree(s, In(kRight, 44, 30, 40, kGround - 28));
        DrawGrave(s, In(kLeft, 4, kGround - 17, 14, 19), false);
        DrawGrave(s, In(kLeft, 62, kGround - 15, 13, 17), true);
        DrawZombie(s, In(kLeft, 20, kGround - 36, 28, 39));
        DrawGrave(s, In(kRight, 5, kGround - 18, 15, 20), true);
        DrawZombie(s, In(kRight, 24, kGround - 36, 28, 39));
        DrawGrave(s, In(kRight, 68, kGround - 16, 14, 18), false);
        for (const Cell& panel : {kLeft, kRight}) {
            const Cell low = In(panel, 0, panel.h - kGrassH, panel.w, kGrassH);
            DrawGraveEarth(s, low, 10);
            DrawMist(s, low, 9);
        }
        DrawGraveEarth(s, kSmoke, 9);
        DrawMist(s, kSmoke, 7);
    } else if (space == PlaySpace::Fair) {
        constexpr int kGround = kLeft.h - 8;
        DrawWheel(s, In(kLeft, 2, 12, 56, kGround - 11));
        DrawTent(s, In(kLeft, 34, kGround - 52, 50, 54), kFairRed, kWhite);
        DrawTent(s, In(kRight, 42, kGround - 62, 42, 64), kFairBlue, kWhite);
        DrawStall(s, In(kRight, 3, kGround - 50, 46, 52));
        DrawBalloons(s, In(kLeft, 4, kGround - 40, 34, 42));
        for (const Cell& panel : {kLeft, kRight}) {
            DrawBulbs(s, panel, 2);
            DrawFairWay(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH), 11, false);
        }
        DrawFairWay(s, kFront, 11, true);
    } else if (space == PlaySpace::Lobby) {
        constexpr int kGround = kLeft.h - 8;
        DrawNeon(s, In(kLeft, 25, 2, 42, 14), "POP", kNeonPink);
        DrawPopcorn(s, In(kLeft, 3, kGround - 64, 36, 66));
        DrawCounter(s, In(kLeft, 38, kGround - 46, 47, 48));
        DrawNeon(s, In(kRight, 16, 2, 54, 14), "ARCADE", kNeonCyan);
        DrawCabinet(s, In(kRight, 4, kGround - 66, 32, 68), kLobbyInk, kNeonPink, 0);
        DrawCabinet(s, In(kRight, 45, kGround - 66, 32, 68), kFairBlue, kFairGold, 1);
        for (const Cell& panel : {kLeft, kRight}) {
            DrawCarpet(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH), 11);
        }
        DrawCarpet(s, kFront, 13);
        DrawRopes(s, kFront, 15);
    } else if (space == PlaySpace::Hangar) {
        constexpr int kGround = kLeft.h - 8;
        DrawAlarm(s, In(kLeft, 2, 1, 44, 16));
        DrawTank(s, In(kLeft, 47, kGround - 78, 36, 80));
        DrawTank(s, In(kLeft, 3, kGround - 68, 34, 70));
        DrawConsole(s, In(kLeft, 24, kGround - 38, 36, 40));
        DrawAlarm(s, In(kRight, 38, 1, 44, 16));
        DrawSaucer(s, In(kRight, 2, kGround - 74, 82, 48));
        DrawArmyCrate(s, In(kRight, 4, kGround - 24, 26, 26), false);
        DrawArmyCrate(s, In(kRight, 52, kGround - 26, 30, 28), true);
        DrawArmyCrate(s, In(kRight, 30, kGround - 16, 22, 18), true);
        for (const Cell& panel : {kLeft, kRight}) {
            DrawConcrete(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH), 11, true);
        }
        DrawConcrete(s, kFront, 7, true);
    } else if (space == PlaySpace::Jungle) {
        constexpr int kGround = kLeft.h - 8;
        DrawTemple(s, In(kLeft, 2, kGround - 58, 54, 60));
        DrawLookout(s, In(kLeft, 50, kGround - 82, 34, 84));
        DrawPalm(s, In(kLeft, 0, kGround - 84, 40, 86), -4);
        DrawFern(s, In(kLeft, 30, kGround - 20, 30, 22));
        DrawArmyCrate(s, In(kLeft, 4, kGround - 18, 24, 20), true);
        DrawHut(s, In(kRight, 3, kGround - 60, 50, 62));
        DrawPalm(s, In(kRight, 36, kGround - 84, 50, 86), -5);
        DrawBarrel(s, In(kRight, 47, kGround - 14, 13, 16));
        DrawArmyCrate(s, In(kRight, 14, kGround - 11, 20, 13), false);
        DrawFern(s, In(kRight, 58, kGround - 18, 27, 20));
        for (const Cell& panel : {kLeft, kRight}) {
            DrawDust(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH), 11);
        }
        DrawDust(s, kFront, 12);
        DrawBags(s, In(kFront, 0, 0, kFront.w, 18), 2);
    } else if (space == PlaySpace::Concert) {
        constexpr int kGround = kLeft.h - 8;
        for (const Cell& panel : {kLeft, kRight}) {
            DrawRig(s, panel, 2);
        }
        DrawBeam(s, kLeft, 20, 11, kGround, 0.28f, kNeonPink);
        DrawBeam(s, kLeft, 66, 11, kGround, -0.35f, kNeonCyan);
        DrawBeam(s, kRight, 14, 11, kGround, 0.30f, kFairGold);
        DrawBeam(s, kRight, 70, 11, kGround, -0.22f, kNeonViolet);
        for (int j = 0; j < 3; j++) {
            DrawSpeaker(s, In(kLeft, 56, kGround - 24 - 23 * j, 26, 26), j % 2 ? kNeonPink : kNeonCyan);
        }
        DrawAmps(s, In(kLeft, 5, kGround - 26, 28, 28));
        DrawGuitar(s, In(kLeft, 33, kGround - 46, 23, 48), kFairRed);
        DrawLlamaScreen(s, In(kRight, 26, kGround - 62, 56, 30));
        DrawSpeaker(s, In(kRight, 3, kGround - 24, 24, 26), kNeonPink);
        DrawSpeaker(s, In(kRight, 3, kGround - 47, 24, 26), kNeonCyan);
        DrawAmps(s, In(kRight, 54, kGround - 26, 28, 28));
        DrawGuitar(s, In(kRight, 30, kGround - 32, 23, 34), kFairBlue);
        DrawNotice(s, In(kLeft, 61, kGround - 41, 15, 13));
        DrawNotice(s, In(kRight, 60, kGround - 14, 15, 13));
        for (const Cell& panel : {kLeft, kRight}) {
            DrawStageFloor(s, In(panel, 0, panel.h - kGrassH, panel.w, kGrassH), 11);
        }
        DrawFans(s, kFront);
    }
    return s.Big();
}

std::vector<SceneQuad> PlaySpaceScene(PlaySpace space, const Input::PanelQuad& screen,
                                      double seconds) {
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
    if (space == PlaySpace::FutureWar || space == PlaySpace::Space || space == PlaySpace::Zombies) {
        const double past = std::fmod(std::max(seconds, 0.0) * kDriftSpeed, kDrift * kPixel);
        out.back().x = (kSmoke.x + 1) * kPixel + static_cast<int>(past);
    }
    return out;
}

} // namespace FrameXr::Vis
