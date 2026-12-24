#ifndef GAME_PHYSCAM_H
#define GAME_PHYSCAM_H
// physcam.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct CamRec;

extern "C" {
void PhysCameraEnd(void);
void SetPrimaryCameraCycleRequest(int view, u8 requested);
u32 GetCameraModeFlags(int mode);
void InitCamCycles(void);
void ResetTvCamera(void);
void AdvanceCameraCycle(CamRec* camera);
void UpdateTvCameraMode(int mode, CamRec* camera);
void camera_car(CamRec* camera, int ci);
}

#endif
