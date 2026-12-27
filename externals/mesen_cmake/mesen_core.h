/* Mesen2 behind a small C interface (AzaharVR light guns): one game at a time, one frame per call,
 * no threads or files of its own beyond the game's save. Everything else of Mesen is hidden in the
 * library (CMakeLists.txt), so its many global names meet none of the other cores'.
 * Copyright 2026 AzaharFrame contributors. Licensed under GPLv3 (Mesen2's licence). */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef _WIN32
#define MESEN_API
#elif defined(MESEN_BUILD) /* mesen_core.dll */
#define MESEN_API __declspec(dllexport)
#else
#define MESEN_API __declspec(dllimport)
#endif

typedef struct MesenGame MesenGame;

enum MesenButton {
    MESEN_A = 1 << 0,
    MESEN_B = 1 << 1,
    MESEN_SELECT = 1 << 2,
    MESEN_START = 1 << 3,
    MESEN_RIGHT = 1 << 4,
    MESEN_LEFT = 1 << 5,
    MESEN_UP = 1 << 6,
    MESEN_DOWN = 1 << 7,
    MESEN_R = 1 << 8, /* the SNES's from here on */
    MESEN_L = 1 << 9,
    MESEN_X = 1 << 10,
    MESEN_Y = 1 << 11
};

typedef struct MesenInput {
    uint32_t buttons;  /* MesenButton */
    int gun_on_screen; /* 0: aimed away from the picture, which sees no light */
    int gun_x, gun_y;  /* the console's pixels, from the top left; the SNES's: 256 x 224 */
    int gun_trigger;
    int gun_cursor, gun_turbo, gun_pause; /* the Super Scope's other buttons; pause: also the
                                             Justifier's Start */
} MesenInput;

typedef struct MesenFrame {
    const uint32_t* pixels; /* 0xFFRRGGBB, until the next call */
    uint32_t width, height;
    const int16_t* audio; /* interleaved stereo, until the next call */
    size_t audio_frames;
} MesenFrame;

/* Loads an NES game (.nes, in memory). `name`: without a folder, names the save. `save_dir`: where
 * the save goes. Null when it is no NES game or one Mesen does not know. */
MESEN_API MesenGame* mesen_load(const void* rom, size_t size, const char* name, const char* save_dir);
/* The same for an SNES game (.sfc, .smc). `light_gun`: plug the game's in the second port (a Super
 * Scope, or a Justifier for the games made for that), else a second pad nobody holds. `firmware_dir`: where the files of the cartridges' own chips are (dsp1.rom...). */
MESEN_API MesenGame* mesen_load_snes(const void* rom, size_t size, const char* name, const char* save_dir,
                           const char* firmware_dir, int light_gun);
MESEN_API void mesen_free(MesenGame* game); /* writes the save */
/* Whether a whole .nes file is a game that uses the light gun, by the game database. Any thread. */
MESEN_API int mesen_rom_uses_light_gun(const void* rom, size_t size);
MESEN_API void mesen_reset(MesenGame* game);
MESEN_API int mesen_run_frame(MesenGame* game, const MesenInput* input, MesenFrame* out); /* 0: failed */
MESEN_API double mesen_fps(MesenGame* game);
MESEN_API uint32_t mesen_sample_rate(void);
MESEN_API int mesen_has_light_gun(MesenGame* game);
MESEN_API int mesen_has_justifier(MesenGame* game); /* the light gun is one */
MESEN_API void mesen_flush_save(MesenGame* game);
/* The state's size, or 0; `out` (null: only the size) gets it when `capacity` is enough. */
MESEN_API size_t mesen_save_state(MesenGame* game, void* out, size_t capacity);
MESEN_API int mesen_load_state(MesenGame* game, const void* data, size_t size);

#ifdef __cplusplus
}
#endif
