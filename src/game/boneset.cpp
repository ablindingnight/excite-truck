// Model bone sets (0x801E592C-0x801E68D4): the 'MRBN' chunk of a model (bones with a rest frame,
// parent and skin-matrix slot), building world matrices from an animation pose (root translation plus
// one quaternion per bone) and from given world frames, then handing the skin matrices to the model.
// Names are guesses.
// Talks to: model, animstream (poses), drivmod (rider skeleton).

#include "game/common.h"

#include "game/vecmul.h"
#include "game/moduletag.h"
#include <string.h>
#include "game/vec3_init.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/valmatrix_mul.h"

#include "game/mtx33.h"
#include "game/quat.h"


struct Bone {
    ValMatrix rest;  // offset 0x0
    s32 parent;   // offset 0x30
    s32 dest;     // offset 0x34
};

struct BoneSet {
    u32 tag;       // offset 0x0
    u32 pad4;      // offset 0x4
    s32 numBones;  // offset 0x8
    s32 numDest;   // offset 0xC
    Bone bones[1]; // offset 0x10
};

struct ModelChunks {
    u8 pad[0x10];
    s32 count;      // offset 0x10
    u32** chunks;   // offset 0x14
};

extern "C" {
ModelChunks* GetModelInfo(s32 model);
s32 NewBoneFrameCmd(int a, const ValMatrix* m, s32 n);
void TransposeMat3(Mtx33* m);
void AddVec3(BVec* out, const BVec* a, const BVec* b);
void SubtractVec3(BVec* out, const BVec* a, const BVec* b);
}


f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);  // a*b + c*d + e*f (weak, 0x80144514)

// d = a * b
static inline void MtxMul(Mtx33& d, const Mtx33& a, const Mtx33& b) {
    if (&d == &a || &d == &b) {
        f32 t00 = Dot(b.x.x, a.x.x, b.y.x, a.x.y, b.z.x, a.x.z);
        f32 t10 = Dot(b.x.x, a.y.x, b.y.x, a.y.y, b.z.x, a.y.z);
        f32 t20 = Dot(b.x.x, a.z.x, b.y.x, a.z.y, b.z.x, a.z.z);
        f32 t01 = Dot(b.x.y, a.x.x, b.y.y, a.x.y, b.z.y, a.x.z);
        f32 t11 = Dot(b.x.y, a.y.x, b.y.y, a.y.y, b.z.y, a.y.z);
        f32 t21 = Dot(b.x.y, a.z.x, b.y.y, a.z.y, b.z.y, a.z.z);
        f32 t02 = Dot(b.x.z, a.x.x, b.y.z, a.x.y, b.z.z, a.x.z);
        f32 t12 = Dot(b.x.z, a.y.x, b.y.z, a.y.y, b.z.z, a.y.z);
        f32 t22 = Dot(b.x.z, a.z.x, b.y.z, a.z.y, b.z.z, a.z.z);
        d.x.x = t00;
        d.y.x = t10;
        d.z.x = t20;
        d.x.y = t01;
        d.y.y = t11;
        d.z.y = t21;
        d.x.z = t02;
        d.y.z = t12;
        d.z.z = t22;
    } else {
        d.x.x = Dot(b.x.x, a.x.x, b.y.x, a.x.y, b.z.x, a.x.z);
        d.y.x = Dot(b.x.x, a.y.x, b.y.x, a.y.y, b.z.x, a.y.z);
        d.z.x = Dot(b.x.x, a.z.x, b.y.x, a.z.y, b.z.x, a.z.z);
        d.x.y = Dot(b.x.y, a.x.x, b.y.y, a.x.y, b.z.y, a.x.z);
        d.y.y = Dot(b.x.y, a.y.x, b.y.y, a.y.y, b.z.y, a.y.z);
        d.z.y = Dot(b.x.y, a.z.x, b.y.y, a.z.y, b.z.y, a.z.z);
        d.x.z = Dot(b.x.z, a.x.x, b.y.z, a.x.y, b.z.z, a.x.z);
        d.y.z = Dot(b.x.z, a.y.x, b.y.z, a.y.y, b.z.z, a.y.z);
        d.z.z = Dot(b.x.z, a.z.x, b.y.z, a.z.y, b.z.z, a.z.z);
    }
}

extern "C" {

void RotateBoneVector(BVec* out, const BVec* in, const ValMatrix* m);

BoneSet* GetModelBoneSet(s32 model) {
    ModelChunks* model_info = GetModelInfo(model);
    for (int i = 0; i < model_info->count; i++) {
        u32* chunk = model_info->chunks[i];
        if (*chunk == 'MRBN') {
            return (BoneSet*)chunk;
        }
    }
    return 0;
}

void fn_801E598C(BoneSet* set) {}

s32 GetBoneCount(BoneSet* set) { return set->numBones; }

void CopyBoneSet(const BoneSet* set, Bone* out, s32* n) {
    int nb = set->numBones;
    for (int i = 0; i < nb; i++) {
        out[i] = set->bones[i];
    }
    *n = nb;
}

// PROVISIONAL: scratch storage/address ownership and names. The loop and all
// emitted bytes match retail; original author declarations remain unknown.
s32 ComputeBoneTransforms(const BoneSet* set, const Quat* pose, int n, ValMatrix* root) {
    ValMatrix world[32];
    ValMatrix skin[32];
    Mtx33* rotation;
    Mtx33* inverse;
    Mtx33* product;
    const Bone* bone;
    const Quat* q;
    ValMatrix* world_pose;
    ValMatrix local;
    ValMatrix parent;
    Mtx33 rot;
    ValMatrix t;
    Mtx33 m;
    ValMatrix a;
    int i = 0;
    if (n > 0) {
        q = pose;
        rotation = &rot;
        inverse = &m;
        product = &t.basis;
        for (bone = set->bones, world_pose = world; i < n; bone++, q++, world_pose++, i++) {
            const Bone* b = bone;
            local = b->rest;
            if (b->parent < 1) {
                parent.basis.Identity();
                parent.origin.x = 0.0f;
                parent.origin.y = 0.0f;
                parent.origin.z = 0.0f;
            } else {
                parent = world[b->parent];
            }
            WriteQuaternionMatrix(*rotation, q + 1);
            *inverse = local.basis;
            inverse->Transpose();
            MtxMul(*product, *inverse, *rotation);
            MulVecM(&t.origin, &local.origin, product);
            t.origin.x *= -1.0f;
            t.origin.y *= -1.0f;
            t.origin.z *= -1.0f;
            MulPose(&a, &t, &local);
            MulPose(world_pose, &a, &parent);
        }
    }
    world[0].origin.x = pose[0].x;
    world[0].origin.y = pose[0].y;
    world[0].origin.z = pose[0].z;
    if (root) {
        *root = world[0];
    }
    s32 nd = set->numDest;
    for (i = 0; i < n; i++) {
        s32 dest = set->bones[i].dest;
        if (dest >= 0) {
            skin[dest] = world[i];
        }
    }
    return NewBoneFrameCmd(0, skin, nd);
}

s32 UpdateBoneTransforms(const BoneSet* set, const ValMatrix* world, int n, ValMatrix* root) {
    ValMatrix skin[32];
    if (root) {
        *root = world[0];
    }
    const Bone* bone = set->bones;
    const ValMatrix* world_pose = world;
    s32 nd = set->numDest;
    for (int i = 0; i < n; bone++, world_pose++, i++) {
        s32 d = bone->dest;
        if (d >= 0) {
            ValMatrix w = *world_pose;
            Mtx33 l = bone->rest.basis;
            TransposeMat3(&l);
            ValMatrix* skin_pose = &skin[d];
            Mat3Mul(&skin_pose->basis, &w.basis, &l);
            Vec3Storage tmp;
            RotateBoneVector(&tmp, &bone->rest.origin, skin_pose);
            BVec* t = &skin_pose->origin;
            SubtractVec3(t, &bone->rest.origin, &tmp);
            const BVec* t2 = &skin_pose->origin;
            AddVec3(t, t2, &w.origin);
            SubtractVec3(t, t2, &bone->rest.origin);
        }
    }
    return NewBoneFrameCmd(0, skin, nd);
}

void RotateBoneVector(BVec* out, const BVec* in, const ValMatrix* m) {
    MulVecM(out, in, &m->basis);
}

}  // extern "C"
