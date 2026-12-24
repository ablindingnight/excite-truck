#ifndef GAME_SORTWRAP_H
#define GAME_SORTWRAP_H
// sortwrap.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void SortArray(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
}

#endif
