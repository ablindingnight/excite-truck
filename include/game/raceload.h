#ifndef GAME_RACELOAD_H
#define GAME_RACELOAD_H
// raceload.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct RaceSetup;
class DAVMap;

void CheckRaceWeather(void);
const char* GetTrackResourceFileName(void);
void PreloadRace(RaceSetup* setup, DAVMap* map);
void UnloadRace(RaceSetup* setup);
void WaitForTrackResources(void);

#endif
