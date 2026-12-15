// Proxer (0x801368F8-0x80137950): proximity tracking between every pair of AI cars. Keeps a per-car
// record (ideal-line position/velocity, lap flip, section flags) and a pair table with the time until
// one car reaches the other along the track, plus per-car sorted pair lists. Names are guesses apart
// from "Proxer" (its allocation tag).
// Talks to: phystask, idealline, league; used by aicar and aidriver.
#include <string.h>
#include "game/common.h"
#include "game/mem.h"
#include "game/idealline.h"
#include "game/moduletag.h"
#include "game/deity.h"
#include "game/carbody.h"
#include "game/modelinfo.h"
#include "game/proxer.h"
#include "game/v2.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/units.h"

extern "C" {
u8* GetRaceCarRec(int i);
void* GetModelInfo(int id);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

struct ProxBody {
    u8 pad0[0x18];
    V3 vel;  // offset 0x18
    V3 pos;  // offset 0x24
};

struct TuneParams {
    u8 pad0[4];
    f32 gap;  // offset 0x4
};

extern "C" TuneParams* GetLeague(int i);

struct IdealPointP {
    u8 pad0[0x14];
    IdealPointP* next;  // offset 0x14
    u8 pad18[0x14];
    f32 lat;            // offset 0x2C
    f32 lon;            // offset 0x30
    u8 pad34;
    u8 section;         // offset 0x35
};

struct Follower {
    u8 pad0[4];
    IdealPointP* seg;  // offset 0x4
    f32 t;             // offset 0x8
    u8 padC[0x34];
    f32 lateral;       // offset 0x40
    f32 latSpeed;      // offset 0x44
    f32 travel;        // offset 0x48
    f32 speed;         // offset 0x4C
};

struct CarPhys {
    u8 pad0[0x60];
    f32 x;   // offset 0x60
    u8 pad64[4];
    f32 z;   // offset 0x68
    u8 pad6C[0xAC];
    f32 vx;  // offset 0x118
    u8 pad11C[4];
    f32 vz;  // offset 0x120
};

extern "C" DeityCar* GetDeityCar(int i);

inline void Pair::SetPos(const CarRec* a, const CarRec* b) {
    dpos.x = b->pos.x - a->pos.x;
    dpos.y = b->pos.y - a->pos.y;
}


Proxer* gProxerPtr;
Proxer* gProxer;

Proxer::Proxer(s32 n) {
    s32 size;
    count = n;
    pairs = new ("proxer delta") Pair[n * (n - 1) / 2 > 1 ? n * (n - 1) / 2 : 1];
    stride = (n * 3) * sizeof(Pair*) + 0x18;
    size = n * stride;
    recs = (u8*)MemAlloc("proxer tab", size);
    if (recs && pairs) {
        memset(recs, 0, size);
        Build();
    }
    lapLen = GetCenterLineLength();
}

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

void Proxer::Activate(int i) {
    Update(i);
    Rec(i)->ClearVel();
    Rec(i)->accel = 0.0f;
}


void Proxer::Update(int i) {
    CarRec* r = Rec(i);
    Follower* f = (Follower*)GetDeityCar(i)->Ideal();
    if (r->active) {
        IdealPointP* s;
        f32 y;
        f32 x;
        f32 old;
        u8 sec;
        r->flipped = 0;
        int direction = r->flipped;
        s = f->seg;
        f32 base = s->lat;
        f32 next = s->next->lat;
        f32 fraction = f->t;
        f32 lateral = f->lateral;
        x = lateral + (base + fraction * (next - base));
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
        r->accel = Lerp(r->accel, (r->vel.y - old) / (1.0f / 59.94f), 0.8f);
        sec = f->seg->section;
        r->sec = sec;
        if ((sec & ~1) && (sec & 1) && !(f->seg->next->section & 1)) {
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

void Proxer::SetActive(int i, u8 on) { Rec(i)->active = on; }

void Proxer::SortCar(int i) { Sort(&Rec(i)->table[count * 2], &Proxer::Compare, i); }

void Proxer::UpdateAll(void) {
    int i;
    int n;
    int k;
    for (i = 0; i < count; i++) {
        CarRec* r = Rec(i);
        CarPhys* c = (CarPhys*)GetDeityCar(i)->Car();
        r->pos.x = c->x;
        r->pos.y = c->z;
        r->vel.x = c->vx;
        r->vel.y = c->vz;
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

extern "C" {

bool HasSameSign(f32 a, f32 b) { return a * b >= 0.0f; }

bool WillBeAhead(const ProxBody* a, const ProxBody* b, f32 ta, f32 tb) {
    V3 pa;
    V3 pb;
    V3 d;
    pa.x = a->pos.x + a->vel.x * ta;
    pa.y = a->pos.y + a->vel.y * ta;
    pa.z = a->pos.z + a->vel.z * ta;
    pb.x = b->pos.x + b->vel.x * tb;
    pb.y = b->pos.y + b->vel.y * tb;
    pb.z = b->pos.z + b->vel.z * tb;
    d.x = pa.x - pb.x;
    d.y = pa.y - pb.y;
    d.z = pa.z - pb.z;
    return PSVECDotProduct(&d, &b->vel) > 0.0f;
}

int DoCarsOverlap(int i, int j) {
    CarBody* car = (CarBody*)GetRaceCarRec(i);
    CarBody* cb = (CarBody*)GetRaceCarRec(j);
    const ModelInfo* info = (const ModelInfo*)GetModelInfo(car->model);
    const ModelInfo* mb = (const ModelInfo*)GetModelInfo(cb->model);
    int r = 0;
    if (WillBeAhead((ProxBody*)&car->mtx, (ProxBody*)&cb->mtx, info->box[5], mb->box[4]) &&
        WillBeAhead((ProxBody*)&cb->mtx, (ProxBody*)&car->mtx, mb->box[5], info->box[4])) {
        r = 1;
    }
    return r;
}

}  // extern "C"


/* Helper name unproven */
void Proxer::Process(void) {
    f32 d;
    f32 gap = GetLeague(-1)->gap;
    int k;
    int n;
    GetLeague(-1);
    n = count * (count - 1) / 2;
    for (k = 0; k < n; k++) {
        CarRec* a = Rec(pairs[k].a);
        CarRec* b = Rec(pairs[k].b);
        Pair* pair = &pairs[k];
        f32 dy;
        u8 close;
        pair->dvel.x = b->vel.x - a->vel.x;
        pair->dvel.y = b->vel.y - a->vel.y;
        pairs[k].SetPos(a, b);
        {
            f32 ay = a->pos.y;
            f32 by = b->pos.y;
            dy = by - ay;
        }
        if (AbsFloat(dy) > lapLen / 2.0f && !((a->sec | b->sec) & 8)) {
            dy += lapLen * -(dy > 0.0f ? 1.0f : -1.0f);
        }
        pairs[k].dpos.y = dy;
        close = 0;
        f32 two = 2.0f;
        if (AbsFloat(dy) < gap * two && DoCarsOverlap(pairs[k].a, pairs[k].b)) {
            close = 1;
        }
        pairs[k].close = close;
        pairs[k].time = 123.0f;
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
                if ((f32)__fabs(d) < 0.01f) {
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

void Pair::UpdateDist(void) { dist2 = Len2(dpos.x, dpos.y); }

extern "C" {

// Flips a pair vector (the pair seen from the other car); locals in first-use order. Name unproven.
static inline void ReversePairVector(V2* o, const V2& v) {
    f32 x = v.x;
    f32 sign = -1.0f;
    f32 y = v.y;
    o->x = x * sign;
    o->y = y * sign;
}
static inline void CopyV(V2* o, const V2& v) {
    f32 x = v.x;
    f32 y = v.y;
    o->x = x;
    o->y = y;
}

void GetPairRelativePos(Pair* pair, int car, V2* out) {
    if ((car == pair->b) ^ gProxerPtr->Rec(car)->flipped) {
        ReversePairVector(out, pair->dpos);
    } else {
        CopyV(out, pair->dpos);
    }
}

void GetProxerPairVelocity(Pair* pair, int car, V2* out) {
    if ((car == pair->b) ^ gProxerPtr->Rec(car)->flipped) {
        ReversePairVector(out, pair->dvel);
    } else {
        CopyV(out, pair->dvel);
    }
}

struct ProxQuery {
    struct {
        u8 pad0[4];
        f32 t;
    }* when;
    u8 pad4[0x14];
    s32 car;  // offset 0x18
};


f32 GetPredictedLineX(ProxQuery* query) {
    CarRec* car_record = gProxerPtr->Rec(query->car);
    f32 t = query->when->t;
    return car_record->pos.x + car_record->vel.x * t;
}

void CreateProxer(s32 n) { gProxerPtr = gProxer = new ("Proxer") Proxer(n); }

void DestroyProxer(void) {
    delete gProxer;
    gProxer = 0;
    gProxerPtr = 0;
}

void BuildProxer(void) { gProxer->Build(); }

}  // extern "C"

PairCmp lbl_8042F778 = 0;
