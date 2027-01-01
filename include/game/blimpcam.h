#ifndef GAME_BLIMPCAM_H
#define GAME_BLIMPCAM_H
// Physics updates the debug pose. The blimp view itself is unused by the US game.
#include "game/common.h"

struct CamRec;

void UpdateDebugCamera(int player);
void UpdateBlimpCamera(CamRec* c);
void SetDebugCameraMode(s32 mode);

#endif
