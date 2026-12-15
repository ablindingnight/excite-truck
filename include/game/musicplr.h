#ifndef GAME_MUSICPLR_H
#define GAME_MUSICPLR_H
// musicplr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void SetMusicPlayerVolume(f32 volume);
f32 GetMenuMusicVolume(void);
void StopMusicTrack(void);
void PlayMusicTrack(void);

#ifdef __cplusplus
}
#endif

#endif
