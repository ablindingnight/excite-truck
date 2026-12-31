// Shared inline helpers. Everything this unit defined itself was dead-stripped; what survives are the
// weak copies other units use: the GameMode base constructor and default virtuals, 3x3 rotation matrix
// and vector helpers, the ease curve, Lerp/Round, the colour packer and the sound stop helper.
// Nothing here calls out; amaster, crashmode, ppsys and others link these copies.
#include "game/matrixutil.h"
#include <math.h>
#include "game/common.h"
#include "game/modeinl.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mtx33.h"
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/sound.h"
#include "game/dot3.h"

// Nothing in this unit calls the shared helpers below, so their copies are written out here as weak functions.

// The race and tree-hit listener interfaces.
// The constructors below are stripped by the linker.
#include "game/carlisten.h"

#include "game/physlistener.h"
#include "game/gamemode.h"

// Wii only: unused constructors, which the linker strips.
// LongImpl/ShortImpl are placeholders with no defined virtuals, so a PC build would need their vtables; it gets the
// interface tables from boostman/treehit instead.
#ifdef __MWERKS__
class LongImpl : public IRaceListener {
public:
    LongImpl(void);
    virtual void Init(void);
    virtual void Start(void);
    virtual void Restart(void);
    virtual void Step(void);
    virtual void End(void);
};

class ShortImpl : public IHitListener {
public:
    ShortImpl(void);
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
};

// Empty constructor for a Metrowerks race listener class with no instance in the game source.
LongImpl::LongImpl(void) {}

// Unused constructor for an abstract Metrowerks hit listener. The linker strips it.
ShortImpl::ShortImpl(void) {}
#endif

// Stripped by the linker.
int fn_modeinl_Consts(f32 x) {
    return (x == -1.0f) + (x == -2.0f) + (x == 3.0f) + (x == 0.5f) + (x == 0.0f) + (x == 1.0f);
}

// Installs the GameMode vtable. The ring challenge factory calls this out-of-line constructor for freestyle.
DECL_WEAK GameMode::GameMode(void) {}



// a * b + c * d + e * f.
DECL_WEAK f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return e * f + (a * b + c * d); }

// Mat3Mul's body once more (mat3_inl.h). Including that header here would change the order of the linked functions.
static inline void MultiplyMat3(Mat3* pd, const Mat3* pa, const Mat3* pb) {
    Mat3& d = *pd;
    const Mat3& a = *pa;
    const Mat3& b = *pb;
    if (pd == pa || pd == pb) {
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

// Sets this from rotations about Y by y, X by x and Z by z, combined by matrix products.
DECL_WEAK void Mat3::SetEuler(f32 y, f32 x, f32 z) {
    Mat3 r;
    SetRotY(y);
    r.SetRotX(x);
    MultiplyMat3(this, &r, this);
    r.SetRotZ(z);
    MultiplyMat3(this, &r, this);
}

// RVec3's and ValMatrix's own members, given a body here under their link names. This file has five such copies
// (here and below); achview, ball, panelvol, ppsys and nine other units use them.
extern "C" {

// Constructs an RVec3 in the supplied storage from x, y and z.
DECL_WEAK void __ct__5RVec3Ffff(RVec3* out, f32 x, f32 y, f32 z) { out->Set(x, y, z); }

// Copy constructs a ValMatrix by copying the source rotation and position.
DECL_WEAK void __ct__9ValMatrixFRC9ValMatrix(ValMatrix* out, const ValMatrix* m) { *out = *m; }

}  // extern "C"

// An ease curve, odd in x: -1 below -1, 1 above 1, else 3x^2 - 2x^3 for positive x and its mirror for negative x.
DECL_WEAK f32 Ease(f32 x) {
    if (x < -1.0f) {
        return -1.0f;
    }
    if (x > 1.0f) {
        return 1.0f;
    }
    if (x > 0.0f) {
        return -2.0f * x * x * x + 3.0f * x * x;
    }
    return -2.0f * x * x * x - 3.0f * x * x;
}

// Asks the sound to stop and clears its restart flag.
void StopGameSound(GameSound* sound) {
    sound->stop = 1;
    sound->restart = 0;
}

// Packs the arguments from high byte to low. The stunt overlay passes alpha, red, green and blue in order.
u32 PackRgba(u8 r, u8 g, u8 b, u8 a) { return (r << 24) | (g << 16) | (b << 8) | a; }

// a at t = 0, b at t = 1; t is not clamped.
DECL_WEAK f32 Lerp(f32 a, f32 b, f32 t) { return a + t * (b - a); }

// Rounds to the nearest integer, halves away from zero.
int RoundToNearestInt(f32 x) { return x < 0.0f ? x - 0.5f : x + 0.5f; }

// Squares a float for the trophy view's direction calculation and the panel's basis check.
f32 SquareFloat(f32 x) { return x * x; }

// out = p in m's frame: subtract the origin, then dot with each axis. out may be p.
void InverseTransformPoint(ValVec3* out, const ValVec3& p, const ValMatrix* m) {
    out->x = p.x - m->pos.x;
    out->y = p.y - m->pos.y;
    out->z = p.z - m->pos.z;
    f32 x = Dot3(out->x, m->rot.x.x, out->y, m->rot.x.y, out->z, m->rot.x.z);
    f32 y = Dot3(out->x, m->rot.y.x, out->y, m->rot.y.y, out->z, m->rot.y.z);
    f32 z = Dot3(out->x, m->rot.z.x, out->y, m->rot.z.y, out->z, m->rot.z.z);
    out->x = x;
    out->y = y;
    out->z = z;
}

extern "C" {
// The copy constructor: the new vector is built where the caller wants the result.
DECL_WEAK RVec3 __ct__5RVec3FRC5RVec3(const RVec3* v) { return *v; }
}

// Sets m to a scale matrix (AchievementTrophyModel::Place scales the trophy by the UI scale with it).
void SetScaleMtx33(Mtx33* m, f32 x, f32 y, f32 z) {
    m->x.x = x;
    m->x.y = 0.0f;
    m->x.z = 0.0f;
    m->y.x = 0.0f;
    m->y.y = y;
    m->y.z = 0.0f;
    m->z.x = 0.0f;
    m->z.y = 0.0f;
    m->z.z = z;
}

extern "C" {
// Copies the source RVec3 into the destination vector.
DECL_WEAK void __as__5RVec3FRC5RVec3(RVec3* out, const RVec3* v) { *out = *v; }

// Leaves the matrix storage untouched on default construction.
DECL_WEAK void __ct__9ValMatrixFv(ValMatrix*) {}
}

// Returns zero by default for the intro draw hook, which all four arena modes override.
int GameMode::DrawIntro(int p) { return 0; }

// Empty replay overlay hook overridden by each arena mode.
void GameMode::DrawReplayOverlay(int p) {}

// Returns null for freestyle's RingChalMaster so InitDeity creates the standard task manager.
CSubTaskMgr* GameMode::CreateDeityTaskMgr(void) { return 0; }
