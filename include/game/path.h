#ifndef GAME_PATH_H
#define GAME_PATH_H
// Loads named paths and moves followers along them.
#include "game/common.h"
#include "game/plainvec.h"

struct PathFile;

PathFile* LoadPathFile(const char* name);
void ReleasePathFile(PathFile* path_file);

#endif
