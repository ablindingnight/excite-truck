#ifndef GAME_PATH_H
#define GAME_PATH_H
// Recorded scenery motion. See recpath.h for the file layout and pathman.cpp for the follower's lifetime.
#include "game/common.h"
#include "game/plainvec.h"

struct PathFile;

PathFile* LoadPathFile(const char* name);
void ReleasePathFile(PathFile* path_file);

#endif
