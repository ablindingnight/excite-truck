#ifndef GAME_ZONELITE_H
#define GAME_ZONELITE_H
// zonelite.cpp's functions that other files use, as it defines them.
#include "game/common.h"

void InitLapBanner(void);
void UnloadLapModels(void);
void UpdateAndDrawLapBanner(void);
void ResetLapStates(void);
void SetLapBannerLine(const V2* pos, const V2* dir);
void SetZoneLiteFreeLaps(u8 on);

#endif
