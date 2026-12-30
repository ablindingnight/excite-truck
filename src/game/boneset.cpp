// Model bone sets: the 'MRBN' chunk of a model (bones with a rest frame,
// parent and skin-matrix slot), building world matrices from an animation pose (root translation plus
// one quaternion per bone) and from given world frames, then handing the skin matrices to the model.
// Talks to: model, animstream (poses), drivmod (rider skeleton).

#include "game/common.h"
#include "game/modelinfo.h"
#include "game/model.h"
#include "game/bonepose.h"

#include "game/vecmul.h"
#include "game/moduletag.h"
#include <string.h>
#include "game/rvec.h"
#include "game/mat3_inl.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/valmatrix_mul.h"

#include "game/mtx33.h"
#include "game/quat.h"
#include "game/vec3_inl.h"

// The model's bone set: its 'MRBN' extra chunk, or 0 when it has none (animstream and drivmod call it).
BoneSet* GetModelBoneSet(s32 model) {
    ModelInfo* model_info = GetModelInfo(model);
    for (int i = 0; i < model_info->nExtras; i++) {
        MExtra* chunk = model_info->extras[i];
        if (chunk->tag == 'MRBN') {
            return (BoneSet*)chunk;
        }
    }
    return 0;
}

// The skeleton belongs to the model's MRBN chunk. Driver cleanup unloads the model separately.
void ReleaseBoneSet(BoneSet* set) {}

// Unused animation stream setup. It would initialize one more key slot than the skeleton's bone count.
s32 GetBoneCount(BoneSet* set) { return set->n; }

// CreateFullBodyDriverModel, CreateDriverModel and DrawDriverModel copy all
// bones here and get the count after the copy.
void CopyBoneSet(const BoneSet* set, Bone* out, s32* n) {
    int nb = set->n;
    for (int i = 0; i < nb; i++) {
        out[i] = set->bones[i];
    }
    *n = nb;
}

// Each bone turns about its own joint (the rest position) and then follows its parent.
s32 ComputeBoneTransforms(const BoneSet* set, const RVec4* pose, int n, ValMatrix* root) {
    ValMatrix world[32];
    ValMatrix skin[32];
    ValMatrix local;
    ValMatrix parent;
    Mtx33 rot;
    ValMatrix t;
    Mtx33 m;
    ValMatrix a;
    int i;
    for (i = 0; i < n; i++) {
        const Bone* bone = &set->bones[i];
        local = bone->rest;
        if (bone->parent < 1) {
            parent.Identity();
        } else {
            parent = world[bone->parent];
        }
        WriteQuaternionMatrix(rot, &pose[i + 1]);
        m = local.rot;
        m.Transpose();
        Mat3Mul(&t.rot, &m, &rot);
        MulVecM(&t.pos, &local.pos, &t.rot);
        ScaleVector(&t.pos, t.pos, -1.0f);
        MulRigidMtx(&a, t, &local);
        MulRigidMtx(&world[i], a, &parent);
    }
    world[0].pos.x = pose[0].x;
    world[0].pos.y = pose[0].y;
    world[0].pos.z = pose[0].z;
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
    return (s32)NewBoneFrameCmd(0, skin, nd);
}

// Rotates the input vector into the output using only the matrix's rotation.
inline void RotateBoneVector(RVec3* out, const RVec3* in, const ValMatrix* m) {
    MulVecM(out, in, &m->rot);
}

// Carries a model vertex from its rest pose to the bone's world pose: out = inverse(rest) * world.
static inline void MakeSkinPose(ValMatrix* out, ValMatrix world, const ValMatrix& rest) {
    Mtx33 l = rest.rot;
    l.Transpose();
    Mat3Mul(&out->rot, &world.rot, &l);
    RVec3 tmp;
    RotateBoneVector(&tmp, &rest.pos, out);
    SubtractVec3(&out->pos, rest.pos, tmp);
    AddVec3(&out->pos, out->pos, world.pos);
    SubtractVec3(&out->pos, out->pos, rest.pos);
}

// Copies world[0] to *root when given, builds the skin pose of each bone that has a destination (dest 0 or more) from
// its world pose and rest pose, and queues them as a bone frame command, whose result it returns.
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
            MakeSkinPose(&skin[d], *world_pose, bone->rest);
        }
    }
    return (s32)NewBoneFrameCmd(0, skin, nd);
}
