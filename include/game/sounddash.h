#ifndef GAME_SOUNDDASH_H
#define GAME_SOUNDDASH_H
// sounddash.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
int HandleSoundControlInput(int key);
void DrawSoundDashMenu(void);
}

#endif
