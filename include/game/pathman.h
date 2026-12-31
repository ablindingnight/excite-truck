#ifndef GAME_PATHMAN_H
#define GAME_PATHMAN_H
// pathman.cpp's functions for other files: InitializePathManager (phystask), RegisterPathClient (obstacles),
// CreatePathGroup (actseq).
#include "game/common.h"

class PathMover;
class RigidBody;

PathMover* CreatePathGroup(const char* object, const char* path);
void RegisterPathClient(RigidBody* obj, const char* name, const char* file);
void InitializePathManager(void);

#endif
