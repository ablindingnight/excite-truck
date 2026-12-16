#ifndef GAME_UPDLIST_H
#define GAME_UPDLIST_H
// updlist.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void DecrementUpdatableCount(class Updatable* updatable);

void RegisterUpdatable(Updatable* updatable);
void ClearUpdateList(void);
void DeleteAllUpdatables(void);
void EndUpdatables(void);
void InitUpdatables(void);
void ResetUpdatables(void);
void UpdateUpdatables(void);

#ifdef __cplusplus
}
#endif

#endif
