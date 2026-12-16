// Track music selection, playback state, and volume.
#ifndef GAME_TRACKMUSIC_H
#define GAME_TRACKMUSIC_H

#include "types.h"

class RaceSetup;

#ifdef __cplusplus
extern "C" {
#endif
void RegisterTrackMusicSaveData(void);
void InitTrackMusic(void);
void MarkRaceMusicReady(RaceSetup* setup);
void ShutdownTrackMusic(void);
void ResetTrackMusic(void);
long HasTrackMusic(void);
long HasMp3Tracks(void);
long HasNoTrackMusic(void);
void SetTrackMusicVolume(float volume);
void SetTrackMusicMode(long mode);
long GetTrackMusicMode(void);
void UpdateTrackMusic(unsigned char muted);
void InitTrackMusicDash(void);
void FreeTrackMusicDash(void);
void SetTrackMusicCallbacks(int(*key_callback)(int), void(*draw_callback)(void));
void DrawTrackMusicMenu(void);
int HandleTrackMusicKey(int key);
void UpdateTrackMusicMenu(void);
void OpenTrackMusicMenu(void);
void CloseTrackMusicMenu(void);
#ifdef __cplusplus
}
#endif

#endif
