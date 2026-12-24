#ifndef GAME_VERSION_H
#define GAME_VERSION_H
// version.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void fn_8000D878(void);
}

const char* GetBuildString(void);

#endif
