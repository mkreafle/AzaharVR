// Copyright 2026 AzaharFrame contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// A libretro core for libretro_core_tests.cpp. Its picture is 4 x 2 RGB565 pixels: white where the
// gun points with its trigger held, else (0, 0) red while pad B is held, (1, 0) green while the
// option came as asked, (2, 0) blue while Start is held on pad and gun. From the third frame on it
// is 2 x 2. The gun is in the second port, in the first for a game that says ARCADE. Its state and its save are the number of frames.

#include <cstring>
#include <string>
#include <libretro.h>

namespace {
retro_environment_t environment;
retro_video_refresh_t video;
retro_audio_sample_batch_t audio;
retro_input_state_t input;
unsigned frames;
unsigned save;
bool gun;
bool option;
unsigned gun_port;
} // namespace

extern "C" {
RETRO_API void retro_set_environment(retro_environment_t f) {
    environment = f;
    static const retro_variable variables[] = {{"fake_option", "An option; first|second"},
                                               {nullptr, nullptr}};
    environment(RETRO_ENVIRONMENT_SET_VARIABLES, const_cast<retro_variable*>(variables));
}
RETRO_API void retro_set_video_refresh(retro_video_refresh_t f) {
    video = f;
}
RETRO_API void retro_set_audio_sample(retro_audio_sample_t) {}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t f) {
    audio = f;
}
RETRO_API void retro_set_input_poll(retro_input_poll_t) {}
RETRO_API void retro_set_input_state(retro_input_state_t f) {
    input = f;
}
RETRO_API void retro_init() {}
RETRO_API void retro_deinit() {}
RETRO_API unsigned retro_api_version() {
    return RETRO_API_VERSION;
}
RETRO_API void retro_get_system_info(retro_system_info* info) {
    *info = {"Fake", "1", "md", false, false};
}
RETRO_API void retro_get_system_av_info(retro_system_av_info* info) {
    *info = {{4, 2, 4, 2, 2.0f}, {50.0, 32000.0}};
}
RETRO_API void retro_set_controller_port_device(unsigned, unsigned) {}
RETRO_API void retro_reset() {
    frames = 0;
}
RETRO_API bool retro_load_game(const retro_game_info* game) {
    if (!game->data || game->size < 0x200) {
        return false;
    }
    retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    retro_variable variable{"fake_option", nullptr};
    option = environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format) &&
             environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) &&
             std::strcmp(variable.value, "first") == 0;
    const std::string bytes(static_cast<const char*>(game->data), game->size);
    gun = bytes.find("MENACER") != std::string::npos;
    gun_port = bytes.find("ARCADE") != std::string::npos ? 0 : 1;
    if (bytes.find("INCOMPLETE") != std::string::npos) {
        retro_log_callback log{};
        environment(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log);
        log.log(RETRO_LOG_INFO, "[Fake] OPTIONAL extra.bin NOT FOUND\n");
        log.log(RETRO_LOG_ERROR, "[Fake] one.bin NOT FOUND\n");
        log.log(RETRO_LOG_ERROR, "[Fake] two.bin NOT FOUND\n");
        return false;
    }
    frames = save = 0;
    return true;
}
RETRO_API void retro_unload_game() {}
RETRO_API void retro_run() {
    ++frames;
    ++save;
    const auto pad = [](unsigned id) { return input(0, RETRO_DEVICE_JOYPAD, 0, id) != 0; };
    const auto aim = [](unsigned id) { return int{input(gun_port, RETRO_DEVICE_LIGHTGUN, 0, id)}; };
    const unsigned w = frames < 3 ? 4 : 2;
    unsigned short picture[2][8]{}; // lines are longer than the picture
    if (pad(RETRO_DEVICE_ID_JOYPAD_B)) {
        picture[0][0] = 0xF800;
    }
    if (option) {
        picture[0][1] = 0x07E0;
    }
    if (gun) {
        if (pad(RETRO_DEVICE_ID_JOYPAD_START) && aim(RETRO_DEVICE_ID_LIGHTGUN_START)) {
            picture[0][2] = 0x001F;
        }
        if (gun_port == 0 && aim(RETRO_DEVICE_ID_LIGHTGUN_AUX_A)) {
            picture[1][0] = 0x001F;
        }
        if (aim(RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && !aim(RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN)) {
            const int x = (aim(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X) + 32767) * int(w) / 65535;
            const int y = (aim(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y) + 32767) * 2 / 65535;
            picture[y][x] = 0xFFFF;
        }
    }
    if (frames == 3) {
        retro_game_geometry geometry{2, 2, 4, 2, 1.0f};
        environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
    }
    video(picture, w, 2, sizeof(picture[0]));
    static const short sound[2 * 640]{};
    audio(sound, 640);
}
RETRO_API size_t retro_serialize_size() {
    return sizeof(frames);
}
RETRO_API bool retro_serialize(void* data, size_t size) {
    std::memcpy(data, &frames, sizeof(frames));
    return size == sizeof(frames);
}
RETRO_API bool retro_unserialize(const void* data, size_t size) {
    if (size != sizeof(frames)) {
        return false;
    }
    std::memcpy(&frames, data, sizeof(frames));
    return true;
}
RETRO_API void* retro_get_memory_data(unsigned id) {
    return id == RETRO_MEMORY_SAVE_RAM ? &save : nullptr;
}
RETRO_API size_t retro_get_memory_size(unsigned id) {
    return id == RETRO_MEMORY_SAVE_RAM ? sizeof(save) : 0;
}
}
