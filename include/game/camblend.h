#ifndef GAME_CAMBLEND_H
#define GAME_CAMBLEND_H
// Camera scripts blend two poses with InterpolateCameraMatrix.
// AimCamera builds a pose in CamRec from an eye, a target and an up vector.

#include "types.h"

#include "game/rvec.h"

struct CamRec;

// camframe.cpp's camera-frame blend: out = a..b at t (rotation through quaternions, position lerped). One declaration
// for every caller (cscript, loading, namedcam, racerslot); the camera poses are ValMatrix (common.h).
void InterpolateCameraMatrix(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t);
// camframe.cpp: out = a camera at `eye` looking at `target`; the second one sets a camera record's pose.
void CalculateCameraMatrix(ValMatrix* out, const ValVec3& eye, const ValVec3& target, const ValVec3& up);
void AimCamera(const ValVec3& eye, const ValVec3& target, CamRec* cam, const ValVec3& up);

#endif
