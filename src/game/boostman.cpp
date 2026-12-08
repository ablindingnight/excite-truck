// Boost areas (0x801E0710-0x801E1874): the "BoostMan" race listener. It reads the event's booster
// file ("boosters.val"), turns each three-point ArenaBound into a quad laid along the ground (a grid of
// ground-snapped vertices), tells whether a car's wheels are on one, and draws the grids with the
// line/arrow textures in a per-player colour (yellow while boosting). Names are guesses apart from
// the strings.
#include "game/common.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/math_types.h"
#include "game/carbody.h"
#include "game/plainvec.h"
#include "game/mathutil.h"


extern "C" {
double sqrt(double x);
void DebugPrint(const char* fmt, ...);  // debug print
void* MemAllocType1(const char* tag, s32 size);  // MemAlloc
void MemFreeType1(void* p);                     // MemFree
ValueTable* TryLoadValueTable(const char* name);     // load value file, quiet
void FreeValueTable(ValueTable* t);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

class Vec2 : public V2 {
public:
    Vec2(void);
    Vec2(const V2& v) { *this = (const Vec2&)v; }
    Vec2& operator=(const Vec2& v);
};


#include "game/bound.h"

// One grid vertex of a boost area.
struct BoostVtx {
    void Emit(u32 c, int idx);
    void Draw(int idx);  /* Helper name unproven */
    Spot pos;   // offset 0x0
    u32 color;  // offset 0xC
    f32 u;      // offset 0x10
    f32 v;      // offset 0x14
};

struct BoostArea {
    BoostArea(void);
    ~BoostArea(void) { Free(); }
    void Build(Bound* b);
    int Index(int x, int y) const { return x * ny + y; }  /* Helper name unproven */
    BoostVtx* Vtx(int x, int y) {
        int k = x * ny + y;
        return &verts[k];
    }
    void Free(void) {
        if (bound) {
            MemFreeType1(bound);
            bound = 0;
            delete[] verts;
            verts = 0;
        }
    }
    Bound* bound;     // offset 0x0
    BoostVtx* verts;  // offset 0x4
    s32 nx;           // offset 0x8
    s32 ny;           // offset 0xC
    Spot center;      // offset 0x10
};

template <typename T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void);
    int Count(void);  // explicit specialisations below place the weak copies
    T* At(int i);
    int Size(void) const { return this->count; }  /* Helper name unproven */
    void RemoveAt(int i) {
        if (i >= 0 && i < this->count) {
            if (i != this->count - 1) {
                this->data[i] = this->data[this->count - 1];
            }
            this->count--;
        }
    }
    T storage[N];
};

// Explicit specialisations, defined further down (MWCC emits their bodies at the definition point).
template <>
inline FixedArr<BoostArea, 100>::FixedArr(void);
template <>
inline int FixedArr<BoostArea, 100>::Count(void);
template <>
inline BoostArea* FixedArr<BoostArea, 100>::At(int i);

struct PlayerBoost {
    void Reset(void);
    void Clear(void) {
        flag = 0;
        color0 = 0;
        color1 = 0;
        last = -1.0f;
        timer = 0.0f;
    }
    s32 car;     // offset 0x0
    u8 flag;     // offset 0x4
    f32 last;    // offset 0x8
    f32 timer;   // offset 0xC
    u32 color0;  // offset 0x10: arrows
    u32 color1;  // offset 0x14: lines
};

class IRaceListener {
public:
    IRaceListener(void);
    virtual void a0(void) = 0;
    virtual void a1(void) = 0;
    virtual void a2(void) = 0;
    virtual void a3(void) = 0;
    virtual void a4(void) = 0;
};

namespace {
class BoostMan;
}

extern "C" {
void AddPhysicsListener(IRaceListener* l);  // add race listener
void RemovePhysicsListener(IRaceListener* l);  // remove race listener
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
void BeginTexturedDrawWorld(s32 tex);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
void EndTexturedDraw(void);
void fn_80160B14(void* p);
void NormalizeVector(V2* v);
void CalculateVectorDifference(V2* r, const V2* a, const V2* b);
void ScaleVector2f(V2* r, const V2* a, f32 s);
void AddVector2D(V2* r, const V2* a, const V2* b);
f32 CalculateDistanceSquared(const V2* a, const V2* b);
Bound* ParseBoundPoints(ValueNode* n);
int IsPointInBound(Bound* b, f32 x, f32 y);
V2 CalculateBoundCenter(Bound* b);
f32 GetUndeformedGroundHeight(f32 x, f32 z);  // ground height
void GetGroundHeightAt(f32 x, f32 z, f32* y, int a);
u8* GetRaceCarRec(int car);
int GetViewCount(void);       // player views
int GetCurrentViewIndex(void);       // current view
int GetViewCar(int view);  // car of a view
void LoadBoosterAreas(BoostMan* m);
void RenderBoostArea(BoostArea* a, u32 color);
}

V2 LerpV2(const V2& a, const V2& b, f32 t);


namespace {
class BoostMan : public IRaceListener {
public:
    BoostMan(void) {
        int i;
        lines = LoadTextureByName("bstrlines.tex", 0);
        arrows = LoadTextureByName("bstrarrows.tex", 0);
        LoadBoosterAreas(this);
        // MATCHING-AID: through a pointer local the loop seeds pointers from the base; through this it indexes. The real form is unknown.
        BoostMan* m = this;
        for (i = 0; i < 4; i++) {
            m->cars[i] = -1;
            m->players[i].Reset();
        }
        AddPhysicsListener(this);
    }
    void Init(int i) {
        cars[i] = -1;
        players[i].Reset();
    }
    virtual void a0(void);
    virtual void a1(void);
    virtual void a2(void);
    virtual void a3(void);
    virtual void a4(void);
    virtual ~BoostMan(void);
    void Clear(void) {
        for (int i = 0; i < areas.count; i++) {
            areas.data[i].Free();
        }
        areas.count = 0;
    }

    s32 lines;                          // offset 0x4: texture
    s32 arrows;                         // offset 0x8: texture
    PlayerBoost players[4];             // offset 0xC
    s32 cars[4];                        // offset 0x6C
    FixedArr<BoostArea, 100> areas;  // offset 0x7C
};
}  // namespace

static inline void Vertex(const u32& c, int idx, const Spot& p, f32 u, f32 v) { f32 x = p.x; f32 y = p.y; f32 z = p.z; AddStripDrawVertex(x, y, z, u, v, c, idx); }

inline void BoostVtx::Draw(int idx) {
    Vertex(color, idx, pos, u, v);
}

inline void BoostVtx::Emit(u32 c, int idx) {
    color = c;
    Vertex(color, idx, pos, u, v);
}

ModuleTag lbl_8055EA08;
BoostMan* gBoostManager;

inline f32 Dist(const V2* a, const V2* b);
inline int Max(int a, int b);
inline void AddScaled(V2* r, const V2* a, f32 s, const V2* b);
inline f32 Dot(const V2* a, const V2* b);
inline Bound* NewBound(s32 n);

static inline void MulVec(V3* out, const V3* in, const Mat3* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->m[0][0], in->y, m->m[1][0], in->z, m->m[2][0]);
        f32 y = Dot3(in->x, m->m[0][1], in->y, m->m[1][1], in->z, m->m[2][1]);
        f32 z = Dot3(in->x, m->m[0][2], in->y, m->m[1][2], in->z, m->m[2][2]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->m[0][0], in->y, m->m[1][0], in->z, m->m[2][0]);
        out->y = Dot3(in->x, m->m[0][1], in->y, m->m[1][1], in->z, m->m[2][1]);
        out->z = Dot3(in->x, m->m[0][2], in->y, m->m[1][2], in->z, m->m[2][2]);
    }
}

static inline void SetVtx(BoostVtx* v, const V2* p) {
    v->pos.From((const Vec2&)*p);
    v->pos.y = GetUndeformedGroundHeight(v->pos.x, v->pos.z);
    GetGroundHeightAt(v->pos.x, v->pos.z, &v->pos.y, 0);
}


extern "C" {

void CreateBoostManager(void) {
    if (GetPhysicsRaceOpts()->type & 0x200000) {
        gBoostManager = new ("BoostMan") BoostMan();
    }
}

}  // extern "C"

inline void PlayerBoost::Reset(void) {
    car = -1;
    Clear();
}

/* Helper name unproven */
static inline int AddArea(BoostMan* m, ValueNode* n) {  /* Helper name unproven */
    BoostArea* a;
    Bound* b;
    int ok;
    a = &m->areas.data[m->areas.count++];
    b = ParseBoundPoints(n);
    ok = 0;
    if (b->n == 3) {
        int best = -1;
        int k;
        for (k = 0; k < b->n; k++) {
            if (best < 0 || CalculateDistanceSquared(&b->pts[best], &b->pts[best % b->n]) > CalculateDistanceSquared(&b->pts[k], &b->pts[k % b->n])) {
                best = k;
            }
        }
        Vec2 tip(b->pts[(best + 2) % b->n]);
        Vec2 mid;
        AddVector2D(&mid, &b->pts[best], &b->pts[(best + 1) % b->n]);
        ScaleVector2f(&mid, &mid, 0.5f);
        Vec2 dir;
        CalculateVectorDifference(&dir, &tip, &mid);
        NormalizeVector(&dir);
        Vec2 side;
        CalculateVectorDifference(&side, &b->pts[best], &mid);
        AddScaled(&side, &side, -Dot(&dir, &side), &dir);
        a->bound = NewBound(4);
        AddVector2D(&a->bound->pts[0], &mid, &side);
        AddScaled(&a->bound->pts[1], &mid, -1.0f, &side);
        AddScaled(&a->bound->pts[2], &tip, -1.0f, &side);
        AddVector2D(&a->bound->pts[3], &tip, &side);
        a->bound->n = 4;
        a->ny = Max(2, (int)((2.5f + Dist(&a->bound->pts[0], &a->bound->pts[1])) / 5.0f));
        a->nx = Max(2, (int)((2.5f + Dist(&a->bound->pts[1], &a->bound->pts[2])) / 5.0f));
        a->verts = new ("BoostArea_v") BoostVtx[a->ny * a->nx];
        int x;
        for (x = 0; x < a->nx; x++) {
            f32 s = (f32)x / (f32)(a->nx - 1);
            f32 t;
            Vec2 l(LerpV2(a->bound->pts[1], a->bound->pts[2], s));
            Vec2 r(LerpV2(a->bound->pts[0], a->bound->pts[3], s));
            int y;
            for (y = 0; y < a->ny; y++) {
                t = (f32)y / (f32)(a->ny - 1);
                Vec2 p(LerpV2(l, r, t));
                BoostVtx* vt = &a->verts[x * a->ny + y];
                SetVtx(vt, &p);
                vt->color = -1;
                vt->u = t;
                vt->v = 1.0f - s;
            }
        }
        NormalizeVector(&side);
        AddScaled(&a->bound->pts[0], &a->bound->pts[0], 1.0f, &side);
        AddScaled(&a->bound->pts[0], &a->bound->pts[0], -2.0f, &dir);
        AddScaled(&a->bound->pts[1], &a->bound->pts[1], -1.0f, &side);
        AddScaled(&a->bound->pts[1], &a->bound->pts[1], -2.0f, &dir);
        AddScaled(&a->bound->pts[2], &a->bound->pts[2], -1.0f, &side);
        AddScaled(&a->bound->pts[2], &a->bound->pts[2], 2.0f, &dir);
        AddScaled(&a->bound->pts[3], &a->bound->pts[3], 1.0f, &side);
        AddScaled(&a->bound->pts[3], &a->bound->pts[3], 2.0f, &dir);
        Vec2 c(CalculateBoundCenter(a->bound));
        a->center.From(c);
        a->center.y = GetUndeformedGroundHeight(a->center.x, a->center.z);
        ok = 1;
    } else {
        DebugPrint("BoostArea: table %s is not an ArenaBound with three points!", n->GetName());
    }
    fn_80160B14(b);
    return ok;
}

extern "C" {

void LoadBoosterAreas(BoostMan* m) {
    ValueTable* t;
    int i;
    ValueNode* n;
    const char* name = ((EventInfo*)GetEvent(GetPhysicsRaceOpts()->event))->node->GetString("booster_file", "boosters.val");
    t = TryLoadValueTable(name);
    if (t) {
        for (i = 0; (n = t->GetChild(i)) != 0; i++) {
            if (!AddArea(m, n)) {
                m->areas.RemoveAt(m->areas.Size() - 1);
            }
        }
        FreeValueTable(t);
    }
}

}  // extern "C"

inline int Max(int a, int b) { return b > a ? b : a; }

inline f32 Dist(const V2* a, const V2* b) {
    V2 d;
    d.y = a->y - b->y;
    d.x = a->x - b->x;
    return sqrt(d.x * d.x + d.y * d.y);
}

inline Bound* NewBound(s32 n) {
    Bound* b = (Bound*)MemAllocType1("arenabnd", n * sizeof(V2) + 8);
    b->cap = n;
    b->n = n;
    return b;
}

inline void AddScaled(V2* r, const V2* a, f32 s, const V2* b) {
    f32 x = a->x + b->x * s;
    f32 y = a->y + b->y * s;
    r->x = x;
    r->y = y;
}

inline f32 Dot(const V2* a, const V2* b) {
    f32 x;
    f32 y;
    y = b->y;
    x = b->x;
    return a->x * x + a->y * y;
}

template <>
inline FixedArr<BoostArea, 100>::FixedArr(void) : ArrayRef<BoostArea>(storage, 100) {}

inline BoostArea::BoostArea(void) {
    bound = 0;
    verts = 0;
}

inline IRaceListener::IRaceListener(void) {}

extern "C" {

static inline int InArea(BoostMan* m, CarBody* rec) {
    int hit;
    CbWheel* ws;
    int i;
    int j;
    ws = rec->wheels;
    for (i = 0; i < m->areas.count; i++) {
        for (j = 0; j < 4; j++) {
            V3 p = *(const V3*)ws[j].local;
            MulVec(&p, &p, (const Mat3*)&rec->mtx.rot);
            p.x += rec->mtx.pos.x;
            p.y += rec->mtx.pos.y;
            p.z += rec->mtx.pos.z;
            BoostArea* a = &m->areas.data[i];
            hit = 0;
            if (a->bound && IsPointInBound(a->bound, p.x, p.z)) {
                hit = 1;
            }
            if (hit) {
                return 1;
            }
        }
    }
    return 0;
}

int IsCarInBoostArea(int car) {
    BoostMan* m;
    int r;
    m = gBoostManager;
    r = m != 0;
    if (r) {
        r = InArea(m, (CarBody*)GetRaceCarRec(car));
    }
    return r;
}

void SetPlayerBoostFlag(int car, u8 on) {
    BoostMan* m = gBoostManager;
    if (m) {
        int i;
        for (i = 0; i < 4; i++) {
            if (car == m->players[i].car) {
                m->players[i].flag = on;
            }
        }
    }
}

static inline void DrawLines(BoostMan* m, PlayerBoost* p) {
    for (int i = 0; i < m->areas.Count(); i++) {
        RenderBoostArea(m->areas.At(i), p->color1);
    }
}

static inline void DrawArrows(BoostMan* m, PlayerBoost* p) {
    for (int i = 0; i < m->areas.Count(); i++) {
        RenderBoostArea(m->areas.At(i), p->color0);
    }
}

static inline void DrawView(BoostMan* m) {
    int view = GetCurrentViewIndex();
    m->cars[view] = GetViewCar(view);
    BeginTexturedDrawWorld(m->lines);
    DrawLines(m, &m->players[view]);
    EndTexturedDraw();
    BeginTexturedDrawWorld(m->arrows);
    DrawArrows(m, &m->players[view]);
    EndTexturedDraw();
}

void DrawBoostAreas(void) {
    BoostMan* m = gBoostManager;
    if (m) {
        DrawView(m);
    }
}

}  // extern "C"

template <>
inline int FixedArr<BoostArea, 100>::Count(void) {
    return this->count;
}

extern "C" {

void RenderBoostArea(BoostArea* a, u32 color) {
    if (a->bound) {
        int x;
        int i;
        BeginStripDraw(a->ny * ((a->nx - 1) * 2));
        for (i = 1; i < a->nx; i++) {
            int j;
            a->Vtx(i - 1, 0)->Emit(color, 0);
            a->Vtx(i, 0)->Emit(color, 0);
            x = i - 1;
            for (j = 1; j < a->ny; j++) {
                BoostVtx* vs = a->verts;
                BoostVtx* p = &vs[x * a->ny + j];
                int k = a->Index(x, j);
                p->color = color;
                p = &vs[k];
                p->Draw(1);
                a->Vtx(i, j)->Emit(color, 1);
            }
        }
        EndStripDraw();
    }
}

}  // extern "C"

template <>
inline BoostArea* FixedArr<BoostArea, 100>::At(int i) {
    return &this->data[i];
}

extern "C" {

void ClearBoostManager(void) {
    if (gBoostManager) {
        delete gBoostManager;
        gBoostManager = 0;
    }
}

}  // extern "C"

BoostMan::~BoostMan(void) {
    RemovePhysicsListener(this);
    Clear();
    if (lines != -2) {
        gxForgetTexture(lines);
        lines = -2;
    }
    if (arrows != -2) {
        gxForgetTexture(arrows);
        arrows = -2;
    }
}

void BoostMan::a0(void) {}

void BoostMan::a1(void) {}

void BoostMan::a2(void) {
    int i;
    for (i = 0; i < 4; i++) {
        cars[i] = -1;
        players[i].Reset();
    }
}

static inline int Boosting(u8* rec) {
    int r = 0;
    bool fast = ((CarBody*)rec)->f258C > 0.001f;
    if (fast && rec[0x259D]) {
        r = 1;
    }
    return r;
}

void BoostMan::a3(void) {
    int i;
    for (i = 0; i < GetViewCount(); i++) {
        int car = cars[i];
        if (car != players[i].car) {
            players[i].Reset();
            players[i].car = car;
        }
        if (players[i].car != -1) {
            u8* rec = GetRaceCarRec(players[i].car);
            int b = Boosting(rec);
            f32 speed = ((CarBody*)rec)->f258C;
            if (b && speed > players[i].last) {
                players[i].timer = 1.0f;
            } else {
                players[i].timer -= 0.016683351f / 1.5f;
            }
            players[i].last = speed;
            if (players[i].timer > 0.0f) {
                players[i].color1 = -1;
                players[i].color0 = 0xFFFFFF00;
            } else if (players[i].flag) {
                players[i].color1 = -1;
                players[i].color0 = 0xFFFF0000;
            } else {
                players[i].color1 = 0xFF7F7F7F;
                players[i].color0 = 0;
            }
        }
    }
}

void BoostMan::a4(void) {}

// Vec2's member-wise assignment, defined after its uses, so this unit calls the out-of-line weak copy (retail's kept
// copy is aiobst's).
inline Vec2& Vec2::operator=(const Vec2& v) {
    *(V2*)this = v;  // the base struct's word copy
    return *this;
}
