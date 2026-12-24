#ifndef GAME_ZONE_H
#define GAME_ZONE_H
// zone.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class GameMode;
struct RaceSetup;

extern "C" {
void ZoneInit(void);
void ZoneShutdown(void);
GameMode* CreateZoneMaster(const RaceSetup* race);
}

#endif
