// Centres achievement trophies as they turn. The routines for animating driver and track object skeletons go unused.
// When drawing a trophy whose level is above zero, the game turns and scales the centre of the model's
// bounding box along with the trophy, then shifts the model to keep that centre in place.
// Unused: a driver would move at the joints as the truck moves. The trucks lack the joints needed to add a driver.
// Unused: a track object would move its whole skeleton and turn individual bones from a recorded animation.
// The shipped tracks never ask for this kind of animation.
// Talks to: achview, model, drivmod, animstream, trackobj.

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

// Unused: a search through the model's extra sections would return the skeleton stored in the MRBN
// section, or report that the model has no skeleton if the section is missing.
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

// Unused: releasing a skeleton would leave the bones in the model. Driver cleanup would unload the
// model separately.
void ReleaseBoneSet(BoneSet* set) {}

// Unused: this count would give the number of bones. A recorded animation would need one more
// position in the list of poses for movement of the whole model.
s32 GetBoneCount(BoneSet* set) { return set->n; }

// Unused: setting up and drawing a driver would copy the bones and report how many were copied.
void CopyBoneSet(const BoneSet* set, Bone* out, s32* n) {
    int nb = set->n;
    for (int i = 0; i < nb; i++) {
        out[i] = set->bones[i];
    }
    *n = nb;
}

// Unused: a recorded track animation would turn each bone about its resting joint. A bone would also
// follow its parent if the parent number is positive. After placing the bones, the game would combine
// the first bone's rotation with the recorded movement to position the whole model. The drawing command
// would include bones assigned to move parts of the model.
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

// Applies rotation and any scale to a direction or offset without adding the model's position.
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

// Unused: to draw a driver, compare each bone's supplied pose with its resting pose and return a
// drawing command for the bones assigned to move parts of the model. The driver draw would not ask
// for a separate copy of the first bone's pose.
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
