// SpringCar is the truck in Excite Race, Challenge, Versus and Tutorial, for players (playcar.cpp) and computer
// drivers (aidriver.cpp). The player's HybridDriver can hand over to the AI, when a Tutorial ends, for example.
// 1. A race wall (a box from the event's wall_file, surface 1002) calls HitWall instead of giving a normal impact.
//    The truck remembers up to eight wall shapes. Another touch of the same shape restarts its timer.
// 2. Each unpaused truck step ends with PostStep. After the body work it checks for missing terrain, updates the
//    driver, then applies the walls in slot order. Each sees the earlier slots' changes to the estimated velocity.
// 3. For 0.2 s a wall can push the truck back. Moving into it, the closer the truck is predicted to get to the
//    wall plane, the harder the push. Otherwise it tries to reach a speed ramping towards 0.4 to 8 mph away.
//    The slot frees after 0.4 s. SpringCar::SetState and race resets (including replay resets) clear all eight.
//    The Tutorial lesson list moves trucks with RigidBody::SetState, which leaves the slots alone.
// Missing terrain means no height at the truck's X,Z, even if it is in the air. Check every 32 ticks, then every
// tick after a miss. On miss 11 in a row the mode respawns the truck (deity.cpp). A good sample clears the count.
// Unused: rear-wheel lift (Init leaves lifting off), SetController (no swap requested), packet hooks (packet recorder
// empty and playback off). Watching a replay runs the truck steps again with recorded input.
// Talks to: carbody, rigid, sphcoll, ground, world, playcar, aidriver, phystask.
#include "game/ground.h"
#include "game/stub16.h"

class CarBody;
#include "game/physics.h"
#include "game/common.h"
#include "game/gamemode.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/collvol.h"
#include "game/rpacket.h"
#include "game/rigid.h"
#include "game/springcar.h"
#include "game/idriver.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/vec3_inl.h"

struct RVec3;

struct RVec3;
struct RPacket;
struct BodyDesc;


#include "game/sphcoll.h"


static f32 PlaneDist(const RVec3* n, const RVec3* p, const ValVec3* o);

// Stores the supplied driver for the car to initialize, connect and update.
SpringCar::SpringCar(IDriver* controller) { ctl = controller; }

// Sets up the car body, then hands it to the controller and resets the lift. The walls are cleared in Reset.
void SpringCar::Init(BodyDesc* desc) {
    CarBody::Init(desc);
    SpringCarInit(this, index);
    f2708 = 0;
    dead = 0;
    lost = 0;
    ctl->Init(this, (CarDesc*)desc);
    ctl->Connect();
    lift.Reset();
    lifting = 0;
}

// Unused: only SwapCarControllers calls this (see top). Stops the old controller and connects a replacement if given.
void SpringCar::SetController(IDriver* controller) {
    if (ctl) {
        ctl->Stop();
    }
    ctl = controller;
    if (controller) {
        controller->SetCar(this);
        ctl->Connect();
    }
}

// Calls SpringCarDestroy, then stops the controller and deletes it.
SpringCar::~SpringCar(void) {
    SpringCarDestroy(this);
    ctl->Stop();
    delete ctl;
    ctl = 0;
}

// Every 32 physics ticks, staggered by truck index, then every tick after a miss. Tests a copy of the position.
// Eleven misses in a row call RespawnCar. In Gate an active human also loses the gate, combo and streak (zone.cpp).
void SpringCar::CheckLost(void) {
    if (lost == 0 && ((gPhysicsFrame + index) & 0x1F)) {
        return;
    }
    RVec3 p = mtx.pos;
    if (!SnapToGroundWithHint(hint, &p)) {
        lost++;
    } else {
        lost = 0;
    }
    if (lost > 10) {
        GetGameMode()->RespawnCar(index);
        lost = 0;
    }
}

// After the solver, run the body hook, lost check, driver and walls. The lift test never passes (see top).
void SpringCar::PostStep(void) {
    u32 i;
    CarBody::PostStep();
    CheckLost();
    ctl->Update();
    if (lifting && gSpringCarLiftEnabled) {
        lift.Step(this, src->Line()->il.seg->speed);  // CarBody::src: the car's DeityCar
    }
    RVec3 acc;
    acc.x = 0.0f;
    acc.y = 0.0f;
    acc.z = 0.0f;
    for (i = 0; i < 8; i++) {
        walls[i].Apply(this, &acc);
    }
}

// Resets the body, clears the walls and the lift, stops and reconnects the controller, and sets lost (a count of
// failed ground checks) and dead to 0.
void SpringCar::Reset(void) {
    CarBody::Reset();
    ClearWalls();
    lift.Reset();
    ctl->Stop();
    ctl->Connect();
    lost = 0;
    dead = 0;
}

// Runs CarBody::PostRace before the controller hook. The hybrid driver resets the player's tire records.
void SpringCar::PostRace(void) {
    CarBody::PostRace();
    ctl->PostRace();
}


// During the ramp, d is speed along the normal. For d >= 0, add the shortfall below the blended speed, if any.
// For d < 0 use predicted signed distance instead, from no push at 0.5 m to 15 mph minus d at the plane or beyond.
// AddForceAt queues the force for the next step. The slot stays claimed for another 0.2 s after the ramp.
void SpringWall::Apply(SpringCar* car, RVec3* acc) {
    if (owner) {
        RVec3 v;
        RVec3 p;
        f32 d;
        f32 t;
        f32 target;
        f32 dist;
        int ramping;
        AddVec3(&v, *acc, car->vel);
        d = PSVECDotProduct(&v, &n);
        t = time / ramp;
        t = Clamp(t, 0.0f, 1.0f);
        target = Lerp(entrySpeed, targetSpeed, t);
        AddScaledVec3(&p, car->mtx.pos, v, kFrameTime);
        dist = PlaneDist(&n, &p, &owner->frame->pos);
        // x and side are never used; the shipped game computes them anyway.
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
            pen = MaxF(0.0f, pen);
            extra = 0.0f;
            if (d < 0.0f) {
                extra = LerpRange(0.5f, 0.0f, 0.0f, Mph(15.0f) + -d, dist);
                pen = 0.0f;
            }
            total = extra + pen;
            ScaleVector(&f, n, total);
            AddVec3(acc, *acc, f);
            f32 k = car->mass / kFrameTime;
            ScaleVector(&imp, f, k);
            climbMax = Mph(1.0f);
            // With no wheels down and rising faster than 1 mph, replace the vertical force to slow the climb.
            if (v.y > climbMax && car->groundedWheels == 0) {
                f32 mass = car->mass;
                f32 q = 0.1f * v.y;
                q = MinF(climbMax, q);
                imp.y = -q * (mass / kFrameTime);
            }
            pen += extra;
            RVec3 at = car->mtx.rot.z;
            f32 absPen = AbsD(pen);
            at.y = 0.0f;
            if (!(absPen <= FLT_EPSILON) && PSVECDotProduct(&at, &n) < 0.0f &&
                FAbs(car->avel.y) < (M_PI / 2.0f)) {
                f32 m = Mph(40.0f) / pen;
                m = MinF(1.0f, m);
                m = 0.8f * m;
                AddScaledVec3(&pt, car->mtx.pos, at, m);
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
        time += kFrameTime;
        if (time > 0.2f + ramp && !ramping) {
            owner = 0;
        }
    }
}

// Signed distance of point p from the plane through o with normal n.
static f32 PlaneDist(const RVec3* n, const RVec3* p, const ValVec3* o) {
    RVec3 d;
    SubtractVec3(&d, *p, *o);
    return PSVECDotProduct(n, &d);
}

// Claims this wall for the collision shape w: the normal is the shape's x axis (flipped to agree with the other
// wall's normal if given), targetSpeed is 0.2 times the car's speed into the wall (the speed clamped to 2 to 40 mph, so
// 0.4 to 8), and the ramp lasts 0.2 s.
// If the wall is already owned by the same shape, it only restarts its timer.
void SpringWall::Set(CollShape* w, SpringCar* car, const RVec3* other) {
    if (Free()) {
        RVec3 p;
        f32 k;
        n = w->frame->rot.x;
        AddScaledVec3(&p, car->mtx.pos, car->vel, -kFrameTime);
        if (other && PSVECDotProduct(other, &n) < 0.0f) {
            ScaleVector(&n, n, -1.0f);
        }
        dist = PlaneDist(&n, &p, &w->frame->pos);
        entrySpeed = PSVECDotProduct(&car->vel, &n);
        k = -entrySpeed;
        k = Clamp(k, Mph(2.0f), Mph(40.0f));
        ramp = 0.2f;
        targetSpeed = 0.2f * k;
        time = 0.0f;
        owner = w;
    } else if (owner == w) {
        time = 0.0f;
    }
}

// Reuse this shape's slot or the last free one. Even if full (silent DebugPrint), tell the driver of the hit.
void SpringCar::HitWall(CollShape* w) {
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
    RVec3 z(0.0f, 0.0f, 0.0f);
    ctl->OnHit(&z, &z, 0x3EA, 0);
}

// Passes hits to the car body and the controller; a car (kSurfaceCar) also clears the lift.
void SpringCar::OnHit(const RVec3* applied_force, const RVec3* contact_point, int kind, void* c) {
    CarBody::OnHit(applied_force, contact_point, kind, c);
    ctl->OnHit(applied_force, contact_point, kind, (u8*)c);
    if (kind == kSurfaceCar) {
        lift.Reset();
    }
}

// Passes the impulse to the body and the controller; a car (kSurfaceCar) also resets the lift.
void SpringCar::OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c, void* by) {
    CarBody::OnImpulse(impulse, contact_point, kind, c, by);
    ctl->OnImpulse(impulse, contact_point, kind, (u8*)c);
    if (kind == kSurfaceCar) {
        lift.Reset();
    }
}

// Calls the empty CarBody::Lap, then the controller. The default Lap and the hybrid's spotter hook are empty.
void SpringCar::Lap(void) {
    CarBody::Lap();
    ctl->Lap();
}

// Places the car (sets dead), tells the controller, and drops all spring walls.
void SpringCar::SetState(const CarPlace* body_state) {
    CarBody::SetState(body_state);
    dead = 1;
    ctl->OnPlaced();
    ClearWalls();
}

// Unused: no size query for this truck. Its packet would hold the body followed by the driver data.
s32 SpringCar::GetPacketSize(const RPacket* packet) { return ctl->GetPacketSize((const u8*)packet + sizeof(CbPacket)) + sizeof(CbPacket); }

// Unused: packet playback stays off. Applies body then driver data from both packets, adding the sizes.
void SpringCar::ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb) {
    s32 x, y;
    int x2, y2;
    CarBody::ApplyPackets(a, b, t, &x, &y);
    ctl->ApplyPackets((const u8*)a + x, (const u8*)b + y, t, &x2, &y2);
    *na = x + x2;
    *nb = y + y2;
}

// Unused: the packet recorder is empty. Writes the body then the driver and returns the total size.
s32 SpringCar::FillPacket(RPacket* packet) {
    u8* p = (u8*)packet;
    u8* q = p + CarBody::FillPacket(packet);
    q += ctl->FillPacket(q);
    return q - p;
}

// Fills the body's draw state, then sets its race flags from the controller.
void SpringCar::FillDrawState(u8* buf) {
    CarBody::FillDrawState(buf);
    CarDrawState* r = (CarDrawState*)(buf + draw_state_offset);
    r->raceFlags = ctl->Flags();
}

// Unused: only Lift::Step calls it. Pushes up at the centre, or ahead by max(0, 2 * (-0.1 - forward.y)) metres
// along the truck's forward axis when angular velocity about X exceeds 15 degrees per second.
void Lift::Apply(SpringCar* car) {
    RVec3 at;
    if (car->avel.x > DegToRad(15.0f)) {
        f32 k = 2.0f * (-0.1f - car->mtx.rot.z.y);
        k = MaxF(0.0f, k);
        AddScaledVec3(&at, car->mtx.pos, car->mtx.rot.z, k);
    } else {
        at.x = car->mtx.pos.x;
        at.y = car->mtx.pos.y;
        at.z = car->mtx.pos.z;
    }
    car->AddForceAt(RVec3(0.0f, f, 0.0f), at);
}

// Unused: lifting stays off. Would need five straight ticks with only the rear wheels down, speed above 60% of
// line speed and upward velocity positive but below half the truck's speed. On the fifth, apply four pushes of
// weight times clamp(1 - speed / line speed, 0, 1), then one each tick. Reset after a push with a wheel down
// and more than a second elapsed. A car hit or impulse also resets the lift.
void Lift::Step(SpringCar* car, f32 rate) {
    if (state) {
        int stop = 1;
        if (!car->wheels[0].grounded && !car->wheels[1].grounded && car->wheels[2].grounded &&
            car->wheels[3].grounded) {
            f32 r = car->speed / rate;
            if (r > 0.6f && car->vel.y > 0.0f && car->vel.y < 0.5f * car->speed) {
                if (++count > 4) {
                    t = gPhysicsTime;
                    f32 m = Clamp(1.0f - r, 0.0f, 1.0f);
                    f = kGravity * (m * car->mass);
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
        if (car->groundedWheels > 0 && gPhysicsTime - t > 1.0f) {
            Reset();
        }
    }
}
