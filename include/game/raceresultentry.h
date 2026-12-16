#ifndef GAME_RACERESULTENTRY_H
#define GAME_RACERESULTENTRY_H
// RaceResultEntry: one declaration for the units that each carried an identical copy (gamedo, gameloop). Port ODR work,
// 2026-11-16 (samesize.py). Names unproven.
#include "game/common.h"

// One car in the final standings (0x14 bytes).
struct RaceResultEntry {
    s32 driver; // 0x0
    s32 place;  // 0x4
    s32 score;  // 0x8
    s32 aC;
    u8 status; // 0x10
    u8 pad11[3];
};

#endif
