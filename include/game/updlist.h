#ifndef GAME_UPDLIST_H
#define GAME_UPDLIST_H
// updlist.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ClearUpdateList(void);
void DeleteAllUpdatables(void);
void DecrementUpdatableCount(class Updatable* updatable);
void RegisterUpdatable(Updatable* updatable);
void InitUpdatables(void);
void EndUpdatables(void);
void ResetUpdatables(void);
void UpdateUpdatables(void);
}

#endif
