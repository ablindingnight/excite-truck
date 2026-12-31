#ifndef GAME_TREEHIT_H
#define GAME_TREEHIT_H

// Tree hits (treehit.cpp): tree.cpp sets up and registers the trees, sphcoll.cpp fells them (DestroyTree) and
// phystask.cpp's ResetRacePhysics stands them back up (ResetTreeHits).
#include "game/common.h"

class SurfBody;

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

#endif
