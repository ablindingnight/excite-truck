#ifndef GAME_TRACKOBJ_H
#define GAME_TRACKOBJ_H

struct RaceSetup;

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

#ifdef __cplusplus
extern "C" {
#endif
void EnsureTrackObjectsLoaded(RaceSetup*);
void InitTrackObjects(RaceSetup* race);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
s32 AllocObjectHandles(s32 count);
void DrawStaticObList(void);
void DrawOneSidedAnimObjects(void);
void DrawOneSidedStaticObjects(void);
void DrawTrackObjects(void);
void FinishTrackObjects(void);
void LoadTrackObjectVolumes(void);
void PlaceObjectWithLift(const char* name, const ValMatrix* placement_frame, ValueNode* node);
void ResetTrackObjects(void);
void ShutdownTrackObjects(void);
void UpdateTrackAnimsAndSounds(void);
#ifdef __cplusplus
}
#endif

#endif
