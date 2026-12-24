#ifndef GAME_TRACKOBJ_H
#define GAME_TRACKOBJ_H

// Track object, animation-instance, and prop loader API (trackobj.cpp; called by world and race setup).
struct RaceSetup;

#include "game/common.h"

class CollShape;
struct AnimInst;
struct AnimRes;

extern "C" {
AnimInst* CreateAnimationInstance(const char* name, int streaming, int flags);
AnimRes* LoadAnimationResource(const char* name);
void ReleaseAnimRes(AnimRes* r);
void SetAnimationLoopMode(AnimInst* a, int loop);
void InitializeAnimationInstance(AnimInst* a, AnimRes* r, f32 t);
void LoadAnimationFrameData(AnimInst* a, f32 dt);
void DrawAnimInst(AnimInst* a, const ValMatrix* m);
int IsAnimInstFinished(AnimInst* a);
}
void InitTrackObjects(RaceSetup* race);
void ShutdownTrackObjects(void);
void ResetTrackObjects(void);
void EnsureTrackObjectsLoaded(RaceSetup*);
void UpdateTrackAnimsAndSounds(void);
void DrawTrackObjects(void);
void DrawOneSidedAnimObjects(void);
void DrawStaticObList(void);
void DrawOneSidedStaticObjects(void);
void PlaceObjectWithLift(const char* name, const ValMatrix* placement_frame, ValueNode* node);
ValMatrix* AddSolObj(CollShape* shape, const ValMatrix* placement_frame, s32 event);
void FinishTrackObjects(void);
void LoadTrackObjectVolumes(void);
s32 AllocObjectHandles(s32 count);

#endif
