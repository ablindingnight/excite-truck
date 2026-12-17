#ifndef GAME_RECORDMGR_H
#define GAME_RECORDMGR_H

struct RaceSetup;
// recordmgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
struct RaceStandings;
#endif

#ifdef __cplusplus
extern "C" {
#endif

void LockRaceResults(void);
void UnlockRaceResults(void);

void BeginRaceResults(const RaceSetup* setup);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void EndRaceResults(void);
void FillRaceStandings(RaceStandings* standings);
void FinalizeRaceResults(void);
void HandleAppShutdown(void);
void RecordManagerBegin(void);
void ResetRecordManagers(void);
#ifdef __cplusplus
}
#endif

#endif
