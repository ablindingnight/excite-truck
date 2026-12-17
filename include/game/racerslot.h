#ifndef GAME_RACERSLOT_H
#define GAME_RACERSLOT_H
// racerslot.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
struct CamRec;
#endif

#ifdef __cplusplus
extern "C" {
#endif

int IsCameraRacerSlotActive(int i);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
int UpdateCrashOrbitCamera(CamRec* cam, int i);
#ifdef __cplusplus
}
#endif

#endif
