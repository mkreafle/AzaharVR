// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>
#include <catch2/catch_test_macros.hpp>
#include <json.hpp>
#ifndef _WIN32
#include <filesystem>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#include "citra_qt/discord_ipc.h"

using namespace DiscordRPC;
using Common::AltCore::CoreKind;

TEST_CASE("discord: the lines of the status", "[citra_qt][discord]") {
    CHECK(StateLine(CoreKind::NES, true, true) == "NES light gun game in VR");
    CHECK(StateLine(CoreKind::N3DS, false, false) == "Nintendo 3DS game");
    CHECK(StateLine(CoreKind::Arcade, true, false) == "Arcade light gun game");

    CHECK(Shorten("Duck Hunt") == "Duck Hunt");
    CHECK(Shorten(std::string(128, 'a')).size() == 128);
    CHECK(Shorten(std::string(129, 'a')) == std::string(125, 'a') + "...");
    // never half a character: 'é' is two bytes, and the cut would come between them
    CHECK(Shorten("abcdef\xC3\xA9ghi", 10) == "abcdef...");
}

TEST_CASE("discord: its messages", "[citra_qt][discord]") {
    CHECK(Packed(Op::Frame, "{}") == std::string("\1\0\0\0\2\0\0\0{}", 10));

    auto message = nlohmann::json::parse(
        ActivityJson(Activity{"Duck \"Hunt\"", "NES game", 1700000000}, 42, 7));
    CHECK(message["cmd"] == "SET_ACTIVITY");
    CHECK(message["nonce"] == "7");
    CHECK(message["args"]["pid"] == 42);
    CHECK(message["args"]["activity"]["details"] == "Duck \"Hunt\"");
    CHECK(message["args"]["activity"]["timestamps"]["start"] == 1700000000);

    message = nlohmann::json::parse(ActivityJson(std::nullopt, 42, 8));
    CHECK_FALSE(message["args"].contains("activity"));

    // Discord refuses a line of one character, and a file's name may not be UTF-8
    message = nlohmann::json::parse(ActivityJson(Activity{"X", "bad \xFF byte", 1}, 42, 9));
    CHECK_FALSE(message["args"]["activity"].contains("details"));
    CHECK(message["args"]["activity"].contains("state"));
}

#ifndef _WIN32
namespace {

/// Discord's side of the socket.
struct FakeDiscord {
    explicit FakeDiscord(const std::string& place) {
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        REQUIRE(place.size() < sizeof(address.sun_path));
        place.copy(address.sun_path, place.size());
        door = socket(AF_UNIX, SOCK_STREAM, 0);
        REQUIRE(bind(door, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
        REQUIRE(listen(door, 1) == 0);
    }
    ~FakeDiscord() {
        close(door);
        close(line);
    }
    static bool Wait(int fd) {
        pollfd p{fd, POLLIN, 0};
        return poll(&p, 1, 10000) == 1;
    }
    void Accept() {
        REQUIRE(Wait(door));
        line = accept(door, nullptr, nullptr);
        REQUIRE(line >= 0);
    }
    std::string Bytes(std::size_t count) {
        std::string out;
        while (out.size() < count) {
            char c;
            if (!Wait(line) || read(line, &c, 1) != 1) {
                FAIL("the app said nothing");
            }
            out += c;
        }
        return out;
    }
    std::pair<Op, nlohmann::json> Hear() {
        const std::string head = Bytes(8);
        const auto length = static_cast<uint8_t>(head[4]) | static_cast<uint8_t>(head[5]) << 8;
        return {static_cast<Op>(head[0]), nlohmann::json::parse(Bytes(length))};
    }
    void Say(Op op, const std::string& json) {
        const std::string bytes = Packed(op, json);
        REQUIRE(write(line, bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size()));
    }
    int door = -1;
    int line = -1;
};

} // namespace

TEST_CASE("discord: a whole visit", "[citra_qt][discord]") {
    const auto folder = std::filesystem::temp_directory_path() /
                        ("azvr-discord-" + std::to_string(getpid()));
    std::filesystem::create_directories(folder);
    const std::string place = (folder / "ipc").string();
    {
        FakeDiscord discord{place};
        {
            Ipc ipc{"123", {(folder / "nobody").string(), place}};
            ipc.Set(Activity{"Duck Hunt", "NES light gun game in VR", 5});
            discord.Accept();
            auto [op, hello] = discord.Hear();
            CHECK(op == Op::Handshake);
            CHECK(hello["client_id"] == "123");

            // nothing before Discord has answered
            pollfd quiet{discord.line, POLLIN, 0};
            CHECK(poll(&quiet, 1, 300) == 0);
            discord.Say(Op::Frame, R"({"cmd":"DISPATCH","evt":"READY","data":{"v":1}})");
            auto [op2, first] = discord.Hear();
            CHECK(op2 == Op::Frame);
            CHECK(first["args"]["activity"]["details"] == "Duck Hunt");

            discord.Say(Op::Ping, R"({"n":1})");
            CHECK(discord.Hear().first == Op::Pong);

            ipc.Set(Activity{"Hogan's Alley", "NES light gun game in VR", 6});
            CHECK(discord.Hear().second["args"]["activity"]["details"] == "Hogan's Alley");
        }
        // the app closed: the status is cleared
        CHECK_FALSE(discord.Hear().second["args"].contains("activity"));
    }
    std::filesystem::remove_all(folder);
}

TEST_CASE("discord: closing the app does not wait for it", "[citra_qt][discord]") {
    const auto before = std::chrono::steady_clock::now();
    {
        Ipc ipc{"123", {"/nowhere/discord-ipc-0"}};
        ipc.Set(Activity{"Duck Hunt", "NES game", 5});
    }
    CHECK(std::chrono::steady_clock::now() - before < std::chrono::seconds{5});
}

TEST_CASE("discord: a Flatpak that takes Discord's place is found", "[citra_qt][discord]") {
    const auto folder = std::filesystem::temp_directory_path() /
                        ("azvr-discord-places-" + std::to_string(getpid()));
    const auto inside = folder / ".flatpak" / "org.equicord.equibop" / "xdg-run";
    std::filesystem::create_directories(inside);
    std::filesystem::create_directories(folder / ".flatpak" / "12345"); // not an app's
    const char* const was = std::getenv("XDG_RUNTIME_DIR");
    const std::string before = was ? was : "";
    setenv("XDG_RUNTIME_DIR", folder.c_str(), 1);
    const auto places = Places();
    was ? setenv("XDG_RUNTIME_DIR", before.c_str(), 1) : unsetenv("XDG_RUNTIME_DIR");
    const auto has = [&places](const std::filesystem::path& place) {
        return std::find(places.begin(), places.end(), place.string()) != places.end();
    };
    CHECK(places.front() == (folder / "discord-ipc-0").string()); // Discord's own first
    CHECK(has(inside / "discord-ipc-0"));
    CHECK_FALSE(has(folder / ".flatpak" / "12345" / "xdg-run" / "discord-ipc-0"));
    std::filesystem::remove_all(folder);
}
#endif
