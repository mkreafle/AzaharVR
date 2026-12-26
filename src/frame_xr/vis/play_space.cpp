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
    if (space == PlaySpace::FutureWar || space == PlaySpace::Space) {
        const double past = std::fmod(std::max(seconds, 0.0) * kDriftSpeed, kDrift * kPixel);
        out.back().x = (kSmoke.x + 1) * kPixel + static_cast<int>(past);
    }
    return out;
}

} // namespace FrameXr::Vis
