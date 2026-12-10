// Model bone sets (0x801E592C-0x801E68D4): the 'MRBN' chunk of a model (bones with a rest frame,
// parent and skin-matrix slot), building world matrices from an animation pose (root translation plus
// one quaternion per bone) and from given world frames, then handing the skin matrices to the model.
// Names are guesses.
#include "game/common.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include <string.h>
#include "game/vec3_init.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "game/mathutil.h"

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
s32 fn_802C7A38(int a, const ValMatrix* m, s32 n);
void TransformPointByMtx(BVec* out, const BVec* v, const ValMatrix* m);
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



static inline void QuatToMtx(Mtx33* m, const Quat* q) {
    f32 x2 = q->x + q->x;
    f32 y2 = q->y + q->y;
    f32 z2 = q->z + q->z;
    f32 xx = q->x * x2;
    f32 yy = q->y * y2;
    f32 zz = q->z * z2;
    f32 wx = q->w * x2;
    f32 wy = q->w * y2;
    f32 xz = q->x * z2;
    f32 yz = q->y * z2;
    f32 wz = q->w * z2;
    f32 xy = q->x * y2;
    m->x.x = 1.0f - (yy + zz);
    m->y.x = xy - wz;
    m->z.x = xz + wy;
    m->x.y = xy + wz;
    m->y.y = 1.0f - (xx + zz);
    m->z.y = yz - wx;
    m->x.z = xz - wy;
    m->y.z = yz + wx;
    m->z.z = 1.0f - (xx + yy);
}

static inline void Transpose(Mtx33* m) {
    f32 t;
    t = m->x.y;
    m->x.y = m->y.x;
    m->y.x = t;
    t = m->x.z;
    m->x.z = m->z.x;
    m->z.x = t;
    t = m->y.z;
    m->y.z = m->z.y;
    m->z.y = t;
}


extern "C" {

void RotateBoneVector(BVec* out, const BVec* in, const ValMatrix* m);

BoneSet* GetModelBoneSet(s32 model) {
    ModelChunks* d = GetModelInfo(model);
    for (int i = 0; i < d->count; i++) {
        u32* c = d->chunks[i];
        if (*c == 'MRBN') {
            return (BoneSet*)c;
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
    ValMatrix* wa;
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
        for (bone = set->bones, wa = world; i < n; bone++, q++, wa++, i++) {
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
            QuatToMtx(rotation, q + 1);
            *inverse = local.basis;
            Transpose(inverse);
            MtxMul(*product, *inverse, *rotation);
            MulVecM(&t.origin, &local.origin, product);
            t.origin.x *= -1.0f;
            t.origin.y *= -1.0f;
            t.origin.z *= -1.0f;
            TransformPointByMtx(&a.origin, &t.origin, &local);
            Mat3Mul(&a.basis, &t.basis, &local.basis);
            TransformPointByMtx(&wa->origin, &a.origin, &parent);
            Mat3Mul(&wa->basis, &a.basis, &parent.basis);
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
    return fn_802C7A38(0, skin, nd);
}

s32 UpdateBoneTransforms(const BoneSet* set, const ValMatrix* world, int n, ValMatrix* root) {
    ValMatrix skin[32];
    if (root) {
        *root = world[0];
    }
    const Bone* b = set->bones;
    const ValMatrix* p = world;
    s32 nd = set->numDest;
    for (int i = 0; i < n; b++, p++, i++) {
        s32 d = b->dest;
        if (d >= 0) {
            ValMatrix w = *p;
            Mtx33 l = b->rest.basis;
            TransposeMat3(&l);
            ValMatrix* s = &skin[d];
            Mat3Mul(&s->basis, &w.basis, &l);
            Vec3Storage tmp;
            RotateBoneVector(&tmp, &b->rest.origin, s);
            BVec* t = &s->origin;
            SubtractVec3(t, &b->rest.origin, &tmp);
            const BVec* t2 = &s->origin;
            AddVec3(t, t2, &w.origin);
            SubtractVec3(t, t2, &b->rest.origin);
        }
    }
    return fn_802C7A38(0, skin, nd);
}

void RotateBoneVector(BVec* out, const BVec* in, const ValMatrix* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->basis.x.x, in->y, m->basis.y.x, in->z, m->basis.z.x);
        f32 y = Dot3(in->x, m->basis.x.y, in->y, m->basis.y.y, in->z, m->basis.z.y);
        f32 z = Dot3(in->x, m->basis.x.z, in->y, m->basis.y.z, in->z, m->basis.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->basis.x.x, in->y, m->basis.y.x, in->z, m->basis.z.x);
        out->y = Dot3(in->x, m->basis.x.y, in->y, m->basis.y.y, in->z, m->basis.z.y);
        out->z = Dot3(in->x, m->basis.x.z, in->y, m->basis.y.z, in->z, m->basis.z.z);
    }
}

}  // extern "C"
