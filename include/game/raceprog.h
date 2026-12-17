#ifndef GAME_RACEPROG_H
#define GAME_RACEPROG_H
// The race's progress (in the StatePacket at 0x560, after the eight per-racer records; GetRaceProgress returns it).
// One declaration for every unit (port ODR work, 2026-11-16); units used to view it as RaceSetup, RaceSetupHdr,
// LapInfo, RaceLaps, RaceClock or void*. Names unproven.
#include "game/common.h"

struct RaceProgress {
    s32 leaderLap;  // offset 0x0: the leader's lap
    s32 first;      // offset 0x4: the car in first place
    s32 laps;       // offset 0x8: laps in the race
    f32 start;      // offset 0xC: when the flag turns green
    f32 time;       // offset 0x10: time to the green flag
    s32 unk14;      // offset 0x14: waiting for the green flag
    s32 unk18;      // offset 0x18: the same value
};

extern "C" {
RaceProgress* GetRaceProgress(void);
}

#endif
