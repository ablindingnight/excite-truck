#ifndef GAME_RACE_H
#define GAME_RACE_H
// race.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

const char*GetEventTypeName(u32 type);
const char*GetTrackFriendlyName(const char* name);
const char*GetEventTypeDisplayName(u32 type);
const char*GetTrackEnviron(const char* name);

struct RaceOpts;

u32 FindEventType(const char* name);
int FindTrack(const char* name);
void RaceInit(void);
void RaceShutdown(void);

#ifdef __cplusplus
extern "C" {
#endif

s32 GetEventLaps(const RaceOpts* obj);
void SetEventRefFromId(RaceOpts* obj, s32 id);

#ifdef __cplusplus
}
#endif

extern "C" void SetZoneLiteFreeLaps(u8 on);

extern "C" void SetPlayerBoostFlag(int car, int on);

#endif
