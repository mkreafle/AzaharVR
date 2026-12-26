// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#pragma once

#include <memory>
#include <string>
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
