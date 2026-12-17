#ifndef GAME_EVE_H
#define GAME_EVE_H
// eve.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void LoadArcadeEves(void);
void LoadCareerEves(void);
void LoadDemoEves(void);
void LoadModeEves(int mode);
void UnloadEves(void);
int GetEveMode(void);
int GetNumTracks(void);
int GetNumEvents(void);
const char*GetEventDisplayName(int i);
int GetEventSizeClass(int i);

#endif
