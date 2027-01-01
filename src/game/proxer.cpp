// Lists trucks that computer drivers may try to avoid or pass. The lists include player trucks too.
// A race reset rebuilds the lists. Each pair shares one record, but one driver can consider the other
// without the reverse being true. On unpaused ticks the game tracks active trucks along and across
// the racing line. On odd ticks of the race clock it checks each pair.
// A pair counts as close if the gap along the lap is under two car lengths and each nose reaches past
// the other truck's rear, measured in that other truck's direction. This test ignores sideways clearance.
// Only trucks sharing a course section qualify for either list. Close pairs qualify for avoidance on
// both lists. The computer still checks speed and sideways clearance before steering away.
// Passing candidates come first, ordered by time to a gap of one car length. Within five lengths,
// closing at 2 mph or less, the game uses eight seconds for trucks travelling the same way.
// The current league supplies the car length for both trucks.
// Unused: a follow check would predict the other truck's position across the road. The game allows
// zero follow checks. Replaying recorded simulation snapshots would compare positions and speeds
// on the ground plane instead of along and across the racing line.
// Talks to: aidriver, aicar, playcar, phystask, deity, idealline, league, model.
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


// For an active truck, add its sideways distance from the racing line to the line's offset at that
// point between two markers. Add the distance travelled along the segment to the lap distance at
// the segment's start. Copy the sideways and forward speeds. For acceleration, take 80% of the change
// in forward speed divided by the tick duration (1/59.94 second) and 20% of the previous acceleration.
// An inactive truck loses its recorded position, speeds and section but keeps its acceleration.
// Activation samples the truck, then sets both speeds and acceleration to zero.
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

// Puts passing candidates first, then close candidates for avoidance, then the rest of this truck's list.
void Proxer::SortCar(int i) { Sort(&Rec(i)->table[count * 2], &Proxer::Compare, i); }

// Unused: playback from recorded simulation snapshots would take each truck's horizontal position
// and velocity directly from its body. For every pair, calculate the differences in position and
// velocity and the squared distance between the trucks.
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


// Find each pair's relative speed, separation and squared distance. For a gap over half a lap,
// measure across the finish line unless either course section forbids it. Start with a time of
// 123 seconds. Without a shared section, neither driver considers the other. In a shared section,
// close pairs keep that time and qualify for both drivers.
// For the remaining pairs in a shared section, trucks going opposite ways qualify for both drivers
// only if converging. Use the time to a gap of one car length.
// Treat a stopped truck as going the same way as the other truck. For same-direction pairs, measure
// forward if the first truck has positive speed along the lap and backward otherwise. On a tie the
// second truck counts as trailing. Only the trailing driver considers passing.
// Within five car lengths, including exactly five, the pair qualifies even if drawing apart. Use
// eight seconds unless closing faster than 2 mph. Beyond five lengths, require both a closing speed
// over 2 mph and a time under eight seconds to reach a gap of one length. For all qualifying pairs
// closing faster than 2 mph, use the calculated time even if over eight seconds. A calculated time
// is negative if the gap is already less than one length.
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

// Put this driver's passing candidates first, shortest time to a one-car-length gap first. Treat
// times less than 0.01 seconds apart as equal. Tie all qualifying close pairs behind them, followed
// by the remaining pairs, also tied. Leave the empty place for the truck itself last.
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

// Unused: a follow check would predict the other truck's position across the road by adding its
// sideways speed times the pair's stored time to its current sideways position.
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
