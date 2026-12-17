#ifndef GAME_TREEHIT_H
#define GAME_TREEHIT_H

#include "game/common.h"

#ifdef __cplusplus
class SurfBody;
#endif

// Registers a tree and returns its collision-event handle.
extern "C" s32 RegisterTreeHit(ValMatrix* t, int cls);


#ifdef __cplusplus
extern "C" {
#endif
void ResetTreeHits(void);
void CleanUpTreeData(void);
void DestroyTree(SurfBody* tree, int car);
int InitializeTreeClass(ValueNode* cfg);
void InitializeTreeHitSystem(void);
void InitializeTreeObstacles(void);
void UpdateTreeShakeAnimations(f32 time);
#ifdef __cplusplus
}
#endif

#endif
