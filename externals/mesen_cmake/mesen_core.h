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

typedef struct MesenGame MesenGame;

enum MesenButton {
    MESEN_A = 1 << 0,
    MESEN_B = 1 << 1,
    MESEN_SELECT = 1 << 2,
    MESEN_START = 1 << 3,
    MESEN_RIGHT = 1 << 4,
    MESEN_LEFT = 1 << 5,
    MESEN_UP = 1 << 6,
    MESEN_DOWN = 1 << 7
};

typedef struct MesenInput {
    uint32_t buttons;  /* MesenButton */
    int gun_on_screen; /* 0: aimed away from the picture, which sees no light */
    int gun_x, gun_y;  /* the console's pixels, from the top left */
    int gun_trigger;
} MesenInput;

typedef struct MesenFrame {
    const uint32_t* pixels; /* 0xFFRRGGBB, until the next call */
    uint32_t width, height;
    const int16_t* audio; /* interleaved stereo, until the next call */
    size_t audio_frames;
} MesenFrame;

/* Loads an NES game (.nes, in memory). `name`: without a folder, names the save. `save_dir`: where
 * the save goes. Null when it is no NES game or one Mesen does not know. */
MesenGame* mesen_load(const void* rom, size_t size, const char* name, const char* save_dir);
void mesen_free(MesenGame* game); /* writes the save */
/* Whether a whole .nes file is a game that uses the light gun, by the game database. Any thread. */
int mesen_rom_uses_light_gun(const void* rom, size_t size);
void mesen_reset(MesenGame* game);
int mesen_run_frame(MesenGame* game, const MesenInput* input, MesenFrame* out); /* 0: failed */
double mesen_fps(MesenGame* game);
uint32_t mesen_sample_rate(void);
int mesen_has_light_gun(MesenGame* game);
void mesen_flush_save(MesenGame* game);
/* The state's size, or 0; `out` (null: only the size) gets it when `capacity` is enough. */
size_t mesen_save_state(MesenGame* game, void* out, size_t capacity);
int mesen_load_state(MesenGame* game, const void* data, size_t size);

#ifdef __cplusplus
}
#endif
