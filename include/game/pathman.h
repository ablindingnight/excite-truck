#ifndef GAME_PATHMAN_H
#define GAME_PATHMAN_H
// pathman.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class PathMover;
class RigidBody;

extern "C" {
PathMover* CreatePathGroup(const char* object, const char* path);
void RegisterPathClient(RigidBody* obj, const char* name, const char* file);
void InitializePathManager(void);
}

#endif
