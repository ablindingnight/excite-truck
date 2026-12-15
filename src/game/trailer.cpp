// Trailers (0x801B8CC0-0x801BA088, "trlr_car"): a car body towed by the car with the same index, held
// by a hitch constraint between the "hitch" joints of the two models (or fixed offsets for the
// alternative low hitch). The trailer's yaw is damped towards the car's; if the hitch stays stretched
// for 5 seconds while the car is moving it is reglued behind the car. Names are guesses apart from
// the strings.
// Talks to: carbody (base), joint, rigid, phystask, obstacles.
#include "game/common.h"
#include "game/fence.h"
#include "game/joint.h"
#include "game/phystask.h"
#include "game/model.h"
#include "game/log.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/statepacket.h"
#include "game/red.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/rvec.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/carbody.h"
#include "game/hitch.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/units.h"

void* operator new(size_t size, const char* tag);

extern "C" {
const char* GetModelName(int model);      // model name
struct Joint;
Joint* CreateJoint(int model, const char* name, int flags);
void GetJointPosition(struct RVec3* out, const Joint* j);  // joint position
void FreeJoint(Joint* j);
}

class CarBody;

extern "C" {
void AttachHitchToBody(Hitch* hitch, const RVec3* at, CarBody* body, f32 k, f32 len);
void AttachHitch(Hitch* hitch, const RVec3* at, CarBody* car, const RVec3* carAt, f32 k, f32 len);
void ApplyJointSpringDamping(Hitch* hitch);
}

struct RVec3;
struct RPacket;
struct BodyDesc;

extern "C" {
void ClearCarStuck(CarBody* car);
void MarkCarPlacementTime(CarBody* car);
void SetCarSteering(CarBody* car, f32 steer);
CarBody* GetRaceCarRec(int index);
}

class Trailer : public CarBody {
public:
    Trailer(void);
    virtual void Init(BodyDesc* desc);
    virtual ~Trailer(void);
    virtual void Reset(void);
    virtual void Update(void);
    void Reglue(void);

    s32 slot;          // offset 0x2700
    Hitch hitch;       // offset 0x2704
    RVec3 hitchLocal;   // offset 0x273C: on the trailer
    RVec3 hitchCar;     // offset 0x2748: on the car
    CarBody* car;      // offset 0x2754
    f32 slack;         // offset 0x2758: time the hitch has been stretched
    u8 detached;       // offset 0x275C
    u8 low;            // offset 0x275D: alternative (low) hitch
};

s32 gTrailerCount;          // trailers
Trailer* gTrailers[8];  // by slot



inline Trailer::Trailer(void) {
    slot = gTrailerCount++;
    gTrailers[slot] = this;
    car = GetRaceCarRec(slot);
    detached = 0;
}


// Puts the trailer behind its car with the hitch points together and reattaches the hitch.
inline void Trailer::Reglue(void) {
    RVec3 d;
    d.x = hitchCar.x - hitchLocal.x;
    d.y = hitchCar.y - hitchLocal.y;
    d.z = hitchCar.z - hitchLocal.z;
    d.x -= offset.x;
    d.y -= offset.y;
    d.z -= offset.z;
    if (low) {
        d.z -= 2.0f;
    }
    CarPlace s;
    s.hint = -1;
    CarBody* c = car;
    MulVec(&s.place.pos, &d, &c->world.rot.x);
    s.place.pos.x += c->world.pos.x;
    s.place.pos.y += c->world.pos.y;
    s.place.pos.z += c->world.pos.z;
    s.place.rot = car->world.rot;
    f32 v = PSVECDotProduct(&car->vel, &mtx.rot.z);
    s.vel.x = s.place.rot.z.x * v;
    s.vel.y = s.place.rot.z.y * v;
    s.vel.z = s.place.rot.z.z * v;
    s.line_start_point = 0;
    s.hint = car->hint[0];
    SetState(&s);
    hitch.owner = this;
    if (!low) {
        RVec3 at;
        at.x = hitchLocal.x + offset.x;
        at.y = hitchLocal.y + offset.y;
        at.z = hitchLocal.z + offset.z;
        AttachHitchToBody(&hitch, &at, car, Lbf(1000.0f) / 0.0254f, Ft(10.0f));
    } else {
        RVec3 at;
        at.x = hitchLocal.x + offset.x;
        at.y = hitchLocal.y + offset.y;
        at.z = hitchLocal.z + offset.z;
        AttachHitch(&hitch, &at, car, &hitchCar, Lbf(1000.0f) / 0.0254f, 10.0f);
    }
}

extern "C" {

// PROVISIONAL: aggregate-result spelling; its hidden result pointer preserves the retail ABI.
RVec3 GetTrailerJointPosition(int model, const char* name, RVec3 def) {
    RVec3 out = def;
    if (ModelHasJoint(model, name)) {
        Joint* j = CreateJoint(model, name, -1);
        if (j) {
            GetJointPosition(&out, j);
            FreeJoint(j);
        }
    } else {
        DebugPrint("trailer: can't find \"%s\" in %s", name, GetModelName(model));
    }
    return out;
}

Trailer* CreateTrailer(void) { return new ("trlr_car") Trailer; }

void ResetTrailer(int slot) {
    Trailer* t = gTrailers[slot];
    ClearCarStuck(t);
    t->Reglue();
    MarkCarPlacementTime(t);
}

// PROVISIONAL: accessor name/ownership for the real attachment input.
static inline f32 TrailerAttachmentValue(const CarBody& body) {
    return body.display_damage;
}

void FillTrailerDamageEntries(StatePacket* damage_entries) {
    Trailer* t;
    s32 id;
    CarStateOut* e;
    WorldHitInfo* out;
    int i;
    int j;
    if (GetPhysicsRaceOpts()->type & 0x400) {
        e = damage_entries->cars;
        for (i = 0; i < damage_entries->nViews; e++, i++) {
            if (e->player >= 0 && e->player < gTrailerCount) {
                t = gTrailers[e->player];
            } else {
                t = 0;
            }
            if (t) {
                id = t->index;
                out = e->hits;
                for (j = 0; j < 4; ++j, ++out) {
                    if (out->id == id) {
                        out->id = -1;
                    }
                }
                e->hits[0].id = id;
                e->hits[0].age = 0.5f;
                e->hits[0].damage = t->damage;
                e->hits[0].display_damage = TrailerAttachmentValue(*t);
                e->hits[0].amount = e->hits[0].damage - e->hits[0].display_damage;
                e->hits[0].damage_state = t->damage_state;
            }
        }
    }
}

}  // extern "C"

Trailer::~Trailer(void) {
    gTrailers[slot] = 0;
    gTrailerCount--;
}

void Trailer::Init(BodyDesc* desc) {
    low = (GetPhysicsRaceOpts()->type >> 12) & 1;
    CarBody::Init(desc);
    hitchLocal = GetTrailerJointPosition(model, "hitch", RVec3(0.0f, 0.0f, 3.0f));
    f32 b[6];
    GetModelBox(model, b);
    if (low) {
        hitchLocal = RVec3(0.0f, 0.0f, b[5] - In(8.0f));
    }
    f32 cb[6];
    GetModelBox(car->model, cb);
    RVec3 cd = low ? RVec3(0.0f, 0.0f, cb[4] - In(6.0f)) : RVec3(0.0f, In(17.0f), cb[4] - In(8.0f));
    hitchCar = GetTrailerJointPosition(car->model, "hitch", cd);
    hitchCar.y += In(5.0f);
}

void Trailer::Reset(void) {
    detached = 0;
    slack = 0.0f;
    CarBody::Reset();
    Reglue();
}

// inline: only the vtable refers to it, so it is generated after the table (retail's "regluing" string follows
// __vt__7Trailer; FACTS 2026-11-16 deferred functions).
inline void Trailer::Update(void) {
    RVec3 torque;
    RVec3 dav;
    SubVec(&dav, &avel, &car->avel);
    torque.y = dav.y;
    torque.y *= -Ft(Lbf(3000.0f));
    torque.z = 0.0f;
    torque.x = 0.0f;
    AddTorque(torque);
    if (!low) {
        SetCarSteering(this, detached ? 0.25f : 0.0f);
    } else {
        CarBody* c = car;
        RVec3 l;
        RVec3 dv;
        l.x = c->mtx.pos.x - mtx.pos.x;
        l.y = c->mtx.pos.y - mtx.pos.y;
        l.z = c->mtx.pos.z - mtx.pos.z;
        MulVecTSelf(&l, &mtx.rot.x);
        dv.x = vel.x - c->vel.x;
        dv.y = vel.y - c->vel.y;
        dv.z = vel.z - c->vel.z;
        f32 a = 0.15f * PSVECDotProduct(&dv, &mtx.rot.z);
        a = (0.25f < a) ? 0.25f : a;
        a = (a > -0.25f) ? a : -0.25f;
        f32 s = 0.2f * l.x - 0.3f * avel.y - a;
        s = (1.0f < s) ? 1.0f : s;
        s = (s > -1.0f) ? s : -1.0f;
        SetCarSteering(this, s);
    }
    if (!detached) {
        ApplyJointSpringDamping(&hitch);
        int over = hitch.load > hitch.limit;
        if (over) {
            slack += 0.016683351f;
        }
        if (slack > 5.0f && car->speed > Mph(5.0f)) {
            slack = 0.0f;
            DebugPrint("trailer: regluing to car...");
            Reglue();
        }
    }
    if (low) {
        RVec3 a;
        MulVec(&a, &hitchLocal, &world.rot.x);
        a.x += world.pos.x;
        a.y += world.pos.y;
        a.z += world.pos.z;
        RVec3 b;
        CarBody* c = car;
        MulVec(&b, &hitchCar, &c->world.rot.x);
        b.x += c->world.pos.x;
        b.y += c->world.pos.y;
        b.z += c->world.pos.z;
        Fence m;
        m.type = 1;
        m.id = car->index;
        m.count = 2;
        m.posts[0] = a;
        m.posts[1] = b;
        AppendPhysMsg(6, &m, sizeof(m));
        ClearCarStuck(this);
        ClearCarStuck(car);
    }
}
