#ifndef GAME_NAMEDCAM_H
#define GAME_NAMEDCAM_H
// Named views for tips and Tutorial, plus the camera move around a finishing truck.
#include "game/common.h"

struct CamRec;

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

#endif
