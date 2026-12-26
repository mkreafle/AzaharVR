// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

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
