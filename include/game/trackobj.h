#ifndef GAME_TRACKOBJ_H
#define GAME_TRACKOBJ_H

#include "game/common.h"

class CollShape;
struct AnimInst;
struct AnimRes;

extern "C" ValMatrix* AddSolObj(CollShape* shape, const ValMatrix* placement_frame, s32 event);

extern "C" AnimInst* CreateAnimationInstance(const char* name, int streaming, int flags);

extern "C" void InitializeAnimationInstance(AnimInst* a, AnimRes* r, f32 t);

extern "C" void ReleaseAnimRes(AnimRes* r);

extern "C" AnimRes* LoadAnimationResource(const char* name);

extern "C" void DrawAnimInst(AnimInst* a, const ValMatrix* m);

extern "C" void SetAnimationLoopMode(AnimInst* a, int loop);

extern "C" void LoadAnimationFrameData(AnimInst* a, f32 dt);

extern "C" int IsAnimInstFinished(AnimInst* a);

#endif
