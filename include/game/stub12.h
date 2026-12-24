#ifndef GAME_STUB12_H
#define GAME_STUB12_H
// stub12.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void OnEfxInit(void);
void OnEfxReset(void);
void OnEfxFree(void);
int Mode11Key(int);
void Mode11Draw(void);
}

#endif
