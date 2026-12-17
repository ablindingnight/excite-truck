#ifndef GAME_NAMEDCAM_H
#define GAME_NAMEDCAM_H
// Chooses named camera views and blends between them.
#include "game/common.h"

struct CamRec;

extern "C" {
void ClearNamedCamTransitions(void);
void GetCurrentNamedCamPose(ValMatrix* out, f32* fov);
void SetNamedCamera(const char* name, int blend);
void ActivateNamedCamera(const char* name, int mode);
void StartReturnToCarCam(int slot);
void ClearNamedCams(void);
int ReadNamedCameraBlock(ValueNode* reader);
void InitDefaultNamedCams(void);
int GetNamedCameraPose(const char* name, ValMatrix* out, f32* fov);
void CalculateNamedCameraBlend(CamRec* camera, int slot);
}

#endif
