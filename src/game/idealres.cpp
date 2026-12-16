// Ideal line resources (0x80137D58-0x80138BE4): loads 'ILIN' resources (version 30), byte-swaps and
// relocates the center line points and its extension records, smooths the line around "type 1"
// extensions, and assigns each point its monotonic ilpos by driving an IdealFollower around the line.
// Names are guesses apart from IdealLineRes (from its messages).
// Talks to: res, idealline, lineinfo.
#include "game/byteswap.h"
#include "game/common.h"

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

extern "C" {
void* GetLineInfoByName(const char* name);
void FreeLineInfo(void* line_info);
}

// A V2 read from a big-endian file (was V2::Swap).
static inline void SwapV2(V2* v) {
    SwapWord(&v->x);
    SwapWord(&v->y);
}

#include "game/resext.h"

enum { FALSE_, TRUE_ };

extern "C" {

void SwapIdealPointData(IdealPoint* point, IdealLineRes* res) {
    for (int i = 0; i < 2; i++) {
        SwapV2(&(&point->pos)[i]);
    }
    SwapWord(&point->ilpos);
    SwapWord(&point->len);
    SwapWord(&point->dist);
    SwapWord(&point->speed);
    SwapWord(&point->unk24);
    SwapWord(&point->width);
    SwapWord(&point->lateral_offset);
    SwapWord(&point->lon);
}

void SwapIdealArrayImpl(void* p) {}

void SwapResExtHeader(ResExt* extension) {
    SwapWord(&extension->data[0]);
    SwapWord(&extension->data[1]);
}

void SwapThreeWords(u32* v) {
    SwapWord(&v[0]);
    SwapWord(&v[1]);
    SwapWord(&v[2]);
}

/* Record name unproven */
struct IrRec { u16 a; u16 b; u32 c; };
void SwapExtType2Data(ResExt* extension) {
    SwapWord(&extension->data[0]);
    SwapWord(&extension->data[1]);
    SwapWord(&extension->data[2]);
    for (int i = 0; i < (s32)extension->data[0]; i++) {
        IrRec* r = &((IrRec*)&extension->data[3])[i];
        SwapHalf(&r->a);
        SwapHalf(&r->b);
        SwapWord(&r->c);
    }
}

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

void SwapIdealLineRes(IdealLineRes* res) {
    int i;
    int t;
    bool found;
    IdealPoint* p;
    SwapWord(&res->hdr.resSize);
    SwapWord(&res->hdr.segSize);
    for (int j = 0; j < 3; j++) {
        SwapWord(&res->len[j]);
    }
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

void SwapIdealArray(void* p) { SwapIdealArrayImpl(p); }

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

void UpdateIdealLineFollower(IdealLineRes* line, IdealLineRes* ref) {
    IdealFollower f(1, (CenterLine*)ref);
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

void ProcessTypeOneExtensions(IdealLineRes* res) {
    for (ResExt* e = res->ext; e; e = e->next) {
        if (e->type == 1) {
            ApplyIdealLineOffset(res, (f32*)e->data);
        }
    }
}

f32 GetLapDistanceFalloff(f32 a, f32 lap, f32 b, f32 radius) {
    f32 d = a - b;
    f32 x;
    if ((f32)__fabs(d) > lap / 2) {
        d -= lap * (d > 0.0f ? 1.0f : -1.0f);
    }
    x = MaxF(MinF(1.0f, 1.0f - (f32)__fabs(d) / radius), 0.0f);
    return Ease(x);
}

static inline f32 NextDist(const IdealPoint* point) {
    V2C d(point->pos.x - point->next->pos.x, point->pos.y - point->next->pos.y);
    return sqrt(d.x * d.x + d.y * d.y);
}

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
                V2 n = m;
                Perpendicular(&n);
                p->lateral_offset += w * step;
                p->pos.x += n.x * (w * step);
                p->pos.y += n.y * (w * step);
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
            f32 len = sqrt(q->dir.x * q->dir.x + q->dir.y * q->dir.y);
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

int IdealPointTurnsCounterclockwise(IdealPoint* point) {
    V2 d = point->dir;
    Perpendicular(&d);
    return Dot2D(d.x, d.y, point->next->dir.x, point->next->dir.y) < 0.0f ? TRUE_ : FALSE_;
}

void ApplyIdealLineOffset(IdealLineRes* res, f32* offset_params) { OffsetIdealLine(res, offset_params[0], offset_params[1], offset_params[2]); }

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

void FreeIdealLineResources(IdealLineRes** line_resource) {
    FreeLineInfo((*line_resource)->blips);
    ReleaseResource(*line_resource);
    *line_resource = 0;
}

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

ResExt* FindNextIdealLineExtType2(IdealLineRes* res, ResExt* prev) {
    ResExt* r;
    ResExt* e = prev ? prev->next : 0;
    r = 0;
    switch ((u32)e) {
    case 0:
        e = res->ext;
    }
    for (; e; e = e->next) {
        if (e->type == 2) {
            r = e;
            break;
        }
    }
    return r;
}

void MapRacingLineToCenterLine(IdealLineRes* a, IdealLineRes* b) {
    if (a == b) {
        return;
    }
    UpdateIdealLineFollower(a, b);
}

}  // extern "C"


