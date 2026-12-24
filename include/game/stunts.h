#ifndef GAME_STUNTS_H
#define GAME_STUNTS_H
// stunts.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class Meter;
class StuntFactory;
class StuntWatcher;

extern "C" {
Meter* CreateTrackerArray(StuntFactory* hud, int car, f32* hispeed);
void AddStuntWatcher(StuntWatcher* w);
void RemoveStuntWatcher(StuntWatcher* w);
int FindStuntTypeByName(const char* name);
}

#endif
