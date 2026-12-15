#ifndef GAME_AIGRID_H
#define GAME_AIGRID_H

#include "game/common.h"
#include "game/racesetup.h"

// The starting grid is the car list in the race setup.
extern "C" void SetDroneSpeedSettings(const RaceCars* grid, const RaceSetup* race);

#endif
