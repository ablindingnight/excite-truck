#ifndef GAME_MEMARENA_H
#define GAME_MEMARENA_H
// Supplies the aligned start and remaining byte count for each Wii memory arena.
#include "game/common.h"

void GetMemoryArena(int id, void** start, u32* size);

#endif
