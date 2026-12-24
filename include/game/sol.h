#ifndef GAME_SOL_H
#define GAME_SOL_H
// sol.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class StaticCollObject;
struct SolGroup;

SolGroup* BuildStaticCollisionTable(StaticCollObject** head);

#endif
