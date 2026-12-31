#ifndef GAME_UNLOCKS_H
#define GAME_UNLOCKS_H
// unlocks.cpp's functions that other files use, as it defines them; the rest are declared in pathcareer.h and gamedb.h.
// Callers: pathcareer, garage, evpath, chalpath, popwarn, achieve, app (and the unused unlkmenu).
#include "game/common.h"

void UnlocksInit(void);
void UnlocksShutdown(void);
BOOL GetUnlockReq(const char* name, s32* races_run, s32* aaas);
const char* GetCareerCompletedReason(void);
void UnlockAll(void);
void ClearUnlockAll(void);

#endif
