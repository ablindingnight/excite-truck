// Coin/star pickups (0x80167874-0x8016A0B0): the event's "coin_file" table is read by four makers: coin
// strips along a bound (rows of coins, the rainbow strip cycles colours), coin boxes (a grid filling a four
// point bound, its colour pattern by ring), single coins/stars at bound points and "poop" lists of loose
// coins. Pickups are kept in groups (one per table, with a bounding circle) and drawn spinning; a car
// collects a pickup when it falls in the car's footprint. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/sqrtf.h"
#include "game/shapes.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/carbody.h"
#include "game/mathutil.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, u32 n);
u32 strlen(const char* s);
int sscanf(const char* s, const char* fmt, ...);
double sqrt(double x);
double cos(double x);
double sin(double x);
void* memset(void* dst, int c, u32 n);
void fn_802E30C8(const char* fmt, ...);  // debug print
void fn_802E317C(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* fn_80131810(const char* name);
void fn_80131818(ValueTable* t);
void fn_80128658(void* p);  // MemFree
s32 fn_802C6FC0(const char* name, int a, int b);
void mrModelUnload(s32 model);
void fn_802C77F0(s32 model, f32* box);
void fn_801E9E30(s16* h, f32* pos);
void fn_801EA1E0(f32 x, f32 z, f32* y, int a);
}

void* operator new(size_t size, const char* tag);



#include "game/bound.h"

// Camera: common.h's PlainValMatrix.
extern "C" {
Bound* ParseBoundPoints(ValueNode* n);
V2 CalculateBoundCenter(Bound* b);
RaceCarRec* fn_8017960C(int id);
PlainValMatrix* fn_802C86DC(void);
int fn_802C9994(u32 c);
u32 fn_802C9950(u32 c);
void fn_802C9900(f32 a);
void fn_802C9904(void);
}

struct SpinXform {
    SpinXform(void) {}
    f32 rot[9];  // offset 0x0
    f32 pos[3];  // offset 0x24
};

extern "C" void fn_802C744C(s32 model, const SpinXform* m);

template <class T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    T& At(int i) { return this->data[i]; }
    T& Back(void) { return At(this->count - 1); }
    T storage[N];
};

struct PickupType {
    s32 type;           // offset 0x0
    const char* model;  // offset 0x4
    u32 color;          // offset 0x8
    u32 color2;         // offset 0xC
    s32 handle;         // offset 0x10
    f32 radius;         // offset 0x14
    f32 yoff;           // offset 0x18
    s32 count;          // offset 0x1C
};

PickupType lbl_80330020[] = {
    {0, "growcoin.mod", 0xFFFFFF00, 0x5FFFFFFF},
    {1, "growcoin.mod", 0xFFFFFF00, 0x5FFFFFFF},
    {2, "growcoin.mod", 0xFFFF0000, 0x5FFFFFFF},
    {3, "growcoin.mod", 0xFF0000FF, 0x5FFFFFFF},
    {4, "growstar.mod", 0xFFFFFF00, 0x5FFFFFFF},
    {6},
};

struct Pickup {
    Pickup(void) { type = 0; }
    ~Pickup(void) { type = 0; }
    int Live(void) { return type && !taken; }
    PickupType* type;  // offset 0x0
    f32 pos[3];        // offset 0x4
    f32 hover;         // offset 0x10
    u8 taken;          // offset 0x14
};

struct PickupGroup {
    s32 id;       // offset 0x0
    u8 enabled;   // offset 0x4
    V2 c;         // offset 0x8
    f32 radius;   // offset 0x10
    s32 first;    // offset 0x14
    s32 count;    // offset 0x18
    u8 hasBound;  // offset 0x1C
    u8 done;      // offset 0x1D
};

// Car footprint test history: the position the car had last frame.
struct PickupTrack {
    PickupTrack(void) {}
    s32 frame;   // offset 0x0
    f32 pos[3];  // offset 0x4
};

struct PickupCounts {
    s32 n[6];  // offset 0x0: per-type counts, [5] = all groups done
};

extern "C" PickupType* get_pickup_type_info(int type);

struct PickupObjMan {
    PickupObjMan(void);
    ~PickupObjMan(void);
    void BeginGroup(Bound* b, int id);
    PickupGroup* NextGroup(void) { return &groups.data[groups.count++]; }  /* Helper name unproven */
    void EnableGroups(int id) {
        int i;
        for (i = 0; i < groups.count; i++) {
            if (groups.data[i].id == id) {
                groups.data[i].enabled = 1;
            }
        }
    }
    void DisableGroups(int id) {
        int i;
        for (i = 0; i < groups.count; i++) {
            if (groups.data[i].id == id) {
                groups.data[i].enabled = 0;
            }
        }
    }
    int GroupSize(int i) const { return groups.data[i].count; }  /* Helper name unproven */
    void Add(int type, const V2& pos, f32 hover);
    FixedArr<Pickup, 5000> objs;       // offset 0x0
    FixedArr<PickupGroup, 100> groups;  // offset 0x1D4CC
    u8 grouping;                        // offset 0x1E158
};

/* Helper name unproven: squared distance between two points. Its local is the LAST two-float object on the stack
   of both Make functions in retail (below the vectors those functions create after BeginGroup), which is where a
   helper nested inside the BeginGroup inline puts it; written out in BeginGroup it sat above them. */
template <class A, class B> static inline f32 DistSq(const A& a, const B& b) {
    V2 d;
    d.y = a.y - b.y;
    d.x = a.x - b.x;
    return d.x * d.x + d.y * d.y;
}
inline void PickupObjMan::BeginGroup(Bound* b, int id) {
    PickupGroup* g = NextGroup();
    if (b) {
        int i;
        g->hasBound = 1;
        g->c = CalculateBoundCenter(b);
        g->radius = 0.0f;
        for (i = 0; i < b->n; i++) {
            f32 dd = DistSq(g->c, b->pts[i]);
            g->radius = MAX(g->radius, dd);
        }
        g->radius = 1.1f * (f32)sqrt(g->radius);
    } else {
        g->hasBound = 0;
        g->c.x = 0.0f;
        g->c.y = 0.0f;
        g->radius = 0.0f;
    }
    g->first = objs.count;
    g->count = 0;
    g->done = 0;
    g->id = id;
    g->enabled = 1;
    grouping = 1;
}

inline void PickupObjMan::Add(int type, const V2& pos, f32 hover) {
    Pickup* p = &objs.data[objs.count++];
    p->type = 0;
    p->type = get_pickup_type_info(type);
    p->pos[0] = pos.x;
    p->pos[1] = 0.0f;
    p->pos[2] = pos.y;
    p->hover = hover;
    fn_801E9E30(0, p->pos);
    p->pos[1] += p->type->yoff;
    p->pos[1] += p->hover;
    p->taken = 0;
    fn_801EA1E0(p->pos[0], p->pos[2], &p->pos[1], 1);
    get_pickup_type_info(type)->count++;
    if (grouping) {
        groups.Back().count++;
    } else {
        if (groups.count == 0 || groups.Back().hasBound) {
            PickupGroup* g = &groups.data[groups.count++];
            g->hasBound = 0;
            g->first = objs.count - 1;
            g->count = 0;
            g->done = 0;
        }
        groups.Back().count++;
    }
}

namespace {

class PickupMaker {
public:
    virtual ~PickupMaker(void) {}
    virtual int Match(const char* name) = 0;
    virtual int Make(ValueNode* n, PickupObjMan* m, const f32* params) = 0;
};

class CoinStripPickupMaker : public PickupMaker {
public:
    virtual ~CoinStripPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* n, PickupObjMan* m, const f32* params);
};

class CoinBoxPickupMaker : public PickupMaker {
public:
    virtual ~CoinBoxPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* n, PickupObjMan* m, const f32* params);
};

class SinglesPickupMaker : public PickupMaker {
public:
    virtual ~SinglesPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* n, PickupObjMan* m, const f32* params);
};

class PoopPickupMaker : public PickupMaker {
public:
    virtual ~PoopPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* n, PickupObjMan* m, const f32* params);
};

}  // namespace

ModuleTag lbl_8055E348;
UnkStaticFFFF lbl_8055E350;
PickupObjMan* lbl_8055E354;

SpinXform lbl_8042FF60[16];
PickupTrack lbl_80430260[8];

extern s32 lbl_8055E3C4;  // frame
extern f32 lbl_8055E460;

inline PickupObjMan::PickupObjMan(void) {
    PickupType* t = lbl_80330020;
    int i;
    for (i = 0; i < 5; i++) {
        t->handle = fn_802C6FC0(t->model, 0, 0);
        t->count = 0;
        if (t->handle != -1) {
            f32 box[6];
            f32 m;
            f32 w;
            fn_802C77F0(t->handle, box);
            m = box[5] - box[4];
            w = box[3] - box[2];
            m = w > m ? w : m;
            w = box[1] - box[0];
            m = w > m ? w : m;
            t->radius = 0.5f * m;
            t->yoff = -box[2];
        }
        t++;
    }
    grouping = 0;
}

extern "C" {

PickupType* get_pickup_type_info(int type) {
    PickupType* t;
    for (t = lbl_80330020; t->type != 6; t++) {
        if (t->type == type) {
            return t;
        }
    }
    fn_802E317C("get_pickup_type_info: invalid type %d passed!", type);
    return lbl_80330020;
}

}  // extern "C"

struct StripName {
    const char* prefix;  // offset 0x0
    const char* fmt;     // offset 0x4
    s32 type;            // offset 0x8
};

struct StripTable {
    StripName e[6];
};

const StripTable lbl_802F94B8 = {{
    {"coin_strip_blue", "coin_strip_blue_%d_%d", 3},
    {"coin_strip_red", "coin_strip_red_%d_%d", 2},
    {"coin_strip_yellow", "coin_strip_yellow_%d_%d", 1},
    {"coin_strip_star", "coin_strip_star_%d_%d", 4},
    {"coin_strip", "coin_strip_%d_%d", 1},
    {0, 0, 6},
}};

struct RainbowTable {
    s32 t[5];
};

const RainbowTable lbl_802F9500 = {{1, 2, 3, 2, 1}};

extern "C" {

void fn_801678D8(void) {
    f32 c;
    SpinXform* m = lbl_8042FF60;
    int i;
    f32 sub = lbl_8055E460;
    f32 t = 0.016683351f * ((f32)lbl_8055E3C4 + sub);
    for (i = 0; i < 16; i++) {
        c = cos(6.2831855f * (t + (f32)i / 16.0f));
        f32 s = sin(6.2831855f * (t + (f32)i / 16.0f));
        m->rot[0] = c;
        m->rot[1] = 0.0f;
        m->rot[2] = -s;
        m->rot[3] = 0.0f;
        m->rot[4] = 1.0f;
        m->rot[5] = 0.0f;
        m->rot[6] = s;
        m->rot[7] = 0.0f;
        m->rot[8] = c;
        m++;
    }
}

void fn_80168020(void);

void fn_801679F0(void) {
    ValueNode* vals = GetEvent(fn_801769CC()->event)->node;
    CoinStripPickupMaker strip;
    CoinBoxPickupMaker box;
    SinglesPickupMaker singles;
    PoopPickupMaker poop;
    PickupMaker* makers[] = {&poop, &strip, &box, &singles, 0};
    lbl_8055E354 = new ("PickupObjMan") PickupObjMan;
    if (vals->Has("coin_file")) {
        f32 params[3] = {4.0f, 30.0f, 10.0f};
        ValueNode* n;
        ValueTable* t;
        bool has = vals->FindChild("coin_params") != 0;
        if (has) {
            ValueNode* p = vals->FindChild("coin_params");
            params[0] = p->GetFloat("box_step_size", params[0]);
            params[1] = p->GetFloat("strip_step_size", params[1]);
            params[2] = p->GetFloat("strip_wid_step_size", params[2]);
        }
        t = fn_80131810(vals->GetValue("coin_file"));
        if (t) {
            int i;
            for (i = 0; (n = t->GetChild(i)) != 0; i++) {
                PickupMaker** m;
                for (m = makers; *m; m++) {
                    if ((*m)->Match(n->GetName())) {
                        (*m)->Make(n, lbl_8055E354, params);
                        break;
                    }
                }
            }
            fn_80131818(t);
        }
    }
    fn_80168020();
}

}  // extern "C"

inline PickupObjMan::~PickupObjMan(void) {
    int i;
    for (i = 0; i < 5; i++) {
        lbl_80330020[i].count = 0;
    }
    {
        int n = objs.count;
        while (n-- > 0) {
            objs.data[n].type = 0;
        }
    }
    objs.count = 0;
    groups.count = 0;
    grouping = 0;
    for (i = 0; i < 5; i++) {
        if (lbl_80330020[i].handle != -1) {
            mrModelUnload(lbl_80330020[i].handle);
            lbl_80330020[i].handle = -1;
        }
    }
}

extern "C" {

void fn_80167EEC(void) { delete lbl_8055E354; }

/* Helper name unproven: clears every group's done flag. */
static inline void ResetGroups(PickupObjMan* m) {
    for (int i = 0; i < m->groups.count; i++) {
        m->groups.data[i].done = 0;
    }
}

void fn_80168020(void) {
    PickupObjMan* m;
    int i;
    Pickup* p;
    int off;
    m = lbl_8055E354;
    for (i = 0, off = 0; i < m->objs.count; i++, off += sizeof(Pickup)) {
        p = (Pickup*)((u8*)m->objs.data + off);
        fn_801E9E30(0, p->pos);
        p->pos[1] += p->type->yoff;
        p->pos[1] += p->hover;
        p->taken = 0;
    }
    ResetGroups(m);
    PickupTrack* e = lbl_80430260;
    for (i = 0; i < 8; i++) {
        (e++)->frame = -1;
    }
}

/* Helper name unproven */
static inline void DrawPickup(int k) {
    Pickup* p = &lbl_8055E354->objs.data[k];
    if (p->type && p->type->handle && !p->taken) {
        u32 col = p->type ? p->type->color : 0xFFFFFFFF;
        int o1 = fn_802C9994(col);
        u32 o2 = fn_802C9950(((col >> 24) >> 1) << 24 | (((col >> 16) & 0xFF) >> 1) << 16 |
                             (((col >> 8) & 0xFF) >> 1) << 8 | ((col & 0xFF) >> 1));
        SpinXform* x;
        fn_802C9900((f32)(col >> 24) / 255.0f);
        x = &lbl_8042FF60[((s32)p->type / 12) & 15];
        x->pos[0] = p->pos[0];
        x->pos[1] = p->pos[1];
        x->pos[2] = p->pos[2];
        fn_802C744C(p->type->handle, x);
        fn_802C9994(o1);
        fn_802C9950(o2);
        fn_802C9904();
    }
}

void fn_80168104(void) {
    PlainValMatrix* cam = fn_802C86DC();
    V2 c;
    PickupGroup* g;
    int i;
    int j;
    c.x = cam->origin.x;
    c.y = cam->origin.z;
    for (i = 0; i < lbl_8055E354->groups.count; i++) {
        g = &lbl_8055E354->groups.data[i];
        if (g->enabled) {
            if (g->hasBound) {
                V2 d;
                d.y = c.y - g->c.y;
                d.x = c.x - g->c.x;
                f32 len = (f32)sqrt(d.x * d.x + d.y * d.y);
                f32 r = g->radius;
                if (!(len - r < 600.0f)) {
                    continue;
                }
            }
            // The const count read is not shared with the body's group read (retail reloads the manager).
            for (j = 0; j < lbl_8055E354->GroupSize(i); j++) {
                DrawPickup(lbl_8055E354->groups.data[i].first + j);
            }
        }
    }
}

/* Helper name unproven */
static inline void RefreshPickupGroup(PickupObjMan* m, PickupGroup* g) {
    int j;
    g->done = 1;
    for (j = 0; j < g->count; j++) {
        if (m->objs.data[g->first + j].Live()) {
            g->done = 0;
            break;
        }
    }
}

void fn_80168328(void) {
    PickupObjMan* m = lbl_8055E354;
    struct {
        int i;
        PickupGroup* group;
    } scan;
    fn_801678D8();
    for (scan.i = 0; scan.i < m->groups.count; scan.i++) {
        scan.group = &m->groups.data[scan.i];
        if (!scan.group->done) {
            RefreshPickupGroup(m, scan.group);
        }
    }
}


static inline void RotVec(f32* out, const f32* m, const f32* in) {
    f32 x = Dot3(in[0], m[0], in[1], m[1], in[2], m[2]);
    f32 y = Dot3(in[0], m[3], in[1], m[4], in[2], m[5]);
    f32 z = Dot3(in[0], m[6], in[1], m[7], in[2], m[8]);
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

// Helper names unproven: the size is an inline argument (target loads it before the compare).
static inline f32 LoEdge(f32 v, f32 size) { return MIN(v, 0.0f) - 1.1f * size; }
static inline f32 HiEdge(f32 v, f32 size) { f32 m = MAX(v, 0.0f); return m + 1.1f * size; }
/* Helper name unproven: out = a - b. */
static inline void SubVec(f32* out, const f32* a, const f32* b) {
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

PickupCounts fn_801683F4(int player) {
    PickupCounts res;
    RaceCarRec* rec;
    memset(&res, 0, sizeof(res));
    rec = fn_8017960C(player);
    if (lbl_8055E3C4 - 1 == lbl_80430260[player].frame) {
        int done = 0;
        f32 r = 0.0f;
        V2 pos;
        V2 lo;
        V2 hi;
        SphereGroup* car;
        int i;
        pos.x = rec->mtx.pos.x;
        pos.y = rec->mtx.pos.z;
        lo.x = 0.0f;
        lo.y = 0.0f;
        hi.x = 0.0f;
        hi.y = 0.0f;
        car = rec->nAdded > 0 ? (SphereGroup*)rec->sub[0] : 0;
        if (car) {
            f32 l[3];
            BoxShape* dims;
            SubVec(l, lbl_80430260[player].pos, &rec->mtx.pos.x);
            RotVec(l, &rec->mtx.rot.x.x, l);
            dims = (BoxShape*)car->child;
            f32 x = l[0];
            f32 w = dims->half.x;
            lo.x = LoEdge(x, w);
            lo.y = LoEdge(l[2], dims->half.z);
            hi.x = HiEdge(l[0], dims->half.x);
            const f32 edgeLen = dims->half.z;
            f32 upper = MAX(l[2], 0.0f);
            const f32 pad = 1.1f * edgeLen;
            const f32 len = dims->half.z;
            const f32 wid = dims->half.x;
            hi.y = upper + pad;
            const f32 lengthSquared = len * len;
            const f32 widthSquared = wid * wid;
            const f32 radiusSquared = widthSquared + lengthSquared;
            r = SqrtF(radiusSquared);
        }
        for (i = 0; i < lbl_8055E354->groups.count; i++) {
            PickupGroup* g = &lbl_8055E354->groups.data[i];
            if (g->done) {
                done++;
            } else if (g->enabled) {
                int j;
                if (g->hasBound) {
                    V2 d;
                    d.y = pos.y - g->c.y;
                    d.x = pos.x - g->c.x;
                    if (!((f32)sqrt(d.x * d.x + d.y * d.y) < r + g->radius)) {
                        continue;
                    }
                }
                {
                    int j;
                    for (j = 0; j < g->count; j++) {
                        if (lbl_8055E354->objs.data[lbl_8055E354->groups.data[i].first + j].Live()) {
                            Pickup* p = &lbl_8055E354->objs.data[lbl_8055E354->groups.data[i].first + j];
                            f32 l[3];
                            f32 rad;
                            SubVec(l, p->pos, &rec->mtx.pos.x);
                            RotVec(l, &rec->mtx.rot.x.x, l);
                            rad = p->type ? p->type->radius : 0.0f;
                            if (l[0] + rad > lo.x && l[0] - rad < hi.x && l[2] + rad > lo.y && l[2] - rad < hi.y) {
                                p->taken = 1;
                                res.n[p->type ? p->type->type : 6]++;
                                break;
                            }
                        }
                    }
                }
            }
        }
        res.n[5] = done;
    }
    lbl_80430260[player].pos[0] = rec->mtx.pos.x;
    lbl_80430260[player].pos[1] = rec->mtx.pos.y;
    lbl_80430260[player].pos[2] = rec->mtx.pos.z;
    lbl_80430260[player].frame = lbl_8055E3C4;
    return res;
}

void fn_801688B4(int id) { lbl_8055E354->EnableGroups(id); }

void fn_801688FC(int id) {
    lbl_8055E354->DisableGroups(id);
}

}  // extern "C"

static inline V2 Lerp2(const V2& a, const V2& b, f32 t) {
    V2 r;
    r.y = a.y + t * (b.y - a.y);
    r.x = a.x + t * (b.x - a.x);
    return r;
}

/* Helper name unproven: lerp of two points given as components. */
static inline V2 LerpC(f32 ax, f32 bx, f32 ay, f32 by, f32 t) {
    V2 r;
    r.y = ay + t * (by - ay);
    r.x = ax + t * (bx - ax);
    return r;
}

/* Helper name unproven: lerp of two points given as components, y then x into locals. */
static inline V2 LerpCL(f32 ax, f32 bx, f32 ay, f32 by, f32 t) {
    V2 r;
    f32 x;
    f32 y;
    y = ay + t * (by - ay);
    x = ax + t * (bx - ax);
    r.x = x;
    r.y = y;
    return r;
}

/* Helper name unproven: distance between two points given as components. */
static inline f32 DistC(f32 ax, f32 ay, f32 bx, f32 by) {
    V2 d;
    d.y = by - ay;
    d.x = bx - ax;
    return sqrt(d.x * d.x + d.y * d.y);
}

static inline f32 Dist(const BoundPt* a, const BoundPt* b) {
    V2 d;
    d.y = b->y - a->y;
    d.x = b->x - a->x;
    return sqrt(d.x * d.x + d.y * d.y);
}

inline int CoinStripPickupMaker::Match(const char* name) {
    const char* p = "coin_strip";
    return strncasecmp(name, p, strlen(p)) == 0;
}

inline int CoinStripPickupMaker::Make(ValueNode* n, PickupObjMan* m, const f32* params) {
    const char* pre;
    StripName* s;
    BoundPt* seg;
    int ty;
    s32* rt;
    Bound* b;
    bool rainbow;
    int count;
    int id;
    f32 len;
    int steps;
    f32 spacing;
    int limit;
    int k;
    int type;
    if (!Match(n->GetName())) {
        fn_802E30C8("CoinStripPickupMaker: table name \"%s\" is not a match", n->GetName());
        return 0;
    }
    b = ParseBoundPoints(n);
    if (b->n < 2) {
        fn_802E30C8("CoinStripPickupMaker: bound for table \"%s\" has less than two points", n->GetName());
        fn_80128658(b);
        return 0;
    }
    rainbow = strcasecmp(n->GetName(), "coin_strip_rainbow") == 0;
    count = 1;
    id = -1;
    type = 6;
    if (rainbow) {
        count = 5;
    } else {
        StripTable names = lbl_802F94B8;
        for (s = names.e; s->type != 6; s++) {
            pre = s->prefix;
            if (strncasecmp(n->GetName(), pre, strlen(pre)) == 0) {
                break;
            }
        }
        if (!s) {
            fn_802E30C8("CoinStrip: table name \"%s\" doesn't make much sense to me!", n->GetName());
            type = 1;
        } else {
            sscanf(n->GetName(), s->fmt, &count, &id);
            type = s->type;
        }
    }
    len = 0.0f;
    limit = b->n;
    for (k = 1; k < limit; k++) {
        len += Dist(&b->pts[k - 1], &b->pts[k]);
    }
    {
        int s = (int)(len / params[1]);
        steps = s > 1 ? s : 1;
    }
    spacing = len / (f32)steps;
    m->BeginGroup(b, id);
    {
        RainbowTable rainbowTypes = {{1, 2, 3, 2, 1}};
        f32 along = 0.0f;
        int last;
        seg = b->pts;
        int si = 1;
        int i;
        int c;
        for (i = 0; i <= steps; i++) {
            last = b->n - 1;
            f32 t;
            V2 dir;
            f32 inv;
            f32 d;
            while (si < last && (d = Dist(&seg[0], &seg[1])) < along) {
                along -= d;
                seg++;
                si++;
            }
            t = along / Dist(&seg[0], &seg[1]);
            if (1.0f < t) {
                t = 1.0f;
            }
            dir.x = seg[1].x - seg[0].x;
            dir.y = seg[1].y - seg[0].y;
            // The unit normal of the segment. Retail has dir, perp and base on the stack and no third vector; perp is
            // copy-initialised from dir (an 8-byte lfd/stfd move).
            V2 perp = dir;
            V2 base;
            f32 x = perp.x;
            perp.x = perp.y;
            perp.y = -x;
            inv = 1.0f / (f32)sqrt(Len2(perp.x, perp.y));
            perp.x *= inv;
            perp.y *= inv;
            base.x = seg[0].x + dir.x * t;
            base.y = seg[0].y + dir.y * t;
            rt = rainbowTypes.t;
            for (c = 0; c < count; c++) {
                f32 off = params[2] * (0.5f + ((f32)c - 0.5f * (f32)count));
                V2 p;
                p.x = base.x + perp.x * off;
                p.y = base.y + perp.y * off;
                if (rainbow) {
                    ty = *rt;
                } else {
                    ty = type;
                }
                m->Add(ty, p, 0.0f);
                rt++;
            }
            along += spacing;
        }
    }
    m->grouping = 0;
    fn_80128658(b);
    return 1;
}

inline int CoinBoxPickupMaker::Match(const char* name) {
    const char* p = "coin_box";
    return strncasecmp(name, p, strlen(p)) == 0;
}

extern "C" {

static inline int fn_801698B8(int j, int i, int ny, int nx) {
    int lo;
    int hi;
    int v;
    if (j > ny - j) {
        j = ny - j;
    }
    if (i > nx - i) {
        i = nx - i;
    }
    lo = i < j ? i : j;
    hi = i > j ? i : j;
    v = hi + lo / 2;
    if (v < 3) {
        return 3;
    }
    int r = 1;
    if (v < 5) {
        r = 2;
    }
    return r;
}

static inline int fn_80169928(int j, int i, int ny, int nx) {
    if (i > nx - i) {
        i = nx - i;
    }
    if (j > ny - j) {
        j = ny - j;
    }
    if (i < j) {
        j = i;
    }
    int r;
    if (j > 2) {
        return 3;
    }
    r = 1;
    if (j > 1) {
        r = 2;
    }
    return r;
}

}  // extern "C"

inline int CoinBoxPickupMaker::Make(ValueNode* n, PickupObjMan* m, const f32* params) {
    f32 off;
    Bound* b;
    int np;
    f32 e[4];
    int a;
    int i0;
    int i2;
    f32 w;
    int nx;
    f32 rest;
    int (*pick)(int, int, int, int);
    int i;
    if (!Match(n->GetName())) {
        fn_802E30C8("CoinBoxPickupMaker: table name \"%s\" is not a match", n->GetName());
        return 0;
    }
    b = ParseBoundPoints(n);
    np = b->n;
    if (np < 4 || np > 4) {
        fn_802E30C8("CoinBoxPickupMaker: bound %s has %d points, should have 4", n->GetName(), np);
        fn_80128658(b);
        return 0;
    }
    e[0] = Dist(&b->pts[1], &b->pts[0]);
    e[1] = Dist(&b->pts[1], &b->pts[2]);
    e[2] = Dist(&b->pts[3], &b->pts[2]);
    e[3] = Dist(&b->pts[3], &b->pts[0]);
    a = !(e[0] + e[2] > e[1] + e[3]);
    i2 = (a + 2) % 4;
    i0 = a % 4;
    w = 0.5f * (e[i0] + e[i2]);
    nx = 1;
    {
        int s = (int)(w / params[0]);
        if (s > 1) {
            nx = s;
        }
    }
    rest = w - (f32)nx * params[0];
    pick = fn_80169928;
    if (strcasecmp(n->GetName(), "coin_box_2") == 0) {
        pick = fn_801698B8;
    }
    m->BeginGroup(b, -1);
    for (i = 0; i <= nx; i++) {
        f32 t = (0.5f * rest + (f32)i * params[0]) / w;
        f32 l;
        int ny;
        int j;
        V2 pa = LerpC(b->pts[i0].x, b->pts[(a + 1) % 4].x, b->pts[i0].y, b->pts[(a + 1) % 4].y, t);
        V2 pb = LerpCL(b->pts[(a + 3) % 4].x, b->pts[i2].x, b->pts[(a + 3) % 4].y, b->pts[i2].y, t);
        l = DistC(pb.x, pb.y, pa.x, pa.y);
        ny = 1;
        {
            int s = (int)(l / params[0]);
            if (s > 1) {
                ny = s;
            }
        }
        off = l - (f32)ny * params[0];
        for (j = 0; j <= ny; j++) {
            f32 s = (0.5f * off + (f32)j * params[0]) / l;
            V2 pt = LerpC(pa.x, pb.x, pa.y, pb.y, s);
            m->Add(pick(j, i, ny, nx), pt, 0.0f);
        }
    }
    m->grouping = 0;
    fn_80128658(b);
    return 1;
}

inline int SinglesPickupMaker::Match(const char* name) {
    int r = 0;
    if (strncasecmp(name, "star", 4) == 0 || strncasecmp(name, "coin", 4) == 0) {
        r = 1;
    }
    return r;
}

inline int SinglesPickupMaker::Make(ValueNode* n, PickupObjMan* m, const f32* params) {
    int type;
    int id;
    Bound* b;
    int i;
    if (!Match(n->GetName())) {
        fn_802E30C8("SinglesPickupMaker: table name \"%s\" is not a match!", n->GetName());
        return 0;
    }
    if (strncasecmp("star", n->GetName(), 4) == 0) {
        type = 4;
    } else if (strncasecmp("coin", n->GetName(), 4) == 0) {
        type = 1;
    } else {
        fn_802E30C8("SinglesPickupMaker: can't find CoinAreaPickupType for table %s", n->GetName());
        return 0;
    }
    id = -1;
    if (type == 1) {
        sscanf(n->GetName(), "coin%d", &id);
    } else if (type == 4) {
        sscanf(n->GetName(), "star%d", &id);
    }
    b = ParseBoundPoints(n);
    m->BeginGroup(0, id);
    for (i = 0; i < b->n; i++) {
        m->Add(type, b->pts[i], 0.0f);
    }
    m->grouping = 0;
    fn_80128658(b);
    return 1;
}

inline int PoopPickupMaker::Match(const char* name) {
    const char* p = "poop";
    return strncasecmp(name, p, strlen(p)) == 0;
}

inline int PoopPickupMaker::Make(ValueNode* n, PickupObjMan* m, const f32* params) {
    int id = -1;
    int i;
    ValueNode* c;
    sscanf(n->GetName(), "poop_%d", &id);
    m->BeginGroup(0, id);
    for (i = 0; (c = n->GetChildAt(i)) != 0; i++) {
        f32 hit = c->GetFloat("hit");
        ValPoint loc = c->GetPoint("loc");
        m->Add(1, *(V2*)&loc, hit);
    }
    m->grouping = 0;
    return 1;
}
