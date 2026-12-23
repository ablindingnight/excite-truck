// Animated world objects: objects bound to the physics state packet by a message block
// (a tag word, a size word, then the object's own data). AnimObj::Bind adds the block to the physics init
// stream (PhysicsAddMessage) and keeps its offset in the packet; each update copies the pose (and flags)
// from there. A model object (AnimModel) draws a loaded model at the pose; a point object (AnimPoint) draws
// a sprite. Base class of the drawable world objects. Names are guesses.
// Talks to: physics (init stream and packet), model, carmodel.
#include "game/bonemgr.h"
#include "game/matrixutil.h"
#include <string.h>

#include "game/common.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include <revolution/MTX/mtxtypes.h>  // Vec
#include "game/physics.h"
#include "game/vec3_inl.h"

extern "C" {
  // physics.cpp: adds the block to the init stream, returns its packet offset
struct BoneCmd;
BoneCmd* mrCreateBoneVectorWordCommand(int start, const ValVec3* bone_vectors, int n, int wstart, const u32* words,
                                       int word_count);
}

extern const s16 kAnimObjectInitialFlags;  // no flags
extern u8 gAnimPointColorTexBuffer[];


#include "game/animslot.h"


// The world object base (world.cpp); its empty Update/PostDraw live there.
#include "game/animobj.h"

#include "game/animpoint.h"

AnimObj::AnimObj(void) {
    frame.Identity();
    flags = kAnimObjectInitialFlags;
}

// Binds this object to a physics message block (passed as const char* rather than a string name).
void AnimObj::Bind(const void* msg) { PhysicsAddMessage((s32*)msg, &offset); }

void AnimObj::Update(u8* data) { Set((const AnimSlot*)(data + offset)); }

void AnimObj::Set(const AnimSlot* s) {
    frame = s->pose;
    flags = s->hint;
}

s16 AnimObj::Flags(void) { return flags; }

AnimModel::AnimModel(const void* msg, const char* model) {
    this->model = mrModelLoad(model, 0, 0);
    Bind(msg);
}

AnimModel::~AnimModel(void) { mrModelUnload(model); }

void AnimModel::Draw(void) { DrawWholeModel(model, &frame); }

// Binds to the message block, clears the point and sets its sprite to -1.
AnimPoint::AnimPoint(const void* msg) {
    Bind(msg);
    memset(&point, 0, sizeof(point));
    point.sprite = -1;
}

void AnimPoint::Draw(void) {
    if (point.sprite == -1) {
        return;
    }
    s32 tex;
    if (point.color == 0) {
        tex = 0;
    } else {
        MarkBoneMgrDirty();
        u32 src[2];
        src[0] = point.color;
        src[1] = 0xFFFFFF00;
        tex = (s32)mrCreateBoneVectorWordCommand(1, (const ValVec3*)gAnimPointColorTexBuffer, 0x50, 1, src, 2);
    }
    DrawModelMasked(point.sprite, &frame, tex, point.size);
}

void AnimPoint::Set(const AnimSlot* s) {
    AnimObj::Set(s);
    point = static_cast<const PointSlot&>(*s);
}

AnimPoint::~AnimPoint(void) {}

void AnimObj::DrawShadow(void) {}

f32 AnimObj::Depth(void) {
    ValMatrix* camera = GetCameraMatrix();
    ValVec3 d;
    SubtractVec3(&d, frame.pos, camera->pos);
    return PSVECDotProduct(&d, &camera->rot.z);
}


// (WObj::Update/PostDraw are defined in world.cpp; AnimObj only inherits them.)

// .bss owned by this unit (0x80488228-0x804885E8).
u8 gAnimPointColorTexBuffer[0x3C0];
