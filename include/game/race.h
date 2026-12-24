#ifndef GAME_RACE_H
#define GAME_RACE_H
// race.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct RaceOpts;

extern "C" {
void SetPlayerBoostFlag(int car, int on);
}
s32 GetEventLaps(const RaceOpts* obj);
void SetEventRefFromId(RaceOpts* obj, s32 id);
extern "C" {
void SetZoneLiteFreeLaps(u8 on);
}

void RaceInit(void);
void RaceShutdown(void);
const char*GetEventTypeName(u32 type);
const char*GetEventTypeDisplayName(u32 type);
u32 FindEventType(const char* name);
int FindTrack(const char* name);
const char*GetTrackFriendlyName(const char* name);
const char*GetTrackEnviron(const char* name);

#endif
