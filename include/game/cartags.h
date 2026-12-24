#ifndef GAME_CARTAGS_H
#define GAME_CARTAGS_H
// Car name tags and map gems (cartags.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void LoadUiFontAndMapGems(void);
void FreeCarTags(void);
void ResetCarTags(void);
void DrawCarTags(void);
}

#endif
