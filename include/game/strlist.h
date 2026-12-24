#ifndef GAME_STRLIST_H
#define GAME_STRLIST_H
// strlist.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void ClearStringList(char* list, int);
void AppendStringToList(char* list, int size, const char* text);
int CountNullTerminatedStrings(const char* list);
}

#endif
