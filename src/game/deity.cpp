// Deity = the race controller, in every mode. Each truck has a DeityCar: its DState (lap, place, mode, flags),
// `follower` on the track's centre line (laps, places, gaps) and `line` on its racing line (AI, respawns). A race:
// ResetDeity times the intro and orders the start; ResetDeityRace sets mode 1 (grid) and grid slots; two physics ticks
// later race state 1 lets the AI drive the trucks to their slots; "green flag!" sets mode 0 (racing). Each tick
// DeityCar::Update follows the truck and queues line crossings; ProcessLapCrossings sorts places (finished first, by
// time; then lap, then distance round it) and counts laps: 0 on the grid, 1 after the first crossing, finished (mode 3)
// at the event's laps + 1. Places lock once every player has finished. Only Excite (2 or 3 laps) finishes trucks: Crush
// counts no laps, Zone stops counting at lap 10 (short of the 11 or 100 a finish needs), Freestyle has 999. The end is
// elsewhere: when the mode's IsDone holds (Excite: no player truck still racing; Zone: its clock or level 10; Crush,
// Freestyle: their own rules), the results screen's choice fades out (overlay.cpp) and the fade sets race state 3.
// Excite and Zone results take these places. Flag 4 = wrong way (0.5 s moving back faster than 16 km/h): WRONG WAY on
// Excite and tutorial HUDs, and a Help respawn (Excite and Freestyle). Split screen: a catch-up boost. Respawns: 25 ft
// up at 60 mph on a clear racing-line spot (Freestyle and Crush differ). Never happens (US): test intro, solo race
// (gUseSoloRace 0), forced crossings, "Unlimited Laps" (only 0), rank by car number (follower flag never set), teleport
// without repair (no 0x4000 type), no gDeityAI (always made), UpdateQualifyInfo (no physics mode 1), game mode 7.
// Talks to: idealline, phystask, amaster, awards, arenabnd, carbody.
#include "game/amaster.h"
#include "game/tunedash.h"
#include "game/race.h"
#include "game/mem.h"
#include "game/bound.h"
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/placecar.h"
#include "game/nearzero.h"
#include "game/physreplay.h"
#include "game/cammgr.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/cmdline.h"
#include "game/loading.h"
#include "game/world.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/idealline.h"
#include "game/deity.h"
#include "game/gamemode.h"
#include "game/centerline.h"
#include "game/pathset.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/groundvis.h"
#include "game/rvec.h"
#include "game/rigid.h"
#include "game/carbody.h"
#include "game/units.h"
#include "game/startgrid.h"
#include "game/cartypes.h"
#include "game/raceresultentry.h"
#include "game/statepacket.h"
#include "game/vec3_inl.h"
#include "game/awards.h"
#include "game/aiskill.h"
#include "game/stubs.h"
#include "game/subtask.h"

struct Crossing {
    s32 car;
    // When the line was crossed: the queue is kept in this order, and RecordLapCrossing takes it.
    f32 time;
};

struct CrossQueue {
    // Crossings waiting for ProcessLapCrossings, earliest first.
    Crossing e[8];  // offset 0x0
    s32 n;          // offset 0x40
};

BoundSet* gBadTeleportBounds;  // bad-teleport regions
BoundSet* gBridgeTeleportBounds;  // bridge-teleport regions
u8 gForcePlayerCrossing;
s32 gDeityCarCount;    // cars
s32 gDeityPlayerCount;    // player cars
s32 gTotalLaps;    // laps
DeityCar* gDeityProxyList;
s32 gCenterLineLength;    // centre-line points
ISubTaskMgr* gDeityAI;  // the race mode's decisions for the AI
u8 gDeityRaceEvent;
u8 gAutoStartGreenFlag;
u8 gUnlimitedLaps;
s32 gLeaderLap;    // leader lap
u8 gLeaderDone;
s32 gPlayerCarsFinished;    // player cars finished
u8 gGreenFlagTimeSet;     // countdown set
f32 gGreenFlagTime;    // green flag time
s32 gWaitingForGreenFlag;
f32 gGreenFlagMessageTime;
CrossQueue gCrossingQueue;
s32 gCarsByPlace[kRaceCarSlots];  // cars by place

int IsDeityCarPlayer(int i);

// Whether teleporting to pos is blocked: a point 0 to 30 along dir, every 6, is over water or in gBadTeleportBounds.
int IsTeleportSpotBlocked(const V2* pos, const V2* dir) {
    for (f32 distance = 0.0f; distance < 100.0f / 3.0f; distance += 6.0f) {
        V2 probe_pos;
        probe_pos.x = pos->x + dir->x * distance;
        probe_pos.y = pos->y + dir->y * distance;
        if (IsOverWater(RVec3(probe_pos.x, 0.0f, probe_pos.y))) {
            return 1;
        }
        if (gBadTeleportBounds && IsPointInBoundSet(gBadTeleportBounds, probe_pos.x, probe_pos.y)) {
            return 1;
        }
    }
    return 0;
}

// Fills t with a teleport spot: the first unblocked line point from at (IsTeleportSpotBlocked), 25 ft up (in a
// gBridgeTeleportBounds region, from 0.6286 above where a ray down from 200 higher hits), at 60 mph forward, falling.
void GetTeleportSpot(CarPlace* t, const ILPos* at) {
    ILPos p = *at;
    while (IsTeleportSpotBlocked(&p.seg->pos, &p.seg->dir)) {
        p.seg = p.seg->next;
    }
    PlaceCarAtLinePos(t, &p, 0.0f);
    t->line_start_point = 0;
    ScaleVector(&t->vel, t->place.rot.z, Mph(60.0f));
    RVec3 v = t->place.pos;
    if (gBridgeTeleportBounds && IsPointInBoundSet(gBridgeTeleportBounds, v.x, v.z)) {
        v.y += 200.0f;
        f32 h;
        if (GetGroundHeightAndNormal(&v, &h, 0, 0, 0)) {
            t->place.pos.y = 0.6286f + h;
        }
    }
    t->place.pos.y += Ft(25.0f);
    t->vel.y = -0.5f * kGravity;
}

// Returns forward distance from start to target, adding length first when to is less than from.
u32 GetForwardTrackDistance(u32 from, u32 to, u32 length) {
    if (to < from) {
        to += length;
    }
    return to - from;
}

// Queues car's start/finish crossing at crossing_time in gCrossingQueue in time order (after equal times); with 8
// queued it is dropped. ProcessLapCrossings counts them.
static inline void RecordCrossing(s32 car, f32 crossing_time) {
    if ((u32)gCrossingQueue.n < 8) {
        Crossing crossing;
        crossing.car = car;
        crossing.time = crossing_time;
        int i;
        for (i = 0; i < gCrossingQueue.n; i++) {
            if (gCrossingQueue.e[i].time > crossing_time) {
                break;
            }
        }
        memmove(&gCrossingQueue.e[i] + 1, &gCrossingQueue.e[i], (gCrossingQueue.n - i) * sizeof(Crossing));
        gCrossingQueue.e[i] = crossing;
        gCrossingQueue.n++;
    }
}

// After a teleport from line point from to to: passing an ilpos 0 point going back (the shorter way) takes a lap off,
// going forward queues a crossing (RecordCrossing) just before now.
inline void DeityCar::CountCrossing(IdealPoint* from, IdealPoint* to) {
    u32 forward_length;
    s32 idx;
    u32 back_length;
    idx = index;
    back_length = Ideal()->line->total;
    forward_length = Ideal()->line->total;
    u32 back = GetForwardTrackDistance(to->ilpos, from->ilpos, back_length);
    u32 fwd = GetForwardTrackDistance(from->ilpos, to->ilpos, forward_length);
    int backward = back < fwd;
    if (backward != 0) {
        for (IdealPoint* p = to->next, *e = from->next; p != e; p = p->next) {
            if (p->ilpos == 0) {
                s32 l = state.lap - 1;
                state.lap = MaxI(l, 0);
                break;
            }
        }
    } else {
        for (IdealPoint* p = from->next, *e = to->next; p != e; p = p->next) {
            if (p->ilpos == 0) {
                f32 now = gPhysicsTime;
                f32 tm = now - kFrameTime * (f32)(idx + 1) / 16.0f;
                RecordCrossing(idx, tm);
                break;
            }
        }
    }
}

// Puts the car at t; a start/finish line jumped over queues a crossing, or takes a lap off when the shorter way is
// back (CountCrossing). Unless race opts type has 0x4000, repairs it and clears impaired. Clears stuck and flag 4.
void DeityCar::Teleport(CarPlace* t) {
    IdealPoint* from = Ideal()->il.seg;
    Car()->SetState(t);
    Car()->MarkPlacementTime();
    IdealPoint* to = Ideal()->il.seg;
    CountCrossing(from, to);
    if (!(GetPhysicsRaceOpts()->type & 0x4000)) {
        Car()->RestoreDamage();
        ClearImpaired();
    }
    stuck = 0;
    state.flags &= ~4;
}

// Clears the car's impairment flag and resets the impairment time to -1.
void DeityCar::ClearImpaired(void) {
    state.impaired = 0;
    state.impairedTime = -1.0f;
}

// Returns the physics body stored at initialization. Releasing the car sets its link to 2 and keeps this pointer.
CarBody* DeityCar::Car(void) { return car; }

// Returns the ideal-line follower created for this car and linked to its center line.
IdealFollower* DeityCar::Ideal(void) { return follower; }

// Where the follower is on its line, moved back when that is too close to the finish line.
ILPos GetSafeLinePlace(CenterLine* follower) {
    ILPos place = follower->il;
    f32 max_distance = follower->line->len[0] - 100.0f;
    if (place.seg->dist > max_distance) {
        DebugPrint("deity: would have teleported too close to sfline, rewinding");
        IdealPoint* p = follower->line->points;
        IdealPoint* found = 0;
        int i = 0;
        while (p->dist < max_distance) {
            found = p;
            if (i++ > 3000) {
                found = 0;
                break;
            }
            p = p->next;
        }
        if (found) {
            place.seg = found;
        }
    }
    return place;
}

// Respawns the car (a player car re-attached to its lines first) at GetMasterRespawn's spot, else gDeityAI's, else
// the first clear spot from its safe line place (player) or racing; then DeityCar::Teleport.
void TeleportCarToTrack(int car_index) {
    DeityCar* c = &gDeityProxyList[car_index];
    Respawn teleport;
    teleport.surface_flags = -1;
    bool isPlayer = c->Car()->type == 'PCAR';
    if (isPlayer) {
        AttachCarToLines(car_index);
        ResetCenterLinePosition(car_index);
    }
    if (!GetMasterRespawn(car_index, &teleport, 0)) {
        if (!gDeityAI || !gDeityAI->GetRespawn(&teleport, car_index, gDeityProxyList->ai, 0)) {
            ILPos line_place;
            if (isPlayer) {
                line_place = GetSafeLinePlace(c->Line());
            } else {
                line_place = c->racing;
            }
            GetTeleportSpot(&teleport, &line_place);
        }
    }
    c->Teleport(&teleport);
}

// Returns the car's racing-line follower (line: a CenterLine object on its racing line, linked to `follower`).
CenterLine* DeityCar::Line(void) { return line; }

// Exposes the car's embedded race state by address. Packet assembly copies the record for each racer.
DState* DeityCar::State(void) { return &state; }

// Tests for PCAR. A player behind forces a repair in place. The adjusted place for a player ahead goes unused.
int IsDeityCarPlayer(int i) { return gDeityProxyList[i].Car()->type == 'PCAR'; }

// 0 when a player car is at car_index's place or behind it; else 1, and if a player car ahead has a place of at least
// *place (and 1), *place becomes the place behind the nearest one. TeleportCarNearPlace asks it for AI cars.
int CanTeleportToPlace(int car_index, s32* place) {
    int k;
    int current_place = gDeityProxyList[car_index].State()->place;
    for (k = current_place; k <= gDeityCarCount; k++) {
        if (IsDeityCarPlayer(GetCarIdByPlace(k - 1))) {
            return 0;
        }
    }
    k = current_place - 1;
    int lo = *place > 1 ? *place : 1;
    for (; k >= lo; k--) {
        if (IsDeityCarPlayer(GetCarIdByPlace(k - 1))) {
            *place = k + 1;
            break;
        }
    }
    return 1;
}

// Returns the viewed car's segment. AI repairs if a blocked spot is less than 0x20000 line units from player zero.
IdealPoint* GetViewedCarSegment(int view) { return gDeityProxyList[GetPlayerCarIndex(view)].racing.seg; }

// TeleportCarNearPlace tests for an absolute ilpos difference strictly
// below 0x20000, with no wraparound.
int IsIlposNear(u32 a, u32 b) {
    u32 d = b - a;
    if (a > b) {
        d = a - b;
    }
    return d < 0x20000;
}

// Respawns the car at the first clear spot from its line place; a non-player car is only repaired when a player car
// is behind it or a blocked spot on the way is near view 0's car. place has no effect.
void TeleportCarNearPlace(int car_index, s32 place) {
    DeityCar* c = &gDeityProxyList[car_index];
    CarBody* car = c->Car();
    bool isPlayer = car->type == 'PCAR';
    ILPos p(0, 0.0f, 10000);
    if (isPlayer) {
        AttachCarToLines(car_index);
        ResetCenterLinePosition(car_index);
        p = GetSafeLinePlace(c->Line());
    } else {
        p = c->racing;
    }
    int quick = 0;
    if (!isPlayer) {
        if (CanTeleportToPlace(car_index, &place)) {
            int near = 0;
            u32 view_ilpos = GetViewedCarSegment(0)->ilpos;
            IdealPoint* s = p.seg;
            while (IsTeleportSpotBlocked(&s->pos, &s->dir)) {
                if (IsIlposNear(s->ilpos, view_ilpos)) {
                    near = 1;
                    break;
                }
                s = s->next;
            }
            p.seg = s;
            if (near) {
                DebugPrint("deity: bad-teleport AI is quick-repairing, not teleporting. (%d@%d)", car_index,
                            gPhysicsFrame);
                quick = 1;
            }
        } else {
            quick = 1;
        }
    }
    if (quick) {
        car->RestoreDamage();
    } else {
        CarPlace t;
        t.surface_flags = -1;
        GetTeleportSpot(&t, &p);
        c->Teleport(&t);
    }
}

// Whether DeityCar::Update counts car_index's laps: gDeityAI->CanCountLaps decides. The gDeityRaceEvent fallback
// without gDeityAI never runs (see top).
int CanCountCarLapCrossings(int car_index) {
    int ok = 1;
    int busy = 0;
    if (gDeityAI && gDeityAI->CanCountLaps(car_index, gDeityProxyList[car_index].ai)) {
        busy = 1;
    }
    if (!busy) {
        int r = !gDeityAI && gDeityRaceEvent;
        if (!r) {
            ok = 0;
        }
    }
    return ok;
}

// qsort order for car numbers: cars that finished (finishLap is the total laps + 1) come first, by lower finish time;
// then the others by higher lap, and for equal laps by higher rank value.
int SortByLapTimeAndRank(const void* pa, const void* pb) {
    DeityCar* a = &gDeityProxyList[*(const s32*)pa];
    DeityCar* b = &gDeityProxyList[*(const s32*)pb];
    bool aFin = gTotalLaps + 1 == a->finishLap;
    bool bFin = gTotalLaps + 1 == b->finishLap;
    s32 ap = a->State2()->lap;
    s32 ar;
    s32 bp = b->State2()->lap;
    ar = a->rank;
    s32 br = b->rank;
    if (aFin && bFin) {
        f32 ta = a->finishTime;
        f32 tb = b->finishTime;
        if (FAbs(ta - tb) <= FLT_EPSILON) {
            return 0;
        }
        if (tb < ta) {
            return 1;
        }
        return -1;
    }
    if (aFin || bFin) {
        return aFin ? -1 : 1;
    }
    if (ap == bp) {
        return br - ar;
    }
    return bp - ap;
}

// Exposes the same state as State. For two unfinished cars the sort favors the higher lap, then the higher rank.
DState* DeityCar::State2(void) { return &state; }

// Sorts gCarsByPlace with SortByLapTimeAndRank and writes 1-based place into each proxy's state.
void SortAndAssignPlaces(void) {
    qsort(gCarsByPlace, gDeityCarCount, 4, SortByLapTimeAndRank);
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[gCarsByPlace[i]].state.place = i + 1;
    }
}

// Steps camera slot's next target on by car (ApplyPendingCameraOffsets's offset) from its current target, wrapping:
// in place order (from first place when the target is no car); by car number only in packet playback (never).
void OffsetCameraTarget(int slot, int car) {
    int base = GetCameraTarget(slot);
    if (IsPhysicsPacketPlayback()) {
        SetCameraNextTarget((gDeityCarCount + (car + base)) % gDeityCarCount, slot);
    } else {
        int k = 0;
        if (base >= 0 && base < gDeityCarCount) {
            k = gDeityProxyList[base].State()->PlaceIndex();
        }
        SetCameraNextTarget(gCarsByPlace[(gDeityCarCount + (car + k)) % gDeityCarCount], slot);
    }
}

// ProcessGreenFlagActivation forwards nonzero camera offsets before checking for pause.
void ApplyPendingCameraOffsets(void) {
    for (int i = 0; i < 4; i++) {
        int car_offset = TakePendingCameraOffset(i);
        if (car_offset) {
            OffsetCameraTarget(i, car_offset);
        }
    }
}

// DeityCar::UpdateStuck sets mask 4 when stuck exceeds 29.97 and clears it otherwise.
void SetFlagBit(u32* flags, u32 bit, int on) {
    if (on) {
        *flags |= bit;
    } else {
        *flags &= ~bit;
    }
}

// Counts the calls in a row in which the car moves backward along its line (IsMovingBackward at 16 / 3.6); flag 4 of
// the state is set while that count is above 29.97.
void DeityCar::UpdateStuck(void) {
    if (follower->IsMovingBackward(&car->vel, 16.0f / 3.6f)) {
        stuck++;
    } else {
        stuck = 0;
    }
    bool over = (f32)stuck > 29.97f;
    SetFlagBit(&state.flags, 4, over);
}

// Impairment stores the physics time. Race events also call AwardsCarCollision,
// whose body leaves the awards unchanged.
void DeityCar::Impair(int who) {
    state.impaired = 1;
    state.impairedTime = gPhysicsTime;
    if (gDeityRaceEvent) {
        AwardsCarCollision(index, who, 2);
    }
}

// Counts a start/finish crossing at t for an unlocked, unfinished car: a new lap (lap times after lap 0, leader lap,
// the finish at gTotalLaps + 1) when lap equals finishLap, else only lap + 1.
void DeityCar::RecordLapCrossing(f32 t) {
    if (!locked && !finished) {
        s32 lap = state.lap;
        if (lap == finishLap) {
            if (lap > 0) {
                f32 dt = t - finishTime;
                f32 best = state.best;
                state.last = dt;
                if (best > 0.1f) {
                    state.best = MinF(best, dt);
                } else {
                    state.best = dt;
                }
                finishTime = t;
                car->Lap();
                OnDeityCarUpdate(index, dt);
            }
            s32 l = state.lap + 1;
            state.lap = l;
            if (l > gLeaderLap) {
                gLeaderLap = l;
                if (l == gTotalLaps + 1) {
                    gLeaderDone = 1;
                }
            }
            s32 nl = state.lap;
            finishLap = nl;
            if (nl == gTotalLaps + 1) {
                DebugPrint("deity: car %d finishes at %1.2f on lap %d", index, t, nl);
                finished = 1;
                state.mode = 3;
                car->SetLink(3);
                GetGameMode()->OnCarFinish(car, state.place);
                RecordFinishPlace(index, state.place);
                DisableAwardsForCar(index);
                if (car->type == 'PCAR') {
                    if (++gPlayerCarsFinished == gDeityPlayerCount) {
                        DebugPrint("deity: locking current finish order");
                        for (int i = 0; i < gDeityCarCount; i++) {
                            gDeityProxyList[i].locked = 1;
                        }
                    }
                }
            }
        } else {
            state.lap = lap + 1;
        }
    }
}

// Sets up the slot for body (CarBody::Init, through InitDeityCarSlot): index, start slot and place from car_index,
// and its centre-line IdealFollower and racing-line CenterLine on that car's lines; counts player cars.
void DeityCar::Initialize(int car_index, CarBody* body) {
    index = car_index;
    car = body;
    start = car_index;
    state.place = car_index + 1;
    PathSet* ps = GetRacingLines();
    follower = new ("Deity:center_line") IdealFollower(1, ps->CenterFor(car_index));
    line = new ("Deity:racing_line") CenterLine;
    line->link = follower;
    line->SetLine(ps->LineFor(car_index));
    if (body->type == 'PCAR') {
        gDeityPlayerCount++;
    }
}

// Starts the centre-line follower at the car's front point and heading (reset and start_point passed to Start) and
// puts its racing-line follower there (CarBody::SetState, through ResetCarCenterLines).
void DeityCar::ResetCenterLines(int reset, IdealPoint* start_point) {
    CarBody* body = car;
    ValVec3 p;
    AddScaledVec3(&p, body->world.pos, body->mtx.rot.z, body->front_extent_z);
    V2C pos;
    pos.SetXZ(p);
    V2C dir;
    dir.SetXZ(car->mtx.rot.z);
#ifndef __MWERKS__
    // PORT: a follower that was never positioned has a null segment, which Start would read (a fault on the PC).
    if (!start_point && !follower->il.seg && follower->line) {
        start_point = follower->line->points;
    }
#endif
    follower->Start(&pos, &dir, reset, start_point);
    line->SetPosition(&pos, &dir, 0);
}

// Calls GetRacingLines()->Snap at the car's position, attaches its line follower to LineFor(index), and copies the
// follower's il into racing.
void DeityCar::AttachToLines(void) {
    CarBody* body = car;
    GetRacingLines()->Snap(body->index, &body->mtx.pos.x);
    ValVec3 q;
    AddScaledVec3(&q, car->world.pos, car->mtx.rot.z, car->front_extent_z);
    V2C p;
    p.SetXZ(q);
    line->Attach(GetRacingLines()->LineFor(index), &p, 0);
#ifndef __MWERKS__
    // PORT: Attach leaves the follower unpositioned when the line did not change; the first reset then reads a null
    // segment. Before the grid placement the car's position can be uninitialised: start at the line's first point.
    if (!line->il.seg) {
        IdealLineRes* rl = GetRacingLines()->LineFor(index);
        line->SetPosition(
            &p, 0, (car->world.pos.x == car->world.pos.x && __fabs(car->world.pos.x) < 1e6f) ? 0 : (rl ? rl->points : 0));
        if (!line->il.seg && rl) {
            line->SetPosition(&p, 0, rl->points);
        }
    }
#endif
    CenterLine* l = line;
    racing.seg = l->il.seg;
    racing.t = l->il.t;
    racing.mode = l->il.mode;
}

// Gives the followers the car's current centre and racing lines, resets the centre one and copies both positions into
// ideal and racing (ResetDeity calls it).
void DeityCar::UpdatePathData(void) {
    PathSet* ps = GetRacingLines();
    follower->SetLine(ps->CenterFor(index));
    line->SetLine(ps->LineFor(index));
    follower->Reset();
    CenterLine* l = line;
    IdealFollower* f = follower;
    ideal.seg = f->il.seg;
    ideal.t = f->il.t;
    ideal.mode = f->il.mode;
    racing.seg = l->il.seg;
    racing.t = l->il.t;
    racing.mode = l->il.mode;
}

// Per-car update, each tick (StepCarBodies): moves both followers to the car's front point, keeps the last forward line
// positions, sets rank, queues a forward start/finish crossing or takes a lap off a backward one (both only while
// laps count), keeps flag 4 (wrong way) and, for a player in split screen, sets the catch-up boost.
void DeityCar::Update(void) {
    f32 now = gPhysicsTime;
    state.lap_time = now - finishTime;
    ValVec3 q;
    AddScaledVec3(&q, car->world.pos, car->mtx.rot.z, car->front_extent_z);
    V2C p;
    p.SetXZ(q);
    PathSet* ps = GetRacingLines();
    follower->Attach(ps->CenterFor(index), &p, 0);
    line->Attach(ps->LineFor(index), &p, 0);
    // When lap counting is off, remap crossing codes to ordinary steps. gForcePlayerCrossing is only 0 (see top).
    int free = CanCountCarLapCrossings(index) && !gUnlimitedLaps;
    f32 back = 0.0f;
    int r = follower->Track(&p, &back);
    if (!free || gUnlimitedLaps) {
        if (r == 0) {
            r = 2;
        } else if (r == 1) {
            r = 3;
        }
    }
    if (r == 2 || r == 0) {
        CenterLine* l = line;
        IdealFollower* f = follower;
        ideal.seg = f->il.seg;
        ideal.t = f->il.t;
        ideal.mode = f->il.mode;
        racing.seg = l->il.seg;
        racing.t = l->il.t;
        racing.mode = l->il.mode;
    }
    line->Update(&p);
    IdealFollower* f = follower;
    if (f->flag) {
        SetRank(index);
    } else {
        SetRank(f->GetAbsoluteIlpos(&f->il));
    }
    int cross = r == 0;
    if (gForcePlayerCrossing && car->type == 'PCAR' && !gWaitingForGreenFlag && !(gPhysicsFrame & 0x3F)) {
        cross = 1;
    }
    if (cross) {
        RecordCrossing(index, now - back);
        SetRank(gCenterLineLength);
    }
    if (r == 1) {
        s32 l = state.lap - 1;
        state.lap = MaxI(l, 0);
    }
    if (GetGameMode()->UsesStuckTimer()) {
        UpdateStuck();
    }
    // Use the largest gap to a better placed PCAR. Boost rises from 0 to 1 as the gap goes from 2 s to 10 s.
    if (gDeityPlayerCount > 1 && Car()->type == 'PCAR') {
        f32 lead = 0.0f;
        for (int i = 0; i < gDeityCarCount; i++) {
            DeityCar* o = &gDeityProxyList[i];
            CarBody* oc = o->Car();
            if (i != index && oc->type == 'PCAR') {
                if (State()->place > (o->State()->place)) {
                    f32 d = CalculateRankDifference(i, index);
                    lead = MaxF(lead, d);
                }
            }
        }
        Car()->boost = LerpRange(2.0f, 10.0f, 0.0f, 1.0f, lead);
    }
}

// Clears *flags to zero, then forwards to gDeityAI->GetDriveTarget when gDeityAI is non-null.
void DeityCar::GetDriveTarget(V2* pos, f32* speed, u32* flags) {
    *flags = 0;
    if (gDeityAI) {
        gDeityAI->GetDriveTarget(pos, speed, index, &ai, flags);
    }
}

// Clears *flags to zero, then forwards to gDeityAI->GetGridTarget when gDeityAI is non-null.
void DeityCar::GetGridTarget(V2* pos, f32* speed, u32* flags) {
    *flags = 0;
    if (gDeityAI) {
        gDeityAI->GetGridTarget(pos, speed, index, &ai, flags);
    }
}

// Sets up the deity for a race (InitializeRacePhysics calls it), such as the teleport regions, the "Unlimited Laps"
// switch, the DeityCar list and gDeityAI (the game mode's CreateDeityTaskMgr, else CreateSubTaskManager(0)).
void InitDeity(EventDesc* race_desc) {
    gBadTeleportBounds = LoadBoundSet("bad_teleport.val");
    gBridgeTeleportBounds = LoadBoundSet("bridge_teleport.val");
    AddTuneSwitch("Unlimited Laps", &gUnlimitedLaps);
    u32 event_type = race_desc->type;
    gDeityRaceEvent = (event_type >> 8) & 1;
    gAutoStartGreenFlag = (event_type >> 9) & 1;
    s32 n = *GetPhysicsSeed();
    gDeityCarCount = n;
    gDeityPlayerCount = 0;
    gDeityProxyList = new ("proxy_list") DeityCar[n];
    gTotalLaps = GetEventLaps(GetPhysicsRaceOpts());
    gDeityAI = GetGameMode()->CreateDeityTaskMgr();
    if (!gDeityAI) {
        gDeityAI = CreateSubTaskManager(0);
    }
    gForcePlayerCrossing = 0;
}

// Deletes the car's ideal follower and then its center line.
DeityCar::~DeityCar(void) {
    delete follower;
    delete line;
}

// InitDeity creates one entry per car. Each starts with no car or
// line follower and with both index and start unset.
DeityCar::DeityCar(void) {
    memset(&state, 0, sizeof(state));
    car = 0;
    finishTime = 0.0f;
    index = -1;
    start = -1;
    follower = 0;
    line = 0;
}

// Frees what InitDeity made (CleanupRaceSession calls it): the DeityCar list, gDeityAI and both teleport region sets.
void FreeDeity(void) {
    delete[] gDeityProxyList;
    gDeityProxyList = 0;
    gDeityCarCount = 0;
    if (gDeityAI) {
        delete gDeityAI;
        gDeityAI = 0;
    }
    if (gBadTeleportBounds) {
        DeleteBoundSet(gBadTeleportBounds);
        gBadTeleportBounds = 0;
    }
    if (gBridgeTeleportBounds) {
        DeleteBoundSet(gBridgeTeleportBounds);
        gBridgeTeleportBounds = 0;
    }
}

// Caches the utility center line's total length for car ranking.
void StoreCenterLineLength(void) {
    gCenterLineLength = GetUtilCenterline()->line->total;
}

// Stores the green flag time and marks it set for the race start and countdown checks.
void SetGreenFlagTime(f32 t) {
    gGreenFlagTime = t;
    gGreenFlagTimeSet = 1;
}

// Sets race state 3 when physics consumes the pending end request from the fade callback.
void FinishRaceState(void) { SetRaceState(3); }

// Hand a car back to the AI and its HUD slot.
static inline void ReleaseCar(DeityCar* c) {
    c->car->SetLink(2);
    EnableAwardsForCar(c->index);
}

// Applies pending camera offsets; unpaused, once gGreenFlagTime is set and reached, moves race state 0 to 1 (cars
// released) and ends the green flag wait after gGreenFlagMessageTime (pushed back while loading).
void ProcessGreenFlagActivation(void) {
    ApplyPendingCameraOffsets();
    if (IsPhysicsPaused()) {
        return;
    }
    int race_state = GetRaceState();
    f32 now = gPhysicsTime;
    if (!gGreenFlagTimeSet) {
        return;
    }
    if (!(now >= gGreenFlagTime)) {
        return;
    }
    if (!race_state) {
        SetRaceState(1);
        for (int i = 0; i < gDeityCarCount; i++) {
            ReleaseCar(&gDeityProxyList[i]);
        }
    }
    if (gWaitingForGreenFlag == 1 && IsLoadingWaiting()) {
        gGreenFlagMessageTime += kFrameTime;
    }
    if (gWaitingForGreenFlag == 1 && now > gGreenFlagMessageTime) {
        DebugPrint("deity: green flag!");
        gWaitingForGreenFlag = 0;
        for (int i = 0; i < gDeityCarCount; i++) {
            gDeityProxyList[i].state.mode = gWaitingForGreenFlag;
        }
        if (gAutoStartGreenFlag) {
            StartGreenFlag();
        }
    }
}

// Unpaused: ranks the queued crossings' unlocked cars by queue order, re-sorts the places, records each crossing
// (DeityCar::RecordLapCrossing), empties the queue and updates gDeityAI.
void ProcessLapCrossings(void) {
    if (IsPhysicsPaused()) {
        return;
    }
    Crossing* crossing = gCrossingQueue.e;
    CrossQueue* queue = &gCrossingQueue;
    for (int i = 0; i < queue->n; crossing++, i++) {
        int rank = gCenterLineLength - i + 9;
        if (!gDeityProxyList[crossing->car].locked) {
            gDeityProxyList[crossing->car].rank = rank;
        }
    }
    SortAndAssignPlaces();
    for (int i = 0; i < gCrossingQueue.n; i++) {
        Crossing* crossing = &queue->e[i];
        gDeityProxyList[crossing->car].RecordLapCrossing(crossing->time);
    }
    gCrossingQueue.n = 0;
    if (gDeityAI) {
        gDeityAI->Update();
    }
}

// qsort order for car numbers by ascending state.qual (ResetDeity's start order); a qual below 1 sorts as 100000.
int CompareCarQualities(const void* pa, const void* pb) {
    DeityCar* ca = &gDeityProxyList[*(const s32*)pa];
    DeityCar* cb = &gDeityProxyList[*(const s32*)pb];
    f32 a = ca->State()->qual;
    f32 b = cb->State()->qual;
    if (a < 1.0f) {
        a = 100000.0f;
    }
    if (b < 1.0f) {
        b = 100000.0f;
    }
    if (a < b) {
        return -1;
    }
    return a > b;
}

// For the starting ranks, estimate each computer truck's qualifying time from its racing line and skill,
// with a small random variation. Other trucks get -1, which the ranking treats as no qualifying time.
// Unused: a preset time outside the near-zero range would replace the result after that calculation.
// Race setup gives every truck a preset of zero.
inline void DeityCar::SetQual(void) {
    f32 v = -1.0f;
    if (car->def.type == kCarComputer) {
        v = GetAiQualifyValue(index);
    }
    f32 q = car->def.qualTime.v;
    if (!NearZero(q)) {
        v = q;
    }
    state.qual = v;
}
// Clears the race counters, assigns each truck a centre line and a racing line and sets the wait before racing begins.
// The wait is 9 seconds in Excite Race, 5 in Versus or a Tutorial challenge, 7.75 in Crush, Gate or Ring
// and zero on the Tutorial lesson list. Loading can extend the wait. Trucks can move before racing begins.
// The game ranks computer trucks by qualifying time, shortest first. Player trucks have no qualifying time
// and rank behind all computer trucks. For each computer truck the game divides the time for its racing line
// by its race skill, then randomly adds or subtracts up to 0.5% of that result.
// Outside Crush the skill is 1. In Excite Race all trucks share one racing line when the game ranks them, so
// only the random adjustment separates computer trucks.
// In Crush, skill affects the ranking, but truck list order determines where each truck starts. The game picks
// each truck's first target direction at random between straight ahead and 20 degrees to one side. The side
// alternates with each place in the ranking. A blocked path widens the range for the next attempt.
void ResetDeity(void) {
    static u8 warned;
    s32 order[kRaceCarSlots];
    gWaitingForGreenFlag = 1;
    if ((GetPhysicsRaceOpts()->flags & 1) || OptDirectToTrack()) {
        if (!warned) {
            warned = 1;
            DebugPrint("%s", "deity: using 'test mode' quick intro duration");
        }
        f32 now = gPhysicsTime;
        gGreenFlagMessageTime = now + 0.5f;
    } else {
        f32 now = gPhysicsTime;
        gGreenFlagMessageTime = now + GetArenaIntroTime();
    }
    gLeaderDone = 0;
    gLeaderLap = 0;
    gGreenFlagTime = 0.0f;
    gPlayerCarsFinished = 0;
    gGreenFlagTimeSet = 0;
    memset(gCarsByPlace, -1, sizeof(gCarsByPlace));
    GetRacingLines()->Reset();
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[i].UpdatePathData();
    }
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[i].SetQual();
    }
    for (int i = 0; i < gDeityCarCount; i++) {
        order[i] = i;
    }
    qsort(order, gDeityCarCount, 4, CompareCarQualities);
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[order[i]].start = i;
    }
}

void SetGreenFlagTime(f32 t);

// Starts the race: race state 0, each DeityCar::Reset, places from the start order, the green flag time 2 ticks on;
// then grid slots (it moves no car): two columns, 5 m left and right (one centre column if racing alone), and in each
// slot the car ahead in its column.
void ResetDeityRace(void) {
    gGreenFlagTimeSet = 0;
    SetRaceState(0);
    gCrossingQueue.n = 0;
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[i].Reset();
    }
    for (int i = 0; i < gDeityCarCount; i++) {
        gCarsByPlace[gDeityProxyList[i].state.PlaceIndex()] = i;
    }
    if (gDeityAI) {
        gDeityAI->Reset();
    }
    f32 now = gPhysicsTime;
    SetGreenFlagTime(2.0f * kFrameTime + now);
    bool solo = gDeityCarCount == 1;
    f32 left = solo ? 0.0f : -kGridColumnOffset;
    f32 right = solo ? 0.0f : kGridColumnOffset;
    CarBody* lastRight = 0;
    CarBody* lastLeft = 0;
    for (int i = 0; i < gDeityCarCount; i++) {
        DeityCar* c = &gDeityProxyList[gCarsByPlace[i]];
        DState* st = &c->state;
        if ((i & 1) || solo) {
            st->grid.ahead = lastRight;
            st->grid.lane = right;
            lastRight = c->Car();
        } else {
            st->grid.ahead = lastLeft;
            st->grid.lane = left;
            lastLeft = c->Car();
        }
    }
    GetRacingLines()->Assign();
}

// Readies the car for a race (ResetDeityRace calls it): a cleared DState at its start place in mode 1 (the grid), its
// finish, rank, lock, ai and stuck fields 0, car link 0 and its awards off.
void DeityCar::Reset(void) {
    memset(&state, 0, sizeof(state));
    state.place = start + 1;
    finishLap = 0;
    finishTime = 0.0f;
    rank = 0;
    locked = 0;
    finished = 0;
    ai = 0;
    stuck = 0;
    car->SetLink(0);
    DisableAwardsForCar(index);
    state.mode = 1;
}

// The race controller has no post-race entry work here. The caller enables replay and advances the message serial.
void DeityEnterPostRace(void) {}

// Fills snapshot with the deity's standings: car and player counts, leader_done, unfinished until every player car
// has finished, and each car's state.place with no score; returns 1 (FillDefaultResults and FillRaceStandings call it).
int InitializeDeitySnapshot(RaceStandings* snapshot) {
    memset(snapshot, 0, sizeof(RaceStandings));
    snapshot->count = gDeityCarCount;
    snapshot->player_count = gDeityPlayerCount;
    snapshot->isRingChallenge = 0;
    snapshot->leader_done = gLeaderDone;
    snapshot->unfinished = gPlayerCarsFinished < gDeityPlayerCount;
    for (int i = 0; i < gDeityCarCount; i++) {
        RaceResultEntry* snap_car = &snapshot->entries[i];
        snap_car->place = gDeityProxyList[i].state.place;
        snap_car->score = 0;
        snap_car->status = 0;
    }
    return 1;
}

s32 GetLeaderLap(void);

// Fills the status packet: race progress, each car's DState, and the countdown (int)(gGreenFlagTime - now) + 1 (-1
// before that time is set, 0 once the race state is not 0).
void FillDeityStatus(StatePacket* status) {
    memset(&status->progress, 0, sizeof(RaceProgress));
    status->progress.leaderLap = GetLeaderLap();
    status->progress.first = GetCarIdByPlace(0);
    s32 m = gWaitingForGreenFlag;
    if (gAutoStartGreenFlag) {
        m = 0;
    }
    status->progress.waitingForGreenFlag = m;
    status->progress.waitingForGreenFlagCopy = m;
    status->progress.start = gGreenFlagTime;
    status->progress.time = GetTimeToGreenFlag();
    status->progress.laps = gTotalLaps;
    for (int i = 0; i < gDeityCarCount; i++) {
        status->racers[i] = *gDeityProxyList[i].State();
    }
    if (!GetRaceState()) {
        if (gGreenFlagTimeSet) {
            f32 now = gPhysicsTime;
            status->countdown = (int)(gGreenFlagTime - now) + 1;
        } else {
            status->countdown = -1;
        }
    } else {
        status->countdown = 0;
    }
}

// Returns an unchecked pointer into the race's car controller array, indexed by car number rather than place.
DeityCar* GetDeityCarByIndex(int i) { return &gDeityProxyList[i]; }

// Takes a car index directly to its race controller. It does not convert from race order or check bounds.
DeityCar* GetDeityCar(int i) { return GetDeityCarByIndex(i); }

// Returns the event lap target cached at race setup. Only the unused solo race would override it with 200.
s32 GetTotalLaps(void) { return gTotalLaps; }

// Initializes the indexed deity slot for this car and returns a pointer to that slot.
DeityCar* InitDeityCarSlot(int car_index, CarBody* car) {
    DeityCar* c = &gDeityProxyList[car_index];
    c->Initialize(car_index, car);
    return c;
}

// Returns the number of car controllers allocated for the race, including nonplayers. Teardown clears the count.
s32 GetRacerCount(void) { return gDeityCarCount; }

// Reads the finish latch. An unlocked car sets it on a counted crossing into target lap plus one. Reset clears it.
int IsCarFinished(int i) { return gDeityProxyList[i].finished; }

// Maps a zero-based position in the race order to a car index. Position zero is the leader.
int GetCarIdByPlace(int place) { return gCarsByPlace[place]; }

// Reads the lap stored in the car's race state, including zero after reset. It does not clamp to a display lap.
u32 GetDeityCarLap(int i) { return gDeityProxyList[i].State()->lap; }

// The gap between cars a and b: 500 per lap the better-placed car is ahead (one less when the other's rank is higher),
// or when that is 0 the absolute CalculateTimeDifference of their centre-line followers.
f32 CalculateRankDifference(int a, int b) {
    s32 loLap;
    s32 hiLap;
    s32 d;
    DeityCar* ca = &gDeityProxyList[a];
    DeityCar* cb = &gDeityProxyList[b];
    DeityCar* hi;
    DeityCar* lo;
    if (ca->state.place - 1 < cb->state.place - 1) {
        hi = ca;
        lo = cb;
    } else {
        hi = cb;
        lo = ca;
    }
    loLap = lo->state.lap;
    hiLap = hi->state.lap;
    d = hiLap - loLap - ((u32)hi->rank < (u32)lo->rank ? 1 : 0);
    if (d != 0) {
        return 500.0f * (f32)d;
    }
    return (f32)AbsD(CalculateTimeDifference(lo->follower, hi->follower));
}

// Returns the zero-based grid slot. Race reset uses that slot plus one for the initial place.
s32 GetCarStartSlot(int i) { return gDeityProxyList[i].start; }

// Returns the grid AI start time, set two physics steps ahead at reset. The countdown uses a separate message time.
f32 GetGreenFlagTime(void) { return gGreenFlagTime; }

// Gives the seconds until the scheduled green flag, which loading can delay. Grid release has its own timer.
// The time left is zero exactly at the deadline and negative afterward. A tick can skip straight past zero.
f32 GetTimeToGreenFlag(void) {  // until the "green flag!" message (then negative), not gGreenFlagTime
    f32 t = gPhysicsTime;
    return gGreenFlagMessageTime - t;
}

// Reports the highest lap reached since the leader counter was cleared, including the finish crossing.
s32 GetLeaderLap(void) { return gLeaderLap; }

// Forwards both car indices, the contact point and impulse to the deity AI when present.
void NotifyDeityCarContact(CarBody* a, CarBody* b, const RVec3* point, const RVec3* vector) {
    if (gDeityAI) {
        gDeityAI->OnCarContact(a->index, b->index, point, vector);
    }
}

// Forwards reset and start to the indexed car. The only caller passes zero for reset and the placement's start.
void ResetCarCenterLines(int i, int reset, IdealPoint* start) {
    gDeityProxyList[i].ResetCenterLines(reset, start);
}

// Selects a racing line by the car's position (where supported) and puts its racing-line follower (line) at its front.
void AttachCarToLines(int i) { gDeityProxyList[i].AttachToLines(); }

// Re-places the car's racing line follower at the point front_extent_z ahead of the car, searching from the line point
// whose ilpos is nearest ideal.seg's.
void ResetCenterLinePosition(int car_index) {
    DeityCar* c = &gDeityProxyList[car_index];
    CenterLine* l = c->Line();
    IdealPoint* best;
    if (c->ideal.seg) {
        u32 want = c->ideal.seg->ilpos;
        IdealPoint* p = l->GetLine()->points;
        s32 bestD = 0x7FFFFFFF;
        best = 0;
        do {
            s32 d = p->ilpos - want;
            if (d < 0) {
                d = -d;
            }
            if (d < bestD) {
                bestD = d;
                best = p;
            }
            p = p->next;
        } while (p != l->GetLine()->points);
    } else {
        best = 0;
    }
    CarBody* car = c->Car();
    ValVec3 q;
    AddScaledVec3(&q, car->world.pos, car->mtx.rot.z, car->front_extent_z);
    V2C pos;
    pos.SetXZ(q);
    l->SetPosition(&pos, 0, best);
}

// Unused: (see top) its one caller, FinalizeRaceResults, calls it only in physics mode 1. Would GamePanic first.
void UpdateQualifyInfo(int i, s32 start, f32 qual) {
    GamePanic("+DeityStuffQualifyInfo(%d, %d, %f)", i, start, qual);
    gDeityProxyList[i].start = start;
    gDeityProxyList[i].state.qual = qual;
}

// Unused mode 7 key handler. Would decline every key so normal handling could continue.
int DeityModeKey(int) { return 0; }

// Unused mode 7 draw callback. It would issue no drawing commands.
void DeityModeDraw(void) {}

// Reads impairment for engine sound, draw flag 0x40 and setup restoration. A rated Crush kill impairs the victim.
int DeityCar::IsImpaired(void) { return state.impaired; }

// Passes the player's self-righting check. The body still needs at most two grounded wheels and up Y below 0.35.
int DeityCar::v14(void) { return 1; }

// Unused network car hook. The sole caller would invoke it after clearing the controls, with no effect.
void DeityCar::v24(void) {}
