// Ideal-line followers (0x80135278-0x801368F8): track a position along the track's center line ("ilpos"
// = segment + fraction, or 16.16 fixed point), project world positions onto it, step forward/backward
// across segments, look ahead, and keep per-segment pass times to compute gaps between cars. Names are
// guesses apart from CenterLine::convert_meters_to_ilpos (from its message).
// Main types: IdealFollower, LineFollower.
// Talks to: ilresmgr and idealres (line data); used by aicar, deity, aiobst.
#include "game/common.h"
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

extern "C" {
void LoadRacingLines(void);
void FreeRacingLines(void);
}

void* operator new[](size_t size, const char* tag);

extern f32 gPhysicsTime;  // current race time


extern "C" PathSet* GetRacingLines(void);

// Squared length (name unproven): retail evaluates the squares inside an inline, which is what orders them
// against the caller's other float work.


extern "C" {

f32 DotFromOrigin2D(const V2* dir, const V2* p, const V2* origin) {
    V2 d;
    d.x = p->x - origin->x;
    d.y = p->y - origin->y;
    return Dot2D(dir->x, dir->y, d.x, d.y);
}

}  // extern "C"

LineFollower::LineFollower(void) { Init(); }

LineFollower::~LineFollower(void) { line = 0; }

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

void LineFollower::SetPosition(V2* position, V2* input_dir, IdealPoint* start) {
    il.seg = start;
    il.t = 0.0f;
    Locate(position, input_dir, &il, 0);
    Step(position);
}

extern "C" {

IdealPoint* FindClosestIdealPoint(V2* position, V2* d, CenterLine* line) {
    IdealPoint* found;
    f32 best = 1000.0f;
    IdealPoint* seg = line->points;
    found = 0;
    do {
        if (DotFromOrigin2D(&seg->dir, position, &seg->pos) > 0.0f && DotFromOrigin2D(&seg->next->dir, position, &seg->next->pos) < 0.0f) {
            V2 v;
            v.x = position->x - seg->pos.x;
            v.y = position->y - seg->pos.y;
            f32 x = __fabs(Dot2D(seg->dir.y, -seg->dir.x, v.x, v.y));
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
            v.x = position->x - seg->pos.x;
            v.y = position->y - seg->pos.y;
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

int TryLocateIdealLinePosition(const LineFollower* f, V2* p, IdealPoint** seg, f32* t) { return 0; }

}  // extern "C"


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
            dv.x *= inv;
            dv.y *= inv;
            v.x = position->x - pt.x;
            v.y = position->y - pt.y;
            f32 a = dv.x * v.x + dv.y * v.y;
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

/* Helper name unproven */
extern const f32 kIdealLaneMargin;

inline f32 LineFollower::Project(IdealPoint* segment, f32 t, V2* position) {
    pos.x = segment->pos.x + t * (segment->next->pos.x - segment->pos.x);
    pos.y = segment->pos.y + t * (segment->next->pos.y - segment->pos.y);
    dir.x = segment->dir.x + t * (segment->next->dir.x - segment->dir.x);
    dir.y = segment->dir.y + t * (segment->next->dir.y - segment->dir.y);
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    f32 one = 1.0f;
    f32 inv = one / len;
    f32 dx = dir.x * inv;
    f32 dy = dir.y;
    dy *= inv;
    f32 ox = position->x - pos.x;
    f32 oy = position->y - pos.y;
    dir.x = dx;
    dir.y = dy;
    off.x = ox;
    off.y = oy;
    f32 x = (f32)AbsD(oy * dx + -ox * dy);
    f32 half = 0.5f;
    f32 width = il.seg->width * half;
    f32 margin = kIdealLaneMargin;
    wide = x > margin + width;
    return (dx * ox + dy * oy) / segment->len;
}

extern const f32 kIdealLaneMargin = Ft(15.0f);


#pragma push
// Pragma unproven: required for this scalar scratch ownership to preserve retail registers.
#pragma opt_lifetimes off
int LineFollower::Step(V2* position) {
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
                // PROVISIONAL: coord/value reuse disjoint X/Y scratch lifetimes; original ownership unproven.
                f32 inputY;
                f32 value = s->pos.x;
                f32 coord = position->x;
                pos.x = value;
                f32 offsetX = coord - value;
                inputY = position->y;
                coord = s->pos.y;
                pos.y = coord;
                value = inputY - coord;
                dir.x = s->dir.x;
                f32 headingY = s->dir.y;
                dir.y = headingY;
                off.x = offsetX;
                off.y = value;
                a = (dir.x * offsetX + headingY * value) / s->len;
                if (a < 1.0f) {
                    t = t > a ? t : a;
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
        IdealPoint* s = il.seg;
        f32 t = il.t;
        pos.x = s->pos.x + t * (s->next->pos.x - s->pos.x);
        pos.y = s->pos.y + t * (s->next->pos.y - s->pos.y);
        dir.x = s->dir.x + t * (s->next->dir.x - s->dir.x);
        f32 sdy = s->dir.y;
        dir.y = sdy + t * (s->next->dir.y - sdy);
        f32 inv = 1.0f / (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
        f32 dx = dir.x * inv;
        f32 dy = dir.y * inv;
        f32 ox = position->x - pos.x;
        f32 oy = position->y - pos.y;
        dir.x = dx;
        dir.y = dy;
        off.x = ox;
        off.y = oy;
        return 2;
    }
}
#pragma pop


extern "C" {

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
        outPos->x = segment->pos.x + t * (segment->next->pos.x - segment->pos.x);
        outPos->y = segment->pos.y + t * (segment->next->pos.y - segment->pos.y);
    }
    if (outDir) {
        outDir->x = segment->dir.x + t * (segment->next->dir.x - segment->dir.x);
        outDir->y = segment->dir.y + t * (segment->next->dir.y - segment->dir.y);
        f32 inv = 1.0f / (f32)sqrt(outDir->x * outDir->x + outDir->y * outDir->y);
        outDir->x *= inv;
        outDir->y *= inv;
    }
    if (outIl) {
        s32 mode = follower->il.mode;
        outIl->seg = segment;
        outIl->t = t;
        outIl->mode = mode;
    }
    if (outSpeed) {
        *outSpeed = segment->speed + t * (segment->next->speed - segment->speed);
    }
}

}  // extern "C"

int LineFollower::SetLine(CenterLine* centerline) {
    if (centerline != line) {
        Clear();
        line = centerline;
        switch ((u32)centerline) {
        default:
            return 1;
        case 0:
            return 0;
        }
    }
    return 2;
}

IdealFollower::IdealFollower(int withTimes, CenterLine* centerline) {
    if (!centerline) {
        centerline = ((CenterLine*)GetRacingLines()->GetLine(0));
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

void TimeArray::Init(s32 count, s32 extra) {
    n = count;
    cap = count + extra;
    data = new ("dlatlong:times") f32[count + extra];
}

int IdealFollower::SetLine(CenterLine* centerline) {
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
    travel = il.seg->dist + il.seg->len * il.t;
    lateral = Dot2D(dir.y, -dir.x, off.x, off.y);
    last = 0;
    prev = 0;
}

void IdealFollower::ClearFlag(void) { flag = 0; }

static inline bool Differ(const ILPos& a, const ILPos& b) {
    return a.seg->section != b.seg->section || a.seg->type != b.seg->type;
}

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

u32 GetAbsoluteIlpos(LineFollower* follower, const ILPos* position) {
    u32 a = position->seg->ilpos;
    u32 b = position->seg->next->ilpos;
    if (b == 0) {
        b = follower->line->total;
    }
    return a + (u32)(position->t * (s32)(b - a));
}

ILPos DecodePackedLinePosition(const LineFollower* follower, u32 packed_position) {
    IdealPoint* segment = &follower->line->points[packed_position >> 16];
    f32 t = (packed_position & 0xFFFF) / 65535.0f;
    return ILPos(segment, t, 0);
}

// The developers' CenterLine::convert_meters_to_ilpos (its message, also in Excitebike); kept a free function here. Was ConvertMetersToIdealLinePos.
ILPos convert_meters_to_ilpos(LineFollower* follower, f32 distance) {
    CenterLine* centerline = follower->line;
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

ILPos LocateOnRacingLine(LineFollower* follower, V2* position) {
    ILPos r;
    follower->Locate(position, 0, &r, 0);
    return r;
}

static inline u32 RelativeIdealPosition(const IdealFollower* follower, CenterLine* line, u32 pos) {
    u32 base = follower->base;
    if (base) {
        return (pos - base + line->total) % line->total;
    }
    return pos;
}

f32 CalculateTimeDifference(const IdealFollower* follower, const IdealFollower* other_follower) {
    IdealPoint* own;
    IdealPoint* theirs;
    CenterLine* line = follower->GetLine();
    f32 b;
    if (!line || !(theirs = other_follower->il.seg) || !(own = follower->il.seg) || other_follower->times.n != follower->times.n) {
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

int IsMovingBackward(LineFollower* follower, V3* velocity, f32 threshold) {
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

f32 GetCenterLineLength(void) { return ((CenterLine*)GetRacingLines()->GetLine(0))->len[0]; }

void BeginRacingLines(void) { LoadRacingLines(); }

void EndRacingLines(void) { FreeRacingLines(); }

}  // extern "C"


