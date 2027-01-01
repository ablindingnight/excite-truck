// Tracks pairs of race cars, including player cars. Build shares each pair between the two cars' lists.
// Update reads ideal-line position, velocity and section flags. Process checks overlap and estimates
// closing times for qualifying pairs. SortCar sorts one car's list. Unused: UpdateAll (world x and z instead; only
// packet playback, which never runs, calls it).
#include <string.h>
#include "game/common.h"
#include "game/model.h"
#include "game/league.h"
#include "game/mem.h"
#include "game/idealline.h"
#include "game/moduletag.h"
#include "game/deity.h"
#include "game/carbody.h"
#include "game/modelinfo.h"
#include "game/proxer.h"
#include "game/aicar.h"
#include "game/v2.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/vec3_inl.h"


// Stores the x and y position of car b relative to car a in dpos.
inline void Pair::SetPos(const CarRec* a, const CarRec* b) {
    dpos.x = b->pos.x - a->pos.x;
    dpos.y = b->pos.y - a->pos.y;
}


Proxer* gProxerPtr;
Proxer* gProxer;

// Allocates one pair record per unordered pair of cars and a record table per car, then links them (Build).
Proxer::Proxer(s32 n) {
    s32 size;
    count = n;
    pairs = new ("proxer delta") Pair[n * (n - 1) / 2 > 1 ? n * (n - 1) / 2 : 1];
    stride = (n * 3) * sizeof(Pair*) + offsetof(CarRec, table);
    size = n * stride;
    recs = (u8*)MemAlloc("proxer tab", size);
    if (recs && pairs) {
        memset(recs, 0, size);
        Build();
    }
    lapLen = GetCenterLineLength();
}

// Frees the records and pairs and clears gProxerPtr.
Proxer::~Proxer(void) {
    if (recs) {
        MemFreeType1(recs);
        recs = 0;
    }
    if (pairs) {
        delete[] pairs;
        pairs = 0;
    }
    gProxerPtr = 0;
}

// Marks every car active and points each car's three table rows at the shared Pair for every other car,
// so cars i and j look up the same Pair from either side.
void Proxer::Build(void) {
    int i;
    int j;
    int k = 0;
    for (i = 0; i < count; i++) {
        Rec(i)->active = 1;
        Rec(i)->table[i] = 0;
        Rec(i)->table[i + count] = 0;
        Rec(i)->table[i + count * 2] = 0;
        for (j = i + 1; j < count; j++) {
            Rec(i)->table[j] = &pairs[k];
            Rec(i)->table[j + count] = &pairs[k];
            Rec(i)->table[j + count * 2] = &pairs[k];
            Rec(j)->table[i] = &pairs[k];
            Rec(j)->table[i + count] = &pairs[k];
            Rec(j)->table[i + count * 2] = &pairs[k];
            pairs[k].a = (s16)i;
            pairs[k].b = (s16)j;
            k++;
        }
    }
}

// Starts tracking a car: take its current position and clear its velocity and acceleration.
void Proxer::Activate(int i) {
    Update(i);
    Rec(i)->ClearVel();
    Rec(i)->accel = 0.0f;
}


// Refreshes one car's record from its ideal-line follower: pos.x is the lateral position across the track
// (road offset plus the car's own), pos.y is the distance along the lap, and vel is the matching speeds.
// accel is a smoothed (0.8 blend) acceleration of the forward speed (change over the 1/59.94 s frame time). An
// inactive car
// has only pos, vel and sec zeroed.
void Proxer::Update(int i) {
    CarRec* r = Rec(i);
    IdealFollower* f = GetDeityCar(i)->Ideal();
    if (r->active) {
        IdealPoint* s;
        f32 y;
        f32 x;
        f32 old;
        u8 sec;
        r->flipped = 0;
        int direction = r->flipped;
        s = f->il.seg;
        f32 base = s->lateral_offset;
        f32 next = s->next->lateral_offset;
        f32 fraction = f->il.t;
        f32 lateral = f->lateral;
        x = lateral + Lerp(base, next, fraction);
        if (direction) {
            x = -x;
        }
        f32 lon = s->lon;
        f32 travel = f->travel;
        y = travel + lon;
        if (direction) {
            y = lapLen - y;
        }
        r->vel.x = f->latSpeed;
        r->pos.x = x;
        r->pos.y = y;
        old = r->vel.y;
        r->vel.y = f->speed;
        if (r->flipped) {
            r->vel.y *= -1.0f;
        }
        r->accel = Lerp(r->accel, (r->vel.y - old) / kFrameTime, 0.8f);
        sec = f->il.seg->section;
        r->sec = sec;
        if ((sec & ~1) && (sec & 1) && !(f->il.seg->next->section & 1)) {
            r->sec &= ~1;
        }
    } else {
        r->pos.y = 0.0f;
        r->pos.x = 0.0f;
        r->vel.y = 0.0f;
        r->vel.x = 0.0f;
        r->sec = 0;
    }
}

// Switches a car's tracking on or off.
void Proxer::SetActive(int i, u8 on) { Rec(i)->active = on; }

// Orders this car's pair list so the cars it is closest to reaching come first (see Compare).
void Proxer::SortCar(int i) { Sort(&Rec(i)->table[count * 2], &Proxer::Compare, i); }

// Unused: its only caller, aidriver.cpp UpdateProxer, runs in phystask.cpp's packet-playback branch, never taken.
// Variant of the update that takes world positions (x, z) and velocities straight from the car bodies,
// then recomputes every pair's relative velocity, relative position and squared distance.
void Proxer::UpdateAll(void) {
    int i;
    int n;
    int k;
    for (i = 0; i < count; i++) {
        CarRec* r = Rec(i);
        const RigidBody* c = GetDeityCar(i)->Car();
        r->pos.x = c->mtx.pos.x;
        r->pos.y = c->mtx.pos.z;
        r->vel.x = c->vel.x;
        r->vel.y = c->vel.z;
        r->sec = 1;
    }
    n = count * (count - 1) / 2;
    for (k = 0; k < n; k++) {
        Pair* pair = &pairs[k];
        CarRec* a = Rec(pair->a);
        CarRec* b = Rec(pair->b);
        pair->dvel.x = b->vel.x - a->vel.x;
        pair->dvel.y = b->vel.y - a->vel.y;
        pairs[k].SetPos(a, b);
        pairs[k].UpdateDist();
    }
}

// True when both values point the same way (zero counts as either).
bool HasSameSign(f32 a, f32 b) { return a * b >= 0.0f; }

// True when point a, offset forward by ta, is ahead of point b offset by tb, measured along b's forward axis.
bool WillBeAhead(const ValMatrix* a, const ValMatrix* b, f32 ta, f32 tb) {
    ValVec3 pa;
    ValVec3 pb;
    ValVec3 d;
    AddScaledVec3(&pa, a->pos, a->rot.z, ta);
    AddScaledVec3(&pb, b->pos, b->rot.z, tb);
    SubtractVec3(&d, pa, pb);
    return PSVECDotProduct(&d, &b->rot.z) > 0.0f;
}

// Two cars overlap in the forward direction when each one's far edge is ahead of the other's near edge (model box[5]
// against box[4]; front and rear are assumed).
int DoCarsOverlap(int i, int j) {
    CarBody* car = GetRaceCarRec(i);
    CarBody* cb = GetRaceCarRec(j);
    const ModelInfo* info = GetModelInfo(car->model);
    const ModelInfo* mb = GetModelInfo(cb->model);
    return WillBeAhead(&car->mtx, &cb->mtx, info->box[5], mb->box[4]) &&
        WillBeAhead(&cb->mtx, &car->mtx, mb->box[5], info->box[4]);
}


// The per-frame pair pass. For each pair: relative velocity, relative position (lap-wrapped), whether the cars
// are close, and the time until one reaches the other. time starts at 123 (close pairs keep it); 8 is a stand-in for
// within 5 car lengths and not closing faster than 2 mph, and a stored
// time can be larger than 8.
// aFlag and bFlag mark the pair for the first and the second car. Close pairs, and cars heading toward each other,
// get both. For cars going the same way only the trailing car is flagged: when it would reach the other within 8 s,
// or when it is within five car lengths, even if the gap is not shrinking.
void Proxer::Process(void) {
    f32 d;
    f32 gap = GetLeague(-1)->carLen;
    int k;
    int n;
    GetLeague(-1);
    n = count * (count - 1) / 2;
    // For every unordered car pair, compute wrapped track-space separation, relative velocity, and overlap.
    for (k = 0; k < n; k++) {
        CarRec* a = Rec(pairs[k].a);
        CarRec* b = Rec(pairs[k].b);
        Pair* pair = &pairs[k];
        f32 dy;
        u8 close;
        pair->dvel.x = b->vel.x - a->vel.x;
        pair->dvel.y = b->vel.y - a->vel.y;
        pairs[k].SetPos(a, b);
        f32 ay = a->pos.y;
        f32 by = b->pos.y;
        dy = by - ay;
        if (AbsFloat(dy) > lapLen / 2.0f && !((a->sec | b->sec) & 8)) {
            dy += lapLen * -(dy > 0.0f ? 1.0f : -1.0f);
        }
        pairs[k].dpos.y = dy;
        f32 two = 2.0f;
        close = AbsFloat(dy) < gap * two && DoCarsOverlap(pairs[k].a, pairs[k].b);
        pairs[k].close = close;
        pairs[k].time = 123.0f;
        // Estimate closing time and set the two cars' flags when they share a section bit.
        if (a->sec & b->sec) {
            Pair* q = &pairs[k];
            if (!pairs[k].close) {
                f32 reach = 5.0f * gap;
                if (HasSameSign(a->vel.y, b->vel.y)) {
                    f32 sgn = a->vel.y > 0.0f ? 1.0f : -1.0f;
                    if (sgn * q->dpos.y > 0.0f) {
                        f32 rel;
                        q->bFlag = 0;
                        rel = sgn * q->dvel.y;
                        if (rel < -Mph(2.0f)) {
                            d = sgn * q->dpos.y;
                            f32 tt = -((d - gap) / rel);
                            if (tt < 8.0f || d <= reach) {
                                q->aFlag = 1;
                                q->time = tt;
                            } else {
                                q->aFlag = 0;
                            }
                        } else if (sgn * q->dpos.y <= reach) {
                            q->time = 8.0f;
                            q->aFlag = 1;
                        } else {
                            q->aFlag = 0;
                        }
                    } else {
                        f32 dv;
                        q->aFlag = 0;
                        dv = q->dvel.y;
                        if (sgn * -dv < -Mph(2.0f)) {
                            f32 tt = -((gap + sgn * q->dpos.y) / (sgn * dv));
                            if (tt < 8.0f || sgn * -q->dpos.y <= reach) {
                                q->bFlag = 1;
                                q->time = tt;
                            } else {
                                q->bFlag = 0;
                            }
                        } else if (sgn * -q->dpos.y <= reach) {
                            q->time = 8.0f;
                            q->bFlag = 1;
                        } else {
                            q->bFlag = 0;
                        }
                    }
                } else if (!HasSameSign(q->dvel.y, q->dpos.y)) {
                    q->time = (AbsFloat(q->dpos.y) - gap) / AbsFloat(q->dvel.y);
                    q->bFlag = 1;
                    q->aFlag = 1;
                } else {
                    q->bFlag = 0;
                    q->aFlag = 0;
                }
            } else {
                q->bFlag = 1;
                q->aFlag = 1;
            }
        } else {
            pairs[k].bFlag = 0;
            pairs[k].aFlag = 0;
        }
        pairs[k].UpdateDist();
    }
}

// Pairs flagged for this car sort first. Among those, pairs that are not close come before close ones.
// Two flagged close pairs tie. Two flagged pairs that are not close sort by time to reach, with differences
// below 0.01 s tied. Two unflagged pairs tie. A missing pair sorts last.
int Proxer::Compare(Pair* pair, Pair* other_pair) {
    if (pair && other_pair) {
        u8 fp = key == pair->a ? pair->aFlag : pair->bFlag;
        u8 fq = key == other_pair->a ? other_pair->aFlag : other_pair->bFlag;
        if (fp ^ fq) {
            return fp ? -1 : 1;
        }
        if (fp && fq) {
            u8 cp = pair->close;
            if (cp || other_pair->close) {
                if (cp ^ other_pair->close) {
                    return !cp ? -1 : 1;
                }
                return 0;
            } else {
                f32 d = pair->time - other_pair->time;
                if (FAbs(d) < 0.01f) {
                    return 0;
                }
                if (d > 0.0f) {
                    return 1;
                }
                return -1;
            }
        }
        return 0;
    } else {
        return !pair ? 1 : -1;
    }
}

// Bubble sort of a pair list on the car given by k, narrowing the range as the ends settle.
void Proxer::Sort(Pair** list, PairCmp cmp, int k) {
    bool done;
    int lo;
    int hi;
    int newHi;
    int j;
    key = k;
    hi = count;
    lo = 0;
    do {
        newHi = hi;
        done = true;
        for (j = lo + 1; j < hi; j++) {
            if ((this->*cmp)(list[j - 1], list[j]) > 0) {
                Pair* pair = list[j - 1];
                list[j - 1] = list[j];
                list[j] = pair;
                newHi = j + 1;
                if (done) {
                    lo = j - 2 < 0 ? 0 : j - 2;
                }
                done = false;
            }
        }
        hi = newHi;
    } while (!done);
}

// Stores the squared separation from the pair's current two offsets, including any lap correction already applied.
void Pair::UpdateDist(void) { dist2 = Len2(dpos.x, dpos.y); }

// Flips a pair vector (the pair seen from the other car); locals in first-use order.
static inline void ReversePairVector(V2* o, const V2& v) {
    f32 x = v.x;
    f32 sign = -1.0f;
    f32 y = v.y;
    o->x = x * sign;
    o->y = y * sign;
}
// Copies both components of v to the output without reversing their signs.
static inline void CopyV(V2* o, const V2& v) {
    f32 x = v.x;
    f32 y = v.y;
    o->x = x;
    o->y = y;
}

// The pair's relative position as seen from the given car: reversed when the car is the pair's second car
// (and the opposite when its record is flipped).
void Pair::GetRelativePos(int car, V2* out) {
    if ((car == b) ^ gProxerPtr->Rec(car)->flipped) {
        ReversePairVector(out, dpos);
    } else {
        CopyV(out, dpos);
    }
}

// Same as above for the relative velocity.
void Pair::GetRelativeVelocity(int car, V2* out) {
    if ((car == b) ^ gProxerPtr->Rec(car)->flipped) {
        ReversePairVector(out, dvel);
    } else {
        CopyV(out, dvel);
    }
}

// Lateral position the other car will have when the pair's time to reach elapses, at its current sideways speed.
f32 GetPredictedLineX(const NearCar* nearby_car) {
    CarRec* car_record = gProxerPtr->Rec(nearby_car->other);
    f32 t = nearby_car->pair->time;
    return car_record->pos.x + car_record->vel.x * t;
}

// Creates one tracker for both global pointers. The caller excludes trailing extra cars from the count.
void CreateProxer(s32 n) { gProxerPtr = gProxer = new ("Proxer") Proxer(n); }

// Deletes the proxer and clears both global pointers.
void DestroyProxer(void) {
    delete gProxer;
    gProxer = 0;
    gProxerPtr = 0;
}

// Reactivates all tracked cars and rebuilds their shared pair tables on race reset.
void BuildProxer(void) { gProxer->Build(); }

PairCmp lbl_8042F778 = 0;  // never used
