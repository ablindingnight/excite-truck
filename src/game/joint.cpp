// Truck model attachment points in Excite Race, Challenge, Versus and Tutorial. Damage reads named MRJT matrices.
// CreateJoint takes one of 296 shared slots. The first word names the joint, the second can name a model to load.
// A missing joint still gives an identity base and no model. CarBody uses the wheel base's X and Z for roof corners.
// A child looks in its parent's attached model. X-ray suspension setup builds these chains and reads spring heights.
// FreeJoint unloads an attached model and returns the slot. Video setup and shutdown own the pool.
// Unused: posing and drawing these joints. No race or replay view selects the cockpit or X-ray suspension,
// no truck model has the neck or butt joint for a rider, and no event enables a trailer's hitch lookup.
// The pose code would place each local transform in its base, then in the parent chain or the supplied root.
// Talks to: model, res, pool, vidsetup, carbody, cardmg, carmodel, xraysusp.
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/joint.h"
#include "game/jointdata.h"
#include "game/modelinfo.h"
#include "game/res.h"
#include "game/model.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/pool.h"
#include "game/math_types.h"
#include "game/valmatrix_mul.h"
#include <math.h>



class JointPool : public Pool {
public:
    // Passes the joint pool name, slot count and slot size to the Pool constructor unchanged.
    JointPool(const char* name, s32 count, s32 size) : Pool(name, count, size) {}
    // Adds no cleanup to Pool destruction when video shutdown deletes the joint pool.
    virtual ~JointPool(void) {}
};

// A joint instance: the model it loaded (or -1), its parent, a local transform set by rotation and the base transform
// from the model's joint entry.
struct Joint {
    s32 inst;          // offset 0x0
    Joint* parent;     // offset 0x4
    ValMatrix local;   // offset 0x8
    ValMatrix base;    // offset 0x38
};

JointPool* gJointPoolPtr;  // joint pool

// Gets joint number index from the model's MRJT chunk; returns 0 when no MRJT chunk has that index in range.
int FindJointEntry(int model, int index, JointEntry** entry, ValMatrix** mtx) {
    ModelInfo* info = GetModelInfo(model);
    for (int i = 0; i < info->nExtras; i++) {
        MExtra* extra = info->extras[i];
        if (extra->tag == 'MRJT' && index >= 0 && index < extra->n) {
            JointChunk* c = (JointChunk*)extra;
            *entry = &c->entries[index];
            *mtx = &c->entries[index].mtx;
            return 1;
        }
    }
    return 0;
}

// Finds a joint's matrix by name, ignoring case. A name without a space is compared with the first word of each
// entry's name; one with a space is compared with the whole name.
int FindJointMatrixByName(int model, const char* name, ValMatrix** out) {
    bool full;
    ValMatrix* mtx;
    JointEntry* entry;
    mtx = NULL;
    entry = NULL;
    full = strchr(name, ' ') != NULL;
    for (int i = 0; FindJointEntry(model, i, &entry, &mtx); i++) {
        char jointName[0x40] = {0};
        if (!full) {
            sscanf(entry->name, "%s", jointName);
        } else {
            strcpy(jointName, entry->name);
        }
        if (strcasecmp(jointName, name) == 0) {
            *out = mtx;
            return 1;
        }
    }
    *out = NULL;
    return 0;
}

// Finds the joint whose first word of the entry name matches; the second word (a model file name, if any) goes to
// modelName.
JointEntry* FindJointByName(int model, const char* name, char* modelName) {
    JointEntry* e;
    ModelInfo* info = GetModelInfo(model);
    for (int i = 0; i < info->nExtras; i++) {
        MExtra* extra = info->extras[i];
        if (extra->tag == 'MRJT') {
            JointChunk* c = (JointChunk*)extra;
            e = c->entries;
            for (int k = 0; k < c->n; e++, k++) {
                char jointName[0x20];
                char other[0x20] = {0};
                if (sscanf(e->name, "%s %s", jointName, other) >= 1 && strcasecmp(jointName, name) == 0) {
                    if (modelName) {
                        strcpy(modelName, other);
                    }
                    return &c->entries[k];
                }
            }
        }
    }
    return NULL;
}

// Creates the shared pool of 296 Joint slots during video initialization.
void CreateJointPool(void) { gJointPoolPtr = new ("Joint Pool") JointPool("Joint Pool", 0x128, sizeof(Joint)); }

// Deletes the joint pool and clears its global pointer.
void DeleteJointPool(void) {
    delete gJointPoolPtr;
    gJointPoolPtr = NULL;
}

// Makes a joint from the pool; if the model has the named joint, its matrix becomes the base and the model file named
// in the entry (if it exists and has a '.') is loaded as the joint's own model.
Joint* CreateJoint(int model, const char* name, int flags) {
    Joint* j = (Joint*)gJointPoolPtr->Alloc();
    j->parent = NULL;
    j->inst = -1;
    j->local.Identity();
    j->base.Identity();
    if (model == -1) {
        return j;
    }
    char modelName[0x28];
    JointEntry* e = FindJointByName(model, name, modelName);
    if (e) {
        j->base = e->mtx;
        if (modelName[0] && strchr(modelName, '.')) {
            if (ResourceExists(modelName)) {
                if (flags >= 0) {
                    j->inst = mrModelLoad(modelName, flags, 0);
                } else {
                    j->inst = mrModelLoad(modelName, 0, 0);
                }
            } else {
                DebugPrint("Joint %s: can't load model %s", name, modelName);
            }
        }
    }
    return j;
}

// A joint looked up in the parent's own model, with the parent set.
Joint* CreateChildJoint(Joint* parent, const char* name, int flags) {
    Joint* j = CreateJoint(parent->inst, name, flags);
    j->parent = parent;
    return j;
}

// Tests for a case-insensitive match on the first word of an MRJT entry, without copying the model name.
int ModelHasJoint(int model, const char* name) { return FindJointByName(model, name, NULL) != NULL; }

// Calls mrModelUnload unless inst is -1, then returns the joint to its pool.
void FreeJoint(Joint* j) {
    if (j->inst != -1) {
        mrModelUnload(j->inst);
    }
    gJointPoolPtr->Free(j);
}

// Unused: (see top) the local pose placed in the base pose, placed in the parent's world matrix (or root).
void ComputeJointWorldMatrix(ValMatrix* out, const Joint* j, const ValMatrix* root) {
    ValMatrix m;
    if (j->parent) {
        ComputeJointWorldMatrix(&m, j->parent, root);
    } else {
        m = *root;
    }
    ValMatrix b;
    MulRigidMtx(&b, j->base, &m);
    ValMatrix d;
    MulRigidMtx(&d, j->local, &b);
    *out = d;
}

// Unused: builds the joint chain from an identity root, including base and local transforms.
void GetJointMatrix(ValMatrix* out, const Joint* j) {
    ValMatrix root;
    root.Identity();
    ComputeJointWorldMatrix(out, j, &root);
}

// Unused: composes the joint and its parents with the supplied root and returns the resulting position.
void GetJointWorldPosition(ValVec3* out, const Joint* j, const ValMatrix* root) {
    ValMatrix w;
    ComputeJointWorldMatrix(&w, j, root);
    *out = w.pos;
}

// Unused: gets the joint position in model space by using an identity root for the joint chain.
void GetJointPosition(ValVec3* out, const Joint* j) {
    ValMatrix root;
    root.Identity();
    GetJointWorldPosition(out, j, &root);
}

// Unused: a joint with an instance other than -1 submits the full model with its world matrix.
// DrawModelMasked still tests visibility.
void DrawJointModel(const Joint* j, const ValMatrix* root) {
    if (j->inst != -1) {
        ValMatrix w;
        ComputeJointWorldMatrix(&w, j, root);
        DrawWholeModel(j->inst, &w);
    }
}

// Returns the joint's model handle. Suspension setup uses a height of 0.1 if the handle is -1.
s32 GetJointInstance(const Joint* j) { return j->inst; }


// Unused: replaces the joint's local rotation with a Z rotation and clears its local translation.
void SetJointRotationZ(Joint* j, f32 angle) {
    Mat3 r;
    r.SetRotZ(angle);
    SetJointRotation(j, &r);
}

// Unused: copies the supplied matrix, including any spring stretch from xraysusp.cpp, and clears local translation.
void SetJointRotation(Joint* joint, const Mat3* rotation) {
    joint->local.pos.x = 0.0f;
    joint->local.pos.y = 0.0f;
    joint->local.pos.z = 0.0f;
    joint->local.rot = *rotation;
}

// Exposes the base matrix position. Collision setup reads the wheel's X and Z before freeing the joint.
ValVec3* GetJointBaseOrigin(Joint* j) { return &j->base.pos; }
