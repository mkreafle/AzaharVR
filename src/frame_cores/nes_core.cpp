// Adapter for Mesen2 (SourMesen, GPLv3)
// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include "frame_cores/nes_core.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include <mesen_core.h>

#include "common/logging/log.h"
#include "frame_cores/auto_fire.h"
#include "frame_cores/rom_info.h"
#include "frame_cores/utf8_path.h"

namespace FrameCores {
namespace {

// ButtonBit's first eight are MesenButton's
static_assert(static_cast<int>(MESEN_A) == static_cast<int>(Common::AltCore::BtnA) &&
              static_cast<int>(MESEN_SELECT) == static_cast<int>(Common::AltCore::BtnSelect) &&
              static_cast<int>(MESEN_RIGHT) == static_cast<int>(Common::AltCore::BtnRight) &&
              static_cast<int>(MESEN_DOWN) == static_cast<int>(Common::AltCore::BtnDown));
static_assert(static_cast<int>(MESEN_R) == static_cast<int>(Common::AltCore::BtnR) &&
              static_cast<int>(MESEN_Y) == static_cast<int>(Common::AltCore::BtnY));
constexpr uint32_t kNesButtons = 0xFF;
constexpr uint32_t kSnesButtons = 0xFFF;

bool IsZipPath(const std::string& path) {
    std::string ext = FsUtf8(FsPath(path).extension());
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".zip";
}

bool ReadRom(const std::string& path, std::vector<uint8_t>& out) {
    if (IsZipPath(path)) {
        return ExtractRomFromZip(path, out) && !out.empty();
    }
    std::ifstream in(FsPath(path), std::ios::binary);
    out.assign(std::istreambuf_iterator<char>(in), {});
    return !out.empty();
}

} // namespace

struct NesCore::Impl {
    explicit Impl(Common::AltCore::CoreKind kind)
        : snes{kind == Common::AltCore::CoreKind::SNES}, caps{Caps()} {}
    Common::AltCore::Capabilities Caps() const {
        return snes ? Common::AltCore::Capabilities::ForSNES()
                    : Common::AltCore::Capabilities::ForNES();
    }

    const bool snes;
    MesenGame* game = nullptr;
    Common::AltCore::InputState input{};
    Common::AltCore::Capabilities caps;
    AutoFire auto_fire;
};

/// By the file's name: Duck Hunt alone or on a cartridge with others ("Duck Hunt (World)",
/// "Super Mario Bros. + Duck Hunt", "duck_hunt").
static Common::AltCore::PlaySpace PlaySpaceOf(const std::string& name) {
    std::string letters;
    for (const char c : name) {
        if (c >= 'A' && c <= 'Z') {
            letters += static_cast<char>(c - 'A' + 'a');
        } else if (c >= 'a' && c <= 'z') {
            letters += c;
        }
    }
    return letters.find("duckhunt") != std::string::npos ? Common::AltCore::PlaySpace::DuckHunt
                                                         : Common::AltCore::PlaySpace::None;
}

NesCore::NesCore(Common::AltCore::CoreKind kind) : impl(std::make_unique<Impl>(kind)) {}

NesCore::~NesCore() {
    Unload();
}

bool NesCore::Load(const std::string& rom_path, const CorePaths& paths,
                   const CoreBootOptions& /*opts*/) {
    Unload();
    std::vector<uint8_t> rom;
    if (!ReadRom(rom_path, rom)) {
        LOG_ERROR(Core, "NesCore: cannot read {}", rom_path);
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(FsPath(paths.game_dir), ec);
    const std::string name = FsUtf8(FsPath(rom_path).stem()) + (impl->snes ? ".sfc" : ".nes");
    if (impl->snes) {
        const auto info = ProbeRom(rom_path);
        impl->game = mesen_load_snes(rom.data(), rom.size(), name.c_str(), paths.game_dir.c_str(),
                                     paths.bios_dir.c_str(), info && info->light_gun);
    } else {
        impl->game = mesen_load(rom.data(), rom.size(), name.c_str(), paths.game_dir.c_str());
    }
    if (!impl->game) {
        LOG_ERROR(Core, "NesCore: Mesen2 cannot run {}", rom_path);
        return false;
    }
    impl->input = {};
    impl->auto_fire = {};
    impl->caps = impl->Caps();
    impl->caps.has_light_gun = mesen_has_light_gun(impl->game) != 0;
    impl->caps.play_space = impl->snes ? Common::AltCore::PlaySpace::None
                                       : PlaySpaceOf(FsUtf8(FsPath(rom_path).stem()));
    LOG_INFO(Core, "NesCore: loaded {} ({:.2f} Hz, light gun: {})", rom_path,
             mesen_fps(impl->game), impl->caps.has_light_gun ? "yes" : "no");
    return true;
}

void NesCore::Unload() {
    if (impl->game) {
        mesen_free(impl->game);
        impl->game = nullptr;
    }
}

void NesCore::Reset() {
    if (impl->game) {
        mesen_reset(impl->game);
    }
}

void NesCore::SetInput(const Common::AltCore::InputState& input) {
    impl->input = input;
}

void NesCore::RunFrame(FrameOutput& out) {
    if (!impl->game) {
        return;
    }
    const auto& screens = impl->caps.screens;
    const auto& gun = impl->input.gun;
    const auto pixel = [](float share, uint32_t size) {
        return std::clamp(static_cast<int>(share * static_cast<float>(size)), 0,
                          static_cast<int>(size) - 1);
    };
    MesenInput in{};
    if (impl->snes) {
        using namespace Common::AltCore;
        const uint32_t held = impl->input.buttons;
        in.buttons = held & kSnesButtons;
        in.gun_cursor = (held & (BtnA | BtnB)) != 0;
        in.gun_turbo = (held & BtnX) != 0;
        in.gun_pause = (held & BtnStart) != 0;
    } else {
        in.buttons = impl->auto_fire.Frame(impl->input.buttons) & kNesButtons;
    }
    in.gun_on_screen = gun.on_screen;
    in.gun_x = pixel(gun.u, screens.touch_width);
    in.gun_y = pixel(gun.v, screens.touch_height);
    in.gun_trigger = gun.trigger;
    MesenFrame frame{};
    if (!mesen_run_frame(impl->game, &in, &frame)) {
        LOG_ERROR(Core, "NesCore: a frame failed");
        return;
    }
    out.primary.pixels = frame.pixels;
    out.primary.width = frame.width;
    out.primary.height = frame.height;
    out.primary.stride_pixels = frame.width;
    out.primary.bgra = true; // 0xFFRRGGBB
    out.audio_pcm.assign(frame.audio, frame.audio + frame.audio_frames * 2);
}

double NesCore::NominalFps() const {
    return impl->game ? mesen_fps(impl->game) : 60.0988;
}

uint32_t NesCore::AudioSampleRate() const {
    return mesen_sample_rate();
}

Common::AltCore::Capabilities NesCore::GetCapabilities() const {
    return impl->caps;
}

bool NesCore::SaveStateToMemory(std::vector<uint8_t>& out) {
    out.clear();
    if (!impl->game) {
        return false;
    }
    out.resize(mesen_save_state(impl->game, nullptr, 0));
    return !out.empty() && mesen_save_state(impl->game, out.data(), out.size()) == out.size();
}

bool NesCore::LoadStateFromMemory(const uint8_t* data, std::size_t size) {
    return impl->game && data && size > 0 && mesen_load_state(impl->game, data, size) != 0;
}

void NesCore::FlushBatterySave() {
    if (impl->game) {
        mesen_flush_save(impl->game);
    }
}

} // namespace FrameCores
