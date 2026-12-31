// AI obstacles: the fixed things AI drivers steer around. Built once per world (physcol, at physics init; Retry,
// Restart and replays keep it): every upright solid tube (IsVerticalTube: within 26 degrees of vertical) of track.sol,
// the placed objects and trees, less those in an aiobst.val "eraser" (Finland, Mexico Opt1 and Opt2), plus its
// "circle"s (103 in 7 track sets; none for Kenya). Each is a ground spot and a radius, sorted by centre-line segment.
// Nothing removes one: a felled tree (treehit: its solid off, model sunk) stays an obstacle until FreeAIRaceData at the
// world's end. Every mode; only AI drivers read it: computer trucks, and humans' trucks under their AI half (playcar).
// The search (aicar's SteerAIAroundObstacles, each AI update: odd physics frames, awake, not stuck, over 10 mph): from
// 3.1 m ahead, the 50 obstacles from the truck's segment on (its deity follower: the same centre line) and each human's
// truck (2 m round) mark 64 bins across 18 m with their distance, if 0 to range ahead (max(20 m, 0.6 s at its speed)).
// Open: clear, or far past the nearest obstacle in the middle 13 bins (with those clear, none is). "Ahead": the middle
// bin shifted by sideways speed (30 mph = 16 bins). Blocked ahead: about 2 m into the nearer open side; no turn on a
// tie or with none open (as when 13+ mph sideways shifts ahead out of a clear middle). Clear ahead: about 2 m off the
// first blocked bin within 6 bins plus the shift, right first; none, no turn. Orbit's suicide flag (far ahead of its
// rubber-band place) swaps blocked and open: it turns only when blocked ahead, away from the first open bin. Unused:
// arrows (no aiobst.val "type"), Opts side, View::right, the target Spot.
// Talks to: aicar (the user), physcol (builds it), aidriver (frees it), idealline (segments), solgroup and shapes.
#include "game/aicar.h"
#include "game/mem.h"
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
#include "game/deity.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/rvec.h"
#include "game/carbody.h"
#include "game/shapes.h"
#include "game/floatops.h"
#include "game/math_types.h"
#include "game/safedelete.h"
#include <math.h>
#include "game/v2ops.h"
#include "game/sortwrap.h"
#include "game/aiobst.h"
#include <revolution/MTX/vec.h>

// Returns the racer's transform matrix (CarBody declared in carbody.h).
inline ValMatrix* CarBody::Mtx(void) { return &mtx; }

struct Obst {
    // Centre-line segment (the util centre line), counted from the line's first point; the obstacles are sorted by it.
    u16 seg;   // offset 0x0
    s16 type;  // offset 0x2 (0 circle, 1 left arrow, 2 right arrow)
    // Obstacle position on the ground: world x in pos.x, world z in pos.y.
    V2C pos;  // offset 0x4
    // Radius of a round obstacle; an arrow obstacle would get 0, but US data has no arrows.
    f32 rad;   // offset 0xC
};

DynamicSimpleArray<Obst>* gAiObstacles;   // all obstacles, by segment
DynamicSimpleArray<Obst*>* gAiObstacleIndex;  // per segment: the first obstacle at or after it

// Locates the obstacle on trk's line (the centre line) and stores its segment index from the line's first point.
void AssignObstacleSegment(Obst* obstacle, IdealFollower* trk) {
    ILPos ts = LocateOnRacingLine(trk, &obstacle->pos);
    obstacle->seg = ts.seg - trk->line->points;
}

// Tests for a solid tube (surface below 1000; 1000 and up are trigger-only, like the 1003 tree-run tube) whose
// local Z axis has an absolute Y component above 0.9.
int IsVerticalTube(CollShape* shape) {
    return (shape->surface < 1000 && shape->type == 'TUBE') && FAbs(shape->frame->rot.z.y) > 0.9f;
}

// Matches circle names without regard to case so allocation and spawning count the same obstacles.
int IsCircleNode(ValueNode* node) { return strcasecmp(node->GetName(), "circle") == 0; }

// Identifies eraser regions that can remove tube obstacles before the listed circles are added.
int IsEraserNode(ValueNode* node) { return strcasecmp(node->GetName(), "eraser") == 0; }

// Counts list's "circle" children (0 when list is NULL); InitAiObstacles sizes gAiObstacles with this plus the tubes.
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

// Adds an obstacle for each "circle" in list (aiobst.val's "objects") at its "p": a left or right arrow by its
// "type", else a circle of radius "rad" (US data: 103 circles, radius 3-190 m; no "type").
void SpawnObstaclesFromList(ValueNode* list, IdealFollower* trk) {
    if (list) {
        ValueNode* node;
        for (int i = 0; (node = list->GetChildAt(i)) != 0; i++) {
            if (IsCircleNode(node)) {
                Obst* obstacle = gAiObstacles->Add();
                ValPoint position = node->GetPoint("p");
                obstacle->pos.x = position.x;
                obstacle->pos.y = position.y;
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

// Removes the obstacles within each "eraser"'s "rad" of its "p" in list. InitAiObstacles runs it after adding the
// tube obstacles and before the circles, so it erases tubes only. US data has 3: radius 10 m (Finland), 1 m (Mexico
// Opt1, Opt2).
void EraseCoveredObstacles(ValueNode* list) {
    int numErasers = 0;
    if (list) {
        ValueNode* node;
        for (int i = 0; (node = list->GetChildAt(i)) != 0; i++) {
            if (IsEraserNode(node)) {
                numErasers++;
                V2C center = node->GetPoint("p");
                f32 radius_sq = node->GetFloat("rad");
                radius_sq *= radius_sq;
                s32 j = 0;
                while (j < gAiObstacles->Count()) {
                    Obst* obstacle = gAiObstacles->At(j);
                    if (DistanceSquared2D(center, obstacle->pos) < radius_sq) {
                        gAiObstacles->RemoveAt(j);
                    } else {
                        j++;
                    }
                }
            }
        }
    }
    if (numErasers > 0) {
        DebugPrint("obst: Read %d eraser%s.", numErasers, (numErasers == 1 ? "" : "s"));
    }
}

// Counts the n groups' upright tubes (IsVerticalTube); InitAiObstacles sizes gAiObstacles with this plus the circles.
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

// Makes a round obstacle (type 0) from tube at the x-z of the point 5 ft up its axis from the lower end, with radius
// rad plus half of 10 ft times the axis's horizontal length.
void InitObstacleFromTube(Obst* obstacle, const TubeShape* tube) {

    f32 radius = tube->rad;
    V2 axis;
    ValVec3 center;
    axis.x = tube->frame->rot.z.x;
    axis.y = tube->frame->rot.z.z;
    f32 projectedSpan = Ft(10.0f) * (f32)sqrt(axis.x * axis.x + axis.y * axis.y);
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
    obstacle->pos.x = center.x;
    obstacle->pos.y = center.z;
    obstacle->type = 0;
}

// Adds a round obstacle for each upright tube (IsVerticalTube) in the n groups, with its segment on trk.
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

// Orders obstacles by increasing track segment so each segment can point to the next obstacle at or ahead of it.
int CompareObstaclesBySegment(const void* a, const void* b) { return ((const Obst*)a)->seg - ((const Obst*)b)->seg; }

// Sorts gAiObstacles by segment and fills gAiObstacleIndex with the first obstacle at or after each segment of trk's
// line (wrapping to obstacle 0 after the last); does nothing without obstacles.
void BuildObstacleSegmentIndex(IdealFollower* trk) {
    if (gAiObstacles->Count() > 0) {
        SortArray(gAiObstacles->data, gAiObstacles->count, sizeof(Obst), CompareObstaclesBySegment);
        int nseg = trk->line->Count();
        gAiObstacleIndex = new ("ai-obsindex") DynamicSimpleArray<Obst*>(nseg);
        int j = 0;
        for (int s = 0; s < nseg; s++) {
            while (j < gAiObstacles->Count() - 1 && gAiObstacles->data[j].seg < s) {
                j++;
            }
            if (j == gAiObstacles->Count() - 1 && gAiObstacles->data[j].seg < s) {
                gAiObstacleIndex->Push(gAiObstacles->At(0));
            } else {
                gAiObstacleIndex->Push(gAiObstacles->At(j));
            }
        }
    }
}

// The AI race hook does nothing. Collision setup builds the obstacle list and segment index.
void AiObstaclesBeginRace(void) {}

// Deletes and clears the segment index before deleting and clearing the AI obstacle array.
void FreeAiObstacles(void) {
    SafeDelete(gAiObstacleIndex);
    SafeDelete(gAiObstacles);
}

// Builds the AI obstacles (StartTrackCollision passes the track and game groups): their upright tubes less those in
// the loaded track's aiobst.val "eraser"s (if it has one), then its "circle"s, indexed by centre-line segment; makes
// nothing when there are none.
void InitAiObstacles(SolGroup** groups, int n) {
    IdealFollower* trk = GetUtilCenterline();
    ValueTable* table = TryLoadValueTable("aiobst.val");
    ValueNode* objs = table ? table->FindChild("objects") : 0;
    int total = CountTubeObstacles(groups, n);
    total += CountCircleNodes(objs);
    if (total > 0) {
        gAiObstacles = new ("ai-obstable") DynamicSimpleArray<Obst>(total);
        AddTubeObstacles(groups, n, trk);
        EraseCoveredObstacles(objs);
        SpawnObstaclesFromList(objs, trk);
        BuildObstacleSegmentIndex(trk);
    }
    if (table) {
        FreeValueTable(table);
    }
}

// The bin offset for the car's sideways speed along right: -30..30 mph maps to -n/4..n/4, clamped.
int GetLateralVelocityBin(int n, const ValVec3* vel, const ValVec3* right) {
    f32 quarter = n / 4.0f;
    return LerpRange(-Mph(30.0f), Mph(30.0f), -quarter, quarter, PSVECDotProduct(vel, right));
}

const f32 kWidth = 18;  // the lane width covered by the obstacle bins
extern const f32 kBin;
const f32 gObstBinWidth = kWidth * kBin;
const f32 kGap = 3.2889998f;  // the gap a car fits through
s32 gObstBinsPerCar = (s32)(64.0f * (kGap / kWidth)) + 1;  // bins a car needs
extern const f32 kBin = 0.015625f;

struct ObstBin {
    // Distance ahead of the nearest obstacle in this bin, or range if clear; FindGap then adjusts it.
    f32 dist;  // offset 0x0
    // 0 for round or empty. Types 1 and 2 are left and right arrows, absent from US data.
    s32 type;  // offset 0x4
};

// Fills gaps narrower than kGap between near bins (dist under range, within range / 2 of each other; not from bin 0)
// with the nearer distance. Returns 1 if any bin is under range.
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

// Returns m, the nearest distance in bins 32 +/- gObstBinsPerCar / 2 (at most x), and moves every bin's distance
// 2.5 times as far from m (m + 2.5 (dist - m)): a bin stays under range only if it was within 0.4 (range - m) of m.
// FindGap calls it with range; when m = range (the middle bins clear), clear bins stay at range, none over it.
f32 SpreadObstacleDistances(ObstBin* bins, f32 x) {
    const int n = gObstBinsPerCar / 2 + 1;
    f32 m = x;
    for (int i = 0; i < n; i++) {
        m = MinF(m, bins[32 + i].dist);
        m = MinF(m, bins[32 - i].dist);
    }
    for (int i = 0; i < 64; i++) {
        bins[i].dist = bins[i].dist + 1.5f * (bins[i].dist - m);
    }
    return m;
}

// Looks right of start_bin for an open bin (dist over range): the first, or when a left arrow's bin (type 1) or the
// end comes first, the last right arrow's bin (type 2) passed, else -1; -1 too when start_bin is a left arrow's.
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

// Looks left of start_bin for an open bin (dist over range): the first, or when a right arrow's bin (type 2) or the
// end comes first, the last left arrow's bin (type 1) passed, else -1; -1 too when start_bin is a right arrow's.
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
ValMatrix CopyFrameAhead(const ValMatrix& m) {
    ValMatrix f = m;
    TAddS(&f.pos, &f.pos, &f.rot.z, 3.1f);
    return f;
}

// The driver's view: forward and right in the ground plane, and where it is.
struct View {
    View(const ValMatrix& f);
    f32 Ahead(const V2C* p, const V2& o) const;  // distance of p ahead of o
    f32 Side(const V2C* p, const V2& o) const;   // distance of p beside o
    // Forward direction in x-z, scaled by 1 / max(0.01, its length).
    V2 fwd;    // offset 0x0
    // Stored as (fwd.y, -fwd.x); nothing reads it, Side derives that from fwd.
    V2 right;  // offset 0x8
    // Position in x-z that Ahead and Side measure from.
    V2 at;     // offset 0x10
};

struct Opts {
    void Init(void);
    // The sole caller passes zero. Bins::Add ignores this side argument.
    u8 side;
};

struct Bins {
    // Marks the bins an obstacle covers with its distance ahead.
    void Add(Obst* obstacle, View* view, u8 side, f32 range) {
        V2C* position = &obstacle->pos;
        f32 forward_distance = view->Ahead(position, view->at) - obstacle->rad;
        if (forward_distance > 0.0f && forward_distance < range) {
            f32 side_distance = view->Side(position, view->at);
            if (side_distance + obstacle->rad > -kWidth / 2.0f && side_distance - obstacle->rad < kWidth / 2.0f) {
                int lo;
                int hi;
                int k;
                switch (obstacle->type) {
                case 0: {
                    lo = LerpRange(-kWidth / 2.0f, kWidth / 2.0f, 0.0f, 64.0f, side_distance - obstacle->rad);
                    hi = LerpRange(-kWidth / 2.0f, kWidth / 2.0f, 0.0f, 64.0f,
                                   gObstBinWidth + (side_distance + obstacle->rad));
                    break;
                }
                case 2: {
                    lo = 0;
                    hi = LerpRange(-kWidth / 2.0f, kWidth / 2.0f, 0.0f, 64.0f, side_distance + gObstBinWidth);
                    break;
                }
                case 1: {
                    lo = LerpRange(-kWidth / 2.0f, kWidth / 2.0f, 0.0f, 64.0f, side_distance);
                    hi = 64;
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
    // 64 lateral bins spanning kWidth, centred on the view.
    ObstBin bins[64];
};

// Converts a 2D point into a horizontal Spot (declared in game/spot.h; also used by ball and boostman).
inline void Spot::From(const V2C& v) {
    x = v.x;
    y = 0.0f;
    z = v.y;
}

// Measures bin distances for choosing the nearer opening and limiting the scan around a clear center.
inline int Abs(int x) { return x < 0 ? -x : x; }
// Caps the clear-center scan by the nearer array edge and the car's width and sideways motion in bins.
inline int MinI(int a, int b) { return b < a ? b : a; }
// Gets the car's deity follower, on the centre line the list is indexed by, to start the search at its segment.
inline IdealFollower* GetTrack(CarBody* rc) { return rc->src->Ideal(); }

// Looks for a gap among obstacles and player cars. Velocity along f.Right() shifts the centre bin.
// With flatten, distances at or above range become nearest and smaller ones become range. Side searches
// then rely on arrows. A blocked centre favours the nearer candidate and rejects a tie. A clear centre
// checks nearby obstacles right before left at each distance and steers away from the first one found.
// Returns 1 for a turn and writes the world target if steer is non-null.
static inline int FindGap(ValMatrix& f, Opts& opts, Obst* obstacle, const ValVec3* vel,
                          V2* steer, int flatten, f32 range) {
    Bins bins;
    int i;
    int found = 0;
    for (i = 0; i < 64; i++) {
        bins.bins[i].dist = range;
        bins.bins[i].type = 0;
    }
    View v(f);
    for (i = 0; i < 50; i++) {
        bins.Add(obstacle, &v, opts.side, range);
        obstacle++;
        if (obstacle > gAiObstacles->At(gAiObstacles->Count() - 1)) {
            obstacle = gAiObstacles->At(0);
        }
    }
    for (i = 0; i < GetPhysPlayerCount(); i++) {
        const ValVec3& p = GetRaceCarRec(GetPlayerCarIndex(i))->Mtx()->pos;
        V2C xz;
        xz.SetXZ(p);
        Obst car = {0, 0, xz};
        car.rad = 2.0f;
        bins.Add(&car, &v, opts.side, range);
    }
    int any = FillNarrowObstacleGaps(bins.bins, range);
    f32 nearest = SpreadObstacleDistances(bins.bins, range);
    if (any) {
        int center_bin;
        int mid;
        // Flatten keeps arrow types and caps distances at range, so no side bin exceeds the open threshold.
        if (flatten) {
            for (int j = 0; j < 64; j++) {
                bins.bins[j].dist = bins.bins[j].dist >= range ? nearest : range;
            }
        }
        V2C target(0.0f, 0.0f);
        V2C dir(0.0f, 0.0f);
        mid = GetLateralVelocityBin(64, vel, f.Right());
        center_bin = mid + 32;
        if (bins.bins[mid + 32].dist < range) {
            int right_bin = FindOpenBinRight(bins.bins, center_bin, range);
            int left_bin = FindOpenBinLeft(bins.bins, center_bin, range);
            if (right_bin >= 0 && (left_bin < 0 || Abs(right_bin - center_bin) < Abs(left_bin - center_bin))) {
                target.Set(1.875f + (gObstBinWidth * (f32)right_bin - kWidth / 2.0f),
                           bins.bins[right_bin - 1].dist);
                dir.Set(1.875f, 0.0f);
                found = 1;
            } else if (left_bin >= 0 &&
                       (right_bin < 0 || Abs(right_bin - center_bin) > Abs(left_bin - center_bin))) {
                target.Set(gObstBinWidth * (f32)left_bin - kWidth / 2.0f - 1.875f, bins.bins[left_bin + 1].dist);
                dir.Set(-1.875f, 0.0f);
                found = 1;
            }
        } else {
            // With the centre clear, scan outward for the first blocked bin, right side first, and aim away from it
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
        // The target's distance ahead is the bin's spread (or flattened) distance, not the obstacle's own.
        if (found) {
            V2C w;
            TransformPoint2DToWorld(&w, &target, &f);
            if (steer) {
                SetV2(*steer, w);
            }
            RVec3 spot;
            ((Spot*)&spot)->From(w);
        }
    }
    return found;
}

// Picks a gap for the car to steer into; returns whether it had to.
int FindAIObstacleGap(CarBody* race_car, V2* steer, u8 side, int flatten) {
    int found = 0;
    if (gAiObstacleIndex) {
        IdealFollower* trk = GetTrack(race_car);
        int seg = trk->il.seg - trk->line->points;
        ValMatrix f = CopyFrameAhead(race_car->mtx);
        Opts opts;
        f32 curSpeed = race_car->speed;
        const f32 scaledSpeed = 0.6f * curSpeed;
        f32 range = MAX(20.0f, scaledSpeed);
        opts.side = side;
        Obst* obstacle = gAiObstacleIndex->data[seg];
        const ValVec3* vel = &race_car->vel;
        opts.Init();
        found = FindGap(f, opts, obstacle, vel, steer, flatten, range);
    }
    return found;
}

// How far p is ahead of o along the view's forward direction: fwd . (p - o).
inline f32 View::Ahead(const V2C* p, const V2& o) const {
    return ProjectFromOrigin(&fwd, p, &o);
}

// Projects p minus o onto the sideways vector (fwd.y, -fwd.x).
inline f32 View::Side(const V2C* p, const V2& o) const {
    V2 d;
    CalculateVectorDifference(&d, p, &o);
    return Dot2D(fwd.y, -fwd.x, d.x, d.y);
}

// Flattens frame f to x-z (fwd, right, at); FindGap builds one from the car's frame pushed ahead (CopyFrameAhead).
inline View::View(const ValMatrix& f) {
    f32 len;
    f32 inv;
    fwd.x = f.rot.z.x;
    fwd.y = f.rot.z.z;
    len = sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
    inv = 1.0f / MaxF(0.01f, len);
    ScaleVector2f(&fwd, &fwd, inv);
    at.x = f.pos.x;
    at.y = f.pos.z;
    right.x = fwd.y;
    right.y = -fwd.x;
}

// Leaves the caller's side value unchanged. The steering search passes zero into the bin scan.
inline void Opts::Init(void) {}
