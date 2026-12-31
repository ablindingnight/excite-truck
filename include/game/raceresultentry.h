#ifndef GAME_RACERESULTENTRY_H
#define GAME_RACERESULTENTRY_H
// Per-car finish record and RaceStandings table (filled by race modes; consumed by gamedo and gameloop).
#include "game/raceopts.h"
#include "game/common.h"

// One car in the final standings (0x14 bytes).
struct RaceResultEntry {
    // Ring results start with player indices. Post-race processing replaces them with setup driver IDs for each entry.
    s32 driver; // 0x0
    // Race and Zone copy the deity place. Crush uses the zero-based car index and rings use 1. The -1 path is dead.
    s32 place;  // 0x4
    // Write-only: the master's result total (Beta, Crush, rings, Zone), else 0; nothing reads standings scores.
    s32 score;  // 0x8
    // Never read or written by name; meaning unknown (s32 between score and status).
    s32 aC;
    bool status; // 0x10 (CrushMaster: not a player's car)
    u8 pad11[3];
};

// Final race standings, filled by the arena masters, deity or recordmgr; gameloop adds the driver IDs and overwrites
// unfinished.
struct RaceStandings {
    // Entries filled: the cars of the arena master's or deity's results; gameloop_postrace sets each one's driver.
    s32 count;   // offset 0x0
    // Write-only: the human count (Crush 1, Zone its humans, rings the physics players, else the deity's); never read.
    s32 player_count;    // offset 0x4
    // Count of nonaborted runs in this series. A positive count lets career mode recalculate points and compare scores.
    s32 races;   // offset 0x8
    // RingChalMaster sets 1. Crush, zone and the deity snapshot set 0. No code tests the flag.
    u8 isRingChallenge;  // offset 0xC
    // Awards and achievement commits require this set and unfinished clear. Otherwise AchievementsClearRace runs.
    u8 leader_done; // offset 0xD
    u8 unfinished;  // offset 0xE: a player is still racing (deity), then the race was aborted (gameloop)
    // One finish record per car, count of them used: the arena master's results, else the deity's places.
    RaceResultEntry entries[kRaceCarSlots];  // offset 0x10
};

#endif
