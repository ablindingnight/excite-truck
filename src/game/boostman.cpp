// Boost areas (0x801E0710-0x801E1874): the "BoostMan" race listener. It reads the event's booster
// file ("boosters.val"), turns each three-point ArenaBound into a quad laid along the ground (a grid of
// ground-snapped vertices), tells whether a car's wheels are on one, and draws the grids with the
// line/arrow textures in a per-player colour (yellow while boosting). Names are guesses apart from
// the strings.
// IsCarInBoostArea is the wheel test.
// Talks to: arenabnd (area shapes), ground, mrender and texture (drawing), the race rules (betarace).
#include "game/common.h"
#include "game/vecmul.h"
#include "game/mem.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/v2ops.h"
#include "game/lerpv2.h"
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/math_types.h"
#include "game/carbody.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include <math.h>

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);


#include "game/bound.h"

// One grid vertex of a boost area.
struct BoostVtx {
    void Emit(u32 draw_color, int idx);
    Spot pos;   // offset 0x0
    u32 color;  // offset 0xC
    f32 u;      // offset 0x10
    f32 v;      // offset 0x14
};

struct BoostArea {
    BoostArea(void) {
        bound = 0;
        verts = 0;
    }
    ~BoostArea(void) { Free(); }
    int Index(int x, int y) const { return x * ny + y; }  // Grid index shared by construction and rendering.
    BoostVtx* Vtx(int x, int y) {
        return &verts[Index(x, y)];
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
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    int Count(void);  // explicit specialisations below place the weak copies
    T* At(int i);
    int Size(void) const { return this->count; }  /* Helper name unproven */
    T storage[N];
};

// Explicit specialisations, defined further down (MWCC emits their bodies at the definition point).
template <>
inline int FixedArr<BoostArea, 100>::Count(void);
template <>
inline BoostArea* FixedArr<BoostArea, 100>::At(int i);

struct PlayerBoost {
    void Reset(void) {
        car = -1;
        Clear();
    }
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
    IRaceListener(void) {}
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
void fn_80160B14(void* p);
Bound* ParseBoundPoints(ValueNode* node);
int IsPointInBound(const Bound* b, f32 x, f32 y);
V2C CalculateBoundCenter(const Bound* b);
f32 GetUndeformedGroundHeight(f32 x, f32 z);  // ground height
u8* GetRaceCarRec(int car);
void RenderBoostArea(BoostArea* area, u32 color);
}

static inline void Vertex(u32 color, int idx, const Spot& position, f32 u, f32 v) { AddStripDrawVertex(position.x, position.y, position.z, u, v, color, idx); }


inline void BoostVtx::Emit(u32 draw_color, int idx) {
    color = draw_color;
    Vertex(color, idx, pos, u, v);
}

inline int Max(int a, int b) { return b > a ? b : a; }

inline f32 Dist(const V2* a, const V2* b) { return Distance2D(a, b); }

inline Bound* NewBound(s32 n) {
    Bound* bound = (Bound*)MemAlloc("arenabnd", n * sizeof(V2) + 8);
    bound->cap = n;
    bound->n = n;
    return bound;
}


namespace {
class BoostMan : public IRaceListener {
public:
    BoostMan(void) {
        int i;
        lines = LoadTextureByName("bstrlines.tex", 0);
        arrows = LoadTextureByName("bstrarrows.tex", 0);
        LoadAreas();
        for (i = 0; i < 4; i++) {
            cars[i] = -1;
            players[i].Reset();
        }
        AddPhysicsListener(this);
    }
    void LoadAreas(void);
    int AddArea(ValueNode* node);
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
/* Helper name unproven */
inline int BoostMan::AddArea(ValueNode* node) {
    BoostArea* area;
    Bound* b;
    int ok;
    area = &areas.data[areas.count++];
    b = ParseBoundPoints(node);
    ok = 0;
    if (b->n == 3) {
        int best = -1;
        int k;
        for (k = 0; k < b->n; k++) {
            if (best < 0 || CalculateDistanceSquared(&b->pts[best], &b->pts[best % b->n]) > CalculateDistanceSquared(&b->pts[k], &b->pts[k % b->n])) {
                best = k;
            }
        }
        V2C tip(b->pts[(best + 2) % b->n]);
        V2C mid;
        AddVector2D(&mid, &b->pts[best], &b->pts[(best + 1) % b->n]);
        ScaleVector2f(&mid, &mid, 0.5f);
        V2C dir;
        CalculateVectorDifference(&dir, &tip, &mid);
        NormalizeVector(&dir);
        V2C side;
        CalculateVectorDifference(&side, &b->pts[best], &mid);
        AddScaled(&side, &side, -Dot(&dir, &side), &dir);
        area->bound = NewBound(4);
        AddVector2D(&area->bound->pts[0], &mid, &side);
        AddScaled(&area->bound->pts[1], &mid, -1.0f, &side);
        AddScaled(&area->bound->pts[2], &tip, -1.0f, &side);
        AddVector2D(&area->bound->pts[3], &tip, &side);
        area->bound->n = 4;
        area->ny = Max(2, (int)((2.5f + Dist(&area->bound->pts[0], &area->bound->pts[1])) / 5.0f));
        area->nx = Max(2, (int)((2.5f + Dist(&area->bound->pts[1], &area->bound->pts[2])) / 5.0f));
        area->verts = new ("BoostArea_v") BoostVtx[area->ny * area->nx];
        int x;
        for (x = 0; x < area->nx; x++) {
            f32 s = (f32)x / (f32)(area->nx - 1);
            f32 t;
            V2C l(LerpV2(area->bound->pts[1], area->bound->pts[2], s));
            V2C r(LerpV2(area->bound->pts[0], area->bound->pts[3], s));
            int y;
            for (y = 0; y < area->ny; y++) {
                t = (f32)y / (f32)(area->ny - 1);
                V2C p(LerpV2(l, r, t));
                BoostVtx* vertex = &area->verts[x * area->ny + y];
                vertex->pos.From(p);
                vertex->pos.y = GetUndeformedGroundHeight(vertex->pos.x, vertex->pos.z);
                GetGroundHeightAt(vertex->pos.x, vertex->pos.z, &vertex->pos.y, 0);
                vertex->color = -1;
                vertex->u = t;
                vertex->v = 1.0f - s;
            }
        }
        NormalizeVector(&side);
        AddScaled(&area->bound->pts[0], &area->bound->pts[0], 1.0f, &side);
        AddScaled(&area->bound->pts[0], &area->bound->pts[0], -2.0f, &dir);
        AddScaled(&area->bound->pts[1], &area->bound->pts[1], -1.0f, &side);
        AddScaled(&area->bound->pts[1], &area->bound->pts[1], -2.0f, &dir);
        AddScaled(&area->bound->pts[2], &area->bound->pts[2], -1.0f, &side);
        AddScaled(&area->bound->pts[2], &area->bound->pts[2], 2.0f, &dir);
        AddScaled(&area->bound->pts[3], &area->bound->pts[3], 1.0f, &side);
        AddScaled(&area->bound->pts[3], &area->bound->pts[3], 2.0f, &dir);
        V2C c(CalculateBoundCenter(area->bound));
        area->center.From(c);
        area->center.y = GetUndeformedGroundHeight(area->center.x, area->center.z);
        ok = 1;
    } else {
        DebugPrint("BoostArea: table %s is not an ArenaBound with three points!", node->GetName());
    }
    fn_80160B14(b);
    return ok;
}

inline void BoostMan::LoadAreas(void) {
    ValueTable* table;
    int i;
    ValueNode* node;
    const char* name = GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("booster_file", "boosters.val");
    table = TryLoadValueTable(name);
    if (table) {
        for (i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (!AddArea(node)) {
                areas.RemoveAt(areas.Size() - 1);
            }
        }
        FreeValueTable(table);
    }
}
}  // namespace

BoostMan* gBoostManager;

extern "C" {

void CreateBoostManager(void) {
    if (GetPhysicsRaceOpts()->type & 0x200000) {
        gBoostManager = new ("BoostMan") BoostMan();
    }
}

}  // extern "C"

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
            MulVecM(&p, &p, &rec->mtx.rot);
            p.x += rec->mtx.pos.x;
            p.y += rec->mtx.pos.y;
            p.z += rec->mtx.pos.z;
            BoostArea* area = &m->areas.data[i];
            hit = 0;
            if (area->bound && IsPointInBound(area->bound, p.x, p.z)) {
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

static inline void DrawView(BoostMan* m) {
    int view = GetCurrentViewIndex();
    m->cars[view] = GetViewCar(view);
    BeginTexturedDrawWorld(m->lines);
    for (int i = 0; i < m->areas.Count(); i++) {
        RenderBoostArea(m->areas.At(i), m->players[view].color1);
    }
    EndTexturedDraw();
    BeginTexturedDrawWorld(m->arrows);
    for (int i = 0; i < m->areas.Count(); i++) {
        RenderBoostArea(m->areas.At(i), m->players[view].color0);
    }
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

void RenderBoostArea(BoostArea* area, u32 color) {
    if (area->bound) {
        int x;
        int i;
        BeginStripDraw(area->ny * ((area->nx - 1) * 2));
        for (i = 1; i < area->nx; i++) {
            int j;
            area->Vtx(i - 1, 0)->Emit(color, 0);
            area->Vtx(i, 0)->Emit(color, 0);
            x = i - 1;
            for (j = 1; j < area->ny; j++) {
                BoostVtx* vertices = area->verts;
                BoostVtx* vertex = &vertices[x * area->ny + j];
                int k = area->Index(x, j);
                vertex->color = color;
                vertex = &vertices[k];
                Vertex(vertex->color, 1, vertex->pos, vertex->u, vertex->v);
                area->Vtx(i, j)->Emit(color, 1);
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

static inline int Boosting(const CarBody* rec) {
    int r = 0;
    bool fast = rec->IsBoosting();
    if (fast && rec->driveBoostActive) {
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
            int boosting = Boosting((CarBody*)rec);
            f32 speed = ((CarBody*)rec)->boostTime;
            if (boosting && speed > players[i].last) {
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
