// Copyright 2018-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv3 or any later version
// Refer to the LICENSE.txt file included.

#include <chrono>
#include <cstdlib>
#include <string>
#include "citra_qt/discord_impl.h"
#include "citra_qt/discord_ipc.h"
#include "common/logging/log.h"

// AzaharVR: the application at discord.com/developers whose name and picture ("logo") the status
// shows (CMake: AZAHARVR_DISCORD_APP_ID). Azahar's own is not used: this is not Azahar.
#ifndef AZAHARVR_DISCORD_APP_ID
#define AZAHARVR_DISCORD_APP_ID ""
#endif

namespace DiscordRPC {

DiscordImpl::DiscordImpl() {
    const char* test = std::getenv("AZAHARVR_DISCORD_APP_ID");
    std::string id = test && *test ? test : AZAHARVR_DISCORD_APP_ID;
    if (id.empty()) {
        LOG_INFO(Frontend, "Discord status: no application id in this build");
        return;
    }
    ipc = std::make_unique<Ipc>(std::move(id));
}

DiscordImpl::~DiscordImpl() = default;

void DiscordImpl::Update(const Playing& playing) {
    if (!ipc) {
        return;
    }
    if (playing.title != title) {
        title = playing.title;
        since = std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count();
    }
    if (title.empty()) {
        ipc->Set(std::nullopt);
        return;
    }
    ipc->Set(Activity{title, StateLine(playing.kind, playing.light_gun, playing.in_vr), since});
}

} // namespace DiscordRPC
