// Car placement: puts a car at its start or respawn point ("physics/PlaceCar")
// - on the grid behind the start line, at a distance along the ideal line, or on a given position and
// heading - by sampling the ground under three points around the car to get its up vector and building
// its basis from that.
// Talks to: idealline, ground, amaster, league, deity.
#include "game/amaster.h"
#include "game/aidriver.h"
#include <string.h>
#include "game/common.h"
#include "game/placecar.h"
#include "game/eventtype.h"
#include "game/aiwidth.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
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

#include "game/league.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/cartypes.h"
#include "game/physstate.h"

// Respawn, CarPlace: game/respawn.h.


// Chooses the start mode (0 to 4) from the event type, the physics mode and the car's type (kCarPlayer to
// kCarTrailer; kCarExtra and kCarTrailer give mode 1 in a race).
// Modes 0, 3 and 4 put cars in start slots; modes 1 and 2 put them on the grid.
int GetCarStartMode(int carType) {
    EventDesc* d = GetPhysicsRaceOpts();
    int r = 1;
    if (d->type & kEventRaceFlag) {
        int physMode = GetPhysicsMode();
        int longIntro = (physMode == kPhysModeLongIntro);
        switch (carType) {
        case kCarComputer:
            if (longIntro || physMode == kPhysModePlayerDrives) {
                r = 0;
            }
            break;
        case kCarPlayer:
        case kCarRemote:
            if (longIntro) {
                r = 0;
            }
            if (physMode == kPhysModePlayerDrives) {
                r = 3;
            }
            if (GetPhysicsFlags() & 0x400) {
                r = 4;
            }
            break;
        case kCarExtra:
            break;
        }
    } else {
        r = 2;
    }
    if (IsPhysicsFrozen() && (carType == kCarPlayer || carType == kCarComputer)) {
        r = 0;
    }
    return r;
}


// Position and heading for a point on the ideal line: interpolate between the segment's end points, step sideways by
// side along the normal, turn the heading by angle, then drop the car onto the ground there.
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
    f32 inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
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
    placement->line_start_point = 0;
}

// Places the car dist along the line: found from the line's start point through type 3 segments when
// fromStart is set, otherwise by convert_meters_to_ilpos (wrapped to the lap).
void PlaceCarAlongLine(CarPlace* placement, CenterLine* follower, int fromStart, f32 side, f32 dist, f32 angle) {
    ILPos p;
    if (fromStart) {
        p = follower->GetILPosAtDistance(dist);
    } else {
        p = follower->convert_meters_to_ilpos(dist);
    }
    CalculateCarPositionAndDirection(placement, &p, side, angle);
}

// Supplies the car length for grid spacing. The first row starts half that length back.
f32 GetLeagueCarLength(void) { return GetLeague(-1)->carLen; }


// Grid start: two columns (odd and even slots on opposite sides), one row for each pair of cars, behind the point
// 100 units before the line's furthest ilpos point. When the respawn mode is 1 the car starts moving forward at the
// pit speed. Race option flag 1 skips that base.
void PlaceCarOnGrid(Respawn* respawn, int car, int carType) {
    CenterLine* f = GetDeityCar(car)->Line();
    f32 row = GetAiCarHalfLength();
    f32 len = GetLeagueCarLength();
    row = 0.61f + (len + row);
    if (carType != kCarExtra && carType != kCarTrailer) {
        car = GetCarStartSlot(car);
    }
    f32 side;
    if (car & 1) {
        side = kGridColumnOffset;
    } else {
        side = -kGridColumnOffset;
    }
    row = -GetLeagueCarLength() / 2.0f - (car / 2) * row;
    f32 back = 100.0f;
    IdealPoint* first = GetRacingLines()->GetRacingLine(0)->Points();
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
        ScaleVector(&respawn->vel, respawn->place.rot.z, v);
    } else {
        respawn->vel.x = 0.0f;
        respawn->vel.y = 0.0f;
        respawn->vel.z = 0.0f;
    }
}

// Builds the car's axes from the ground's up vector and a ground heading: right = up x forward, then forward is redone.
void BuildOrthonormalBasis(ValMatrix* m, const ValVec3* up, const V2* direction) {
    ValVec3 u;
    u = *up;
    ValVec3 f;
    FromGround(&f, direction);
    ValVec3 rt;
    PSVECCrossProduct(&u, &f, &rt);
    PSVECCrossProduct(&rt, &u, &f);
    PSVECNormalize(&rt, &rt);
    PSVECNormalize(&u, &u);
    PSVECNormalize(&f, &f);
    m->rot.x.x = rt.x;
    m->rot.x.y = rt.y;
    m->rot.x.z = rt.z;
    m->rot.y.x = u.x;
    m->rot.y.y = u.y;
    m->rot.y.z = u.z;
    m->rot.z.x = f.x;
    m->rot.z.y = f.y;
    m->rot.z.z = f.z;
}
// Distance from the start mark to the first start slot (half the 20-unit slot spacing).
const f32 kFirstSlotOffset = 10;

// Writes the 2D point a plus k times v, one coordinate at a time.
static inline void Add2(V2* o, const V2* a, const V2* v, f32 k) {
    o->x = a->x + v->x * k;
    o->y = a->y + v->y * k;
}

// Puts a car at a ground position facing dir. The ground is sampled under three points (half a unit behind, and ahead
// to the left and to the right); the up vector comes from the plane through them, or the ground normal at the center
// if any sample fails. The center is dropped onto the ground either way.
// The car is lifted 0.6286 along up and starts at rest.
void PlaceCarOnGround(CarPlace* placement, const V2* pos, const V2* dir) {
    V2 n = *dir;
    ValMatrix m;
    ValVec3 up;
    ValVec3 pts[3];
    FromGround(&m.pos, pos);
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    f32 tmp = n.x;
    n.x = n.y;
    n.y = -tmp;
    V2 b;
    Add2(&b, pos, dir, -0.5f);
    FromGround(&pts[0], &b);
    Add2(&b, pos, dir, 0.5f);
    Add2(&b, &b, &n, 0.5f);
    FromGround(&pts[1], &b);
    Add2(&b, &b, &n, -1.0f);
    FromGround(&pts[2], &b);
    s32 tri;
    ResetGroundHint(&placement->surface_flags);
    int fail = 0;
    for (int i = 0; i < 3; i++) {
        if (!SnapToGroundWithHint(&placement->surface_flags, &pts[i])) {
            fail = 1;
            break;
        }
    }
    if (!fail) {
        GetGroundAt(&placement->surface_flags, &m.pos, &up, &tri);
        ValVec3 e1;
        SubtractVec3(&e1, pts[1], pts[0]);
        ValVec3 e2;
        SubtractVec3(&e2, pts[2], pts[0]);
        PSVECCrossProduct(&e2, &e1, &up);
        PSVECNormalize(&up, &up);
    } else {
        ResetGroundHint(&placement->surface_flags);
        GetGroundAt(&placement->surface_flags, &m.pos, &up, &tri);
    }
    BuildOrthonormalBasis(&m, &up, dir);
    AddScaledVec3(&m.pos, m.pos, m.rot.y, 0.6286f);
    placement->place = m;
    placement->line_start_point = 0;
    placement->vel.x = 0.0f;
    placement->vel.y = 0.0f;
    placement->vel.z = 0.0f;
}

// Start slots are 20 units apart along the center line, from 210 units past its start point (200 plus a 10 unit
// first-slot offset) when there is one, else from distance 0.
// The car type argument is not used.
void PlaceCarInStartSlot(Respawn* respawn, int slot, int carType) {
    f32 spacing = 20.0f;
    if (GetUtilCenterline()->line->start) {
        IdealPoint* st = GetUtilCenterline()->line->start;
        f32 base = 200.0f + st->dist;
        PlaceCarOnLine(respawn, GetUtilCenterline(), 0.0f, (kFirstSlotOffset + base) + slot * spacing);
    } else {
        PlaceCarAlongLine(respawn, GetUtilCenterline(), 0, 0.0f, slot * spacing, 0.0f);
    }
}

// Places the car at the supplied line position with the requested side offset and no extra rotation.
void PlaceCarAtLinePos(CarPlace* placement, const ILPos* line_pos, f32 side) {
    CalculateCarPositionAndDirection(placement, line_pos, side, 0.0f);
}

// Places the car with a side offset at a distance wrapped by the line length, with no extra rotation.
void PlaceCarAtLineOffset(CarPlace* placement, CenterLine* follower, f32 side, f32 dist) {
    PlaceCarAlongLine(placement, follower, 0, side, dist, 0.0f);
}

// Places the car using distance from the line start and the supplied side offset, with no extra rotation.
void PlaceCarOnLine(CarPlace* placement, CenterLine* follower, f32 side, f32 dist) {
    PlaceCarAlongLine(placement, follower, 1, side, dist, 0.0f);
}


// Places the car at a teleport object's position, facing its forward axis flattened to the ground.
void PlaceCarAtTeleport(CarPlace* placement, const ObjTeleport* teleport) {
    V2C pos;
    V2C dir;
    pos.SetXZ(teleport->mtx.pos);

    dir.SetXZ(teleport->mtx.rot.z);
    f32 inv = 1.0f / MaxF(0.01f, (f32)sqrt(Len2(dir.x, dir.y)));
    ScaleVector2f(&dir, &dir, inv);
    PlaceCarOnGround(placement, &pos, &dir);
}

// Fills in a start or respawn for the car: from the respawn handler if it takes it (not asked while physics is frozen),
// otherwise by start mode, either
// a start slot or the grid.
void InitCarStart(Respawn* respawn, int car, int carType) {
    memset(respawn, 0, sizeof(Respawn));
    if (IsPhysicsFrozen() || !HandleCarRespawn(respawn, car, carType)) {
        int m = GetCarStartMode(carType);
        respawn->mode = m;
        switch (m) {
        case 0:
        case 3:
        case 4:
            PlaceCarInStartSlot(respawn, car, carType);
            break;
        case 1:
        case 2:
            PlaceCarOnGrid(respawn, car, carType);
            break;
        default:
            GamePanic("physics/PlaceCar: unknown start mode %d", m);
            break;
        }
    }
}
