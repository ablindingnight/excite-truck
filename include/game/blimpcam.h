#ifndef GAME_BLIMPCAM_H
#define GAME_BLIMPCAM_H
// Blimp/debug camera (blimpcam.cpp): its functions, as it defines them.
#include "game/common.h"

struct CamRec;

extern "C" {
void UpdateDebugCamera(int player);
void UpdateBlimpCamera(CamRec* c);
void SetDebugCameraMode(s32 mode);
}

#endif
