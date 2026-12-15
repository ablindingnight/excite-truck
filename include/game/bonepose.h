#ifndef GAME_BONEPOSE_H
#define GAME_BONEPOSE_H

#include "game/common.h"
#include "game/rvec4.h"

struct BoneSet;

extern "C" {
s32 ComputeBoneTransforms(const BoneSet* set, const RVec4* pose, int n, ValMatrix* root);
void RotateBoneVector(RVec3* out, const RVec3* in, const ValMatrix* m);
}

#endif
