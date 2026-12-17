#ifndef GAME_PATH_H
#define GAME_PATH_H
// Loads named paths and moves followers along them.
#include "game/common.h"
#include "game/plainvec.h"

struct PathFile;
struct PathFollower;
struct RecPath;

extern "C" {
PathFile* LoadPathFile(const char* name);
void ReleasePathFile(PathFile* path_file);
void InitializePathFollower(PathFollower* follower, PathFile* path_file);
int PathFileHasPath(PathFollower* follower, const char* name);
RecPath* GetFollowerPath(PathFollower* follower, int i);
int SelectPathByName(PathFollower* follower, const char* name);
void StepPathFollower(PathFollower* follower, f32 dt);
void SetPathFollowerTime(PathFollower* follower, f32 t);
int EvalPathFollower(PathFollower* follower, ValMatrix* pose, ValVec3* vel, ValVec3* angvel);
int IsPathFollowerAtEnd(PathFollower* follower);
int IsPathFollowerAtStart(PathFollower* follower);
f32 GetPathFollowerLength(PathFollower* follower);
}

#endif
