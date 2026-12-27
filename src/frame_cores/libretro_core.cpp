// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#include "frame_cores/libretro_core.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef ERROR // common/logging has one
#else
#include <dlfcn.h>
#endif
#include <fmt/format.h>
#include <libretro.h>

#include "common/logging/log.h"
#include "frame_cores/rom_info.h"
#include "frame_cores/utf8_path.h"
#include "frame_cores/play_space_of.h"

namespace FrameCores {
namespace {

using Common::AltCore::CoreKind;
namespace fs = std::filesystem;

#ifdef _WIN32
#define CORE_FILE(name) name "_libretro.dll"
#else
#define CORE_FILE(name) name "_libretro.so"
#endif

const std::array<LibretroSystem, 5> kSystems{{
    {CoreKind::Genesis, false, "Genesis", "Genesis Plus GX", CORE_FILE("genesis_plus_gx"), {}},
    {CoreKind::SegaCD,
     false,
     "Sega CD",
     "Genesis Plus GX",
     CORE_FILE("genesis_plus_gx"),
     {"bios_CD_U.bin", "bios_CD_E.bin", "bios_CD_J.bin"}},
    // Genesis Plus GX has no 32X. PicoDrive's own releases have no light gun:
    // steam-frame/dev/build-cores.sh builds it with one
    {CoreKind::Genesis, true, "Sega 32X", "PicoDrive", CORE_FILE("picodrive"), {}},
    {CoreKind::SegaCD,
     true,
     "Sega CD 32X",
     "PicoDrive",
     CORE_FILE("picodrive"),
     {"bios_CD_U.bin", "bios_CD_E.bin", "bios_CD_J.bin"}},
    {CoreKind::Arcade, false, "Arcade", "MAME 2003-Plus", CORE_FILE("mame2003_plus"), {}},
}};

/// Answers that are not a core's own default.
const std::map<std::string, std::string, std::less<>> kOptions{
    {"genesis_plus_gx_gun_input", "lightgun"}, // else the gun is a touch screen
    {"genesis_plus_gx_gun_cursor", "disabled"},
    {"picodrive_input1", "6 button pad"},
    {"mame2003-plus_xy_device", "lightgun"}, // else a mouse
    {"mame2003-plus_crosshair_enabled", "disabled"}, // one it adds to every game: the laser is ours
    {"mame2003-plus_skip_disclaimer", "enabled"},
    {"mame2003-plus_skip_warnings", "enabled"},
};

// A core's file, opened with its symbols kept to itself.
#ifdef _WIN32
void* OpenCore(const std::string& path, std::string& why) {
    // Windows' own "Bad Image" box would wait for a click, unseen in VR: the reason is ours to say
    DWORD mode = 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &mode);
    // its own folder is searched for what it needs, as well as the system's
    const HMODULE module = LoadLibraryExW(FsPath(path).make_preferred().c_str(), nullptr,
                                          LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    const DWORD error = GetLastError();
    SetThreadErrorMode(mode, nullptr);
    if (!module) {
        why = error == ERROR_BAD_EXE_FORMAT ? "it is not a 64-bit Windows core"
                                            : fmt::format("Windows error {}", error);
    }
    return reinterpret_cast<void*>(module);
}
void* CoreSymbol(void* library, const char* name) {
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
}
void CloseCore(void* library) {
    FreeLibrary(static_cast<HMODULE>(library));
}
#else
void* OpenCore(const std::string& path, std::string& why) {
    void* const library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        const char* const text = dlerror();
        why = text ? text : "?";
    }
    return library;
}
void* CoreSymbol(void* library, const char* name) {
    return dlsym(library, name);
}
void CloseCore(void* library) {
    dlclose(library);
}
#endif

struct Functions {
    decltype(&::retro_set_environment) set_environment;
    decltype(&::retro_set_video_refresh) set_video_refresh;
    decltype(&::retro_set_audio_sample) set_audio_sample;
    decltype(&::retro_set_audio_sample_batch) set_audio_sample_batch;
    decltype(&::retro_set_input_poll) set_input_poll;
    decltype(&::retro_set_input_state) set_input_state;
    decltype(&::retro_init) init;
    decltype(&::retro_deinit) deinit;
    decltype(&::retro_api_version) api_version;
    decltype(&::retro_get_system_info) get_system_info;
    decltype(&::retro_get_system_av_info) get_system_av_info;
    decltype(&::retro_load_game) load_game;
    decltype(&::retro_unload_game) unload_game;
    decltype(&::retro_reset) reset;
    decltype(&::retro_run) run;
    decltype(&::retro_serialize_size) serialize_size;
    decltype(&::retro_serialize) serialize;
    decltype(&::retro_unserialize) unserialize;
    decltype(&::retro_get_memory_data) get_memory_data;
    decltype(&::retro_get_memory_size) get_memory_size;
};

/// The first files an arcade game's zip has not, as its emulator says while it starts one.
std::string missing_files;

/// "[MAME 2003+] gn1-spr0.bin NOT FOUND"
void NoteMissing(std::string_view line) {
    constexpr std::string_view kEnd = " NOT FOUND";
    if (!line.ends_with(kEnd) || line.find("OPTIONAL") != std::string_view::npos) {
        return;
    }
    line.remove_suffix(kEnd.size());
    if (std::count(missing_files.begin(), missing_files.end(), ',') >= 2) {
        return; // three say enough
    }
    missing_files += (missing_files.empty() ? "" : ", ") +
                     std::string(line.substr(line.rfind(' ') + 1));
}

void CoreLog(enum retro_log_level level, const char* format, ...) {
    std::array<char, 1024> text{};
    va_list args;
    va_start(args, format);
    std::vsnprintf(text.data(), text.size(), format, args);
    va_end(args);
    std::string_view line{text.data()};
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.remove_suffix(1);
    }
    if (line.empty()) {
        return;
    }
    NoteMissing(line);
    if (level >= RETRO_LOG_ERROR) {
        LOG_ERROR(Core, "libretro: {}", line);
    } else if (level == RETRO_LOG_WARN) {
        LOG_WARNING(Core, "libretro: {}", line);
    } else {
        LOG_DEBUG(Core, "libretro: {}", line);
    }
}

std::vector<char> ReadFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

/// Written beside it first, so that a save is never half of one.
bool WriteFile(const fs::path& path, const std::vector<char>& data) {
    fs::path temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!out.flush()) {
            return false;
        }
    }
    std::error_code ec;
    fs::rename(temp, path, ec);
    return !ec;
}

} // namespace

const LibretroSystem* LibretroSystemOf(CoreKind kind, bool needs_32x) {
    const auto it = std::find_if(kSystems.begin(), kSystems.end(),
                                 [&](const LibretroSystem& s) {
                                     return s.kind == kind && s.with_32x == needs_32x;
                                 });
    return it == kSystems.end() ? nullptr : &*it;
}

GunAim ArcadeGunAim(std::string_view name) {
    // Zombie Raid, measured: its cursor is at 3 * gun - 192 of 384 across and 2.5 * gun - 181 of
    // 240 down, with the gun from 0 to 255. So the picture is the middle of the gun's way, and
    // unchanged the cursor went twice as far as the laser.
    if (name == "zombraid") {
        return {0.2465f, 0.5007f, 0.2825f, 0.3750f};
    }
    // Operation Wolf 3, from its code: the shot is at 320 - 2 * (255 - gun - min) of 320 across and
    // 2 * (gun - min) of 224 down, min being WriteArcadeSettings' 5
    if (name == "opwolf3" || name == "opwolf3u") {
        return {1.0f - 165.0f / 255.0f, 160.0f / 255.0f, 5.0f / 255.0f, 112.0f / 255.0f};
    }
    return {};
}

bool WriteArcadeSettings(const std::string& save_dir, std::string_view name) {
    if (name != "opwolf3" && name != "opwolf3u") {
        return false;
    }
    // Its battery memory: 8 KB in the low bytes of 16 bit words. "EAST" says there are settings;
    // two bytes of switches as the factory has them; where the first and the second gun are at the
    // top right (x, y of each), then at the bottom left.
    constexpr std::size_t kSize = 0x4000;
    constexpr std::size_t kGuns = 6;
    constexpr std::array<unsigned char, 14> kSettings{'E', 'A', 'S', 'T', 0x00, 0x08, 5,
                                                      5,   5,   5,   162, 111,  162,  111};
    const fs::path file =
        FsPath(save_dir) / "mame2003-plus" / "nvram" / FsPath(std::string(name) + ".nv");
    const auto byte_at = [](std::size_t i) { return i * 2 + 1; };
    if (const std::vector<char> old = ReadFile(file); old.size() == kSize) {
        for (std::size_t i = kGuns; i < kSettings.size(); i++) {
            if (old[byte_at(i)] != 0) {
                return false;
            }
        }
    }
    std::vector<char> data(kSize, 0);
    for (std::size_t i = 0; i < kSize; i += 2) {
        data[i] = static_cast<char>(0xFF);
    }
    for (std::size_t i = 0; i < kSettings.size(); i++) {
        data[byte_at(i)] = static_cast<char>(kSettings[i]);
    }
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    return WriteFile(file, data);
}

std::string LibretroCoreFolder(const std::string& data_dir) {
    if (const char* own = std::getenv("AZAHARFRAME_CORES"); own && *own) {
        return own;
    }
    return FsUtf8(FsPath(data_dir) / "cores");
}

std::string FindBiosFolder(const LibretroSystem& system, const std::string& bios_dir,
                           const std::string& rom_path) {
    const auto has = [&system](const fs::path& folder) {
        return std::any_of(system.bios.begin(), system.bios.end(), [&folder](const char* name) {
            std::error_code ec;
            return fs::is_regular_file(folder / name, ec);
        });
    };
    if (has(FsPath(bios_dir))) {
        return bios_dir;
    }
    std::error_code ec;
    fs::path at = fs::absolute(FsPath(rom_path), ec).parent_path();
    while (!ec && !at.empty()) {
        if (has(at / "bios")) {
            return FsUtf8(at / "bios");
        }
        if (at == at.parent_path()) {
            break;
        }
        at = at.parent_path();
    }
    return {};
}

struct LibretroCore::Impl {
    explicit Impl(CoreKind kind)
        : system{LibretroSystemOf(kind)}, caps{Common::AltCore::Capabilities::ForSega(kind)} {}

    static Impl* current; ///< whom the callbacks are for

    const LibretroSystem* system;
    void* library = nullptr;
    Functions core{};
    bool started = false; ///< retro_init was called
    bool loaded = false;
    std::string error;
    std::string system_dir;
    std::string save_dir;
    fs::path save_file;
    std::vector<char> saved; ///< what save_file has
    uint32_t frames = 0;

    bool gun_game = false; ///< RomInfo::light_gun
    std::map<std::string, std::string, std::less<>> options; ///< the core's, at their defaults
    retro_pixel_format format = RETRO_PIXEL_FORMAT_0RGB1555;
    retro_system_av_info av{};
    unsigned rotation = 0; ///< quarter turns counterclockwise
    std::vector<uint32_t> picture;
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<int16_t> sound;
    Common::AltCore::InputState input{};
    Common::AltCore::Capabilities caps;
    bool gun_read = false; ///< the core asked for a light gun: the game has one
    GunAim gun_aim;        ///< the arcade game's own idea of where the gun points
    bool shut_down = false;

    static bool Environment(unsigned command, void* data) {
        return current && current->Answer(command, data);
    }
    static void Video(const void* pixels, unsigned w, unsigned h, std::size_t pitch) {
        if (current && pixels && w > 0 && h > 0) { // null: the last one again
            current->TakePicture(static_cast<const uint8_t*>(pixels), w, h, pitch);
        }
    }
    static void Sample(int16_t left, int16_t right) {
        if (current) {
            current->sound.push_back(left);
            current->sound.push_back(right);
        }
    }
    static std::size_t Samples(const int16_t* data, std::size_t count) {
        if (current && data) {
            current->sound.insert(current->sound.end(), data, data + count * 2);
        }
        return count;
    }
    static void Poll() {}
    static int16_t Input(unsigned port, unsigned device, unsigned /*index*/, unsigned id) {
        return current ? current->InputOf(port, device & RETRO_DEVICE_MASK, id) : int16_t{0};
    }

    bool Answer(unsigned command, void* data);
    void TakePicture(const uint8_t* pixels, uint32_t w, uint32_t h, std::size_t pitch);
    int16_t InputOf(unsigned port, unsigned device, unsigned id);
    bool OpenLibrary(const std::string& path);
    bool Fail(std::string why);
    void NoteShape(FrameOutput& out);
    void ReadSave();
    void WriteSave();
    void Close();
};

LibretroCore::Impl* LibretroCore::Impl::current = nullptr;

bool LibretroCore::Impl::Fail(std::string why) {
    LOG_ERROR(Core, "LibretroCore: {}", why);
    error = std::move(why);
    return false;
}

bool LibretroCore::Impl::Answer(unsigned command, void* data) {
    switch (command) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback*>(data)->log = &CoreLog;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        const auto wanted = *static_cast<const retro_pixel_format*>(data);
        if (wanted != RETRO_PIXEL_FORMAT_0RGB1555 && wanted != RETRO_PIXEL_FORMAT_RGB565 &&
            wanted != RETRO_PIXEL_FORMAT_XRGB8888) {
            return false;
        }
        format = wanted;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *static_cast<const char**>(data) = system_dir.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char**>(data) = save_dir.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *static_cast<bool*>(data) = true;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        *static_cast<unsigned*>(data) = 0; // then the core gives them by SET_VARIABLES
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        // "Description; default|another|..."
        for (auto* v = static_cast<const retro_variable*>(data); v && v->key; ++v) {
            const std::string_view text = v->value ? v->value : "";
            const std::size_t from = text.find("; ");
            if (from != std::string_view::npos) {
                const std::string_view values = text.substr(from + 2);
                options[v->key] = values.substr(0, values.find('|'));
            }
        }
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto* const v = static_cast<retro_variable*>(data);
        v->value = nullptr;
        if (!v->key) {
            return false;
        }
        if (gun_game && std::strcmp(v->key, "picodrive_input2") == 0) {
            v->value = "light gun"; // Genesis Plus GX knows the games itself
        } else if (const auto own = kOptions.find(v->key); own != kOptions.end()) {
            v->value = own->second.c_str();
        } else if (const auto it = options.find(v->key); it != options.end()) {
            v->value = it->second.c_str();
        }
        return v->value != nullptr;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool*>(data) = false;
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        av.geometry = *static_cast<const retro_game_geometry*>(data);
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        av = *static_cast<const retro_system_av_info*>(data);
        return true;
    case RETRO_ENVIRONMENT_SET_ROTATION:
        rotation = *static_cast<const unsigned*>(data) & 3u;
        return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE:
        LOG_INFO(Core, "libretro: {}", static_cast<const retro_message*>(data)->msg);
        return true;
    case RETRO_ENVIRONMENT_SHUTDOWN:
        shut_down = true;
        return true;
    default:
        return false;
    }
}

void LibretroCore::Impl::TakePicture(const uint8_t* pixels, uint32_t w, uint32_t h,
                                     std::size_t pitch) {
    const bool turned = (rotation & 1u) != 0;
    width = turned ? h : w;
    height = turned ? w : h;
    picture.resize(static_cast<std::size_t>(width) * height);
    const auto widen5 = [](uint32_t c) { return c << 3 | c >> 2; };
    const auto color = [&](const uint8_t* row, uint32_t x) -> uint32_t {
        if (format == RETRO_PIXEL_FORMAT_XRGB8888) {
            uint32_t c;
            std::memcpy(&c, row + x * 4u, 4);
            return c | 0xFF000000u;
        }
        uint16_t c;
        std::memcpy(&c, row + x * 2u, 2);
        const uint32_t b = widen5(c & 31u);
        if (format == RETRO_PIXEL_FORMAT_RGB565) {
            const uint32_t g = c >> 5 & 63u;
            return 0xFF000000u | widen5(c >> 11) << 16 | (g << 2 | g >> 4) << 8 | b;
        }
        return 0xFF000000u | widen5(c >> 10 & 31u) << 16 | widen5(c >> 5 & 31u) << 8 | b;
    };
    for (uint32_t y = 0; y < h; ++y) {
        const uint8_t* const row = pixels + y * pitch;
        if (rotation == 0) {
            uint32_t* const to = picture.data() + static_cast<std::size_t>(y) * width;
            for (uint32_t x = 0; x < w; ++x) {
                to[x] = color(row, x);
            }
            continue;
        }
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t to_x = rotation == 1 ? y : rotation == 2 ? w - 1 - x : h - 1 - y;
            const uint32_t to_y = rotation == 1 ? w - 1 - x : rotation == 2 ? h - 1 - y : x;
            picture[static_cast<std::size_t>(to_y) * width + to_x] = color(row, x);
        }
    }
}

int16_t LibretroCore::Impl::InputOf(unsigned port, unsigned device, unsigned id) {
    using namespace Common::AltCore;
    // ButtonBit of each RETRO_DEVICE_ID_JOYPAD_*, B first: both have the SNES's places
    static constexpr std::array<uint32_t, 12> kPad{BtnB,    BtnY,    BtnSelect, BtnStart,
                                                   BtnUp,   BtnDown, BtnLeft,   BtnRight,
                                                   BtnA,    BtnX,    BtnL,      BtnR};
    // MAME takes the pad's B for the gun's trigger as well. The pedal is AUX_A alone, or the trigger
    // counts as held while it is down and no shot fires
    const bool pad_b = !caps.has_gun_pedal;
    const auto down = [this](uint32_t bit) { return (input.buttons & bit) != 0; };
    if (device == RETRO_DEVICE_JOYPAD && port == 0 && (pad_b || id != RETRO_DEVICE_ID_JOYPAD_B)) {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
            int mask = 0;
            for (std::size_t i = 0; i < kPad.size(); ++i) {
                mask |= down(kPad[i]) && (pad_b || kPad[i] != BtnB) ? 1 << i : 0;
            }
            return static_cast<int16_t>(mask);
        }
        return id < kPad.size() && down(kPad[id]) ? 1 : 0;
    }
    if (device != RETRO_DEVICE_LIGHTGUN) {
        return 0;
    }
    gun_read = true;
    // A Genesis's gun is in its second port. A second gun nobody holds
    if (port != (caps.kind == CoreKind::Arcade ? 0u : 1u)) {
        return id == RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN ? 1 : 0;
    }
    const auto axis = [this](float share) -> int16_t {
        if (!input.gun.on_screen) {
            return 0;
        }
        const long at = std::lround(std::clamp(share, 0.0f, 1.0f) * 65534.0f) - 32767;
        // MAME 2003-Plus makes 128 steps of each half and takes step 0, the middle, for no gun:
        // the shot went to the edge
        constexpr long kStep = 256;
        if (caps.kind == CoreKind::Arcade && std::labs(at) < kStep) {
            return static_cast<int16_t>(at < 0 ? -kStep : kStep);
        }
        return static_cast<int16_t>(at);
    };
    switch (id) {
    case RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN:
        return input.gun.on_screen ? 0 : 1;
    case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X:
        return axis(gun_aim.u0 + gun_aim.u_scale * std::clamp(input.gun.u, 0.0f, 1.0f));
    case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y:
        return axis(gun_aim.v0 + gun_aim.v_scale * std::clamp(input.gun.v, 0.0f, 1.0f));
    case RETRO_DEVICE_ID_LIGHTGUN_TRIGGER:
        return input.gun.trigger ? 1 : 0;
    case RETRO_DEVICE_ID_LIGHTGUN_AUX_A:
        return down(BtnB) ? 1 : 0;
    case RETRO_DEVICE_ID_LIGHTGUN_AUX_B:
        return down(BtnA) ? 1 : 0;
    case RETRO_DEVICE_ID_LIGHTGUN_START:
        return down(BtnStart) ? 1 : 0;
    case RETRO_DEVICE_ID_LIGHTGUN_SELECT:
        return down(BtnSelect) ? 1 : 0;
    default:
        return 0;
    }
}

bool LibretroCore::Impl::OpenLibrary(const std::string& path) {
    std::string why;
    library = OpenCore(path, why);
    if (!library) {
        return Fail(fmt::format("{} could not be opened: {}", path, why));
    }
    bool all = true;
    const auto find = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(
            CoreSymbol(library, name));
        all = all && function;
    };
#define FIND(name) find(core.name, "retro_" #name)
    FIND(set_environment);
    FIND(set_video_refresh);
    FIND(set_audio_sample);
    FIND(set_audio_sample_batch);
    FIND(set_input_poll);
    FIND(set_input_state);
    FIND(init);
    FIND(deinit);
    FIND(api_version);
    FIND(get_system_info);
    FIND(get_system_av_info);
    FIND(load_game);
    FIND(unload_game);
    FIND(reset);
    FIND(run);
    FIND(serialize_size);
    FIND(serialize);
    FIND(unserialize);
    FIND(get_memory_data);
    FIND(get_memory_size);
#undef FIND
    if (!all || core.api_version() != RETRO_API_VERSION) {
        return Fail(fmt::format("{} is not a libretro core", path));
    }
    return true;
}

/// The picture's shape is the core's to say, and may change with the game's video mode.
void LibretroCore::Impl::NoteShape(FrameOutput& out) {
    auto screens = caps.screens;
    float aspect = av.geometry.aspect_ratio;
    if (!(aspect > 0.1f && aspect < 10.0f)) {
        aspect = av.geometry.base_height > 0 ? static_cast<float>(av.geometry.base_width) /
                                                   static_cast<float>(av.geometry.base_height)
                                             : 4.0f / 3.0f;
    }
    if (rotation & 1u) {
        aspect = 1.0f / aspect;
    }
    screens.top_aspect = aspect;
    screens.touch_width = std::max(width, 1u);
    screens.touch_height = std::max(height, 1u);
    if (screens != caps.screens) {
        caps.screens = screens;
        out.metrics_changed = true;
        out.updated_metrics = screens;
    }
}

void LibretroCore::Impl::ReadSave() {
    saved = ReadFile(save_file);
    char* const ram = static_cast<char*>(core.get_memory_data(RETRO_MEMORY_SAVE_RAM));
    const std::size_t size = core.get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (ram && size > 0 && !saved.empty()) {
        std::memcpy(ram, saved.data(), std::min(size, saved.size()));
    }
}

void LibretroCore::Impl::WriteSave() {
    if (!loaded || frames == 0) { // before the first frame it is what ReadSave put there
        return;
    }
    const char* const ram = static_cast<const char*>(core.get_memory_data(RETRO_MEMORY_SAVE_RAM));
    const std::size_t size = core.get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!ram || size == 0 || (size == saved.size() && std::memcmp(ram, saved.data(), size) == 0)) {
        return;
    }
    std::vector<char> now(ram, ram + size);
    if (WriteFile(save_file, now)) {
        saved = std::move(now);
    } else {
        LOG_ERROR(Core, "LibretroCore: {} not written", FsUtf8(save_file));
    }
}

void LibretroCore::Impl::Close() {
    if (loaded) {
        WriteSave();
        core.unload_game(); // a Sega CD's own memory is written here, into save_dir
        loaded = false;
    }
    if (started) {
        core.deinit();
        started = false;
    }
    if (library) {
        CloseCore(library); // its next game starts from nothing
        library = nullptr;
    }
    core = {};
    if (current == this) {
        current = nullptr;
    }
}

LibretroCore::LibretroCore(CoreKind kind) : impl(std::make_unique<Impl>(kind)) {}

LibretroCore::~LibretroCore() {
    Unload();
}

bool LibretroCore::Load(const std::string& rom_path, const CorePaths& paths,
                        const CoreBootOptions& /*opts*/) {
    Unload();
    auto& s = *impl;
    const auto kind = s.caps.kind;
    s.caps = Common::AltCore::Capabilities::ForSega(kind);
    s.caps.play_space = PlaySpaceOf(FsUtf8(FsPath(rom_path).stem()));
    s.caps.has_gun_pedal = kind == Common::AltCore::CoreKind::Arcade &&
                           HasGunPedal(FsUtf8(FsPath(rom_path).stem()));
    s.error.clear();
    missing_files.clear();
    s.options.clear();
    s.format = RETRO_PIXEL_FORMAT_0RGB1555;
    s.rotation = 0;
    s.frames = 0;
    s.width = s.height = 0;
    s.input = {};
    s.gun_read = s.shut_down = false;
    const auto info = ProbeRom(rom_path);
    s.gun_game = info && info->light_gun;
    s.gun_aim = kind == Common::AltCore::CoreKind::Arcade
                    ? ArcadeGunAim(FsUtf8(FsPath(rom_path).stem()))
                    : GunAim{};
    s.system = LibretroSystemOf(kind, info && info->needs_32x);
    if (!s.system) {
        return s.Fail("no libretro core is known for this console");
    }
    if (Impl::current) {
        return s.Fail("another game is still running");
    }

    std::error_code ec;
    const std::string folder = LibretroCoreFolder(paths.data_dir);
    fs::create_directories(FsPath(folder), ec); // so that there is a place to put it
    const std::string file = FsUtf8(FsPath(folder) / s.system->core_file);
    if (!fs::is_regular_file(FsPath(file), ec)) {
        return s.Fail(fmt::format("{} games need the {} core. Put {} in:\n{}", s.system->console,
                                  s.system->core_name, s.system->core_file, folder));
    }
    s.system_dir = paths.bios_dir;
    fs::create_directories(FsPath(paths.bios_dir), ec);
    if (!s.system->bios.empty()) {
        s.system_dir = FindBiosFolder(*s.system, paths.bios_dir, rom_path);
        if (s.system_dir.empty()) {
            std::string names;
            for (const char* name : s.system->bios) {
                names += (names.empty() ? "" : ", ") + std::string(name);
            }
            return s.Fail(fmt::format("{} games need a BIOS file ({}). Put it in:\n{}",
                                      s.system->console, names, paths.bios_dir));
        }
    }
    s.save_dir = paths.game_dir;
    fs::create_directories(FsPath(paths.game_dir), ec);
    s.save_file = FsPath(paths.game_dir) / FsPath(FsUtf8(FsPath(rom_path).stem()) + ".sav");

    if (kind == CoreKind::Arcade &&
        WriteArcadeSettings(s.save_dir, FsUtf8(FsPath(rom_path).stem()))) {
        LOG_INFO(Core, "LibretroCore: the game's first settings written, guns calibrated");
    }

    // A zipped cartridge: the core reads the game's file itself, so it gets one
    std::string game_path = rom_path;
    std::vector<uint8_t> rom;
    std::string inner;
    // (an arcade game is its zip)
    if (kind != CoreKind::Arcade &&
        (FsPath(rom_path).extension() == ".zip" || FsPath(rom_path).extension() == ".ZIP")) {
        if (!ExtractRomFromZip(rom_path, rom, &inner) || rom.empty()) {
            return s.Fail(fmt::format("{} could not be read", rom_path));
        }
        const fs::path unpacked = FsPath(paths.game_dir) / FsPath(inner).filename();
        if (!WriteFile(unpacked, {rom.begin(), rom.end()})) {
            return s.Fail(fmt::format("{} could not be written", FsUtf8(unpacked)));
        }
        game_path = FsUtf8(unpacked);
    }

    if (!s.OpenLibrary(file)) {
        s.Close();
        return false;
    }
    Impl::current = &s;
    s.core.set_environment(&Impl::Environment);
    s.core.set_video_refresh(&Impl::Video);
    s.core.set_audio_sample(&Impl::Sample);
    s.core.set_audio_sample_batch(&Impl::Samples);
    s.core.set_input_poll(&Impl::Poll);
    s.core.set_input_state(&Impl::Input);
    s.core.init();
    s.started = true;

    retro_system_info about{};
    s.core.get_system_info(&about);
    std::vector<char> bytes;
    if (!about.need_fullpath) {
        bytes = ReadFile(FsPath(game_path));
    }
    const retro_game_info game{game_path.c_str(), bytes.empty() ? nullptr : bytes.data(),
                               bytes.size(), nullptr};
    if (!s.core.load_game(&game)) {
        s.Close();
        std::string why = fmt::format("{} cannot run this game.", s.system->core_name);
        if (!missing_files.empty()) {
            why += "\nIts zip is of another version, or needs another zip beside it. Missing: " +
                   missing_files;
        }
        return s.Fail(why);
    }
    s.loaded = true;
    s.core.get_system_av_info(&s.av);
    s.ReadSave();
    FrameOutput unused;
    s.width = s.av.geometry.base_width;
    s.height = s.av.geometry.base_height;
    s.NoteShape(unused);
    LOG_INFO(Core, "LibretroCore: {} {} runs {} ({:.2f} Hz, {:.0f} Hz sound, BIOS folder {})",
             about.library_name ? about.library_name : "?",
             about.library_version ? about.library_version : "?", rom_path, s.av.timing.fps,
             s.av.timing.sample_rate, s.system_dir);
    return true;
}

std::string LibretroCore::LoadError() const {
    return impl->error;
}

void LibretroCore::Unload() {
    impl->Close();
}

void LibretroCore::Reset() {
    if (impl->loaded) {
        impl->core.reset();
    }
}

void LibretroCore::SetInput(const Common::AltCore::InputState& input) {
    impl->input = input;
}

void LibretroCore::RunFrame(FrameOutput& out) {
    auto& s = *impl;
    out.metrics_changed = false;
    out.caps_changed = false;
    out.audio_pcm.clear();
    if (!s.loaded || s.shut_down) {
        return;
    }
    s.sound.clear();
    s.core.run();
    ++s.frames;
    if (!s.picture.empty()) {
        out.primary.pixels = s.picture.data();
        out.primary.width = s.width;
        out.primary.height = s.height;
        out.primary.stride_pixels = s.width;
        out.primary.bgra = true; // 0xFFRRGGBB
    }
    s.NoteShape(out);
    if (s.gun_read && !s.caps.has_light_gun) {
        s.caps.has_light_gun = true;
        out.caps_changed = true;
        LOG_INFO(Core, "LibretroCore: the game has a light gun");
    }
    out.audio_pcm.assign(s.sound.begin(), s.sound.end());
    if (s.frames % 300 == 0) { // a headset may be switched off at any time
        s.WriteSave();
    }
}

double LibretroCore::NominalFps() const {
    return impl->av.timing.fps > 1.0 ? impl->av.timing.fps : 60.0;
}

uint32_t LibretroCore::AudioSampleRate() const {
    const double rate = impl->av.timing.sample_rate;
    return rate > 1000.0 ? static_cast<uint32_t>(std::lround(rate)) : 44100u;
}

Common::AltCore::Capabilities LibretroCore::GetCapabilities() const {
    return impl->caps;
}

bool LibretroCore::SaveStateToMemory(std::vector<uint8_t>& out) {
    out.clear();
    if (!impl->loaded) {
        return false;
    }
    out.resize(impl->core.serialize_size());
    return !out.empty() && impl->core.serialize(out.data(), out.size());
}

bool LibretroCore::LoadStateFromMemory(const uint8_t* data, std::size_t size) {
    return impl->loaded && data && size > 0 && impl->core.unserialize(data, size);
}

void LibretroCore::FlushBatterySave() {
    impl->WriteSave();
}

} // namespace FrameCores
