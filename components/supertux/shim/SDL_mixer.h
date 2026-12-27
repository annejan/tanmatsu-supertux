// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The part of SDL_mixer that SuperTux uses (port/sx_mixer.c).

#pragma once
#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Mix_Chunk Mix_Chunk;
typedef struct Mix_Music Mix_Music;

#define AUDIO_S16 0x8010

int  Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize);
void Mix_CloseAudio(void);
int  Mix_AllocateChannels(int count);
int  Mix_ReserveChannels(int count);
int  Mix_SetPanning(int channel, Uint8 left, Uint8 right);
#define Mix_UnregisterAllEffects(channel) ((void)(channel))

Mix_Chunk* Mix_LoadWAV(const char* file);
void       Mix_FreeChunk(Mix_Chunk* chunk);
int        Mix_PlayChannel(int channel, Mix_Chunk* chunk, int loops);

// The file is read when it is played, on a thread of its own.
Mix_Music* Mix_LoadMUS(const char* file);
int        Mix_PlayMusic(Mix_Music* music, int loops);
int        Mix_HaltMusic(void);

#ifdef __cplusplus
}
#endif
