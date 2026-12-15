// Ball (0x8017D378-0x8017EB80): the "Ball" physics object, a rigid sphere (BallStrings::VolumeName()) parked under the
// track per car. A player drops or throws it (BallStrings::Arming() -> "Press" status), and it explodes on a hard enough
// hit, pushing every body within range away (BallStrings::ExplodeSound()). Also registered as a status/input listener for
// its car. Names are guesses apart from the strings.
#include "game/lerpmtx.h"
#include "game/idealline.h"

#include "game/vecmul.h"
#include "game/common.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/ground.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/menu.h"
#include "game/halfblack.h"

#include "game/sqrtf.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/sound.h"
#include "game/raceopts.h"
#include "game/collshape.h"
#include "game/rmtx.h"
#include "game/rvec.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/tscale.h"
#include "game/tadds.h"
#include "game/phobnode.h"
#include <math.h>

extern "C" {
int SnapToGroundWithHint(s16* h, const f32* pos);
void AddAssocEntry(void* l, int car, int a);  // register listener
void RemoveAssocValue(void* l);                  // unregister listener
f32 PSVECDotProduct(const RVec3* a, const RVec3* b);
void PSVECNormalize(const RVec3* src, RVec3* dst);
}

extern "C" inline void SetRMtxIdentity(ValMatrix* m) {
    m->Identity();
}

extern "C" f32 GetBallPhysicsTime(void);
RVec3 Home(int car);

void* operator new(size_t size, const char* tag);

extern f32 gPhysicsTime;    // time
extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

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
RaceCarRec* GetRaceCarRec(int id);
BRacer* GetDeityCarByIndex(int id);
}

extern "C" Sound3D* Create3DSound(const char* name, int cls, ValVec3* vel, ValVec3* pos);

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
    Ball(void) {}
    virtual void Init(BodyDesc* d);
    virtual ~Ball(void);
    virtual void Reset(void);
    void Rehome(void) {
        mtx.pos = Home(car);
        CollVolume::Transform();
    }
    void CheckBounds(void) {
        RVec3 position = mtx.pos;
        if (!SnapToGroundWithHint(hint, &position.x)) {
            resetPending = 1;
        }
    }
    void Drop(void) {
        s16 h;
        V2C xz;
        f32 up;
        PickDrop(&xz.x, &h);
        ValMatrix frame;
        SetRMtxIdentity(&frame);
        ((Spot*)&frame.pos)->From(xz);
        up = DropHeight();
        f32 base = GetRaceCarRec(car)->Mtx()->pos.y;
        frame.pos.y = base + up;
        RVec3 v(0.0f, 0.0f, 0.0f);
        Launch(&frame, &v, h, 0.0f);
    }
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, void* contact);
    virtual void Status(const char** text, u8* flash);
    virtual void Input(RigidBody* src, u8* pressed);
    virtual bool GetPos(f32* xz, f32* vxz);
    void Launch(const ValMatrix* in, const RVec3* v, s16 ground_hint, f32 speed_scale) {
        RVec3 p;
        GetBallPhysicsTime();
        avel.Set(0.0f, 0.0f, 0.0f);
        hint[0] = ground_hint;
        ground_collision_enabled = 1;
        ValMatrix m = *in;
        MulVecM(&p, &launch, &m.rot);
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
            TScale(&vel, &d, (128.0f / 3.6f) * speed_scale);
            vel += *v;
        } else {
            f32 s = 40.0f * speed_scale;
            vel.x = v->x + mtx.rot.z.x * s;
            vel.y = v->y + mtx.rot.z.y * s;
            vel.z = v->z + mtx.rot.z.z * s;
            if (DbgFlag(8)) {
                state = 0;
                timer = GetBallPhysicsTime() + 1.5f;
            }
        }
        active = 1;
        resetPending = 0;
        if (sndStart) {
            startPos = p;
            sndStart->SetVolume(1.0f);
            sndStart->Play();
        }
        if (sndRoll) {
            sndRoll->SetVolume(1.0f);
            sndRoll->PlayLoop();
        }
    }
    f32 DropHeight(void) { return 60.0f; }
    void PickDrop(f32* xz, s16* h) {
        if (GetPhysicsRaceOpts()->type & 0x10000) {
            RigidBody* car_body = (RigidBody*)GetRaceCarRec(car);
            RVec3 p;
            TAddS(&p, &car_body->mtx.pos, &car_body->vel, 2.0f);
            f32 spread = 10.0f;
            p += RVec3(GetRandomFloatInRange(4, -spread, spread), 0.0f, GetRandomFloatInRange(4, -spread, spread));
            xz[0] = p.x;
            xz[1] = p.z;
            ResetGroundHint(h);
        } else {
            BPath* path = GetDeityCarByIndex(car)->vf18();
            f32 distance = GetRandomFloatInRange(4, 50.0f, 80.0f);
            BPathPos pp = path->pos;
            while (distance > pp.pt->len) {
                distance -= pp.pt->len;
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
    void LaunchFrom(RigidBody* src) { Launch(src->World(), src->Vel(), *src->Hint(), 1.0f); }
    s32 state;          // offset 0x1F0
    f32 timer;          // offset 0x1F4
    s32 car;            // offset 0x1F8
    u8 resetPending;    // offset 0x1FC
    u8 explodable;      // offset 0x1FD
    u8 active;          // offset 0x1FE
    RVec3 startPos;     // offset 0x200
    RVec3 explPos;      // offset 0x20C
    Sound3D* sndStart;   // offset 0x218
    Sound3D* sndRoll;    // offset 0x21C
    Sound3D* sndExpl;    // offset 0x220
    RVec3 launch;       // offset 0x224
};

extern "C" f32 GetBallPhysicsTime(void) { return gPhysicsTime; }

RVec3 Home(int car) {
    IdealFollower* t = GetUtilCenterline();
    IdealPoint* point = t->line->points;
    RVec3 v;
    v.x = point->pos.x;
    v.y = 0.0f;
    v.z = point->pos.y;
    v.y = -1000.0f + (f32)(car * 2);
    return v;
}

extern "C" void PushNearbyBodies(f32 radius, f32 force, const RVec3* center, RigidBody* self, int car) {
    RaceCarRec* source_car = GetRaceCarRec(car);
    PhobCell* cells[5];
    int n = 5;
    void FindCellNeighbors(PhobCell** out, int* n, const RVec3* center);
    FindCellNeighbors(cells, &n, center);
    PhobIter it(cells);
    for (int i = 0; i < n; it.w++, i++) {
        for (it.nd = (*it.w)->head; it.nd; it.nd = it.nd->next) {
            RigidBody* other_body = it.nd->phob->IsRigidBody() ? (RigidBody*)it.nd->phob : 0;
            if (other_body) {
                RVec3 d;
                d.x = center->x - other_body->mtx.pos.x;
                d.y = center->y - other_body->mtx.pos.y;
                d.z = center->z - other_body->mtx.pos.z;
                f32 d2 = PSVECDotProduct(&d, &d);
                if (d2 < radius * radius && d2 > 0.0001f) {
                    f32 fall;
                    RVec3 at;
                    RVec3 imp;
                    f32 k;
                    if (other_body == self) {
                        fall = 1.0f;
                    } else {
                        fall = 1.0f - SqrtF(d2) / radius;
                    }
                    PSVECNormalize(&d, &d);
                    at.x = other_body->mtx.pos.x + d.x;
                    at.y = other_body->mtx.pos.y + d.y;
                    at.z = other_body->mtx.pos.z + d.z;
                    f32 rnd = GetRandomFloatInRange(3, -0.2f, 0.2f);
                    at.x += other_body->mtx.rot.x.x * rnd;
                    at.y += other_body->mtx.rot.x.y * rnd;
                    at.z += other_body->mtx.rot.x.z * rnd;
                    rnd = GetRandomFloatInRange(3, -0.2f, 0.2f);
                    at.x += other_body->mtx.rot.z.x * rnd;
                    at.y += other_body->mtx.rot.z.y * rnd;
                    at.z += other_body->mtx.rot.z.z * rnd;
                    d.y -= 0.15f;
                    imp.x = d.x * (-fall * force);
                    f32 yv = d.y;
                    imp.y = (-fall * force) * yv;
                    imp.z = d.z * (-fall * force);
                    other_body->Push(0, 0, &imp, &at, 1001, 0, source_car, 1.0f);
                }
            }
        }
    }
}

extern "C" Ball* CreateBall(void) { return new ("Ball") Ball; }

void Ball::Init(BodyDesc* desc) {
    BallDesc* ball_desc = static_cast<BallDesc*>(desc);
    RigidBody::Init(desc);
    f32 kk = ball_desc->stiffK;
    f32 skin = ball_desc->skin;
    f32 radius = In(ball_desc->radius);
    f32 k = Lbf(ball_desc->stiff) / 0.0254f;
    f32 stiff = k * (kk * kk);
    RVec3 c(0.0f, 0.0f, 0.0f);
    car = ball_desc->car;
    mtx.pos = Home(car);
    CollVolume::Transform();
    explodable = ball_desc->explodable;
    launch = ball_desc->launch;
    SphereShape* sphere = new (BallStrings::VolumeName()) SphereShape(this, &mtx, stiff, skin, radius, c);
    sphere->SetSurface(1001);
    AddShape(sphere);
    uses_ground_collision = 1;
    ground_collision_enabled = 0;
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
        delete sndExpl;
    }
    if (sndRoll) {
        delete sndRoll;
    }
    if (sndStart) {
        delete sndStart;
    }
}

void Ball::Reset(void) {
    RigidBody::Reset();
    mtx.pos = Home(car);
    CollVolume::Transform();
    ground_collision_enabled = 0;
    if (DbgFlag(8)) {
        state = 0;
        timer = GetBallPhysicsTime() + 1.5f;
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
                sndExpl->SetVolume(1.0f);
                sndExpl->Play();
            }
            active = 0;
            resetPending = 1;
        }
    }
    RigidBody::OnHit(force, at, kind, contact);
}

void Ball::Update(void) {
    if (resetPending) {
        RigidBody::Reset();
        Rehome();
        ground_collision_enabled = 0;
        resetPending = 0;
    }
    if (state == 0 && timer < GetBallPhysicsTime()) {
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
    if (!active && DbgFlag(0x80)) {
        if (GetDeityCarByIndex(car)->vf10()->f24 == 0) {
            Drop();
        }
    }
    CheckBounds();
    RigidBody::Update();
}

// The ball's draw state in the frame buffer (Ball::FillDrawState writes it). Name unproven.
struct BallPose {
    ValMatrix mtx;   // offset 0x0
    s16 hint;   // offset 0x30
    u8 active;  // offset 0x32
};

void Ball::FillDrawState(u8* buf) {
    BallPose* draw_state = (BallPose*)(buf + draw_state_offset);
    InterpolateDrawPose(draw_state->mtx, prev, world, gPhysicsTickAlpha);
    draw_state->hint = hint[0];
    ((BallPose*)(buf + draw_state_offset))->active = active;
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
            LaunchFrom(src);
            if (DbgFlag(8)) {
                state = 0;
                timer = GetBallPhysicsTime() + 1.5f;
            }
        }
        break;
    }
}

inline const RVec3* RigidBody::Vel(void) { return &vel; }
inline const ValMatrix* CollVolume::World(void) { return &world; }
