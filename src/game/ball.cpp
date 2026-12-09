// Ball (0x8017D378-0x8017EB80): the "Ball" physics object, a rigid sphere (BallStrings::VolumeName()) parked under the
// track per car. A player drops or throws it (BallStrings::Arming() -> "Press" status), and it explodes on a hard enough
// hit, pushing every body within range away (BallStrings::ExplodeSound()). Also registered as a status/input listener for
// its car. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/lerpmtx.h"
#include "game/sqrtf.h"
#include "game/spot.h"
#include "game/sound.h"
#include "game/raceopts.h"
#include "game/collshape.h"
#include "game/rmtx.h"
#include "game/camframe34.h"
#include "game/vpos.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/tscale.h"
#include "game/phobnode.h"

extern "C" {
double sqrt(double x);
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
void AppendPhysEvent(int type, const void* data, int size);  // post event
void ResetGroundHint(s16* h);
int SnapToGroundWithHint(s16* h, const f32* pos);
void AddAssocEntry(void* l, int car, int a);  // register listener
void RemoveAssocValue(void* l);                  // unregister listener
f32 PSVECDotProduct(const RVec3* a, const RVec3* b);
void PSVECNormalize(const RVec3* src, RVec3* dst);
}

// The 2D vector Spot::From takes (game/spot.h declares it), with its out-of-line empty constructor (as in xlobj).
class Vec2 {
public:
    Vec2(void);
    f32 x, y;
};

extern "C" void SetRMtxIdentity(RMtx* m);

void* operator new(size_t size, const char* tag);

extern u32 gGameFlags;
extern f32 gPhysicsTime;    // time
extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

inline bool DbgFlag(u32 m) {
    int r = 0;
    if ((gGameFlags & 1) && (gGameFlags & m)) {
        r = 1;
    }
    return r;
}

struct BTrackStart {
    u8 pad0[0x1C];
    f32* xz;  // offset 0x1C
};

struct BTrack {
    u8 pad0[0x2C];
    BTrackStart* start;  // offset 0x2C
};


struct BRacerInfo {
    u8 pad0[0x24];
    s32 f24;  // offset 0x24
};

class BRacer {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual BRacerInfo* vf10(void);
    virtual void vf14(void);
    virtual struct BPath* vf18(void);
};

struct BPathPt {
    f32 x;   // offset 0x0
    f32 z;   // offset 0x4
    f32 dx;  // offset 0x8
    f32 dz;  // offset 0xC
    u8 pad10[0x4];
    BPathPt* next;  // offset 0x14
    f32 len;        // offset 0x18
    u8 pad1C[0xC];
    f32 width;  // offset 0x28
};

struct BVec2 {
    BVec2(void) {}
    BVec2(f32 a, f32 b) {
        x = a;
        z = b;
    }
    f32 x;
    f32 z;
};

struct BPathPos {
    BPathPos(const BPathPos& o) {
        pt = o.pt;
        t = o.t;
        f8 = o.f8;
    }
    BPathPt* pt;  // offset 0x0
    f32 t;        // offset 0x4
    s32 f8;       // offset 0x8
    void Advance(f32 d) {
        while (d > pt->len) {
            d -= pt->len;
            pt = pt->next;
        }
    }
    f32 Width(void) const { return pt->width + t * (pt->next->width - pt->width); }
    void Place(f32* xz, f32 off) const {
        BVec2 dir;
        f32 inv;
        xz[0] = Lerp(pt->x, pt->next->x, t);
        xz[1] = Lerp(pt->z, pt->next->z, t);
        dir.x = Lerp(pt->dx, pt->next->dx, t);
        dir.z = Lerp(pt->dz, pt->next->dz, t);
        inv = 1.0f / (f32)sqrt(dir.x * dir.x + dir.z * dir.z);
        dir.x *= inv;
        dir.z *= inv;
        {
            f32 t = dir.x;
            dir.x = dir.z;
            dir.z = -t;
        }
        xz[0] += dir.x * off;
        xz[1] += dir.z * off;
    }
};

struct BPath {
    u8 pad0[0x4];
    BPathPos pos;  // offset 0x4
};

extern "C" {
BTrack* GetUtilCenterline(void);
RaceCarRec* GetRaceCarRec(int id);
BRacer* GetDeityCarByIndex(int id);
}

class BSound {
public:
    virtual ~BSound(void);  // Sound family: destructor at 0x08
    u8 pad4[0x4];
    f32 vol;  // offset 0x8
    u8 padC[0x49 - 0xC];
    u8 playing;  // offset 0x49
    u8 stop;     // offset 0x4A
    u8 loop;     // offset 0x4B
    u8 f4C;      // offset 0x4C
    u8 dirty;    // offset 0x4D
    void SetVol(f32 v) {
        if (v != vol) {
            dirty = 1;
            vol = v;
        }
    }
    void Play(void) {
        playing = 1;
        loop = 0;
        stop = 0;
    }
    void Loop(void) {
        stop = 0;
        loop = 1;
        playing = 1;
    }
    void Stop(void) {
        stop = 1;
        f4C = 0;
    }
};

extern "C" BSound* Create3DSound(const char* name, int prio, const RVec3* vel, const RVec3* pos);

struct RPacket;

struct BallDesc : public RigidDesc {
    s32 car;        // offset 0x18
    u8 pad1C[0x4];
    f32 radius;     // offset 0x20
    f32 stiff;      // offset 0x24
    f32 stiffK;     // offset 0x28
    f32 skin;       // offset 0x2C
    u8 explodable;  // offset 0x30
    u8 pad31[3];
    RVec3 launch;   // offset 0x34
};

struct RPacket;


class IBallListener {
public:
    virtual void Input(RigidBody* src, u8* pressed) = 0;  /* NOTE (natural form, user-approved 2026-12-01): this unit emits a dead weak table the retail linker strips, as retail did; main.dol is byte-identical, only this object's .data score in objdiff drops. */
    virtual void Status(const char** text, u8* flash) = 0;
    virtual bool GetPos(f32* xz, f32* vxz) = 0;
};

struct BallStrings {
    static inline const char* ExplodeSound() { return "explode.sfx"; }
    static inline const char* RollSound() { return "chkroll.sfx"; }
    static inline const char* StartSound() { return "chkstart.sfx"; }
    static inline const char* VolumeName() { return "ball-volume"; }
    static inline const char* Exploded() { return "Exploded"; }
    static inline const char* Unknown() { return "UNK"; }
    static inline const char* Pressed() { return "Press  "; }
    static inline const char* Arming() { return "Arming"; }
};

class Ball : public RigidBody, public IBallListener {
public:
public:
    Ball(void) {}
    virtual void Init(BodyDesc* d);
    virtual ~Ball(void);
    virtual void Reset(void);
    void Rehome(void);
    void CheckBounds(void);
    void TryDrop(void);
    void Drop(void);
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, void* contact);
    virtual void Status(const char** text, u8* flash);
    virtual void Input(RigidBody* src, u8* pressed);
    virtual bool GetPos(f32* xz, f32* vxz);
    void Launch(const RMtx* m, const RVec3* v, s16 h, f32 k);
    f32 DropHeight(void);
    void PickDrop(f32* xz, s16* h);
    s32 state;          // offset 0x1F0
    f32 timer;          // offset 0x1F4
    s32 car;            // offset 0x1F8
    u8 resetPending;    // offset 0x1FC
    u8 explodable;      // offset 0x1FD
    u8 active;          // offset 0x1FE
    RVec3 startPos;     // offset 0x200
    RVec3 explPos;      // offset 0x20C
    BSound* sndStart;   // offset 0x218
    BSound* sndRoll;    // offset 0x21C
    BSound* sndExpl;    // offset 0x220
    RVec3 launch;       // offset 0x224
};

extern const u32 lbl_8055E4A0 = ARGB(0xFF, 0xFF, 0, 0);
extern const u32 lbl_8055E4A4 = ARGB(0xFF, 0xFF, 0, 0);
static MenuItem lbl_804348C0;
extern const u32 lbl_8055E4A8 = ARGB(0x7F, 0, 0, 0);

extern "C" f32 fn_8017D378(void) { return gPhysicsTime; }

RVec3 Home(int car) {
    BTrack* t = GetUtilCenterline();
    f32* p = t->start->xz;
    RVec3 v;
    v.x = p[0];
    v.y = 0.0f;
    v.z = p[1];
    v.y = -1000.0f + (f32)(car * 2);
    return v;
}


extern "C" void PushNearbyBodies(f32 r, f32 force, const RVec3* c, RigidBody* self, int car) {
    RaceCarRec* by = GetRaceCarRec(car);
    PhobCell* cells[5];
    int n = 5;
    void FindCellNeighbors(PhobCell** out, int* n, const RVec3* c);
    FindCellNeighbors(cells, &n, c);
    PhobIter it(cells);
    for (int i = 0; i < n; it.w++, i++) {
        for (it.nd = (*it.w)->head; it.nd; it.nd = it.nd->next) {
            RigidBody* b = it.nd->phob->IsRigidBody() ? (RigidBody*)it.nd->phob : 0;
            if (b) {
                RVec3 d;
                d.x = c->x - b->mtx.pos.x;
                d.y = c->y - b->mtx.pos.y;
                d.z = c->z - b->mtx.pos.z;
                f32 d2 = PSVECDotProduct(&d, &d);
                if (d2 < r * r && d2 > 0.0001f) {
                    f32 fall;
                    RVec3 at;
                    RVec3 imp;
                    f32 k;
                    if (b == self) {
                        fall = 1.0f;
                    } else {
                        fall = 1.0f - SqrtF(d2) / r;
                    }
                    PSVECNormalize(&d, &d);
                    at.x = b->mtx.pos.x + d.x;
                    at.y = b->mtx.pos.y + d.y;
                    at.z = b->mtx.pos.z + d.z;
                    f32 rnd = GetRandomFloatInRange(3, -0.2f, 0.2f);
                    at.x += b->mtx.rot.x.x * rnd;
                    at.y += b->mtx.rot.x.y * rnd;
                    at.z += b->mtx.rot.x.z * rnd;
                    rnd = GetRandomFloatInRange(3, -0.2f, 0.2f);
                    at.x += b->mtx.rot.z.x * rnd;
                    at.y += b->mtx.rot.z.y * rnd;
                    at.z += b->mtx.rot.z.z * rnd;
                    d.y -= 0.15f;
                    imp.x = d.x * (-fall * force);
                    f32 yv = d.y;
                    imp.y = (-fall * force) * yv;
                    imp.z = d.z * (-fall * force);
                    b->Push(0, 0, (const RVec3*)&imp, (const RVec3*)&at, 1001, 0, by, 1.0f);
                }
            }
        }
    }
}

extern "C" Ball* CreateBall(void) { return new ("Ball") Ball; }

void Ball::Init(BodyDesc* desc) {
    BallDesc* d = static_cast<BallDesc*>(desc);
    RigidBody::Init(desc);
    f32 kk = d->stiffK;
    f32 skin = d->skin;
    f32 radius = In(d->radius);
    f32 k = Lbf(d->stiff) / 0.0254f;
    f32 stiff = k * (kk * kk);
    RVec3 c(0.0f, 0.0f, 0.0f);
    car = d->car;
    mtx.pos = Home(car);
    CollVolume::Transform();
    explodable = d->explodable;
    launch = d->launch;
    SphereShape* s = new (BallStrings::VolumeName()) SphereShape(this, &mtx, stiff, skin, radius, c);
    s->SetSurface(1001);
    AddShape(s);
    b1E8 = 1;
    b1E9 = 0;
    resetPending = 1;
    active = 0;
    AddAssocEntry((IBallListener*)this, car, 0);
    startPos = mtx.pos;
    explPos = mtx.pos;
    sndStart = Create3DSound(BallStrings::StartSound(), 5, &vel, &startPos);
    sndRoll = Create3DSound(BallStrings::RollSound(), 8, &vel, &mtx.pos);
    sndExpl = Create3DSound(BallStrings::ExplodeSound(), 5, &vel, &explPos);
}

Ball::~Ball(void) {
    RemoveAssocValue((IBallListener*)this);
    if (sndExpl) {
        delete (Sound3D*)sndExpl;
    }
    if (sndRoll) {
        delete (Sound3D*)sndRoll;
    }
    if (sndStart) {
        delete (Sound3D*)sndStart;
    }
}

void Ball::Reset(void) {
    RigidBody::Reset();
    mtx.pos = Home(car);
    CollVolume::Transform();
    b1E9 = 0;
    if (DbgFlag(8)) {
        state = 0;
        timer = fn_8017D378() + 1.5f;
    }
    resetPending = 0;
    active = 0;
}

void Ball::OnHit(const RVec3* force, const RVec3* at, int kind, void* contact) {
    if (active && explodable) {
        if ((kind >= 100 || DbgFlag(0x90)) && kind < 1000) {
            struct {
                RVec3 pos;
                RVec3 vel;
            } ev;
            ev.pos = mtx.pos;
            ev.vel = vel;
            AppendPhysEvent(8, &ev, sizeof(ev));
            PushNearbyBodies(5.0f, 17500.0f, &mtx.pos, static_cast<RigidBody*>(contact), car);
            if (sndRoll) {
                sndRoll->Stop();
            }
            if (sndExpl) {
                explPos = mtx.pos;
                sndExpl->SetVol(1.0f);
                sndExpl->Play();
            }
            active = 0;
            resetPending = 1;
        }
    }
    RigidBody::OnHit(force, at, kind, contact);
}

inline void Ball::Drop(void) {
    s16 h;
    Vec2 xz;
    f32 up;
    PickDrop(&xz.x, &h);
    CamFrame34 m;
    SetRMtxIdentity(&m);
    ((Spot*)&m.pos)->From(xz);
    up = DropHeight();
    f32 base = GetRaceCarRec(car)->Mtx()->pos.y;
    m.pos.y = base + up;
    VPos v(0.0f, 0.0f, 0.0f);
    Launch(&m, &v, h, 0.0f);
}

inline void Ball::TryDrop(void) {
    if (!active && DbgFlag(0x80)) {
        if (GetDeityCarByIndex(car)->vf10()->f24 == 0) {
            Drop();
        }
    }
}

inline void Ball::CheckBounds(void) {
    RVec3 p = mtx.pos;
    if (!SnapToGroundWithHint(hint, &p.x)) {
        resetPending = 1;
    }
}

inline void Ball::Rehome(void) {
    mtx.pos = Home(car);
    CollVolume::Transform();
}

void Ball::Update(void) {
    if (resetPending) {
        RigidBody::Reset();
        Rehome();
        b1E9 = 0;
        resetPending = 0;
    }
    if (state == 0 && timer < fn_8017D378()) {
        u32 model = GetRaceCarRec(car)->type;
        int st = 1;
        if (model == 'ACAR') {
            st = 2;
        }
        state = st;
    }
    if (!DbgFlag(0x88)) {
        mtx.pos = Home(car);
        CollVolume::Transform();
        vel.Set(0.0f, 0.0f, 0.0f);
    }
    TryDrop();
    CheckBounds();
    RigidBody::Update();
}

inline void Rotate(RVec3* out, const RMtx* m, const RVec3* v) {
    if (out == v) {
        f32 x = Dot3(v->x, m->rot.x.x, v->y, m->rot.y.x, v->z, m->rot.z.x);
        f32 y = Dot3(v->x, m->rot.x.y, v->y, m->rot.y.y, v->z, m->rot.z.y);
        f32 z = Dot3(v->x, m->rot.x.z, v->y, m->rot.y.z, v->z, m->rot.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(v->x, m->rot.x.x, v->y, m->rot.y.x, v->z, m->rot.z.x);
        out->y = Dot3(v->x, m->rot.x.y, v->y, m->rot.y.y, v->z, m->rot.z.y);
        out->z = Dot3(v->x, m->rot.x.z, v->y, m->rot.y.z, v->z, m->rot.z.z);
    }
}

void Ball::Launch(const RMtx* in, const RVec3* v, s16 h, f32 k) {
    RVec3 p;
    fn_8017D378();
    avel.Set(0.0f, 0.0f, 0.0f);
    hint[0] = h;
    b1E9 = 1;
    RMtx m = *in;
    Rotate(&p, &m, &launch);
    p += m.pos;
    m.pos = p;
    mtx = m;
    CollVolume::Transform();
    if (DbgFlag(0x80)) {
        vel.Set(0.0f, -2.0f * 9.81f, 0.0f);
    } else if (DbgFlag(0x10)) {
        RVec3 d;
        TScale(&d, &m.rot.z, 0.707f);
        TAddSTo(&d, &m.rot.y, 0.707f * 0.7f);
        TScale(&vel, &d, (128.0f / 3.6f) * k);
        vel += *v;
    } else {
        f32 s = 40.0f * k;
        vel.x = v->x + mtx.rot.z.x * s;
        vel.y = v->y + mtx.rot.z.y * s;
        vel.z = v->z + mtx.rot.z.z * s;
        if (DbgFlag(8)) {
            state = 0;
            timer = fn_8017D378() + 1.5f;
        }
    }
    active = 1;
    resetPending = 0;
    if (sndStart) {
        startPos = p;
        sndStart->SetVol(1.0f);
        sndStart->Play();
    }
    if (sndRoll) {
        sndRoll->SetVol(1.0f);
        sndRoll->Loop();
    }
}

f32 Ball::DropHeight(void) { return 60.0f; }

extern "C" void SetRMtxIdentity(RMtx* m) {
    m->rot.x.x = 1.0f;
    m->rot.x.y = 0.0f;
    m->rot.x.z = 0.0f;
    m->rot.y.x = 0.0f;
    m->rot.y.y = 1.0f;
    m->rot.y.z = 0.0f;
    m->rot.z.x = 0.0f;
    m->rot.z.y = 0.0f;
    m->rot.z.z = 1.0f;
    m->pos.x = 0.0f;
    m->pos.y = 0.0f;
    m->pos.z = 0.0f;
}

/* Helper name unproven: position k seconds ahead along the body velocity. */
static inline RVec3 PredictPos(const RigidBody* b, f32 k) {
    RVec3 p;
    p.x = b->mtx.pos.x + b->vel.x * k;
    p.y = b->mtx.pos.y + b->vel.y * k;
    p.z = b->mtx.pos.z + b->vel.z * k;
    return p;
}

void Ball::PickDrop(f32* xz, s16* h) {
    if (GetPhysicsRaceOpts()->type & 0x10000) {
        RigidBody* b = (RigidBody*)GetRaceCarRec(car);
        RVec3 p = PredictPos(b, 2.0f);
        f32 c = 10.0f;
        p += RVec3(GetRandomFloatInRange(4, -c, c), 0.0f, GetRandomFloatInRange(4, -c, c));
        xz[0] = p.x;
        xz[1] = p.z;
        ResetGroundHint(h);
    } else {
        BPath* path = GetDeityCarByIndex(car)->vf18();
        f32 d = GetRandomFloatInRange(4, 50.0f, 80.0f);
        BPathPos pp = path->pos;
        while (d > pp.pt->len) {
            d -= pp.pt->len;
            pp.pt = pp.pt->next;
        }
        f32 ppT = pp.t;
        f32 w = pp.pt->width + ppT * (pp.pt->next->width - pp.pt->width);
        f32 off = GetRandomFloatInRange(4, -w / 2.0f, w / 2.0f);
        pp.Place(xz, off);
        RVec3 p;
        p.x = xz[0];
        p.y = 0.0f;
        p.z = xz[1];
        ResetGroundHint(h);
        if (!SnapToGroundWithHint(h, &p.x)) {
            pp.Place(xz, 0.0f);
            ResetGroundHint(h);
        }
    }
}

// The ball's draw state in the frame buffer (Ball::FillDrawState writes it). Name unproven.
struct BallPose {
    RMtx mtx;   // offset 0x0
    s16 hint;   // offset 0x30
    u8 active;  // offset 0x32
};

void Ball::FillDrawState(u8* buf) {
    BallPose* o = (BallPose*)(buf + a8);
    if ((f32)__fabs(gPhysicsTickAlpha - 1.0f) <= __float_epsilon[0]) {
        o->mtx = world;
    } else {
        RMtx t;
        LerpMtx(&t, &prev, &world, gPhysicsTickAlpha);
        o->mtx = t;
    }
    o->hint = hint[0];
    ((BallPose*)(buf + a8))->active = active;
}

bool Ball::GetPos(f32* xz, f32* vxz) {
    if (active) {
        xz[0] = mtx.pos.x;
        xz[1] = mtx.pos.z;
        vxz[0] = vel.x;
        vxz[1] = vel.z;
        return true;
    }
    return false;
}

void Ball::Status(const char** text, u8* flash) {
    switch (state) {
    case 0:
        *text = BallStrings::Arming();
        *flash = 0;
        return;
    case 3:
        *text = BallStrings::Exploded();
        *flash = 0;
        return;
    case 1:
        *text = 0;
        *flash = 0;
        return;
    case 2:
        *text = BallStrings::Pressed();
        *flash = 1;
        return;
    default:
        *text = BallStrings::Unknown();
        *flash = 0;
        return;
    }
}

void Ball::Input(RigidBody* src, u8* pressed) {
    switch (state) {
    case 1:
        if (!*pressed) {
            state = 2;
        }
        break;
    case 2:
        if (*pressed) {
            Launch(src->World(), src->Vel(), *src->Hint(), 1.0f);
            if (DbgFlag(8)) {
                state = 0;
                timer = fn_8017D378() + 1.5f;
            }
        }
        break;
    }
}

inline const s16* CollVolume::Hint(void) { return hint; }
inline const RVec3* RigidBody::Vel(void) { return &vel; }
inline const RMtx* CollVolume::World(void) { return &world; }
