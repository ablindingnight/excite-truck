#ifndef GAME_RACE_H
#define GAME_RACE_H
// Track names, event types and the selected contest (race.cpp). RaceOpts is in raceopts.h.
#include "game/common.h"

struct RaceOpts;

// Defined in boostman.cpp for BetaCar's air rank.
void SetPlayerBoostFlag(int car, int on);
s32 GetEventLaps(const RaceOpts* obj);
void SetEventRefFromId(RaceOpts* obj, s32 id);

void RaceInit(void);
void RaceShutdown(void);
const char* GetEventTypeName(u32 type);
const char* GetEventTypeDisplayName(u32 type);
u32 FindEventType(const char* name);
int FindTrack(const char* name);
const char* GetTrackFriendlyName(const char* name);
const char* GetTrackEnviron(const char* name);

#endif
