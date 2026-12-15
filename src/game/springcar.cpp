// Spring-wall car (0x801A520C-0x801A6344): a CarBody driven by a controller object, kept on the
// track by up to eight soft "spring walls" (each pushes the car back along the wall normal with a
// depth that ramps in over time), and a lift that props the car up when it is stuck on its rear
// wheels. Also hands the car back to the course when it has been off the terrain for too long.
// Names are guesses apart from the message.
// SpringCar is the class of both player and computer trucks; created by playcar and aidriver.
// Talks to: carbody (base), rigid, ground.
#include "game/common.h"
#include "game/log.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/springcar.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/mathutil.h"
#include "game/units.h"


struct SaveRec {
    u8 pad0[0x2C0];
    s32 ctl;  // offset 0x2C0
};

// The game mode (GetGameMode, GameMode family: destructor at 0x08).
class Course {
public:
    virtual ~Course(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual void vf20(void);
    virtual void vf24(void);
    virtual void vf28(void);
    virtual void vf2C(void);
    virtual void vf30(void);
    virtual void vf34(void);
    virtual void vf38(void);
    virtual RigidBody* vf3C(void);
    virtual void vf40(void);
    virtual void vf44(void);
    virtual void vf48(void);
    virtual void vf4C(void);
    virtual void vf50(void);
    virtual void vf54(void);
    virtual void vf58(void);
    virtual void vf5C(void);
    virtual void vf60(void);
    virtual void vf64(void);
    virtual void vf68(void);
    virtual void vf6C(void);
    virtual void vf70(void);
    virtual void vf74(void);
    virtual void vf78(void);
    virtual void vf7C(void);
    virtual void vf80(void);
    virtual void vf84(void);
    virtual void vf88(void);
    virtual void vf8C(void);
    virtual void vf90(void);
    virtual void vf94(void);
    virtual void vf98(void);
    virtual void vf9C(void);
    virtual void vfA0(void);
    virtual void vfA4(void);
    virtual void vfA8(void);
    virtual void Respawn(s32 player);  // 0xAC
};

// The rigid body a car body is (rigid.cpp); CarBody below is still declared flat.
struct RVec3;

struct RVec3;
struct RPacket;
struct BodyState;
struct BodyDesc;

extern "C" {
Course* GetGameMode(void);
int SnapToGroundWithHint(s16* h, RVec3* pos);
void SpringCarInit(CarBody* b, s32 i);
void SpringCarDestroy(CarBody* b);
}

extern s32 gPhysicsFrame;    // frame counter
extern f32 gPhysicsTime;    // race clock
extern u8 gSpringCarLiftEnabled;
extern f32 __float_epsilon[];  // FLT_EPSILON


static f32 PlaneDist(const RVec3* n, const RVec3* p, const RVec3* o);


SpringCar::SpringCar(Controller* controller) { ctl = controller; }

void SpringCar::Init(BodyDesc* desc) {
    CarBody::Init(desc);
    SpringCarInit(this, index);
    f2708 = 0;
    dead = 0;
    lost = 0;
    ctl->Init(this, desc);
    ctl->Reset();
    lift.Reset();
    lifting = 0;
}

void SpringCar::SetController(Controller* controller) {
    if (ctl) {
        ctl->Detach();
    }
    ctl = controller;
    if (controller) {
        controller->Attach(this);
        ctl->Reset();
    }
}

SpringCar::~SpringCar(void) {
    SpringCarDestroy(this);
    ctl->Detach();
    delete ctl;
    ctl = 0;
}

void SpringCar::CheckLost(void) {
    if (lost == 0 && ((gPhysicsFrame + index) & 0x1F)) {
        return;
    }
    {
        RVec3 p = mtx.pos;
        if (!SnapToGroundWithHint(hint, &p)) {
            lost++;
        } else {
            lost = 0;
        }
    }
    if (lost > 10) {
        GetGameMode()->Respawn(index);
        lost = 0;
    }
}

void SpringCar::PostStep(void) {
    u32 i;
    CarBody::PostStep();
    CheckLost();
    ctl->Update();
    if (lifting && gSpringCarLiftEnabled) {
        lift.Step(this, ((DeityCar*)src)->Line()->il.seg->speed);  // CarBody::src: the car's DeityCar
    }
    {
        RVec3 acc;
        acc.x = 0.0f;
        acc.y = 0.0f;
        acc.z = 0.0f;
        for (i = 0; i < 8; i++) {
            walls[i].Apply(this, &acc);
        }
    }
}

void SpringCar::Reset(void) {
    CarBody::Reset();
    ClearWalls();
    lift.Reset();
    ctl->Detach();
    ctl->Reset();
    lost = 0;
    dead = 0;
}

void SpringCar::PostRace(void) {
    CarBody::PostRace();
    ctl->PostRace();
}


void SpringWall::Apply(SpringCar* car, RVec3* acc) {
    if (owner) {
        RVec3 v;
        RVec3 p;
        f32 d;
        f32 t;
        f32 target;
        f32 dist;
        int ramping;
        v.x = acc->x + car->vel.x;
        v.y = acc->y + car->vel.y;
        v.z = acc->z + car->vel.z;
        d = PSVECDotProduct(&v, &n);
        t = time / ramp;
        t = 1.0f < t ? 1.0f : t;
        t = t > 0.0f ? t : 0.0f;
        target = vel + t * (depth - vel);
        TAddS(&p, &car->mtx.pos, &v, 0.016683351f);
        dist = PlaneDist(&n, &p, &owner->plane->origin);
        // Unused, as in retail: only its compare of the stored distance survives (what it fed is unproven;
        // its arms create no new float literal - retail has no -1.0f in this function's pool).
        f32 x = this->dist;
        f32 side = 0.0f < x ? x : -x;
        ramping = time < ramp;
        if (ramping) {
            f32 climbMax;
            f32 pen = target - d;
            f32 extra;
            f32 total;
            RVec3 imp;
            RVec3 f;
            RVec3 pt;
            pen = 0.0f > pen ? 0.0f : pen;
            extra = 0.0f;
            if (d < 0.0f) {
                extra = LerpRange(0.5f, 0.0f, 0.0f, Mph(15.0f) + -d, dist);
                pen = 0.0f;
            }
            total = extra + pen;
            f.x = n.x * total;
            f.y = n.y * total;
            f.z = n.z * total;
            acc->x = acc->x + f.x;
            acc->y = acc->y + f.y;
            acc->z = acc->z + f.z;
            {
                f32 k = car->mass / 0.016683351f;
                imp.x = f.x * k;
                imp.y = f.y * k;
                imp.z = f.z * k;
            }
            climbMax = Mph(1.0f);
            if (v.y > climbMax && car->airborne == 0) {
                f32 mass = car->mass;
                f32 q = 0.1f * v.y;
                q = climbMax < q ? climbMax : q;
                imp.y = -q * (mass / 0.016683351f);
            }
            pen += extra;
            RVec3 at = car->mtx.rot.z;
            f32 absPen = AbsD(pen);
            at.y = 0.0f;
            if (!(absPen <= __float_epsilon[0]) && PSVECDotProduct(&at, &n) < 0.0f && (f32)__fabs(car->avel.y) < 1.5707964f) {
                f32 m = Mph(40.0f) / pen;
                m = 1.0f < m ? 1.0f : m;
                m = 0.8f * m;
                pt.x = car->mtx.pos.x + at.x * m;
                pt.y = car->mtx.pos.y + at.y * m;
                pt.z = car->mtx.pos.z + at.z * m;
            } else {
                pt.x = car->mtx.pos.x;
                pt.y = car->mtx.pos.y;
                pt.z = car->mtx.pos.z;
            }
            car->AddForceAt(imp, pt);
            car->push.x = 0.0f;
            car->push.y = 0.0f;
            car->push.z = 0.0f;
        }
        time += 0.016683351f;
        if (time > 0.2f + ramp && !ramping) {
            owner = 0;
        }
    }
}

static f32 PlaneDist(const RVec3* n, const RVec3* p, const RVec3* o) {
    RVec3 d;
    d.x = p->x - o->x;
    d.y = p->y - o->y;
    d.z = p->z - o->z;
    return PSVECDotProduct(n, &d);
}

void SpringWall::Set(WallObj* w, SpringCar* car, const RVec3* other) {
    if (Free()) {
        RVec3 p;
        f32 k;
        n = *(RVec3*)w->plane;
        TAddS(&p, &car->mtx.pos, &car->vel, -0.016683351f);
        if (other && PSVECDotProduct(other, &n) < 0.0f) {
            TScale(&n, &n, -1.0f);
        }
        dist = PlaneDist(&n, &p, &w->plane->origin);
        vel = PSVECDotProduct(&car->vel, &n);
        k = -vel;
        k = Mph(40.0f) < k ? Mph(40.0f) : k;
        k = k > Mph(2.0f) ? k : Mph(2.0f);
        ramp = 0.2f;
        depth = 0.2f * k;
        time = 0.0f;
        owner = w;
    } else if (owner == w) {
        time = 0.0f;
    }
}

void SpringCar::HitWall(WallObj* w) {
    SpringWall* found = 0;
    SpringWall* other = 0;
    int i;
    for (i = 0; i < 8; i++) {
        if (walls[i].owner && walls[i].owner != w) {
            other = &walls[i];
        }
        if (!found || found->owner != w) {
            if (walls[i].owner == w || walls[i].owner == 0) {
                found = &walls[i];
            }
        }
    }
    if (found) {
        found->Set(w, this, &other->n);
    } else {
        DebugPrint("%5.5d: springwall: Out of walls!", gPhysicsFrame);
    }
    {
        RVec3 z(0.0f, 0.0f, 0.0f);
        ctl->OnHit(&z, &z, 0x3EA, 0);
    }
}

void SpringCar::OnHit(const RVec3* applied_force, const RVec3* contact_point, int kind, void* c) {
    CarBody::OnHit(applied_force, contact_point, kind, c);
    ctl->OnHit(applied_force, contact_point, kind, (int)c);
    if (kind == 0x6D) {
        lift.Reset();
    }
}

void SpringCar::OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c, void* by) {
    CarBody::OnImpulse(impulse, contact_point, kind, c, by);
    ctl->OnImpulse(impulse, contact_point, kind, (int)c);
    if (kind == 0x6D) {
        lift.Reset();
    }
}

void SpringCar::vf58(void) {
    CarBody::vf58();
    ctl->vf40();
}

void SpringCar::SetState(const BodyState* body_state) {
    int i;
    CarBody::SetState(body_state);
    dead = 1;
    ctl->OnPlaced();
    for (i = 0; i < 8; i++) {
        walls[i].owner = 0;
    }
}

s32 SpringCar::GetPacketSize(const RPacket* packet) { return ctl->GetPacketSize((u8*)packet + 0x44) + 0x44; }

void SpringCar::ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb) {
    s32 x, y;
    int x2, y2;
    CarBody::ApplyPackets(t, a, b, &x, &y);
    ctl->ApplyPackets(t, (int)a + x, (int)b + y, &x2, &y2);
    *na = x + x2;
    *nb = y + y2;
}

s32 SpringCar::FillPacket(RPacket* packet) {
    u8* p = (u8*)packet;
    u8* q = p + CarBody::FillPacket(packet);
    q += ctl->FillPacket(q);
    return q - p;
}

void SpringCar::FillDrawState(u8* buf) {
    CarBody::FillDrawState(buf);
    SaveRec* r = (SaveRec*)(buf + a8);
    r->ctl = ctl->Flags();
}

void Lift::Apply(SpringCar* car) {
    RVec3 at;
    if (car->avel.x > DegToRad(15.0f)) {
        f32 k = 2.0f * (-0.1f - car->mtx.rot.z.y);
        k = 0.0f > k ? 0.0f : k;
        at.x = car->mtx.pos.x + car->mtx.rot.z.x * k;
        at.y = car->mtx.pos.y + car->mtx.rot.z.y * k;
        at.z = car->mtx.pos.z + car->mtx.rot.z.z * k;
    } else {
        at.x = car->mtx.pos.x;
        at.y = car->mtx.pos.y;
        at.z = car->mtx.pos.z;
    }
    car->AddForceAt(RVec3(0.0f, f, 0.0f), at);
}

void Lift::Step(SpringCar* car, f32 rate) {
    if (state) {
        int stop = 1;
        if (!car->wheels[0].grounded && !car->wheels[1].grounded && car->wheels[2].grounded && car->wheels[3].grounded) {
            f32 r = car->speed / rate;
            if (r > 0.6f && car->vel.y > 0.0f && car->vel.y < 0.5f * car->speed) {
                if (++count > 4) {
                    t = gPhysicsTime;
                    f32 m = MaxF(MinF(1.0f, 1.0f - r), 0.0f);
                    f = 9.81f * (m * car->mass);
                    state = 0;
                    while (--count) {
                        Apply(car);
                    }
                } else {
                    stop = 0;
                }
            }
        }
        if (stop) {
            count = 0;
        }
    } else {
        Apply(car);
        if (car->airborne > 0 && gPhysicsTime - t > 1.0f) {
            Reset();
        }
    }
}
