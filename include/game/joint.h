#ifndef GAME_JOINT_H
#define GAME_JOINT_H
// joint.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int FindJointMatrixByName(int model, const char* name, ValMatrix** out);
int ModelHasJoint(int model, const char* name);

#ifdef __cplusplus
}
#endif

#endif
