#ifndef GAME_BONEPOSE_H
#define GAME_BONEPOSE_H
// Declares Bone, BoneSet, and skeletal pose transform functions for skinned models.
// Implemented by boneset.cpp; used by achview, animstream, and drivmod.

#include "game/common.h"
#include "game/modelinfo.h"
#include "game/rvec4.h"

// One bone of a model.
struct Bone {
    // The bone's rest frame (the model's MRBN chunk); poses turn about it, and skinning undoes it.
    ValMatrix rest;  // offset 0x0
    // Only positive indices inherit another bone's world transform. Zero and negative parents use the identity.
    s32 parent;      // offset 0x30
    s32 dest;        // offset 0x34, the skin matrix slot, or negative
};

// The 'MRBN' record of a model: n bones.
struct BoneSet : MExtra {
    // Number of skin matrices sent to NewBoneFrameCmd. Both pose paths skip bones with a negative destination.
    s32 numDest;    // offset 0xC
    // First bone in the model's MRBN array. CopyBoneSet copies n entries. Skin writes skip negative destinations.
    Bone bones[1];  // offset 0x10
};

BoneSet* GetModelBoneSet(s32 model);
void ReleaseBoneSet(BoneSet* set);
s32 GetBoneCount(BoneSet* set);
void CopyBoneSet(const BoneSet* set, Bone* out, s32* n);
s32 ComputeBoneTransforms(const BoneSet* set, const RVec4* pose, int n, ValMatrix* root);
void RotateBoneVector(RVec3* out, const RVec3* in, const ValMatrix* m);
s32 UpdateBoneTransforms(const BoneSet* set, const ValMatrix* world, int n, ValMatrix* root);

#endif
