#ifndef GAME_MENUMUS_H
#define GAME_MENUMUS_H
// Plays the race songs and controls their fade and volume; the menu and interlude calls are empty.
#include "game/common.h"

struct RaceSetup;

void LoadGoalLineSound(void);
void FreeRaceMusic(void);
void ResetRaceMusic(void);
void UpdateMusicState(void);
void PlayInterludeSong(u32 unused);
void StopInterludeSong(void);
void OnInterludeSongCut(void);
void SetRaceMusicVolume(f32 volume);
void SetRaceMusicFadeTarget(f32 target);
void SetRaceMusicPaused(u8 paused);
void OnKioskKeySequenceMatched(int unused);
void PlayMenuSong(int unused);
void LoadTrackMusic(const RaceSetup* setup);

#endif
