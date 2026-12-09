// AI obstacles (0x8015EC50-0x8016071C): the computer drivers' list of things to steer around. Upright tubes
// in the track's object groups and the circles in aiobst.val become round obstacles (or one-sided arrows),
// sorted by track segment with a per-segment index; aiobst.val "eraser"s delete what they cover. Each frame
// a driver projects the obstacles ahead into 64 lateral bins and picks the nearest free gap. Names are
// guesses apart from the strings.
#include "game/common.h"
#include "game/units.h"
#include "game/solgroup.h"
#include "game/idealline.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/vec3_init.h"
#include "game/carbody.h"
#include "game/math_types.h"

extern "C" {
int strcmp(const char* a, const char* b);
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
double sqrt(double x);
f32 PSVECDotProduct(const void* a, const void* b);
void SortArray(void* base, int num, int size, int (*cmp)(const void*, const void*));  // qsort
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

#define CLAMP01(x) ((x) = MIN(kFullFraction, (x)), (x) = MAX((x), 0.0f))
#define LERP(a, b, t) ((a) + (t) * ((b) - (a)))

struct Pt {
    f32 x;
    f32 y;
};

struct Vec2 {
    Vec2(void) {}
    Vec2(f32 a, f32 b) {
        v.x = a;
        v.y = b;
    }
    void Set(f32 a, f32 b) {
        v.x = a;
        v.y = b;
    }
    void SetXZ(const Vec3& p) {
        v.x = p.x;
        v.y = p.z;
    }
    Pt v;
};

// A difference of two points (kept in memory, like the original's temporaries).
struct Delta {
    f32 x;
    f32 z;
};


struct Frame {
    Vec3* Right(void) { return &basis[0]; }
    Vec3 basis[3];  // offset 0x0
    Vec3 origin;    // offset 0x24
};


class TrackPosOwner {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual IdealFollower* GetTrack(void);  // 0x18
};

// The racer's frame accessor (carbody.h's RaceCarRec; retail keeps its weak copy here).
inline RMtx* RaceCarRec::Mtx(void) { return &mtx; }

// An object placed on the track (a group member's model instance).
struct TrackObj {
    u8 pad0[0xC];
    Frame* mtx;  // offset 0xC
    u8 pad10[0x18 - 0x10];
    u32 tag;  // offset 0x18
    u8 pad1C[0x20 - 0x1C];
    s32 id;    // offset 0x20
    f32 rad;   // offset 0x24
    f32 half;  // offset 0x28
};

extern "C" {
IdealFollower* GetUtilCenterline(void);
ILPos fn_80136594(IdealFollower* trk, const Vec2* xz);  // idealline: returns the ILPos by value
int GetPhysPlayerCount(void);
int GetPlayerCarIndex(int view);
RaceCarRec* GetRaceCarRec(int id);
void TransformPoint2DToWorld(Vec2* out, const Vec2* local, Frame* f);
}

void SetV2(V2& d, const V2& s);

template <class T>
struct DynArray {
    DynArray(int n, const char* tag = "dsa_buf") : a(new (tag) T[n], n) { alloc = a.data; }
    ~DynArray(void) { delete[] alloc; }
    T* Add(void) { return &a.data[a.count++]; }
    void Push(T v) {
        T* p = &a.data[a.count++];
        *p = v;
    }
    int Count(void) { return a.count; }
    // const reader: it forces count to be read again at each use. The name is ours.
    int Size(void) const { return a.count; }
    T* At(int i) { return &a.data[i]; }
    void Remove(int k) {
        if (k >= 0 && k < a.count) {
            int last = a.count - 1;
            if (k != last) {
                a.data[k] = a.data[last];
            }
            a.count--;
        }
    }
    ArrayRef<T> a;  // offset 0x0
    T* alloc;       // offset 0xC
};

struct Obst {
    u16 seg;   // offset 0x0
    s16 type;  // offset 0x2 (0 circle, 1 left arrow, 2 right arrow)
    Vec2 pos;  // offset 0x4
    f32 rad;   // offset 0xC
};

ModuleTag lbl_8055E290;
u32 lbl_8055E298 = ARGB(0xFF, 0xFF, 0, 0);
DynArray<Obst>* gAiObstacles;   // all obstacles, by segment
DynArray<Obst*>* gAiObstacleIndex;  // per segment: the first obstacle at or after it


static inline const char* Plural(int n) { return n == 1 ? "" : "s"; }

extern "C" {

void AssignObstacleSegment(Obst* o, IdealFollower* trk) {
    const ILPos& ts = fn_80136594(trk, &o->pos);
    o->seg = ts.seg - trk->line->points;
}

static inline int IsTube(TrackObj* o) { return o->id < 1000 && o->tag == 'TUBE'; }

static inline f32 AbsF(f32 v) { return (f32)__fabs(v); }

int IsVerticalTube(TrackObj* o) {
    return IsTube(o) && AbsF(o->mtx->basis[2].y) > 0.9f;
}

int IsCircleNode(ValueNode* n) { return strcasecmp(n->GetName(), "circle") == 0; }

int IsEraserNode(ValueNode* n) { return strcasecmp(n->GetName(), "eraser") == 0; }

int CountCircleNodes(ValueNode* list) {
    int count = 0;
    if (list) {
        ValueNode* n;
        for (int i = 0; (n = list->GetChildAt(i)) != 0; i++) {
            if (IsCircleNode(n)) {
                count++;
            }
        }
    }
    return count;
}

void SpawnObstaclesFromList(ValueNode* list, IdealFollower* trk) {
    if (list) {
        ValueNode* n;
        for (int i = 0; (n = list->GetChildAt(i)) != 0; i++) {
            if (IsCircleNode(n)) {
                Obst* o = gAiObstacles->Add();
                ValPoint p = n->GetPoint("p");
                o->pos.v.x = p.x;
                o->pos.v.y = p.y;
                AssignObstacleSegment(o, trk);
                const char* type = n->GetString("type", "");
                if (strcmp(type, "left_arrow") == 0) {
                    o->type = 1;
                    o->rad = 0.0f;
                } else if (strcmp(type, "right_arrow") == 0) {
                    o->type = 2;
                    o->rad = 0.0f;
                } else {
                    o->type = 0;
                    o->rad = n->GetFloat("rad");
                }
            }
        }
    }
}

/* Helper name unproven */
struct EraserPoint {
    ValPoint value;
    ValPoint center;
    EraserPoint(ValueNode* n, const char* name) : value(n->GetPoint(name)), center(value) {}
};

void EraseCoveredObstacles(ValueNode* list) {
    int erased = 0;
    if (list) {
        ValueNode* n;
        for (int i = 0; (n = list->GetChildAt(i)) != 0; i++) {
            if (IsEraserNode(n)) {
                erased++;
                EraserPoint point(n, "p");
                f32 r2 = n->GetFloat("rad");
                r2 *= r2;
                s32 j = 0;
                while (j < gAiObstacles->Size()) {
                    Obst* o = gAiObstacles->At(j);
                    Vec2 d(point.center.x - o->pos.v.x, point.center.y - o->pos.v.y);
                    if (d.v.x * d.v.x + d.v.y * d.v.y < r2) {
                        gAiObstacles->Remove(j);
                    } else {
                        j++;
                    }
                }
            }
        }
    }
    if (erased > 0) {
        DebugPrint("obst: Read %d eraser%s.", erased, Plural(erased));
    }
}

int CountTubeObstacles(SolGroup** groups, int n) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        SolGroup* g = groups[i];
        if (g) {
            for (int j = 0; j < g->count; j++) {
                if (IsVerticalTube((TrackObj*)g->items[j]->shape)) {
                    count++;
                }
            }
        }
    }
    return count;
}

extern const f32 kObstacleSpan = Ft(10.0f);

void InitObstacleFromTube(Obst* o, const TrackObj* t) {
    const f32& span = kObstacleSpan;
    f32 r = t->rad;
    Delta axis;
    Vec3 c;
    axis.x = t->mtx->basis[2].x;
    axis.z = t->mtx->basis[2].z;
    o->rad = r + 0.5f * (span * (f32)sqrt(axis.x * axis.x + axis.z * axis.z));
    if (t->mtx->basis[2].y < 0.0f) {
        f32 k = t->half - Ft(5.0f);
        c.x = t->mtx->origin.x + t->mtx->basis[2].x * k;
        c.y = t->mtx->origin.y + t->mtx->basis[2].y * k;
        c.z = t->mtx->origin.z + t->mtx->basis[2].z * k;
    } else {
        f32 k = -(t->half - Ft(5.0f));
        c.x = t->mtx->origin.x + t->mtx->basis[2].x * k;
        c.y = t->mtx->origin.y + t->mtx->basis[2].y * k;
        c.z = t->mtx->origin.z + t->mtx->basis[2].z * k;
    }
    o->pos.v.x = c.x;
    o->pos.v.y = c.z;
    o->type = 0;
}

void AddTubeObstacles(SolGroup** groups, int n, IdealFollower* trk) {
    for (int i = 0; i < n; i++) {
        SolGroup* g = groups[i];
        if (g) {
            for (int j = 0; j < g->count; j++) {
                TrackObj* t = (TrackObj*)g->items[j]->shape;
                if (IsVerticalTube(t)) {
                    Obst* o = gAiObstacles->Add();
                    InitObstacleFromTube(o, t);
                    AssignObstacleSegment(o, trk);
                }
            }
        }
    }
}

int CompareObstaclesBySegment(const void* a, const void* b) { return ((const Obst*)a)->seg - ((const Obst*)b)->seg; }

void BuildObstacleSegmentIndex(IdealFollower* trk) {
    if (gAiObstacles->Size() > 0) {
        SortArray(gAiObstacles->a.data, gAiObstacles->a.count, sizeof(Obst), CompareObstaclesBySegment);
        int nseg = trk->line->Count();
        gAiObstacleIndex = new ("ai-obsindex") DynArray<Obst*>(nseg);
        int j = 0;
        for (int s = 0; s < nseg; s++) {
            while (j < gAiObstacles->Size() - 1 && gAiObstacles->a.data[j].seg < s) {
                j++;
            }
            if (j == gAiObstacles->Size() - 1 && gAiObstacles->a.data[j].seg < s) {
                gAiObstacleIndex->Push(gAiObstacles->a.data);
            } else {
                gAiObstacleIndex->Push(&gAiObstacles->a.data[j]);
            }
        }
    }
}

void fn_8015F554(void) {}

}  // extern "C"

template <class T>
void Free(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

extern "C" {

void FreeAiObstacles(void) {
    Free(gAiObstacleIndex);
    Free(gAiObstacles);
}

void InitAiObstacles(SolGroup** groups, int n) {
    IdealFollower* trk = GetUtilCenterline();
    ValueTable* vt = TryLoadValueTable("aiobst.val");
    ValueNode* objs = vt ? vt->FindChild("objects") : 0;
    int total = CountTubeObstacles(groups, n);
    total += CountCircleNodes(objs);
    if (total > 0) {
        gAiObstacles = new ("ai-obstable") DynArray<Obst>(total);
        AddTubeObstacles(groups, n, trk);
        EraseCoveredObstacles(objs);
        SpawnObstaclesFromList(objs, trk);
        BuildObstacleSegmentIndex(trk);
    }
    if (vt) {
        FreeValueTable(vt);
    }
}

extern const f32 kBinQuarter = 0.25f;
const f32 kFullFraction = 1;

// The lateral bin (-n/2..n/2) that the car's velocity points at.
int GetLateralVelocityBin(int n, const Vec3* vel, const Vec3* right) {
    const f32& quarter = kBinQuarter;
    f32 half = n * quarter;
    f32 t = (PSVECDotProduct(vel, right) - -Mph(30.0f)) / Mph(60.0f);
    CLAMP01(t);
    return LERP(-half, half, t);
}

}  // extern "C"


const f32 kWidth = 18;  // the lane width the bins cover; a whole number, so MWCC computes the next two at startup
extern const f32 kBin;
const f32 gObstBinWidth = kWidth * kBin;
const f32 kGap = 3.2889998f;  // the gap a car fits through
s32 gObstBinsPerCar = (s32)(64.0f * (kGap / kWidth)) + 1;  // bins a car needs
extern const f32 kBin = 0.015625f;


struct ObstBin {
    f32 dist;  // offset 0x0
    s32 type;  // offset 0x4
};

extern "C" {

static inline f32 MinF(f32 a, f32 b) { return a < b ? a : b; }

int FillNarrowObstacleGaps(ObstBin* bins, f32 range) {
    int i;
    int last = -1;
    for (i = 0; i < 64; i++) {
        f32 d = bins[i].dist;
        if (d < range) {
            if (last > 0) {
                f32 half = range / 2.0f;
                if (AbsF(bins[last].dist - d) < half && gObstBinWidth * (f32)(i - last) < kGap) {
                    ObstBin* a = &bins[last];
                    ObstBin* b = &bins[i];
                    for (; last <= i; last++) {
                        bins[last].dist = MinF(a->dist, b->dist);
                    }
                }
            }
            last = i;
        }
    }
    return last >= 0;
}

f32 fn_8015F92C(ObstBin* bins, f32 x) {
    const int n = gObstBinsPerCar / 2 + 1;
    f32 m = x;
    for (int i = 0; i < n; i++) {
        m = MIN(m, bins[32 + i].dist);
        m = MIN(m, bins[32 - i].dist);
    }
    for (int i = 0; i < 64; i++) {
        bins[i].dist = bins[i].dist + 1.5f * (bins[i].dist - m);
    }
    return m;
}

int fn_8015FA44(ObstBin* bins, int i, f32 range) {
    int r = -1;
    if (bins[i].type != 1) {
        for (int j = i + 1; j < 64; j++) {
            if (bins[j].dist > range) {
                r = j;
                break;
            }
            if (bins[j].type == 1) {
                break;
            }
            if (bins[j].type == 2) {
                r = j;
            }
        }
    }
    return r;
}

int FindOpenBinLeft(ObstBin* bins, int i, f32 range) {
    int r = -1;
    if (bins[i].type != 2) {
        for (int j = i - 1; j >= 0; j--) {
            if (bins[j].dist > range) {
                r = j;
                break;
            }
            if (bins[j].type == 2) {
                break;
            }
            if (bins[j].type == 1) {
                r = j;
            }
        }
    }
    return r;
}

// The car's frame pushed 3.1 forward.
template <class O, class A, class D> static inline void AddScaledK(O* o, const A* a, const D* d, f32 s) { o->x = a->x + d->x * s; o->y = a->y + d->y * s; o->z = a->z + d->z * s; }  /* Helper name unproven */
void CopyFrameAhead(Frame* f, const Frame* m) {
    *f = *m;
    AddScaledK(&f->origin, &f->origin, &f->basis[2], 3.1f);
}

}  // extern "C"

// The driver's view: forward and right in the ground plane, and where it is.
struct View {
    View(const Frame& f) {
        f32 len;
        f32 inv;
        fwd.x = f.basis[2].x;
        fwd.y = f.basis[2].z;
        len = sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
        inv = kFullFraction / MAX(0.01f, len);
        fwd.x *= inv;
        fwd.y *= inv;
        at.x = f.origin.x;
        at.y = f.origin.z;
        right.x = fwd.y;
        right.y = -fwd.x;
    }
    Pt fwd;    // offset 0x0
    Pt right;  // offset 0x8
    Pt at;     // offset 0x10
};

// Distance of p ahead of / beside the view origin o. Non-inline function templates: MWCC never expands those and
// emits their instances right after the first user in first-use order (FACTS 2026-11-17 11:35), which is
// the order in retail (Add, Ahead, Side). Helper names unproven.
template <class V, class P, class O> f32 Ahead(const V* v, const P* p, const O* o) {
    Delta d;
    d.x = p->v.x - o->x;
    d.z = p->v.y - o->y;
    f32 fx = v->fwd.x;
    f32 fy = v->fwd.y;
    return fx * d.x + fy * d.z;
}
template <class V, class P, class O> f32 Side(const V* v, const P* p, const O* o) {
    Delta d;
    d.x = p->v.x - o->x;
    d.z = p->v.y - o->y;
    f32 sx = v->fwd.y;
    f32 sz = -v->fwd.x;
    return sx * d.x + sz * d.z;
}

struct Opts {
    void Init(void) {}
    u8 side;
};

/* Helper name unproven: the bin lerp as an inline function. Its literal arguments are not simplified (0 + t * 64,
   the 64 folded late into a literal at the end of .sdata2), unlike the LERP macro. */
static inline f32 BinLerpA(f32 a, f32 b, f32 t) { return a + t * (b - a); }
// PROVISIONAL: original circle-bin helper API/input and output ownership is unproven.
static inline void FinishCircleBins(f32 lowerFraction, f32 expandedRight, int& lo, int& hi) {
    lo = BinLerpA(0.0f, 64.0f, lowerFraction);
    f32 upperFraction = MIN(kFullFraction,
                            (expandedRight - -kWidth / 2.0f) /
                            (kWidth / 2.0f - -kWidth / 2.0f));
    upperFraction = MAX(upperFraction, 0.0f);
    hi = BinLerpA(0.0f, 64.0f, upperFraction);
}
struct Bins {
    // Marks the bins an obstacle covers with its distance ahead.
    void Add(Obst* o, View* v, u8 side, f32 range) {
        Vec2* p = &o->pos;
        f32 d = Ahead(v, p, &v->at) - o->rad;
        if (d > 0.0f && d < range) {
            f32 s = Side(v, p, &v->at);
            if (s + o->rad > -kWidth / 2.0f && s - o->rad < kWidth / 2.0f) {
                int lo;
                int hi;
                int k;
                switch (o->type) {
                case 0: {
                    f32 t = (s - o->rad - -kWidth / 2.0f) / (kWidth / 2.0f - -kWidth / 2.0f);
                    CLAMP01(t);
                    FinishCircleBins(t, gObstBinWidth + (s + o->rad), lo, hi);
                    break;
                }
                case 2: {
                    f32 t = (s + gObstBinWidth - -kWidth / 2.0f) / (kWidth / 2.0f - -kWidth / 2.0f);
                    lo = 0;
                    CLAMP01(t);
                    hi = BinLerpA(0.0f, 64.0f, t);
                    break;
                }
                case 1: {
                    f32 t = (s - -kWidth / 2.0f) / (kWidth / 2.0f - -kWidth / 2.0f);
                    CLAMP01(t);
                    hi = 64;
                    lo = BinLerpA(0.0f, 64.0f, t);
                    break;
                }
                default:
                    hi = 0;
                    lo = 0;
                    break;
                }
                for (k = lo; k < hi; k++) {
                    if (d < bins[k].dist) {
                        bins[k].dist = d;
                        bins[k].type = o->type;
                    }
                }
            }
        }
    }
    ObstBin bins[64];
};

// Spot: game/spot.h. Its From is defined here (retail's one copy, called by aiobst, ball and boostman).
inline void Spot::From(const Vec2& v) {
    x = v.v.x;
    y = 0.0f;
    z = v.v.y;
}

inline int Abs(int x) { return x < 0 ? -x : x; }
inline int MinI(int a, int b) { return b < a ? b : a; }
inline IdealFollower* GetTrack(RaceCarRec* rc) { return ((TrackPosOwner*)rc->src)->GetTrack(); }

extern "C" {

}  // extern "C"

// The gap search itself. Its body is over the 512-unit nested-inline budget (FACTS 2026-11-17 11:16), so every
// helper in it stays a call to a weak copy emitted after FindAIObstacleGap in reverse first-use order, and its locals
// take stack slots in declaration order (target below dir). found is a local of the function itself, lent by
// reference. The actual velocity-input pointer is also caller-owned workspace; original ownership of both
// workspaces and the helper name remain PROVISIONAL. Width / 2 keeps retail's actual width-then-half reference roles.
static inline void FindGap(RaceCarRec* rc, void* steer, u8 side, int flatten, int seg, int& found, const Vec3*& vel) {
    Frame f;
    Opts opts;
    Bins bins;
    int i;
    CopyFrameAhead(&f, (Frame*)&rc->mtx);
    f32 curSpeed = rc->speed;
    const f32 scaledSpeed = 0.6f * curSpeed;
    f32 range = MAX(20.0f, scaledSpeed);
    opts.side = side;
    Obst* o = gAiObstacleIndex->a.data[seg];
    vel = (Vec3*)&rc->vel;
    opts.Init();
    found = 0;
    for (i = 0; i < 64; i++) {
        bins.bins[i].dist = range;
        bins.bins[i].type = 0;
    }
    {
        View v(f);
        for (i = 0; i < 50; i++) {
            bins.Add(o, &v, opts.side, range);
            o++;
            if (o > gAiObstacles->At(gAiObstacles->Count() - 1)) {
                o = gAiObstacles->At(0);
            }
        }
        for (i = 0; i < GetPhysPlayerCount(); i++) {
            const Vec3& p = (const Vec3&)GetRaceCarRec(GetPlayerCarIndex(i))->Mtx()->pos;
            Vec2 xz;
            xz.SetXZ(p);
            Obst car = {};
            car.pos = xz;
            car.rad = 2.0f;
            bins.Add(&car, &v, opts.side, range);
        }
    }
    int any = FillNarrowObstacleGaps(bins.bins, range);
    f32 nearest = fn_8015F92C(bins.bins, range);
    if (any) {
        int c;
        int mid;
        if (flatten) {
            for (int j = 0; j < 64; j++) {
                bins.bins[j].dist = bins.bins[j].dist >= range ? nearest : range;
            }
        }
        {
            Vec2 target(0.0f, 0.0f);
            Vec2 dir(0.0f, 0.0f);
            mid = GetLateralVelocityBin(64, vel, f.Right());
            c = mid + 32;
            if (bins.bins[mid + 32].dist < range) {
                int r = fn_8015FA44(bins.bins, c, range);
                int l = FindOpenBinLeft(bins.bins, c, range);
                if (r >= 0 && (l < 0 || Abs(r - c) < Abs(l - c))) {
                    target.Set(1.875f + (gObstBinWidth * (f32)r - kWidth / 2.0f), bins.bins[r - 1].dist);
                    dir.Set(1.875f, 0.0f);
                    found = 1;
                } else if (l >= 0 && (r < 0 || Abs(r - c) > Abs(l - c))) {
                    target.Set(gObstBinWidth * (f32)l - kWidth / 2.0f - 1.875f, bins.bins[l + 1].dist);
                    dir.Set(-1.875f, 0.0f);
                    found = 1;
                }
            } else {
                int left = 32 - Abs(mid);
                int n = MinI(left, gObstBinsPerCar / 2 + Abs(mid) + 1);
                int k;
                for (k = 1; k < n; k++) {
                    if (bins.bins[c + k].dist < range) {
                        target.Set(gObstBinWidth * (f32)(c + k - 1) - kWidth / 2.0f - 1.875f,
                                   bins.bins[c + k].dist);
                        dir.Set(-1.875f, 0.0f);
                        found = 1;
                        break;
                    }
                    if (bins.bins[c - k].dist < range) {
                        target.Set(1.875f + (gObstBinWidth * (f32)(c - k + 1) - kWidth / 2.0f),
                                   bins.bins[c - k].dist);
                        dir.Set(1.875f, 0.0f);
                        found = 1;
                        break;
                    }
                }
            }
            if (found) {
                Vec2 w;
                TransformPoint2DToWorld(&w, &target, &f);
                if (steer) {
                    SetV2(*(V2*)steer, (const V2&)w);
                }
                Vec3Storage spot;
                ((Spot*)&spot)->From(w);
            }
        }
    }
}

extern "C" {

// Picks a gap for the car to steer into; returns whether it had to.
int FindAIObstacleGap(RaceCarRec* rc, void* steer, u8 side, int flatten) {
    int found = 0;
    const Vec3* vel;
    if (gAiObstacleIndex) {
        IdealFollower* trk = GetTrack(rc);
        int seg = trk->il.seg - trk->line->points;
        FindGap(rc, steer, side, flatten, seg, found, vel);
    }
    return found;
}

}  // extern "C"
