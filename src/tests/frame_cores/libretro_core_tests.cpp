// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include <chrono>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "frame_cores/alt_core_host.h"
#include "frame_cores/libretro_core.h"
#include "frame_cores/rom_info.h"

#ifdef _WIN32
#define CORE_EXT ".dll"
#else
#define CORE_EXT ".so"
#endif

namespace {

namespace fs = std::filesystem;
using namespace FrameCores;
using namespace Common::AltCore;

struct Folder {
    fs::path path = fs::temp_directory_path() /
                    ("azaharvr_libretro_test_" +
                     std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Folder() {
        fs::create_directories(path);
    }
    ~Folder() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void Write(const fs::path& path, const std::string& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << bytes;
}

std::string At(std::size_t size, std::initializer_list<std::pair<std::size_t, std::string>> texts) {
    std::string bytes(size, '\0');
    for (const auto& [at, text] : texts) {
        bytes.replace(at, text.size(), text);
    }
    return bytes;
}

std::string Cartridge(const std::string& name = "SOME GAME") {
    return At(0x400, {{0x100, "SEGA GENESIS    "}, {0x150, name}});
}

/// A user data folder with the stand-in core in it.
CorePaths WithCore(const Folder& folder) {
    fs::create_directories(folder.path / "user" / "cores");
    fs::copy_file(FAKE_LIBRETRO_CORE,
                  folder.path / "user" / "cores" / "genesis_plus_gx_libretro" CORE_EXT,
                  fs::copy_options::overwrite_existing);
    CorePaths paths;
    paths.data_dir = (folder.path / "user").string();
    paths.bios_dir = (folder.path / "user" / "segacd").string();
    paths.game_dir = (folder.path / "user" / "game").string();
    return paths;
}

constexpr uint32_t kBlack = 0xFF000000, kWhite = 0xFFFFFFFF, kRed = 0xFFFF0000,
                   kGreen = 0xFF00FF00, kBlue = 0xFF0000FF;

} // namespace

TEST_CASE("Genesis and Sega CD: game files are known by what is in them", "[frame_cores][sega]") {
    const Folder folder;
    const auto file = [&folder](const std::string& name, const std::string& bytes) {
        Write(folder.path / name, bytes);
        return (folder.path / name).string();
    };
    const auto game = file("Blue Hedgehog (USA).md", Cartridge());
    CHECK(DetectCoreKind(game) == CoreKind::Genesis);
    const auto info = ProbeRom(game);
    REQUIRE(info);
    CHECK(SystemOf(*info) == GameSystem::Genesis);
    CHECK(DisplayTitle(*info, game) == "Blue Hedgehog");
    CHECK_FALSE(info->light_gun);
    CHECK(IsAltKey(info->title_id));

    const auto gun = ProbeRom(file("a.bin", Cartridge("T2 ; THE ARCADE GAME")));
    REQUIRE(gun);
    CHECK(gun->light_gun);

    // a text, and a file that only shares the extension
    CHECK(DetectCoreKind(file("README.md", "# Games")) == CoreKind::N3DS);
    CHECK(DetectCoreKind(file("boot.bin", std::string(0x400, 'x'))) == CoreKind::N3DS);
    CHECK(HasSegaExtension("README.md"));
    CHECK_FALSE(HasSegaExtension("game.3ds"));

    const auto iso = ProbeRom(
        file("disc.iso", At(0x1000, {{0, "SEGADISCSYSTEM  "}, {0x150, "SNATCHER"}})));
    REQUIRE(iso);
    CHECK(SystemOf(*iso) == GameSystem::SegaCD);
    CHECK(iso->light_gun);
    file("track 1.img", At(0x1000, {{16, "SEGADISCSYSTEM  "}}));
    CHECK(DetectCoreKind(file("raw.cue", "FILE \"track 1.img\" BINARY\n  TRACK 01 MODE1/2352\n")) ==
          CoreKind::SegaCD);
    CHECK(DetectCoreKind(file("other.cue", "FILE \"boot.bin\" BINARY\n")) == CoreKind::N3DS);
    CHECK(DetectCoreKind(file("none.cue", "nothing")) == CoreKind::N3DS);

    // CHD: the kind of its first metadata, here at 0x80
    const auto chd = [&](const char* name, const char* tag) {
        return file(name, At(0x100, {{0, "MComprHD"}, {15, "\x05"}, {55, "\x80"}, {0x80, tag}}));
    };
    const auto cd = chd("Mad Dog McCree (U).chd", "CHT2");
    CHECK(DetectCoreKind(cd) == CoreKind::SegaCD);
    CHECK(ProbeRom(cd)->light_gun);
    CHECK(DetectCoreKind(chd("area51.chd", "GDDD")) == CoreKind::N3DS);

    // the 32X, by header, extension or name
    CHECK_FALSE(info->needs_32x);
    CHECK_FALSE(ProbeRom(cd)->needs_32x);
    CHECK(ProbeRom(chd("Corpse Killer (USA) (32X CD).chd", "CHT2"))->needs_32x);
    CHECK(ProbeRom(file("x.bin", At(0x400, {{0x100, "SEGA 32X        "}})))->needs_32x);
    CHECK(ProbeRom(file("Some Game.32x", Cartridge()))->needs_32x);
    CHECK(std::string(LibretroSystemOf(CoreKind::SegaCD, true)->core_file) ==
          "picodrive_libretro" CORE_EXT);
    CHECK(std::string(LibretroSystemOf(CoreKind::SegaCD)->core_file) ==
          "genesis_plus_gx_libretro" CORE_EXT);
}

TEST_CASE("libretro core: what is missing is said", "[frame_cores][sega]") {
    const Folder folder;
    Write(folder.path / "g.md", Cartridge());
    const auto disc = folder.path / "card" / "roms" / "cd" / "g.iso";
    Write(disc, At(0x1000, {{0, "SEGADISCSYSTEM  "}}));
    CorePaths paths;
    paths.data_dir = (folder.path / "user").string();
    paths.bios_dir = (folder.path / "user" / "segacd").string();
    paths.game_dir = (folder.path / "user" / "game").string();

    LibretroCore none{CoreKind::Genesis};
    CHECK_FALSE(none.Load((folder.path / "g.md").string(), paths, {}));
    CHECK(none.LoadError().find("genesis_plus_gx_libretro" CORE_EXT) != std::string::npos);
    AltCoreHost host;
    CHECK_FALSE(host.Boot((folder.path / "g.md").string(), paths.data_dir, true, {}));
    CHECK(host.BootError() == none.LoadError());

    WithCore(folder);
    LibretroCore cd{CoreKind::SegaCD};
    CHECK_FALSE(cd.Load(disc.string(), paths, {}));
    CHECK(cd.LoadError().find("bios_CD_U.bin") != std::string::npos);
    // beside the roms folder, as on a card
    Write(folder.path / "card" / "bios" / "bios_CD_U.bin", "bios");
    CHECK(fs::path(FindBiosFolder(*LibretroSystemOf(CoreKind::SegaCD), paths.bios_dir, disc.string())) ==
          folder.path / "card" / "bios");
    CHECK(cd.Load(disc.string(), paths, {}));
    cd.Unload();

    Write(folder.path / "user" / "cores" / "genesis_plus_gx_libretro" CORE_EXT, "no program");
    CHECK_FALSE(none.Load((folder.path / "g.md").string(), paths, {}));
    CHECK(none.LoadError().find("could not be opened") != std::string::npos);
}

TEST_CASE("libretro core: picture, controls, light gun, states and saves",
          "[frame_cores][sega]") {
    const Folder folder;
    const CorePaths paths = WithCore(folder);
    const auto rom = (folder.path / "gun.md").string();
    Write(rom, Cartridge("MENACER"));
    std::vector<uint8_t> state;
    {
        LibretroCore core{CoreKind::Genesis};
        REQUIRE(core.Load(rom, paths, {}));
        CHECK(core.NominalFps() == 50.0);
        CHECK(core.AudioSampleRate() == 32000);
        CHECK(core.GetCapabilities().screens.top_aspect == 2.0f);
        CHECK_FALSE(core.GetCapabilities().has_light_gun);
        CHECK_FALSE(LibretroCore{CoreKind::Genesis}.Load(rom, paths, {})); // one at a time

        InputState input;
        input.buttons = BtnB | BtnStart;
        core.SetInput(input);
        FrameOutput out;
        core.RunFrame(out);
        REQUIRE(out.primary.width == 4);
        REQUIRE(out.primary.height == 2);
        CHECK(out.primary.bgra);
        CHECK(out.primary.pixels[0] == kRed);
        CHECK(out.primary.pixels[1] == kGreen);
        CHECK(out.primary.pixels[2] == kBlue);
        CHECK(out.primary.pixels[4] == kBlack);
        CHECK(out.audio_pcm.size() == 1280);
        CHECK(out.caps_changed); // it asked for the gun
        CHECK(core.GetCapabilities().has_light_gun);

        input = {};
        input.gun = {true, 0.9f, 0.9f, true};
        core.SetInput(input);
        core.RunFrame(out);
        CHECK(out.primary.pixels[7] == kWhite);
        CHECK_FALSE(out.caps_changed);
        CHECK(core.SaveStateToMemory(state));

        input.gun.on_screen = false;
        core.SetInput(input);
        core.RunFrame(out); // smaller from now on
        CHECK(out.primary.width == 2);
        CHECK(out.primary.pixels[3] == kBlack);
        CHECK(out.metrics_changed);
        CHECK(out.updated_metrics.top_aspect == 1.0f);

        CHECK(core.LoadStateFromMemory(state.data(), state.size()));
        CHECK_FALSE(core.LoadStateFromMemory(state.data(), 1));
        core.RunFrame(out);
        CHECK_FALSE(out.metrics_changed);
    }
    // the save: four frames ran, and the next start goes on from there
    const auto read = [&] {
        std::ifstream in(fs::path(paths.game_dir) / "gun.sav", std::ios::binary);
        uint32_t frames = 0;
        in.read(reinterpret_cast<char*>(&frames), sizeof(frames));
        return frames;
    };
    CHECK(read() == 4);
    LibretroCore again{CoreKind::Genesis};
    REQUIRE(again.Load(rom, paths, {}));
    FrameOutput out;
    again.RunFrame(out);
    again.FlushBatterySave();
    CHECK(read() == 5);
}

TEST_CASE("Arcade games: known by their zip's name, with the gun as the first player",
          "[frame_cores][sega]") {
    const Folder folder;
    const auto file = [&folder](const std::string& name, const std::string& bytes) {
        fs::create_directories((folder.path / name).parent_path());
        Write(folder.path / name, bytes);
        return (folder.path / name).string();
    };
    const auto rom = file("games/ptblank.zip", Cartridge("MENACER ARCADE"));
    const auto info = ProbeRom(rom);
    REQUIRE(info);
    CHECK(info->kind == CoreKind::Arcade);
    CHECK(SystemOf(*info) == GameSystem::Arcade);
    CHECK(DisplayTitle(*info, rom) == "Point Blank");
    CHECK(ArcadeCoverName("lethalen") == "Lethal Enforcers");
    CHECK(ArcadeCoverName("gunbulet") == "Point Blank"); // its name elsewhere
    CHECK(ArcadeCoverName("nosuch").empty());
    CHECK(info->light_gun);
    CHECK(IsAltKey(info->title_id));
    // Others only in a folder of arcade games
    const auto other = ProbeRom(file("MAME (Lightgun)/pacman.zip", "x"));
    REQUIRE(other);
    CHECK_FALSE(other->light_gun);
    CHECK(other->title_id != info->title_id);
    CHECK(DetectCoreKind(file("games/pacman.zip", "x")) == CoreKind::N3DS);
    CHECK(DetectCoreKind(file("mame/My Photos.zip", "x")) == CoreKind::N3DS);
    CHECK(DetectCoreKind(file("mame/neogeo.zip", "x")) == CoreKind::N3DS);
    // An arcade game's disc is no Sega CD game
    const std::string disc = At(0x100, {{0, "MComprHD"}, {15, "\x05"}, {55, "\x80"}, {0x80, "CHT2"}});
    file("mame/cryptklr.zip", "x");
    CHECK(DetectCoreKind(file("mame/cryptklr/420uaa04.chd", disc)) == CoreKind::N3DS);
    CHECK(DetectCoreKind(file("mame/420uaa04.chd", disc)) == CoreKind::SegaCD);

    CorePaths paths = WithCore(folder);
    fs::copy_file(folder.path / "user" / "cores" / "genesis_plus_gx_libretro" CORE_EXT,
                  folder.path / "user" / "cores" / "mame2003_plus_libretro" CORE_EXT);
    LibretroCore core{CoreKind::Arcade};
    REQUIRE(core.Load(rom, paths, {}));
    CHECK_FALSE(fs::exists(fs::path(paths.game_dir) / "ptblank.zip")); // not unpacked or copied
    InputState input;
    input.gun = {true, 0.9f, 0.9f, true};
    core.SetInput(input);
    FrameOutput out;
    core.RunFrame(out);
    CHECK(core.GetCapabilities().has_light_gun);
    CHECK(out.primary.pixels[7] == kWhite);
    CHECK_FALSE(core.GetCapabilities().has_gun_pedal);
    input = {};
    input.buttons = BtnB;
    core.SetInput(input);
    core.RunFrame(out);
    CHECK(out.primary.pixels[0] == kRed); // the pad's B too
    core.Unload();

    // Time Crisis: B is the pedal and not the pad's B, which MAME takes for a held gun trigger
    REQUIRE(core.Load(file("games/timecris.zip", Cartridge("MENACER ARCADE")), paths, {}));
    CHECK(core.GetCapabilities().has_gun_pedal);
    core.SetInput(input);
    core.RunFrame(out);
    CHECK(out.primary.pixels[0] == kBlack);
    CHECK(out.primary.pixels[4] == kBlue);
    core.Unload();

    CHECK_FALSE(core.Load(file("mame/area51.zip", Cartridge("INCOMPLETE")), paths, {}));
    CHECK(core.LoadError().find("Missing: one.bin, two.bin") != std::string::npos);
    CHECK(core.LoadError().find("extra.bin") == std::string::npos);
}

TEST_CASE("Arcade: a game with its own idea of the gun is told what it takes for the picture",
          "[frame_cores][sega]") {
    const GunAim same = ArcadeGunAim("area51");
    CHECK((same.u0 == 0.0f && same.u_scale == 1.0f && same.v0 == 0.0f && same.v_scale == 1.0f));
    // Zombie Raid's cursor, as measured from the gun's value
    const GunAim aim = ArcadeGunAim("zombraid");
    for (const float at : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const float x = 3.0f * 255.0f * (aim.u0 + aim.u_scale * at) - 192.0f;
        const float y = 2.5f * 255.0f * (aim.v0 + aim.v_scale * at) - 181.0f;
        CHECK(std::abs(x - 384.0f * at) < 5.0f);
        CHECK(std::abs(y - 240.0f * at) < 5.0f);
    }
    // Operation Wolf 3's sight, its x the other way round
    const GunAim wolf = ArcadeGunAim("opwolf3u");
    for (const float at : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const float x = 320.0f - 2.0f * (255.0f * (1.0f - wolf.u0 - wolf.u_scale * at) - 5.0f);
        const float y = 2.0f * (255.0f * (wolf.v0 + wolf.v_scale * at) - 5.0f);
        CHECK(std::abs(x - 320.0f * at) < 1.0f);
        CHECK(std::abs(y - 224.0f * at) < 1.0f);
    }
}

TEST_CASE("Arcade: Operation Wolf 3 starts with its guns calibrated", "[frame_cores][sega]") {
    const Folder folder;
    const std::string dir = folder.path.string();
    const fs::path file = folder.path / "mame2003-plus" / "nvram" / "opwolf3u.nv";
    CHECK_FALSE(WriteArcadeSettings(dir, "area51"));
    CHECK(fs::is_empty(folder.path));
    REQUIRE(WriteArcadeSettings(dir, "opwolf3u"));
    const auto read = [&file] {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const auto write = [&file](const std::string& data) {
        std::ofstream(file, std::ios::binary)
            .write(data.data(), static_cast<std::streamsize>(data.size()));
    };
    const std::string fresh = read();
    REQUIRE(fresh.size() == 0x4000);
    CHECK(fresh.substr(0, 14) == std::string("\xFF" "E\xFF" "A\xFF" "S\xFF" "T\xFF\0\xFF\x08\xFF\x05", 14));
    // Settings with a calibration stay, whatever it is
    std::string own = fresh;
    own[2 * 6 + 1] = 9;
    own[0x101] = 3;
    write(own);
    CHECK_FALSE(WriteArcadeSettings(dir, "opwolf3u"));
    CHECK(read() == own);
    // Those of a player who left the black screen have none
    for (std::size_t i = 6; i < 14; i++) {
        own[2 * i + 1] = 0;
    }
    write(own);
    CHECK(WriteArcadeSettings(dir, "opwolf3u"));
    CHECK(read() == fresh);
}

// With the real core and games: AZAHARFRAME_TEST_SEGA is a folder with cores/, bios/ and roms/.
// Lethal Enforcers' first gunman stands 40 to 48 % across and 30 to 42 % down.
TEST_CASE("Genesis Plus GX: shots land where the gun points", "[frame_cores][sega][real]") {
    const char* const root = std::getenv("AZAHARFRAME_TEST_SEGA");
    if (!root) {
        SKIP("AZAHARFRAME_TEST_SEGA is not set");
    }
    const Folder folder;
    const std::string data = (folder.path / "user").string();
    fs::create_directories(data);
    fs::create_directory_symlink(fs::path(root) / "cores", folder.path / "user" / "cores");
    int games = 0;
    for (const auto& entry : fs::directory_iterator(fs::path(root) / "roms")) {
        const std::string path = entry.path().string();
        INFO(path);
        const auto info = ProbeRom(path);
        REQUIRE(info);
        CHECK(info->light_gun);
        LibretroCore core{info->kind};
        CorePaths paths;
        paths.data_dir = data;
        paths.bios_dir = data + "/" + CoreFolder(info->kind);
        paths.game_dir = GameFolder(data, *info);
        const bool loaded = core.Load(path, paths, {});
        INFO(core.LoadError());
        REQUIRE(loaded);
        FrameOutput out;
        const auto run = [&](int frames, InputState input = {}) {
            core.SetInput(input);
            for (int i = 0; i < frames; i++) {
                core.RunFrame(out);
            }
        };
        InputState start;
        start.buttons = BtnStart;
        run(600);
        CHECK(core.GetCapabilities().has_light_gun);
        CHECK(out.primary.HasPicture());
        const bool lethal = path.find("Lethal Enforcers (USA).md") != std::string::npos;
        if (lethal) {
            for (const int wait : {120, 170, 860}) {
                run(6, start);
                run(wait);
            }
            const auto score = [&] {
                uint32_t sum = 0;
                for (uint32_t y = 3; y < 13; y++) {
                    for (uint32_t x = 12; x < 86; x++) {
                        sum = sum * 31 + out.primary.pixels[y * out.primary.stride_pixels + x];
                    }
                }
                return sum;
            };
            std::vector<uint8_t> state;
            REQUIRE(core.SaveStateToMemory(state));
            const uint32_t before = score();
            const auto hits = [&](float u, float v) {
                REQUIRE(core.LoadStateFromMemory(state.data(), state.size()));
                InputState aim;
                aim.gun = {true, u, v, false};
                run(10, aim);
                aim.gun.trigger = true;
                run(12, aim);
                run(20);
                return score() != before;
            };
            CHECK(hits(0.44f, 0.38f));
            CHECK_FALSE(hits(0.34f, 0.38f));
            CHECK_FALSE(hits(0.54f, 0.38f));
            CHECK_FALSE(hits(0.44f, 0.50f));
        }
        if (info->needs_32x && path.find("Corpse Killer") != std::string::npos) {
            // Its crosshair goes where a shot does: the white of its middle, on the airstrip
            core.Unload();
            REQUIRE(core.Load(path, paths, {}));
            for (const int wait : {600, 1200, 200, 4020}) {
                run(wait == 600 ? 600 : wait);
                if (wait != 4020) {
                    run(6, start);
                    run(20);
                }
            }
            const auto white = [&](float u, float v) {
                const auto& p = out.primary;
                for (int y = -2; y <= 2; y++) {
                    for (int x = -2; x <= 2; x++) {
                        const auto at =
                            static_cast<uint32_t>((v * p.height) + y) * p.stride_pixels +
                            static_cast<uint32_t>((u * p.width) + x);
                        if ((p.pixels[at] & 0xFF) >= 230) {
                            return true;
                        }
                    }
                }
                return false;
            };
            // It follows the gun without a shot, before the first one and after it
            InputState aim;
            const auto follows = [&](float u, float v) {
                CHECK_FALSE(white(u, v));
                aim.gun = {true, u, v, false};
                bool there = false; // not while the picture flashes red: the player was hit
                for (int i = 0; i < 120 && !there; i++) {
                    run(1, aim);
                    there = white(u, v);
                }
                CHECK(there);
            };
            follows(0.36f, 0.60f);
            aim.gun = {true, 0.62f, 0.32f, true};
            run(22, aim);
            aim.gun.trigger = false;
            run(4, aim);
            CHECK(white(0.62f, 0.32f));
            follows(0.44f, 0.66f);
        }
        if (path.find("ptblank.zip") != std::string::npos) {
            // Coin, start, then a shot at a course opens its stages; one at the ground does not
            InputState coin;
            coin.buttons = BtnSelect;
            run(300);
            run(6, coin);
            run(60);
            run(6, start);
            run(150);
            std::vector<uint8_t> state;
            REQUIRE(core.SaveStateToMemory(state));
            const auto after_shot = [&](float u, float v) {
                REQUIRE(core.LoadStateFromMemory(state.data(), state.size()));
                InputState aim;
                aim.gun = {true, u, v, false};
                run(10, aim);
                aim.gun.trigger = true;
                run(12, aim);
                aim.gun.trigger = false;
                run(90, aim);
                return std::vector<uint32_t>(
                    out.primary.pixels,
                    out.primary.pixels + out.primary.stride_pixels * out.primary.height);
            };
            const auto changed = [](const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
                std::size_t n = 0;
                for (std::size_t i = 0; i < a.size() && i < b.size(); i++) {
                    n += a[i] != b[i];
                }
                return static_cast<double>(n) / static_cast<double>(a.size());
            };
            const auto ground = after_shot(0.35f, 0.95f);
            CHECK(changed(ground, after_shot(0.65f, 0.95f)) < 0.05);
            CHECK(changed(ground, after_shot(0.50f, 0.45f)) > 0.20);
        }
        std::cout << "ran " << path << '\n';
        games++;
    }
    CHECK(games > 0);
}
