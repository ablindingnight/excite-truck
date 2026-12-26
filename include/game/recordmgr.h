#ifndef GAME_RECORDMGR_H
#define GAME_RECORDMGR_H
// Declares race-result table lifecycle, locking, finalization, and RaceStandings export functions.
// Implemented by recordmgr.cpp; used by app, csreplay, gameloop, physics, phystask, and world.

struct RaceSetup;
// recordmgr.cpp's functions that other files call, as it defines them.
#include "game/common.h"

struct RaceStandings;

void RecordManagerBegin(void);
void HandleAppShutdown(void);
void LockRaceResults(void);
void UnlockRaceResults(void);
void ResetRecordManagers(void);
void BeginRaceResults(const RaceSetup* setup);
void EndRaceResults(void);
void FinalizeRaceResults(void);
void FillRaceStandings(RaceStandings* standings);

#endif
