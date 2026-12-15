// Racing line resource manager (0x801561E8-0x80157278): loads the event's centre line ("<line_basename>track.ild")
// and either a single ghost line or a "racingline_set" of lines with per-car switching between them, inside
// "legal_transition_regions", every min_change_t..max_change_t seconds. Names are guesses apart from the strings.
// Talks to: idealres, idealline, arenabnd, random.
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/random.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/deity.h"
#include "game/centerline.h"
#include "game/pathset.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/carbody.h"
#include "game/strcopy.h"

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))


struct IdealLineRes;
struct Region;

extern "C" {
const char* GetWorldRaceSetup(void);  // track name
IdealLineRes* LoadIdealLineResource(const char* name);
void FreeIdealLineResources(IdealLineRes** line_resource);
void MapRacingLineToCenterLine(IdealLineRes* a, IdealLineRes* b);
Region* ParseBoundPoints(ValueNode* node);
int IsPointInBound(Region* r, f32 x, f32 z);
RaceCarRec* GetRaceCarRec(int id);
f32 GetTimeToGreenFlag(void);
int GetRacerCount(void);
DeityCar* GetDeityCar(int i);
V2* FindClosestIdealPoint(V2* position, int d, IdealLineRes* line);  // closest point on a line
}

void* operator new(size_t size, const char* tag);

extern f32 gPhysicsTime;  // race clock


static inline void StrCatN(char* dest, int capacity, const char* src) {
    char* p = dest;
    int k = capacity;
    while (*p != 0) {
        k--;
        p++;
    }
    if (k > 0) {
        const char* q = src;
        while ((*p++ = *q++) != 0) {
            if (--k <= 0) {
                p[-1] = 0;
                break;
            }
        }
    }
}

// The lists' helpers (unit-local).
template <class T>
static inline int RefFull(const ArrayRef<T>* a) { return a->count + 1 > a->cap; }

template <class T>
static inline T* RefAdd(ArrayRef<T>* a) { return &a->data[a->count++]; }

template <class T, int N>
struct FixedList {
    FixedList(void) : a(storage, N) {}
    ArrayRef<T> a;
    T storage[N];
};

extern "C" {

void RemoveFileExtension(char* filename) {
    char* extension = strrchr(filename, '.');
    if (extension) {
        *extension = 0;
    }
}

ValueNode* GetLineEventNode(void) { return GetEvent(GetWorldRaceOpts()->event)->node; }

char* BuildTrackFilename(char* buf, int size) {
    const char* base = GetLineEventNode()->GetString("line_basename", "");
    SafeSprintf(buf, size, "%strack.ild", base);
    return buf;
}

char* BuildGhostCarResourcePath(char* buf, int size, const char* name, int ghost) {
    char track[0x20];
    SafeStrCopy(track, GetWorldRaceSetup(), sizeof(track));
    RemoveFileExtension(track);
    if (ghost) {
        SafeSprintf(buf, size, "*ghostcar.res/%s%s%s.il0", name, *name ? "_" : "", track);
    } else {
        SafeSprintf(buf, size, "%s.ili", *name ? name : track);
    }
    return buf;
}

}  // extern "C"

// One source of lines (centre line, one racing line or a set of them).
class LineSource {
public:
    virtual ~LineSource(void) {}                           // 0x08
    virtual IdealLineRes* GetLine(int i) = 0;              // 0x0C
    virtual IdealLineRes* Get(int car) = 0;                // 0x10
    virtual void Reset(void) = 0;                          // 0x14
    virtual void Snap(int car, const f32* pos) {}          // 0x18
    virtual void Switch(int car) {}                        // 0x1C
    virtual void Assign(void) {}                           // 0x20
};

extern "C" IdealLineRes* LoadRacingLine(const char* name, LineSource* center);

class CenterSource;
static inline void InitCenter(CenterSource* source);

class CenterSource : public LineSource {
public:
    CenterSource(void) { InitCenter(this); }
    virtual ~CenterSource(void) { FreeIdealLineResources(&line); }
    virtual IdealLineRes* Get(int car) { return line; }
    virtual IdealLineRes* GetLine(int i) { return line; }
    virtual void Reset(void) {}

    IdealLineRes* line;  // offset 0x4
};

class SingleLine;
static inline void InitSingle(SingleLine* source, LineSource* center);

class SingleLine : public LineSource {
public:
    SingleLine(LineSource* center) { InitSingle(this, center); }
    virtual ~SingleLine(void) { FreeIdealLineResources(&line); }
    virtual IdealLineRes* Get(int car) { return line; }
    virtual IdealLineRes* GetLine(int i) {
        if (i == 0) {
            return line;
        }
        return 0;
    }
    virtual void Reset(void) {}

    IdealLineRes* line;  // offset 0x4
};

enum LineSide { kLeft, kRight, kEither };

struct LineEntry {
    IdealLineRes* line;  // offset 0x0
    s32 side;            // offset 0x4 (0 left, 1 right, 2 either)
};

struct CarLine {
    f32 next;            // offset 0x0 (race time of the next change)
    IdealLineRes* line;  // offset 0x4
};

class LineSet;
static inline void InitSet(LineSet* line_set, ValueNode* set, LineSource* center);

class LineSet : public LineSource {
public:
    // Name reconstructed.
    void FreeLines(void) {
        for (int i = 0; i < lines.a.count; i++) {
            FreeIdealLineResources(&lines.a.data[i].line);
        }
        lines.a.count = 0;
    }
    LineSet(ValueNode* set, LineSource* center) { InitSet(this, set, center); }
    virtual ~LineSet(void) {
        FreeLines();
        for (int i = 0; i < regions.a.count; i++) {
            MemFreeType1(regions.a.data[i]);
        }
        regions.a.count = 0;
    }
    virtual IdealLineRes* GetLine(int i) {
        if (i < lines.a.count) {
            return lines.a.data[i].line;
        }
        return 0;
    }
    // Picks line k, or the next one when it is empty.
    // Inline boundary supported by MWCC register allocation: pasted plainly, l is numbered first (r26, 8 rows off);
    // retail needs it created inside the InRegion loop values (colwhy window 40.5..41.5; 11 helper-free forms miss).
    // Original helper structure and name unconfirmed.
    IdealLineRes* SelectLine(int k) {
        IdealLineRes* l = lines.a.data[k].line;
        if (!l) {
            l = lines.a.data[(k + 1) % lines.a.count].line;
        }
        return l;
    }
    virtual IdealLineRes* Get(int car) {
        CarLine* c = &cars[car];
        f32 now = gPhysicsTime;
        if (now >= c->next) {
            if (InRegion(GetRaceCarRec(car))) {
                int k = RandomIntInRange(4, 0, lines.a.count);
                IdealLineRes* l = SelectLine(k);
                c->next = now + GetRandomFloatInRange(4, minT, maxT);
                cars[car].line = l;
            } else {
                c->next += 1.0f;
            }
        }
        return GetTimeToGreenFlag() > 0.0f ? cars[0].line : cars[car].line;
    }
    virtual void Reset(void);
    inline void StoreSnappedLine(int car, IdealLineRes* line) {
        f32 now = gPhysicsTime;
        cars[car].next = now + GetRandomFloatInRange(4, minT, maxT);
        cars[car].line = line;
    }
    virtual void Switch(int car) {
    struct { IdealLineRes* l; IdealLineRes* cur; } sp_;  /* Struct unproven: fields of a small local (MWCC numbers struct fields as temps; structpair.py) */
        f32 now = gPhysicsTime;
        sp_.cur = cars[car].line;
        int k = RandomIntInRange(4, 0, lines.a.count);
        sp_.l = lines.a.data[k].line;
        if (sp_.l == sp_.cur) {
            sp_.l = lines.a.data[(k + 1) % lines.a.count].line;
        }
        cars[car].next = now + GetRandomFloatInRange(4, minT, maxT);
        cars[car].line = sp_.l;
    }
    virtual void Snap(int car, const f32* pos) {
        V2 p;
        f32 best;
        int bi;
        int i;
        p.x = pos[0];
        p.y = pos[2];
        best = 2.5e7f;
        bi = -1;
        for (i = 0; i < lines.a.count; i++) {
            V2* q = FindClosestIdealPoint(&p, 0, lines.a.data[i].line);
            V2C d(p.x - q->x, p.y - q->y);
            f32 dd = d.x * d.x + d.y * d.y;
            if (dd < best) {
                bi = i;
                best = dd;
            }
        }
        StoreSnappedLine(car, lines.a.data[bi].line);
    }
    virtual void Assign(void) {
        int n;
        f32 now;
        LineEntry* e;
        IdealLineRes* l;
        n = GetRacerCount();
        now = gPhysicsTime;
        int i;
        for (i = 0; i < n; i++) {
            FixedList<IdealLineRes*, 8> cand;
            LineSide right;
            if (GetDeityCar(i)->State()->grid.lane > 0.0f) {
                right = kRight;
            } else {
                right = kLeft;
            }
            int j;
            for (j = 0; j < lines.a.count && !RefFull(&cand.a); j++) {
                e = &lines.a.data[j];
                if (right == e->side) {
                    *RefAdd(&cand.a) = e->line;
                }
            }
            if (cand.a.count > 0) {
                l = cand.a.data[i % cand.a.count];
                cars[i].next = now + GetRandomFloatInRange(4, minT, maxT);
                cars[i].line = l;
            }
        }
    }

    int InRegion(RaceCarRec* race_car) {
        int i;
        for (i = 0; i < regions.a.count; i++) {
            f32 x = race_car->mtx.pos.x;
            f32 z = race_car->mtx.pos.z;
            if (IsPointInBound(regions.a.data[i], x, z)) {
                return 1;
            }
        }
        return regions.a.count == 0;
    }

    FixedList<LineEntry, 16> lines;  // offset 0x4
    FixedList<Region*, 16> regions;  // offset 0x90
    f32 minT;                        // offset 0xDC
    f32 maxT;                        // offset 0xE0
    CarLine cars[8];                 // offset 0xE4
};

// The manager behind GetRacingLines: forwards to the centre line and the racing line source.
class RacingLines : public PathSet {
public:
    RacingLines(LineSource* racing_source, LineSource* center_source) {
        center = center_source;
        racing = racing_source;
    }
    virtual ~RacingLines(void) {
        delete center;
        delete racing;
    }
    virtual IdealLineRes* GetLine(int i) { return center->GetLine(i); }
    virtual IdealLineRes* GetRacingLine(int i) { return racing->GetLine(i); }
    virtual IdealLineRes* CenterFor(int car) { return center->Get(car); }
    virtual IdealLineRes* LineFor(int car) { return racing->Get(car); }
    virtual void Reset(void) {
        center->Reset();
        racing->Reset();
    }
    virtual void Snap(int car, const f32* pos) { racing->Snap(car, pos); }
    virtual void Switch(int car, int on) { racing->Switch(car); }
    virtual void Assign(void) { racing->Assign(); }

    LineSource* racing;  // offset 0x4
    LineSource* center;  // offset 0x8
};

static PathSet* gRacingLinesPtr;

extern "C" {

IdealLineRes* LoadRacingLine(const char* name, LineSource* center) {
    char buf[0x40];
    BuildGhostCarResourcePath(buf, sizeof(buf), name, 0);
    IdealLineRes* r = LoadIdealLineResource(buf);
    if (!r) {
        DebugPrint("ilresmgr: Can't load racingline \"%s\", using ghostcar.res", buf);
        BuildGhostCarResourcePath(buf, sizeof(buf), name, 1);
        r = LoadIdealLineResource(buf);
    }
    if (!r) {
        DebugPrint("ilresmgr: Can't load racingline \"%s\", using centerline", buf);
        r = LoadIdealLineResource(BuildTrackFilename(buf, sizeof(buf)));
    } else {
        MapRacingLineToCenterLine(r, center->GetLine(0));
    }
    return r;
}

}  // extern "C"

static inline void InitCenter(CenterSource* source) {
    char buf[0x40];
    source->line = LoadIdealLineResource(BuildTrackFilename(buf, sizeof(buf)));
    if (!source->line) {
        GamePanic("ilresmgr: Can't load \"%s\"", buf);
    }
}

static inline void InitSingle(SingleLine* source, LineSource* center) {
    ValueNode* node = GetLineEventNode();
    source->line = LoadRacingLine(node->GetString("ghostline_basename", node->GetString("line_basename", "")), center);
}

static inline void InitSet(LineSet* line_set, ValueNode* set, LineSource* center) {
    int i;
    const char* prefix = "line";
    for (i = 1;; i++) {
        char key[0x10];
        char sideKey[0x20];
        const char* name;
        LineEntry* e;
        const char* side;
        SafeSprintf(key, sizeof(key), "%s%d", prefix, i);
        name = set->GetString(key, 0);
        if (!name || RefFull(&line_set->lines.a)) {
            break;
        }
        e = RefAdd(&line_set->lines.a);
        e->line = LoadRacingLine(name, center);
        SafeStrCopy(sideKey, key, sizeof(sideKey));
        StrCatN(sideKey, sizeof(sideKey), "_side");
        side = set->GetString(sideKey, "");
        {
            int sd;
            switch (*side) {
            case 'r':
                sd = 1;
                break;
            case 'l':
                sd = 0;
                break;
            default:
                sd = 2;
                break;
            }
            e->side = sd;
        }
    }
    if (line_set->lines.a.count == 0) {
        GamePanic("ilresmgr: I expected at least \"line1\" in the racing line set");
    }
    {
        ValueNode* regs = set->FindChild("legal_transition_regions");
        if (regs) {
            ValueNode* node;
            for (i = 0; (node = regs->GetChildAt(i)) != 0 && !RefFull(&line_set->regions.a); i++) {
                line_set->regions.a.data[line_set->regions.a.count++] = ParseBoundPoints(node);
            }
        }
    }
    line_set->minT = set->GetFloat("min_change_t", 15.0f);
    line_set->maxT = set->GetFloat("max_change_t", 60.0f);
    DebugPrint("ilresmgr: %d line%s, %d region%s, on (%.1f->%.1f) cycle", line_set->lines.a.count,
                line_set->lines.a.count == 1 ? "" : "s", line_set->regions.a.count, line_set->regions.a.count == 1 ? "" : "s", line_set->minT, line_set->maxT);
    line_set->Reset();
}

extern "C" {

void LoadRacingLines(void) {
    LineSource* center;
    LineSource* racing;
    WaitForResourceSet("ghostcar.res");
    center = new ("clp") CenterSource;
    ValueNode* set = GetLineEventNode()->FindChild("racingline_set");
    if (set) {
        racing = new ("rlp") LineSet(set, center);
    } else {
        racing = new ("rlp") SingleLine(center);
    }
    gRacingLinesPtr = new ("ilresmgr") RacingLines(racing, center);
}

}  // extern "C"

void LineSet::Reset(void) {
    f32 now = gPhysicsTime;
    LineEntry e;
    for (int i = 0; i < ARRAY_COUNT(cars); i++) {
        e = lines.a.data[i % lines.a.count];
        IdealLineRes* l = e.line;
        cars[i].next = now + GetRandomFloatInRange(4, minT, maxT);
        cars[i].line = l;
    }
}

extern "C" {

void FreeRacingLines(void) {
    delete gRacingLinesPtr;
    gRacingLinesPtr = 0;
}

PathSet* GetRacingLines(void) { return gRacingLinesPtr; }

}  // extern "C"
