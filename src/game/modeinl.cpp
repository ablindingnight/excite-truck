// Shared inline helpers (0x80144504-0x80144E38). Everything this unit defined itself was dead-stripped;
// what survives are the weak copies other units use: the GameMode base constructor and a few of its
// default virtuals, 3x3 rotation matrix and vector helpers, the ease curve, Lerp/Round, the colour
// packer and the sound stop helper. Names are guesses.
// Nothing here calls out; amaster, crashmode, ppsys and others link these copies.
#include <math.h>
#include "game/common.h"
#include "game/modeinl.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mtx33.h"
#include "game/rvec.h"
#include "game/sound.h"
#include "game/vpos.h"
#include "game/camframe34.h"
#include "game/math_types.h"
#include "game/mathutil.h"


// These shared helpers keep retail weak binding through DECL_WEAK.
// Their original inline/header declaration context remains unproven.
f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);

// Mtx33: mtx33.h.
#include "game/mtx34.h"

// The race and tree-hit listener interfaces: this is the first unit that emits their weak all-pure (zeroed)
// vtables, so boostman/treehit and the rest link to these copies. The constructors below are stripped by the linker.
class IHitListener {
public:
    virtual void vf08(void) = 0;
    virtual void vf0C(void) = 0;
    virtual void vf10(void) = 0;
};

class IRaceListener {
public:
    virtual void vf08(void) = 0;
    virtual void vf0C(void) = 0;
    virtual void vf10(void) = 0;
    virtual void vf14(void) = 0;
    virtual void vf18(void) = 0;
};

// MWCC only: dead constructors whose vptr stores make this unit emit the two interface tables (retail strips them).
// LongImpl/ShortImpl are placeholders with no defined virtuals, so a PC build would need their vtables; it gets the
// interface tables from boostman/treehit instead.
#ifdef __MWERKS__
class LongImpl : public IRaceListener {
public:
    LongImpl(void);
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
};

class ShortImpl : public IHitListener {
public:
    ShortImpl(void);
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
};

LongImpl::LongImpl(void) {}

ShortImpl::ShortImpl(void) {}
#endif

// Stripped by the linker; keeps the constant pool in target order.
extern "C" int fn_modeinl_Consts(f32 x) {
    return (x == -1.0f) + (x == -2.0f) + (x == 3.0f) + (x == 0.5f) + (x == 0.0f) + (x == 1.0f);
}

class GameMode {
public:
    int DrawIntro(int p);
    void DrawReplayOverlay(int p);
    void* CreateDeityTaskMgr(void);
    GameMode(void);
    virtual ~GameMode(void);
};

DECL_WEAK GameMode::GameMode(void) {}

DECL_WEAK f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return e * f + (a * b + c * d); }


// d = a * b
static inline void MtxMul(Mtx33* dp, const Mtx33* ap, const Mtx33* bp) {
    Mtx33& d = *dp;
    const Mtx33& a = *ap;
    const Mtx33& b = *bp;
    if (dp == ap || dp == bp) {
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

DECL_WEAK void Mat3::SetEuler(f32 y, f32 x, f32 z) {
    f32 t[9];
    SetRotY(y);
    Mtx33* rx = (Mtx33*)t;
    rx->SetRotX(x);
    MtxMul(this, rx, this);
    Mtx33* rz = (Mtx33*)t;
    rz->SetRotZ(z);
    MtxMul(this, rz, this);
}



extern "C" {


VPos::VPos(f32 x, f32 y, f32 z) {
    this->x = x;
    this->y = y;
    this->z = z;
}

void CopyMatrix34(Mtx34* d, const Mtx34* s) { *d = *s; }

f32 SmoothStepSigned(f32 x) {
    if (x < -1.0f) {
        return -1.0f;
    }
    if (x > 1.0f) {
        return 1.0f;
    }
    if (x > 0.0f) {
        return x * (x * -2.0f * x) + x * 3.0f * x;
    }
    return x * (x * -2.0f * x) - x * 3.0f * x;
}

void StopGameSound(GameSound* s) {
    s->stop = 1;
    s->restart = 0;
}

u32 PackRgba(u8 r, u8 g, u8 b, u8 a) { return (r << 24) | (g << 16) | (b << 8) | a; }

f32 LerpFloat(f32 a, f32 b, f32 t) { return a + t * (b - a); }

int RoundToNearestInt(f32 x) { return x < 0.0f ? x - 0.5f : x + 0.5f; }

f32 SquareFloat(f32 x) { return x * x; }

// out = p in m's frame: subtract the origin, then dot with each axis. out may be p.
void InverseTransformPoint(Vec3* out, const Vec3* p, const RMtx* m) {
    out->x = p->x - m->pos.x;
    out->y = p->y - m->pos.y;
    out->z = p->z - m->pos.z;
    f32 x = Dot3(out->x, m->rot.x.x, out->y, m->rot.x.y, out->z, m->rot.x.z);
    f32 y = Dot3(out->x, m->rot.y.x, out->y, m->rot.y.y, out->z, m->rot.y.z);
    f32 z = Dot3(out->x, m->rot.z.x, out->y, m->rot.z.y, out->z, m->rot.z.z);
    out->x = x;
    out->y = y;
    out->z = z;
}

#include "game/w3.h"
void fn_80144D64(W3* d, const W3* s) { *d = *s; }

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

void CopyVec3(Vec3* d, const Vec3* s) {
    d->x = s->x;
    d->y = s->y;
    d->z = s->z;
}

CamFrame34::CamFrame34(void) {}

int GameMode::DrawIntro(int p) { return 0; }

void GameMode::DrawReplayOverlay(int p) {}

void* GameMode::CreateDeityTaskMgr(void) { return 0; }

}  // extern "C"

