// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "frame_cores/core_backend.h"

namespace FrameCores {

/// Consoles whose emulator is a libretro core the player adds: a file of its own, opened when a
/// game starts, never part of a release (Genesis Plus GX and PicoDrive may not be sold, which the
/// GPL does not allow to ask for).
struct LibretroSystem {
    Common::AltCore::CoreKind kind;
    bool with_32x;
    const char* console;   ///< as messages name it
    const char* core_name; ///< the emulator, for messages
    const char* core_file; ///< in the "cores" folder
    std::vector<const char*> bios; ///< any one of them; none: it needs none
};
/// `needs_32x`: for a game made for the 32X. Null: not a console of this kind.
const LibretroSystem* LibretroSystemOf(Common::AltCore::CoreKind kind, bool needs_32x = false);

/// The folder of the cores: $AZAHARFRAME_CORES, else "cores" in the user data folder.
std::string LibretroCoreFolder(const std::string& data_dir);

/// The folder that has the console's BIOS: its own under the user data folder (`bios_dir`), else a
/// "bios" folder beside the game or any folder above it (roms and bios side by side on a card).
/// "" when there is none.
std::string FindBiosFolder(const LibretroSystem& system, const std::string& bios_dir,
                           const std::string& rom_path);

/// What to tell an arcade game for the gun to point at a place of the picture: u0 + u_scale * u
/// across, v0 + v_scale * v down (u and v 0 to 1).
struct GunAim {
    float u0 = 0.0f, u_scale = 1.0f;
    float v0 = 0.0f, v_scale = 1.0f;
};
/// By the zip's name. The picture itself, but for a cabinet whose guns were calibrated: MAME
/// 2003-Plus starts it with a calibration that isn't the picture's.
GunAim ArcadeGunAim(std::string_view name);

/// Operation Wolf 3 without settings of its own starts with a gun calibration that also waits for a
/// second player's shots, on a screen MAME 2003-Plus leaves black. So before its first start it gets
/// what the calibration writes, for ArcadeGunAim's gun. `name`: the zip's; others are left alone, and
/// so are settings with a calibration in them. Whether it wrote any.
bool WriteArcadeSettings(const std::string& save_dir, std::string_view name);

/// One game in a libretro core, one frame per RunFrame on the caller's thread. libretro's
/// callbacks say nothing of whom they are for, so there is one at a time.
class LibretroCore final : public CoreBackend {
public:
    explicit LibretroCore(Common::AltCore::CoreKind kind);
    ~LibretroCore() override;

    LibretroCore(const LibretroCore&) = delete;
    LibretroCore& operator=(const LibretroCore&) = delete;

    bool Load(const std::string& rom_path, const CorePaths& paths,
              const CoreBootOptions& opts) override;
    std::string LoadError() const override;
    void Unload() override;
    void Reset() override;

    void SetInput(const Common::AltCore::InputState& input) override;
    void RunFrame(FrameOutput& out) override;

    double NominalFps() const override;
    uint32_t AudioSampleRate() const override;
    Common::AltCore::Capabilities GetCapabilities() const override;

    bool SaveStateToMemory(std::vector<uint8_t>& out) override;
    bool LoadStateFromMemory(const uint8_t* data, std::size_t size) override;
    void FlushBatterySave() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace FrameCores
