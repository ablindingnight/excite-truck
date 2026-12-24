#ifndef GAME_ASSOC_H
#define GAME_ASSOC_H
// A small association table (assoc.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void ResetAssocEntries(void);
void ShutdownAssocTable(void);
void* FindAssocEntry(s32 a, s32 b);
void AddAssocEntry(void* value, s32 a, s32 b);
void RemoveAssocValue(void* value);
}

#endif
