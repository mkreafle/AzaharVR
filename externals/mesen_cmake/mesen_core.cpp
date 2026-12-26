// Mesen2 behind mesen_core.h. Copyright 2026 AzaharFrame contributors. Licensed under GPLv3.

#include "pch.h"
#include "mesen_core.h"

#include "NES/BaseNesPpu.h"
#include "NES/GameDatabase.h"
#include "NES/NesConsole.h"
#include "NES/NesConstants.h"
#include "NES/NesDefaultVideoFilter.h"
#include "NES/NesTypes.h"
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

extern "C" const char mesen_nes_db[];
extern "C" const size_t mesen_nes_db_size;

namespace {

constexpr uint32_t kSampleRate = 48000;
// Key codes: a MesenButton's bit number + 1, then the gun's two.
constexpr uint16_t kKeyTrigger = 20;
constexpr uint16_t kKeyAway = 21;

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
        return key >= 1 && key <= 8 && (buttons & (1u << (key - 1))) != 0;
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
    vector<uint16_t> indices;
    bool fresh = false;

    void ProcessNotification(ConsoleNotificationType type, void* parameter) override {
        if (type == ConsoleNotificationType::PpuFrameDone && parameter) {
            const auto* in = static_cast<const uint16_t*>(parameter);
            indices.assign(in, in + NesConstants::ScreenWidth * NesConstants::ScreenHeight);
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
    return set;
}

KeyMappingSet GunKeys() {
    KeyMappingSet set;
    set.Mapping1.CustomKeys[0] = kKeyTrigger;
    set.Mapping1.CustomKeys[1] = kKeyAway;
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
        std::istringstream db(string(mesen_nes_db, mesen_nes_db_size));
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

    NesConsole* Console() {
        return static_cast<NesConsole*>(emu->GetConsoleUnsafe());
    }
    bool HasGun() {
        return emu->HasControlDevice(ControllerType::NesZapper) ||
               emu->HasControlDevice(ControllerType::FamicomZapper);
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
        type = ControllerTypeOf({mesen_nes_db, mesen_nes_db_size}, crc);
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
        FolderUtilities::SetHomeFolder(save_dir);
        LoadDatabase();
        auto game = std::make_unique<MesenGame>();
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
        EmulationConfig speed;
        speed.EmulationSpeed = 0; // the caller paces the frames
        settings.SetEmulationConfig(speed);
        AudioConfig sound;
        sound.SampleRate = kSampleRate;
        sound.DisableDynamicSampleRate = true;
        settings.SetAudioConfig(sound);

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
        settings.SetNesConfig(nes);

        KeyManager::SetSettings(&settings);
        KeyManager::RegisterKeyManager(&game->keys);
        KeyManager::SetMousePixel(-1, -1);
        emu.Initialize(false);
        emu.GetSoundMixer()->RegisterAudioDevice(&game->audio);
        emu.GetNotificationManager()->RegisterNotificationListener(game->picture);

        if (!emu.LoadRom(VirtualFile(rom, size, name), VirtualFile(), false) ||
            emu.GetConsoleType() != ConsoleType::Nes) {
            return nullptr;
        }
        emu.GetVideoDecoder()->StopThread(); // StepFrame's pictures come from the PPU
        emu.GetVideoRenderer()->StopThread();
        NesDefaultVideoFilter::GetFullPalette(game->palette, settings.GetNesConfig(),
                                              game->Console()->GetPpu()->GetPpuModel());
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
        KeyManager::SetMousePixel(static_cast<int16_t>(input->gun_on_screen ? input->gun_x : -1),
                                  static_cast<int16_t>(input->gun_on_screen ? input->gun_y : -1));
        game->audio.samples.clear();
        game->picture->fresh = false;
        game->emu->StepFrame();
    } catch (const std::exception&) {
        return 0;
    }
    if (game->picture->fresh) {
        game->pixels.resize(game->picture->indices.size());
        for (size_t i = 0; i < game->pixels.size(); i++) {
            game->pixels[i] = game->palette[game->picture->indices[i] & 0x1FF];
        }
    }
    if (game->pixels.empty()) {
        game->pixels.assign(NesConstants::ScreenWidth * NesConstants::ScreenHeight, 0xFF000000);
    }
    *out = {game->pixels.data(), NesConstants::ScreenWidth, NesConstants::ScreenHeight,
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

void mesen_flush_save(MesenGame* game) {
    game->Console()->SaveBattery();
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
