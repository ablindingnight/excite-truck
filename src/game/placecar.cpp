// Truck placement ("physics/PlaceCar"): each truck's start at each physics reset (race start, loading-screen OK, Retry,
// pause Restart, tutorial lessons, replays), and the placers respawns use. Metres. Start modes: this file's own 0-4.
// 1. InitCarStart (CarBody::ResetBody) asks first: a tutorial lesson's place_<car> (tutorial.cpp), or the mode's own
//    start (all 6 Challenge events): Gate (Zone, zone.cpp) 60 m before the end of racing line 0 at 10 mph; Ring the
//    event's start_pos_0 put on racing line 0, at rest; Crush a spawn point each, at rest, facing the world origin.
// 2. Else the grid (Excite Race, Versus; a tutorial's lesson list, which then holds the trucks at rest 999 m up), in
//    start order (deity.cpp: computer trucks fastest first, then players): two columns 5 m either side of each truck's
//    racing line, two a row, rows 10.2 m apart, the first 3.1 m behind a point 100 m before racing line 0's end. Each
//    rolls at the AI's pit speed (rolling-start speed): the event's ai pit_speed (30 mph in tutorials), else 20 mph.
// 3. Respawns use the placers: deity.cpp's line spot (PlaceCarAtLinePos; 25 ft up, 60 mph), Ring's next teleport once
//    triggered (PlaceCarAtTeleport), Crush's crash respawn (PlaceCarOnGround, or a launch). All but the last go through
//    DeityCar::Teleport, which marks placement_time: the AI driver then drives a human's truck for 0.4 s (playcar.cpp).
// Runs but does nothing: start slots (start modes 0, 4), only in kPhysModeLongIntro (0): start-up and RunRace's 0x1200
// resets, each replaced by another reset or the race's end before a tick. Unused: start modes 2 (Zone starts itself), 3
// (kPhysModePlayerDrives never entered), frozen (never set), option flag 1 (RunSoloRace, unused), remote/extra/trailer.
// Talks to: deity (start order, respawns), amaster (the mode's start), tutorial, idealline, ground, league, aidriver.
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


// The start mode (Respawn::mode, 0-4; not the physics modes) when neither the tutorial nor the mode gives a start:
// 0, 3 and 4 put trucks in start slots, 1 and 2 on the grid. Race resets run in kPhysModePackOffTrack (2), so every
// race truck gets 1; kPhysModeLongIntro (0: start-up, RunRace's 0x1200 resets) gives 0, and 4 to a player under
// start-up's flag 0x400. Unused (see top): 2 (only Zone lacks kEventRaceFlag), 3 (kPhysModePlayerDrives), frozen,
// remote/extra/trailer trucks.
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
// side along the normal (0 but on the grid), turn the heading by angle (0 in every call), then drop it on the ground.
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

// Supplies the car length for grid spacing: league 0's (Dirt, always current; dirt.val car_len 6.2). The first row
// starts half that length back.
f32 GetLeagueCarLength(void) { return GetLeague(-1)->carLen; }


// The grid (see top): slot = the start order (GetCarStartSlot), even slots 5 m to one side of the car's racing line and
// odd ones to the other, two a row; rows 0.61 m + car_len + GetAiCarHalfLength (half a car + 1 ft) = 10.2 m apart,
// the first half a car behind the point 100 m before racing line 0's highest ilpos point (race option flag 1, never
// set, would drop that base), the distance then taken along the truck's own line. Start mode 1 rolls forward at the
// pit speed; mode 2 (Unused: see top) would start at rest.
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

// Puts a car at a ground position facing dir. The ground is sampled under three points (0.5 m behind, and 0.5 m ahead
// and 0.5 m to the left and to the right); the up vector comes from the plane through them, or the ground normal at
// the center if any sample fails. The center is dropped onto the ground either way.
// The car is lifted 0.6286 m along up and starts at rest.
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

// Runs but does nothing (see top). Start slots are 20 m apart along the center line, from 210 m past its start point
// (200 plus the 10 m first-slot offset, through type 3 segments only) when there is one, else from distance 0.
// slot is the car index, not the start order. The car type argument is not used.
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

// Places the car at the supplied line position with the requested side offset and no extra rotation (deity.cpp's
// respawn spot, GetTeleportSpot).
void PlaceCarAtLinePos(CarPlace* placement, const ILPos* line_pos, f32 side) {
    CalculateCarPositionAndDirection(placement, line_pos, side, 0.0f);
}

// Places the car with a side offset at a distance wrapped by the line length, with no extra rotation (Gate's start).
void PlaceCarAtLineOffset(CarPlace* placement, CenterLine* follower, f32 side, f32 dist) {
    PlaceCarAlongLine(placement, follower, 0, side, dist, 0.0f);
}

// Places the car using distance from the line start and the supplied side offset, with no extra rotation (start slots).
void PlaceCarOnLine(CarPlace* placement, CenterLine* follower, f32 side, f32 dist) {
    PlaceCarAlongLine(placement, follower, 1, side, dist, 0.0f);
}


// Places the car at a teleport object's position, facing its forward axis flattened to the ground (Ring's respawn).
void PlaceCarAtTeleport(CarPlace* placement, const ObjTeleport* teleport) {
    V2C pos;
    V2C dir;
    pos.SetXZ(teleport->mtx.pos);

    dir.SetXZ(teleport->mtx.rot.z);
    f32 inv = 1.0f / MaxF(0.01f, (f32)sqrt(Len2(dir.x, dir.y)));
    ScaleVector2f(&dir, &dir, inv);
    PlaceCarOnGround(placement, &pos, &dir);
}

// A truck's start at each physics reset (CarBody::ResetBody; see top), never a respawn: HandleCarRespawn (amaster.cpp)
// gives the tutorial lesson's or the mode's own start if any (not asked while frozen, which never happens), else
// the start mode picks a start slot or the grid. Only PlaceCarOnGrid reads the mode it stores.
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
