#ifndef GAME_RACERESULTENTRY_H
#define GAME_RACERESULTENTRY_H
// RaceResultEntry: one declaration for the units that each carried an identical copy (gamedo, gameloop). Port ODR work,
// 2026-11-16 (samesize.py). Names unproven.
#include "game/raceopts.h"
#include "game/common.h"

// One car in the final standings (0x14 bytes).
struct RaceResultEntry {
    s32 driver; // 0x0
    s32 place;  // 0x4
    s32 score;  // 0x8
    s32 aC;
    bool status; // 0x10 (CrushMaster: not a player's car)
    u8 pad11[3];
};

// Final race standings, filled by the arena masters, deity or recordmgr; gameloop adds the driver IDs and overwrites
// unfinished.
struct RaceStandings {
    s32 count;   // offset 0x0
    s32 player_count;    // offset 0x4
    s32 races;   // offset 0x8
    u8 unkC;     // offset 0xC
    u8 leader_done; // offset 0xD
    u8 unfinished;  // offset 0xE: a player is still racing (deity), then the race was aborted (gameloop)
    RaceResultEntry entries[kRaceCarSlots];  // offset 0x10
};

#endif
