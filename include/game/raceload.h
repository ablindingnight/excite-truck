#ifndef GAME_RACELOAD_H
#define GAME_RACELOAD_H
// Race preload, track waits, weather check and release on return to the menus (raceload.cpp).
#include "game/common.h"

struct RaceSetup;
class DAVMap;

void CheckRaceWeather(void);
const char* GetTrackResourceFileName(void);
void PreloadRace(RaceSetup* setup, DAVMap* map);
void UnloadRace(RaceSetup* setup);
void WaitForTrackResources(void);

#endif
