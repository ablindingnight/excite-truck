#ifndef GAME_RACERSLOT_H
#define GAME_RACERSLOT_H
// racerslot.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct CamRec;

extern "C" {
int UpdateCrashOrbitCamera(CamRec* cam, int i);
int IsCameraRacerSlotActive(int i);
}

#endif
