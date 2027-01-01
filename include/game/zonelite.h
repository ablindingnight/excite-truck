#ifndef GAME_ZONELITE_H
#define GAME_ZONELITE_H
// Lap banner (zonelite.cpp). Tutorial can move the line and force the finish model independently of lap count.
#include "game/common.h"

void InitLapBanner(void);
void UnloadLapModels(void);
void UpdateAndDrawLapBanner(void);
void ResetLapStates(void);
void SetLapBannerLine(const V2* pos, const V2* dir);
void SetZoneLiteFreeLaps(u8 on);

#endif
