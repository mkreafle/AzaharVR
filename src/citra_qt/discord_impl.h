// Copyright 2018-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#pragma once

#include <memory>
#include <string>

#include "citra_qt/discord.h"

namespace DiscordRPC {

class Ipc;

/// AzaharVR: over discord_ipc.h, not the discord-rpc library.
class DiscordImpl : public DiscordInterface {
public:
    DiscordImpl();
    ~DiscordImpl() override;

    void Update(const Playing& playing) override;

private:
    std::unique_ptr<Ipc> ipc; ///< none in a build without an application id
    std::string title;        ///< the one the time played counts from
    long long since = 0;
};

} // namespace DiscordRPC
