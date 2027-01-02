// Each truck tracks two paths. IdealFollower follows the centre line for race progress and timing.
// A separate CenterLine follows the selected racing line. The AI can sample position, direction and
// target speed farther along that line without moving the follower.
// A position is a segment and a fraction from its start toward the next point. A search of the loop can
// find a starting segment. Each step then projects the truck's horizontal position along the path.
// A forward wrap reports a crossing. Track can return the part of the physics tick after that crossing
// in seconds. The race controller in deity.cpp subtracts it from the current time. While laps count, a
// backward wrap takes a lap away, down to zero. With lap counting off, the controller ignores both crossings.
// After the first Track call, forward steps stamp the segments left behind with the physics time.
// On different segments, compare now with when the leader likely passed the trailing truck's position.
// On the same segment, use the trailing truck's current fraction along that segment to estimate when each
// truck reached that fraction of the previous segment. Compare those estimates. Each uses the recorded exit
// times for the two preceding segments. Whole laps get a separate estimate. In Versus the trailing player's
// extra speed allowance rises from zero at a two-second gap to full at ten seconds.
// A race reset starts a fresh time history. Putting a truck back on the track keeps it.
// Talks to: world, ilresmgr, idealres, deity, carbody, aicar, sfline.
#include "game/mem.h"
#include "game/common.h"
#include "game/ilresmgr.h"
#include "game/physics.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/pathset.h"
#include "game/plainvec.h"
#include "game/idealline.h"
#include "game/mathutil.h"
#include "game/units.h"
#include <math.h>
#include "game/ptrint.h"
#include "game/v2ops.h"
#include "game/floatops.h"





// Squared length.


// How far p is along dir from origin (dot product with the offset).
f32 DotFromOrigin2D(const V2* dir, const V2* p, const V2* origin) {
    return ProjectFromOrigin(dir, p, origin);
}

// Starts with no segment, line or linked follower and a direction of (1, 0).
CenterLine::CenterLine(void) { Init(); }

// Drops the borrowed line pointer. The line sources release the resources.
CenterLine::~CenterLine(void) { line = 0; }

// Forgets the line position: il.t, il.mode and the segment to 0, position and offset at 0, direction (1, 0), the wide
// flag cleared and no line.
void CenterLine::Clear(void) {
    il.t = 0.0f;
    il.seg = 0;
    il.mode = 0;
    pos.x = 0.0f;
    pos.y = 0.0f;
    dir.x = 1.0f;
    dir.y = 0.0f;
    off.x = 0.0f;
    off.y = 0.0f;
    wide = 0;
    line = 0;
}

// Restores the initial center line state with Clear and also zeros the link.
void CenterLine::Init(void) {
    Clear();
    link = 0;
}

// Returns the step code. On a forward crossing, zero tells Track to estimate the crossing time if requested.
int CenterLine::Update(V2* position) { return Step(position); }

// Put the follower at a world position, starting the search from start when it is given, then take one step.
void CenterLine::SetPosition(V2* position, V2* input_dir, IdealPoint* start) {
    il.seg = start;
    il.t = 0.0f;
    Locate(position, input_dir, &il, 0);
    Step(position);
}

// Find the segment the position lies beside: ahead of its start point and behind the next one, judged by
// each point's heading. Pick the smallest sideways offset under 1000 metres. If none qualify, pick the
// nearest point less than 2000 metres away, or return null.
IdealPoint* FindClosestIdealPoint(V2* position, V2* d, IdealLineRes* line) {
    IdealPoint* found;
    f32 best = 1000.0f;
    IdealPoint* seg = line->points;
    found = 0;
    do {
        if (DotFromOrigin2D(&seg->dir, position, &seg->pos) > 0.0f &&
            DotFromOrigin2D(&seg->next->dir, position, &seg->next->pos) < 0.0f) {
            V2 v;
            CalculateVectorDifference(&v, position, &seg->pos);
            f32 x = AbsD(Dot2D(seg->dir.y, -seg->dir.x, v.x, v.y));
            if (x < best) {
                found = seg;
                best = x;
            }
        }
        seg = seg->next;
    } while (seg != line->points);
    if (!found) {
        best = 4000000.0f;
        seg = line->points;
        do {
            V2 v;
            f32 a;
            CalculateVectorDifference(&v, position, &seg->pos);
            a = Sq(DotFromOrigin2D(&seg->dir, position, &seg->pos)) + Sq(Dot2D(seg->dir.y, -seg->dir.x, v.x, v.y));
            if (a < best) {
                found = seg;
                best = a;
            }
            seg = seg->next;
        } while (seg != line->points);
    }
    if (!found) {
        DebugPrint("ideal: Can't find a good pair for %.2f,%.2f", position->x, position->y);
        DebugPrint("ideal: Someone is probably going to be upset about this.");
    }
    return found;
}

// Returns false without setting either output. Locate refines a candidate and Step projects from the current segment.
int CenterLine::TryLocate(const V2* position, IdealPoint** seg, f32* t) const { return 0; }


// Fill out with the position's place on the line: start from the nearest segment when out is not valid, then
// refine up to 10 times by projecting onto the segment and moving along the ring.
void CenterLine::Locate(V2* position, V2* input_dir, ILPos* out, int unused) const {
    out->mode = il.mode;
    if (TryLocate(position, &out->seg, &out->t)) {
        return;
    }
    if (!out->Valid()) {
        out->seg = FindClosestIdealPoint(position, input_dir, line);
        out->t = 0.0f;
    }
    if (out->Valid()) {
        for (int i = 0; i < 10; i++) {
            V2 pt;
            V2 dv;
            V2 v;
            out->Pos(&pt);
            out->Dir(&dv);
            f32 inv = 1.0f / (f32)sqrt(Len2(dv.x, dv.y));
            ScaleVector2f(&dv, &dv, inv);
            v.x = position->x - pt.x;
            v.y = position->y - pt.y;
            f32 a = Dot2D(dv.x, dv.y, v.x, v.y);
            if (FAbs(a) < 0.0005f) {
                break;
            }
            if (a < 0.0f) {
                out->t = 0.0f;
                break;
            }
            while (a > out->seg->len) {
                a -= out->seg->len;
                out->seg = out->seg->next;
            }
            out->t = a / out->seg->len;
        }
    }
}

// Set pos, dir, off and wide for fraction t of a segment; returns how far ahead of it (in segment lengths) the
// position is.
inline f32 CenterLine::Project(IdealPoint* segment, f32 t, const V2* position) {
    segment->PosAt(t, &pos);
    segment->DirAt(t, &dir);
    f32 invLen = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
    dir.x *= invLen;
    dir.y *= invLen;
    off.x = position->x - pos.x;
    off.y = position->y - pos.y;
    f32 limit = Ft(15.0f) + il.seg->width / 2.0f;
    f32 lateral = off.y * dir.x + -off.x * dir.y;
    f32 lateralDistance = (f32)AbsD(lateral);
    wide = lateralDistance > limit;
    return Dot2D(dir.x, dir.y, off.x, off.y) / segment->len;
}

// Move il to the position, searching forward up to 1000 segments or back up to 10. Returns 2 for an ordinary step,
// 0 when it crossed the line's first point going forward, 3 when it moved back, 1 when it moved back across it.
int CenterLine::Step(const V2* position) {
#ifndef __MWERKS__
    if (!il.seg) {  // PORT: no line near the car, nothing to step along (the Wii reads address 0 and survives)
        return 0;
    }
#endif
    if (!TryLocate(position, &il.seg, &il.t)) {
        int r;
        IdealPoint* s = il.seg;
        f32 t = il.t;
        r = 2;
        f32 a = Project(s, t, position);
        // Project on up to 1000 more segments, stopping at a fraction below one
        if (t + a > 1.0f) {
            t = 0.0f;
            r = 2;
            int i = 1000;
            while (i--) {
                s = s->next;
                if (s->ilpos == 0) {
                    r = 0;
                }
                pos = s->pos;
                dir = s->dir;
                off.x = position->x - pos.x;
                off.y = position->y - pos.y;
                a = Dot2D(dir.x, dir.y, off.x, off.y) / s->len;
                if (a < 1.0f) {
                    t = MaxF(t, a);
                    break;
                }
            }
        } else {
            t += a;
            // For negative t, step back up to ten times from type 0, else set t to zero here
            if (t < 0.0f) {
                r = 3;
                int n = 10;
                if (s->type == 0) {
                    while (t < 0.0f) {
                        t += 1.0f;
                        if (s != line->points) {
                            s--;
                        } else {
                            r = 1;
                            s = &line->points[line->total >> 16] - 1;
                        }
                        if (--n == 0) {
                            t = 0.0f;
                            break;
                        }
                    }
                } else {
                    t = 0.0f;
                }
            }
        }
        il.seg = s;
        il.t = t;
        return r;
    } else {
        il.seg->PosAt(il.t, &pos);
        il.seg->DirAt(il.t, &dir);
        f32 inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
        dir.x *= inv;
        dir.y *= inv;
        off.x = position->x - pos.x;
        off.y = position->y - pos.y;
        return 2;
    }
}


// The position at a distance from the start of the line, walking only through type 3 segments.
ILPos CenterLine::GetILPosAtDistance(f32 distance) const {
    ILPos r;
    r.seg = line->start;
    if (r.seg) {
        for (;;) {
            if (r.seg->next->dist >= distance || r.seg->next->type != 3) {
                break;
            }
            r.seg = r.seg->next;
        }
        r.t = (distance - r.seg->dist) / r.seg->len;
    }
    r.mode = 0;
    return r;
}

// Look ahead by distance along the line from the follower: position, unit direction, the line's speed value and place,
// each optional. With no current segment it returns a default direction (0, 1) and position (0, 0).
void CenterLine::SampleAhead(f32 distance, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl) {
    IdealPoint* segment = il.seg;
    if (!segment) {
        if (outDir) {
            outDir->x = 0.0f;
            outDir->y = 1.0f;
        }
        if (outPos) {
            outPos->x = 0.0f;
            outPos->y = 0.0f;
        }
        return;
    }
    f32 t = il.t;
    f32 dt = distance / segment->len;
    if (t + dt > 1.0f) {
        distance -= (1.0f - t) * segment->len;
        segment = segment->next;
        while (distance > segment->len) {
            distance -= segment->len;
            segment = segment->next;
        }
        t = distance / segment->len;
    } else {
        t += dt;
    }
    if (outPos) {
        outPos->x = Lerp(segment->pos.x, segment->next->pos.x, t);
        outPos->y = Lerp(segment->pos.y, segment->next->pos.y, t);
    }
    if (outDir) {
        outDir->x = Lerp(segment->dir.x, segment->next->dir.x, t);
        outDir->y = Lerp(segment->dir.y, segment->next->dir.y, t);
        f32 inv = 1.0f / (f32)sqrt(Len2(outDir->x, outDir->y));
        ScaleVector2f(outDir, outDir, inv);
    }
    if (outIl) {
        s32 mode = il.mode;
        outIl->seg = segment;
        outIl->t = t;
        outIl->mode = mode;
    }
    if (outSpeed) {
        *outSpeed = Lerp(segment->speed, segment->next->speed, t);
    }
}

// Switch lines (clearing the follower). Returns 1 on a new line, 0 for none, 2 when it was already that line.
int CenterLine::SetLine(IdealLineRes* centerline) {
    int result;
    if (centerline != line) {
        Clear();
        line = centerline;
        if (line) {
            result = 1;
        } else {
            result = 0;
        }
    } else {
        result = 2;
    }
    return result;
}

// Follow a line (the first racing line when none is given), keeping per-segment pass times if withTimes.
IdealFollower::IdealFollower(int withTimes, IdealLineRes* centerline) {
    if (!centerline) {
        centerline = GetRacingLines()->GetLine(0);
    }
    if (SetLine(centerline)) {
        if (withTimes) {
            times.Init((s32)line->total >> 16, 2);
        } else {
            times.cap = 0;
            times.n = 0;
            times.data = 0;
        }
        Reset();
    }
}

// Allocate count time slots plus extra spare ones.
void TimeArray::Init(s32 count, s32 extra) {
    n = count;
    cap = count + extra;
    data = new ("dlatlong:times") f32[count + extra];
}

// Sets the line; when that works (1) the base and last are cleared and the times count is the line's total >> 16
// (when there is a times array).
int IdealFollower::SetLine(IdealLineRes* centerline) {
    int r = CenterLine::SetLine(centerline);
    if (r == 1) {
        base = 0;
        last = 0;
        if (times.data) {
            times.n = (s32)line->total >> 16;
        }
    }
    return r;
}

// Restarts at the first point facing its direction, clearing speeds and resetting any segment times.
void IdealFollower::Reset(void) { Start(&line->points->pos, &line->points->dir, 1, 0); }

// Place the follower and clear its speeds; resetTimes also sets every segment's time to a value far in the future.
void IdealFollower::Start(V2* position, V2* input_dir, int resetTimes, IdealPoint* start) {
    SetPosition(position, input_dir, start);
    UpdatePerp();
    if (resetTimes && times.data) {
        f32 now = gPhysicsTime;
        f32 v = 1000000.0f + now;
        for (int i = 0; i < times.n; i++) {
            times.data[i] = v;
        }
        ClearFlag();
    } else {
        ClearFlag();
    }
    latSpeed = 0.0f;
    speed = 0.0f;
    travel = il.Dist();
    lateral = Dot2D(dir.y, -dir.x, off.x, off.y);
    last = 0;
    prev = 0;
}

// Zeros the follower flag on both Start paths and on the car reset path.
void IdealFollower::ClearFlag(void) { flag = 0; }

// Tests whether the two ideal line positions differ in segment section or segment type.
static inline bool Differ(const ILPos& a, const ILPos& b) {
    return a.seg->section != b.seg->section || a.seg->type != b.seg->type;
}

// Step to the position and update distance along the line and sideways offset. After the first step, record
// the physics time for segments passed going forward.
// Skip speed updates if the starting segment differs from the last recorded one or the step changes
// section or path type. For a forward crossing, a caller requesting progress receives the time from
// the crossing to the end of this tick in seconds.
int IdealFollower::Track(V2* position, f32* progress) {
    bool moved;
    if (!line) {
        return 2;
    }
    moved = il.seg != prev;
    ILPos old = il;
    int r = Update(position);
    u32 cur = Rel(old.seg->ilpos);
    IdealPoint* cs = il.seg;
    if (r == 0 && progress) {
        f32 a = 1.0f - old.t;
        IdealPoint* s = old.seg;
        while (s = s->next, Rel(s->ilpos) > cur) {
            a += 1.0f;
        }
        f32 b = 1.0f - old.t;
        s = old.seg;
        while ((s = s->next) != cs) {
            b += 1.0f;
        }
        b += il.t;
        *progress = kFrameTime * (1.0f - a / b);
    }
    if (last && (r == 2 || r == 0)) {
        f32 now = gPhysicsTime;
        u32 i = (s32)Rel(last->ilpos) >> 16;
        u32 end = (s32)Rel(il.seg->ilpos) >> 16;
        while (i != end) {
            times.data[i] = now;
            i = (i + 1) % times.n;
        }
    }
    last = il.seg;
    UpdatePerp();
    f32 oldTravel = travel;
    f32 oldLateral = lateral;
    travel = il.seg->dist + il.seg->len * il.t;
    lateral = Dot2D(dir.y, -dir.x, off.x, off.y);
    bool jump = moved || Differ(old, il);
    if (!jump) {
        speed = travel - oldTravel;
        const f32 length = line->len[il.seg->type];
        if (speed < (-length / 2.0f)) {
            speed = speed + length;
        }
        speed *= kFramesPerSecond;
        f32 ls = kFramesPerSecond * (lateral - oldLateral);
        latSpeed = Lerp(ls, latSpeed, 0.93f);
    }
    prev = il.seg;
    return r;
}

// Interpolates the 16.16 ilpos along position's segment. When the next point's ilpos is zero,
// uses the line total as the endpoint. All three callers pass the line's own il.
u32 CenterLine::GetAbsoluteIlpos(const ILPos* position) {
    u32 a = position->seg->ilpos;
    u32 b = position->seg->next->ilpos;
    if (b == 0) {
        b = line->total;
    }
    return a + (u32)(position->t * (s32)(b - a));
}

// Unpack a position stored as segment index in the upper 16 bits and the fraction in the lower 16 (65535 = 1).
ILPos CenterLine::DecodePackedPosition(u32 packed_position) const {
    IdealPoint* segment = &line->points[packed_position >> 16];
    f32 t = (packed_position & 0xFFFF) / 65535.0f;
    return ILPos(segment, t, 0);
}

// The developers' CenterLine::convert_meters_to_ilpos (its message, also in Excitebike).
ILPos CenterLine::convert_meters_to_ilpos(f32 distance) {
    IdealLineRes* centerline = line;
    const f32* len;
    IdealPoint* n;
    f32 t;
    if (!centerline) {
        return ILPos();
    }
    s32 mode = il.mode;
    if (distance > 0.0f) {
        len = &centerline->len[0];
        distance = fmod(distance, *len);
    } else {
        len = &centerline->len[0];
        distance = *len - (f32)fmod(-distance, *len);
    }
    IdealPoint* s = centerline->points;
    for (int i = 10000;;) {
        n = s->next;
        if (n == line->points || n->dist >= distance) {
            break;
        }
        s = n;
        if (--i <= 0) {
            DebugPrint("CenterLine::convert_meters_to_ilpos(%f/%f) mode %d: INSANE", distance, *len, mode);
            s = line->points;
            distance = 0.0f;
            break;
        }
    }
    if (s->type != n->type) {
        t = 0.0f;
    } else {
        t = (distance - s->dist) / s->len;
    }
    return ILPos(s, t, mode);
}

// Finds the position's place on the follower's line.
ILPos LocateOnRacingLine(CenterLine* follower, V2* position) {
    ILPos r;
    follower->Locate(position, 0, &r, 0);
    return r;
}

// The position measured from the follower's base along the line, wrapping at the line's total; unchanged when the
// base is 0.
static inline u32 RelativeIdealPosition(const IdealFollower* follower, IdealLineRes* line, u32 pos) {
    u32 base = follower->base;
    if (base) {
        return (pos - base + line->total) % line->total;
    }
    return pos;
}

// Time gap between two followers: when the other one passed the segment this one is on, against now (or against
// this one's own time for it when both are on the same segment). 0 when there is no line or segment or the sample
// counts differ.
f32 CalculateTimeDifference(const IdealFollower* follower, const IdealFollower* other_follower) {
    IdealPoint* own;
    IdealPoint* theirs;
    IdealLineRes* line = follower->GetLine();
    f32 b;
    if (!line || !(theirs = other_follower->il.seg) || !(own = follower->il.seg) ||
        other_follower->times.n != follower->times.n) {
        return 0.0f;
    }
    s32 n = follower->times.n;
    bool same = own == theirs;
    int back = same ? -2 : -1;
    int i = (((s32)RelativeIdealPosition(follower, line, own->ilpos) >> 16) + (n + back)) % n;
    int j = (i + 1) % n;
    f32 a = Lerp(other_follower->times.data[i], other_follower->times.data[j], follower->il.t);
    if (same) {
        b = Lerp(follower->times.data[i], follower->times.data[j], follower->il.t);
    } else {
        b = gPhysicsTime;
    }
    return b - a;
}

// Whether the velocity (x, z) along the line direction is below -threshold; 0 when there is no segment or no points.
int CenterLine::IsMovingBackward(ValVec3* velocity, f32 threshold) {
    if (!il.seg || !line->points) {
        return 0;
    }
    return velocity->x * dir.x + velocity->z * dir.y < -threshold;
}

// Sets the perpendicular vector to (dir.y, -dir.x), preserving the direction vector's length.
void IdealFollower::UpdatePerp(void) {
    perp.x = dir.y;
    perp.y = -dir.x;
}

// Returns length slot zero of the shared center line, independent of the car's racing line.
f32 GetCenterLineLength(void) { return GetRacingLines()->GetLine(0)->Length(0); }

// Loads the center line and the event's racing source before race AI setup.
void BeginRacingLines(void) { LoadRacingLines(); }

// Deletes the race's path set and both sources, then clears the shared pointer.
void EndRacingLines(void) { FreeRacingLines(); }


