// Unused: cloth flags and banners would move in the wind. The game prepares separate
// groups for track banners, track flags and banners attached to individual objects.
// All three need an "anchor" setting to identify the pinned points. No course supplies
// that setting or the track.grf file needed to draw cloth, even on individual objects.
// Runs but does nothing: the game updates the empty group for banners on individual objects.
// 1. For cloth built into the track, calculate the fourth corner from three corners
//    in the track model. For a banner on an individual object, read all four corners
//    from the effect settings and place them relative to that object.
// 2. Stretch a picture over a grid of points and pin the chosen corners or edge.
//    At each step, continue each point's previous motion with drag, gravity and wind.
//    Wind pushes the whole banner evenly. Each point on a flag gets its own random gust.
// 3. Move neighboring points back toward their original spacing, then restore pinned
//    points to their anchors. Cloth built into the track would move only while time
//    advances and draw only in visible track sections. Banners on individual objects
//    would keep moving even with time stopped and draw regardless of section visibility.
// Talks to: world, graf, trackobj, trkefx, efxman, mrender, texture and base64.
#include "game/mem.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/common.h"
#include "game/mlist.h"
#include "game/tvtx.h"
#include "game/v2.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/efxman.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rmtx.h"
#include "game/rvec.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include <math.h>
#include "game/base64.h"
#include "game/fabric.h"

struct Quad {
    TVtx c[4];     // offset 0x0: ul, ur, ll, lr
    // Unused: grid columns per unit of edge length (3 times that for a flag mesh), then clamped to 2..8.
    f32 colDensity;  // offset 0x60
    // Unused: grid rows per unit of edge length (3 times that for a flag mesh), then clamped to 2..4.
    f32 rowDensity;  // offset 0x64
};

struct Stick {
    // Unused: indices of the stick's two particles in cur.
    u16 a;     // offset 0x0
    u16 b;     // offset 0x2
    // Unused: their squared distance at setup, which each step pulls them back toward.
    f32 restSq;  // offset 0x4
};

struct Anchor {
    Anchor(void);
    // Unused: index in cur of the pinned particle.
    u16 index;  // offset 0x0
    // Unused: where it was at setup; each step puts it back there.
    ValVec3 pos;  // offset 0x4
};

struct DrawVert {
    f32 u;      // offset 0x0
    f32 v;      // offset 0x4
    u32 color;  // offset 0x8
};

namespace {

struct Fabric {
    int AnchorCount(int style);

    // Unused: one block of 2 * count positions, the two halves behind cur and prev.
    RVec3* verts;      // offset 0x0
    // Unused: particle positions, row by row (rows * cols); swapped with prev each step.
    RVec3* cur;        // offset 0x4
    // Unused: the last step's positions; the Verlet step writes the new ones here and swaps.
    RVec3* prev;       // offset 0x8
    // Unused: each particle's texture coordinates and colour, set once at setup.
    DrawVert* draw;   // offset 0xC
    // Unused: particles: rows * cols.
    s32 count;        // offset 0x10
    // Unused: sticks between row and column neighbours, no diagonals; numSticks of them.
    Stick* sticks;    // offset 0x14
    s32 numSticks;    // offset 0x18
    // Unused: the pinned particles, picked by the table's anchor style; numAnchors of them.
    Anchor* anchors;  // offset 0x1C
    s32 numAnchors;   // offset 0x20
    s32 tex;        // offset 0x24
    // Unused: texture LOD bias, log2(uv span / size); SwapTexLodBias ignores it, so it has no effect.
    f32 lod;          // offset 0x28
    // Unused: particles across, 2 to 8 (2 when rigid).
    s32 cols;         // offset 0x2C
    // Unused: particle rows, 2 to 4 (2 when rigid).
    s32 rows;         // offset 0x30
    // Unused: MList piece whose visibility sets visible; -1 (never read) for manual fabrics.
    s32 piece;        // offset 0x34
    // Unused: whether Draw draws it: 1 at setup, then the piece's visibility each Update; hidden ones still move.
    u8 visible;       // offset 0x38
    // Unused: downward acceleration: the node's "gravity", in g, times kGravity.
    f32 gravity;      // offset 0x3C
    // Unused: factor on the wind (the node's "wind").
    f32 wind;         // offset 0x40
    // Unused: share of each particle's velocity lost per step (the node's "drag").
    f32 drag;         // offset 0x44
};

}  // namespace

struct WindFabric {
    Fabric f;     // offset 0x0
    // Unused: each particle's force gets +- this times the wind speed, per axis (the node's "random_wind").
    ValVec3 random;  // offset 0x48
};

#include "game/tobj.h"
#include "game/vec3_inl.h"
#include "game/trackinst.h"

// A fabric track object's data: the mesh table's name (16 bytes), three corners, and three indices that pick
// the ul, ur and ll corners.
struct FabricData {
    char table[0x10];
    TVtx corners[3];  // offset 0x10
    s32 indices[3];  // offset 0x58
};

class UniformFabricMan {
public:
    UniformFabricMan(void);
    ~UniformFabricMan(void);
    void Update(MList* ctx);
    void Draw(void);
    void Add(Quad* quad, void* texName, ValueNode* node, s32 id);

    Fabric fabrics[32];  // offset 0x0
    // Always 0 in shipped play: a fabric needs an "anchor" key, which no value table has.
    s32 count;           // offset 0x900
};

class NonUniformFabricMan {
public:
    NonUniformFabricMan(void);
    ~NonUniformFabricMan(void);
    void Update(MList* ctx);
    void Draw(void);
    void Add(Quad* quad, void* texName, ValueNode* node, s32 id);

    WindFabric fabrics[8];  // offset 0x0
    // Always 0 in shipped play: a fabric needs an "anchor" key, which no value table has.
    s32 count;              // offset 0x2A0
};

class ManualFabricMan {
public:
    ManualFabricMan(void);
    ~ManualFabricMan(void);
    void Update(void);
    void Draw(void);
    void Add(ValueNode* node, const ValMatrix* frame);

    Fabric fabrics[4];  // offset 0x0
    // Always 0 in shipped play: a fabric needs an "anchor" key, which no value table has.
    s32 count;          // offset 0x120
};

#include "game/modelinfo.h"
#include "game/trackmod.h"

class UniformFabricInst : public TrackInst {
public:
    // Unused without a track graph. Would group the uniform fabric object with scene pass 3.
    virtual int DrawPass(void) { return 3; }
    virtual void Update(MList* ctx);
    virtual void Draw(MList* ctx);
};

class NonUniformFabricInst : public TrackInst {
public:
    // Unused pass selector for the nonuniform flag mesh object. Its scene list would draw it in pass 3.
    virtual int DrawPass(void) { return 3; }
    virtual void Update(MList* ctx);
    virtual void Draw(MList* ctx);
};

class FabricTMH : public TrackMod {
public:
    // Empty, unused handler draw. Fabric meshes would be drawn through scene instances.
    virtual void Draw(TObj* list) {}
    virtual void Swap(TObj* track_obj);
    virtual void Init(TObj* o);
    virtual void Add(MList* scene, const TObj* track_obj, s32 id);
};

UniformFabricMan* gUniformFabricManager;
NonUniformFabricMan* gNonUniformFabricManager;
ManualFabricMan* gManualFabricManager;
UniformFabricInst* gUniformFabricMLO;
NonUniformFabricInst* gNonUniformFabricMLO;

static const char* gFabricAnchorStyles[5] = {"top corners", "all corners", "top row", "left corners", "left column"};

// The anchor styles, gFabricAnchorStyles' order + 1 (ValidateAnchorStyle).
enum {
    kAnchorTopCorners = 1,
    kAnchorAllCorners,
    kAnchorTopRow,
    kAnchorLeftCorners,
    kAnchorLeftColumn
};

// The mesh table flags ParseFabricFlags reads ("flag", "career_win", "rigid").
enum {
    kFabricFlagMesh = 1,
    kFabricCareerWin = 2,
    kFabricRigid = 4
};



// Raises the value to at least lo, then limits the result to hi.
static inline int ClampI(int v, int lo, int hi) {
    int a = MaxI(v, lo);
    return MinI(a, hi);
}


// WorldBeginCommon creates all three fabric managers and clears the uniform
// and non-uniform MLO pointers.
void InitFabricManagers(void) {
    gUniformFabricManager = new ("UniformFabricMan") UniformFabricMan;
    gNonUniformFabricManager = new ("NonUniformFabricMan") NonUniformFabricMan;
    gManualFabricManager = new ("ManualFabricMan") ManualFabricMan;
    gUniformFabricMLO = 0;
    gNonUniformFabricMLO = 0;
}

// Deletes the three fabric managers and drops, without deleting, the two scene draw objects (WorldEndCommon calls it).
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

// Visits the manual fabric manager after wind updates. Its list stays empty on shipped tracks.
void UpdateManualFabric(void) { gManualFabricManager->Update(); }

// Unused manual fabric draw. Requires a track graph and a view without fixed near and far planes.
void DrawManualFabric(void) { gManualFabricManager->Draw(); }

// ObstacleObjDesc::Create adds manual fabric with the track effect node and
// placement frame. A missing node calls GamePanic.
void AddManualFabric(const char* table, const ValMatrix* frame) {
    ValueNode* node = FindTrackEffectNode(table);
    if (!node) {
        GamePanic("mesh: could not find table %s", table);
    }
    gManualFabricManager->Add(node, frame);
}

// Returns the anchor style called name as 1 to 5 in gFabricAnchorStyles' order ("top corners" first); others panic.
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

// Returns a mesh table's flags: 1 "flag" (a non-uniform mesh), 2 "career_win" (nothing tests it), 4 "rigid"
// (a 2x2 grid); "flag" with "rigid" panics.
u32 ParseFabricFlags(ValueNode* node) {
    u32 flags = 0;
    if (node->GetBool("flag", 0)) {
        flags |= kFabricFlagMesh;
    }
    if (node->GetBool("career_win", 0)) {
        flags |= kFabricCareerWin;
    }
    if (node->GetBool("rigid", 0)) {
        flags |= kFabricRigid;
    }
    if ((flags & kFabricFlagMesh) && (flags & kFabricRigid)) {
        GamePanic("mesh: flags can't be rigid");
    }
    return flags;
}

// Fills corner out from a corner table: "offset" placed by frame, "uv", and "color" (white when missing) at full alpha.
void CalculateFabricCorner(TVtx* out, ValueNode* node, const ValMatrix* frame) {
    ValVec3 offset = node->GetVec3("offset");
    V2C uv = node->GetPoint("uv");
    ValVec3 c = node->GetVec3Or("color", ValV3(1.0f, 1.0f, 1.0f));
    MulVecM(&out->pos, &offset, &frame->rot);
    AddVec3(&out->pos, out->pos, frame->pos);
    out->u = uv.x;
    out->v = uv.y;
    out->color = ARGB(0xFF, ClampByte(255.0f * c.x), ClampByte(255.0f * c.y), ClampByte(255.0f * c.z));
}

// ValidateAndSetupQuadCorners and ReadFabricQuad get the density decode
// result, or zero for a missing key.
int GetBase64Value(ValueNode* node, const char* key, f32* out, int size) {
    int r = 0;
    if (node->Has(key)) {
        r = DecodeBase64String(out, size, node->GetValue(key));
    }
    return r;
}

// Fills a manual fabric's quad: corners "ul", "ur", "ll" and "lr" placed by frame, then col_density and row_density
// (0.6 when missing); panics when a corner is missing.
void ValidateAndSetupQuadCorners(Quad* quad, ValueNode* node, const ValMatrix* frame) {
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

// One distance constraint between two particles.
static inline void SetStick(Stick* stick, const RVec3* vertices, int a, int b) {
    stick->a = a;
    stick->b = b;
    stick->restSq = PSVECSquareDistance(&vertices[a], &vertices[b]);
}
// Builds the grid's sticks: one between each pair of row neighbours, then one between each pair of column
// neighbours (no diagonals); restSq is the squared length.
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

// Records the anchor's vertex index and copies the vertex position at that index.
static inline void SetAnchor(Anchor* anchor, const RVec3* vertices, int vertex_index) {
    anchor->index = vertex_index;
    anchor->pos = vertices[vertex_index];
}

// The number of anchors InitializeFabricAnchors makes for an anchor style; a style other than 1-5 panics.
inline int Fabric::AnchorCount(int style) {
    int rows = this->rows;
    int cols = this->cols;
    int n;
    switch (style) {
    case kAnchorTopCorners:
    case kAnchorLeftCorners:
        n = 2;
        break;
    case kAnchorAllCorners:
        n = 4;
        break;
    case kAnchorTopRow:
        n = cols;
        break;
    case kAnchorLeftColumn:
        n = rows;
        break;
    default:
        GamePanic("mesh: invalid anchor style %d", style);
        n = 0;
        break;
    }
    return n;
}

// Pins the cloth corners or edges according to the selected anchor style.
void InitializeFabricAnchors(Fabric* f, int style) {
    int n = f->AnchorCount(style);
    Anchor* a;
    int k;
    int i;
    a = new ("fabric anchors") Anchor[n];
    k = 0;
    switch (style) {
    case kAnchorAllCorners:
        SetAnchor(&a[k++], f->cur, (f->rows - 1) * f->cols);
        SetAnchor(&a[k++], f->cur, f->cols * f->rows - 1);
    case kAnchorTopCorners:
        SetAnchor(&a[k++], f->cur, 0);
        SetAnchor(&a[k++], f->cur, f->cols - 1);
        break;
    case kAnchorTopRow:
        for (i = 0; i < f->cols; i++) {
            SetAnchor(&a[k++], f->cur, i);
        }
        break;
    case kAnchorLeftCorners:
        SetAnchor(&a[0], f->cur, 0);
        SetAnchor(&a[1], f->cur, (f->rows - 1) * f->cols);
        break;
    case kAnchorLeftColumn:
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

// Unused fabric anchor constructor. Leaves the attachment points for the style-specific setup to fill.
Anchor::Anchor(void) {}


// Linearly blends two packed 32-bit RGBA colors per byte channel.
static inline u32 LerpColor(u32 a, u32 b, f32 t) {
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


// Interpolates texture coordinates and color between two corners along one edge of the fabric.
static inline void LerpVert(DrawVert* out, TVtx a, TVtx b, f32 t) {
    out->u = Lerp(a.u, b.u, t);
    out->v = Lerp(a.v, b.v, t);
    out->color = LerpColor(a.color, b.color, t);
}

// Blends the two edge values across a fabric row to get each vertex's texture coordinates and color.
static inline void LerpVert2(DrawVert* out, const DrawVert& a, const DrawVert& b, f32 t) {
    out->u = Lerp(a.u, b.u, t);
    out->v = Lerp(a.v, b.v, t);
    out->color = LerpColor(a.color, b.color, t);
}

// Allocates cloth vertices and interpolates initial positions across the quad.
void AllocFabricVerts(Fabric* f, const Quad* quad) {
    int n = f->rows * f->cols;
    int r;
    f->verts = new ("fabric verts") RVec3[n * 2];
    f->cur = f->verts;
    f->prev = f->verts + n;
    f->draw = new ("fabric draw tab") DrawVert[n];
    f->count = n;
    for (r = 0; r < f->rows; r++) {
        f32 t = (f32)r / (f32)(f->rows - 1);
        int c;
        const ValV3 lp(Lerp(quad->c[0].pos.x, quad->c[2].pos.x, t), Lerp(quad->c[0].pos.y, quad->c[2].pos.y, t),
                       Lerp(quad->c[0].pos.z, quad->c[2].pos.z, t));
        const ValV3 rp(Lerp(quad->c[1].pos.x, quad->c[3].pos.x, t), Lerp(quad->c[1].pos.y, quad->c[3].pos.y, t),
                       Lerp(quad->c[1].pos.z, quad->c[3].pos.z, t));
        DrawVert left_draw;
        DrawVert right_draw;
        LerpVert(&left_draw, quad->c[0], quad->c[2], t);
        LerpVert(&right_draw, quad->c[1], quad->c[3], t);
        for (c = 0; c < f->cols; c++) {
            f32 s = (f32)c / (f32)(f->cols - 1);
            int i = r * f->cols + c;
            ValV3 p(Lerp(lp.x, rp.x, s), Lerp(lp.y, rp.y, s), Lerp(lp.z, rp.z, s));
            RVec3* prev_vertex = &f->prev[i];
            prev_vertex->Set(p);
            f->cur[i] = *prev_vertex;
            LerpVert2(&f->draw[i], left_draw, right_draw, s);
        }
    }
}

// Sets up fabric f on quad: a grid sized from the quad's edges and densities (2x2 when rigid), the tex texture, then
// its vertices, sticks and the anchors of style.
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
    if (flags & kFabricRigid) {
        f->cols = 2;
        f->rows = 2;
    } else if (!(flags & kFabricFlagMesh)) {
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

// Deletes the draw vertices and the shared array of current and previous fabric positions.
void FreeFabricVerts(Fabric* f) {
    delete[] f->draw;
    delete[] f->verts;
}

// Unused: would release a piece of cloth's pinned points, links between neighboring points, drawing data,
// vertices and texture. No course supplies the anchor settings needed to create cloth, so the lists of
// track banners, track flags and banners attached to objects all stay empty.
void DeleteFabricResources(Fabric* f) {
    delete[] f->anchors;
    delete[] f->sticks;
    FreeFabricVerts(f);
    gxForgetTexture(f->tex);
}

// Unused: no US course supplies the anchor settings for banners.
// A Verlet step would advance every point from its last two positions with drag and the same force on all points.
void IntegrateUniformFabric(Fabric* f, const ValVec3* force, f32 drag) {
    f32 k1;
    ValVec3 a;
    RVec3* prev_vertex;
    ValVec3 t;
    f32 k2;
    int i;
    k2 = -(1.0f - drag);
    k1 = 2.0f - drag;
    ScaleVector(&a, *force, (1.0f / 60.0f) * (1.0f / 60.0f));
    for (i = 0; i < f->count; i++) {
        RVec3* cur_vertex = &f->cur[i];
        prev_vertex = &f->prev[i];
        AddScaledVec3(&t, a, *cur_vertex, k1);
        AddScaledVec3(prev_vertex, t, *prev_vertex, k2);
    }
    RVec3* cur_vertex = f->cur;
    f->cur = f->prev;
    f->prev = cur_vertex;
}

// Verlet step with a force per particle.
void IntegrateNonUniformFabric(Fabric* f, const ValVec3* forces, f32 drag) {
    f32 k1 = 2.0f - drag;
    f32 k2 = -(1.0f - drag);
    f32 step = (1.0f / 60.0f) * (1.0f / 60.0f);
    ValVec3 t;
    int i;
    for (i = 0; i < f->count; i++, forces++) {
        RVec3* prev_vertex;
        RVec3* cur_vertex = &f->cur[i];
        prev_vertex = &f->prev[i];
        ScaleVector(&t, *cur_vertex, k1);
        AddScaledVec3(&t, t, *prev_vertex, k2);
        AddScaledVec3(prev_vertex, t, *forces, step);
    }
    RVec3* cur_vertex = f->cur;
    f->cur = f->prev;
    f->prev = cur_vertex;
}

// Pulls or pushes both ends of each stick equally toward its rest length, one pass (restSq holds the squared length).
void RelaxFabricSticks(Fabric* f) {
    int i;
    for (i = 0; i < f->numSticks; i++) {
        Stick* stick = &f->sticks[i];
        RVec3* first_vertex = &f->cur[stick->a];
        RVec3* second_vertex = &f->cur[stick->b];
        ValVec3 d;
        f32 k;
        SubtractVec3(&d, *second_vertex, *first_vertex);
        const f32 lengthSq = GetVec3SquaredLength(d);
        k = 0.5f - stick->restSq / (stick->restSq + lengthSq);
        first_vertex->AddScaled(d, 0.5f * k);
        second_vertex->AddScaled(d, -0.5f * k);
    }
}

// UniformFabricMan::Update, NonUniformFabricMan::Update and ManualFabricMan::Update
// copy each anchor position to its current vertex.
void UpdateFabricAnchors(Fabric* f) {
    int i;
    for (i = 0; i < f->numAnchors; i++) {
        Anchor* anchor = &f->anchors[i];
        f->cur[anchor->index] = anchor->pos;
    }
}

// Fills n forces with the wind (GetWind, times wind) minus gravity in y, each axis plus a random amount within
// +-random times the wind speed.
void GenerateFabricForces(ValVec3* out, int n, f32 gravity, f32 wind, const ValVec3* random) {
    f32 wind_speed = 0.0f;
    ValVec3 dir;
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

// Submit one vertex of the strip.
static inline void SubmitVertex(const DrawVert& vertex, const RVec3& position, int column) {
    AddStripDrawVertex(position, vertex.u, vertex.v, vertex.color, column > 0);
}

// Draws fabric f's current particles as a textured triangle strip, a band per pair of rows (f->lod goes to
// SwapTexLodBias, which ignores it).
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

// Zeros 32 records and the count. No US track supplies track.grf to add uniform fabric.
UniformFabricMan::UniformFabricMan(void) {
    memset(fabrics, 0, sizeof(fabrics));
    count = 0;
}

// FreeFabricManagers releases each uniform fabric's resources and clears the count.
UniformFabricMan::~UniformFabricMan(void) {
    int i;
    for (i = 0; i < count; i++) {
        DeleteFabricResources(&fabrics[i]);
    }
    count = 0;
}

// Unused scene fabric test. At frame times within FLT_EPSILON of zero, motion stops but visibility still updates.
static inline BOOL Paused(void) { return FAbs(GetWorldFrameTime()) <= FLT_EPSILON; }

// Steps each uniform fabric under the wind velocity and gravity unless the world is paused, and sets each one's
// visible from its MList piece.
void UniformFabricMan::Update(MList* ctx) {
    f32 gravity;
    BOOL run = !Paused();
    int i;
    for (i = 0; i < count; i++) {
        Fabric* f = &fabrics[i];
        if (run) {
            f32 wind = f->wind;
            gravity = f->gravity;
            ValVec3 force;
            ValVec3 w;
            GetWindVelocity(&w);
            ScaleVector(&force, w, wind);
            force.y -= gravity;
            IntegrateUniformFabric(f, &force, f->drag);
            RelaxFabricSticks(f);
            UpdateFabricAnchors(f);
        }
        f->visible = IsMListPieceVisible(ctx, f->piece);
    }
}

// UniformFabricInst draws only the visible meshes in the manager's list.
void UniformFabricMan::Draw(void) {
    int i;
    for (i = 0; i < count; i++) {
        Fabric* f = &fabrics[i];
        if (f->visible) {
            DrawFabricMesh(f);
        }
    }
}

// Makes the fabric visible and reads its gravity (given in g), wind and drag from the node.
static inline void ReadFabricPhysics(Fabric& f, ValueNode* node) {
    f.visible = 1;
    f.gravity = kGravity * node->GetFloat("gravity");
    f.wind = node->GetFloat("wind");
    f.drag = node->GetFloat("drag");
}

// Adds a visible uniform fabric for MList piece id from quad, texName and node; a 33rd panics (AddFabricMesh calls it).
void UniformFabricMan::Add(Quad* quad, void* texName, ValueNode* node, s32 id) {
    Fabric* f;
    int style;
    if (count >= 32) {
        GamePanic("mesh: exceeded uniform fabric limit");
    }
    f = &fabrics[count];
    style = ValidateAnchorStyle(node->GetValue("anchor"));
    InitFabric(f, quad, (const char*)texName, style, ParseFabricFlags(node));
    f->piece = id;
    ReadFabricPhysics(*f, node);
    count++;
}

// Zeros eight wind fabric records and the count. No US track supplies track.grf to add nonuniform fabric.
NonUniformFabricMan::NonUniformFabricMan(void) {
    memset(fabrics, 0, sizeof(fabrics));
    count = 0;
}

// FreeFabricManagers releases each entry's embedded fabric resources and clears the count.
NonUniformFabricMan::~NonUniformFabricMan(void) {
    int i;
    for (i = 0; i < count; i++) {
        DeleteFabricResources(&fabrics[i].f);
    }
    count = 0;
}

// Steps each non-uniform fabric under a force per particle (GenerateFabricForces) unless the world is paused, and sets
// each one's visible from its MList piece (NonUniformFabricInst::Update calls it).
void NonUniformFabricMan::Update(MList* ctx) {
    BOOL run = !Paused();
    WindFabric* f = fabrics;
    int i;
    for (i = 0; i < count; f++, i++) {
        if (run) {
            ValVec3 forces[32];
            GenerateFabricForces(forces, f->f.count, f->f.gravity, f->f.wind, &f->random);
            IntegrateNonUniformFabric(&f->f, forces, f->f.drag);
            RelaxFabricSticks(&f->f);
            UpdateFabricAnchors(&f->f);
        }
        f->f.visible = IsMListPieceVisible(ctx, f->f.piece);
    }
}

// Draws the visible meshes for NonUniformFabricInst::Draw.
void NonUniformFabricMan::Draw(void) {
    int i;
    for (i = 0; i < count; i++) {
        if (fabrics[i].f.visible) {
            DrawFabricMesh(&fabrics[i].f);
        }
    }
}

// Adds a fabric (more than 8 is fatal) from the quad and texture, with the node's anchor, flags, gravity (times
// 9.81), wind, drag and random_wind; it starts visible with the given id.
void NonUniformFabricMan::Add(Quad* quad, void* texName, ValueNode* node, s32 id) {
    WindFabric* f;
    int style;
    if (count >= 8) {
        GamePanic("mesh: exceeded non-uniform fabric limit");
    }
    f = &fabrics[count];
    style = ValidateAnchorStyle(node->GetValue("anchor"));
    InitFabric(&f->f, quad, (const char*)texName, style, ParseFabricFlags(node));
    f->f.piece = id;
    ReadFabricPhysics(f->f, node);
    f->random = node->GetVec3("random_wind");
    count++;
}

// Zeros all four manual fabric records and starts the count at zero.
ManualFabricMan::ManualFabricMan(void) {
    memset(fabrics, 0, sizeof(fabrics));
    count = 0;
}

// FreeFabricManagers releases each manual fabric's resources and clears the count.
ManualFabricMan::~ManualFabricMan(void) {
    int i;
    for (i = 0; i < count; i++) {
        DeleteFabricResources(&fabrics[i]);
    }
    count = 0;
}

// Steps each manual fabric under the wind velocity and gravity, with no pause check (UpdateManualFabric calls it).
void ManualFabricMan::Update(void) {
    f32 gravity;
    int i;
    for (i = 0; i < count; i++) {
        Fabric* f = &fabrics[i];
        f32 wind = f->wind;
        gravity = f->gravity;
        ValVec3 force;
        ValVec3 w;
        GetWindVelocity(&w);
        ScaleVector(&force, w, wind);
        force.y -= gravity;
        IntegrateUniformFabric(f, &force, f->drag);
        RelaxFabricSticks(f);
        UpdateFabricAnchors(f);
    }
}

// DrawManualFabric draws the mesh for every entry in the manual fabric manager.
void ManualFabricMan::Draw(void) {
    int i;
    for (i = 0; i < count; i++) {
        Fabric* f = &fabrics[i];
        DrawFabricMesh(f);
    }
}

// Adds a manual fabric from node, its corners placed by frame (more than 4, or a "flag" one, panics). Manual
// fabrics are always stepped and drawn: their piece (-1) and visible are never read.
void ManualFabricMan::Add(ValueNode* node, const ValMatrix* frame) {
    u32 flags;
    Fabric* f;
    const char* tex;
    int style;
    Quad quad;
    if (count >= 4) {
        GamePanic("mesh: exceeded manual fabric limit");
    }
    flags = ParseFabricFlags(node);
    if (flags & kFabricFlagMesh) {
        GamePanic("mesh: only uniform meshes can be added manually");
    }
    f = &fabrics[count];
    tex = node->GetValue("texture");
    style = ValidateAnchorStyle(node->GetValue("anchor"));
    ValidateAndSetupQuadCorners(&quad, node, frame);
    InitFabric(f, &quad, tex, style, flags);
    f->piece = -1;
    ReadFabricPhysics(*f, node);
    count++;
}

// Unused uniform scene update. Would pass the model list to the manager for piece visibility and cloth motion.
void UniformFabricInst::Update(MList* ctx) { gUniformFabricManager->Update(ctx); }

// Unused draw for uniform fabric. Would draw only visible meshes. All start visible until the first piece check.
void UniformFabricInst::Draw(MList* ctx) { gUniformFabricManager->Draw(); }

// Unused flag mesh update. Would check visibility even when paused and apply per-vertex forces only when running.
void NonUniformFabricInst::Update(MList* ctx) { gNonUniformFabricManager->Update(ctx); }

// Unused flag mesh draw. Ignores the list argument and delegates visible nonuniform meshes to their manager.
void NonUniformFabricInst::Draw(MList* ctx) { gNonUniformFabricManager->Draw(); }

// Fills quad from a track object's fabric data: three corners picked by its indices and a fourth completing the
// parallelogram; densities from node (default 0.6).
void ReadFabricQuad(Quad* quad, const void* data, ValueNode* node) {
    const FabricData* mesh = (const FabricData*)data;
    const TVtx& c0 = mesh->corners[mesh->indices[0]];
    quad->c[0] = c0;
    const TVtx& c1 = mesh->corners[mesh->indices[1]];
    quad->c[1] = c1;
    const TVtx& c2 = mesh->corners[mesh->indices[2]];
    quad->c[2] = c2;
    AddVec3(&quad->c[3].pos, quad->c[2].pos, quad->c[1].pos);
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

// Adds a track object's fabric to the uniform fabric manager, or the non-uniform one for a "flag" mesh; the first
// of each kind given a scene adds its draw object to it.
void AddFabricMesh(TObj* track_obj, const void* data, MList* scene, s32 id) {
    ValueNode* node = FindTrackEffectNode((const char*)data);
    char* tex;
    Quad quad;
    if (!node) {
        GamePanic("mesh: could not find table %s", data);
    }
    tex = GetImageRefName(track_obj->info->elems);
    ReadFabricQuad(&quad, data, node);
    if (!(ParseFabricFlags(node) & kFabricFlagMesh)) {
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

// The name and the three indices are each reversed as one byte run, so the index order is reversed too; the
// corners are swapped word by word.
void FabricTMH::Swap(TObj* track_obj) {
    FabricData* d = (FabricData*)track_obj->Data();
    SwapBytesN((u8*)d->table, 16);
    SwapVectorPairs((u8*)d->corners, 3);
    SwapBytesN((u8*)d->indices, 12);
}

// Empty fabric initialization hook for absent track graph objects. Mesh creation belongs to Add.
void FabricTMH::Init(TObj* o) {}

// Passes the track object and its data to AddFabricMesh with the scene and id.
void FabricTMH::Add(MList* scene, const TObj* track_obj, s32 id) {
    AddFabricMesh(const_cast<TObj*>(track_obj), track_obj->Data(), scene, id);
}

// Unused factory for the Fabric track handler. Only a loaded track.grf would request it.
TrackMod* CreateFabricTMH(void) { return new ("FabricTMH") FabricTMH; }
