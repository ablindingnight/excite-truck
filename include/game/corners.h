#ifndef GAME_CORNERS_H
#define GAME_CORNERS_H
// Physics setup and teardown own the pool of contact points used by rigid bodies.
#include "game/common.h"

void InitializeCornerPool(void);
void DestroyCornerPool(void);

#endif
