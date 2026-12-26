// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <cmath>
#include "frame_xr/vis/shot_art.h"

namespace FrameXr::Vis {

namespace {

constexpr float kPi = 3.14159265f;
constexpr uint32_t kPaints = kFlightFrames; ///< a paintball's colours, one a shot

struct Rgb {
    float r, g, b;
};
constexpr Rgb Hex(uint32_t rgb) {
    return {static_cast<float>(rgb >> 16 & 255) / 255.0f, static_cast<float>(rgb >> 8 & 255) / 255.0f,
            static_cast<float>(rgb & 255) / 255.0f};
}
constexpr Rgb kWhite = Hex(0xFFFFFF), kInk = Hex(0x101014);
constexpr std::array<Rgb, 6> kParty{Hex(0xFF3B5C), Hex(0x2F9BFF), Hex(0xFFD23F),
                                    Hex(0x3DDC84), Hex(0xB46BFF), Hex(0xFF8A2A)};

/// Repeatable randomness, 0 to 1.
float Rand(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27D4EB2Du;
    n ^= n >> 15;
    return static_cast<float>(n & 0xFFFFFF) / static_cast<float>(0x1000000);
}

float Mix(float a, float b, float t) {
    return a + (b - a) * t;
}

/// One picture of the art, drawn in millimetres: x across from the middle; y from the back of a
/// flight to its front, or up from the middle of a hit.
class Canvas {
public:
    Canvas(std::vector<uint8_t>& out_, int x_, int y_, int w_, int h_, float width_mm,
           float height_mm, bool centred)
        : out{out_}, x0{x_}, y0{y_}, w{w_}, h{h_}, sx{width_mm / static_cast<float>(w_)},
          sy{height_mm / static_cast<float>(h_)}, half{width_mm * 0.5f},
          top{centred ? height_mm * 0.5f : height_mm},
          px(static_cast<std::size_t>(w_ * h_), {0, 0, 0, 0}) {}
    ~Canvas() {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                // nothing at the very edge: the sampler would take in the next picture
                const bool edge = x == 0 || x == w - 1 || y == 0 || y == h - 1;
                const auto& p = px[static_cast<std::size_t>(y * w + x)];
                uint8_t* const o =
                    &out[static_cast<std::size_t>((y0 + y) * kShotArtW + x0 + x) * 4];
                for (std::size_t i = 0; i < 4; i++) {
                    o[i] = edge ? 0
                                : static_cast<uint8_t>(std::clamp(p[i], 0.0f, 1.0f) * 255.0f + 0.5f);
                }
            }
        }
    }

    /// `alpha(x, y)`, over what is there; `add`: light, on top of it.
    template <typename F>
    void Paint(const Rgb& c, F&& alpha, bool add = false) {
        for (int y = 0; y < h; y++) {
            const float my = top - (static_cast<float>(y) + 0.5f) * sy;
            for (int x = 0; x < w; x++) {
                const float a =
                    std::clamp(alpha((static_cast<float>(x) + 0.5f) * sx - half, my), 0.0f, 1.0f);
                if (a <= 0.0f) {
                    continue;
                }
                auto& p = px[static_cast<std::size_t>(y * w + x)];
                const float keep = add ? 1.0f : 1.0f - a;
                p[0] = std::min(1.0f, p[0] * keep + c.r * a);
                p[1] = std::min(1.0f, p[1] * keep + c.g * a);
                p[2] = std::min(1.0f, p[2] * keep + c.b * a);
                p[3] = p[3] + (1.0f - p[3]) * a; // light needs its own cover: premultiplied
            }
        }
    }
    /// A shape by its distance (negative inside).
    template <typename F>
    void Fill(const Rgb& c, F&& distance, float opacity = 1.0f) {
        const float soft = std::max(sx, sy);
        Paint(c, [&](float x, float y) { return opacity * (0.5f - distance(x, y) / soft); });
    }
    /// Light around a shape, gone at `reach`.
    template <typename F>
    void Glow(const Rgb& c, F&& distance, float reach, float opacity = 1.0f) {
        Paint(
            c,
            [&](float x, float y) {
                const float t = 1.0f - std::max(distance(x, y), 0.0f) / reach;
                return t > 0.0f ? opacity * t * t : 0.0f;
            },
            true);
    }

private:
    std::vector<uint8_t>& out;
    int x0, y0, w, h;
    float sx, sy, half, top;
    std::vector<std::array<float, 4>> px;
};

auto Disc(float cx, float cy, float r) {
    return [=](float x, float y) { return std::hypot(x - cx, y - cy) - r; };
}
auto Ring(float cx, float cy, float rx, float ry, float thick) {
    return [=](float x, float y) {
        const float d = std::hypot((x - cx) / rx, (y - cy) / ry);
        return std::abs(d - 1.0f) * std::min(rx, ry) - thick * 0.5f;
    };
}
/// A line whose thickness goes from `ra` to `rb` (radii).
auto Taper(float ax, float ay, float bx, float by, float ra, float rb) {
    return [=](float x, float y) {
        const float dx = bx - ax, dy = by - ay;
        const float t =
            std::clamp(((x - ax) * dx + (y - ay) * dy) / std::max(dx * dx + dy * dy, 1e-6f), 0.0f, 1.0f);
        return std::hypot(x - ax - dx * t, y - ay - dy * t) - (ra + (rb - ra) * t);
    };
}
auto Box(float cx, float cy, float hw, float hh, float turn = 0.0f) {
    const float c = std::cos(turn), s = std::sin(turn);
    return [=](float x, float y) {
        const float u = (x - cx) * c + (y - cy) * s, v = (y - cy) * c - (x - cx) * s;
        return std::max(std::abs(u) - hw, std::abs(v) - hh);
    };
}
/// A star of `n` points, `r1` out and `r0` in.
auto Star(float cx, float cy, float r0, float r1, int n, float turn = 0.0f) {
    return [=](float x, float y) {
        const float step = 2.0f * kPi / static_cast<float>(n);
        const float a = std::atan2(x - cx, y - cy) + turn;
        const float off = std::abs(a / step - std::round(a / step)) * 2.0f; // 0 at a point
        return (std::hypot(x - cx, y - cy) - Mix(r1, r0, off)) * 0.7f;
    };
}
/// An eighth note about (cx, cy), `s` high.
auto Note(float cx, float cy, float s) {
    return [=](float x, float y) {
        const float u = (x - cx) / s, v = (y - cy) / s;
        const float head = (std::hypot((u + 0.1f) / 1.35f, v + 0.35f) - 0.13f);
        const float stem = Box(0.05f, 0.05f, 0.028f, 0.42f)(u, v);
        const float flag = Taper(0.05f, 0.44f, 0.27f, 0.12f, 0.07f, 0.02f)(u, v);
        return std::min({head, stem, flag}) * s;
    };
}

/// A style's look, and the size it is drawn for: its pictures are made in those millimetres and
/// shown larger, so that lines grow with the shot. Round shots are drawn out along their way: the
/// player sees them nearly from behind.
struct Drawn {
    ShotLook look;
    float length_mm, width_mm, hit_mm;
};
using Looks = std::array<Drawn, static_cast<std::size_t>(ShotStyle::Count)>;
constexpr Looks kLooks{{
    // travels, length, width, flight, hit, its time; drawn for length, width, hit
    {{true, 0.1f, 0.01f, 1, 0.01f, 1}, 100, 10, 10},
    {{true, 0.90f, 0.075f, 110, 0.32f, 180}, 550, 30, 120},
    {{false, 2.0f, 0.150f, 260, 0.42f, 320}, 2000, 150, 260},
    {{true, 1.20f, 0.185f, 170, 0.44f, 360}, 320, 80, 260},
    {{true, 1.40f, 0.140f, 170, 0.40f, 340}, 500, 70, 300},
    {{true, 0.90f, 0.230f, 200, 0.48f, 420}, 600, 130, 300},
    {{true, 1.00f, 0.180f, 150, 0.44f, 300}, 700, 80, 220},
    {{true, 1.00f, 0.200f, 120, 0.50f, 280}, 800, 90, 320},
    {{false, 2.0f, 0.220f, 170, 0.50f, 260}, 2000, 170, 260},
    {{true, 1.20f, 0.210f, 190, 0.60f, 560}, 600, 120, 400},
    {{true, 1.20f, 0.200f, 240, 0.46f, 420}, 260, 85, 280},
    {{true, 0.80f, 0.090f, 120, 0.42f, 620}, 420, 35, 220},
    {{true, 0.55f, 0.150f, 190, 0.40f, 1400}, 70, 50, 300},
    {{true, 1.00f, 0.210f, 210, 0.60f, 900}, 340, 110, 460},
    {{true, 1.40f, 0.250f, 240, 0.52f, 520}, 420, 130, 300},
}};

/// The flight of `style` at a fourth of its loop.
void Flight(Canvas& c, ShotStyle style, int frame, float len, float wide, uint32_t shot) {
    const float f = static_cast<float>(frame), half = wide * 0.5f;
    const auto n = static_cast<uint32_t>(frame);
    switch (style) {
    case ShotStyle::Tracer: {
        const float front = len - half;
        c.Glow(Hex(0xFF7A1A), Taper(0, front * 0.25f, 0, front, 0.5f, 3.0f), half * 0.85f, 0.8f);
        c.Fill(Hex(0xFFC24A), Taper(0, front * 0.15f, 0, front, 0.4f, 3.4f), 0.9f);
        c.Fill(Hex(0xFFF6D8), Taper(0, front * 0.55f, 0, front, 0.4f, 2.4f));
        break;
    }
    case ShotStyle::RayGun: {
        // a wavering beam in the middle of rings that run to the front
        const auto wave = [&](float x, float y) {
            return std::abs(x - std::sin(y / 62.0f - f * kPi * 0.5f) * half * 0.22f) - half * 0.10f;
        };
        c.Glow(Hex(0x39FF6A), wave, half * 0.55f, 0.75f);
        for (float y = (f / kFlightFrames) * 200.0f; y < len; y += 200.0f) {
            const float grow = Mix(0.42f, 0.84f, y / len);
            c.Glow(Hex(0x39FF6A), Ring(0, y, half * grow, half * grow * 0.45f, 4.0f), half * 0.16f, 0.7f);
            c.Fill(Hex(0xC8FFD0), Ring(0, y, half * grow, half * grow * 0.45f, 4.0f), 0.95f);
        }
        c.Fill(Hex(0xF2FFE8), wave);
        break;
    }
    case ShotStyle::Pixels: {
        const float q = wide / 8.0f; // one of our pixels
        const Rgb line = Hex(0x1B1030);
        c.Fill(line, Box(0, len - q * 3.0f, q * 3.0f, q * 3.0f));
        c.Fill(Hex(0xFF4D6D), Box(0, len - q * 3.0f, q * 2.0f, q * 2.0f));
        c.Fill(Hex(0xFFE066), Box(-q * 0.5f, len - q * 2.5f, q * 1.0f, q * 1.0f));
        for (int i = 0; i < 4; i++) { // smaller cubes behind it, stepping side to side
            const float s = q * (2.0f - 0.35f * static_cast<float>(i));
            const float x = ((i + frame) % 2 ? 1.0f : -1.0f) * q * 0.9f;
            const float y = len - q * 8.5f - static_cast<float>(i) * q * 5.2f;
            c.Fill(line, Box(x, y, s + q * 0.5f, s + q * 0.5f));
            c.Fill(kParty[static_cast<std::size_t>(i + 1)], Box(x, y, s, s));
        }
        break;
    }
    case ShotStyle::ComicDots:
        for (int i = 0; i < 6; i++) {
            const float t = static_cast<float>(i) / 5.0f;
            const float r = Mix(half * 0.26f, half * 0.78f, t);
            const float y = Mix(half * 0.6f, len - half, t);
            c.Fill(kInk, Disc(0, y, r + 4.0f));
            c.Fill(i % 2 ? Hex(0xFFD400) : Hex(0xFF2E2E), Disc(0, y, r));
            c.Fill(kWhite, Disc(-r * 0.32f, y + r * 0.32f, r * 0.24f), 0.95f);
        }
        break;
    case ShotStyle::Synthwave:
        for (int i = 0; i < 5; i++) {
            const float y = len - 30.0f - static_cast<float>(i) * 112.0f - f * 9.0f;
            const Rgb col = i % 2 ? Hex(0x18E8FF) : Hex(0xFF2BD6);
            const float fade = 1.0f - static_cast<float>(i) * 0.17f, w = half * 0.74f;
            const auto chevron = [=](float x, float yy) {
                return Taper(0, y, x < 0 ? -w : w, y - w * 0.95f, 2.4f, 2.4f)(x, yy);
            };
            c.Glow(col, chevron, half * 0.30f, fade);
            c.Fill(kWhite, chevron, fade * 0.85f);
        }
        break;
    case ShotStyle::ColourSplit: {
        constexpr Rgb kSplit[] = {Hex(0xFF2020), Hex(0x20FF40), Hex(0x3050FF)};
        for (int i = 0; i < 3; i++) { // apart at the back, one at the front: together they are white
            const auto ribbon = [&, i](float x, float y) {
                const float back = 1.0f - y / len;
                const float at = std::sin(back * kPi * 1.6f + f * 0.5f + static_cast<float>(i) * 2.09f) *
                                 half * 0.62f * std::min(1.0f, back * 1.5f);
                return std::max(std::abs(x - at) - Mix(4.5f, 1.2f, back), y - len + 8.0f);
            };
            c.Glow(kSplit[i], ribbon, 7.0f, 0.75f);
            c.Paint(kSplit[i], [&](float x, float y) { return 0.5f - ribbon(x, y) / 2.0f; }, true);
        }
        break;
    }
    case ShotStyle::SpeedLines:
        for (int i = 0; i < 7; i++) {
            const uint32_t k = static_cast<uint32_t>(i) * 7u + n * 31u;
            const float x = (static_cast<float>(i) - 3.0f) * half * 0.27f;
            const float a = Rand(k) * len * 0.45f, b = len * (0.62f + 0.33f * Rand(k + 1));
            const float r = i == 3 ? 6.0f : 1.6f + 2.4f * Rand(k + 2);
            const float to = i == 3 ? len - 6.0f : b;
            c.Fill(kWhite, Taper(x, a, x * 0.55f, to, 0.6f, r + 2.2f));
            c.Fill(kInk, Taper(x, a, x * 0.55f, to, 0.2f, r));
        }
        break;
    case ShotStyle::Lightning: {
        constexpr int kSteps = 22;
        std::array<float, kSteps + 1> at{};
        for (int i = 0; i <= kSteps; i++) {
            const float ends = std::sin(kPi * static_cast<float>(i) / kSteps); // held at both ends
            at[static_cast<std::size_t>(i)] = (Rand(static_cast<uint32_t>(i) + n * 101u) - 0.5f) *
                                              wide * 0.72f * std::min(1.0f, ends * 2.5f);
        }
        const float step = len / kSteps;
        const auto bolt = [&](float x, float y) {
            const int i = std::clamp(static_cast<int>(y / step), 0, kSteps - 1);
            float d = 1e9f;
            for (int j = std::max(0, i - 1); j <= std::min(kSteps - 1, i + 1); j++) {
                const float fj = static_cast<float>(j);
                d = std::min(d, Taper(at[static_cast<std::size_t>(j)], fj * step,
                                      at[static_cast<std::size_t>(j) + 1], (fj + 1) * step, 2.2f,
                                      2.2f)(x, y));
            }
            return d;
        };
        c.Glow(Hex(0x4A7BFF), bolt, half * 0.42f, 0.8f);
        for (int i = 0; i < 5; i++) { // branches
            const uint32_t k = 500u + static_cast<uint32_t>(i) + n * 17u;
            const int from = 2 + static_cast<int>(Rand(k) * (kSteps - 5));
            const float x = at[static_cast<std::size_t>(from)], y = static_cast<float>(from) * step;
            const float side = Rand(k + 50) < 0.5f ? -1.0f : 1.0f;
            const auto branch = Taper(x, y, x + side * half * 0.5f, y + step * 1.6f, 2.0f, 0.3f);
            c.Glow(Hex(0x4A7BFF), branch, half * 0.16f, 0.6f);
            c.Fill(Hex(0xBFD4FF), branch, 0.9f);
        }
        c.Fill(Hex(0xF4F8FF), bolt);
        break;
    }
    case ShotStyle::DragonBreath:
        c.Paint(Hex(0xFF5A10), [&](float x, float y) { // the flame, gone towards its tail
            const float t = y / (len - half * 0.4f), side = std::abs(x) / (half * (0.75f - 0.3f * t));
            return t < 1.0f && side < 1.0f ? 0.85f * t * t * (1.0f - side) * std::min(1.0f, (1.0f - t) * 8.0f) : 0.0f;
        }, true);
        for (int i = 0; i < 46; i++) {
            const uint32_t k = static_cast<uint32_t>(i) * 5u + n * 977u;
            const float back = Rand(k) * Rand(k + 1);
            const float y = (len - half * 0.5f) * (1.0f - back);
            const float x = (Rand(k + 2) - 0.5f) * wide * (0.25f + 0.65f * std::min(1.0f, back * 1.6f));
            const Rgb col = back < 0.18f ? Hex(0xFFF3C0) : back < 0.5f ? Hex(0xFFB02E) : Hex(0xFF5A1F);
            c.Glow(col, Disc(x, y, 1.0f), 5.5f, 0.7f);
            c.Fill(col, Taper(x, y - 9.0f, x, y, 0.5f, 1.3f + Rand(k + 3)));
        }
        break;
    case ShotStyle::Plasma: {
        const float r = half * 0.62f, wob = std::sin(f * kPi * 0.5f) * half * 0.12f;
        const auto glob = [=](float x, float y) {
            const float body = Taper(wob, len - half * 2.6f, 0, len - half, r * 0.45f, r)(x, y);
            const float drop = Disc(-wob, len - half * 4.2f, r * 0.34f)(x, y);
            const float last = Disc(wob * 1.4f, len - half * 5.3f, r * 0.18f)(x, y);
            return std::min({body, drop, last});
        };
        c.Glow(Hex(0xB02BFF), glob, half * 0.38f, 0.85f);
        c.Fill(Hex(0xE04BFF), glob);
        c.Glow(kWhite, Taper(wob * 0.5f, len - half * 1.9f, 0, len - half, r * 0.1f, r * 0.35f), r * 0.6f, 0.9f);
        break;
    }
    case ShotStyle::HardLight: {
        const auto needle = [=](float x, float y) {
            const float t = y / len; // widest a third from the front
            const float w = half * 0.42f * (t > 0.7f ? (1.0f - t) / 0.3f : t / 0.7f);
            return std::max(std::abs(x) - w, -y);
        };
        c.Glow(Hex(0x35D6FF), needle, half * 0.6f, 0.7f);
        c.Fill(Hex(0x8FEBFF), needle, 0.95f);
        c.Fill(Hex(0x2A9FD8), [&](float x, float y) { return std::max(needle(x, y), -x); }, 0.8f);
        c.Fill(kWhite, [&](float x, float y) { return std::max(needle(x, y), std::abs(x) - 0.9f); });
        break;
    }
    case ShotStyle::Paintball: {
        const Rgb col = kParty[shot % kParty.size()];
        const float r = half * 0.8f;
        c.Fill(col, Taper(0, r * 0.4f, 0, len - half, 1.0f, r));
        c.Fill(kWhite, Disc(-r * 0.35f, len - half + r * 0.35f, r * 0.22f), 0.85f);
        break;
    }
    case ShotStyle::Confetti:
        for (int i = 0; i < 26; i++) {
            const uint32_t k = static_cast<uint32_t>(i) * 11u;
            const float y = len * (0.06f + 0.88f * Rand(k));
            const float x = (Rand(k + 1) - 0.5f) * wide * 0.78f;
            const float flip = std::abs(std::cos(Rand(k + 3) * kPi + f * kPi * 0.25f));
            c.Fill(kParty[static_cast<std::size_t>(i) % kParty.size()],
                   Box(x, y, 7.5f, 1.5f + 4.0f * flip, Rand(k + 2) * kPi + f * 0.4f));
        }
        break;
    case ShotStyle::MusicNotes:
        for (int i = 0; i < 3; i++) {
            const float y = len - half * 1.05f - static_cast<float>(i) * len * 0.31f;
            const float x = std::sin(f * kPi * 0.5f + static_cast<float>(i) * 1.9f) * half * 0.24f;
            const float s = half * (1.55f - 0.28f * static_cast<float>(i));
            const Rgb col = kParty[static_cast<std::size_t>(i) % kParty.size()];
            c.Glow(col, Note(x, y, s), half * 0.24f, 0.75f);
            c.Fill(kWhite, Note(x, y, s));
        }
        break;
    default:
        break;
    }
}

/// Its hit, `t` 0 to 1 through it, `r` from the middle to the edge.
void Hit(Canvas& c, ShotStyle style, float t, float r, uint32_t shot) {
    const float gone = 1.0f - t, out = 1.0f - gone * gone; // quick, then slow
    const auto spray = [&](int count, uint32_t seed, auto&& each) {
        for (int i = 0; i < count; i++) {
            const uint32_t k = seed + static_cast<uint32_t>(i) * 13u;
            const float a = (static_cast<float>(i) + Rand(k)) / static_cast<float>(count) * 2.0f * kPi;
            const float far = r * out * (0.35f + 0.55f * Rand(k + 1));
            each(i, k, std::sin(a), std::cos(a), far);
        }
    };
    switch (style) {
    case ShotStyle::Tracer:
        c.Glow(Hex(0xFF8A24), Disc(0, 0, r * 0.1f), r * 0.8f * gone + 1.0f, gone);
        c.Fill(Hex(0xFFF3CC), Star(0, 0, r * 0.12f * gone, r * 0.6f * gone, 6, 0.3f), gone);
        spray(7, 3, [&](int, uint32_t, float x, float y, float far) {
            c.Fill(Hex(0xFFD27A), Taper(x * far * 0.7f, y * far * 0.7f, x * far, y * far, 0.4f, 1.2f), gone);
        });
        break;
    case ShotStyle::RayGun:
        for (int i = 0; i < 3; i++) {
            const float s = r * std::clamp(out - static_cast<float>(i) * 0.25f, 0.0f, 1.0f) * 0.86f;
            if (s > 2.0f) {
                c.Glow(Hex(0x39FF6A), Ring(0, 0, s, s, 5.0f), r * 0.14f, gone);
                c.Fill(Hex(0xD8FFDC), Ring(0, 0, s, s, 4.0f), gone);
            }
        }
        c.Glow(Hex(0xB8FFC4), Disc(0, 0, r * 0.12f), r * 0.4f, gone);
        break;
    case ShotStyle::Pixels: {
        const float q = r / 16.0f;
        const auto snap = [q](float v) { return std::round(v / q) * q; };
        spray(14, 40, [&](int i, uint32_t k, float x, float y, float far) {
            const float s = q * (t < 0.35f ? 2.0f : t < 0.7f ? 1.5f : 1.0f);
            const float px = snap(x * far), py = snap(y * far - r * 0.3f * t * t);
            if (Rand(k + 4) > t * 0.9f) {
                c.Fill(Hex(0x1B1030), Box(px, py, s + q * 0.5f, s + q * 0.5f));
                c.Fill(kParty[static_cast<std::size_t>(i) % kParty.size()], Box(px, py, s, s));
            }
        });
        break;
    }
    case ShotStyle::ComicDots: {
        const float s = r * (t < 0.25f ? 0.5f + t * 1.8f : 0.95f), a = t < 0.6f ? 1.0f : gone * 2.5f;
        c.Fill(kInk, Star(0, 0, s * 0.55f, s, 11), a);
        c.Fill(Hex(0xFFD400), Star(0, 0, s * 0.47f, s * 0.86f, 11), a);
        c.Fill(Hex(0xFF2E2E), Star(0, 0, s * 0.26f, s * 0.52f, 11, 0.25f), a);
        c.Fill(kWhite, Disc(0, 0, s * 0.18f), a);
        break;
    }
    case ShotStyle::Synthwave: {
        const float s = r * (0.25f + 0.65f * out);
        const auto grid = [&](float x, float y) {
            const float g = r * 0.2f;
            const float line = std::min(std::abs(x - std::round(x / g) * g), std::abs(y - std::round(y / g) * g));
            return std::max(line - 1.0f, std::abs(x) + std::abs(y) - s);
        };
        c.Glow(Hex(0x18E8FF), grid, r * 0.07f, gone * 0.8f);
        c.Fill(Hex(0xBFF8FF), grid, gone * 0.8f);
        const auto edge = [&](float x, float y) { return std::abs(std::abs(x) + std::abs(y) - s) * 0.7f - 2.0f; };
        c.Glow(Hex(0xFF2BD6), edge, r * 0.16f, gone);
        c.Fill(kWhite, edge, gone);
        break;
    }
    case ShotStyle::ColourSplit: {
        constexpr Rgb kSplit[] = {Hex(0xFF2020), Hex(0x20FF40), Hex(0x3050FF)};
        for (int i = 0; i < 3; i++) { // three rings that snap into one
            const float a = static_cast<float>(i) * 2.09f, off = r * 0.34f * gone * gone;
            const auto ring = Ring(std::sin(a) * off, std::cos(a) * off, r * 0.45f, r * 0.45f, 9.0f);
            c.Paint(kSplit[i], [&](float x, float y) {
                return std::min(1.0f, gone * 1.6f) * (0.5f - ring(x, y) / 3.0f); }, true);
        }
        break;
    }
    case ShotStyle::SpeedLines:
        spray(15, 70, [&](int i, uint32_t k, float x, float y, float) {
            const float a = r * (0.22f + 0.45f * out), b = r * (0.55f + 0.4f * Rand(k + 2));
            if (b > a) {
                const float w = (i % 3 ? 3.0f : 6.0f) * gone + 0.5f;
                c.Fill(kWhite, Taper(x * a, y * a, x * b, y * b, w + 2.0f, 1.2f), std::min(1.0f, gone * 2));
                c.Fill(kInk, Taper(x * a, y * a, x * b, y * b, w, 0.3f), std::min(1.0f, gone * 2));
            }
        });
        break;
    case ShotStyle::Lightning:
        c.Glow(Hex(0x4A7BFF), Disc(0, 0, r * 0.08f), r * 0.6f, gone);
        spray(8, 90u + static_cast<uint32_t>(t * 8.0f) * 100u, [&](int, uint32_t k, float x, float y, float) {
            const float m = r * 0.45f, e = r * (0.6f + 0.35f * Rand(k + 5)), j = (Rand(k + 6) - 0.5f) * r * 0.4f;
            const auto arc = [=](float u, float v) {
                return std::min(Taper(0, 0, x * m + y * j, y * m - x * j, 2.4f, 1.8f)(u, v),
                                Taper(x * m + y * j, y * m - x * j, x * e, y * e, 1.8f, 0.4f)(u, v));
            };
            c.Glow(Hex(0x4A7BFF), arc, r * 0.1f, gone * 0.8f);
            c.Fill(Hex(0xF0F5FF), arc, gone);
        });
        break;
    case ShotStyle::DragonBreath:
        c.Glow(Hex(0xFF6A14), Disc(0, 0, r * 0.05f), r * 0.55f, gone * gone);
        spray(34, 200, [&](int, uint32_t k, float x, float y, float) {
            const float v = 0.35f + 0.65f * Rand(k + 1);
            const float px = x * v * r * 0.85f * out;
            float py = (y * 0.75f + 0.35f) * v * r * out - r * 1.25f * t * t; // they fall
            py = std::max(py, -r * 0.86f + r * 0.12f * std::abs(std::sin(t * 9.0f + v * 5.0f)));
            const Rgb col = t < 0.3f ? Hex(0xFFF0B8) : t < 0.65f ? Hex(0xFFA62B) : Hex(0xFF4E1A);
            c.Glow(col, Disc(px, py, 2.0f), 13.0f, gone * 0.9f);
            c.Fill(col, Disc(px, py, 4.0f), std::min(1.0f, gone * 1.8f));
        });
        break;
    case ShotStyle::Plasma:
        spray(9, 300, [&](int, uint32_t k, float x, float y, float far) {
            const float s = r * (0.10f + 0.09f * Rand(k + 3)) * (0.4f + 0.6f * gone);
            const float py = y * far - r * 0.25f * t * t;
            c.Glow(Hex(0xB02BFF), Disc(x * far, py, s), r * 0.12f, gone * 0.8f);
            c.Fill(Hex(0xE04BFF), Taper(0, 0, x * far, py, s * 0.3f * gone, s), std::min(1.0f, gone * 1.6f));
        });
        c.Fill(Hex(0xF6C2FF), Disc(0, 0, r * 0.26f * gone), gone);
        break;
    case ShotStyle::HardLight:
        if (t < 0.6f) { // it stays in, brighter and brighter
            const float g = t / 0.6f;
            const auto gem = [=](float x, float y) {
                return std::abs(x) * 1.0f + std::abs(y) * 0.36f - r * 0.2f; };
            c.Glow(Hex(0x35D6FF), gem, r * (0.15f + 0.4f * g), 0.4f + 0.6f * g);
            c.Fill(Hex(0x8FEBFF), gem);
            c.Fill(Hex(0x2A9FD8), [&](float x, float y) { return std::max(gem(x, y), -x); }, 0.8f * (1.0f - g));
            c.Fill(kWhite, gem, g * 0.9f);
        } else { // then shatters
            const float b = (t - 0.6f) / 0.4f;
            spray(12, 400, [&](int, uint32_t k, float x, float y, float) {
                const float d = r * (0.2f + 0.7f * b) * (0.5f + 0.5f * Rand(k + 1));
                c.Glow(Hex(0x35D6FF), Disc(x * d, y * d, 2.0f), r * 0.12f, 1.0f - b);
                c.Fill(Hex(0xE4FAFF), Star(x * d, y * d, r * 0.02f, r * 0.10f, 3, Rand(k + 2) * 6.0f), 1.0f - b * 0.8f);
            });
        }
        break;
    case ShotStyle::Paintball: {
        const Rgb col = kParty[shot % kParty.size()];
        const float s = std::min(1.0f, t * 5.0f + 0.5f), a = t < 0.75f ? 1.0f : gone * 4.0f;
        const auto blot = [&](float x, float y) {
            float d = Disc(0, r * 0.12f, r * 0.42f * s)(x, y);
            for (int i = 0; i < 11; i++) {
                const uint32_t k = shot * 97u + static_cast<uint32_t>(i) * 3u;
                const float ang = static_cast<float>(i) * 0.571f, far = r * s * (0.42f + 0.32f * Rand(k));
                const float bx = std::sin(ang) * far, by = std::cos(ang) * far * 0.9f + r * 0.12f;
                d = std::min(d, Taper(0, r * 0.12f, bx, by, r * 0.10f, r * (0.03f + 0.05f * Rand(k + 1)))(x, y));
            }
            for (int i = 0; i < 4; i++) { // drips
                const uint32_t k = shot * 31u + static_cast<uint32_t>(i);
                const float dx = (static_cast<float>(i) - 1.5f) * r * 0.2f;
                d = std::min(d, Taper(dx, 0, dx, -r * (0.2f + (0.3f + 0.35f * Rand(k)) * t), r * 0.045f, r * 0.055f)(x, y));
            }
            return d;
        };
        c.Fill(Rgb{col.r * 0.72f, col.g * 0.72f, col.b * 0.72f}, blot, a);
        c.Fill(col, [&](float x, float y) { return blot(x + 1.5f, y - 1.5f) + 3.0f; }, a);
        c.Fill(kWhite, Taper(-r * 0.2f, r * 0.27f, -r * 0.09f, r * 0.35f, r * 0.035f, r * 0.03f), a * 0.7f);
        break;
    }
    case ShotStyle::Confetti:
        spray(44, 500, [&](int i, uint32_t k, float x, float y, float) {
            const float v = 0.3f + 0.65f * Rand(k + 1);
            const float px = x * v * r * 0.9f * out + std::sin(t * 7.0f + Rand(k) * 6.0f) * r * 0.05f;
            const float py = (y + 0.25f) * v * r * 0.8f * out - r * 0.75f * t * t;
            const float flip = std::abs(std::cos(t * 9.0f + Rand(k + 2) * 6.0f));
            const Rgb col = kParty[static_cast<std::size_t>(i) % kParty.size()];
            const float a = std::min(1.0f, gone * 3.0f);
            if (i % 5 == 0) {
                c.Fill(col, Star(px, py, r * 0.035f, r * 0.095f, 5, t * 4.0f), a);
            } else {
                c.Fill(col, Box(px, py, r * 0.055f, r * (0.014f + 0.026f * flip), t * 6.0f + Rand(k + 4) * 6.0f), a);
            }
        });
        break;
    case ShotStyle::MusicNotes:
        for (int i = 0; i < 5; i++) {
            const float a = (static_cast<float>(i) / 5.0f) * 2.0f * kPi + 0.4f;
            const float d = r * 0.62f * out;
            const Rgb col = kParty[(static_cast<std::size_t>(i) + shot) % kParty.size()];
            const auto note = Note(std::sin(a) * d, std::cos(a) * d + r * 0.1f * t, r * 0.52f * (0.6f + 0.4f * gone));
            c.Glow(col, note, r * 0.09f, gone);
            c.Fill(kWhite, note, std::min(1.0f, gone * 1.6f));
        }
        break;
    default:
        break;
    }
}

} // namespace

namespace {
const Drawn& DrawnOf(ShotStyle style) {
    const int i = static_cast<int>(style);
    return kLooks[static_cast<std::size_t>(
        i > 0 && i < static_cast<int>(ShotStyle::Count) ? i : 0)];
}
} // namespace

const ShotLook& LookOf(ShotStyle style) {
    return DrawnOf(style).look;
}

int FlightFrame(ShotStyle style, float age_ms, uint32_t serial) {
    if (style == ShotStyle::Paintball) {
        return static_cast<int>(serial % kPaints);
    }
    return static_cast<int>(std::max(age_ms, 0.0f) / 35.0f) % kFlightFrames;
}

int HitFrame(ShotStyle style, float t, uint32_t serial) {
    if (style == ShotStyle::Paintball) {
        return static_cast<int>(serial % kPaints) * 2 + (t < 0.06f ? 0 : 1);
    }
    return std::clamp(static_cast<int>(t * kHitFrames), 0, kHitFrames - 1);
}

std::vector<uint8_t> ShotArt(ShotStyle style) {
    std::vector<uint8_t> out(static_cast<std::size_t>(kShotArtW * kShotArtH) * 4, 0);
    const Drawn& drawn = DrawnOf(style);
    for (int i = 0; i < kFlightFrames; i++) {
        const float len = drawn.length_mm, wide = drawn.width_mm;
        Canvas c(out, i * kFlightW, 0, kFlightW, kFlightH, wide, len, false);
        Flight(c, style, i, len, wide, static_cast<uint32_t>(i));
    }
    for (int i = 0; i < kHitFrames; i++) {
        const float across = drawn.hit_mm;
        Canvas c(out, kFlightFrames * kFlightW + (i % 4) * kHitSize, (i / 4) * kHitSize, kHitSize,
                 kHitSize, across, across, true);
        if (style == ShotStyle::Paintball) { // landing, then there, of each colour
            Hit(c, style, i % 2 ? 0.55f : 0.05f, across * 0.5f, static_cast<uint32_t>(i / 2));
        } else {
            Hit(c, style, (static_cast<float>(i) + 0.5f) / kHitFrames, across * 0.5f, 0);
        }
    }
    return out;
}

} // namespace FrameXr::Vis
