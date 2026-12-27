// Mesen2 behind mesen_core.h. Copyright 2026 AzaharFrame contributors. Licensed under GPLv3.

#include "pch.h"
#include "mesen_core.h"

#include "NES/BaseNesPpu.h"
#include "NES/GameDatabase.h"
#include "NES/NesConsole.h"
#include "NES/NesConstants.h"
#include "NES/NesDefaultVideoFilter.h"
#include "NES/NesTypes.h"
#include "SNES/SnesConsole.h"
#include "SNES/SnesPpu.h"
#include "Shared/Audio/SoundMixer.h"
#include "Shared/BaseControlManager.h"
#include "Shared/EmuSettings.h"
#include "Shared/Emulator.h"
#include "Shared/Interfaces/IAudioDevice.h"
#include "Shared/Interfaces/IKeyManager.h"
#include "Shared/Interfaces/INotificationListener.h"
#include "Shared/KeyManager.h"
#include "Shared/NotificationManager.h"
#include "Shared/SaveStateManager.h"
#include "Shared/Video/VideoDecoder.h"
#include "Shared/Video/VideoRenderer.h"
#include "Utilities/CRC32.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/VirtualFile.h"

#ifdef _WIN32 // a resource of mesen_core.dll
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace {
std::string_view NesDatabase() {
    static const std::string_view db = [] {
        HMODULE dll = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&mesen_load), &dll);
        const HRSRC found = FindResourceW(dll, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(10)); // RT_RCDATA
        const HGLOBAL data = found ? LoadResource(dll, found) : nullptr;
        return data ? std::string_view{static_cast<const char*>(LockResource(data)), SizeofResource(dll, found)}
                    : std::string_view{};
    }();
    return db;
}
} // namespace
#else
extern "C" const char mesen_nes_db[];
extern "C" const size_t mesen_nes_db_size;
namespace {
std::string_view NesDatabase() {
    return {mesen_nes_db, mesen_nes_db_size};
}
} // namespace
#endif

namespace {

constexpr uint32_t kSampleRate = 48000;
// Key codes: a MesenButton's bit number + 1, then the gun's two.
constexpr uint16_t kKeyTrigger = 20;
constexpr uint16_t kKeyAway = 21;
constexpr uint16_t kKeyCursor = 22;
constexpr uint16_t kKeyTurbo = 23;
constexpr uint16_t kKeyPause = 24;

// The NES's own colours (NesDefaultVideoFilter's 2C02 table)
constexpr uint32_t kPalette[64] = {
    0xFF666666, 0xFF002A88, 0xFF1412A7, 0xFF3B00A4, 0xFF5C007E, 0xFF6E0040, 0xFF6C0600, 0xFF561D00,
    0xFF333500, 0xFF0B4800, 0xFF005200, 0xFF004F08, 0xFF00404D, 0xFF000000, 0xFF000000, 0xFF000000,
    0xFFADADAD, 0xFF155FD9, 0xFF4240FF, 0xFF7527FE, 0xFFA01ACC, 0xFFB71E7B, 0xFFB53120, 0xFF994E00,
    0xFF6B6D00, 0xFF388700, 0xFF0C9300, 0xFF008F32, 0xFF007C8D, 0xFF000000, 0xFF000000, 0xFF000000,
    0xFFFFFEFF, 0xFF64B0FF, 0xFF9290FF, 0xFFC676FF, 0xFFF36AFF, 0xFFFE6ECC, 0xFFFE8170, 0xFFEA9E22,
    0xFFBCBE00, 0xFF88D800, 0xFF5CE430, 0xFF45E082, 0xFF48CDDE, 0xFF4F4F4F, 0xFF000000, 0xFF000000,
    0xFFFFFEFF, 0xFFC0DFFF, 0xFFD3D2FF, 0xFFE8C8FF, 0xFFFBC2FF, 0xFFFEC4EA, 0xFFFECCC5, 0xFFF7D8A5,
    0xFFE4E594, 0xFFCFEF96, 0xFFBDF4AB, 0xFFB3F3CC, 0xFFB5EBF2, 0xFFB8B8B8, 0xFF000000, 0xFF000000};

struct Keys final : IKeyManager {
    uint32_t buttons = 0;
    bool trigger = false;
    bool away = true;
    bool cursor = false;
    bool turbo = false;
    bool pause = false;

    void RefreshState() override {}
    void UpdateDevices() override {}
    bool IsMouseButtonPressed(MouseButton) override {
        return false;
    }
    bool IsKeyPressed(uint16_t key) override {
        if (key == kKeyTrigger) {
            return trigger;
        }
        if (key == kKeyAway) {
            return away;
        }
        if (key == kKeyCursor || key == kKeyTurbo || key == kKeyPause) {
            return key == kKeyCursor ? cursor : key == kKeyTurbo ? turbo : pause;
        }
        return key >= 1 && key <= 12 && (buttons & (1u << (key - 1))) != 0;
    }
    vector<uint16_t> GetPressedKeys() override {
        return {};
    }
    string GetKeyName(uint16_t) override {
        return "";
    }
    uint16_t GetKeyCode(string) override {
        return 0;
    }
    bool SetKeyState(uint16_t, bool) override {
        return false;
    }
    void ResetKeyState() override {}
    void SetDisabled(bool) override {}
};

struct Audio final : IAudioDevice {
    vector<int16_t> samples;

    void PlayBuffer(int16_t* data, uint32_t count, uint32_t, bool stereo) override {
        for (uint32_t i = 0; i < count; i++) {
            samples.push_back(data[stereo ? i * 2 : i]);
            samples.push_back(data[stereo ? i * 2 + 1 : i]);
        }
    }
    void Stop() override {}
    void Pause() override {}
    void ProcessEndOfFrame() override {}
    string GetAvailableDevices() override {
        return "";
    }
    void SetAudioDevice(string) override {}
    AudioStatistics GetStatistics() override {
        return {};
    }
};

struct Picture final : INotificationListener {
    vector<uint16_t> indices; // the SNES's: colours, red in the lowest five bits
    uint32_t width = NesConstants::ScreenWidth;
    uint32_t height = NesConstants::ScreenHeight;
    Emulator* snes = nullptr;
    bool fresh = false;

    void ProcessNotification(ConsoleNotificationType type, void* parameter) override {
        if (type != ConsoleNotificationType::PpuFrameDone) {
            return;
        }
        if (snes) {
            // 239 lines; without overscan the picture is the 224 from the eighth on
            auto* const console = static_cast<SnesConsole*>(snes->GetConsoleUnsafe());
            SnesPpu* const ppu = console->GetPpu();
            const uint32_t scale = ppu->IsHighResOutput() ? 2 : 1;
            const bool overscan = ppu->GetStateRef().OverscanMode;
            width = 256 * scale;
            height = (overscan ? 239 : 224) * scale;
            const uint16_t* const in = ppu->GetScreenBuffer() + (overscan ? 0 : 7) * scale * width;
            indices.assign(in, in + width * height);
            fresh = true;
        } else if (parameter) {
            const auto* in = static_cast<const uint16_t*>(parameter);
            indices.assign(in, in + width * height);
            fresh = true;
        }
    }
};

KeyMappingSet PadKeys() {
    KeyMappingSet set;
    KeyMapping& m = set.Mapping1;
    m.A = 1;
    m.B = 2;
    m.Select = 3;
    m.Start = 4;
    m.Right = 5;
    m.Left = 6;
    m.Up = 7;
    m.Down = 8;
    m.R = 9;
    m.L = 10;
    m.X = 11;
    m.Y = 12;
    return set;
}

KeyMappingSet GunKeys() {
    KeyMappingSet set;
    set.Mapping1.CustomKeys[0] = kKeyTrigger;
    set.Mapping1.CustomKeys[1] = kKeyAway;
    return set;
}

KeyMappingSet JustifierKeys() {
    KeyMappingSet set;
    set.Mapping1.CustomKeys[0] = kKeyTrigger;
    set.Mapping1.CustomKeys[1] = kKeyPause;
    return set;
}

KeyMappingSet ScopeKeys() {
    KeyMappingSet set;
    set.Mapping1.CustomKeys[0] = kKeyTrigger;
    set.Mapping1.CustomKeys[1] = kKeyCursor;
    set.Mapping1.CustomKeys[2] = kKeyTurbo;
    set.Mapping1.CustomKeys[3] = kKeyPause;
    return set;
}

// Super Mario Bros. + Duck Hunt (US, European; with World Class Track Meet, two versions): the
// database has them as multicarts, for which Mesen plugs in no gun. 8: Zapper.
constexpr std::string_view kComboCartridges =
    "D26EFD78,NesNtsc,NES-MHROM,NES-MH,,66,64,16,0,0,0,0,v,8,,0,,\n"
    "91B4B1D7,NesPal,NES-MHROM,NES-MHROM-05,,66,64,16,0,0,0,0,v,8,,0,,\n"
    "529B621F,NesNtsc,NES-SFROM,NES-SFROM-01,MMC1,1,128,64,0,0,0,0,h,8,,0,,\n"
    "60E63537,NesNtsc,NES-SFROM,NES-WH,MMC1,1,128,64,0,0,0,0,h,8,,0,,";

/// The Controller Type of the line for `crc` in a database's text, or -1.
int ControllerTypeOf(std::string_view db, uint32_t crc) {
    char key[16];
    snprintf(key, sizeof(key), "%08X,", crc);
    size_t at = db.compare(0, 9, key) == 0 ? 0 : db.find(string("\n") + key);
    if (at == std::string_view::npos) {
        return -1;
    }
    const size_t end = std::min(db.find('\n', at + 1), db.size());
    for (int field = 0; field < 13; field++) {
        at = db.find(',', at + 1);
        if (at == std::string_view::npos || at >= end) {
            return -1;
        }
    }
    return atoi(string(db.substr(at + 1, 4)).c_str());
}

void LoadDatabase() {
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        std::istringstream db{string(NesDatabase())};
        GameDatabase::LoadGameDb(db);
        std::istringstream guns{string(kComboCartridges)};
        GameDatabase::LoadGameDb(guns);
    }
}

} // namespace

struct MesenGame {
    Keys keys;
    Audio audio;
    std::shared_ptr<Picture> picture = std::make_shared<Picture>();
    unique_ptr<Emulator> emu;
    vector<uint32_t> pixels;
    uint32_t palette[512] = {};

    bool snes = false;
    int scope_x = 0; // added to the aim
    int scope_y = 0;

    NesConsole* Console() {
        return static_cast<NesConsole*>(emu->GetConsoleUnsafe());
    }
    bool HasGun() {
        return emu->HasControlDevice(ControllerType::NesZapper) ||
               emu->HasControlDevice(ControllerType::FamicomZapper) ||
               emu->HasControlDevice(ControllerType::SuperScope) ||
               emu->HasControlDevice(ControllerType::SnesJustifier);
    }
    ~MesenGame() {
        if (emu) {
            emu->Release(); // saves the battery
            emu.reset();
        }
        KeyManager::RegisterKeyManager(nullptr);
        KeyManager::SetSettings(nullptr);
    }
};

namespace {

/// A game of `type` with its first frame to come, or null. `configure` sets the console up.
template <typename Configure>
unique_ptr<MesenGame> Start(const void* rom, size_t size, const char* name, const char* save_dir,
                            const char* firmware_dir, ConsoleType type, Configure&& configure) {
    FolderUtilities::SetHomeFolder(save_dir);
    auto game = std::make_unique<MesenGame>();
    game->snes = type == ConsoleType::Snes;
    game->emu = std::make_unique<Emulator>();
    Emulator& emu = *game->emu;
    EmuSettings& settings = *emu.GetSettings();

    PreferencesConfig prefs;
    prefs.DisableOsd = true;
    prefs.DisableGameSelectionScreen = true;
    prefs.AutoSaveStateDelay = 0;
    prefs.RewindBufferSize = 0;
    prefs.SaveFolderOverride = save_dir;
    settings.SetPreferences(prefs);
    FolderUtilities::SetFolderOverrides(save_dir, "", "", firmware_dir);
    EmulationConfig speed;
    speed.EmulationSpeed = 0; // the caller paces the frames
    settings.SetEmulationConfig(speed);
    AudioConfig sound;
    sound.SampleRate = kSampleRate;
    sound.DisableDynamicSampleRate = true;
    settings.SetAudioConfig(sound);
    configure(settings);

    KeyManager::SetSettings(&settings);
    KeyManager::RegisterKeyManager(&game->keys);
    KeyManager::SetMousePixel(-1, -1);
    emu.Initialize(false);
    emu.GetSoundMixer()->RegisterAudioDevice(&game->audio);
    emu.GetNotificationManager()->RegisterNotificationListener(game->picture);

    if (!emu.LoadRom(VirtualFile(rom, size, name), VirtualFile(), false) ||
        emu.GetConsoleType() != type) {
        return nullptr;
    }
    if (game->snes) {
        game->picture->snes = &emu;
    }
    emu.GetVideoDecoder()->StopThread(); // StepFrame's pictures come from the PPU
    emu.GetVideoRenderer()->StopThread();
    return game;
}

/// Which gun, and what to add to the aim, by the name in the cartridge's header. Most Super Scope games have the
/// player shoot a bull's eye first and are right after that. These start with a guess of their own
/// about the television, measured as the distance of their crosshairs from the aim.
struct SnesGun {
    std::string_view name;
    int x = 0, y = 0;
    int fire_reads = 1; ///< frames a shot is reported for
    bool justifier = false; ///< Konami's gun in place of a Super Scope
};
constexpr SnesGun kSnesGuns[] = {
    {"T2 ARCADE", 27, -8},
    {"X ZONE", 30, 0},
    {"OPERATION THUNDERBOLT", -10, 1},
    // These two take a shot in the fifth frame in a row that has one
    {"BAZOOKA BLITZKRIEG", 0, 0, 5},
    {"SFC DESTRUCTIVE", 0, 0, 5},
    {"LETHAL ENFORCERS", 0, 0, 1, true},
};

SnesGun SnesGunOf(const void* rom, size_t size) {
    const std::string_view bytes{static_cast<const char*>(rom), size};
    const size_t copier = size % 1024 == 512 ? 512 : 0;
    for (const size_t at : {size_t{0x7FC0}, size_t{0xFFC0}}) {
        for (const SnesGun& gun : kSnesGuns) {
            if (size >= copier + at + 0x20 &&
                bytes.substr(copier + at, gun.name.size()) == gun.name) {
                return gun;
            }
        }
    }
    return {};
}

/// The SNES's 15 bits, red lowest, as 0xFFRRGGBB.
uint32_t SnesColor(uint16_t c) {
    const auto widen = [](uint32_t v) { return (v & 31) << 3 | (v & 31) >> 2; };
    return 0xFF000000 | widen(c) << 16 | widen(c >> 5) << 8 | widen(c >> 10);
}

} // namespace

extern "C" {

int mesen_rom_uses_light_gun(const void* rom, size_t size) {
    const auto* data = static_cast<const uint8_t*>(rom);
    if (!data || size <= 16 || memcmp(data, "NES\x1a", 4) != 0) {
        return 0;
    }
    const size_t start = 16 + ((data[6] & 4) != 0 ? 512 : 0); // a trainer
    if (size <= start) {
        return 0;
    }
    const uint32_t crc = CRC32::GetCRC(const_cast<uint8_t*>(data) + start, size - start);
    int type = ControllerTypeOf(kComboCartridges, crc);
    if (type < 0) {
        type = ControllerTypeOf(NesDatabase(), crc);
    }
    if (type < 0 && (data[7] & 0x0C) == 8) {
        type = data[15] & 0x3F; // NES 2.0 says it itself
    }
    return type == static_cast<int>(GameInputType::Zapper) ||
           type == static_cast<int>(GameInputType::VsZapper);
}

MesenGame* mesen_load(const void* rom, size_t size, const char* name, const char* save_dir) {
    // iNES and NES 2.0 only: Mesen would also take the other cores' games
    if (!rom || size < 16 || memcmp(rom, "NES\x1a", 4) != 0) {
        return nullptr;
    }
    try {
        LoadDatabase();
        NesConfig nes;
        nes.EnableHdPacks = false;
        nes.RamPowerOnState = RamState::AllZeros;
        std::copy(std::begin(kPalette), std::end(kPalette), nes.UserPalette);
        std::fill(std::begin(nes.ChannelVolumes), std::end(nes.ChannelVolumes), 100u);
        // Used as they are unless the game database names the game's own controllers. The gun is
        // in the second port, where a North American console has it.
        nes.Port1.Type = ControllerType::NesController;
        nes.Port2.Type = ControllerType::NesZapper;
        nes.Port1.Keys = PadKeys();
        nes.Port1.Keys.Mapping1.CustomKeys[0] = kKeyTrigger; // Vs. System: gun in the first
        nes.Port1.Keys.Mapping1.CustomKeys[1] = kKeyAway;
        nes.Port2.Keys = GunKeys(); // of a second controller these are no buttons
        nes.ExpPort.Keys = GunKeys();
        auto game = Start(rom, size, name, save_dir, "", ConsoleType::Nes,
                          [&nes](EmuSettings& settings) { settings.SetNesConfig(nes); });
        if (game) {
            NesDefaultVideoFilter::GetFullPalette(game->palette,
                                                  game->emu->GetSettings()->GetNesConfig(),
                                                  game->Console()->GetPpu()->GetPpuModel());
        }
        return game.release();
    } catch (const std::exception&) {
        return nullptr;
    }
}

MesenGame* mesen_load_snes(const void* rom, size_t size, const char* name, const char* save_dir,
                           const char* firmware_dir, int light_gun) {
    if (!rom || size < 0x8000) {
        return nullptr;
    }
    try {
        SnesConfig snes;
        snes.RamPowerOnState = RamState::AllZeros;
        snes.DisableFrameSkipping = true; // else a frame within 10 ms of the last has no picture
        snes.Port1.Type = ControllerType::SnesController;
        snes.Port1.Keys = PadKeys();
        const SnesGun gun = SnesGunOf(rom, size);
        snes.Port2.Type = !light_gun      ? ControllerType::SnesController
                          : gun.justifier ? ControllerType::SnesJustifier
                                          : ControllerType::SuperScope;
        if (light_gun) {
            snes.Port2.Keys = gun.justifier ? JustifierKeys() : ScopeKeys();
        }
        auto game = Start(rom, size, name, save_dir, firmware_dir, ConsoleType::Snes,
                          [&snes](EmuSettings& settings) { settings.SetSnesConfig(snes); });
        if (game) {
            game->scope_x = gun.x;
            game->scope_y = gun.y;
            KeyManager::ScopeFireReads = gun.fire_reads;
        }
        return game.release();
    } catch (const std::exception&) {
        return nullptr;
    }
}

void mesen_free(MesenGame* game) {
    delete game;
}

void mesen_reset(MesenGame* game) {
    game->emu->Reset();
}

int mesen_run_frame(MesenGame* game, const MesenInput* input, MesenFrame* out) {
    try {
        game->keys.buttons = input->buttons;
        game->keys.trigger = input->gun_trigger != 0;
        game->keys.away = !input->gun_on_screen;
        game->keys.cursor = input->gun_cursor != 0;
        game->keys.turbo = input->gun_turbo != 0;
        game->keys.pause = input->gun_pause != 0;
        // Line 1 is the SNES's first. Mesen's scope takes 3 off, for a mouse pointer's tip
        const int x = input->gun_x + game->scope_x;
        const int y = input->gun_y + game->scope_y + (game->snes ? 1 + 3 : 0);
        KeyManager::SetMousePixel(static_cast<int16_t>(input->gun_on_screen ? std::max(x, 0) : -1),
                                  static_cast<int16_t>(input->gun_on_screen ? std::max(y, 0) : -1));
        game->audio.samples.clear();
        game->picture->fresh = false;
        game->emu->StepFrame();
    } catch (const std::exception&) {
        return 0;
    }
    if (game->picture->fresh) {
        game->pixels.resize(game->picture->indices.size());
        for (size_t i = 0; i < game->pixels.size(); i++) {
            const uint16_t c = game->picture->indices[i];
            game->pixels[i] = game->snes ? SnesColor(c) : game->palette[c & 0x1FF];
        }
    }
    if (game->pixels.empty()) {
        game->pixels.assign(game->picture->width * game->picture->height, 0xFF000000);
    }
    *out = {game->pixels.data(), game->picture->width, game->picture->height,
            game->audio.samples.data(), game->audio.samples.size() / 2};
    return 1;
}

double mesen_fps(MesenGame* game) {
    return game->emu->GetFps();
}

uint32_t mesen_sample_rate(void) {
    return kSampleRate;
}

int mesen_has_light_gun(MesenGame* game) {
    return game->HasGun();
}

int mesen_has_justifier(MesenGame* game) {
    return game->emu->HasControlDevice(ControllerType::SnesJustifier);
}

void mesen_flush_save(MesenGame* game) {
    game->emu->GetConsoleUnsafe()->SaveBattery();
}

size_t mesen_save_state(MesenGame* game, void* out, size_t capacity) {
    try {
        std::ostringstream stream;
        game->emu->Serialize(stream, false, 0);
        const string state = stream.str();
        if (out && capacity >= state.size()) {
            memcpy(out, state.data(), state.size());
        }
        return state.size();
    } catch (const std::exception&) {
        return 0;
    }
}

int mesen_load_state(MesenGame* game, const void* data, size_t size) {
    try {
        std::istringstream stream(string(static_cast<const char*>(data), size));
        return game->emu->Deserialize(stream, SaveStateManager::FileFormatVersion, false,
                                      std::nullopt, false) == DeserializeResult::Success;
    } catch (const std::exception&) {
        return 0;
    }
}

} // extern "C"
