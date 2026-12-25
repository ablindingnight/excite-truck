#ifndef GAME_PATH_H
#define GAME_PATH_H
// Loads named paths and moves followers along them.
#include "game/common.h"
#include "game/plainvec.h"

struct PathFile;
struct PathFollower;
struct RecPath;

PathFile* LoadPathFile(const char* name);
void ReleasePathFile(PathFile* path_file);
int PathFileHasPath(PathFollower* follower, const char* name);
RecPath* GetFollowerPath(PathFollower* follower, int i);
int SelectPathByName(PathFollower* follower, const char* name);

#endif
