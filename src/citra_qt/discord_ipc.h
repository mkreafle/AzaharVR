// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Talks to the Discord app on this computer (its local socket or pipe; nothing goes to the network
// from here) to show what is played in the player's status. Used in place of discord-rpc, which
// downloads a library as it configures and does not find Discord's Flatpak and Snap.

#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "common/alt_core_types.h"

namespace DiscordRPC {

struct Activity {
    std::string details; ///< the first line: the game
    std::string state;   ///< the second: its console, and whether it is in VR
    int64_t start = 0;   ///< seconds since 1970, for the time played
    bool operator==(const Activity&) const = default;
};

/// "NES light gun game in VR"
std::string StateLine(Common::AltCore::CoreKind kind, bool light_gun, bool in_vr);
/// At most `most` bytes, cut between two characters, with "..." where something is missing.
std::string Shorten(std::string_view text, std::size_t most = 128);

/// A message as Discord wants it: what it is, its length (both little endian), its JSON.
enum class Op : uint32_t { Handshake = 0, Frame = 1, Close = 2, Ping = 3, Pong = 4 };
std::string Packed(Op op, std::string_view json);
std::string HandshakeJson(std::string_view app_id);
/// None clears the status.
std::string ActivityJson(const std::optional<Activity>& activity, int64_t pid, uint64_t nonce);

/// Where Discord may listen now, in the order to try: Discord's own app, its Flatpak and Snap, and
/// other Flatpak apps that take its place (Equibop and Vesktop, which run on the Steam Frame).
std::vector<std::string> Places();

class Ipc {
public:
    /// Starts a thread that looks for Discord every 15 seconds until it is there.
    /// No places: Places(), asked again each time, as a Flatpak's folder comes with the app.
    explicit Ipc(std::string app_id, std::vector<std::string> places = {});
    ~Ipc(); ///< clears the status
    Ipc(const Ipc&) = delete;
    Ipc& operator=(const Ipc&) = delete;

    void Set(std::optional<Activity> activity);

private:
    class Pipe;
    void Run();
    bool Connect(Pipe& pipe);
    bool Listen(Pipe& pipe, std::string& got, bool& ready);

    const std::string app_id;
    const std::vector<std::string> places;
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<Activity> wanted; ///< under mutex, as the two below
    bool dirty = false;
    bool stop = false;
    std::thread thread;
};

} // namespace DiscordRPC
