// Puts trucks, loose wheels, shed body panels and track obstacles where physics says to draw them.
// At setup each object sends its type, the length of its message and any starting details to the simulation.
// The game remembers where to find each object's latest position and orientation for drawing.
// Truck and wheel shadows pass along a ground hint, but the ground check clears the hint without using it.
// An obstacle loads a model here and releases it on removal. The obstacle chooses its own parts to draw.
// Race setup reserves 12 places for shed panels. Each panel draws the selected parts of the truck model
// at the panel's own position and angle. The game passes along the truck's colour unless it is zero.
// Panels without a model stay hidden. The 64 places reserved for broken sign pieces stay empty in the US game.
// Talks to: world, physics, phystask, carmodel, wheelmod, trackobj, panelvol, mutphob, model, bonemgr.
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


// By default these objects do nothing during the ordinary world update or the step after drawing.
#include "game/animobj.h"

#include "game/animpoint.h"

// Initializes the animation frame to identity and sets flags to kAnimObjectInitialFlags (-2).
AnimObj::AnimObj(void) {
    frame.Identity();
    flags = kAnimObjectInitialFlags;
}

// Sends the object's setup message to physics and saves where to find the object's drawing data.
void AnimObj::Bind(const void* msg) { PhysicsAddMessage((s32*)msg, &offset); }

// Finds this object's drawing data at the saved byte offset and lets the object read its part of the snapshot.
void AnimObj::Update(u8* data) { Set((const AnimSlot*)(data + offset)); }

// Copies the position, orientation and ground hint from physics.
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

// Unused: would draw the whole model. Track obstacles choose which parts to show instead.
void AnimModel::Draw(void) { DrawWholeModel(model, &frame); }

// Binds to the message block, clears the point and sets its sprite to -1.
AnimPoint::AnimPoint(const void* msg) {
    Bind(msg);
    memset(&point, 0, sizeof(point));
    point.sprite = -1;
}

// Skips a panel with no model. Otherwise draws the selected truck parts at the panel's position and angle.
// When the truck colour is zero, the game sends no extra colour for the panel.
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


// The ordinary world update does nothing here. A separate step reads the drawing data from physics.

u8 gAnimPointColorTexBuffer[0x3C0];
