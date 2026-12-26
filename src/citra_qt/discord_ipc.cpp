// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <utility>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif
#include <json.hpp>

#include "citra_qt/discord_ipc.h"
#include "common/logging/log.h"
#include "common/thread.h"

namespace DiscordRPC {

namespace {

using namespace std::chrono_literals;

constexpr std::size_t kHeader = 8;
constexpr uint32_t kLongest = 64 * 1024; // Discord's own limit for one message

const char* ConsoleName(Common::AltCore::CoreKind kind) {
    using Common::AltCore::CoreKind;
    switch (kind) {
    case CoreKind::GBA:
        return "Game Boy Advance";
    case CoreKind::GB:
        return "Game Boy";
    case CoreKind::NDS:
        return "Nintendo DS";
    case CoreKind::DSi:
        return "Nintendo DSi";
    case CoreKind::NES:
        return "NES";
    case CoreKind::SNES:
        return "SNES";
    case CoreKind::Genesis:
        return "Genesis";
    case CoreKind::SegaCD:
        return "Sega CD";
    case CoreKind::Arcade:
        return "Arcade";
    default:
        return "Nintendo 3DS";
    }
}

uint32_t Word(const std::string& bytes, std::size_t at) {
    uint32_t value = 0;
    for (int i = 3; i >= 0; i--) {
        value = value << 8 | static_cast<uint8_t>(bytes[at + i]);
    }
    return value;
}

int64_t ProcessId() {
#ifdef _WIN32
    return static_cast<int64_t>(GetCurrentProcessId());
#else
    return static_cast<int64_t>(getpid());
#endif
}

} // namespace

std::string StateLine(Common::AltCore::CoreKind kind, bool light_gun, bool in_vr) {
    std::string line = ConsoleName(kind);
    line += light_gun ? " light gun game" : " game";
    return in_vr ? line + " in VR" : line;
}

std::string Shorten(std::string_view text, std::size_t most) {
    if (text.size() <= most) {
        return std::string{text};
    }
    std::size_t end = most - 3;
    while (end > 0 && (static_cast<uint8_t>(text[end]) & 0xC0) == 0x80) {
        end--; // not in the middle of a character
    }
    return std::string{text.substr(0, end)} + "...";
}

std::string Packed(Op op, std::string_view json) {
    std::string out;
    for (const uint32_t word : {static_cast<uint32_t>(op), static_cast<uint32_t>(json.size())}) {
        for (int i = 0; i < 4; i++) {
            out += static_cast<char>(word >> (8 * i) & 0xFF);
        }
    }
    return out.append(json);
}

std::string HandshakeJson(std::string_view app_id) {
    return nlohmann::json{{"v", 1}, {"client_id", app_id}}.dump();
}

std::string ActivityJson(const std::optional<Activity>& activity, int64_t pid, uint64_t nonce) {
    nlohmann::json args{{"pid", pid}};
    if (activity) {
        nlohmann::json shown{{"timestamps", {{"start", activity->start}}},
                             {"assets", {{"large_image", "logo"}}}};
        // Discord refuses a line of fewer than two characters
        if (activity->details.size() >= 2) {
            shown["details"] = Shorten(activity->details);
        }
        if (activity->state.size() >= 2) {
            shown["state"] = Shorten(activity->state);
        }
        args["activity"] = std::move(shown);
    }
    const nlohmann::json message{
        {"cmd", "SET_ACTIVITY"}, {"args", std::move(args)}, {"nonce", std::to_string(nonce)}};
    // a file's name may hold bytes that are not UTF-8: replaced, not thrown over
    return message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::vector<std::string> Places() {
    std::vector<std::string> places;
#ifdef _WIN32
    for (int i = 0; i < 10; i++) {
        places.push_back("\\\\.\\pipe\\discord-ipc-" + std::to_string(i));
    }
#else
    std::vector<std::string> folders;
    for (const char* name : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"}) {
        const char* value = std::getenv(name);
        if (value && *value) {
            folders.emplace_back(value);
        }
    }
    folders.emplace_back("/tmp");
    const auto add = [&places](const std::string& folder) {
        for (int i = 0; i < 10; i++) {
            std::string place = folder + "/discord-ipc-" + std::to_string(i);
            if (std::find(places.begin(), places.end(), place) == places.end()) {
                places.push_back(std::move(place));
            }
        }
    };
    for (const std::string& folder : folders) {
        for (const char* within : {"", "/app/com.discordapp.Discord", "/snap.discord"}) {
            add(folder + within);
        }
        // what a Flatpak app puts in its own runtime folder, seen from outside
        std::error_code error;
        std::filesystem::directory_iterator app{folder + "/.flatpak", error};
        for (; !error && app != std::filesystem::directory_iterator{}; app.increment(error)) {
            const std::string inside = app->path().string() + "/xdg-run";
            std::error_code none;
            if (std::filesystem::is_directory(inside, none)) {
                add(inside);
            }
        }
    }
#endif
    return places;
}

/// The connection. Nothing here waits for Discord.
class Ipc::Pipe {
public:
    ~Pipe() {
        Close();
    }

#ifdef _WIN32
    bool Open(const std::string& place) {
        handle = CreateFileA(place.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                             0, nullptr);
        return IsOpen();
    }
    bool IsOpen() const {
        return handle != INVALID_HANDLE_VALUE;
    }
    void Close() {
        if (IsOpen()) {
            CloseHandle(handle);
        }
        handle = INVALID_HANDLE_VALUE;
    }
    bool Write(const std::string& bytes) {
        DWORD written = 0;
        return WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written,
                         nullptr) &&
               written == bytes.size();
    }
    /// Adds what has come. False: Discord has gone.
    bool Read(std::string& to) {
        DWORD there = 0;
        if (!PeekNamedPipe(handle, nullptr, 0, nullptr, &there, nullptr)) {
            return false;
        }
        if (there == 0) {
            return true;
        }
        std::string bytes(there, '\0');
        DWORD got = 0;
        if (!ReadFile(handle, bytes.data(), there, &got, nullptr)) {
            return false;
        }
        to.append(bytes, 0, got);
        return true;
    }

private:
    HANDLE handle = INVALID_HANDLE_VALUE;
#else
    bool Open(const std::string& place) {
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        if (place.size() >= sizeof(address.sun_path)) {
            return false;
        }
        std::memcpy(address.sun_path, place.c_str(), place.size() + 1);
        handle = socket(AF_UNIX, SOCK_STREAM, 0);
        if (!IsOpen()) {
            return false;
        }
        fcntl(handle, F_SETFD, FD_CLOEXEC);
        fcntl(handle, F_SETFL, O_NONBLOCK);
#ifdef SO_NOSIGPIPE
        const int on = 1;
        setsockopt(handle, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
        if (connect(handle, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
            Close();
        }
        return IsOpen();
    }
    bool IsOpen() const {
        return handle >= 0;
    }
    void Close() {
        if (IsOpen()) {
            close(handle);
        }
        handle = -1;
    }
    bool Write(const std::string& bytes) {
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        // a message is far smaller than a socket's buffer: a part sent means Discord has hung
        return send(handle, bytes.data(), bytes.size(), flags) ==
               static_cast<ssize_t>(bytes.size());
    }
    bool Read(std::string& to) {
        char bytes[4096];
        while (true) {
            const ssize_t got = recv(handle, bytes, sizeof(bytes), 0);
            if (got > 0) {
                to.append(bytes, static_cast<std::size_t>(got));
            } else if (got == 0) {
                return false;
            } else if (errno != EINTR) {
                return errno == EAGAIN || errno == EWOULDBLOCK;
            }
        }
    }

private:
    int handle = -1;
#endif
};

Ipc::Ipc(std::string app_id_, std::vector<std::string> places_)
    : app_id{std::move(app_id_)}, places{std::move(places_)}, thread{[this] { Run(); }} {}

Ipc::~Ipc() {
    {
        std::scoped_lock lock{mutex};
        stop = true;
    }
    changed.notify_all();
    thread.join();
}

void Ipc::Set(std::optional<Activity> activity) {
    {
        std::scoped_lock lock{mutex};
        if (activity == wanted) {
            return;
        }
        wanted = std::move(activity);
        dirty = true;
    }
    changed.notify_all();
}

bool Ipc::Connect(Pipe& pipe) {
    for (const std::string& place : places.empty() ? Places() : places) {
        if (pipe.Open(place)) {
            if (pipe.Write(Packed(Op::Handshake, HandshakeJson(app_id)))) {
                return true;
            }
            pipe.Close();
        }
    }
    return false;
}

/// Reads what Discord says and answers its pings. False: the connection is over.
bool Ipc::Listen(Pipe& pipe, std::string& got, bool& ready) {
    if (!pipe.Read(got)) {
        return false;
    }
    while (got.size() >= kHeader) {
        const auto op = static_cast<Op>(Word(got, 0));
        const uint32_t length = Word(got, 4);
        if (length > kLongest) {
            return false;
        }
        if (got.size() < kHeader + length) {
            break;
        }
        const std::string json = got.substr(kHeader, length);
        got.erase(0, kHeader + length);
        if (op == Op::Close) {
            LOG_WARNING(Frontend, "Discord closed the connection: {}", json);
            return false;
        }
        if (op == Op::Ping && !pipe.Write(Packed(Op::Pong, json))) {
            return false;
        }
        if (op != Op::Frame) {
            continue;
        }
        const auto message = nlohmann::json::parse(json, nullptr, false);
        const auto event = message.is_object() ? message.find("evt") : message.end();
        if (event == message.end()) {
            continue;
        }
        if (*event == "READY") {
            ready = true;
            LOG_INFO(Frontend, "Discord found: the status shows the game");
        } else if (*event == "ERROR") {
            LOG_WARNING(Frontend, "Discord did not take the status: {}", json);
        }
    }
    return true;
}

void Ipc::Run() {
    Common::SetCurrentThreadName("DiscordStatus");
    Pipe pipe;
    std::string got;
    bool ready = false; // it has answered the handshake: nothing is taken before
    uint64_t nonce = 0;
    std::unique_lock lock{mutex};
    while (!stop) {
        const bool wants = wanted.has_value();
        lock.unlock();
        // looked for only when there is something to show
        if (!pipe.IsOpen() && wants) {
            got.clear();
            ready = false;
            Connect(pipe);
        }
        const bool was_ready = ready;
        if (pipe.IsOpen() && !Listen(pipe, got, ready)) {
            pipe.Close();
        }
        lock.lock();
        if (ready && !was_ready) {
            dirty = true;
        }
        if (pipe.IsOpen() && ready && std::exchange(dirty, false)) {
            const std::string message = Packed(Op::Frame, ActivityJson(wanted, ProcessId(), ++nonce));
            lock.unlock();
            if (!pipe.Write(message)) {
                pipe.Close();
            }
            lock.lock();
        }
        if (pipe.IsOpen() && !ready) {
            changed.wait_for(lock, 100ms, [this] { return stop; });
        } else {
            const auto rest = pipe.IsOpen() ? 1s : 15s;
            changed.wait_for(lock, rest, [this] { return stop || dirty; });
        }
        if (!pipe.IsOpen()) {
            dirty = false; // a new connection sends it anyway
        }
    }
    lock.unlock();
    if (pipe.IsOpen() && ready) {
        pipe.Write(Packed(Op::Frame, ActivityJson(std::nullopt, ProcessId(), ++nonce)));
    }
}

} // namespace DiscordRPC
