// Video setup allocates eight animation stream buffers with two 16 KiB slots each. Video shutdown
// frees them. No shipped US track object has the "animation" type that would use the pool.
// Unused: skeletal animation for track objects.
// 1. An instance would pair a model's bones with a version 2 'Anim' resource. The resource holds the first keys.
//    Only keys beyond those need a buffer for a separate version 2 'Anm0' stream with an .an0 suffix.
//    If a new buffer is needed and none is free, the instance clears its resource pointer and skips
//    playback. The track object still owns the resource.
// 2. Each 64-bit key gives a bone code, a time increment and either a rotation or, for code zero,
//    a root translation. Keep two keys per channel and blend at the time before the step.
//    Normalize the blended rotations. The root moves in a straight line between keys.
// 3. A single animation would loop. With a choice of animations, trackobj picks again once both
//    the key count and duration are reached.
// Talks to: vidsetup owns the pool, res supplies the data, trackobj chooses animations,
// and boneset and model turn the pose into a draw command.
#include "game/trackobj.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/bonepose.h"
#include "game/rvec4.h"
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
#include "game/animstream.h"



// One bone's interpolation state (0x28).
struct BoneKey {
    // No US anim_stream. Prior rotation or root position (bone -1 in slot 0). Both keys start at the current pose.
    RVec4 q0;  // offset 0x0
    // No US anim_stream. Target pose key. At or past t1 it becomes q0 when another key for this bone arrives.
    RVec4 q1;  // offset 0x10
    // No US anim_stream. Time of q0 in seconds. The blend uses at most t1 minus 0.001 as its start.
    f32 t0;    // offset 0x20
    // No US anim_stream. Target time. The next key waits for it, then adds its delta to max(0, t1).
    f32 t1;    // offset 0x24
};

// A decoded keyframe.
struct AnimKey {
    // No US anim_stream. Six-bit code minus one. The root is -1 and indexes slot 0.
    s32 bone;  // offset 0x0
    // No US anim_stream. Seconds to add to the later of zero and the previous target time for this bone.
    f32 t;     // offset 0x4
    // No US anim_stream. Rotation for a bone, or a position in x, y and z for the root.
    RVec4 q;   // offset 0x8
};

// Header and resident keys of the 'Anim' resource. The .an0 name is for the separate stream.
struct AnimRes {
    // No US anim_stream. Total packed key count. Completion also requires reaching duration.
    s32 numFrames;        // offset 0x0
    // No US anim_stream. Keys stored inline. A larger total requires the rest from a version 2 .an0 stream.
    s32 resident;         // offset 0x4
    // No US anim_stream. Required bone count. Initialization rejects a model with fewer bones.
    s32 numBones;         // offset 0x8
    // No US anim_stream. Duration in seconds. Completion and looping also require all keys to have been applied.
    f32 duration;         // offset 0xC
    // No US anim_stream. Resource name with its last extension replaced by .an0 for nonresident keys.
    char name[16];        // offset 0x10
    // No US anim_stream. Resident 8-byte keys with a 6-bit bone code and 10-bit time before the values.
    u64 frames[1];  // offset 0x20
};

struct AnimInst {
    // No US anim_stream. Model handle drawn with the computed bone transforms and unloaded on release.
    s32 model;            // offset 0x0
    // No US anim_stream. Bone set required by the model. Draw computes transforms from this and pose.
    BoneSet* skel;         // offset 0x4
    // No US anim_stream. Model bone count. Both 32-entry arrays also need slot 0 for the root.
    s32 numBones;         // offset 0x8
    // No US anim_stream. Nonzero restarts at zero only once all keys are applied and duration is reached.
    u8 loop;              // offset 0xC
    // No US anim_stream. Set only for argument 1. Required to play a resource with nonresident keys.
    u8 streaming;         // offset 0xD
    // No US anim_stream. Current resource. Null before playback and on failure to get a stream buffer.
    AnimRes* res;         // offset 0x10
    // No US anim_stream. Buffer for nonresident keys. Starting a resident animation releases it.
    StreamBuf* buf;            // offset 0x14
    // No US anim_stream. Next packed key index. Advances only when the key is applied.
    s32 frame;            // offset 0x18
    // No US anim_stream. Index cached in cur, initially -1. Avoids rereading a key waiting for its bone.
    s32 lastFrame;        // offset 0x1C
    // No US anim_stream. Decoded key held until playback reaches the target time of its bone.
    AnimKey cur;          // offset 0x20
    // No US anim_stream. Starts at -t seconds. With a resource, advances by dt after processing keys.
    f32 time;             // offset 0x38
    // No US anim_stream. Two keys per slot. Root uses slot 0 and bone i uses i + 1.
    BoneKey bones[32];    // offset 0x3C
    // No US anim_stream. Root position in slot 0, then normalized interpolated bone rotations.
    RVec4 pose[32];       // offset 0x53C
};

#define AMIN(a, b) ((a) < (b) ? (a) : (b))

u8 gAnimStreamBufferUsed[8];  // buffer in use
s32 gAnimLoadErrorCount;    // load error throttle
StreamBuf* gAnimStreamBuffers[8];

// Claims the first unused animation stream buffer. If all eight are
// busy, the caller clears the instance's resource and returns.
StreamBuf* AllocAnimStreamBuffer(void) {
    for (int i = 0; i < 8; i++) {
        if (!gAnimStreamBufferUsed[i]) {
            gAnimStreamBufferUsed[i] = 1;
            return gAnimStreamBuffers[i];
        }
    }
    return 0;
}

// Returns an animation buffer to the pool by clearing its used flag.
// An address outside the pool triggers GamePanic.
void release_buffer(StreamBuf* buffer) {
    for (int i = 0; i < 8; i++) {
        if (gAnimStreamBuffers[i] == buffer) {
            gAnimStreamBufferUsed[i] = 0;
            return;
        }
    }
    GamePanic("anim: release_buffer: unknown buffer %p", buffer);
}

// Creates eight animation stream buffers with size parameter 0x4000 and marks each unused.
void AllocAnimStreamBuffers(void) {
    for (int i = 0; i < 8; i++) {
        gAnimStreamBuffers[i] = CreateResourceStreamBuf(0x4000);
        gAnimStreamBufferUsed[i] = 0;
    }
}

// Video shutdown frees all eight buffers. The next allocation overwrites the array slots.
void FreeAnimStreamBuffers(void) {
    for (int i = 0; i < 8; i++) {
        FreeResourceStreamBuf(gAnimStreamBuffers[i]);
    }
}

// Loads model name and makes an AnimInst for its bone set (panics without one), at rest: no resource, identity keys
// and poses at time 0, streaming only when streaming is 1.
AnimInst* CreateAnimationInstance(const char* name, int streaming, int flags) {
    s32 model = mrModelLoad(name, flags, 0);
    BoneSet* skel = GetModelBoneSet(model);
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
        RVec4* p = &a->pose[i];
        p->x = 0.0f;
        p->y = 0.0f;
        p->z = 0.0f;
        a->pose[i].w = 1.0f;
    }
    return a;
}

// TrackAnimObj::~TrackAnimObj releases the optional animation buffer,
// bone set, and model before deleting AnimInst a.
void FreeAnimationInstance(AnimInst* a) {
    if (a->buf) {
        release_buffer(a->buf);
    }
    ReleaseBoneSet(a->skel);
    mrModelUnload(a->model);
    delete a;
}

// Gets the version-2 'Anim' resource name (panics otherwise) and names its stream: name with ".an0" for the last
// extension.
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

// No US track loads animation streams. Teardown would release each resource held by the track object.
void ReleaseAnimRes(AnimRes* r) { ReleaseResource(r); }

// Unused setup. A single stream would loop internally. The track update would restart multiple streams.
void SetAnimationLoopMode(AnimInst* a, int loop) { a->loop = loop; }

// Starts a on r at time -t, each bone's keys at its current pose; an r with frames past its resident ones is
// opened as a stream (no free buffer: res becomes 0), else any held buffer is freed.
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


// Unused stream decoder. All eight calls divide packed time, rotation or position values by 65535 before clamping.
static inline f32 Dequant(u32 v, f32 lo, f32 range) { return (v - lo) / range; }

// Unused: consume keys in file order until a read fails or the next channel still has a future key.
// With a resource, advance time even on a short read and restart a completed loop from the current pose.
// Blend at the old time, normalizing rotations and interpolating the root position linearly.
void LoadAnimationFrameData(AnimInst* a, f32 dt) {
    AnimRes* r = a->res;
    f32 time = a->time;
    if (r) {
        if (a->buf) {
            UpdateStreamBuf(a->buf);
        }
        // Stream and unpack 64-bit keyframes (resident or from stream buffer) until caught up with playback time.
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
                c = MaxF(c, 0.0f);
                k.t = Lerp(0.0f, 17.05f, c);
                // Bone codes above zero store 12 bits per quaternion component. Code zero stores 16 bits per root axis.
                if (bone_code != 0) {
                    u32 qz = ((u32)(v >> 32) >> 4) & 0xFFF0;
                    u32 qy = ((u32)(v >> 28) & 0xFFF) << 4;
                    u32 qw = ((u32)(v >> 32) >> 16) & 0xFFF0;
                    c = AMIN(1.0f, Dequant((((u32)(v >> 16) & 0xFFF) << 4), 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
                    k.q.x = Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(qy, 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
                    k.q.y = Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(qz, 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
                    k.q.z = Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(qw, 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
                    k.q.w = Lerp(-1.0f, 1.0f, c);
                } else {
                    u32 pz;
                    u32 py = (u32)(v >> 32) & 0xFFFF;
                    pz = (u32)(v >> 32) >> 16;
                    u32 px = (u32)(v >> 16) & 0xFFFF;
                    c = AMIN(1.0f, Dequant(px, 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
                    k.q.x = 20.0f * Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(py, 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
                    k.q.y = 20.0f * Lerp(-1.0f, 1.0f, c);
                    c = AMIN(1.0f, Dequant(pz, 0.0f, 65535.0f));
                    c = MaxF(c, 0.0f);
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
    // Interpolate each bone pose between its bracketing keyframes (normalized quaternion lerp, or linear for root).
    for (int i = 0; i < a->numBones + 1; i++) {
        BoneKey* bone_key = &a->bones[i];
        f32 t0 = bone_key->t0;
        f32 t1 = bone_key->t1;
        t0 = MinF(t0, t1 - 0.001f);
        f32 d = t1 - t0;
        f32 u = (time - t0) / d;
        u = Clamp(u, 0.0f, 1.0f);
        if (i > 0) {
            LerpQ(&a->pose[i], &bone_key->q0, &bone_key->q1, u);
            f32 n = 1.0f / (f32)sqrt(a->pose[i].w * a->pose[i].w + a->pose[i].z * a->pose[i].z +
                                     a->pose[i].y * a->pose[i].y + a->pose[i].x * a->pose[i].x);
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

// Unused: would compute bone transforms, combine the root with the object's frame and ask DrawModelMasked
// to draw with every element mask bit set.
void DrawAnimInst(AnimInst* a, const ValMatrix* m) {
    ValMatrix mat;
    ValMatrix out;
    s32 bone_command = ComputeBoneTransforms(a->skel, a->pose, a->numBones, &mat);
    MulRigidMtx(&out, mat, m);
    DrawModelMasked(a->model, &out, bone_command, -1);
}

// UpdateTrackAnimsAndSounds gets true only with a resource and both the frame
// count and duration reached.
int IsAnimInstFinished(AnimInst* a) {
    AnimRes* resource = a->res;
    if (resource) {
        return a->frame >= resource->numFrames && a->time >= resource->duration;
    }
    return 0;
}

// No US track requests streams. Up to eight nearby live objects matching the view could stream at once.
int GetMaxStreamedAnims(void) { return 8; }
