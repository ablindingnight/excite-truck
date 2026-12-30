// Animated world objects: objects bound to the physics state packet by a message block
// (a tag word, a size word, then the object's own data). AnimObj::Bind adds the block to the physics init
// stream (PhysicsAddMessage) and keeps its offset in the packet; each update copies the pose (and flags)
// from there. A model object (AnimModel) draws a loaded model at the pose; a point object (AnimPoint) draws
// a sprite. Base class of the drawable world objects.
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

extern const s16 kAnimObjectInitialFlags;  // no flags
extern u8 gAnimPointColorTexBuffer[];


#include "game/animslot.h"


// The world object base (world.cpp); its empty Update/PostDraw live there.
#include "game/animobj.h"

#include "game/animpoint.h"

// Initializes the animation frame to identity and sets flags to kAnimObjectInitialFlags (-2).
AnimObj::AnimObj(void) {
    frame.Identity();
    flags = kAnimObjectInitialFlags;
}

// Binds this object to a physics message block (passed as const char* rather than a string name).
void AnimObj::Bind(const void* msg) { PhysicsAddMessage((s32*)msg, &offset); }

// Uses the offset saved at binding to give this object's Set method its slot in the physics snapshot.
void AnimObj::Update(u8* data) { Set((const AnimSlot*)(data + offset)); }

// Copies the slot pose into the animation frame and uses its hint as the object's flags.
void AnimObj::Set(const AnimSlot* s) {
    frame = s->pose;
    flags = s->hint;
}

// Supplies the saved physics hint for the car and wheel shadow ground tests.
s16 AnimObj::Flags(void) { return flags; }

// Loads the named model and stores its handle before binding the physics message for animation updates.
AnimModel::AnimModel(const void* msg, const char* model) {
    this->model = mrModelLoad(model, 0, 0);
    Bind(msg);
}

// Releases the model loaded for a static track object after the derived destructor unlinks it.
AnimModel::~AnimModel(void) { mrModelUnload(model); }

// Unused whole-model draw. Static track objects supply their own rendering method.
void AnimModel::Draw(void) { DrawWholeModel(model, &frame); }

// Binds to the message block, clears the point and sets its sprite to -1.
AnimPoint::AnimPoint(const void* msg) {
    Bind(msg);
    memset(&point, 0, sizeof(point));
    point.sprite = -1;
}

// Draws model point.sprite at frame (nothing while it is -1) with point.size as the element mask; a non-zero
// point.color goes into a bone-vector word command (mrCreateBoneVectorWordCommand) passed as the mat argument.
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

// Applies the base pose and flags, then copies the entire PointSlot including sprite, size and color.
void AnimPoint::Set(const AnimSlot* s) {
    AnimObj::Set(s);
    point = static_cast<const PointSlot&>(*s);
}

// World teardown deletes the panel and mutable object markers without any extra cleanup for their embedded points.
AnimPoint::~AnimPoint(void) {}

// Every registered caster overrides this empty shadow draw.
void AnimObj::DrawShadow(void) {}

// Returns the dot product of the camera-to-frame displacement with the camera's z axis.
f32 AnimObj::Depth(void) {
    ValMatrix* camera = GetCameraMatrix();
    ValVec3 d;
    SubtractVec3(&d, frame.pos, camera->pos);
    return PSVECDotProduct(&d, &camera->rot.z);
}


// (WObj::Update/PostDraw are defined in world.cpp; AnimObj only inherits them.)

u8 gAnimPointColorTexBuffer[0x3C0];
