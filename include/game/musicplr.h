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

int IsMusicTrackPlaying(void);
int GetCurrentSong(void);
void InitializeMusicBuffer(void);
void InitializeMusicPlayer(void);
void ReleaseMusicPlayer(void);
void ShutdownMusicPlayer(void);
void UpdateMusicTrackIndex(int song);

#ifdef __cplusplus
}
#endif

extern "C" void SetPauseState(u8 paused);

extern "C" void UpdateTrackMusic(unsigned char muted);

#endif
