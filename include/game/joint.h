#ifndef GAME_JOINT_H
#define GAME_JOINT_H
// Model attachment points (joint.cpp). Lookups and loading run even for parts the camera never shows.
#include "game/common.h"

struct Joint;

int FindJointMatrixByName(int model, const char* name, ValMatrix** out);
void CreateJointPool(void);
void DeleteJointPool(void);
Joint* CreateJoint(int model, const char* name, int flags);
Joint* CreateChildJoint(Joint* parent, const char* name, int flags);
int ModelHasJoint(int model, const char* name);
void FreeJoint(Joint* j);
// Unused: the pose and draw helpers through DrawJointModel (see joint.cpp).
void ComputeJointWorldMatrix(ValMatrix* out, const Joint* j, const ValMatrix* root);
void GetJointMatrix(ValMatrix* out, const Joint* j);
void GetJointWorldPosition(ValVec3* out, const Joint* j, const ValMatrix* root);
void GetJointPosition(ValVec3* out, const Joint* j);
void DrawJointModel(const Joint* j, const ValMatrix* root);
s32 GetJointInstance(const Joint* j);
// Unused: these two setters only turn joints on the dashboard, the rider and the X-ray suspension, none ever drawn.
void SetJointRotationZ(Joint* j, f32 angle);
void SetJointRotation(Joint* joint, const Mat3* rotation);
ValVec3* GetJointBaseOrigin(Joint* j);

#endif
