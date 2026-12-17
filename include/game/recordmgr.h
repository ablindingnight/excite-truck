#ifndef GAME_RECORDMGR_H
#define GAME_RECORDMGR_H

struct RaceSetup;
// recordmgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct RaceStandings;

extern "C" {
void RecordManagerBegin(void);
void HandleAppShutdown(void);
void LockRaceResults(void);
void UnlockRaceResults(void);
void ResetRecordManagers(void);
void BeginRaceResults(const RaceSetup* setup);
void EndRaceResults(void);
void FinalizeRaceResults(void);
void FillRaceStandings(RaceStandings* standings);
}

#endif
