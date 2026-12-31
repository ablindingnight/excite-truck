#ifndef GAME_RECPATH_H
#define GAME_RECPATH_H
// Recorded keyframe paths (path.cpp "PPth" files and pathman.cpp PathFollower; distinct from
// eventpath.cpp's career Path).
#include "game/common.h"

struct PathKey;  // path.cpp: time, position, rotation (0x20)

// A named path (0x18).
// Path lookup needs an exact name. A lowercase loop substring in any path name starts the client looping.
// RecPath::count: keys in this path (swapped on load); the follower steps through them and stops at the last.
struct RecPath {
    char name[0x10];  // offset 0x0
    s32 count;        // offset 0x10
    // The stored offset is relative to the path file. The follower uses adjacent keys to sample an interval.
    PathKey* keys;    // offset 0x14
};

// A loaded path file: the path count, then the paths.
struct PathFile {
    // Paths in the file (swapped on load); name and index lookups stop there.
    s32 count;         // offset 0x0
    // Variable-length path table in the resource. The follower starts on entry zero when the file has any paths.
    RecPath paths[1];  // offset 0x4
};

// Recorded path playback state for one PathMan client. Tracks the path and
// time and interpolates the pose between keys.
class PathFollower {
public:
    PathFollower(void);
    ~PathFollower(void);

    void Initialize(PathFile* path_file);
    int HasPath(const char* name);
    RecPath* GetPath(int i);
    int SelectPath(const char* name);
    void Step(f32 dt);
    void SetTime(f32 time);
    int GetSegment(PathKey** from, PathKey** to, f32* frac);
    int Eval(ValMatrix* pose, ValVec3* vel, ValVec3* angvel);
    int IsAtEnd(void);
    int IsAtStart(void);
    f32 GetLength(void);

    // Source of the current path and all name lookups. Initialize selects the first path only for a nonempty file.
    PathFile* file;  // offset 0x0
    // The path of file it follows: Initialize takes the first (0 for an empty file), SelectPath another by name.
    RecPath* path;   // offset 0x4
    // Key at or before t: Step walks it either way, SetTime searches from 0; GetSegment uses it and the next.
    s32 idx;         // offset 0x8
    // Playback time. Stepping walks past crossed keys in either direction. Sampling caps a local copy at the next key.
    f32 t;           // offset 0xC
};

#endif
