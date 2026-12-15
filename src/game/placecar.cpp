// Car placement (0x801B7688-0x801B81E0): puts a car at its start or respawn point ("physics/PlaceCar")
// - on the grid behind the start line, at a distance along the ideal line, or on a given position and
// heading - by sampling the ground under three points around the car to get its up vector and building
// its basis from that. Names are guesses apart from the message.
// Talks to: idealline, ground, amaster, league, deity.
#include <string.h>
#include "game/common.h"
#include "game/aiwidth.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/tadds.h"
#include "game/objteleport.h"
#include "game/pathset.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/respawn.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/startgrid.h"


typedef ValVec3 V3;

#include "game/league.h"

struct GroundInfo {
    s32 a;
    s32 b;
};

// Respawn, CarPlace: game/respawn.h.
extern "C" {
ILPos GetILPosAtDistance(const LineFollower* follower, f32 distance);
ILPos convert_meters_to_ilpos(LineFollower* follower, f32 distance);
DeityCar* GetDeityCar(int id);
int GetCarStartSlot(int car);
PathSet* GetRacingLines(void);
f32 GetAiPitSpeed(void);
int SnapToGroundWithHint(s16* h, const V3* pos);
int GetGroundAt(s16* h, V3* pos, V3* normal, GroundInfo* info);
int HandleCarRespawn(Respawn* r, int car, int mode);
void PlaceCarOnGround(CarPlace* placement, const V2* pos, const V2* dir);
void PlaceCarOnLine(CarPlace* placement, LineFollower* follower, f32 side, f32 dist);
}


extern "C" {

int GetCarStartMode(int mode) {
    EventDesc* d = GetPhysicsRaceOpts();
    int r = 1;
    if (d->type & 0x100) {
        int a = GetPhysicsMode();
        int z = (a == 0);
        switch (mode) {
        case 0x51:
            if (z || a == 1) {
                r = 0;
            }
            break;
        case 0x50:
        case 0x52:
            if (z) {
                r = 0;
            }
            if (a == 1) {
                r = 3;
            }
            if (GetPhysicsFlags() & 0x400) {
                r = 4;
            }
            break;
        case 0x53:
            break;
        }
    } else {
        r = 2;
    }
    if (IsPhysicsFrozen() && (mode == 0x50 || mode == 0x51)) {
        r = 0;
    }
    return r;
}


void CalculateCarPositionAndDirection(CarPlace* placement, const ILPos* line_pos, f32 side, f32 angle) {
    f32 nx;
    IdealPoint* segment = line_pos->seg;
    f32 t = line_pos->t;
    V2 pos;
    pos.x = Lerp(segment->pos.x, segment->next->pos.x, t);
    pos.y = Lerp(segment->pos.y, segment->next->pos.y, t);
    V2 dir;
    dir.x = Lerp(segment->dir.x, segment->next->dir.x, t);
    dir.y = Lerp(segment->dir.y, segment->next->dir.y, t);
    f32 inv = 1.0f / (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    nx = dir.x * inv;
    dir.x = nx;
    dir.y *= inv;
    V2 n = dir;
    f32 tmp = n.x;
    n.x = n.y;
    n.y = -tmp;
    pos.x += n.x * side;
    pos.y += n.y * side;
    f32 c = cos(angle);
    f32 sn = sin(angle);
    f32 x = dir.x * c - dir.y * sn;
    dir.y = nx * sn + dir.y * c;
    dir.x = x;
    PlaceCarOnGround(placement, &pos, &dir);
    placement->unk3C = 0;
}

void PlaceCarAlongLine(CarPlace* placement, LineFollower* follower, int byIlpos, f32 side, f32 dist, f32 angle) {
    ILPos p;
    if (byIlpos) {
        p = GetILPosAtDistance(follower, dist);
    } else {
        p = convert_meters_to_ilpos(follower, dist);
    }
    CalculateCarPositionAndDirection(placement, &p, side, angle);
}

f32 GetLeagueCarLength(void) { return GetLeague(-1)->carLen; }


void PlaceCarOnGrid(Respawn* respawn, int car, int mode) {
    LineFollower* f = GetDeityCar(car)->Line();
    f32 row = GetAiCarHalfLength();
    f32 len = GetLeagueCarLength();
    row = 0.61f + (len + row);
    if (mode != 0x53 && mode != 0x54) {
        car = GetCarStartSlot(car);
    }
    f32 side;
    if (car & 1) {
        side = kGridColumnOffset;
    } else {
        side = -kGridColumnOffset;
    }
    row = -GetLeagueCarLength() / 2.0f - (f32)(car / 2) * row;
    f32 back = 100.0f;
    IdealPoint* first = ((CenterLine*)GetRacingLines()->GetRacingLine(0))->points;
    IdealPoint* p = first;
    IdealPoint* best = first;
    do {
        if (p->ilpos > best->ilpos) {
            best = p;
        }
        p = p->next;
    } while (p != first);
    f32 start = best->dist - back;
    row = (GetPhysicsRaceOpts()->flags & 1) ? row : start + row;
    PlaceCarAlongLine(respawn, f, 0, side, row, 0.0f);
    if (respawn->mode == 1) {
        f32 v = GetAiPitSpeed();
        respawn->vel.x = respawn->place.basis.z.x * v;
        respawn->vel.y = respawn->place.basis.z.y * v;
        respawn->vel.z = respawn->place.basis.z.z * v;
    } else {
        respawn->vel.x = 0.0f;
        respawn->vel.y = 0.0f;
        respawn->vel.z = 0.0f;
    }
}

void BuildOrthonormalBasis(ValMatrix* m, const V3* up, const V2* direction) {
    V3 u;
    u.x = up->x;
    u.y = up->y;
    u.z = up->z;
    V3 f;
    f.x = direction->x;
    f.y = 0.0f;
    f.z = direction->y;
    V3 rt;
    PSVECCrossProduct(&u, &f, &rt);
    PSVECCrossProduct(&rt, &u, &f);
    PSVECNormalize(&rt, &rt);
    PSVECNormalize(&u, &u);
    PSVECNormalize(&f, &f);
    m->basis.x.x = rt.x;
    m->basis.x.y = rt.y;
    m->basis.x.z = rt.z;
    m->basis.y.x = u.x;
    m->basis.y.y = u.y;
    m->basis.y.z = u.z;
    m->basis.z.x = f.x;
    m->basis.z.y = f.y;
    m->basis.z.z = f.z;
}

}
extern "C" {
// Distance from the start mark to the first start slot (half the 20-unit slot spacing; name unproven). A whole
// number, so MWCC keeps it apart from the pooled literals.
const f32 kFirstSlotOffset = 10;

/* Helper name unproven */
static inline void Add2(V2* o, const V2* a, const V2* v, f32 k) { o->x = a->x + v->x * k; o->y = a->y + v->y * k; }
/* Helper name unproven */
static inline void Flat(V3* o, const V2* v) { o->x = v->x; o->y = 0.0f; o->z = v->y; }

void PlaceCarOnGround(CarPlace* placement, const V2* pos, const V2* dir) {
    V2 n = *dir;
    ValMatrix m;
    V3 up;
    V3 pts[3];
    m.origin.x = pos->x;
    m.origin.y = 0.0f;
    m.origin.z = pos->y;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    f32 tmp = n.x;
    n.x = n.y;
    n.y = -tmp;
    V2 b;
    Add2(&b, pos, dir, -0.5f);
    Flat(&pts[0], &b);
    Add2(&b, pos, dir, 0.5f);
    Add2(&b, &b, &n, 0.5f);
    Flat(&pts[1], &b);
    Add2(&b, &b, &n, -1.0f);
    Flat(&pts[2], &b);
    GroundInfo info;
    ResetGroundHint(&placement->hint);
    int fail = 0;
    for (int i = 0; i < 3; i++) {
        if (!SnapToGroundWithHint(&placement->hint, &pts[i])) {
            fail = 1;
            break;
        }
    }
    if (!fail) {
        GetGroundAt(&placement->hint, &m.origin, &up, &info);
        V3 e1;
        e1.x = pts[1].x - pts[0].x;
        e1.y = pts[1].y - pts[0].y;
        e1.z = pts[1].z - pts[0].z;
        V3 e2;
        e2.x = pts[2].x - pts[0].x;
        e2.y = pts[2].y - pts[0].y;
        e2.z = pts[2].z - pts[0].z;
        PSVECCrossProduct(&e2, &e1, &up);
        PSVECNormalize(&up, &up);
    } else {
        ResetGroundHint(&placement->hint);
        GetGroundAt(&placement->hint, &m.origin, &up, &info);
    }
    BuildOrthonormalBasis(&m, &up, dir);
    TAddS(&m.origin, &m.origin, &m.basis.y, 0.6286f);
    placement->place = m;
    placement->unk3C = 0;
    placement->vel.x = 0.0f;
    placement->vel.y = 0.0f;
    placement->vel.z = 0.0f;
}

void PlaceCarInStartSlot(Respawn* respawn, int slot, int mode) {
    f32 spacing = 20.0f;
    if (GetUtilCenterline()->line->start) {
        IdealPoint* st = GetUtilCenterline()->line->start;
        f32 base = 200.0f + st->dist;
        PlaceCarOnLine(respawn, GetUtilCenterline(), 0.0f, (kFirstSlotOffset + base) + (f32)slot * spacing);
    } else {
        PlaceCarAlongLine(respawn, GetUtilCenterline(), 0, 0.0f, (f32)slot * spacing, 0.0f);
    }
}

void PlaceCarAtLinePos(CarPlace* placement, const ILPos* line_pos, f32 side) { CalculateCarPositionAndDirection(placement, line_pos, side, 0.0f); }

void fn_801B8048(CarPlace* placement, LineFollower* follower, f32 side, f32 dist) { PlaceCarAlongLine(placement, follower, 0, side, dist, 0.0f); }

void PlaceCarOnLine(CarPlace* placement, LineFollower* follower, f32 side, f32 dist) { PlaceCarAlongLine(placement, follower, 1, side, dist, 0.0f); }


void PlaceCarAtTeleport(CarPlace* placement, const ObjTeleport* teleport) {
    V2 pos;
    V2 dir;
    pos.x = teleport->mtx.origin.x;
    pos.y = teleport->mtx.origin.z;
    dir.x = teleport->mtx.basis.z.x;
    dir.y = teleport->mtx.basis.z.z;
    f32 inv = 1.0f / MaxF(0.01f, (f32)sqrt(dir.x * dir.x + dir.y * dir.y));
    dir.x *= inv;
    dir.y *= inv;
    PlaceCarOnGround(placement, &pos, &dir);
}

void InitCarStart(Respawn* respawn, int car, int mode) {
    memset(respawn, 0, sizeof(Respawn));
    if (IsPhysicsFrozen() || !HandleCarRespawn(respawn, car, mode)) {
        int m = GetCarStartMode(mode);
        respawn->mode = m;
        switch (m) {
        case 0:
        case 3:
        case 4:
            PlaceCarInStartSlot(respawn, car, mode);
            break;
        case 1:
        case 2:
            PlaceCarOnGrid(respawn, car, mode);
            break;
        default:
            GamePanic("physics/PlaceCar: unknown start mode %d", m);
            break;
        }
    }
}

}  // extern "C"
