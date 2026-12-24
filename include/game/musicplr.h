#ifndef GAME_MUSICPLR_H
#define GAME_MUSICPLR_H
// musicplr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/trackmusic.h"
#include "game/common.h"

extern "C" {
void SetPauseState(u8 paused);
}

void InitializeMusicBuffer(void);
void ShutdownMusicPlayer(void);
void InitializeMusicPlayer(void);
void ReleaseMusicPlayer(void);
f32 GetMenuMusicVolume(void);
void SetMusicPlayerVolume(f32 volume);
void PlayMusicTrack(void);
void StopMusicTrack(void);
int IsMusicTrackPlaying(void);
void UpdateMusicTrackIndex(int song);
int GetCurrentSong(void);

#endif
