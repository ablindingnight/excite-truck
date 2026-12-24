#ifndef GAME_MEMARENA_H
#define GAME_MEMARENA_H
// memarena.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void GetMemoryArena(int id, void** start, u32* size);
}

#endif
