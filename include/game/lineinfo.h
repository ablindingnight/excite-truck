#ifndef GAME_LINEINFO_H
#define GAME_LINEINFO_H
// lineinfo.cpp's functions that other files call, as it defines them.
#include "game/common.h"

struct LineInfo;

LineInfo* GetLineInfoByName(const char* full);
void FreeLineInfo(LineInfo* line_info);

#endif
