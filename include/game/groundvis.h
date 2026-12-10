#ifndef GAME_GROUNDVIS_H
#define GAME_GROUNDVIS_H

#include "game/common.h"

// groundvis.cpp: whether a point is over water.
extern "C" int IsOverWater(const ValVec3& p);

// groundvis.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

int HasSwlmap(void);

#ifdef __cplusplus
}
#endif

#endif
