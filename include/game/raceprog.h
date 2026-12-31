#ifndef GAME_RACEPROG_H
#define GAME_RACEPROG_H
// The race's progress (in the StatePacket at 0x560, after the eight per-racer records; GetRaceProgress returns it).
#include "game/common.h"

// World state packet fields for the leader's lap, first car, total laps, green flag timing and wait flags.
struct RaceProgress {
    s32 leaderLap;  // offset 0x0: the leader's lap
    s32 first;      // offset 0x4: the car in first place
    s32 laps;       // offset 0x8: laps in the race
    f32 start;      // offset 0xC: when the flag turns green
    f32 time;       // offset 0x10: time to the green flag
    // Unused: never read, and always 0 (every event type has bit 0x200, so FillDeityStatus sends 0).
    s32 waitingForGreenFlag;      // offset 0x14: waiting for the green flag
    // Unused: never read.
    s32 waitingForGreenFlagCopy;      // offset 0x18: the same value
};

RaceProgress* GetRaceProgress(void);

#endif
