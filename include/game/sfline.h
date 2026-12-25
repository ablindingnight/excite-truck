#ifndef GAME_SFLINE_H
#define GAME_SFLINE_H
// sfline.cpp's functions that other files call, as it defines them.
#include "game/common.h"

void GetStartLine(V2* pos, V2* dir);
void InitSFLine(void);
void FreeSFLine(void);
void DrawSFLine(void);
void DrawLapBanner(void);

#endif
