// Animated world objects (0x801EAB2C-0x801EAFD4): objects bound to the physics state packet by a message block
// (a tag word, a size word, then the object's own data). AnimObj::Bind adds the block to the physics init
// stream (PhysicsAddMessage) and keeps its offset in the packet; each update copies the pose (and flags)
// from there. A model object (AnimModel) draws a loaded model at the pose; a point object (AnimPoint) draws
// a sprite. Base class of the drawable world objects. Names are guesses.
// Talks to: physics (init stream and packet), model, carmodel.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/vecmatrix.h"
#include <revolution/MTX/vec.h>
#include <revolution/MTX/mtxtypes.h>  // Vec

extern "C" {
void* memset(void* dst, int c, size_t n);
void PhysicsAddMessage(s32* data, s32* pos);  // physics.cpp: adds the block to the init stream, returns its packet offset
void* mrModelLoad(const char* name, int a, int b);  // load a model
void mrModelUnload(void* model);
void DrawWholeModel(void* model, const void* frame);
void DrawModelMasked(s32 sprite, const void* frame, s32 tex, s32 size);
void MarkBoneMgrDirty(void);
s32 fn_802C7A40(int a, void* buf, int size, int b, const void* src, int c);
}

extern const s16 lbl_80562E28;  // no flags
extern u8 gAnimPointColorTexBuffer[];

// Camera: vecmatrix.h's VecMatrix.
extern "C" VecMatrix* GetCameraMatrix(void);

#include "game/animslot.h"

struct PointSlot {
    VecMatrix frame;    // offset 0x0
    s16 flags;      // offset 0x30
    s32 sprite;     // offset 0x34
    s32 size;       // offset 0x38
    u32 color;      // offset 0x3C
};

// The world object base (world.cpp); its empty Update/PostDraw live there.
class WObj {
public:
    virtual ~WObj(void) {}
    virtual void Update(void);    // 0xC
    virtual void Draw(void) = 0;  // 0x10
    virtual void PostDraw(void);  // 0x14
};

// The object's frame: a VecMatrix that starts as the identity (name unproven).
struct AnimFrame : VecMatrix {
    AnimFrame(void) { SetIdentity(); }
    void SetIdentity(void) {
        basis[0].x = 1.0f;
        basis[0].y = 0.0f;
        basis[0].z = 0.0f;
        basis[1].x = 0.0f;
        basis[1].y = 1.0f;
        basis[1].z = 0.0f;
        basis[2].x = 0.0f;
        basis[2].y = 0.0f;
        basis[2].z = 1.0f;
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
    }
    AnimFrame& operator=(const VecMatrix& m) {
        VecMatrix::operator=(m);
        return *this;
    }
};

class AnimObj : public WObj {
public:
    AnimObj(void);
    virtual ~AnimObj(void) {}
    virtual void Draw(void) = 0;
    virtual f32 Depth(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* s);
    void Bind(const char* msg);
    void Update(u8* data);
    s16 Flags(void);

    AnimFrame frame;  // offset 0x4
    s32 offset;   // offset 0x34
    s16 flags;    // offset 0x38
};

class AnimModel : public AnimObj {
public:
    AnimModel(const char* msg, const char* model);
    virtual ~AnimModel(void);
    virtual void Draw(void);

    void* model;  // offset 0x3C
};

class AnimPoint : public AnimObj {
public:
    AnimPoint(const char* msg);
    virtual ~AnimPoint(void);
    virtual void Draw(void);
    virtual void Set(const AnimSlot* s);

    PointSlot point;  // offset 0x3C
};

AnimObj::AnimObj(void) {
    frame.SetIdentity();
    flags = lbl_80562E28;
}

// msg is a message block, not a name; retail's symbol (Bind__7AnimObjFPCc) shows it travels as const char*.
void AnimObj::Bind(const char* msg) { PhysicsAddMessage((s32*)msg, &offset); }

void AnimObj::Update(u8* data) { Set((const AnimSlot*)(data + offset)); }

void AnimObj::Set(const AnimSlot* s) {
    frame = s->frame;
    flags = s->flags;
}

s16 AnimObj::Flags(void) { return flags; }

AnimModel::AnimModel(const char* msg, const char* model) {
    this->model = mrModelLoad(model, 0, 0);
    Bind(msg);
}

AnimModel::~AnimModel(void) { mrModelUnload(model); }

void AnimModel::Draw(void) { DrawWholeModel(model, &frame); }

AnimPoint::AnimPoint(const char* msg) {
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
        tex = fn_802C7A40(1, gAnimPointColorTexBuffer, 0x50, 1, src, 2);
    }
    DrawModelMasked(point.sprite, &frame, tex, point.size);
}

void AnimPoint::Set(const AnimSlot* s) {
    AnimObj::Set(s);
    point = *(const PointSlot*)s;
}

AnimPoint::~AnimPoint(void) {}

void AnimObj::DrawShadow(void) {}

f32 AnimObj::Depth(void) {
    VecMatrix* c = GetCameraMatrix();
    Vec d;
    d.x = frame.origin.x - c->origin.x;
    d.y = frame.origin.y - c->origin.y;
    d.z = frame.origin.z - c->origin.z;
    return PSVECDotProduct(&d, &c->basis[2]);
}


// (WObj::Update/PostDraw are defined in world.cpp; AnimObj only inherits them.)

// .bss owned by this unit (0x80488228-0x804885E8).
u8 gAnimPointColorTexBuffer[0x3C0];
