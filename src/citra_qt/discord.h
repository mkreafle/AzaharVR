// Copyright 2018-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#pragma once

#include <string>

#include "common/alt_core_types.h"

namespace DiscordRPC {

/// AzaharVR: what is played, on any console. No title: nothing is.
struct Playing {
    std::string title;
    Common::AltCore::CoreKind kind = Common::AltCore::CoreKind::N3DS;
    bool light_gun = false;
    bool in_vr = false;
};

class DiscordInterface {
public:
    virtual ~DiscordInterface() = default;

    virtual void Update(const Playing& playing) = 0;
};

class NullImpl : public DiscordInterface {
public:
    ~NullImpl() = default;

    void Update(const Playing&) override {}
};

} // namespace DiscordRPC
