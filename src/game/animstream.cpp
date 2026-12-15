// Skeletal animation streams (0x801E68D4-0x801E76A8): "Anim" .an0 resources of packed 64-bit
// keyframes (bone, time, 12-bit quaternion or 16-bit root translation), resident or streamed through
// eight 16K buffers, played on a model's bone set by blending each bone between its last two keys.
// Names are guesses apart from the strings.
// Talks to: res (resources), boneset and model (applying the pose).
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/model.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/clamp01.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/valmatrix_mul.h"
#include "game/quat.h"
#include <math.h>

void* operator new(size_t size, const char* tag);

struct AQuat {
    AQuat(void) {}
    f32 x, y, z, w;
};

// One bone's interpolation state (0x28).
struct BoneKey {
    AQuat q0;  // offset 0x0
    AQuat q1;  // offset 0x10
    f32 t0;    // offset 0x20
    f32 t1;    // offset 0x24
};

// A decoded keyframe.
struct AnimKey {
    s32 bone;  // offset 0x0
    f32 t;     // offset 0x4
    AQuat q;   // offset 0x8
};

struct PackedKey {
    u32 hi;  // offset 0x0
    u32 lo;  // offset 0x4
};

// An .an0 resource.
struct AnimRes {
    s32 numFrames;        // offset 0x0
    s32 resident;         // offset 0x4
    s32 numBones;         // offset 0x8
    f32 duration;         // offset 0xC
    char name[16];        // offset 0x10
    u64 frames[1];  // offset 0x20
};

struct AnimInst {
    s32 model;            // offset 0x0
    void* skel;           // offset 0x4
    s32 numBones;         // offset 0x8
    u8 loop;              // offset 0xC
    u8 streaming;         // offset 0xD
    AnimRes* res;         // offset 0x10
    void* buf;            // offset 0x14
    s32 frame;            // offset 0x18
    s32 lastFrame;        // offset 0x1C
    AnimKey cur;          // offset 0x20
    f32 time;             // offset 0x38
    BoneKey bones[32];    // offset 0x3C
    AQuat pose[32];       // offset 0x53C
};

extern "C" {
void* CreateResourceStreamBuf(u32 size);
void FreeResourceStreamBuf(void* b);
int OpenStreamBuf(void* b, const char* name, u32 type, u32* version);
s32 GetStreamBufPosition(void* b);
void UpdateStreamBuf(void* b);
int ReadStreamBuf(void* b, void* dst, u32 n);
void* GetModelBoneSet(s32 model);
void fn_801E598C(void* skel);
s32 GetBoneCount(void* skel);
s32 ComputeBoneTransforms(void* skel, const AQuat* pose, s32 n, ValMatrix* out);
void DrawModelMasked(s32 model, const ValMatrix* mtx, s32 a, int b);
}

#define AMIN(a, b) ((a) < (b) ? (a) : (b))

u8 gAnimStreamBufferUsed[8];  // buffer in use
s32 gAnimLoadErrorCount;    // load error throttle
void* gAnimStreamBuffers[8];

extern "C" {

void* AllocAnimStreamBuffer(void) {
    for (int i = 0; i < 8; i++) {
        if (!gAnimStreamBufferUsed[i]) {
            gAnimStreamBufferUsed[i] = 1;
            return gAnimStreamBuffers[i];
        }
    }
    return 0;
}

void release_buffer(void* buffer) {
    for (int i = 0; i < 8; i++) {
        if (gAnimStreamBuffers[i] == buffer) {
            gAnimStreamBufferUsed[i] = 0;
            return;
        }
    }
    GamePanic("anim: release_buffer: unknown buffer %p", buffer);
}

void AllocAnimStreamBuffers(void) {
    for (int i = 0; i < 8; i++) {
        gAnimStreamBuffers[i] = CreateResourceStreamBuf(0x4000);
        gAnimStreamBufferUsed[i] = 0;
    }
}

void FreeAnimStreamBuffers(void) {
    for (int i = 0; i < 8; i++) {
        FreeResourceStreamBuf(gAnimStreamBuffers[i]);
    }
}

AnimInst* CreateAnimationInstance(const char* name, int streaming, int flags) {
    s32 model = mrModelLoad(name, flags, 0);
    void* skel = GetModelBoneSet(model);
    if (!skel) {
        GamePanic("anim: %s has no bone set", name);
    }
    AnimInst* a = new ("mranm") AnimInst;
    memset(a, 0, sizeof(AnimInst));
    a->numBones = GetBoneCount(skel);
    a->skel = skel;
    a->model = model;
    a->time = 0.0f;
    a->res = 0;
    a->frame = 0;
    a->lastFrame = -1;
    a->streaming = 0;
    if (streaming == 1) {
        a->streaming = 1;
    }
    a->buf = 0;
    a->loop = 0;
    for (int i = 0; i < a->numBones + 1; i++) {
        BoneKey* bone_key = &a->bones[i];
        bone_key->q0.x = 0.0f;
        bone_key->q0.y = 0.0f;
        bone_key->q0.z = 0.0f;
        bone_key->q0.w = 1.0f;
        bone_key->q1.x = 0.0f;
        bone_key->q1.y = 0.0f;
        bone_key->q1.z = 0.0f;
        bone_key->q1.w = 1.0f;
        bone_key->t1 = 0.0f;
        bone_key->t0 = 0.0f;
        AQuat* p = &a->pose[i];
        p->x = 0.0f;
        p->y = 0.0f;
        p->z = 0.0f;
        a->pose[i].w = 1.0f;
    }
    return a;
}

void FreeAnimationInstance(AnimInst* a) {
    if (a->buf) {
        release_buffer(a->buf);
    }
    fn_801E598C(a->skel);
    mrModelUnload(a->model);
    delete a;
}

AnimRes* LoadAnimationResource(const char* name) {
    s32 size = 0;
    bool first = 0;
    bool swapped = 0;
    u32 ver;
    AnimRes* resource = (AnimRes*)ResourceGet(name, 'Anim', &ver, &size, &first, &swapped);
    if (!resource) {
        GamePanic("anim: can't get %s", name);
    }
    if (ver != 2) {
        GamePanic("anim: %s is wrong version (%x != %x)", name, ver, 2);
    }
    strcpy(resource->name, name);
    char* dot = strrchr(resource->name, '.');
    if (dot) {
        *dot = 0;
    }
    strcat(resource->name, ".an0");
    return resource;
}

void ReleaseAnimRes(AnimRes* r) { ReleaseResource(r); }

void SetAnimationLoopMode(AnimInst* a, u8 loop) { a->loop = loop; }

void InitializeAnimationInstance(AnimInst* a, AnimRes* r, f32 t) {
    a->res = r;
    a->frame = 0;
    a->lastFrame = -1;
    a->time = -t;
    if (r && a->numBones < r->numBones) {
        GamePanic("anim: bone-count mismatch:  %d (model) != %d (stream)", a->numBones, r->numBones);
    }
    for (int i = 0; i < a->numBones + 1; i++) {
        BoneKey* bone_key = &a->bones[i];
        bone_key->q0 = bone_key->q1 = a->pose[i];
        bone_key->t1 = -t;
        bone_key->t0 = -t;
    }
    if (r && r->numFrames > r->resident) {
        u32 ver;
        if (!a->streaming) {
            GamePanic("anim: tried to play nonresident anim stream with non-streaming model");
        }
        if (!a->buf) {
            a->buf = AllocAnimStreamBuffer();
        }
        if (!a->buf) {
            a->res = 0;
            return;
        }
        if (!OpenStreamBuf(a->buf, r->name, 'Anm0', &ver)) {
            GamePanic("anim: can't get nonresident stream %s", r->name);
        }
        if (ver != 2) {
            GamePanic("anim: %s is wrong version (%x != %x)", r->name, 2);
        }
    } else if (a->buf) {
        release_buffer(a->buf);
        a->buf = 0;
    }
}


static inline f32 Dequant(u32 v, f32 lo, f32 range) { return ((f32)v - lo) / range; }

void LoadAnimationFrameData(AnimInst* a, f32 dt) {
    AnimRes* r = a->res;
    f32 time = a->time;
    if (r) {
        if (a->buf) {
            UpdateStreamBuf(a->buf);
        }
        while (a->frame < r->numFrames) {
            AnimKey k;
            if (a->lastFrame != a->frame) {
                u64 pk;
                if (a->frame < r->resident) {
                    pk = r->frames[a->frame];
                } else if (!ReadStreamBuf(a->buf, &pk, 8)) {
                    if (gAnimLoadErrorCount == 0) {
                        DebugPrint("anim: failed loading frame %d @ 0x%x", a->frame, GetStreamBufPosition(a->buf));
                    }
                    if (++gAnimLoadErrorCount > 200) {
                        gAnimLoadErrorCount = 0;
                    }
                    break;
                }
                u64 v = pk;
                u32 bone_code = (u32)v & 0x3F;
                k.bone = bone_code - 1;
                u32 time_code = ((u32)(v >> 6) & 0x3FF) << 6;
                f32 c = AMIN(1.0f, Dequant(time_code, 0.0f, 65535.0f));
                c = c > 0.0f ? c : 0.0f;
                k.t = Lerp(0.0f, 17.05f, c);
                if (bone_code != 0) {
                    u32 qz = ((u32)(v >> 32) >> 4) & 0xFFF0;
                    u32 qy = ((u32)(v >> 28) & 0xFFF) << 4;
                    u32 qw = ((u32)(v >> 32) >> 16) & 0xFFF0;
                    c = AMIN(1.0f, Dequant((((u32)(v >> 16) & 0xFFF) << 4), 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.x = Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(qy, 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.y = Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(qz, 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.z = Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(qw, 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.w = Lerp(-1.0f, 1.0f, c);
                } else {
                    u32 pz;
                    u32 py = (u32)(v >> 32) & 0xFFFF;
                    pz = (u32)(v >> 32) >> 16;
                    u32 px = (u32)(v >> 16) & 0xFFFF;
                    c = AMIN(1.0f, Dequant(px, 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.x = 20.0f * Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(py, 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.y = 20.0f * Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(pz, 0.0f, 65535.0f));
                    c = c > 0.0f ? c : 0.0f;
                    k.q.z = 20.0f * Lerp(-1.0f, 1.0f, c);
                }
                a->cur = k;
                a->lastFrame = a->frame;
            } else {
                k = a->cur;
            }
            BoneKey* bone_key = &a->bones[k.bone + 1];
            if (!(time >= bone_key->t1)) {
                break;
            }
            bone_key->q0 = bone_key->q1;
            bone_key->q1 = k.q;
            f32 t1 = bone_key->t1;
            bone_key->t0 = t1;
            bone_key->t1 = k.t + MaxF(t1, 0.0f);
            a->frame++;
        }
        a->time = time + dt;
        if (a->loop && a->frame >= r->numFrames && a->time >= r->duration) {
            InitializeAnimationInstance(a, r, 0.0f);
        }
    }
    for (int i = 0; i < a->numBones + 1; i++) {
        BoneKey* bone_key = &a->bones[i];
        f32 t0 = bone_key->t0;
        f32 t1 = bone_key->t1;
        t0 = MinF(t0, t1 - 0.001f);
        f32 d = t1 - t0;
        f32 u = (time - t0) / d;
        u = Clamp01(u);
        if (i > 0) {
            LerpQ(&a->pose[i], &bone_key->q0, &bone_key->q1, u);
            f32 n = 1.0f / (f32)sqrt(a->pose[i].x * a->pose[i].x + (a->pose[i].y * a->pose[i].y + (a->pose[i].w * a->pose[i].w + a->pose[i].z * a->pose[i].z)));
            a->pose[i].x *= n;
            a->pose[i].y *= n;
            a->pose[i].z *= n;
            a->pose[i].w *= n;
        } else {
            f32 s = 1.0f - u;
            a->pose[i].x = bone_key->q0.x * s + bone_key->q1.x * u;
            a->pose[i].y = bone_key->q0.y * s + bone_key->q1.y * u;
            a->pose[i].z = bone_key->q0.z * s + bone_key->q1.z * u;
            a->pose[i].w = 0.0f;
        }
    }
}

void DrawAnimInst(AnimInst* a, const ValMatrix* m) {
    ValMatrix mat;
    ValMatrix out;
    s32 bone_command = ComputeBoneTransforms(a->skel, a->pose, a->numBones, &mat);
    MulPose(&out, &mat, m);
    DrawModelMasked(a->model, &out, bone_command, -1);
}

int IsAnimInstFinished(AnimInst* a) {
    AnimRes* resource = a->res;
    if (resource) {
        return a->frame >= resource->numFrames && a->time >= resource->duration;
    }
    return 0;
}

int GetMaxStreamedAnims(void) { return 8; }

}  // extern "C"
