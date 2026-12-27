// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "frame_cores/nes_core.h"
#include "frame_cores/rom_info.h"

namespace {

namespace fs = std::filesystem;
using namespace FrameCores;
using Common::AltCore::CoreKind;

// nes_light_gun.s: a white square at x 96 to 159, y 88 to 151, on black. With the trigger held it
// is red while the gun sees light and blue while it sees none.
constexpr uint8_t kZapper[] = {
    0x78, 0xD8, 0xA2, 0xFF, 0x9A, 0xA9, 0x00, 0x8D, 0x00, 0x20, 0x8D, 0x01, 0x20, 0x2C,
    0x02, 0x20, 0x10, 0xFB, 0x2C, 0x02, 0x20, 0x10, 0xFB, 0xA9, 0x00, 0xA2, 0x00, 0xA9,
    0x3F, 0x8D, 0x06, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20, 0xA9, 0x0F, 0x8D, 0x07, 0x20,
    0xA9, 0x30, 0x8D, 0x07, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20, 0x8D, 0x06, 0x20, 0xA2,
    0x10, 0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA, 0xA9, 0xFF, 0xA2, 0x08, 0x8D, 0x07, 0x20,
    0xCA, 0xD0, 0xFA, 0xA9, 0x00, 0xA2, 0x08, 0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA, 0xA9,
    0x20, 0x8D, 0x06, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20, 0xA0, 0x04, 0xA2, 0x00, 0x8D,
    0x07, 0x20, 0xE8, 0xD0, 0xFA, 0x88, 0xD0, 0xF7, 0xA0, 0x0B, 0x98, 0x4A, 0x4A, 0x4A,
    0x09, 0x20, 0x8D, 0x06, 0x20, 0x98, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x09, 0x0C, 0x8D,
    0x06, 0x20, 0xA9, 0x01, 0xA2, 0x08, 0x8D, 0x07, 0x20, 0xCA, 0xD0, 0xFA, 0xC8, 0xC0,
    0x13, 0xD0, 0xDD, 0x2C, 0x02, 0x20, 0x2C, 0x02, 0x20, 0x10, 0xFB, 0xA0, 0x30, 0xA5,
    0x01, 0xF0, 0x08, 0xA0, 0x21, 0xA5, 0x00, 0xF0, 0x02, 0xA0, 0x16, 0xA9, 0x3F, 0x8D,
    0x06, 0x20, 0xA9, 0x01, 0x8D, 0x06, 0x20, 0x8C, 0x07, 0x20, 0xA9, 0x00, 0x8D, 0x06,
    0x20, 0x8D, 0x06, 0x20, 0x8D, 0x05, 0x20, 0x8D, 0x05, 0x20, 0x85, 0x00, 0x85, 0x01,
    0xA9, 0x08, 0x8D, 0x01, 0x20, 0xA2, 0x00, 0xA0, 0x0C, 0xAD, 0x17, 0x40, 0x29, 0x10,
    0xF0, 0x02, 0x85, 0x01, 0xAD, 0x17, 0x40, 0x29, 0x08, 0xD0, 0x04, 0xA9, 0x01, 0x85,
    0x00, 0xCA, 0xD0, 0xE9, 0x88, 0xD0, 0xE6, 0x2C, 0x02, 0x20, 0x4C, 0x8F, 0xC0, 0x40};
constexpr uint8_t kVectors[] = {0xED, 0xC0, 0x00, 0xC0, 0xED, 0xC0};
constexpr uint32_t kWhite = 0xFFFFFEFF;
constexpr uint32_t kRed = 0xFFB53120;
constexpr uint32_t kBlue = 0xFF64B0FF;

// snes_light_gun.s: the screen has the colour of the place where the Super Scope latched the beam
constexpr uint8_t kScope[] = {
    0x78, 0x18, 0xFB, 0xE2, 0x20, 0xA9, 0x0F, 0x8D, 0x00, 0x21, 0xA9, 0x80, 0x8D, 0x01,
    0x42, 0xA9, 0x01, 0x8D, 0x00, 0x42, 0xAD, 0x12, 0x42, 0x30, 0xFB, 0xAD, 0x12, 0x42,
    0x10, 0xFB, 0xA2, 0x00, 0xCA, 0xD0, 0xFD, 0x9C, 0x21, 0x21, 0xAD, 0x18, 0x42, 0x29,
    0x70, 0xF0, 0x0A, 0xA9, 0xFF, 0x8D, 0x22, 0x21, 0x8D, 0x22, 0x21, 0x80, 0xDD, 0xAD,
    0x3F, 0x21, 0x29, 0x40, 0xF0, 0x10, 0xAD, 0x3C, 0x21, 0x8D, 0x22, 0x21, 0xAD, 0x3D,
    0x21, 0x29, 0x7F, 0x8D, 0x22, 0x21, 0x80, 0xC6, 0x9C, 0x22, 0x21, 0x9C, 0x22, 0x21,
    0x80, 0xBE};

// The same start as kScope; then the screen has the colour of what the gun in the second port says:
// the low byte is the last eight bits of its 32 ($4017 read 16 times), the high one the second eight
// (read by themselves: $421A).
constexpr uint8_t kJustifier[] = {
    0x78, 0x18, 0xFB, 0xE2, 0x20, 0xA9, 0x0F, 0x8D, 0x00, 0x21, 0xA9, 0x80, 0x8D, 0x01,
    0x42, 0xA9, 0x01, 0x8D, 0x00, 0x42, 0xAD, 0x12, 0x42, 0x30, 0xFB, 0xAD, 0x12, 0x42,
    0x10, 0xFB, 0xA2, 0x00, 0xCA, 0xD0, 0xFD, 0x9C, 0x21, 0x21, 0xA2, 0x10, 0xAD, 0x17,
    0x40, 0x4A, 0x26, 0x00, 0xCA, 0xD0, 0xF7, 0xA5, 0x00, 0x8D, 0x22, 0x21, 0xAD, 0x1A,
    0x42, 0x8D, 0x22, 0x21, 0x80, 0xD6};

struct Folder {
    fs::path path = fs::temp_directory_path() /
                    ("azaharvr_nes_test_" +
                     std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Folder() {
        fs::create_directories(path);
    }
    ~Folder() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

fs::path WriteRom(const Folder& folder, bool says_gun = false) {
    std::vector<uint8_t> rom(16 + 0x4000, 0);
    const uint8_t header[] = {'N', 'E', 'S', 0x1A, 1};
    std::copy(std::begin(header), std::end(header), rom.begin());
    std::copy(std::begin(kZapper), std::end(kZapper), rom.begin() + 16);
    std::copy(std::begin(kVectors), std::end(kVectors), rom.end() - 6);
    if (says_gun) { // an NES 2.0 header: the Zapper
        rom[7] = 0x08;
        rom[15] = 0x08;
    }
    const fs::path path = folder.path / "Light Gun (USA).nes";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char*>(rom.data()), static_cast<std::streamsize>(rom.size()));
    return path;
}

/// kScope, or another program, as a cartridge named `title` in its header.
fs::path WriteSnesRom(const Folder& folder, std::string title, std::size_t header = 0x7FC0,
                      std::span<const uint8_t> program = kScope) {
    std::vector<uint8_t> rom(0x20000, 0);
    std::copy(program.begin(), program.end(), rom.begin());
    title.resize(21, ' ');
    std::copy(title.begin(), title.end(), rom.begin() + header);
    const bool hi = header == 0xFFC0;
    if (hi) { // bank 0's $8000 is the file's second half
        std::copy(program.begin(), program.end(), rom.begin() + 0x8000);
    }
    rom[header + 0x15] = hi ? 0x21 : 0x20;
    rom[header + 0x17] = 0x07; // 128 KB
    rom[header + 0x19] = 0x01; // North America
    rom[header + 0x1C] = 0xFF; // the checksum, inverted and plain
    rom[header + 0x1D] = 0xFF;
    rom[header + 0x3D] = 0x80; // reset: $8000
    const fs::path path = folder.path / "Some Game (USA).sfc";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char*>(rom.data()), static_cast<std::streamsize>(rom.size()));
    return path;
}

} // namespace

TEST_CASE("NES: a game file is found and named", "[frame_cores][nes]") {
    const Folder folder;
    const auto rom = WriteRom(folder).string();
    CHECK(DetectCoreKind(rom) == CoreKind::NES);
    const auto info = ProbeRom(rom);
    REQUIRE(info);
    CHECK(info->kind == CoreKind::NES);
    CHECK(Common::AltCore::IsAltKey(info->title_id));
    CHECK(DisplayTitle(*info, rom) == "Light Gun");
    CHECK(SystemOf(*info) == GameSystem::NES);
    CHECK(std::string(CoreFolder(info->kind)) == "nes");
    CHECK_FALSE(info->light_gun); // no known game, and it does not say so
    const auto says = ProbeRom(WriteRom(folder, true).string());
    REQUIRE(says);
    CHECK(says->light_gun);
}

TEST_CASE("NES: the light gun sees what it points at", "[frame_cores][nes]") {
    const Folder folder;
    NesCore core;
    CorePaths paths;
    paths.game_dir = (folder.path / "game").string();
    REQUIRE(core.Load(WriteRom(folder).string(), paths, {}));
    REQUIRE(core.GetCapabilities().has_light_gun);
    CHECK(core.AudioSampleRate() == 48000);

    // The square's colour once the gun has been held so
    const auto square = [&core](Common::AltCore::LightGunState gun, int frames = 6) {
        Common::AltCore::InputState input;
        input.gun = gun;
        core.SetInput(input);
        FrameOutput out;
        for (int i = 0; i < frames; i++) {
            core.RunFrame(out);
        }
        REQUIRE(out.primary.width == 256);
        REQUIRE(out.primary.height == 240);
        REQUIRE(out.primary.bgra);
        CHECK(out.audio_pcm.size() > 1000);
        return out.primary.pixels[120 * 256 + 128];
    };
    const auto at = [](int x, int y, bool trigger) {
        return Common::AltCore::LightGunState{true, (static_cast<float>(x) + 0.5f) / 256.0f,
                                              (static_cast<float>(y) + 0.5f) / 240.0f, trigger};
    };
    CHECK(square({}, 30) == kWhite);
    CHECK(square(at(128, 120, true)) == kRed);
    CHECK(square(at(128, 120, false)) == kWhite);
    CHECK(square(at(40, 120, true)) == kBlue);
    CHECK(square(at(97, 90, true)) == kRed);   // just inside the top left corner
    CHECK(square(at(94, 86, true)) == kBlue);  // just outside it
    CHECK(square(at(158, 150, true)) == kRed); // just inside the bottom right one
    CHECK(square({false, 0.5f, 0.5f, true}) == kBlue);

    std::vector<uint8_t> state;
    REQUIRE(core.SaveStateToMemory(state));
    CHECK(square(at(128, 120, true)) == kRed);
    REQUIRE(core.LoadStateFromMemory(state.data(), state.size()));
    CHECK(square({}) == kWhite);
    core.Reset();
    CHECK(square({}, 30) == kWhite);
}

TEST_CASE("SNES: a game file is found, named and known for its light gun", "[frame_cores][snes]") {
    const Folder folder;
    const auto rom = WriteSnesRom(folder, "SOME GAME").string();
    CHECK(DetectCoreKind(rom) == CoreKind::SNES);
    const auto info = ProbeRom(rom);
    REQUIRE(info);
    CHECK(info->kind == CoreKind::SNES);
    CHECK(Common::AltCore::IsAltKey(info->title_id));
    CHECK(DisplayTitle(*info, rom) == "Some Game");
    CHECK(SystemOf(*info) == GameSystem::SNES);
    CHECK(std::string(CoreFolder(info->kind)) == "snes");
    CHECK_FALSE(info->light_gun);
    for (const std::size_t header : {std::size_t{0x7FC0}, std::size_t{0xFFC0}}) {
        const auto gun = ProbeRom(WriteSnesRom(folder, "SUPER SCOPE 6", header).string());
        REQUIRE(gun);
        CHECK(gun->light_gun);
    }
}

TEST_CASE("SNES: the Super Scope latches where it points", "[frame_cores][snes]") {
    struct Game {
        const char* title;
        std::size_t header;
        int x, y; // what the game's own guess about the television needs
    };
    // The beam's counters are 10 and 1 past the pixel in Mesen
    const Game game = GENERATE(Game{"SUPER SCOPE 6", 0x7FC0, 0, 0}, Game{"T2 ARCADE", 0x7FC0, 27, -8},
                               Game{"X ZONE", 0x7FC0, 30, 0},
                               Game{"OPERATION THUNDERBOLT", 0xFFC0, -10, 1});
    CAPTURE(game.title);
    const Folder folder;
    NesCore core{CoreKind::SNES};
    CorePaths paths;
    paths.game_dir = (folder.path / "game").string();
    paths.bios_dir = folder.path.string();
    REQUIRE(core.Load(WriteSnesRom(folder, game.title, game.header).string(), paths, {}));
    REQUIRE(core.GetCapabilities().has_light_gun);

    const auto color = [&core](Common::AltCore::LightGunState gun, uint32_t buttons = 0,
                               int frames = 6) {
        Common::AltCore::InputState input;
        input.gun = gun;
        input.buttons = buttons;
        core.SetInput(input);
        FrameOutput out;
        for (int i = 0; i < frames; i++) {
            core.RunFrame(out);
        }
        REQUIRE(out.primary.width == 256);
        REQUIRE(out.primary.height == 224);
        CHECK(out.audio_pcm.size() > 1000);
        return out.primary.pixels[112 * 256 + 128];
    };
    const auto at = [](int x, int y, bool trigger) {
        return Common::AltCore::LightGunState{true, (static_cast<float>(x) + 0.5f) / 256.0f,
                                              (static_cast<float>(y) + 0.5f) / 224.0f, trigger};
    };
    constexpr uint32_t kBlack = 0xFF000000;
    const auto latched = [&](int x, int y) {
        const int h = (x + game.x + 10) & 0xFF;
        const int v = (y + game.y + 1) & 0x7F;
        const auto widen = [](uint32_t c) { return (c & 31) << 3 | (c & 31) >> 2; };
        const uint32_t c = static_cast<uint32_t>(h | v << 8);
        return kBlack | widen(c) << 16 | widen(c >> 5) << 8 | widen(c >> 10);
    };
    CHECK(color({}, 0, 30) == kBlack);
    for (const auto& [x, y] : {std::pair{128, 112}, {40, 60}, {200, 60}, {40, 180}, {220, 200}}) {
        CAPTURE(x, y);
        CHECK(color(at(x, y, true)) == latched(x, y));
        CHECK(color(at(x, y, false)) == kBlack);
        CHECK(color(at(x, y, false), Common::AltCore::BtnB) == latched(x, y)); // Cursor
    }
    CHECK(color({false, 0.5f, 0.5f, true}) == kBlack);
    CHECK(color({}, Common::AltCore::BtnX) == 0xFFFFFFFF);
    CHECK(color({}, Common::AltCore::BtnL) == 0xFFFFFFFF);
    CHECK(color({}, Common::AltCore::BtnR) == 0xFFFFFFFF);

    std::vector<uint8_t> state;
    REQUIRE(core.SaveStateToMemory(state));
    CHECK(color(at(128, 112, true)) == latched(128, 112));
    REQUIRE(core.LoadStateFromMemory(state.data(), state.size()));
    CHECK(color({}) == kBlack);
}

TEST_CASE("SNES: Lethal Enforcers has a Justifier", "[frame_cores][snes]") {
    const Folder folder;
    CorePaths paths;
    paths.game_dir = (folder.path / "game").string();
    const auto widen = [](uint32_t c) { return (c & 31) << 3 | (c & 31) >> 2; };
    const auto color = [&](uint32_t c) {
        return 0xFF000000 | widen(c) << 16 | widen(c >> 5) << 8 | widen(c >> 10);
    };
    // The picture's colour in `frames` frames in a row, once the input is through
    const auto run = [](NesCore& core, Common::AltCore::LightGunState gun, uint32_t buttons = 0) {
        Common::AltCore::InputState input;
        input.gun = gun;
        input.buttons = buttons;
        core.SetInput(input);
        FrameOutput out;
        std::vector<uint32_t> colors;
        for (int i = 0; i < 30; i++) {
            core.RunFrame(out);
            if (i >= 26) {
                colors.push_back(out.primary.pixels[112 * 256 + 128]);
            }
        }
        return colors;
    };
    const Common::AltCore::LightGunState aim{true, 100.5f / 256.0f, 60.5f / 224.0f, false};
    const Common::AltCore::LightGunState shot{true, 100.5f / 256.0f, 60.5f / 224.0f, true};
    {
        // It sees the beam without a shot, in every second frame: the others are the second gun's
        NesCore core{CoreKind::SNES};
        REQUIRE(core.Load(WriteSnesRom(folder, "LETHAL ENFORCERS").string(), paths, {}));
        CHECK(core.GetCapabilities().has_light_gun);
        CHECK(core.GetCapabilities().has_justifier);
        const uint32_t seen = color((100 + 10) | (60 + 1) << 8);
        for (const auto& gun : {aim, shot}) {
            const auto c = run(core, gun);
            CHECK(std::count(c.begin(), c.end(), seen) == 2);
            CHECK(std::count(c.begin(), c.end(), 0xFF000000) == 2);
            CHECK(c[0] == c[2]);
        }
        for (const uint32_t c : run(core, {false, 0.5f, 0.5f, true})) {
            CHECK(c == 0xFF000000);
        }
    }
    {
        // What it says: its signature (0E), then trigger, Start and whose turn it is
        NesCore core{CoreKind::SNES};
        REQUIRE(core.Load(WriteSnesRom(folder, "LETHAL ENFORCERS", 0x7FC0, kJustifier).string(),
                          paths, {}));
        const auto says = [&](uint32_t bits, Common::AltCore::LightGunState gun, uint32_t buttons) {
            const auto c = run(core, gun, buttons);
            CHECK(std::count(c.begin(), c.end(), color(0x0E00 | bits)) == 2);
            CHECK(std::count(c.begin(), c.end(), color(0x0E08 | bits)) == 2);
        };
        says(0, aim, 0);
        says(0x80, shot, 0);
        says(0x20, aim, Common::AltCore::BtnStart);
        says(0xA0, {false, 0.0f, 0.0f, true}, Common::AltCore::BtnStart);
    }
}

TEST_CASE("SNES: a game without the light gun has two pads", "[frame_cores][snes]") {
    const Folder folder;
    NesCore core{CoreKind::SNES};
    CorePaths paths;
    paths.game_dir = (folder.path / "game").string();
    REQUIRE(core.Load(WriteSnesRom(folder, "SOME GAME").string(), paths, {}));
    CHECK_FALSE(core.GetCapabilities().has_light_gun);
}
