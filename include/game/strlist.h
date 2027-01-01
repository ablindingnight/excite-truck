#ifndef GAME_STRLIST_H
#define GAME_STRLIST_H
// Track league names share a list with a zero byte after each name and a second zero at the end.
#include "game/common.h"

void ClearStringList(char* list, int);
void AppendStringToList(char* list, int size, const char* text);
int CountNullTerminatedStrings(const char* list);

#endif
