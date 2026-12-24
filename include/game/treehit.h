#ifndef GAME_TREEHIT_H
#define GAME_TREEHIT_H

// Breakable tree collision registration and hit-event API (treehit.cpp; used by tree, phystask, sphcoll).
#include "game/common.h"

class SurfBody;

extern "C" {
void InitializeTreeHitSystem(void);
void CleanUpTreeData(void);
int InitializeTreeClass(ValueNode* cfg);
// Registers a tree and returns its collision-event handle.
s32 RegisterTreeHit(ValMatrix* t, int cls);
void InitializeTreeObstacles(void);
void UpdateTreeShakeAnimations(f32 time);
void ResetTreeHits(void);
void DestroyTree(SurfBody* tree, int car);
void ResetTreeHitState(void);
}

#endif
