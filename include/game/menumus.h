#ifndef GAME_MENUMUS_H
#define GAME_MENUMUS_H
// Chooses menu music and controls race music fades.
#include "game/common.h"

struct RaceSetup;

extern "C" {
void LoadGoalLineSound(void);
void FreeRaceMusic(void);
void ResetRaceMusic(void);
void UpdateMusicState(void);
void PlayInterludeSong(u32 unused);
void StopInterludeSong(void);
void OnInterludeSongCut(void);
void SetMenuMusicVolume(f32 volume);
void SetRaceMusicFadeTarget(f32 target);
void OnKioskKeySequenceMatched(int unused);
void PlayMenuSong(int unused);
void LoadTrackMusic(const RaceSetup* setup);
}

#endif
