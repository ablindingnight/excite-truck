// Racing line resource manager (0x801561E8-0x80157278): loads the event's centre line ("<line_basename>track.ild")
// and either a single ghost line or a "racingline_set" of lines with per-car switching between them, inside
// "legal_transition_regions", every min_change_t..max_change_t seconds. Names are guesses apart from the strings.
#include "game/common.h"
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

ModuleTag lbl_8055E270;
UnkStaticFFFF lbl_8055E278;

struct IdealLineRes;
struct Region;

extern "C" {
char* strrchr(const char* s, int c);
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
void DebugPrint(const char* fmt, ...);                      // debug print
void GamePanic(const char* fmt, ...);                      // fatal: print, then exit() -> PPCHalt (never returns)
void WaitForResourceSet(const char* res);
const char* GetWorldRaceSetup(void);  // track name
IdealLineRes* LoadIdealLineResource(const char* name);
void FreeIdealLineResources(IdealLineRes** pr);
void fn_80138BA0(IdealLineRes* a, IdealLineRes* b);
Region* ParseBoundPoints(ValueNode* n);
int IsPointInBound(Region* r, f32 x, f32 z);
void MemFreeType1(Region* r);
int RandomIntInRange(int seed, int lo, int hi);  // random int
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
RaceCarRec* GetRaceCarRec(int id);
f32 CalculateFrameTime(void);
int GetRacerCount(void);
DeityCar* GetDeityCar(int i);
V2* FindClosestIdealPoint(V2* p, int a, IdealLineRes* line);  // closest point on a line
}

void* operator new(size_t size, const char* tag);

extern f32 gPhysicsTime;  // race clock


static inline void StrCatN(char* d, int n, const char* s) {
    char* p = d;
    int k = n;
    while (*p != 0) {
        k--;
        p++;
    }
    if (k > 0) {
        const char* q = s;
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

void RemoveFileExtension(char* s) {
    char* p = strrchr(s, '.');
    if (p) {
        *p = 0;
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

static inline int RightSide(DeityCar* r) {
    if (r->State()->grid.lane > 0.0f) {
        return 1;
    }
    return 0;
}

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
static inline void InitCenter(CenterSource* c);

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
static inline void InitSingle(SingleLine* s, LineSource* center);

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
static inline void InitSet(LineSet* s, ValueNode* set, LineSource* center);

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
    /* Helper name unproven */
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
        return CalculateFrameTime() > 0.0f ? cars[0].line : cars[car].line;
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
            V2 d;
            f32 dd;
            d.y = p.y - q->y;
            d.x = p.x - q->x;
            dd = d.x * d.x + d.y * d.y;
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

    int InRegion(RaceCarRec* rc) {
        int i;
        for (i = 0; i < regions.a.count; i++) {
            f32 x = rc->mtx.pos.x;
            f32 z = rc->mtx.pos.z;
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
    RacingLines(LineSource* r, LineSource* c) {
        center = c;
        racing = r;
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
        fn_80138BA0(r, center->GetLine(0));
    }
    return r;
}

}  // extern "C"

static inline void InitCenter(CenterSource* c) {
    char buf[0x40];
    c->line = LoadIdealLineResource(BuildTrackFilename(buf, sizeof(buf)));
    if (!c->line) {
        GamePanic("ilresmgr: Can't load \"%s\"", buf);
    }
}

static inline void InitSingle(SingleLine* s, LineSource* center) {
    ValueNode* v = GetLineEventNode();
    s->line = LoadRacingLine(v->GetString("ghostline_basename", v->GetString("line_basename", "")), center);
}

static inline void InitSet(LineSet* s, ValueNode* set, LineSource* center) {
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
        if (!name || RefFull(&s->lines.a)) {
            break;
        }
        e = RefAdd(&s->lines.a);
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
    if (s->lines.a.count == 0) {
        GamePanic("ilresmgr: I expected at least \"line1\" in the racing line set");
    }
    {
        ValueNode* regs = set->FindChild("legal_transition_regions");
        if (regs) {
            ValueNode* r;
            for (i = 0; (r = regs->GetChildAt(i)) != 0 && !RefFull(&s->regions.a); i++) {
                s->regions.a.data[s->regions.a.count++] = ParseBoundPoints(r);
            }
        }
    }
    s->minT = set->GetFloat("min_change_t", 15.0f);
    s->maxT = set->GetFloat("max_change_t", 60.0f);
    DebugPrint("ilresmgr: %d line%s, %d region%s, on (%.1f->%.1f) cycle", s->lines.a.count,
                s->lines.a.count == 1 ? "" : "s", s->regions.a.count, s->regions.a.count == 1 ? "" : "s", s->minT, s->maxT);
    s->Reset();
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

void fn_801569FC(void) {
    delete gRacingLinesPtr;
    gRacingLinesPtr = 0;
}

PathSet* GetRacingLines(void) { return gRacingLinesPtr; }

}  // extern "C"
