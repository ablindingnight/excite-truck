#ifndef GAME_RACE_H
#define GAME_RACE_H
// race.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

const char*GetEventTypeName(u32 type);
const char*GetTrackFriendlyName(const char* name);
const char*GetEventTypeDisplayName(u32 type);
const char*GetTrackEnviron(const char* name);

#endif
