#ifndef GAME_EVE_H
#define GAME_EVE_H
// eve.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void UnloadEves(void);
int GetNumEvents(void);
void LoadModeEves(int mode);
int GetEveMode(void);
int GetNumTracks(void);
void LoadArcadeEves(void);
const char*GetEventDisplayName(int i);

int GetEventSizeClass(int i);
void LoadCareerEves(void);
void LoadDemoEves(void);

#endif
