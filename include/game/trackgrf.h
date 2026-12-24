#ifndef GAME_TRACKGRF_H
#define GAME_TRACKGRF_H
// trackgrf.cpp's functions that other files use, as it defines them.
#include "game/common.h"

struct RaceSetup;

int LoadTrackGrafForRace(RaceSetup*);
void UnloadTrackGrafForRace(void);
void PrepareTrackGrafView(void);
void DrawTrackGrafView(int);

#endif
