// Unused: would tow trucks behind the racers. One race setting would turn the second half of the field
// into trailers. Another would add a trailer for each original truck. None of the four event types uses
// either setting, so Excite Race, Challenge, Versus and Tutorial have no trailers, even on Retry,
// Restart or replay.
// The first trailer would follow the first truck, the second would follow the second and so on.
// The hitch spring would pull when stretched beyond its resting length, provided the hitch points
// are more than a millimeter apart and the stretch is below the limit. Torque on the trailer would
// damp the difference in yaw rates. After more than five seconds beyond the limit, even in separate
// spells, the trailer would move back into place once the towing truck was going faster than 5 mph.
// Runs but does nothing: after filling the normal damage display, the game checks whether to show
// damage for an added trailer. That requires the setting that adds a trailer to each truck.
// Talks to: raceload, world, phystask, carbody, obstacles, joint, dmginfo.
#include "game/mem.h"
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
#include "game/vec3_inl.h"
#include "game/trailer.h"
#include "game/physmsg.h"

class Trailer : public CarBody {
public:
    Trailer(void);
    virtual void Init(BodyDesc* desc);
    virtual ~Trailer(void);
    virtual void Reset(void);
    virtual void Update(void);
    void Reglue(void);

    // Unused: no event type makes trailers. Index in gTrailers, the same as the towing car's.
    s32 slot;          // offset 0x2700
    // Unused: the joint to car's hitch, 1000 lbf/in stiff; Update counts time over its load limit in slack.
    Hitch hitch;       // offset 0x2704
    RVec3 hitchLocal;   // offset 0x273C: on the trailer
    RVec3 hitchCar;     // offset 0x2748: on the car
    // Unused: the towing car, GetRaceCarRec(slot).
    CarBody* car;      // offset 0x2754
    f32 slack;         // offset 0x2758: accumulated time above the hitch load limit
    u8 detached;       // offset 0x275C: only ever set to 0
    u8 low;            // offset 0x275D: alternative (low) hitch
};

s32 gTrailerCount;          // trailers
Trailer* gTrailers[kRaceCarSlots];  // by slot



// Registers this trailer at the old trailer count, increments the count, takes that slot's car and clears detached.
inline Trailer::Trailer(void) {
    slot = gTrailerCount++;
    gTrailers[slot] = this;
    car = GetRaceCarRec(slot);
    detached = 0;
}


// Reposition and reattach. The low hitch adds 2 m of separation and keeps the initial span as its rest length.
inline void Trailer::Reglue(void) {
    RVec3 d;
    SubtractVec3(&d, hitchCar, hitchLocal);
    d.x -= offset.x;
    d.y -= offset.y;
    d.z -= offset.z;
    if (low) {
        d.z -= 2.0f;
    }
    CarPlace s;
    s.surface_flags = -1;
    CarBody* c = car;
    MulVec(&s.place.pos, &d, &c->world.rot.x);
    AddVec3(&s.place.pos, s.place.pos, c->world.pos);
    s.place.rot = car->world.rot;
    f32 v = PSVECDotProduct(&car->vel, &mtx.rot.z);
    ScaleVector(&s.vel, s.place.rot.z, v);
    s.line_start_point = 0;
    s.surface_flags = car->hint[0];
    SetState(&s);
    hitch.owner = this;
    if (!low) {
        RVec3 at;
        AddVec3(&at, hitchLocal, offset);
        AttachHitchToBody(&hitch, &at, car, Lbf(1000.0f) / kInch, Ft(10.0f));
    } else {
        RVec3 at;
        AddVec3(&at, hitchLocal, offset);
        AttachHitch(&hitch, &at, car, &hitchCar, Lbf(1000.0f) / kInch, 10.0f);
    }
}

// Unused trailer setup. Would return the hitch joint position, falling back to def if the lookup fails.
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

// Unused: no race makes a trailer (race type flags 0x1000, 0x400 never set). The 'TRLR' factory: a new Trailer.
CollVolume* CreateTrailer(void) { return new ("trlr_car") Trailer; }

// Unused: interlude.cpp requires a trailer bit. Reattach and mark placement time without clearing slack.
void ResetTrailer(int slot) {
    Trailer* t = gTrailers[slot];
    t->ClearStuck();
    t->Reglue();
    t->MarkPlacementTime();
}


// Runs but does nothing (see top). With 0x400, each view with a trailer would clear its old hit ids for that
// trailer and put its damage in slot zero, with age 0.5 and amount equal to damage minus displayed damage.
void FillTrailerDamageEntries(StatePacket* damage_entries) {
    Trailer* t;
    s32 id;
    CamView* e;
    WorldHitInfo* out;
    int i;
    int j;
    if (GetPhysicsRaceOpts()->type & 0x400) {
        e = damage_entries->views;
        for (i = 0; i < damage_entries->numViews; e++, i++) {
            if (e->car >= 0 && e->car < gTrailerCount) {
                t = gTrailers[e->car];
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
                f32 shown = t->display_damage;
                e->hits[0].display_damage = shown;
                e->hits[0].amount = e->hits[0].damage - shown;
                e->hits[0].damage_state = t->damage_state;
            }
        }
    }
}

// Unused trailer cleanup. Clears this slot and decrements the count. Shipped events never create trailers.
Trailer::~Trailer(void) {
    gTrailers[slot] = 0;
    gTrailerCount--;
}

// Bit 0x1000 replaces the trailer's joint with a point 8 inches short of its box maximum Z. On the towing truck
// both versions use the joint if present, otherwise a box-based fallback, then raise the point 5 inches.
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

// Clears detached and slack, runs CarBody::Reset, then repositions the trailer and attaches its hitch.
void Trailer::Reset(void) {
    detached = 0;
    slack = 0.0f;
    CarBody::Reset();
    Reglue();
}

// Unused: no trailers (see top). Steer straight on the regular hitch. The low hitch steers by lateral offset,
// yaw rate and relative speed, sends the two endpoints as a fence and clears both stuck states. Count time
// above the stretch limit. Reset clears that time, as does reaching the speed and time tests for reattachment.
inline void Trailer::Update(void) {
    RVec3 torque;
    RVec3 dav;
    SubVec(&dav, &avel, &car->avel);
    torque = dav;
    torque.y *= -Ft(Lbf(3000.0f));
    torque.x = torque.z = 0.0f;
    AddTorque(torque);
    if (!low) {
        SetSteering(detached ? 0.25f : 0.0f);
    } else {
        CarBody* c = car;
        RVec3 l;
        RVec3 dv;
        InverseTransformPoint(&l, c->mtx.pos, &mtx);
        SubtractVec3(&dv, vel, c->vel);
        f32 a = 0.15f * PSVECDotProduct(&dv, &mtx.rot.z);
        a = Clamp(a, -0.25f, 0.25f);
        f32 s = 0.2f * l.x - 0.3f * avel.y - a;
        s = Clamp(s, -1.0f, 1.0f);
        SetSteering(s);
    }
    if (!detached) {
        ApplyJointSpringDamping(&hitch);
        int over = hitch.load > hitch.limit;
        if (over) {
            slack += kFrameTime;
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
        AddVec3(&a, a, world.pos);
        RVec3 b;
        CarBody* c = car;
        MulVec(&b, &hitchCar, &c->world.rot.x);
        AddVec3(&b, b, c->world.pos);
        Fence m;
        m.type = 1;
        m.id = car->index;
        m.count = 2;
        m.posts[0] = a;
        m.posts[1] = b;
        AppendPhysMsg(kPhysMsgFence, &m, sizeof(m));
        ClearStuck();
        car->ClearStuck();
    }
}
