#ifndef GAME_CAMBLEND_H
#define GAME_CAMBLEND_H

#include "types.h"

#include "game/rvec.h"

struct RMtx;  // game/rmtx.h
struct CamRec;

// camframe.cpp's camera-frame blend: out = a..b at t (rotation through quaternions, position lerped). One declaration
// for every caller (cscript, loading, namedcam, racerslot); each passes its own 0x30 pose view as an RMtx
// (port ODR work, 2026-11-16).
extern "C" void InterpolateCameraMatrix(RMtx* out, const RMtx* a, const RMtx* b, f32 t);

// camframe.cpp: out = a camera at `eye` looking at `target`; the second one sets a camera record's pose.
extern "C" void CalculateCameraMatrix(RMtx* out, const ValVec3& eye, const ValVec3& target, const ValVec3& up);
extern "C" void AimCamera(const ValVec3& eye, const ValVec3& target, CamRec* cam, const ValVec3& up);

#endif
