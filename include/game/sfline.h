#ifndef GAME_SFLINE_H
#define GAME_SFLINE_H
// sfline.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void GetStartLine(V2* pos, V2* dir);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void DrawLapBanner(void);
void DrawSFLine(void);
void FreeSFLine(void);
void InitSFLine(void);
#ifdef __cplusplus
}
#endif

#endif
