#ifndef GAME_ASSOC_H
#define GAME_ASSOC_H
// Unused: these matches would let a player control a throwable ball through a truck.
#include "game/common.h"

void ResetAssocEntries(void);
void ShutdownAssocTable(void);
void* FindAssocEntry(s32 a, s32 b);
void AddAssocEntry(void* value, s32 a, s32 b);
void RemoveAssocValue(void* value);

#endif
