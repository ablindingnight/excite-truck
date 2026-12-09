#ifndef GAME_PSYS_H
#define GAME_PSYS_H

#include "game/rmtx.h"

// ppsys.cpp's particle systems (ropes, ragdolls, flapping parts). One declaration for every caller; each keeps its
// system under its own handle type.
class PSys;

extern "C" {
// One step under gravity and a push; the last vector is unused. The first one also copies the points out.
void StepPSysAndGetPoints(PSys* s, RVec3* out, s32* n, const RVec3& gravity, const RVec3& up, const RVec3& push, const RVec3& unused);
void StepPSysWithForce(PSys* s, const RVec3& gravity, const RVec3& up, const RVec3& push, const RVec3& unused);
// Pushes particles [first, last) out of a moving box.
void PushPSysFromBox(PSys* s, const RMtx* m, const RVec3& half, const RVec3& vel, const RVec3& spin, int first, int last,
                 RVec3* center, RVec3* push);
}

#endif
