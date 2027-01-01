#ifndef GAME_SFLINE_H
#define GAME_SFLINE_H
// Start line lookup for placement and maps, ground checkerboard and separate lap banner (sfline.cpp).
#include "game/common.h"

void GetStartLine(V2* pos, V2* dir);
void InitSFLine(void);
void FreeSFLine(void);
void DrawSFLine(void);
void DrawLapBanner(void);

#endif
