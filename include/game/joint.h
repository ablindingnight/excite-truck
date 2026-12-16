#ifndef GAME_JOINT_H
#define GAME_JOINT_H
// joint.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct Joint;

#ifdef __cplusplus
extern "C" {
#endif

int FindJointMatrixByName(int model, const char* name, ValMatrix** out);
int ModelHasJoint(int model, const char* name);

void FreeJoint(Joint* j);
Joint* CreateJoint(int model, const char* name, int flags);
Joint* CreateChildJoint(Joint* parent, const char* name, int flags);
void GetJointPosition(ValVec3* out, const Joint* j);
void GetJointMatrix(ValMatrix* out, const Joint* j);
void SetJointRotationZ(Joint* j, f32 angle);
void DrawJointModel(const Joint* j, const ValMatrix* root);
void ComputeJointWorldMatrix(ValMatrix* out, const Joint* j, const ValMatrix* root);
ValVec3* GetJointBaseOrigin(Joint* j);
s32 GetJointInstance(const Joint* j);

void CreateJointPool(void);
void DeleteJointPool(void);
void GetJointWorldPosition(ValVec3* out, const Joint* j, const ValMatrix* root);
void SetJointRotation(Joint* joint, const Mat3* rotation);

#ifdef __cplusplus
}
#endif

#endif
