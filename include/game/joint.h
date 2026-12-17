#ifndef GAME_JOINT_H
#define GAME_JOINT_H
// joint.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct Joint;

extern "C" {
int FindJointMatrixByName(int model, const char* name, ValMatrix** out);
void CreateJointPool(void);
void DeleteJointPool(void);
Joint* CreateJoint(int model, const char* name, int flags);
Joint* CreateChildJoint(Joint* parent, const char* name, int flags);
int ModelHasJoint(int model, const char* name);
void FreeJoint(Joint* j);
void ComputeJointWorldMatrix(ValMatrix* out, const Joint* j, const ValMatrix* root);
void GetJointMatrix(ValMatrix* out, const Joint* j);
void GetJointWorldPosition(ValVec3* out, const Joint* j, const ValMatrix* root);
void GetJointPosition(ValVec3* out, const Joint* j);
void DrawJointModel(const Joint* j, const ValMatrix* root);
s32 GetJointInstance(const Joint* j);
void SetJointRotationZ(Joint* j, f32 angle);
void SetJointRotation(Joint* joint, const Mat3* rotation);
ValVec3* GetJointBaseOrigin(Joint* j);
}

#endif
