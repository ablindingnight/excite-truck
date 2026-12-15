// Fabric meshes (0x801F4CD8-0x801F7A0C, "mesh"): cloth flags and banners simulated as Verlet
// particle grids with distance sticks and pinned anchors. Uniform meshes share the global wind,
// non-uniform meshes ("flag") get a random per-particle wind field, and manual meshes are added from
// a value table. FabricTMH is the track model handler that creates them from track objects. Names
// are guesses apart from the strings.
// Talks to: world, trkefx, efxman, mrender, texture, base64.
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/common.h"
#include "game/efxman.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/log.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/moduletag.h"
#include "game/rmtx.h"
#include "game/vec3_init.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include <math.h>

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);


// One corner of a fabric quad (0x18).
struct FabricCorner {
    PVec pos;   // offset 0x0
    u32 color;  // offset 0xC
    f32 u;      // offset 0x10
    f32 v;      // offset 0x14
};

struct Quad {
    FabricCorner c[4];     // offset 0x0: ul, ur, ll, lr
    f32 colDensity;  // offset 0x60
    f32 rowDensity;  // offset 0x64
};

struct Stick {
    u16 a;     // offset 0x0
    u16 b;     // offset 0x2
    f32 rest;  // offset 0x4
};

struct Anchor {
    Anchor(void);
    u16 index;  // offset 0x0
    PVec pos;   // offset 0x4
};

struct DrawVert {
    f32 u;      // offset 0x0
    f32 v;      // offset 0x4
    u32 color;  // offset 0x8
};

struct Fabric {
    Vec3Storage* verts;      // offset 0x0
    Vec3Storage* cur;        // offset 0x4
    Vec3Storage* prev;       // offset 0x8
    DrawVert* draw;   // offset 0xC
    s32 count;        // offset 0x10
    Stick* sticks;    // offset 0x14
    s32 numSticks;    // offset 0x18
    Anchor* anchors;  // offset 0x1C
    s32 numAnchors;   // offset 0x20
    void* tex;        // offset 0x24
    f32 lod;          // offset 0x28
    s32 cols;         // offset 0x2C
    s32 rows;         // offset 0x30
    s32 id;           // offset 0x34
    u8 visible;       // offset 0x38
    f32 gravity;      // offset 0x3C
    f32 wind;         // offset 0x40
    f32 drag;         // offset 0x44
};

struct WindFabric {
    Fabric f;     // offset 0x0
    PVec random;  // offset 0x48
};

#include "game/tobj.h"

// Track object data for a fabric: corner records indexed by the three corner fields.
struct FabricData {
    u8 pad0[0x10];
    FabricCorner corners[3];  // offset 0x10
    s32 indices[3];  // offset 0x58
};

class UniformFabricMan {
public:
    UniformFabricMan(void);
    ~UniformFabricMan(void);
    void Update(void* ctx);
    void Draw(void);
    void Add(Quad* quad, void* tex, ValueNode* node, s32 id);

    Fabric fabrics[32];  // offset 0x0
    s32 count;           // offset 0x900
};

class NonUniformFabricMan {
public:
    NonUniformFabricMan(void);
    ~NonUniformFabricMan(void);
    void Update(void* ctx);
    void Draw(void);
    void Add(Quad* quad, void* tex, ValueNode* node, s32 id);

    WindFabric fabrics[8];  // offset 0x0
    s32 count;              // offset 0x2A0
};

class ManualFabricMan {
public:
    ManualFabricMan(void);
    ~ManualFabricMan(void);
    void Update(void);
    void Draw(void);
    void Add(ValueNode* node, RMtx* frame);

    Fabric fabrics[4];  // offset 0x0
    s32 count;          // offset 0x120
};

// fabric keeps its dead weak TrackMod and TrackInst tables (zero blocks after its own; FACTS 2026-11-17 08:29).
#include "game/trackmod.h"
#include "game/trackinst.h"

class UniformFabricInst : public TrackInst {
public:
    virtual ~UniformFabricInst(void);
    virtual void Update(void* ctx);
    virtual int Kind(void);
    virtual void Draw2(void* ctx);
};

class NonUniformFabricInst : public TrackInst {
public:
    virtual ~NonUniformFabricInst(void);
    virtual void Update(void* ctx);
    virtual int Kind(void);
    virtual void Draw2(void* ctx);
};

class FabricTMH : public TrackMod {
public:
    virtual ~FabricTMH(void);
    virtual void Swap(TObj* track_obj);
    virtual void Init(TObj* o);
    virtual void Draw(TObj* list);
    virtual void Add(void* scene, const TObj* track_obj, s32 id);
};

extern "C" {
int DecodeBase64String(u8* out, s32 size, const char* text);
void* LoadTextureByName(const char* name, int a);
void gxForgetTexture(void* tex);
void GetWindVelocity(PVec* out);
void GetWind(PVec* dir, f32* strength);
f32 SwapTexLodBias(f32 lod);
void BeginTexturedDrawWorld(void* tex);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int cont);
void EndStripDraw(void);
void EndTexturedDraw(void);
int IsMListPieceVisible(void* ctx, s32 id);
void AddMListObject(void* scene, TrackInst* inst);
void* GetImageRefName(void* model);
extern f32 __float_epsilon[];
}

UniformFabricMan* gUniformFabricManager;
NonUniformFabricMan* gNonUniformFabricManager;
ManualFabricMan* gManualFabricManager;
UniformFabricInst* gUniformFabricMLO;
NonUniformFabricInst* gNonUniformFabricMLO;

static const char* gFabricAnchorStyles[5] = {"top corners", "all corners", "top row", "left corners", "left column"};



static inline int ClampI(int v, int lo, int hi) {
    int a = v > lo ? v : lo;
    return a < hi ? a : hi;
}


extern "C" {

void InitFabricManagers(void) {
    gUniformFabricManager = new ("UniformFabricMan") UniformFabricMan;
    gNonUniformFabricManager = new ("NonUniformFabricMan") NonUniformFabricMan;
    gManualFabricManager = new ("ManualFabricMan") ManualFabricMan;
    gUniformFabricMLO = 0;
    gNonUniformFabricMLO = 0;
}

void FreeFabricManagers(void) {
    delete gManualFabricManager;
    gManualFabricManager = 0;
    delete gNonUniformFabricManager;
    gNonUniformFabricManager = 0;
    delete gUniformFabricManager;
    gUniformFabricManager = 0;
    gUniformFabricMLO = 0;
    gNonUniformFabricMLO = 0;
}

void UpdateManualFabric(void) { gManualFabricManager->Update(); }

void DrawManualFabric(void) { gManualFabricManager->Draw(); }

void AddManualFabric(const char* table, RMtx* frame) {
    ValueNode* node = FindTrackEffectNode(table);
    if (!node) {
        GamePanic("mesh: could not find table %s", table);
    }
    gManualFabricManager->Add(node, frame);
}

int ValidateAnchorStyle(const char* name) {
    u32 i;
    for (i = 0; i < 5; i++) {
        if (strcasecmp(name, gFabricAnchorStyles[i]) == 0) {
            return i + 1;
        }
    }
    GamePanic("mesh: invalid anchor style %s", name);
    return 0;
}

u32 ParseFabricFlags(ValueNode* node) {
    u32 flags = 0;
    if (node->GetBool("flag", 0)) {
        flags |= 1;
    }
    if (node->GetBool("career_win", 0)) {
        flags |= 2;
    }
    if (node->GetBool("rigid", 0)) {
        flags |= 4;
    }
    if ((flags & 1) && (flags & 4)) {
        GamePanic("mesh: flags can't be rigid");
    }
    return flags;
}

/* Helper name unproven: NodePoint (by-value wrapper, CalculateFabricCorner) */
static inline ValPoint NodePoint(ValueNode* node, const char* k) { return node->GetPoint(k); }
void CalculateFabricCorner(FabricCorner* out, ValueNode* node, const RMtx* frame) {
    PVec offset = node->GetVec3("offset");
    ValPoint uv = NodePoint(node, "uv");
    ValVec3 c = node->GetVec3Or("color", ValV3(1.0f, 1.0f, 1.0f));
    MulVecM(&out->pos, &offset, &frame->rot);
    out->pos.x += frame->pos.x;
    out->pos.y += frame->pos.y;
    out->pos.z += frame->pos.z;
    out->u = uv.x;
    out->v = uv.y;
    out->color = ARGB(0xFF, ClampByte(255.0f * c.x), ClampByte(255.0f * c.y), ClampByte(255.0f * c.z));
}

int GetBase64Value(ValueNode* node, const char* key, f32* out, int size) {
    int r = 0;
    if (node->Has(key)) {
        r = DecodeBase64String((u8*)out, size, node->GetValue(key));
    }
    return r;
}

void ValidateAndSetupQuadCorners(Quad* quad, ValueNode* node, const RMtx* frame) {
    if (!node->FindChild("ul") || !node->FindChild("ur") || !node->FindChild("ll") || !node->FindChild("lr")) {
        GamePanic("mesh: table %s is missing corner geometry");
    }
    CalculateFabricCorner(&quad->c[0], node->FindChild("ul"), frame);
    CalculateFabricCorner(&quad->c[1], node->FindChild("ur"), frame);
    CalculateFabricCorner(&quad->c[2], node->FindChild("ll"), frame);
    CalculateFabricCorner(&quad->c[3], node->FindChild("lr"), frame);
    if (!GetBase64Value(node, "col_density", &quad->colDensity, 4)) {
        quad->colDensity = 0.6f;
    }
    if (!GetBase64Value(node, "row_density", &quad->rowDensity, 4)) {
        quad->rowDensity = 0.6f;
    }
}

// Helper name unproven: one distance constraint between two particles.
static inline void SetStick(Stick* stick, const Vec3Storage* vertices, int a, int b) {
    stick->a = a;
    stick->b = b;
    stick->rest = PSVECSquareDistance(&vertices[a], &vertices[b]);
}
// PROVISIONAL: row-base scope and direct endpoint input ownership; exact code does not prove original source.
void BuildFabricSticks(Fabric* f) {
    Stick* s;
    int n;
    n = (f->rows - 1) * f->cols + f->rows * (f->cols - 1);
    s = new ("fabric sticks") Stick[n];
    int k = 0;
    for (int row_index = 0; row_index < f->rows; row_index++) {
        int row = row_index * f->cols;
        for (int column = 1; column < f->cols; column++) {
            int b = row + column;
            int a = b - 1;
            SetStick(&s[k++], f->cur, a, b);
        }
    }
    for (int column = 0; column < f->cols; column++) {
        for (int row_index = 1; row_index < f->rows; row_index++) {
            SetStick(&s[k++], f->cur, column + (row_index - 1) * f->cols, column + row_index * f->cols);
        }
    }
    f->sticks = s;
    f->numSticks = n;
}

// PROVISIONAL: indexed point component ownership; helper name/type/layout remain unproven.
static inline void SetAnchor(Anchor* anchor, const Vec3Storage* vertices, int vertex_index) {
    anchor->index = vertex_index;
    anchor->pos.x = vertices[vertex_index].x;
    anchor->pos.y = vertices[vertex_index].y;
    anchor->pos.z = vertices[vertex_index].z;
}

/* Helper name unproven */
static inline int AnchorCount(Fabric* f, int style) {
    int rows = f->rows;
    int cols = f->cols;
    int n;
    switch (style) {
    case 1:
    case 4:
        n = 2;
        break;
    case 2:
        n = 4;
        break;
    case 3:
        n = cols;
        break;
    case 5:
        n = rows;
        break;
    default:
        GamePanic("mesh: invalid anchor style %d", style);
        n = 0;
        break;
    }
    return n;
}

// PROVISIONAL: running output counter owns the first two anchors; source ownership remains unproven.
void InitializeFabricAnchors(Fabric* f, int style) {
    int n = AnchorCount(f, style);
    Anchor* a;
    int k;
    int i;
    a = new ("fabric anchors") Anchor[n];
    k = 0;
    switch (style) {
    case 2:
        SetAnchor(&a[k++], f->cur, (f->rows - 1) * f->cols);
        SetAnchor(&a[k++], f->cur, f->cols * f->rows - 1);
    case 1:
        SetAnchor(&a[k++], f->cur, 0);
        SetAnchor(&a[k++], f->cur, f->cols - 1);
        break;
    case 3:
        for (i = 0; i < f->cols; i++) {
            SetAnchor(&a[k++], f->cur, i);
        }
        break;
    case 4:
        SetAnchor(&a[0], f->cur, 0);
        SetAnchor(&a[1], f->cur, (f->rows - 1) * f->cols);
        break;
    case 5:
        for (i = 0; i < f->rows; i++) {
            SetAnchor(&a[k++], f->cur, f->cols * i);
        }
        break;
    default:
        GamePanic("mesh: invalid anchor style %d", style);
        break;
    }
    f->anchors = a;
    f->numAnchors = n;
}
}

Anchor::Anchor(void) {}


// PROVISIONAL: color input ownership and scalar helper boundaries are unproven.
// Earlier converted-start reference is superseded by the existing float Lerp helper.


// PROVISIONAL: real word inputs use start/end order; original API and scopes unproven.
static inline u32 LerpColor(u32 a,u32 b,f32 t) {
    u32 c;
    u8* pa = (u8*)&a;
    u8* pb = (u8*)&b;
    u8* pc = (u8*)&c;
    pc[0] = Lerp(pa[0], pb[0], t);
    pc[1] = Lerp(pa[1], pb[1], t);
    pc[2] = Lerp(pa[2], pb[2], t);
    pc[3] = Lerp(pa[3], pb[3], t);
    return c;
}



static inline void LerpVert(DrawVert* out, FabricCorner a, FabricCorner b, f32 t) {
    out->u = Lerp(a.u, b.u, t);
    out->v = Lerp(a.v, b.v, t);
    out->color = LerpColor(a.color,b.color,t);
}

static inline void LerpVert2(DrawVert* out, const DrawVert& a, const DrawVert& b, f32 t) {
    out->u = Lerp(a.u, b.u, t);
    out->v = Lerp(a.v, b.v, t);
    out->color = LerpColor(a.color,b.color,t);
}

// PROVISIONAL: direct position values and row-position construction order; original ownership unproven.
// PROVISIONAL: row vector declarations own storage before draw locals; source scopes unproven.
extern "C" void AllocFabricVerts(Fabric* f, const Quad* quad) {
    int n = f->rows * f->cols;
    int r;
    f->verts = new ("fabric verts") Vec3Storage[n * 2];
    f->cur = f->verts;
    f->prev = f->verts + n;
    f->draw = (DrawVert*)new ("fabric draw tab") u8[n * sizeof(DrawVert)];
    f->count = n;
    for (r = 0; r < f->rows; r++) {
        f32 t = (f32)r / (f32)(f->rows - 1);
        int c;
        const ValV3 lp(Lerp(quad->c[0].pos.x,quad->c[2].pos.x,t), Lerp(quad->c[0].pos.y,quad->c[2].pos.y,t), Lerp(quad->c[0].pos.z,quad->c[2].pos.z,t));
        const ValV3 rp(Lerp(quad->c[1].pos.x,quad->c[3].pos.x,t), Lerp(quad->c[1].pos.y,quad->c[3].pos.y,t), Lerp(quad->c[1].pos.z,quad->c[3].pos.z,t));
        DrawVert left_draw;
        DrawVert right_draw;
        LerpVert(&left_draw, quad->c[0], quad->c[2], t);
        LerpVert(&right_draw, quad->c[1], quad->c[3], t);
        for (c = 0; c < f->cols; c++) {
            f32 s = (f32)c / (f32)(f->cols - 1);
            int i = r * f->cols + c;
            ValV3 p(Lerp(lp.x,rp.x,s), Lerp(lp.y,rp.y,s), Lerp(lp.z,rp.z,s));
            Vec3Storage* prev_vertex = &f->prev[i];
            *(PVec*)prev_vertex = p;
            f->cur[i] = *prev_vertex;
            LerpVert2(&f->draw[i], left_draw, right_draw, s);
        }
    }
}

extern "C" {

void InitFabric(Fabric* f, const Quad* quad, const char* tex, int style, u32 flags) {
    f32 w = PSVECDistance(&quad->c[2].pos, &quad->c[3].pos);
    f32 h;
    f32 d;
    f32 umin;
    f32 umax;
    f32 vmin;
    f32 vmax;
    f32 span;
    d = PSVECDistance(&quad->c[0].pos, &quad->c[1].pos);
    if (d > w) {
        w = d;
    }
    h = PSVECDistance(&quad->c[1].pos, &quad->c[3].pos);
    d = PSVECDistance(&quad->c[0].pos, &quad->c[2].pos);
    if (d > h) {
        h = d;
    }
    if (flags & 4) {
        f->cols = 2;
        f->rows = 2;
    } else if (!(flags & 1)) {
        f->cols = ClampI((int)(w * quad->colDensity), 2, 8);
        f->rows = ClampI((int)(h * quad->rowDensity), 2, 4);
    } else {
        f->cols = ClampI((int)(3.0f * (w * quad->colDensity)), 2, 8);
        f->rows = ClampI((int)(3.0f * (h * quad->rowDensity)), 2, 4);
    }
    umin = MinF(quad->c[0].u, MinF(quad->c[1].u, MinF(quad->c[2].u, quad->c[3].u)));
    umax = MaxF(quad->c[0].u, MaxF(quad->c[1].u, MaxF(quad->c[2].u, quad->c[3].u)));
    vmin = MinF(quad->c[0].v, MinF(quad->c[1].v, MinF(quad->c[2].v, quad->c[3].v)));
    vmax = MaxF(quad->c[0].v, MaxF(quad->c[1].v, MaxF(quad->c[2].v, quad->c[3].v)));
    f->tex = LoadTextureByName(tex, 0);
    span = MaxF(AbsD(umax - umin), AbsD(vmax - vmin));
    f->lod = log2(span / MaxF(w, h));
    AllocFabricVerts(f, quad);
    BuildFabricSticks(f);
    InitializeFabricAnchors(f, style);
}

void FreeFabricVerts(Fabric* f) {
    delete[] (u8*)f->draw;
    delete[] f->verts;
}

void DeleteFabricResources(Fabric* f) {
    delete[] f->anchors;
    delete[] f->sticks;
    FreeFabricVerts(f);
    gxForgetTexture(f->tex);
}

// Verlet step with one force for every particle.
void IntegrateFabric(Fabric* f, const PVec* force, f32 drag) {
    f32 k1;
    PVec a;
    Vec3Storage* cur_vertex;
    Vec3Storage* prev_vertex;
    PVec t;
    f32 k2;
    int i;
    k2 = -(1.0f - drag);
    k1 = 2.0f - drag;
    TScale(&a, force, (1.0f / 60.0f) * (1.0f / 60.0f));
    for (i = 0; i < f->count; i++) {
        Vec3Storage* cur_vertex;
        cur_vertex = &f->cur[i];
        prev_vertex = &f->prev[i];
        t.x = a.x + cur_vertex->x * k1;
        t.y = a.y + cur_vertex->y * k1;
        t.z = a.z + cur_vertex->z * k1;
        prev_vertex->x = t.x + prev_vertex->x * k2;
        prev_vertex->y = t.y + prev_vertex->y * k2;
        prev_vertex->z = t.z + prev_vertex->z * k2;
    }
    {
        cur_vertex = f->cur;
        f->cur = f->prev;
        f->prev = cur_vertex;
    }
}

// Verlet step with a force per particle.
void IntegrateFabricVerlet(Fabric* f, const PVec* forces, f32 drag) {
    f32 k1 = 2.0f - drag;
    f32 k2 = -(1.0f - drag);
    f32 step = (1.0f / 60.0f) * (1.0f / 60.0f);
    PVec t;
    int i;
    for (i = 0; i < f->count; i++, forces++) {
        Vec3Storage* prev_vertex;
        Vec3Storage* cur_vertex = &f->cur[i];
        prev_vertex = &f->prev[i];
        TScale(&t, cur_vertex, k1);
        TAddSTo(&t, prev_vertex, k2);
        TAddS(prev_vertex, &t, forces, step);
    }
    {
        Vec3Storage* cur_vertex = f->cur;
        f->cur = f->prev;
        f->prev = cur_vertex;
    }
}

void RelaxFabricSticks(Fabric* f) {
    f32 dx;
    f32 half = 0.5f;
    f32 negativeHalf = -0.5f;
    int i;
    for (i = 0; i < f->numSticks; i++) {
        Stick* stick = &f->sticks[i];
        Vec3Storage* first_vertex = &f->cur[stick->a];
        Vec3Storage* second_vertex = &f->cur[stick->b];
        PVec d;
        f32 k;
        f32 kb;
        f32 ka;
        d.x = second_vertex->x - first_vertex->x;
        d.y = second_vertex->y - first_vertex->y;
        d.z = second_vertex->z - first_vertex->z;
        k = half - stick->rest / (stick->rest + PSVECDotProduct(&d, &d));
        ka = half * k;
        kb = negativeHalf * k;
        dx = d.x;
        first_vertex->x += dx * ka;
        first_vertex->y += d.y * ka;
        first_vertex->z += d.z * ka;
        second_vertex->x += d.x * kb;
        second_vertex->y += d.y * kb;
        second_vertex->z += d.z * kb;
    }
}

void UpdateFabricAnchors(Fabric* f) {
    int i;
    for (i = 0; i < f->numAnchors; i++) {
        Anchor* anchor = &f->anchors[i];
        f->cur[anchor->index].Set(anchor->pos);
    }
}

void GenerateFabricForces(PVec* out, int n, f32 gravity, f32 wind, const PVec* random) {
    f32 wind_speed = 0.0f;
    PVec dir;
    f32 wx;
    f32 wy;
    f32 wz;
    f32 rx;
    f32 ry;
    f32 rz;
    int i;
    GetWind(&dir, &wind_speed);
    wind_speed *= wind;
    wx = dir.x * wind_speed;
    wy = dir.y * wind_speed - gravity;
    wz = dir.z * wind_speed;
    rx = random->x * wind_speed;
    ry = random->y * wind_speed;
    rz = random->z * wind_speed;
    for (i = 0; i < n; i++, out++) {
        out->x = wx + EfxRandomFloat(-rx, rx);
        out->y = wy + EfxRandomFloat(-ry, ry);
        out->z = wz + EfxRandomFloat(-rz, rz);
    }
}

// Helper name unproven. Submit one vertex of the strip.
static inline void SubmitVertex(const DrawVert& vertex, const Vec3Storage& position, int column) {
    const f32 v = vertex.v;
    const f32 u = vertex.u;
    AddStripDrawVertex(position.x, position.y, position.z, u, v, vertex.color, column > 0);
}

void DrawFabricMesh(const Fabric* f) {
    f32 old = SwapTexLodBias(f->lod);
    BeginTexturedDrawWorld(f->tex);
    if (BeginStripDraw((f->rows - 1) * (f->cols * 2))) {
        int row_index;
        for (row_index = 1; row_index < f->rows; row_index++) {
            int column;
            for (column = 0; column < f->cols; column++) {
                int i = column + (row_index - 1) * f->cols;
                SubmitVertex(f->draw[i], f->cur[i], column);
                i = column + row_index * f->cols;
                SubmitVertex(f->draw[i], f->cur[i], column);
            }
        }
        EndStripDraw();
    }
    EndTexturedDraw();
    SwapTexLodBias(old);
}
}

UniformFabricMan::UniformFabricMan(void) {
    memset(fabrics, 0, sizeof(fabrics));
    count = 0;
}

UniformFabricMan::~UniformFabricMan(void) {
    int i;
    for (i = 0; i < count; i++) {
        DeleteFabricResources(&fabrics[i]);
    }
    count = 0;
}

static inline BOOL Paused(void) { return (f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]; }

void UniformFabricMan::Update(void* ctx) {
    f32 gravity;
    BOOL run = !Paused();
    Fabric* f = fabrics;
    int i;
    for (i = 0; i < count; f++, i++) {
        if (run) {
            f32 wind = f->wind;
            gravity = f->gravity;
            PVec force;
            PVec w;
            GetWindVelocity(&w);
            force.x = w.x * wind;
            force.y = w.y * wind;
            force.z = w.z * wind;
            force.y -= gravity;
            IntegrateFabric(f, &force, f->drag);
            RelaxFabricSticks(f);
            UpdateFabricAnchors(f);
        }
        f->visible = IsMListPieceVisible(ctx, f->id);
    }
}

void UniformFabricMan::Draw(void) {
    Fabric* f = fabrics;
    int i;
    for (i = 0; i < count; f++, i++) {
        if (f->visible) {
            DrawFabricMesh(f);
        }
    }
}

void UniformFabricMan::Add(Quad* quad, void* tex, ValueNode* node, s32 id) {
    Fabric* f;
    int style;
    if (count >= 32) {
        GamePanic("mesh: exceeded uniform fabric limit");
    }
    f = &fabrics[count];
    style = ValidateAnchorStyle(node->GetValue("anchor"));
    InitFabric(f, quad, (const char*)tex, style, ParseFabricFlags(node));
    f->id = id;
    f->visible = 1;
    f->gravity = 9.81f * node->GetFloat("gravity");
    f->wind = node->GetFloat("wind");
    f->drag = node->GetFloat("drag");
    count++;
}

NonUniformFabricMan::NonUniformFabricMan(void) {
    memset(fabrics, 0, sizeof(fabrics));
    count = 0;
}

NonUniformFabricMan::~NonUniformFabricMan(void) {
    int i;
    for (i = 0; i < count; i++) {
        DeleteFabricResources(&fabrics[i].f);
    }
    count = 0;
}

void NonUniformFabricMan::Update(void* ctx) {
    BOOL run = !Paused();
    WindFabric* f = fabrics;
    int i;
    for (i = 0; i < count; f++, i++) {
        if (run) {
            PVec forces[32];
            GenerateFabricForces(forces, f->f.count, f->f.gravity, f->f.wind, &f->random);
            IntegrateFabricVerlet(&f->f, forces, f->f.drag);
            RelaxFabricSticks(&f->f);
            UpdateFabricAnchors(&f->f);
        }
        f->f.visible = IsMListPieceVisible(ctx, f->f.id);
    }
}

void NonUniformFabricMan::Draw(void) {
    int i;
    for (i = 0; i < count; i++) {
        if (fabrics[i].f.visible) {
            DrawFabricMesh(&fabrics[i].f);
        }
    }
}

void NonUniformFabricMan::Add(Quad* quad, void* tex, ValueNode* node, s32 id) {
    WindFabric* f;
    int style;
    if (count >= 8) {
        GamePanic("mesh: exceeded non-uniform fabric limit");
    }
    f = &fabrics[count];
    style = ValidateAnchorStyle(node->GetValue("anchor"));
    InitFabric(&f->f, quad, (const char*)tex, style, ParseFabricFlags(node));
    f->f.id = id;
    f->f.visible = 1;
    f->f.gravity = 9.81f * node->GetFloat("gravity");
    f->f.wind = node->GetFloat("wind");
    f->f.drag = node->GetFloat("drag");
    {
        const ValVec3& r = node->GetVec3("random_wind");
        f->random.x = r.x;
        f->random.y = r.y;
        f->random.z = r.z;
    }
    count++;
}

ManualFabricMan::ManualFabricMan(void) {
    memset(fabrics, 0, sizeof(fabrics));
    count = 0;
}

ManualFabricMan::~ManualFabricMan(void) {
    int i;
    for (i = 0; i < count; i++) {
        DeleteFabricResources(&fabrics[i]);
    }
    count = 0;
}

void ManualFabricMan::Update(void) {
    f32 gravity;
    Fabric* f = fabrics;
    int i;
    for (i = 0; i < count; f++, i++) {
        f32 wind = f->wind;
        gravity = f->gravity;
        PVec force;
        PVec w;
        GetWindVelocity(&w);
        force.x = w.x * wind;
        force.y = w.y * wind;
        force.z = w.z * wind;
        force.y -= gravity;
        IntegrateFabric(f, &force, f->drag);
        RelaxFabricSticks(f);
        UpdateFabricAnchors(f);
    }
}

void ManualFabricMan::Draw(void) {
    Fabric* f = fabrics;
    int i;
    for (i = 0; i < count; f++, i++) {
        DrawFabricMesh(f);
    }
}

void ManualFabricMan::Add(ValueNode* node, RMtx* frame) {
    u32 flags;
    Fabric* f;
    const char* tex;
    int style;
    Quad quad;
    if (count >= 4) {
        GamePanic("mesh: exceeded manual fabric limit");
    }
    flags = ParseFabricFlags(node);
    if (flags & 1) {
        GamePanic("mesh: only uniform meshes can be added manually");
    }
    f = &fabrics[count];
    tex = node->GetValue("texture");
    style = ValidateAnchorStyle(node->GetValue("anchor"));
    ValidateAndSetupQuadCorners(&quad, node, frame);
    InitFabric(f, &quad, tex, style, flags);
    f->id = -1;
    f->visible = 1;
    f->gravity = 9.81f * node->GetFloat("gravity");
    f->wind = node->GetFloat("wind");
    f->drag = node->GetFloat("drag");
    count++;
}

void UniformFabricInst::Update(void* ctx) { gUniformFabricManager->Update(ctx); }

void UniformFabricInst::Draw2(void* ctx) { gUniformFabricManager->Draw(); }

void NonUniformFabricInst::Update(void* ctx) { gNonUniformFabricManager->Update(ctx); }

void NonUniformFabricInst::Draw2(void* ctx) { gNonUniformFabricManager->Draw(); }

extern "C" {

void ReadFabricQuad(Quad* quad, const void* data, ValueNode* node) {
    const FabricData* mesh = (const FabricData*)data;
    const FabricCorner& c0 = mesh->corners[mesh->indices[0]];
    quad->c[0] = c0;
    const FabricCorner& c1 = mesh->corners[mesh->indices[1]];
    quad->c[1] = c1;
    const FabricCorner& c2 = mesh->corners[mesh->indices[2]];
    quad->c[2] = c2;
    quad->c[3].pos.x = quad->c[2].pos.x + quad->c[1].pos.x;
    quad->c[3].pos.y = quad->c[2].pos.y + quad->c[1].pos.y;
    quad->c[3].pos.z = quad->c[2].pos.z + quad->c[1].pos.z;
    quad->c[3].pos.x -= quad->c[0].pos.x;
    quad->c[3].pos.y -= quad->c[0].pos.y;
    quad->c[3].pos.z -= quad->c[0].pos.z;
    quad->c[3].u = quad->c[1].u + quad->c[2].u - quad->c[0].u;
    quad->c[3].v = quad->c[1].v + quad->c[2].v - quad->c[0].v;
    quad->c[3].color = c1.color;
    if (!GetBase64Value(node, "col_density", &quad->colDensity, 4)) {
        quad->colDensity = 0.6f;
    }
    if (!GetBase64Value(node, "row_density", &quad->rowDensity, 4)) {
        quad->rowDensity = 0.6f;
    }
}

void AddFabricMesh(TObj* track_obj, const void* data, void* scene, s32 id) {
    ValueNode* node = FindTrackEffectNode((const char*)data);
    void* tex;
    Quad quad;
    if (!node) {
        GamePanic("mesh: could not find table %s", data);
    }
    tex = GetImageRefName(track_obj->models[1]);
    ReadFabricQuad(&quad, data, node);
    if (!(ParseFabricFlags(node) & 1)) {
        gUniformFabricManager->Add(&quad, tex, node, id);
        if (scene && !gUniformFabricMLO) {
            UniformFabricInst* inst = new ("uniformfabricMLO") UniformFabricInst;
            gUniformFabricMLO = inst;
            AddMListObject(scene, inst);
        }
    } else {
        gNonUniformFabricManager->Add(&quad, tex, node, id);
        if (scene && !gNonUniformFabricMLO) {
            NonUniformFabricInst* inst = new ("nonuniformMLO") NonUniformFabricInst;
            gNonUniformFabricMLO = inst;
            AddMListObject(scene, inst);
        }
    }
}
}

void FabricTMH::Swap(TObj* track_obj) {
    u8* bytes = (u8*)track_obj;
    SwapBytesN(bytes + 0x2C, 16);
    SwapVectorPairs(bytes + 0x3C, 3);
    SwapBytesN(bytes + 0x84, 12);
}

void FabricTMH::Init(TObj* o) {}

void FabricTMH::Add(void* scene, const TObj* track_obj, s32 id) { AddFabricMesh(const_cast<TObj*>(track_obj), track_obj->Data(), scene, id); }

extern "C" TrackMod* CreateFabricTMH(void) { return new ("FabricTMH") FabricTMH; }

FabricTMH::~FabricTMH(void) {}

NonUniformFabricInst::~NonUniformFabricInst(void) {}

UniformFabricInst::~UniformFabricInst(void) {}

int UniformFabricInst::Kind(void) { return 3; }

int NonUniformFabricInst::Kind(void) { return 3; }

void FabricTMH::Draw(TObj* list) {}
