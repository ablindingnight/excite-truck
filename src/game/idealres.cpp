// Ideal line resources: loads 'ILIN' resources (version 30), byte-swaps and
// relocates the center line points and its extension records, smooths the line around "type 1"
// extensions, and assigns each point its monotonic ilpos by driving an IdealFollower around the line.
// Talks to: res, idealline, lineinfo.
#include "game/byteswap.h"
#include "game/common.h"
#include "game/lineinfo.h"
#include "game/idealres.h"

#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/idealline.h"
#include "game/v2.h"

#include "game/ease.h"
#include "game/mathutil.h"
#include <math.h>

#include "game/resext.h"

enum { FALSE_, TRUE_ };

// Byte-swap one point's fields (the four position and direction words first).
void SwapIdealPointData(IdealPoint* point, IdealLineRes* res) {
    SwapWords(point, 4);
    SwapWord(&point->ilpos);
    SwapWord(&point->len);
    SwapWord(&point->dist);
    SwapWord(&point->speed);
    SwapWord(&point->curvature);
    SwapWord(&point->width);
    SwapWord(&point->lateral_offset);
    SwapWord(&point->lon);
}

// Empty hook. The relocation loop has already rebased the listed pointers.
void SwapIdealArrayImpl(void* p) {}

// Byte-swaps the first two data words of a type 0 ideal line extension.
void SwapResExtHeader(ResExt* extension) {
    SwapWord(&extension->data[0]);
    SwapWord(&extension->data[1]);
}

// Byte-swaps three 32 bit words in place.
void SwapThreeWords(u32* v) {
    SwapWord(&v[0]);
    SwapWord(&v[1]);
    SwapWord(&v[2]);
}

// Type 2 extension: a count, the cell size, the road width, then count points with 16-bit x and y and a 32-bit index.
void SwapExtType2Data(ResExt* extension) {
    SwapWord(&extension->count);
    SwapWord(&extension->cellSize);
    SwapWord(&extension->width);
    for (int i = 0; i < extension->count; i++) {
        XPoint* point = &extension->pts[i];
        SwapHalf(&point->x);
        SwapHalf(&point->y);
        SwapWord(&point->idx);
    }
}

// Type 3 extension: data[0] is a size N (swapped by hand), followed by N * N words.
void SwapExtensionData(ResExt* extension) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PORT: this extension's hand-written swap; the data is already native on a little-endian host
#endif
    u8* n = (u8*)&extension->data[0];
    u8 a = n[0];
    u8* p = (u8*)&extension->data[1];
    u8 b = n[1];
    int i;
    n[0] = n[3];
    n[3] = a;
    n[1] = n[2];
    n[2] = b;
    for (i = 0; i < (s32)(extension->data[0] * extension->data[0]); i++) {
        ReverseWordBytes(p);
        p += 4;
    }
}

// Swap an extension in place according to its type (0 to 3); any other type panics.
void ProcessResourceExtension(ResExt* extension) {
    SwapWord(&extension->type);
    switch (extension->type) {
    case 0:
        SwapResExtHeader(extension);
        break;
    case 1:
        SwapThreeWords(extension->data);
        break;
    case 2:
        SwapExtType2Data(extension);
        break;
    case 3:
        SwapExtensionData(extension);
        break;
    default:
        GamePanic("idealres: unhandled ext type %x", extension->type);
        break;
    }
}

void SwapIdealArray(void* p);

// Fix up a loaded line for the host: swap the header, apply the relocation list so stored offsets become pointers,
// swap every point (by type 0 to 2, then the type 3 run at start), and swap each extension.
void SwapIdealLineRes(IdealLineRes* res) {
    int i;
    int t;
    bool found;
    IdealPoint* p;
    SwapWord(&res->hdr.resSize);
    SwapWord(&res->hdr.segSize);
    SwapWords(res->len, 3);
    SwapWord(&res->len[3]);
    SwapWord(&res->total);
    SwapWord(&res->nrelocs);
    for (i = 0; i < res->nrelocs; i++) {
        SwapWord(&res->relocs[i]);
    }
    for (i = 0; i < res->nrelocs; i++) {
        u32* r = (u32*)((u8*)res + res->relocs[i]);
        SwapWord(r);
        *r += (u32)res;
    }
    SwapIdealArray(&res->points);
    SwapIdealArray(&res->start);
    SwapIdealPointData(res->points, res);
    for (t = 0; t < 3; t++) {
        found = false;
        for (p = res->points->next; p != res->points; p = p->next) {
            if (p->type == t) {
                found = true;
                SwapIdealPointData(p, res);
            } else if (found) {
                break;
            }
        }
    }
    p = res->start;
    if (p) {
        while (p->type == 3) {
            SwapIdealPointData(p, res);
            p = p->next;
        }
    }
    for (ResExt* e = res->ext; e; e = e->next) {
        ProcessResourceExtension(e);
    }
}

// Passes the points and start pointer fields to an empty hook. Neither field changes here.
void SwapIdealArray(void* p) { SwapIdealArrayImpl(p); }

// Walk the ring once and return the point with the largest ilpos.
IdealPoint* FindHighestIdealPoint(IdealPoint* start) {
    IdealPoint* p = start->next;
    IdealPoint* best = start;
    for (; p != start; p = p->next) {
        if (p->ilpos > best->ilpos) {
            best = p;
        }
    }
    return best;
}

// Walk the ring once and return the point with the smallest ilpos.
IdealPoint* FindLowestIdealPoint(IdealPoint* start) {
    IdealPoint* p = start->next;
    IdealPoint* best = start;
    for (; p != start; p = p->next) {
        if (p->ilpos < best->ilpos) {
            best = p;
        }
    }
    return best;
}

// Give every point of line an ilpos and lateral offset by driving an IdealFollower along ref, then make the
// ilpos values never decrease going around the ring from the lowest point.
void UpdateIdealCenterLine(IdealLineRes* line, IdealLineRes* ref) {
    IdealFollower f(1, ref);
    IdealPoint* p;
    IdealPoint* lo;
    u32 mx;
    f.Start(&line->points->pos, &line->points->dir, 0, 0);
    p = line->points;
    do {
        f.Track(&p->pos, 0);
        p->lateral_offset = f.lateral;
        p->ilpos = f.il.seg->ilpos;
        p = p->next;
    } while (p != line->points);
    lo = FindLowestIdealPoint(FindHighestIdealPoint(p));
    lo->ilpos = 0;
    p = lo;
    mx = 0;
    do {
        p->ilpos = MaxI(mx, p->ilpos);
        mx = p->ilpos;
        p = p->next;
    } while (p != lo);
}

void ApplyIdealLineOffset(IdealLineRes* res, f32* offset_params);

// Apply each type 1 extension (three floats: displacement, lap position, radius) as a local offset of the line.
void ProcessTypeOneExtensions(IdealLineRes* res) {
    for (ResExt* e = res->ext; e; e = e->next) {
        if (e->type == 1) {
            ApplyIdealLineOffset(res, (f32*)e->data);
        }
    }
}

// Weight 0 to 1 for distance a from centre b on a closed lap of length lap: wraps the gap the short way round,
// is 1 at the centre and eases to 0 at radius.
f32 GetLapDistanceFalloff(f32 a, f32 lap, f32 b, f32 radius) {
    f32 d = a - b;
    f32 x;
    if (FAbs(d) > lap / 2) {
        d -= lap * (d > 0.0f ? 1.0f : -1.0f);
    }
    x = Clamp(1.0f - FAbs(d) / radius, 0.0f, 1.0f);
    return Ease(x);
}

// Returns the straight-line distance in x and y from this point to its next point.
static inline f32 NextDist(const IdealPoint* point) {
    V2C d(point->pos.x - point->next->pos.x, point->pos.y - point->next->pos.y);
    return sqrt(Len2(d.x, d.y));
}

// Push the line sideways by lateral_displacement around lap_center, in steps of at most 0.02 weighted by the falloff,
// recomputing directions and distances after each step. Returns 0 if a segment shrinks under 0.5 (the push failed).
int OffsetIdealLine(IdealLineRes* line, f32 lateral_displacement, f32 lap_center, f32 radius) {
    IdealPoint* p;
    f32 t = 0.0f;
    int fail = 0;
    do {
        f32 step = MinF(lateral_displacement - t, 0.02f);
        IdealPoint* q = line->points;
        f32 lap = line->len[0];
        p = q->next;
        IdealPoint* end;
        f32 acc;
        do {
            f32 w = GetLapDistanceFalloff(p->dist, lap, lap_center, radius);
            if (w > 0.0f) {
                V2 m = V2C(Lerp(q->dir.x, p->dir.x, 0.5f), Lerp(q->dir.y, p->dir.y, 0.5f));
                Perpendicular(&m);
                p->lateral_offset += w * step;
                p->pos.x += m.x * (w * step);
                p->pos.y += m.y * (w * step);
            }
            end = line->points;
            q = p;
            p = p->next;
        } while (q != end);
        acc = 0.0f;
        q = end;
        do {
            IdealPoint* nx = q->next;
            q->dir.x = nx->pos.x - q->pos.x;
            q->dir.y = nx->pos.y - q->pos.y;
            f32 len = sqrt(Len2(q->dir.x, q->dir.y));
            if (0.01f > len) {
                len = 0.01f;
            }
            f32 inv = 1.0f / len;
            q->dir.x *= inv;
            q->dir.y *= inv;
            q->dist = acc;
            q->len = NextDist(q);
            if (q->len < 0.5f) {
                fail = 1;
            }
            acc += q->len;
            q = q->next;
        } while (q != line->points && !fail);
        t += step;
    } while (t < lateral_displacement && !fail);
    return !fail;
}

// True when the next point's direction has a negative component along this point's perpendicular.
int IdealPointTurnsCounterclockwise(IdealPoint* point) {
    V2 d = point->dir;
    Perpendicular(&d);
    return Dot2D(d.x, d.y, point->next->dir.x, point->next->dir.y) < 0.0f ? TRUE_ : FALSE_;
}

// Passes the first three floats to OffsetIdealLine as lateral displacement, lap center and radius.
void ApplyIdealLineOffset(IdealLineRes* res, f32* offset_params) {
    OffsetIdealLine(res, offset_params[0], offset_params[1], offset_params[2]);
}

// Load an 'ILIN' resource; only version 30 with the expected point and header sizes is accepted. Byte-swapped
// files get swapped and their type 1 offsets applied. Returns 0 on any mismatch.
IdealLineRes* LoadIdealLineResource(const char* name) {
    u32 version;
    s32 size;
    bool swap;
    bool first;
    IdealLineRes* r = (IdealLineRes*)ResourceGet(name, 'ILIN', &version, &size, &first, &swap);
    if (r) {
        int ok = 0;
        if (size) {
            if (version == 30) {
                u32 seg = r->hdr.segSize;
                u32 res = r->hdr.resSize;
                if (swap) {
                    SwapWord(&seg);
                    SwapWord(&res);
                }
                if (seg == sizeof(IdealPoint) && res == 0x30) {
                    if (swap) {
                        SwapIdealLineRes(r);
                        ProcessTypeOneExtensions(r);
                    }
                    r->blips = GetLineInfoByName(name);
                    ok = 1;
                } else {
                    DebugPrint("ideal: IdealLineRes has mismatched sizes ilseg:(%x vs %x) res:(%x vs %x) (f%d)",
                                seg, sizeof(IdealPoint), res, 0x30, swap);
                }
            } else {
                DebugPrint("ideal: bad IdealLineRes version (%d != %d)", version, 30);
            }
        }
        if (!ok) {
            ReleaseResource(r);
            r = 0;
        }
    }
    return r;
}

// Frees the line info (blips), releases the resource and clears the pointer.
void FreeIdealLineResources(IdealLineRes** line_resource) {
    FreeLineInfo((*line_resource)->blips);
    ReleaseResource(*line_resource);
    *line_resource = 0;
}

// First extension of type 0, or 0.
ResExt* FindIdealLineExtType0(IdealLineRes* res) {
    ResExt* r = 0;
    ResExt* e;
    for (e = res->ext; e; e = e->next) {
        if (e->type == 0) {
            r = e;
            break;
        }
    }
    return r;
}

// Next type 2 extension after prev (the first one when prev is 0; after the last one the search starts over from the
// head),
// or 0 when there is none.
ResExt* FindNextIdealLineExtType2(IdealLineRes* res, ResExt* prev) {
    ResExt* r;
    ResExt* e = prev ? prev->next : 0;
    r = 0;
    e = e ? e : res->ext;
    for (; e; e = e->next) {
        if (e->type == 2) {
            r = e;
            break;
        }
    }
    return r;
}

// Fill a's ilpos values from b's line, unless they are the same line.
void MapRacingLineToCenterLine(IdealLineRes* a, IdealLineRes* b) {
    if (a == b) {
        return;
    }
    UpdateIdealCenterLine(a, b);
}
