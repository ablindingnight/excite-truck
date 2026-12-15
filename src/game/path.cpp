// Recorded paths (0x801D9CC4-0x801DA6EC): "PPth" path files (named paths of timed position + rotation
// keys, byte-swapped on load when needed) and a follower that steps along one path in time and
// evaluates the pose, velocity and angular velocity between two keys. Names are guesses apart from
// the messages.
// Main type: PathFollower. Talks to: res; used by pathman.
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rmtx.h"
#include "game/recpath.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include <math.h>

extern "C" {
void* ResourceGet(const char* name, u32 magic, s32* version, int a, int b, u8* swapped);  // load resource
void ReleaseResource(void* res);                                                               // free resource
extern f32 __float_epsilon[];
}

#include "game/quat.h"

// One key of a path (0x20).
struct PathKey {
    f32 t;     // offset 0x0
    V3 pos;    // offset 0x4
    Quat rot;  // offset 0x10
};

// PathMtx: common.h's PlainValMatrix.

// One 32-bit word byte-swapped through its own block temporary (macro name unproven). Expanded in the loader's own
// body, so each word's temp is a NAMED local of LoadPathFile (numbered below the record walker); an inline SwapWord's
// temp is an inline object numbered above it, which gave retail's registers to the wrong values.
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
#define SWAPBYTES4(b) { u8 t = (b)[0]; (b)[0] = (b)[3]; (b)[3] = t; t = (b)[1]; (b)[1] = (b)[2]; (b)[2] = t; }
#else
#define SWAPBYTES4(b) {}  // PC: the little-endian file data is already native (see byteswap.h)
#endif


extern "C" {

PathFile* LoadPathFile(const char* name) {
    s32 version = 0;
    u8 swapped = 0;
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

int PathFileHasPath(PathFollower* follower, const char* name) {
    int n;
    PathFile* path_file = follower->file;
    n = path_file->count;
    for (int i = 0; i < n; i++) {
        if (strcmp((char*)path_file + i * (int)sizeof(RecPath) + 4, name) == 0) {  // signed stride from the file, then the header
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

int SelectPathByName(PathFollower* follower, const char* name) {
    PathFile* path_file = follower->file;
    int n = path_file->count;
    RecPath* paths = path_file->paths;
    for (int i = 0; i < n; i++) {
        if (strcmp((char*)paths + i * (int)sizeof(RecPath), name) == 0) {  // signed stride: a plain paths[i] walks a pointer instead of an offset
            follower->path = &paths[i];
            return 1;
        }
    }
    return 0;
}

void StepPathFollower(PathFollower* follower, f32 dt) {
    if (follower->path) {
        follower->t += dt;
        if (dt >= 0.0f) {
            while (follower->idx + 1 < follower->path->count && follower->t > follower->path->keys[follower->idx + 1].t) {
                follower->idx++;
            }
        } else {
            while (follower->idx > 0 && follower->path->keys[follower->idx].t > follower->t) {
                follower->idx--;
            }
        }
    }
}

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

int GetPathFollowerSegment(PathFollower* follower, PathKey** from, PathKey** to, f32* frac) {
    if (follower->path) {
        int i = MinI(follower->path->count - 2, follower->idx);
        PathKey* k1 = &follower->path->keys[i + 1];
        PathKey* k0 = &follower->path->keys[i];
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

// Helper names unproven: vector steps as the target evaluates them.
static inline void AddV3(void* o_, const void* a_, const void* b_) {
    f32* o = (f32*)o_;
    const f32* a = (const f32*)a_;
    const f32* b = (const f32*)b_;
    o[0] = a[0] + b[0];
    o[1] = a[1] + b[1];
    o[2] = a[2] + b[2];
}
static inline void SubV3(void* o_, const void* a_, const void* b_) {
    f32* o = (f32*)o_;
    const f32* a = (const f32*)a_;
    const f32* b = (const f32*)b_;
    o[0] = a[0] - b[0];
    o[1] = a[1] - b[1];
    o[2] = a[2] - b[2];
}
static inline void LerpPos(RMtx* m, const PathKey* a, const PathKey* b, f32 f) {
    m->pos = RVec3(Lerp(a->pos.x, b->pos.x, f), Lerp(a->pos.y, b->pos.y, f), Lerp(a->pos.z, b->pos.z, f));
}
static inline void ScaleQ(Quat* o, const Quat* a, f32 k) {
    o->x = a->x * k;
    o->y = a->y * k;
    o->z = a->z * k;
    o->w = a->w * k;
}


int EvalPathFollower(PathFollower* follower, RMtx* pose, V3* vel, V3* angvel) {
    PathKey* a = 0;
    PathKey* b = 0;
    f32 f = 0.0f;
    if (GetPathFollowerSegment(follower, &a, &b, &f)) {
        LerpPos(pose, a, b, f);
        Quat q;
        LerpQ(&q, &a->rot, &b->rot, f);
        f32 inv = 1.0f / (f32)sqrt(q.x * q.x + (q.y * q.y + (q.w*q.w + q.z*q.z)));
        q.x *= inv;
        q.y *= inv;
        q.z *= inv;
        q.w *= inv;
        ToMatrix(pose, q);
        f32 rate = 1.0f / MaxF(0.00001f, b->t - a->t);
        V3 d;
        SubV3(&d.x, &b->pos.x, &a->pos.x);
        vel->x = d.x * rate;
        vel->y = d.y * rate;
        vel->z = d.z * rate;
        Quat na;
        ScaleQ(&na, &a->rot, -1.0f);
        Quat dq;
        AddV3(&dq.x, &b->rot.x, &na.x);
        dq.w = b->rot.w + na.w;
        f32 ang = acos(dq.w);
        f32 s = sin(ang);
        V3 w;
        if ((f32)__fabs(s) > __float_epsilon[0]) {
            f32 k = 2.0f * ang / s;
            w.x = dq.x * k;
            w.y = dq.y * k;
            w.z = dq.z * k;
        } else {
            w.x = 0.0f;
            w.y = 0.0f;
            w.z = 0.0f;
        }
        angvel->x = w.x * rate;
        angvel->y = w.y * rate;
        angvel->z = w.z * rate;
        return 1;
    }
    return 0;
}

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

f32 GetPathFollowerLength(PathFollower* follower) {
    if (follower->path) {
        return Last(follower->path)->t;
    }
    return 0.0f;
}

}  // extern "C"
