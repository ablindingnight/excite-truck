#ifndef GAME_STRTAB_H
#define GAME_STRTAB_H
// strtab.cpp's functions that other files use, as it defines them.
#include "game/common.h"

struct StringTable;

extern "C" {
StringTable* LoadStringTable(const char* name);
int ReleaseStringTable(StringTable* t);
u32 GetStringTableCount(StringTable* t);
const char* GetStringTableEntry(StringTable* t, int row, int lang);
}

#endif
