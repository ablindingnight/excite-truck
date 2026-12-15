// Deity (0x801B06D8-0x801B32C8): the race overseer. One DeityCar (0x80 bytes) per car tracks its centre-line
// and racing-line followers, laps and finish; it teleports cars back onto the track (avoiding the start/finish
// line and the "bad_teleport" regions, lifting cars onto bridges), queues lap crossings in time order, ranks the
// cars and locks the finish order, and runs the race intro countdown ("green flag").
// Names are guesses apart from the strings.
// Talks to: idealline, phystask, amaster, awards, arenabnd, carbody.
#include <string.h>
#include "game/common.h"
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
#include "game/centerline.h"
#include "game/pathset.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/plainvec.h"
#include "game/tscale.h"
#include "game/mathutil.h"
#include "game/groundvis.h"
#include "game/rvec.h"
#include "game/units.h"
#include "game/startgrid.h"
#include "game/cartypes.h"

extern "C" {
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);

extern f32 gPhysicsTime;    // time
extern s32 gPhysicsFrame;    // frame
extern f32 __float_epsilon[];  // FLT_EPSILON

// The AI sub-task manager (CreateSubTaskManager, CSubTaskMgr family: destructor at 0x08).
class DAI {
public:
    virtual ~DAI(void);
    virtual int v0C(void* a, void* b, int c, void* d, void* e);
    virtual int v10(void* a, void* b, int c, void* d, void* e);
    virtual int v14(int a, int b);
    virtual void v18(int a, int b, int c, int d);
    virtual void v1C(void);
    virtual void v20(void);
    virtual int v24(void);
    virtual int v28(void* a, int b, int c, int d);
};

class DMaster {
public:
    virtual ~DMaster(void) {}  // slot 0x08 is the game mode's destructor (two slots on the PC Itanium ABI)
    virtual void m0C(void);
    virtual void m10(void);
    virtual void m14(void);
    virtual void m18(void);
    virtual void m1C(void);
    virtual void m20(void);
    virtual void m24(void);
    virtual void m28(void);
    virtual void m2C(void);
    virtual void m30(void);
    virtual void m34(void);
    virtual void m38(void);
    virtual void m3C(void);
    virtual void m40(void);
    virtual void m44(void);
    virtual void m48(void);
    virtual void m4C(void);
    virtual void m50(void);
    virtual void m54(void);
    virtual void m58(void);
    virtual void m5C(void);
    virtual void m60(void);
    virtual void m64(void);
    virtual void m68(void);
    virtual void m6C(void);
    virtual void m70(void);
    virtual void m74(void);
    virtual void m78(void);
    virtual void m7C(void);
    virtual void m80(void);
    virtual void m84(void);
    virtual void m88(void);
    virtual void m8C(void);
    virtual void m90(void);
    virtual void Finished(DCar* car, s32 place);  // 0x94
    virtual void m98(void);
    virtual void m9C(void);
    virtual void mA0(void);
    virtual void mA4(void);
    virtual void mA8(void);
    virtual void mAC(void);
    virtual void mB0(void);
    virtual void mB4(void);
    virtual void mB8(void);
    virtual void mBC(void);
    virtual void mC0(void);
    virtual void mC4(void);
    virtual void mC8(void);
    virtual void mCC(void);
    virtual void mD0(void);
    virtual void mD4(void);
    virtual void mD8(void);
    virtual int mDC(void);
    virtual void mE0(void);
    virtual void mE4(void);
    virtual DAI* GetAI(void);  // 0xE8
};


struct Crossing {
    s32 car;
    f32 time;
};

struct CrossQueue {
    Crossing e[8];  // offset 0x0
    s32 n;          // offset 0x40
};

struct TeleportInfo {
    u8 pad0[0x18];
    ValVec3 dir;   // offset 0x18
    ValVec3 pos;   // offset 0x24
    ValVec3 vel;   // offset 0x30
    s32 a3C;       // offset 0x3C
    s16 a40;       // offset 0x40
};

void* gBadTeleportBounds;  // bad-teleport regions
void* gBridgeTeleportBounds;  // bridge-teleport regions
u8 gForcePlayerCrossing;
s32 gDeityCarCount;    // cars
s32 gDeityPlayerCount;    // player cars
s32 gTotalLaps;    // laps
DeityCar* gDeityProxyList;
s32 gCenterLineLength;    // centre-line points
DAI* gDeityAI;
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
s32 gCarsByPlace[8];  // cars by place

extern "C" {
int IsPointInBoundSet(void* regions, f32 x, f32 z);
void* LoadBoundSet(const char* name);
void DeleteBoundSet(void* regions);
void PlaceCarAtLinePos(TeleportInfo* t, ILPos* at, f32 a);
int GetGroundHeightAndNormal(const f32* pos, f32* h, f32* outN, s32* outTri, int (*filter)(s32));
void MarkCarPlacementTime(DCar* car);
void RestoreCarDamage(DCar* car);
void SetCarLink(DCar* car, int mode);
s32* GetPhysicsSeed(void);  // physics.cpp: the race seed
s32 GetEventLaps(const RaceOpts* race);
DMaster* GetGameMode(void);
DAI* CreateSubTaskManager(int a);
void AddTuneSwitch(const char* key, u8* out);

int GetMasterRespawn(int car, TeleportInfo* t, int a);
int TakePendingCameraOffset(int slot);
int IsMovingBackward(IdealFollower* f, void* p, f32 k);
void OnDeityCarUpdate(int car, f32 t);
void RecordFinishPlace(int car, int place);
void DisableAwardsForCar(int car);
void EnableAwardsForCar(int car);
void AwardsCarCollision(int car, int a, int b);
void SetRaceState(int a);
}  // extern "C"
extern "C" {
void StartGreenFlag(void);
f32 CalculateTimeDifference(const IdealFollower* a, const IdealFollower* b);

int GetCarIdByPlace(int place);
int IsDeityCarPlayer(int car);
void AttachCarToLines(int car);
void ResetLineFollowerPosition(int car_index);

int IsTeleportSpotBlocked(const V2* pos, const V2* dir) {
    for (f32 distance = 0.0f; distance < 33.333332f; distance += 6.0f) {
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

void GetTeleportSpot(TeleportInfo* t, const ILPos* at) {
    ILPos p = *at;
    while (IsTeleportSpotBlocked(&p.seg->pos, &p.seg->dir)) {
        p.seg = p.seg->next;
    }
    PlaceCarAtLinePos(t, &p, 0.0f);
    t->a3C = 0;
    TScale(&t->vel, &t->dir, Mph(60.0f));
    ValVec3 v = t->pos;
    if (gBridgeTeleportBounds && IsPointInBoundSet(gBridgeTeleportBounds, v.x, v.z)) {
        v.y += 200.0f;
        f32 h;
        if (GetGroundHeightAndNormal(&v.x, &h, 0, 0, 0)) {
            t->pos.y = 0.6286f + h;
        }
    }
    t->pos.y += Ft(25.0f);
    t->vel.y = -0.5f * 9.81f;
}

u32 GetForwardTrackDistance(u32 from, u32 to, u32 length) {
    if (to < from) {
        to += length;
    }
    return to - from;
}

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
        memmove(&gCrossingQueue.e[i] + 1, &gCrossingQueue.e[i], (gCrossingQueue.n - i) * 8);
        gCrossingQueue.e[i] = crossing;
        gCrossingQueue.n++;
    }
}

static inline void CountCrossing(DeityCar* c, IdealPoint* from, IdealPoint* to) {  /* Helper name unproven */
    u32 forward_length;
    s32 idx;
    u32 back_length;
    idx = c->index;
    back_length = c->Ideal()->line->total;
    forward_length = c->Ideal()->line->total;
    u32 back = GetForwardTrackDistance(to->ilpos, from->ilpos, back_length);
    u32 fwd = GetForwardTrackDistance(from->ilpos, to->ilpos, forward_length);
    int backward = back < fwd;
    if (backward != 0) {
        for (IdealPoint* p = to->next, *e = from->next; p != e; p = p->next) {
            if (p->ilpos == 0) {
                s32 l = c->state.lap - 1;
                c->state.lap = l > 0 ? l : 0;
                break;
            }
        }
    } else {
        for (IdealPoint* p = from->next, *e = to->next; p != e; p = p->next) {
            if (p->ilpos == 0) {
                f32 now = gPhysicsTime;
                f32 tm = now - (1.0f / 59.94f) * (f32)(idx + 1) / 16.0f;
                RecordCrossing(idx, tm);
                break;
            }
        }
    }
}

void TeleportDeityCar(DeityCar* c, TeleportInfo* t) {
    IdealPoint* from = c->Ideal()->il.seg;
    c->Car()->Teleport(t);
    MarkCarPlacementTime(c->Car());
    IdealPoint* to = c->Ideal()->il.seg;
    CountCrossing(c, from, to);
    if (!(GetPhysicsRaceOpts()->type & 0x4000)) {
        RestoreCarDamage(c->Car());
        c->ClearImpaired();
    }
    c->stuck = 0;
    c->state.flags &= ~4;
}

}  // extern "C"

void DeityCar::ClearImpaired(void) {
    state.impaired = 0;
    state.impairedTime = -1.0f;
}

DCar* DeityCar::Car(void) { return car; }

IdealFollower* DeityCar::Ideal(void) { return follower; }

extern "C" {

struct LinePlace {
    IdealPoint* seg;
    f32 t;
    s32 mode;
};

void GetSafeLinePlace(LinePlace* out, LineFollower* follower) {
    IdealPoint* seg = follower->il.seg;
    out->seg = seg;
    out->t = follower->il.t;
    out->mode = follower->il.mode;
    f32 max_distance = follower->line->len[0] - 100.0f;
    if (seg->dist > max_distance) {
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
            out->seg = found;
        }
    }
}

void TeleportCarToTrack(int car_index) {
    DeityCar* c = &gDeityProxyList[car_index];
    TeleportInfo teleport;
    teleport.a40 = -1;
    bool isPlayer = c->Car()->type == 'PCAR';
    if (isPlayer) {
        AttachCarToLines(car_index);
        ResetLineFollowerPosition(car_index);
    }
    if (!GetMasterRespawn(car_index, &teleport, 0)) {
        if (!gDeityAI || !gDeityAI->v28(&teleport, car_index, gDeityProxyList->ai, 0)) {
            LinePlace line_place;
            line_place.seg = 0;
            line_place.mode = 10000;
            line_place.t = 0.0f;
            if (isPlayer) {
                LinePlace safe_place;
                GetSafeLinePlace(&safe_place, c->Line());
                line_place = safe_place;
            } else {
                line_place.seg = c->racing.seg;
                line_place.t = c->racing.t;
                line_place.mode = c->racing.mode;
            }
            GetTeleportSpot(&teleport, (ILPos*)&line_place);
        }
    }
    TeleportDeityCar(c, &teleport);
}

}  // extern "C"

LineFollower* DeityCar::Line(void) { return line; }

DState* DeityCar::State(void) { return &state; }

extern "C" {

int IsDeityCarPlayer(int i) { return gDeityProxyList[i].Car()->type == 'PCAR'; }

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

IdealPoint* GetViewedCarSegment(int view) { return gDeityProxyList[GetPlayerCarIndex(view)].racing.seg; }

int IsIlposNear(u32 a, u32 b) {
    u32 d = b - a;
    if (a > b) {
        d = a - b;
    }
    return d < 0x20000;
}

void TeleportCarNearPlace(int car_index, s32 place) {
    DeityCar* c = &gDeityProxyList[car_index];
    DCar* car = c->Car();
    bool isPlayer = car->type == 'PCAR';
    LinePlace p;
    p.seg = 0;
    p.t = 0.0f;
    p.mode = 10000;
    if (isPlayer) {
        AttachCarToLines(car_index);
        ResetLineFollowerPosition(car_index);
        LinePlace q;
        GetSafeLinePlace(&q, c->Line());
        p = q;
    } else {
        p.seg = c->racing.seg;
        p.t = c->racing.t;
        p.mode = c->racing.mode;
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
        RestoreCarDamage(car);
    } else {
        TeleportInfo t;
        t.a40 = -1;
        GetTeleportSpot(&t, (ILPos*)&p);
        TeleportDeityCar(c, &t);
    }
}

int CanCountCarLapCrossings(int car_index) {
    int ok = 1;
    int busy = 0;
    if (gDeityAI && gDeityAI->v14(car_index, gDeityProxyList[car_index].ai)) {
        busy = 1;
    }
    if (!busy) {
        int r = 0;
        if (!gDeityAI && gDeityRaceEvent) {
            r = 1;
        }
        if (!r) {
            ok = 0;
        }
    }
    return ok;
}

int SortByLapTimeAndRank(const void* pa, const void* pb) {
    DeityCar* a = &gDeityProxyList[*(const s32*)pa];
    DeityCar* b = &gDeityProxyList[*(const s32*)pb];
    bool aFin = gTotalLaps + 1 == a->finishLap;
    bool bFin = gTotalLaps + 1 == b->finishLap;
    s32 ap = ((DState*)a->State2())->lap;
    s32 ar;
    s32 bp = ((DState*)b->State2())->lap;
    ar = a->rank;
    s32 br = b->rank;
    if (aFin && bFin) {
        // NOTE (form unproven, verdict: legitimate source): named ta/tb set the load order (plain a->finishTime - b->finishTime: 4 rows).
        f32 ta = a->finishTime;
        f32 tb = b->finishTime;
        if ((f32)__fabs(ta - tb) <= __float_epsilon[0]) {
            return 0;
        }
        if (b->finishTime < a->finishTime) {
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

}  // extern "C"

DState* DeityCar::State2(void) { return &state; }

extern "C" {

void SortAndAssignPlaces(void) {
    qsort(gCarsByPlace, gDeityCarCount, 4, SortByLapTimeAndRank);
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[gCarsByPlace[i]].state.place = i + 1;
    }
}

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

void ApplyPendingCameraOffsets(void) {
    for (int i = 0; i < 4; i++) {
        int car_offset = TakePendingCameraOffset(i);
        if (car_offset) {
            OffsetCameraTarget(i, car_offset);
        }
    }
}

void SetFlagBit(u32* flags, u32 bit, int on) {
    if (on) {
        *flags |= bit;
    } else {
        *flags &= ~bit;
    }
}

void UpdateStuckTimer(DeityCar* c) {
    if (IsMovingBackward(c->follower, (u8*)c->car + 0x118, 16.0f / 3.6f)) {
        c->stuck++;
    } else {
        c->stuck = 0;
    }
    bool over = (f32)c->stuck > 29.97f;
    SetFlagBit(&c->state.flags, 4, over);
}

}  // extern "C"

void DeityCar::Impair(int who) {
    state.impaired = 1;
    state.impairedTime = gPhysicsTime;
    if (gDeityRaceEvent) {
        AwardsCarCollision(index, who, 2);
    }
}

extern "C" {

void RecordLapCrossing(DeityCar* c, f32 t) {
    if (!c->locked && !c->finished) {
        s32 lap = c->state.lap;
        if (lap == c->finishLap) {
            if (lap > 0) {
                f32 dt = t - c->finishTime;
                f32 best = c->state.best;
                c->state.last = dt;
                if (best > 0.1f) {
                    c->state.best = best < dt ? best : dt;
                } else {
                    c->state.best = dt;
                }
                c->finishTime = t;
                c->car->Lap();
                OnDeityCarUpdate(c->index, dt);
            }
            s32 l = c->state.lap + 1;
            c->state.lap = l;
            if (l > gLeaderLap) {
                gLeaderLap = l;
                if (l == gTotalLaps + 1) {
                    gLeaderDone = 1;
                }
            }
            s32 nl = c->state.lap;
            c->finishLap = nl;
            if (nl == gTotalLaps + 1) {
                DebugPrint("deity: car %d finishes at %1.2f on lap %d", c->index, t, nl);
                c->finished = 1;
                c->state.mode = 3;
                SetCarLink(c->car, 3);
                GetGameMode()->Finished(c->car, c->state.place);
                RecordFinishPlace(c->index, c->state.place);
                DisableAwardsForCar(c->index);
                if (c->car->type == 'PCAR') {
                    if (++gPlayerCarsFinished == gDeityPlayerCount) {
                        DebugPrint("deity: locking current finish order");
                        for (int i = 0; i < gDeityCarCount; i++) {
                            gDeityProxyList[i].locked = 1;
                        }
                    }
                }
            }
        } else {
            c->state.lap = lap + 1;
        }
    }
}

void InitializeDeityCar(DeityCar* c, int index, DCar* car) {
    c->index = index;
    c->car = car;
    c->start = index;
    c->state.place = index + 1;
    PathSet* ps = GetRacingLines();
    c->follower = new ("Deity:center_line") IdealFollower(1, (CenterLine*)ps->CenterFor(index));
    c->line = new ("Deity:racing_line") LineFollower;
    c->line->link = c->follower;
    c->line->SetLine((CenterLine*)ps->LineFor(index));
    if (car->type == 'PCAR') {
        gDeityPlayerCount++;
    }
}

void ResetDeityLineFollowers(DeityCar* c, int reset, IdealPoint* start) {
    DCar* car = c->car;
    f32 p[3];
    f32 k = car->ahead;
    p[0] = car->pos[0] + car->fwd[0] * k;
    p[1] = car->pos[1] + car->fwd[1] * k;
    p[2] = car->pos[2] + car->fwd[2] * k;
    V2 pos;
    pos.x = p[0];
    pos.y = p[2];
    V2 dir;
    car = c->car;
    dir.x = car->fwd[0];
    dir.y = car->fwd[2];
#ifndef __MWERKS__
    // PORT: a follower that was never positioned has a null segment, which Start would read (a fault on the PC).
    if (!start && !c->follower->il.seg && c->follower->line) {
        start = c->follower->line->points;
    }
#endif
    c->follower->Start(&pos, &dir, reset, start);
    c->line->SetPosition(&pos, &dir, 0);
}

void AttachDeityCarToLines(DeityCar* c) {
    DCar* car = c->car;
    GetRacingLines()->Snap(car->car_index, (const f32*)((u8*)car + 0x60));
    DCar* k = c->car;
    f32 q[3];
    f32 a = k->ahead;
    q[0] = k->pos[0] + k->fwd[0] * a;
    q[1] = k->pos[1] + k->fwd[1] * a;
    q[2] = k->pos[2] + k->fwd[2] * a;
    V2 p;
    p.x = q[0];
    p.y = q[2];
    c->line->Attach((CenterLine*)GetRacingLines()->LineFor(c->index), &p, 0);
#ifndef __MWERKS__
    // PORT: Attach leaves the follower unpositioned when the line did not change; the first reset then reads a null
    // segment. Before the grid placement the car's position can be uninitialised: start at the line's first point.
    if (!c->line->il.seg) {
        CenterLine* rl = (CenterLine*)GetRacingLines()->LineFor(c->index);
        c->line->SetPosition(&p, 0, (k->pos[0] == k->pos[0] && __fabs(k->pos[0]) < 1e6f) ? 0 : (rl ? rl->points : 0));
        if (!c->line->il.seg && rl) {
            c->line->SetPosition(&p, 0, rl->points);
        }
    }
#endif
    LineFollower* l = c->line;
    c->racing.seg = l->il.seg;
    c->racing.t = l->il.t;
    c->racing.mode = l->il.mode;
}

void UpdateCarPathData(DeityCar* c) {
    PathSet* ps = GetRacingLines();
    c->follower->SetLine((CenterLine*)ps->CenterFor(c->index));
    c->line->SetLine((CenterLine*)ps->LineFor(c->index));
    c->follower->Reset();
    LineFollower* l = c->line;
    IdealFollower* f = c->follower;
    c->ideal.seg = f->il.seg;
    c->ideal.t = f->il.t;
    c->ideal.mode = f->il.mode;
    c->racing.seg = l->il.seg;
    c->racing.t = l->il.t;
    c->racing.mode = l->il.mode;
}

}  // extern "C"


extern "C" {
u32 GetAbsoluteIlpos(LineFollower* f, const ILPos* p);
f32 CalculateRankDifference(int a, int b);
}

// Per-car update: tracks the car along the centre and racing lines from a point just ahead of it, keeps the last
// good line positions, records start/finish crossings in order, takes back a lap when it ran the line backwards,
// runs the finish check and, with several players, scales the catch-up boost by how far the leader is ahead.
void DeityCar::Update(void) {
    f32 now = gPhysicsTime;
    state.lap_time = now - finishTime;
    DCar* k = car;
    f32 q[3];
    f32 a = k->ahead;
    q[0] = k->pos[0] + k->fwd[0] * a;
    q[1] = k->pos[1] + k->fwd[1] * a;
    q[2] = k->pos[2] + k->fwd[2] * a;
    V2 p;
    p.x = q[0];
    p.y = q[2];
    PathSet* ps = GetRacingLines();
    follower->Attach((CenterLine*)ps->CenterFor(index), &p, 0);
    line->Attach((CenterLine*)ps->LineFor(index), &p, 0);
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
        LineFollower* l = line;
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
        SetRank(GetAbsoluteIlpos(f, &f->il));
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
        state.lap = l > 0 ? l : 0;
    }
    if (GetGameMode()->mDC()) {
        UpdateStuckTimer(this);
    }
    if (gDeityPlayerCount > 1 && Car()->type == 'PCAR') {
        f32 lead = 0.0f;
        for (int i = 0; i < gDeityCarCount; i++) {
            DeityCar* o = &gDeityProxyList[i];
            DCar* oc = o->Car();
            if (i != index && oc->type == 'PCAR') {
                if (State()->place > (o->State()->place)) {
                    f32 d = CalculateRankDifference(i, index);
                    lead = lead > d ? lead : d;
                }
            }
        }
        Car()->boost = LerpRange(2.0f, 10.0f, 0.0f, 1.0f, lead);
    }
}

void DeityCar::v28(void* a, void* b, s32* out) {
    *out = 0;
    if (gDeityAI) {
        gDeityAI->v0C(a, b, index, &ai, out);
    }
}

void DeityCar::v2C(void* a, void* b, s32* out) {
    *out = 0;
    if (gDeityAI) {
        gDeityAI->v10(a, b, index, &ai, out);
    }
}

extern "C" {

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
    gDeityAI = GetGameMode()->GetAI();
    if (!gDeityAI) {
        gDeityAI = CreateSubTaskManager(0);
    }
    gForcePlayerCrossing = 0;
}

}  // extern "C"

DeityCar::~DeityCar(void) {
    delete follower;
    delete line;
}

DeityCar::DeityCar(void) {
    ideal.seg = 0;
    ideal.mode = 10000;
    ideal.t = 0.0f;
    racing.seg = 0;
    racing.mode = 10000;
    racing.t = 0.0f;
    memset(&state, 0, sizeof(state));
    car = 0;
    finishTime = 0.0f;
    index = -1;
    start = -1;
    follower = 0;
    line = 0;
}


extern "C" {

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

void StoreCenterLineLength(void) {
    gCenterLineLength = GetUtilCenterline()->line->total;
}

void SetGreenFlagTime(f32 t) {
    gGreenFlagTime = t;
    gGreenFlagTimeSet = 1;
}

void FinishRaceState(void) { SetRaceState(3); }

// Hand a car back to the AI and its HUD slot.
static inline void ReleaseCar(DeityCar* c) {
    SetCarLink(c->car, 2);
    EnableAwardsForCar(c->index);
}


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
    if (gWaitingForGreenFlag == 1 && IsLoadingActive()) {
        gGreenFlagMessageTime += 0.016683351f;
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
        RecordLapCrossing(&gDeityProxyList[crossing->car], crossing->time);
    }
    gCrossingQueue.n = 0;
    if (gDeityAI) {
        gDeityAI->v20();
    }
}

int CompareCarQualities(const s32* pa, const s32* pb) {
    DeityCar* ca = &gDeityProxyList[*pa];
    DeityCar* cb = &gDeityProxyList[*pb];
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

}  // extern "C"


extern "C" {
f32 GetArenaIntroTime(void);
f32 GetAiQualifyValue(s32 car);  // AI qualifying time
int CompareCarQualities(const s32* pa, const s32* pb);


// Race start: the intro timer (short in test mode), cleared race counters, every car on its line, and the
// starting order from the qualifying times.
static inline void SetQual(DeityCar* c) { /* Helper name unproven */
    f32 v = -1.0f;
    if (c->car->car_type == kCarComputer) {
        v = GetAiQualifyValue(c->index);
    }
    f32 q = c->car->qualTime;
    if (!(FAbs(q) <= __float_epsilon[0])) {
        v = q;
    }
    c->state.qual = v;
}
void ResetDeity(void) {
    DeityCar* c;
    static u8 warned;
    s32 order[8];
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
        UpdateCarPathData(&gDeityProxyList[i]);
    }
    for (int i = 0; i < gDeityCarCount; i++) {
        SetQual(&gDeityProxyList[i]);
    }
    for (int i = 0; i < gDeityCarCount; i++) {
        order[i] = i;
    }
    qsort(order, gDeityCarCount, 4, (int (*)(const void*, const void*))CompareCarQualities);
    for (int i = 0; i < gDeityCarCount; i++) {
        gDeityProxyList[order[i]].start = i;
    }
}

void SetGreenFlagTime(f32 t);

// Puts the cars on the grid: reset, place order from the start positions, then two columns (one if racing
// alone), each car following the one ahead in its column.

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
        gDeityAI->v24();
    }
    f32 now = gPhysicsTime;
    SetGreenFlagTime(2.0f * 0.016683351f + now);
    bool solo = gDeityCarCount == 1;
    f32 left = solo ? 0.0f : -kGridColumnOffset;
    f32 right = solo ? 0.0f : kGridColumnOffset;
    DCar* lastRight = 0;
    DCar* lastLeft = 0;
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

}  // extern "C"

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
    SetCarLink(car, 0);
    DisableAwardsForCar(index);
    state.mode = 1;
}

extern "C" {

void DeityEnterPostRace(void) {}

struct DeitySnapCar {
    s32 a0;
    s32 place;
    s32 a8;
    s32 aC;
    u8 b10;
    u8 pad11[3];
};

struct DeitySnap {
    s32 cars;     // offset 0x0
    s32 players;  // offset 0x4
    u8 pad8[4];
    u8 bC;
    u8 leaderDone;  // offset 0xD
    u8 anyRacing;   // offset 0xE
    u8 padF;
    DeitySnapCar car[8];  // offset 0x10
};

int InitializeDeitySnapshot(DeitySnap* snapshot) {
    memset(snapshot, 0, sizeof(DeitySnap));
    snapshot->cars = gDeityCarCount;
    snapshot->players = gDeityPlayerCount;
    snapshot->bC = 0;
    snapshot->leaderDone = gLeaderDone;
    snapshot->anyRacing = gPlayerCarsFinished < gDeityPlayerCount;
    for (int i = 0; i < gDeityCarCount; i++) {
        DeitySnapCar* snap_car = &snapshot->car[i];
        snap_car->place = gDeityProxyList[i].state.place;
        snap_car->a8 = 0;
        snap_car->b10 = 0;
    }
    return 1;
}

s32 GetLeaderLap(void);
f32 GetTimeToGreenFlag(void);

struct DeityStatus {
    u8 pad0[0x39C];
    s32 countdown;  // offset 0x39C
    DState cars[8];  // offset 0x3A0
    s32 leaderLap;  // offset 0x560
    s32 first;      // offset 0x564
    s32 laps;       // offset 0x568
    f32 green;      // offset 0x56C
    f32 left;       // offset 0x570
    s32 a574;       // offset 0x574
    s32 a578;       // offset 0x578
};

void FillDeityStatus(DeityStatus* status) {
    memset(&status->leaderLap, 0, 0x1C);
    status->leaderLap = GetLeaderLap();
    status->first = GetCarIdByPlace(0);
    s32 m = gWaitingForGreenFlag;
    if (gAutoStartGreenFlag) {
        m = 0;
    }
    status->a574 = m;
    status->a578 = m;
    status->green = gGreenFlagTime;
    status->left = GetTimeToGreenFlag();
    status->laps = gTotalLaps;
    for (int i = 0; i < gDeityCarCount; i++) {
        status->cars[i] = *gDeityProxyList[i].State();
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

DeityCar* GetDeityCarByIndex(int i) { return &gDeityProxyList[i]; }

DeityCar* GetDeityCar(int i) { return GetDeityCarByIndex(i); }

s32 GetTotalLaps(void) { return gTotalLaps; }

DeityCar* InitDeityCarSlot(int car_index, DCar* car) {
    DeityCar* c = &gDeityProxyList[car_index];
    InitializeDeityCar(c, car_index, car);
    return c;
}

s32 GetRacerCount(void) { return gDeityCarCount; }

int IsCarFinished(int i) { return gDeityProxyList[i].finished; }

int GetCarIdByPlace(int place) { return gCarsByPlace[place]; }

u32 GetDeityCarLap(int i) { return gDeityProxyList[i].State()->lap; }


/* Helper name unproven */
#pragma push
#pragma opt_dead_assignments off  /* Proven by the pragma gate (aids audit 2026-11-16): CalculateRankDifference exact with it, 98.44 without */
f32 CalculateRankDifference(int a, int b) {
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
    s32 loLap = lo->state.lap;
    s32 hiLap = hi->state.lap;
    bool penalty = (u32)lo->rank > (u32)hi->rank;
    s32 d = hiLap - loLap - penalty;
    if (d != 0) {
        return 500.0f * (f32)d;
    }
    return (f32)AbsD(CalculateTimeDifference(lo->follower, hi->follower));
}
#pragma pop

s32 GetCarStartSlot(int i) { return gDeityProxyList[i].start; }

f32 GetGreenFlagTime(void) { return gGreenFlagTime; }

f32 GetTimeToGreenFlag(void) {  // until the "green flag!" message, not gGreenFlagTime
    f32 t = gPhysicsTime;
    return gGreenFlagMessageTime - t;
}

s32 GetLeaderLap(void) { return gLeaderLap; }

void NotifyDeityCarContact(DCar* a, DCar* b, int c, int d) {
    if (gDeityAI) {
        gDeityAI->v18(a->car_index, b->car_index, c, d);
    }
}

void ResetCarLineFollowers(int i, int reset, IdealPoint* start) { ResetDeityLineFollowers(&gDeityProxyList[i], reset, start); }

void AttachCarToLines(int i) { AttachDeityCarToLines(&gDeityProxyList[i]); }

void ResetLineFollowerPosition(int car_index) {
    DeityCar* c = &gDeityProxyList[car_index];
    LineFollower* l = c->Line();
    IdealPoint* best;
    if (c->ideal.seg) {
        u32 want = c->ideal.seg->ilpos;
        IdealPoint* p = l->GetLine()->points;
        struct { IdealPoint* point; } start = { p };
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
        } while (p != start.point);
    } else {
        best = 0;
    }
    DCar* car = c->Car();
    f32 q[3];
    f32 k = car->ahead;
    q[0] = car->pos[0] + car->fwd[0] * k;
    q[1] = car->pos[1] + car->fwd[1] * k;
    q[2] = car->pos[2] + car->fwd[2] * k;
    V2 pos;
    pos.x = q[0];
    pos.y = q[2];
    l->SetPosition(&pos, 0, best);
}

void UpdateQualifyInfo(int i, s32 start, f32 qual) {
    GamePanic("+DeityStuffQualifyInfo(%d, %d, %f)", i, start, qual);
    gDeityProxyList[i].start = start;
    gDeityProxyList[i].state.qual = qual;
}

int DeityModeKey(int) { return 0; }

void DeityModeDraw(void) {}

}  // extern "C"

int DeityCar::IsImpaired(void) { return state.impaired; }

int DeityCar::v14(void) { return 1; }

void DeityCar::v24(void) {}
