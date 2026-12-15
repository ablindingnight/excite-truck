// AI obstacles (0x8015EC50-0x8016071C): the computer drivers' list of things to steer around. Upright tubes
// in the track's object groups and the circles in aiobst.val become round obstacles (or one-sided arrows),
// sorted by track segment with a per-segment index; aiobst.val "eraser"s delete what they cover. Each frame
// a driver projects the obstacles ahead into 64 lateral bins and picks the nearest free gap. Names are
// guesses apart from the strings.
// Talks to: aicar (the user), idealline (segments), solgroup and shapes (object shapes).
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/tadds.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/units.h"
#include "game/solgroup.h"
#include "game/idealline.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/vec3_init.h"
#include "game/carbody.h"
#include "game/shapes.h"
#include "game/floatops.h"
#include "game/math_types.h"
#include <math.h>

extern "C" {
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

extern "C" {
ILPos LocateOnRacingLine(IdealFollower* trk, const Vec2* xz);  // idealline: returns the ILPos by value
RaceCarRec* GetRaceCarRec(int id);
void TransformPoint2DToWorld(Vec2* out, const Vec2* local, Frame* frame);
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

DynArray<Obst>* gAiObstacles;   // all obstacles, by segment
DynArray<Obst*>* gAiObstacleIndex;  // per segment: the first obstacle at or after it



extern "C" {

void AssignObstacleSegment(Obst* obstacle, IdealFollower* trk) {
    const ILPos& ts = LocateOnRacingLine(trk, &obstacle->pos);
    obstacle->seg = ts.seg - trk->line->points;
}



int IsVerticalTube(CollShape* shape) {
    return (shape->surface < 1000 && shape->type == 'TUBE') && FAbs(shape->frame->rot.z.y) > 0.9f;
}

int IsCircleNode(ValueNode* node) { return strcasecmp(node->GetName(), "circle") == 0; }

int IsEraserNode(ValueNode* node) { return strcasecmp(node->GetName(), "eraser") == 0; }

int CountCircleNodes(ValueNode* list) {
    int count = 0;
    if (list) {
        ValueNode* node;
        for (int i = 0; (node = list->GetChildAt(i)) != 0; i++) {
            if (IsCircleNode(node)) {
                count++;
            }
        }
    }
    return count;
}

void SpawnObstaclesFromList(ValueNode* list, IdealFollower* trk) {
    if (list) {
        ValueNode* node;
        for (int i = 0; (node = list->GetChildAt(i)) != 0; i++) {
            if (IsCircleNode(node)) {
                Obst* obstacle = gAiObstacles->Add();
                ValPoint position = node->GetPoint("p");
                obstacle->pos.v.x = position.x;
                obstacle->pos.v.y = position.y;
                AssignObstacleSegment(obstacle, trk);
                const char* type = node->GetString("type", "");
                if (strcmp(type, "left_arrow") == 0) {
                    obstacle->type = 1;
                    obstacle->rad = 0.0f;
                } else if (strcmp(type, "right_arrow") == 0) {
                    obstacle->type = 2;
                    obstacle->rad = 0.0f;
                } else {
                    obstacle->type = 0;
                    obstacle->rad = node->GetFloat("rad");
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
        ValueNode* node;
        for (int i = 0; (node = list->GetChildAt(i)) != 0; i++) {
            if (IsEraserNode(node)) {
                erased++;
                EraserPoint point(node, "p");
                f32 radius_sq = node->GetFloat("rad");
                radius_sq *= radius_sq;
                s32 j = 0;
                while (j < gAiObstacles->Size()) {
                    Obst* obstacle = gAiObstacles->At(j);
                    Vec2 d(point.center.x - obstacle->pos.v.x, point.center.y - obstacle->pos.v.y);
                    if (d.v.x * d.v.x + d.v.y * d.v.y < radius_sq) {
                        gAiObstacles->Remove(j);
                    } else {
                        j++;
                    }
                }
            }
        }
    }
    if (erased > 0) {
        DebugPrint("obst: Read %d eraser%s.", erased, (erased == 1 ? "" : "s"));
    }
}

int CountTubeObstacles(SolGroup** groups, int n) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        SolGroup* group = groups[i];
        if (group) {
            for (int j = 0; j < group->count; j++) {
                if (IsVerticalTube(group->items[j]->shape)) {
                    count++;
                }
            }
        }
    }
    return count;
}


void InitObstacleFromTube(Obst* obstacle, const TubeShape* tube) {

    f32 radius = tube->rad;
    Delta axis;
    Vec3 center;
    axis.x = tube->frame->rot.z.x;
    axis.z = tube->frame->rot.z.z;
    f32 projectedSpan = Ft(10.0f) * (f32)sqrt(axis.x * axis.x + axis.z * axis.z);
    obstacle->rad = radius + 0.5f * projectedSpan;
    if (tube->frame->rot.z.y < 0.0f) {
        f32 k = tube->half - Ft(5.0f);
        center.x = tube->frame->pos.x + tube->frame->rot.z.x * k;
        center.y = tube->frame->pos.y + tube->frame->rot.z.y * k;
        center.z = tube->frame->pos.z + tube->frame->rot.z.z * k;
    } else {
        f32 k = -(tube->half - Ft(5.0f));
        center.x = tube->frame->pos.x + tube->frame->rot.z.x * k;
        center.y = tube->frame->pos.y + tube->frame->rot.z.y * k;
        center.z = tube->frame->pos.z + tube->frame->rot.z.z * k;
    }
    obstacle->pos.v.x = center.x;
    obstacle->pos.v.y = center.z;
    obstacle->type = 0;
}

void AddTubeObstacles(SolGroup** groups, int n, IdealFollower* trk) {
    for (int i = 0; i < n; i++) {
        SolGroup* group = groups[i];
        if (group) {
            for (int j = 0; j < group->count; j++) {
                CollShape* shape = group->items[j]->shape;
                if (IsVerticalTube(shape)) {
                    Obst* obstacle = gAiObstacles->Add();
                    InitObstacleFromTube(obstacle, (TubeShape*)shape);
                    AssignObstacleSegment(obstacle, trk);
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
    ValueTable* table = TryLoadValueTable("aiobst.val");
    ValueNode* objs = table ? table->FindChild("objects") : 0;
    int total = CountTubeObstacles(groups, n);
    total += CountCircleNodes(objs);
    if (total > 0) {
        gAiObstacles = new ("ai-obstable") DynArray<Obst>(total);
        AddTubeObstacles(groups, n, trk);
        EraseCoveredObstacles(objs);
        SpawnObstaclesFromList(objs, trk);
        BuildObstacleSegmentIndex(trk);
    }
    if (table) {
        FreeValueTable(table);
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


int FillNarrowObstacleGaps(ObstBin* bins, f32 range) {
    int i;
    int last = -1;
    for (i = 0; i < 64; i++) {
        f32 d = bins[i].dist;
        if (d < range) {
            if (last > 0) {
                f32 half = range / 2.0f;
                if (FAbs(bins[last].dist - d) < half && gObstBinWidth * (f32)(i - last) < kGap) {
                    ObstBin* left_bin = &bins[last];
                    ObstBin* right_bin = &bins[i];
                    for (; last <= i; last++) {
                        bins[last].dist = MinF(left_bin->dist, right_bin->dist);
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

int FindOpenBinRight(ObstBin* bins, int start_bin, f32 range) {
    int r = -1;
    if (bins[start_bin].type != 1) {
        for (int j = start_bin + 1; j < 64; j++) {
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

int FindOpenBinLeft(ObstBin* bins, int start_bin, f32 range) {
    int r = -1;
    if (bins[start_bin].type != 2) {
        for (int j = start_bin - 1; j >= 0; j--) {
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
void CopyFrameAhead(Frame* f, const Frame* m) {
    *f = *m;
    TAddS(&f->origin, &f->origin, &f->basis[2], 3.1f);
}

}  // extern "C"

// The driver's view: forward and right in the ground plane, and where it is.
struct View {
    View(const Frame& f);
    f32 Ahead(const Vec2* p, const Pt& o) const;  // distance of p ahead of o
    f32 Side(const Vec2* p, const Pt& o) const;   // distance of p beside o
    Pt fwd;    // offset 0x0
    Pt right;  // offset 0x8
    Pt at;     // offset 0x10
};

struct Opts {
    void Init(void);
    u8 side;
};

// PROVISIONAL: original circle-bin helper API/input and output ownership is unproven.
static inline void FinishCircleBins(f32 lowerFraction, f32 expandedRight, int& lo, int& hi) {
    lo = Lerp(0.0f, 64.0f, lowerFraction);
    f32 upperFraction = MIN(kFullFraction,
                            (expandedRight - -kWidth / 2.0f) /
                            (kWidth / 2.0f - -kWidth / 2.0f));
    upperFraction = MAX(upperFraction, 0.0f);
    hi = Lerp(0.0f, 64.0f, upperFraction);
}
struct Bins {
    // Marks the bins an obstacle covers with its distance ahead.
    void Add(Obst* obstacle, View* view, u8 side, f32 range) {
        Vec2* position = &obstacle->pos;
        f32 forward_distance = view->Ahead(position, view->at) - obstacle->rad;
        if (forward_distance > 0.0f && forward_distance < range) {
            f32 side_distance = view->Side(position, view->at);
            if (side_distance + obstacle->rad > -kWidth / 2.0f && side_distance - obstacle->rad < kWidth / 2.0f) {
                int lo;
                int hi;
                int k;
                switch (obstacle->type) {
                case 0: {
                    f32 t = (side_distance - obstacle->rad - -kWidth / 2.0f) / (kWidth / 2.0f - -kWidth / 2.0f);
                    CLAMP01(t);
                    FinishCircleBins(t, gObstBinWidth + (side_distance + obstacle->rad), lo, hi);
                    break;
                }
                case 2: {
                    f32 t = (side_distance + gObstBinWidth - -kWidth / 2.0f) / (kWidth / 2.0f - -kWidth / 2.0f);
                    lo = 0;
                    CLAMP01(t);
                    hi = Lerp(0.0f, 64.0f, t);
                    break;
                }
                case 1: {
                    f32 t = (side_distance - -kWidth / 2.0f) / (kWidth / 2.0f - -kWidth / 2.0f);
                    CLAMP01(t);
                    hi = 64;
                    lo = Lerp(0.0f, 64.0f, t);
                    break;
                }
                default:
                    hi = 0;
                    lo = 0;
                    break;
                }
                for (k = lo; k < hi; k++) {
                    if (forward_distance < bins[k].dist) {
                        bins[k].dist = forward_distance;
                        bins[k].type = obstacle->type;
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


// Inline boundary supported by MWCC inline size budget: FindGap=513 (>512), expanded at pass 7.
// Helper-free bodies inline Bins::Add x2, DynArray::At x2/Count, Mtx, Right, Vec2 constructors x4,
// SetXZ, Vec2 assignment, Set x8, Abs x6, MinI and Spot::From: 29 retail call sites lost.
// Eight distinct bodies miss by 921/944/927/930/944/953/936/953 rows (raw words plus call sites).
// Original helper structure and name unconfirmed.
// Locals take stack slots in declaration order (target below dir). found and the actual velocity-input pointer
// are caller-owned workspaces lent by reference; their original ownership remains PROVISIONAL.
// Width / 2 keeps retail's actual width-then-half reference roles.
static inline void FindGap(RaceCarRec* race_car, void* steer, u8 side, int flatten, int seg, int& found, const Vec3*& vel) {
    Frame f;
    Opts opts;
    Bins bins;
    int i;
    CopyFrameAhead(&f, (Frame*)&race_car->mtx);
    f32 curSpeed = race_car->speed;
    const f32 scaledSpeed = 0.6f * curSpeed;
    f32 range = MAX(20.0f, scaledSpeed);
    opts.side = side;
    Obst* obstacle = gAiObstacleIndex->a.data[seg];
    vel = &race_car->vel;
    opts.Init();
    found = 0;
    for (i = 0; i < 64; i++) {
        bins.bins[i].dist = range;
        bins.bins[i].type = 0;
    }
    {
        View v(f);
        for (i = 0; i < 50; i++) {
            bins.Add(obstacle, &v, opts.side, range);
            obstacle++;
            if (obstacle > gAiObstacles->At(gAiObstacles->Count() - 1)) {
                obstacle = gAiObstacles->At(0);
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
        int center_bin;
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
            center_bin = mid + 32;
            if (bins.bins[mid + 32].dist < range) {
                int right_bin = FindOpenBinRight(bins.bins, center_bin, range);
                int left_bin = FindOpenBinLeft(bins.bins, center_bin, range);
                if (right_bin >= 0 && (left_bin < 0 || Abs(right_bin - center_bin) < Abs(left_bin - center_bin))) {
                    target.Set(1.875f + (gObstBinWidth * (f32)right_bin - kWidth / 2.0f), bins.bins[right_bin - 1].dist);
                    dir.Set(1.875f, 0.0f);
                    found = 1;
                } else if (left_bin >= 0 && (right_bin < 0 || Abs(right_bin - center_bin) > Abs(left_bin - center_bin))) {
                    target.Set(gObstBinWidth * (f32)left_bin - kWidth / 2.0f - 1.875f, bins.bins[left_bin + 1].dist);
                    dir.Set(-1.875f, 0.0f);
                    found = 1;
                }
            } else {
                int left = 32 - Abs(mid);
                int n = MinI(left, gObstBinsPerCar / 2 + Abs(mid) + 1);
                int k;
                for (k = 1; k < n; k++) {
                    if (bins.bins[center_bin + k].dist < range) {
                        target.Set(gObstBinWidth * (f32)(center_bin + k - 1) - kWidth / 2.0f - 1.875f,
                                   bins.bins[center_bin + k].dist);
                        dir.Set(-1.875f, 0.0f);
                        found = 1;
                        break;
                    }
                    if (bins.bins[center_bin - k].dist < range) {
                        target.Set(1.875f + (gObstBinWidth * (f32)(center_bin - k + 1) - kWidth / 2.0f),
                                   bins.bins[center_bin - k].dist);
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
int FindAIObstacleGap(RaceCarRec* race_car, void* steer, u8 side, int flatten) {
    int found = 0;
    const Vec3* vel;
    if (gAiObstacleIndex) {
        IdealFollower* trk = GetTrack(race_car);
        int seg = trk->il.seg - trk->line->points;
        FindGap(race_car, steer, side, flatten, seg, found, vel);
    }
    return found;
}

}  // extern "C"

inline f32 View::Ahead(const Vec2* p, const Pt& o) const {
    Delta d;
    d.x = p->v.x - o.x;
    d.z = p->v.y - o.y;
    f32 fx = fwd.x;
    f32 fy = fwd.y;
    return fx * d.x + fy * d.z;
}

inline f32 View::Side(const Vec2* p, const Pt& o) const {
    Delta d;
    d.x = p->v.x - o.x;
    d.z = p->v.y - o.y;
    f32 sx = fwd.y;
    f32 sz = -fwd.x;
    return sx * d.x + sz * d.z;
}

inline View::View(const Frame& f) {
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

inline void Opts::Init(void) {}
