#ifndef GAME_PSYS_H
#define GAME_PSYS_H

#include "game/rmtx.h"

// ppsys.cpp's particle systems (ropes, ragdolls, flapping parts). One declaration for every caller; each keeps its
// system under its own handle type.
class PSys;

// A distance constraint between two particles in an InitPSys mesh.
struct PEdgeDesc {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 extra;  // offset 0x8
    f32 stiff;  // offset 0xC: negative = slack
};

extern "C" {
// One step under gravity and a push; the last vector is unused. The first one also copies the points out.
void StepPSysAndGetPoints(PSys* sys, RVec3* out, s32* point_count, const RVec3& org, const RVec3& up, const RVec3& push, const RVec3& unused);
void StepPSysWithForce(PSys* sys, const RVec3& org, const RVec3& up, const RVec3& push, const RVec3& unused);
// Pushes particles [first, last) out of a moving box.
void PushPSysFromBox(PSys* sys, const ValMatrix* box_frame, const RVec3& half, const RVec3& vel, const RVec3& spin, int first, int last,
                 RVec3* center, RVec3* push);
}

#endif
