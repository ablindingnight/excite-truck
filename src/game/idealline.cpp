// Ideal-line followers (0x80135278-0x801368F8): track a position along the track's center line ("ilpos"
// = segment + fraction, or 16.16 fixed point), project world positions onto it, step forward/backward
// across segments, look ahead, and keep per-segment pass times to compute gaps between cars. Names are
// guesses apart from CenterLine::convert_meters_to_ilpos (from its message).
// Main types: IdealFollower, LineFollower.
// Talks to: ilresmgr and idealres (line data); used by aicar, deity, aiobst.
#include "game/mem.h"
#include "game/common.h"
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

extern "C" {
void LoadRacingLines(void);
void FreeRacingLines(void);
}





// Squared length (name unproven).


extern "C" {

// How far p is along dir from origin (dot product with the offset).
f32 DotFromOrigin2D(const V2* dir, const V2* p, const V2* origin) {
    V2 d;
    CalculateVectorDifference(&d, p, origin);
    return Dot2D(dir->x, dir->y, d.x, d.y);
}

}  // extern "C"

LineFollower::LineFollower(void) { Init(); }

LineFollower::~LineFollower(void) { line = 0; }

// Forgets the line position: il.t, il.mode and the segment to 0, position and offset at 0, direction (1, 0), the wide
// flag cleared and no line.
void LineFollower::Clear(void) {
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

void LineFollower::Init(void) {
    Clear();
    link = 0;
}

int LineFollower::Update(V2* position) { return Step(position); }

// Put the follower at a world position, starting the search from start when it is given, then take one step.
void LineFollower::SetPosition(V2* position, V2* input_dir, IdealPoint* start) {
    il.seg = start;
    il.t = 0.0f;
    Locate(position, input_dir, &il, 0);
    Step(position);
}

extern "C" {

// Find the segment the position lies beside: of those it has passed the start of but not the next point's,
// the one with the least sideways offset; if none, the point nearest by squared distance.
// 0 when no point is within squared distance 4,000,000.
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

int TryLocateIdealLinePosition(const LineFollower* f, const V2* p, IdealPoint** seg, f32* t) { return 0; }

}  // extern "C"


// Fill out with the position's place on the line: start from the nearest segment when out is not valid, then
// refine up to 10 times by projecting onto the segment and moving along the ring.
void LineFollower::Locate(V2* position, V2* input_dir, ILPos* out, int unused) const {
    out->mode = il.mode;
    if (TryLocateIdealLinePosition(this, position, &out->seg, &out->t)) {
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
inline f32 LineFollower::Project(IdealPoint* segment, f32 t, const V2* position) {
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
int LineFollower::Step(const V2* position) {
#ifndef __MWERKS__
    if (!il.seg) {  // PORT: no line near the car, nothing to step along (the Wii reads address 0 and survives)
        return 0;
    }
#endif
    if (!TryLocateIdealLinePosition(this, position, &il.seg, &il.t)) {
        int r;
        IdealPoint* s = il.seg;
        f32 t = il.t;
        r = 2;
        f32 a = Project(s, t, position);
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


extern "C" {

// The position at a distance from the start of the line, walking only through type 3 segments.
ILPos GetILPosAtDistance(const LineFollower* follower, f32 distance) {
    ILPos r;
    r.seg = follower->line->start;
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
void SampleIdealLineAhead(LineFollower* follower, f32 distance, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl) {
    IdealPoint* segment = follower->il.seg;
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
    f32 t = follower->il.t;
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
        s32 mode = follower->il.mode;
        outIl->seg = segment;
        outIl->t = t;
        outIl->mode = mode;
    }
    if (outSpeed) {
        *outSpeed = Lerp(segment->speed, segment->next->speed, t);
    }
}

}  // extern "C"

// Switch lines (clearing the follower). Returns 1 on a new line, 0 for none, 2 when it was already that line.
int LineFollower::SetLine(IdealLineRes* centerline) {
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
    int r = LineFollower::SetLine(centerline);
    if (r == 1) {
        base = 0;
        last = 0;
        if (times.data) {
            times.n = (s32)line->total >> 16;
        }
    }
    return r;
}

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

void IdealFollower::ClearFlag(void) { flag = 0; }

static inline bool Differ(const ILPos& a, const ILPos& b) {
    return a.seg->section != b.seg->section || a.seg->type != b.seg->type;
}

// Step to the position and keep the follower's statistics: stamp the passed segments with the physics time,
// update travel, lateral offset and (unless the car jumped to another section) the speeds. When the step crosses
// the line's first point, progress gets the share of a 1/59.94 s tick that came after the crossing.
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
        *progress = (1.0f / 59.94f) * (1.0f - a / b);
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
        speed *= 59.94f;
        f32 ls = 59.94f * (lateral - oldLateral);
        latSpeed = Lerp(ls, latSpeed, 0.93f);
    }
    prev = il.seg;
    return r;
}

extern "C" {

// The 16.16 ilpos of a position (the segment's own ilpos plus the fraction of the way to the next one).
u32 GetAbsoluteIlpos(LineFollower* follower, const ILPos* position) {
    u32 a = position->seg->ilpos;
    u32 b = position->seg->next->ilpos;
    if (b == 0) {
        b = follower->line->total;
    }
    return a + (u32)(position->t * (s32)(b - a));
}

// Unpack a position stored as segment index in the upper 16 bits and the fraction in the lower 16 (65535 = 1).
ILPos DecodePackedLinePosition(const LineFollower* follower, u32 packed_position) {
    IdealPoint* segment = &follower->line->points[packed_position >> 16];
    f32 t = (packed_position & 0xFFFF) / 65535.0f;
    return ILPos(segment, t, 0);
}

// The developers' CenterLine::convert_meters_to_ilpos (its message, also in Excitebike); kept a free function here. Was ConvertMetersToIdealLinePos.
ILPos convert_meters_to_ilpos(LineFollower* follower, f32 distance) {
    IdealLineRes* centerline = follower->line;
    const f32* len;
    IdealPoint* n;
    f32 t;
    if (!centerline) {
        return ILPos();
    }
    s32 mode = follower->il.mode;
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
        if (n == follower->line->points || n->dist >= distance) {
            break;
        }
        s = n;
        if (--i <= 0) {
            DebugPrint("CenterLine::convert_meters_to_ilpos(%f/%f) mode %d: INSANE", distance, *len, mode);
            s = follower->line->points;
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
ILPos LocateOnRacingLine(LineFollower* follower, V2* position) {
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
int IsMovingBackward(LineFollower* follower, ValVec3* velocity, f32 threshold) {
    if (!follower->il.seg || !follower->line->points) {
        return 0;
    }
    return velocity->x * follower->dir.x + velocity->z * follower->dir.y < -threshold;
}

}  // extern "C"

void IdealFollower::UpdatePerp(void) {
    perp.x = dir.y;
    perp.y = -dir.x;
}

extern "C" {

f32 GetCenterLineLength(void) { return GetRacingLines()->GetLine(0)->Length(0); }

void BeginRacingLines(void) { LoadRacingLines(); }

void EndRacingLines(void) { FreeRacingLines(); }

}  // extern "C"


