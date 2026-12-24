#ifndef GAME_LINEINFO_H
#define GAME_LINEINFO_H
// lineinfo.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct LineInfo;

extern "C" {
LineInfo* GetLineInfoByName(const char* full);
void FreeLineInfo(LineInfo* line_info);
}

#endif
