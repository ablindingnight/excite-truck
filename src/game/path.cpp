// Moving scenery, such as Canada's train. A "path" on an obstacle names a .pth file of timed positions and
// rotations. The loader fixes up the offsets and byte order on the first fetch. pathman.cpp owns the file.
// 1. Excite Race, Challenge, Versus and Tutorial share the same setup. The track decides which pieces move.
//    A path named with "loop" starts on reset. Other pieces wait for a "phys_path" action to select a path.
//    Retry, Restart and replay resets rewind time and keep the selected path. Empty files stay idle.
// 2. Each unpaused tick, Step advances a running follower. Eval blends position and rotation, normalizes the
//    quaternion and returns rates per second. PathMan sets the body's pose, then loops or stops at the end.
//    See PathMan::Update for the extra scaling of the rates before they reach the body.
// Unused: reverse playback, IsAtStart and GetLength. The action sequences start forward.
// Talks to: res, pathman, obstacles, actseq, quat.
#include "game/path.h"
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rmtx.h"
#include "game/recpath.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include <math.h>


#include "game/quat.h"
#include "game/vec3_inl.h"

// One key of a path (0x20).
struct PathKey {
    // Seconds from the start of the path.
    f32 t;     // offset 0x0
    ValVec3 pos;  // offset 0x4
    Quat rot;  // offset 0x10
};

// One 32-bit word byte-swapped through its own block temporary. It is a macro, not an inline
// function, so that each word's temporary is a local of LoadPathFile.
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
#define SWAPBYTES4(b) { u8 t = (b)[0]; (b)[0] = (b)[3]; (b)[3] = t; t = (b)[1]; (b)[1] = (b)[2]; (b)[2] = t; }
#else
#define SWAPBYTES4(b) {}  // PC: the little-endian file data is already native (see byteswap.h)
#endif


// Gets the 'PPth' resource (a missing file or a version other than 0 is a fatal error). On its first fetch it
// converts the file in place: key offsets become pointers and the key words are byte-swapped where needed.
PathFile* LoadPathFile(const char* name) {
    u32 version = 0;
    bool swapped = 0;
    PathFile* f = (PathFile*)ResourceGet(name, 'PPth', &version, 0, 0, &swapped);
    if (!f) {
        GamePanic("path: can't find %s", name);
        return 0;
    }
    if (version != 0) {
        GamePanic("path: version mismatch on %s (%x != %x)", name, version, 0);
        return 0;
    }
    if (swapped) {
        int i;
        SwapWord(&f->count);
        for (i = 0; i < f->count; ++i) {
            RecPath* p = &f->paths[i];
            SwapWord(&p->count);
            SwapWord(&p->keys);
            p->keys = (PathKey*)((u8*)f + (u32)p->keys);
            for (int j = 0; j < p->count; j++) {
                PathKey* k = &p->keys[j];
                for (unsigned w = 0; w < 2; ++w) {
                    u8* words = (u8*)k + w * 16;
                    SWAPBYTES4(words + 0);
                    SWAPBYTES4(words + 4);
                    SWAPBYTES4(words + 8);
                    SWAPBYTES4(words + 12);
                }
            }
        }
    }
    return f;
}

// Releases the path file's resource reference during path manager teardown.
void ReleasePathFile(PathFile* path_file) { ReleaseResource(path_file); }

// Starts with no file or path and sets the index and t to zero.
PathFollower::PathFollower(void) {
    file = 0;
    path = 0;
    idx = 0;
    t = 0.0f;
}

// Leaves path file release to the manager that owns the follower.
PathFollower::~PathFollower(void) {}

// Returns the last key of a nonempty recorded path for the end time and duration queries.
static inline PathKey* Last(RecPath* path) { return &path->keys[path->count - 1]; }


// Starts at time 0 on the file's first path (none when the file has no paths).
void PathFollower::Initialize(PathFile* path_file) {
    file = path_file;
    idx = 0;
    t = 0.0f;
    if (path_file && path_file->count > 0) {
        path = &path_file->paths[0];
    } else {
        path = 0;
    }
}

// True if the file has a path of that name.
int PathFollower::HasPath(const char* name) {
    for (int i = 0; i < file->count; i++) {
        if (strcmp(file->paths[i].name, name) == 0) {
            return 1;
        }
    }
    return 0;
}

// Returns zero at or above count. The path lookup has no lower bound check.
RecPath* PathFollower::GetPath(int i) {
    PathFile* path_file = file;
    if (i < path_file->count) {
        return &path_file->paths[i];
    }
    return 0;
}

// Makes the path of that name the current one, keeping the time and key index (both callers then call SetTime);
// returns 0 if there is none.
int PathFollower::SelectPath(const char* name) {
    for (int i = 0; i < file->count; i++) {
        if (strcmp(file->paths[i].name, name) == 0) {
            path = &file->paths[i];
            return 1;
        }
    }
    return 0;
}

// Adds dt to the time and moves the key index forward (or back, for a negative dt) to the keys around the new time.
void PathFollower::Step(f32 dt) {
    if (path) {
        t += dt;
        if (dt >= 0.0f) {
            while (idx + 1 < path->count && t > path->keys[idx + 1].t) {
                idx++;
            }
        } else {
            while (idx > 0 && path->keys[idx].t > t) {
                idx--;
            }
        }
    }
}

// Sets the time and searches the key index from the start.
void PathFollower::SetTime(f32 time) {
    t = time;
    idx = 0;
    if (path) {
        while (idx + 1 < path->count) {
            if (path->keys[idx + 1].t > t) {
                return;
            }
            idx++;
        }
    }
}

// Gives the two keys around the time (the last pair once past the end) and the fraction of the way between them, with
// the time capped at the second key's.
int PathFollower::GetSegment(PathKey** from, PathKey** to, f32* frac) {
    if (path) {
        int i = MinI(path->count - 2, idx);
        PathKey* k0 = &path->keys[i];
        PathKey* k1 = &path->keys[i + 1];
        f32 now = MinF(t, k1->t);
        f32 len = MaxF(k1->t - k0->t, 0.0001f);
        f32 d = now - k0->t;
        *from = k0;
        *to = k1;
        *frac = d / len;
        return 1;
    }
    return 0;
}

// Linearly interpolates all three position components between the path keys, leaving rotation untouched.
static inline void LerpPos(ValMatrix* m, const PathKey* a, const PathKey* b, f32 f) {
    m->pos = RVec3(Lerp(a->pos.x, b->pos.x, f), Lerp(a->pos.y, b->pos.y, f), Lerp(a->pos.z, b->pos.z, f));
}


// The pose interpolates position and rotation (renormalised) between the two keys; the velocity is the position
// difference over the segment's duration (at least 0.00001), and the angular velocity is the rotation vector of the
// componentwise difference of the two quaternions (b - a, not the turn from a to b) over that duration.
int PathFollower::Eval(ValMatrix* pose, ValVec3* vel, ValVec3* angvel) {
    PathKey* a = 0;
    PathKey* b = 0;
    f32 f = 0.0f;
    if (GetSegment(&a, &b, &f)) {
        LerpPos(pose, a, b, f);
        Quat q;
        LerpQ(&q, &a->rot, &b->rot, f);
        f32 inv = 1.0f / (f32)sqrt(q.w * q.w + q.z * q.z + q.y * q.y + q.x * q.x);
        q.x *= inv;
        q.y *= inv;
        q.z *= inv;
        q.w *= inv;
        WriteQuaternionMatrix(pose->rot, &q);
        f32 rate = 1.0f / MaxF(0.00001f, b->t - a->t);
        ValVec3 d;
        SubtractVec3(&d, b->pos, a->pos);
        ScaleVector(vel, d, rate);
        Quat na;
        QuatScale(&na, &a->rot, -1.0f);
        Quat dq;
        QuatAdd(&dq, &b->rot, &na);
        ValVec3 w;
        QuatToRotVec(dq, &w);
        ScaleVector(angvel, w, rate);
        return 1;
    }
    return 0;
}

// True when the time has reached the last key's time.
int PathFollower::IsAtEnd(void) {
    if (path) {
        return t >= Last(path)->t;
    }
    return 0;
}

// Unused: PathMan checks for time at or below zero only when running backwards.
int PathFollower::IsAtStart(void) {
    if (path) {
        return t <= 0.0f;
    }
    return 0;
}

// Unused: PathGroup would use the last key's time to find a starting time for reverse playback.
f32 PathFollower::GetLength(void) {
    if (path) {
        return Last(path)->t;
    }
    return 0.0f;
}
