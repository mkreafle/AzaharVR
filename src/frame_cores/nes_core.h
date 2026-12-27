// Adapter for Mesen2 (SourMesen, GPLv3)
// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#pragma once

#include <memory>
#include <string>

#include "frame_cores/core_backend.h"

namespace FrameCores {

/// NES and SNES games, for their light guns (Zapper, Super Scope, Justifier): InputState::gun is where it
/// points. Mesen2 through
/// externals/mesen_cmake/mesen_core.h, one frame per RunFrame on the caller's thread.
class NesCore final : public CoreBackend {
public:
    explicit NesCore(Common::AltCore::CoreKind kind = Common::AltCore::CoreKind::NES);
    ~NesCore() override;

    NesCore(const NesCore&) = delete;
    NesCore& operator=(const NesCore&) = delete;

    bool Load(const std::string& rom_path, const CorePaths& paths,
              const CoreBootOptions& opts) override;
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
