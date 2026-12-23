// Recorded paths: "PPth" path files (named paths of timed position + rotation
// keys, byte-swapped on load when needed) and a follower that steps along one path in time and
// evaluates the pose, velocity and angular velocity between two keys. Names are guesses apart from
// the messages.
// Main type: PathFollower. Talks to: res; used by pathman.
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

extern "C" {

}

#include "game/quat.h"
#include "game/vec3_inl.h"

// One key of a path (0x20).
struct PathKey {
    f32 t;     // offset 0x0
    ValVec3 pos;  // offset 0x4
    Quat rot;  // offset 0x10
};

// One 32-bit word byte-swapped through its own block temporary (macro name unproven). It is a macro, not an inline
// function, so that each word's temporary is a local of LoadPathFile.
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
#define SWAPBYTES4(b) { u8 t = (b)[0]; (b)[0] = (b)[3]; (b)[3] = t; t = (b)[1]; (b)[1] = (b)[2]; (b)[2] = t; }
#else
#define SWAPBYTES4(b) {}  // PC: the little-endian file data is already native (see byteswap.h)
#endif


extern "C" {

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

void ReleasePathFile(PathFile* path_file) { ReleaseResource(path_file); }

}  // extern "C"

PathFollower::PathFollower(void) {
    file = 0;
    path = 0;
    idx = 0;
    t = 0.0f;
}

PathFollower::~PathFollower(void) {}

static inline PathKey* Last(RecPath* path) { return &path->keys[path->count - 1]; }


extern "C" {

// Starts at time 0 on the file's first path (none when the file has no paths).
void InitializePathFollower(PathFollower* follower, PathFile* path_file) {
    follower->file = path_file;
    follower->idx = 0;
    follower->t = 0.0f;
    if (path_file && path_file->count > 0) {
        follower->path = &path_file->paths[0];
    } else {
        follower->path = 0;
    }
}

// True if the file has a path of that name.
int PathFileHasPath(PathFollower* follower, const char* name) {
    int n;
    PathFile* path_file = follower->file;
    n = path_file->count;
    for (int i = 0; i < n; i++) {
        if (strcmp((char*)path_file + i * (int)sizeof(RecPath) + 4, name) ==
            0) {  // signed stride from the file, then the header
            return 1;
        }
    }
    return 0;
}

RecPath* GetFollowerPath(PathFollower* follower, int i) {
    PathFile* path_file = follower->file;
    if (i < path_file->count) {
        return &path_file->paths[i];
    }
    return 0;
}

// Makes the path of that name the current one; returns 0 if there is none.
int SelectPathByName(PathFollower* follower, const char* name) {
    PathFile* path_file = follower->file;
    int n = path_file->count;
    RecPath* paths = path_file->paths;
    for (int i = 0; i < n; i++) {
        if (strcmp((char*)paths + i * (int)sizeof(RecPath), name) ==
            0) {  // signed stride: a plain paths[i] walks a pointer instead of an offset
            follower->path = &paths[i];
            return 1;
        }
    }
    return 0;
}

// Adds dt to the time and moves the key index forward (or back, for a negative dt) to the keys around the new time.
void StepPathFollower(PathFollower* follower, f32 dt) {
    if (follower->path) {
        follower->t += dt;
        if (dt >= 0.0f) {
            while (follower->idx + 1 < follower->path->count &&
                   follower->t > follower->path->keys[follower->idx + 1].t) {
                follower->idx++;
            }
        } else {
            while (follower->idx > 0 && follower->path->keys[follower->idx].t > follower->t) {
                follower->idx--;
            }
        }
    }
}

// Sets the time and searches the key index from the start.
void SetPathFollowerTime(PathFollower* follower, f32 t) {
    follower->t = t;
    follower->idx = 0;
    if (follower->path) {
        while (follower->idx + 1 < follower->path->count) {
            if (follower->path->keys[follower->idx + 1].t > follower->t) {
                return;
            }
            follower->idx++;
        }
    }
}

// Gives the two keys around the time (the last pair once past the end) and the fraction of the way between them, with
// the time capped at the second key's.
int GetPathFollowerSegment(PathFollower* follower, PathKey** from, PathKey** to, f32* frac) {
    if (follower->path) {
        int i = MinI(follower->path->count - 2, follower->idx);
        PathKey* k0 = &follower->path->keys[i];
        PathKey* k1 = &follower->path->keys[i + 1];
        f32 t = MinF(follower->t, k1->t);
        f32 len = MaxF(k1->t - k0->t, 0.0001f);
        f32 d = t - k0->t;
        *from = k0;
        *to = k1;
        *frac = d / len;
        return 1;
    }
    return 0;
}

// Helper name unproven.
static inline void LerpPos(ValMatrix* m, const PathKey* a, const PathKey* b, f32 f) {
    m->pos = RVec3(Lerp(a->pos.x, b->pos.x, f), Lerp(a->pos.y, b->pos.y, f), Lerp(a->pos.z, b->pos.z, f));
}


// The pose interpolates position and rotation (renormalised) between the two keys; the velocity is the position
// difference over the segment's duration (at least 0.00001), and the angular velocity is the rotation vector of the
// difference of the two rotations over that duration.
int EvalPathFollower(PathFollower* follower, ValMatrix* pose, ValVec3* vel, ValVec3* angvel) {
    PathKey* a = 0;
    PathKey* b = 0;
    f32 f = 0.0f;
    if (GetPathFollowerSegment(follower, &a, &b, &f)) {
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
int IsPathFollowerAtEnd(PathFollower* follower) {
    if (follower->path) {
        return follower->t >= Last(follower->path)->t;
    }
    return 0;
}

int IsPathFollowerAtStart(PathFollower* follower) {
    if (follower->path) {
        return follower->t <= 0.0f;
    }
    return 0;
}

// The last key's time.
f32 GetPathFollowerLength(PathFollower* follower) {
    if (follower->path) {
        return Last(follower->path)->t;
    }
    return 0.0f;
}

}  // extern "C"
