#ifndef GAME_AIGRID_H
#define GAME_AIGRID_H
// aidriver.cpp calls SetDroneSpeedSettings in InitRaceAi.
// aiskill.cpp loads skill overrides from the grid's driver IDs and sets drone speed to 1.0.

#include "game/common.h"
#include "game/racesetup.h"

// The starting grid is the car list in the race setup.
void SetDroneSpeedSettings(const RaceCars* grid, const RaceSetup* );

#endif
