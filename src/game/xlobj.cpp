// Road markings, tree shadows and Ring Challenge arrows follow the shape of the ground.
// US courses build a top-down terrain map during play. Unused: a saved map would skip building road
// pieces from racing lines. No course supplies swlmap.tex.
// The game follows up to three racing lines, stopping if the next line is missing or repeats
// the first. Only lines with road records supply pieces. The active ground settings supply road textures.
// A placed tree gets a shadow if its type has shadow settings.
// Destroying the tree hides its shadow until the game restores the tree.
// Ring Challenge draws arrows for objects whose definitions include ground markings.
// Turning a group of objects on or off shows or hides its arrows.
// Setup groups markings by texture and assigns them to patches of ground. In each view the game
// draws the markings on the same triangles as the ground beneath them.
// Tree shadows draw before the world map and ocean. Roads and arrows draw afterwards.
// Roads combine the top-down map, road texture and a mask that controls opacity.
// An unassigned texture drops the queued triangles. Failure to load a named texture stops the game.
// Ground cleanup releases the lists of markings and their textures.
// Talks to: groundvis, gmat, swlmap, tree, ringchal, preload, idealline, umat, texture, mrender.
#include "game/ilpos.h"
#include "game/texture.h"
#include "game/res.h"
#include "game/v2.h"
#include <string.h>
#include "game/common.h"
#include "game/roadopac.h"
#include "game/idealres.h"
#include "game/pathset.h"
#include "game/kernel.h"
#include "game/mem.h"

#include "game/tedash.h"
#include "game/heightfld.h"
#include "game/umat.h"
#include "game/swlmap.h"
#include "game/mrender.h"

#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/mathutil.h"
#include "game/faninfo.h"
#include "game/idealline.h"
#include "game/resext.h"

#include "game/v2ops.h"
#include "game/rvec.h"
#include "game/math_types.h"
#include <math.h>
#include "game/mapcell.h"
#include "game/floor.h"
#include "game/gx.h"
#include "game/gmat.h"
#include "game/gndtex.h"
#include "game/sortwrap.h"

#include "game/scopetimer.h"

#include "game/blockalloc.h"
#include "game/xlobj.h"
#include "game/trigf.h"

// The road texture matrix: world x/z (2048 units) to texture u/v around the centre.
static inline void LoadRoadTexMtx(void) {
    f32 m[2][4] = {{1.0f / 2048, 0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f / 2048, 0.5f}};
    LoadTextureMatrix(2, m);
}



struct XScale {
    // Across-road texture scale: 1 / the line's first type 2 extension width (AddRoadScale's 0.5 is replaced).
    f32 u;     // offset 0x0
    // Along-road texture scale: the umat "road" node's tex_scale_v, 0.02 to 0.07 (default 0.04857316).
    f32 v;     // offset 0x4
    // Priority of the road's texture entry; no shipped umat sets "prio", so it stays 0.
    s32 prio;  // offset 0x8
};

struct Obj : Item {
    // The road object's x; AddTexItems bins road objects into the grid by it.
    s16 X(void) { return x; }
    // The road object's y; AddTexItems bins road objects into the grid by it.
    s16 Y(void) { return y; }
    // Marks a road object and stores the point coordinates and texture scale pointer.
    void Init(int x, int y, XScale* tex_scale) {
        type = kXLRoadObject;
        this->x = x;
        this->y = y;
        scale = tex_scale;
    }
    // AddRacingLine builds this 2x4 XZ texture-projection matrix from pos,
    // unit dir, scale and v (u centered at 0.5 across the road, v along dir).
    void SetMtx(void) {
        V2 direction = dir;
        V2 position = pos;
        f32 su = scale->u;
        f32 sv = scale->v;
        mtx[0][0] = direction.y * su;
        mtx[0][1] = 0.0f;
        mtx[0][2] = -direction.x * su;
        mtx[0][3] = 0.5f + su * (-position.x * direction.y + position.y * direction.x);
        mtx[1][0] = direction.x * sv;
        mtx[1][1] = 0.0f;
        mtx[1][2] = direction.y * sv;
        mtx[1][3] = v + sv * (-position.x * direction.x - position.y * direction.y);
    }
    // Ground x of the road point (from the extension); its lowest set bit is the cell size it files under.
    s32 x;          // offset 0x14
    // Ground y of the road point (from the extension).
    s32 y;          // offset 0x18
    // Racing line position at the point (x and z); the texture is centred on it across the road.
    V2 pos;         // offset 0x1C
    // Racing line direction at the point, made unit length; v runs along it.
    V2 dir;         // offset 0x24
    // Texture v offset: distance along the line times scale->v, wrapped to 0..1.
    f32 v;          // offset 0x2C
    // The line's XScale in gRoadScales; SetMtx reads its u and v.
    XScale* scale;  // offset 0x30
    // Filled by SetMtx; DrawEntryStrips loads it as texture matrix 0 for this object's strips.
    f32 mtx[2][4];  // offset 0x34
};

s32 LoadXLObjTexture(const char* name);

// Loads a decal texture through LoadXLObjTexture, or -2 for an empty name; the TexEntry constructor and SetName use it.
static inline s32 LoadTex(const char* name) { return *name ? LoadTextureWithLoader(LoadXLObjTexture, name) : -2; }

// Fills the 2 x 4 mtx (x and z in columns 0 and 2) so that for a point origin + u * side + v * along, row 0 gives u
// and row 1 gives 1 - v.
inline void Shadow::SetMatrix(const V2* side, const V2* along, const V2* origin) {
    f32 ax = origin->x;
    f32 ay = origin->y;
    f32 det = side->x * along->y - along->x * side->y;
    mtx[0][0] = along->y / det;
    mtx[0][1] = 0.0f;
    mtx[0][2] = -along->x / det;
    mtx[1][0] = -side->y / det;
    mtx[1][1] = 0.0f;
    mtx[1][2] = side->x / det;
    mtx[0][3] = -(ax * mtx[0][0] + ay * mtx[0][2]);
    mtx[1][3] = -(ay * mtx[1][2] + ax * mtx[1][0]);
    mtx[1][0] *= -1.0f;
    mtx[1][1] *= -1.0f;
    mtx[1][2] *= -1.0f;
    mtx[1][3] *= -1.0f;
    mtx[1][3] += 1.0f;
}

// Sets the shadow matrix and takes the x and y bounds of the four corners.
inline void Shadow::SetFrame(const V2* side, const V2* along, const V2* origin) {
    SetMatrix(side, along, origin);
    lo.x = MinF(origin->x, MinF(origin->x + side->x, MinF(origin->x + along->x, along->x + (origin->x + side->x))));
    lo.y = MinF(origin->y, MinF(origin->y + side->y, MinF(origin->y + along->y, along->y + (origin->y + side->y))));
    hi.x = MaxF(origin->x, MaxF(origin->x + side->x, MaxF(origin->x + along->x, along->x + (origin->x + side->x))));
    hi.y = MaxF(origin->y, MaxF(origin->y + side->y, MaxF(origin->y + along->y, along->y + (origin->y + side->y))));
}

// Rotates the vector in place by a quarter turn, mapping (x, y) to (y, -x).
inline void RotateV2By90(V2* v) {
    f32 x = v->x;
    v->x = v->y;
    v->y = -x;
}

// Rotates a 2D vector by a radians; FillA turns a placed object's decal axes with it.
inline void RotateVector2D(V2* v, f32 a) { Rotate2D(v, a); }

// Degrees to radians; FillA converts the node's negated rot with it.
inline f32 ConvertDegreesToRadians(f32 deg) { return (M_PI / 180.0f) * deg; }

// Lays a type 0 shadow under an object frame: the frame's z and x rows flattened to x/z, normalized, both scaled by the
// y of the node's "size" and turned by -"rot" degrees, centred on the frame's position. CreateShadowEntry uses it.
inline void FillA(Shadow* shadow, ValueNode* node, const ValMatrix* object_frame) {
    V2C org;
    V2C along;
    V2C side;
    along.SetXZ(object_frame->rot.z);
    NormalizeVector(&along);
    side.SetXZ(object_frame->rot.x);
    NormalizeVector(&side);
    org.SetXZ(object_frame->pos);
    V2C size = (const V2C&)node->GetPoint("size");
    ScaleVector2f(&along, &along, size.y);
    ScaleVector2f(&side, &side, size.y);
    f32 k = -1.0f;
    f32 rot = ConvertDegreesToRadians(k * node->GetFloat("rot", 0.0f));
    RotateVector2D(&along, rot);
    RotateVector2D(&side, rot);
    AddScaled(&org, &org, -0.5f, &side);
    AddScaled(&org, &org, -0.5f, &along);
    shadow->SetFrame(&side, &along, &org);
    shadow->type = kXLObjectDecal;
}

// Lays a type 1 shadow from pos along the light direction (flattened to x/z): "size" times scale gives its width (x),
// centred across pos, and its length (y). Where the ground height at its middle is nonzero, the length is scaled from
// 0.4 to 1 as the ground normal's x/z dot the light direction runs from -0.6 to -0.1. AddTreeShadow uses it.
inline void FillB(Shadow* shadow, ValueNode* node, const V2* pos, f32 scale) {
    V2C org;
    V2C along;
    V2C side;
    V2C size;
    // Use the V2 returned by GetPoint("size") directly while the temporary is still alive.
    ScaleVector2f(&size, &(const V2&)node->GetPoint("size"), scale);
    RVec3 sun = *GetLightDirection();
    V2C dir;
    dir.SetXZ(sun);
    NormalizeVector(&dir);
    ScaleVector2f(&along, &dir, size.y);
    ScaleVector2f(&side, &dir, size.x);
    RotateV2By90(&side);
    AddScaled(&org, pos, -0.5f, &side);
    V2C at;
    AddScaled(&at, pos, 0.5f, &along);
    RVec3 nrm;
    if (GetHeightfieldHeight(&nrm, at.x, at.y)) {
        V2C n2;
        n2.SetXZ(nrm);
        f32 k = LerpRange(-0.6f, -0.1f, 0.4f, 1.0f, Dot(&n2, &dir));
        ScaleVector2f(&along, &along, k);
    }
    shadow->SetFrame(&side, &along, &org);
    shadow->type = kXLTreeShadow;
}

// The items that touch one square.
struct Cell : BlockList<Item*, 4> {
    // Starts the cell's item list empty; the Grid constructor makes cnt of them.
    Cell(void) { Clear(); }
};

struct Grid {
    // Stores the cell size and count, allocates the cells and creates a four-item block pool sized at cnt * 6 / 4.
    Grid(s16 cell_size, int cnt) {
        size = cell_size;
        n = cnt;
        cells = new ("tmp") Cell[cnt];
        pool = new ("tmpalloc") BlockAllocator<Item*, 4>(cnt * 6 / 4);
    }
    // Deletes the grid's item pool before deleting its cell array.
    ~Grid(void) {
        delete pool;
        delete[] cells;
    }
    // The fan cell size, 4 to 64; Step and Index use it.
    int Size(void) const { return size; }
    // The grid cell width, twice the fan cell size; CellAt uses it.
    int Step(void) const { return Size() * 2; }
    // The cell column or row of coordinate v for cell width d; CellAt uses it for x and y.
    int Index(int v, int d) const { return (v - Size() + 0x200) / d; }
    // Maps x and y to a row-major cell with 0x400 / Step() cells per row.
    Cell* CellAt(int x, int y) {
        int d = Step();
        int cx = Index(x, d);
        int cy = Index(y, d);
        return &cells[cy * (0x400 / d) + cx];
    }
    // Stores the item pointer only if the cell at (x, y) returns a slot from Add.
    void Add(Item* it, int x, int y) {
        Cell* c = CellAt(x, y);
        Item** slot = c->Add(pool);
        if (slot) {
            *slot = it;
        }
    }
    void FillCoarse(void);
    // Fan cell size, 4 to 64 (FillFanCellItems); cells are twice as wide, 0x400 / (2 * size) to a row.
    s16 size;               // offset 0x0
    // Row-major, (0x400 / (2 * size)) squared of them; CellAt indexes them.
    Cell* cells;            // offset 0x4
    // Cells in the grid, (0x400 / (2 * size)) squared; never read.
    s32 n;                  // offset 0x8
    // Four-pointer blocks for the cells' item lists, cnt * 6 / 4 of them; freed with the grid.
    BlockAllocator<Item*, 4>* pool;  // offset 0xC
};

// TexEntry::prio values: entries at kXLPrioBeforeMap are drawn before the world map and ocean (tree shadows are
// made with it), the rest after; kXLPrioDecalDefault is the prio of a placed object's decal whose "xlo_info" node
// sets none.
enum XLTexPrio { kXLPrioDecalDefault = 888, kXLPrioBeforeMap = 999 };

// One texture's name, loaded texture (-2 for none), draw priority and list of decals, tree shadows or road objects.
struct TexEntry {
    // Racing lines and shadows start a new texture entry with an empty
    // list. A load result of -2 is fatal only for a nonempty name.
    TexEntry(const char* texture_name, int priority) {
        name = texture_name;
        tex = LoadTex(texture_name);
        if (tex == -2 && *texture_name) {
            GamePanic("XLFanEmitter: Can't find texture %s", texture_name);
        }
        head = 0;
        prio = priority;
    }
    // Sets the decal texture and stores its name pointer. A -2 result calls GamePanic only for a nonempty name.
    void SetName(const char* n) {
        tex = -2;
        tex = LoadTex(n);
        name = n;
        if (tex == -2 && *name) {
            GamePanic("XLFanEmitter: Can't find texture %s", name);
        }
    }
    // Texture name, matched ignoring case; a racing line's starts empty until SetDecalTextureName gives it road_tex.
    const char* name;  // offset 0x0
    // The loaded texture, or -2 while the name is empty (a racing line's, until renamed); a missing named one panics.
    s32 tex;           // offset 0x4
    // Draw order (sorted by CompareTexEntryPrio); kXLPrioBeforeMap (999) entries draw before the map.
    s32 prio;          // offset 0x8
    // This texture's items, newest first; AddTexItems bins the list by its first item's type.
    Item* head;        // offset 0xC
};

u32 gXlObjTriangleCount;  // triangles drawn
u32 gXlObjFanCount;  // fans queued
BlockAllocator<u16*, 4>* gXlObjFanAllocator;
DynamicSimpleArray<Obj>* gRoadObjects;
DynamicSimpleArray<Shadow>* gTreeShadowList;
DynamicSimpleArray<Item*>* gFanCellItems;
s32 gXLObjectCount;
FixedSimpleArray<TexEntry*, 16> gXLTexEntries;
FixedSimpleArray<XScale, 4> gRoadScales;
TexEntry* gRacingLineTexEntries[4];

// Tree and object shadows share entries by texture name, ignoring
// case. The first entry keeps its priority on a match.
static inline TexEntry* FindOrAddTexEntry(const char* name, int prio) {
    for (int i = 0; i < gXLTexEntries.Count(); i++) {
        TexEntry* e = gXLTexEntries[i];
        if (strcasecmp(e->name, name) == 0) {
            return e;
        }
    }
    return *gXLTexEntries.Add() = new ("xlte") TexEntry(name, prio);
}

// Loads an optional texture (LoadOptionalTexture); LoadTex passes it as the loader.
s32 LoadXLObjTexture(const char* name) { return LoadOptionalTexture(name); }

// Looks up a half-size fan cell. Corner bits 0 and 1 select positive x and y offsets when set and negative when clear.
FanCell* GetFanChildCell(s16 x, s16 y, int size, int corner) {
    int h = size / 2;
    s16 cx = corner & 1 ? x + h : x - h;
    s16 cy = corner & 2 ? y + h : y - h;
    return GetFanCell(cx, cy, h);
}

// AddRacingLine gets or creates the texture entry for a road slot,
// using an empty name and tex_scale->prio on first use.
TexEntry* GetRacingLineTexEntry(int slot, const XScale* tex_scale) {
    if (!gRacingLineTexEntries[slot]) {
        const char* name = "";
        TexEntry* entry = new ("xlte") TexEntry(name, tex_scale->prio);
        gRacingLineTexEntries[slot] = entry;
        gXLTexEntries.Push(entry);
    }
    return gRacingLineTexEntries[slot];
}

// Nothing calls it and the game's code does not have it; only the constant of its int-to-float
// conversion is there.
f32 ShadowCellSize(int n) { return (f32)n; }

// Adds an XScale to gRoadScales with u 0.5f, v 0.04857316f and prio 0 and returns it; v and prio take "tex_scale_v"
// and "prio" from the umat global params' "road<i + 1>" node, else its "road" node, when one exists.
XScale* AddRoadScale(int i) {
    XScale* e = gRoadScales.Add();
    e->prio = 0;
    e->v = 0.04857316f;
    ValueNode* root = GetUMatGlobalParams();
    char name[32];
    SafeSprintf(name, 0x20, "road%d", i + 1);
    ValueNode* node = root->FindChild(name);
    if (!node) {
        node = root->FindChild("road");
    }
    if (node) {
        e->v = node->GetFloat("tex_scale_v", e->v);
        e->prio = node->GetInt("prio", e->prio);
    }
    e->u = 0.5f;
    return e;
}

// Always 0, so FillFanCellItems never skips a road object.
int IsFanCellHidden(FanCell* c) { return 0; }

// ceil as f32; AddTexItems rounds an item's high corner up to the grid step with it.
inline f32 Ceil(f32 x) { return ceil(x); }

// DUMP_DATA gLowBitTable s16
static const s16 gLowBitTable[32] = {
#include "dumpdata/gLowBitTable.inc"
};

// Adds 0x200 to the coordinate and uses the remainder modulo 32 to index the low-bit table.
inline s16 LowBit(s16 v) {
    v += 0x200;
    v %= 32;
    return gLowBitTable[v];
}

// Put a texture's shadows, or its road objects of this cell size, in the grid.
inline void AddTexItems(Grid& grid, TexEntry* te) {
    switch (te->head->Type()) {
    case kXLObjectDecal:
    case kXLTreeShadow:
        if (grid.size == 4) {
            f32 h = grid.size * kMapCellSize;
            f32 step = 2.0f * h;
            for (Item* it = te->head; it; it = it->next) {
                V2C lo, hi;
                it->AsShadow()->GetBounds(&lo, &hi);
                int x0 = (h + step * Floor(lo.x / step)) / kMapCellSize;
                int y0 = (h + step * Floor(lo.y / step)) / kMapCellSize;
                int x1 = (step * Ceil(hi.x / step) - h) / kMapCellSize;
                int y1 = (step * Ceil(hi.y / step) - h) / kMapCellSize;
                for (s16 x = x0; x <= (s16)x1; x += grid.size * 2) {
                    for (s16 y = y0; y <= (s16)y1; y += grid.size * 2) {
                        grid.Add(it, x, y);
                    }
                }
            }
        }
        break;
    case kXLRoadObject:
        for (Item* it = te->head; it; it = it->next) {
            Obj* o = it->AsObj();
            if (grid.size == LowBit(o->X())) {
                grid.Add(it, o->X(), o->Y());
            }
        }
        break;
    }
}

// For the size 8 grid only: also gets the type 0 decals (up to 64) in the four size 4 cells under each of its cells.
inline void Grid::FillCoarse(void) {
    if (size > 4 && size <= 8) {
        int cell_size = size;
        for (int x = size - 0x200; x < 0x200; x += cell_size * 2) {
            for (int y = cell_size - 0x200; y < 0x200; y += cell_size * 2) {
                FixedSimpleArray<Item*, 64> near;
                for (int k = 0; k < 4; k++) {
                    for (Item** pp = GetFanChildCell(x, y, cell_size, k)->items; *pp; pp++) {
                        u32 t = (*pp)->Type();
                        if (t <= kXLTreeShadow) {
                            if (near.Find(*pp) == -1 && near.HasRoom()) {
                                if (t != kXLTreeShadow || size <= 4) {
                                    near.Push(*pp);
                                }
                            }
                        }
                    }
                }
                for (int j = 0; j < near.count; j++) {
                    Add(near[j], x, y);
                }
            }
        }
    }
}

// Bins the texture entries' items into a temporary grid (AddTexItems, then FillCoarse) and gives each fan cell
// a 0-ended run in gFanCellItems. Hidden cells skip road objects. A retained road object sets kFanCellOnRoad
// and, with "road_inhibits_skags", kFanCellNoSkags. XLEndAddObjects calls this for sizes 4 to 64.
void FillFanCellItems(s16 size) {
    int d = size * 2;
    int k = 0x400 / d;
    int cnt = k * k;
    Grid g(size, cnt);
    for (int i = 0; i < gXLTexEntries.count; i++) {
        AddTexItems(g, gXLTexEntries[i]);
    }
    g.FillCoarse();
    for (int x = size - 0x200; x < 0x200; x += d) {
        for (int y = size - 0x200; y < 0x200; y += d) {
            FanCell* cell = GetFanCell(x, y, size);
            int start = gFanCellItems->Count();
            for (Block<Item*>* c = g.CellAt(x, y)->head; c; c = c->next) {
                int cnt = c->count;
                for (int j = 0; j < cnt; j++) {
                    Item* it = c->data[j];
                    if (it->type == kXLRoadObject && IsFanCellHidden(cell)) {
                        continue;
                    }
                    gFanCellItems->Push(it);
                    if (it->InhibitsSkags()) {
                        cell->bits |= kFanCellNoSkags;
                    }
                    if (it->type == kXLRoadObject) {
                        cell->bits |= kFanCellOnRoad;
                    }
                }
            }
            gFanCellItems->Push(0);
            cell->items = &gFanCellItems->data[start];
        }
    }
}

// Orders texture entries by priority, low first; XLEndAddObjects sorts gXLTexEntries with it.
int CompareTexEntryPrio(const void* a, const void* b) { return (*(TexEntry**)a)->prio - (*(TexEntry**)b)->prio; }

// Registers triangle and fan stats, creates the fan allocator and clears the racing line
// texture entries, tree shadow list and road object pointer.
void InitXLObjects(void) {
    AddTedashStat("xlobj-tris", &gXlObjTriangleCount);
    AddTedashStat("xlobj-fans", &gXlObjFanCount);
    memset(gRacingLineTexEntries, 0, sizeof(gRacingLineTexEntries));
    gXlObjFanAllocator = new ("XLOFanAlloc") BlockAllocator<u16*, 4>(0x500);
    gTreeShadowList = 0;
    gRoadObjects = 0;
}

// ShutdownXLObjects releases one texture entry, forgetting its texture
// unless it is -2 before deleting the entry.
static inline void FreeTexEntry(TexEntry* entry) {
    if (entry) {
        entry->head = 0;
        if (entry->tex != -2) {
            gxForgetTexture(entry->tex);
        }
        delete entry;
    }
}

// Frees gTreeShadowList and gRoadObjects, frees each texture entry (clearing gXLTexEntries and gRoadScales), then
// frees gFanCellItems, zeroes gRacingLineTexEntries and frees gXlObjFanAllocator.
void ShutdownXLObjects(void) {
    SafeDelete(gTreeShadowList);
    SafeDelete(gRoadObjects);
    for (int i = 0; i < gXLTexEntries.count; i++) {
        FreeTexEntry(gXLTexEntries[i]);
    }
    gXLTexEntries.count = 0;
    gRoadScales.count = 0;
    SafeDelete(gFanCellItems);
    memset(gRacingLineTexEntries, 0, sizeof(gRacingLineTexEntries));
    SafeDelete(gXlObjFanAllocator);
}

// Sets the XL object count to 0; LoadXLObjects calls it.
void ClearXLObjects(void) { gXLObjectCount = 0; }

// Makes the road objects of one racing line (line 0 when none is given) for road slot idx: a road scale from "road%d"
// with u = 1 / the first type 2 extension's width, then for each point of every type 2 extension an Obj at its x, y,
// placed and aimed by the line, v from the distance along it, linked into the slot's texture entry and counted.
void AddRacingLine(IdealLineRes* line, int idx) {
    Obj* o;
    XPoint* pt;
    ScopeTimer timer("XLAddRacingLine");
    if (!line) {
        line = GetRacingLines()->GetRacingLine(0);
    }
    CenterLine it;
    it.SetLine(line);
    XScale* sc = AddRoadScale(idx);
    ResExt* s = FindNextIdealLineExtType2(line, 0);
    if (s) {
        f32 w = s->width;
        sc->u = 1.0f / w;
        do {
            TexEntry* te = GetRacingLineTexEntry(idx, sc);
            if (te) {
                pt = s->pts;
                for (int k = 0; k < s->count; k++, pt++) {
                    const ILPos& smp = it.DecodePackedPosition(pt->idx);
                    o = gRoadObjects->Add();
                    o->Init(pt->x, pt->y, sc);
                    smp.Pos(&o->pos);
                    smp.Dir(&o->dir);
                    f32 inv = 1.0f / (f32)sqrt(Len2(o->dir.x, o->dir.y));
                    o->dir.x *= inv;
                    o->dir.y *= inv;
                    o->v = fmod(sc->v * smp.Dist(), 1.0);
                    o->SetMtx();
                    o->next = te->head;
                    te->head = o;
                    gXLObjectCount++;
                }
            }
            s = FindNextIdealLineExtType2(line, s);
        } while (s);
    }
}

// Takes up to the first three racing lines (stopping at a missing one or one that is line 0 again), sizes gRoadObjects
// ("roadobject[]") to all their type 2 extension points, then adds each line's road objects with its index as the
// slot. LoadXLObjects calls it when the track has no swlmap.
void XLAddRacingLines(void) {
    ScopeTimer timer("XLAddRacingLines");
    FixedSimpleArray<IdealLineRes*, 4> lines;
    IdealLineRes* first = GetRacingLines()->GetRacingLine(0);
    IdealLineRes* l = first;
    int i = 0;
    while (lines.HasRoom() && i < 3) {
        if (l) {
            lines.Push(l);
        }
        i++;
        l = GetRacingLines()->GetRacingLine(i);
        if (l == first || !l) {
            break;
        }
    }
    int total = 0;
    for (int j = 0; j < lines.count; j++) {
        IdealLineRes* ln = lines[j];
        ResExt* s = FindNextIdealLineExtType2(ln, 0);
        if (s) {
            do {
                total += s->count;
                s = FindNextIdealLineExtType2(ln, s);
            } while (s);
        }
    }
    gRoadObjects = new ("roadobject[]") DynamicSimpleArray<Obj>(total, "roadobject[]");
    for (int j = 0; j < lines.count; j++) {
        AddRacingLine(lines[j], j);
    }
}

void RotateV2By90(V2* v);

// Adds a type 1 Shadow (FillB from node, pos and scale) to gTreeShadowList, links it at the head of the texture entry
// for the node's "texture" (made with prio 999 if new), counts it and returns it.
Shadow* AddTreeShadow(ValueNode* node, const V2* pos, f32 scale) {
    Shadow* s = gTreeShadowList->Add();
    FillB(s, node, pos, scale);
    const char* tex = node->GetValue("texture");
    TexEntry* te = FindOrAddTexEntry(tex, kXLPrioBeforeMap);
    s->next = te->head;
    te->head = s;
    gXLObjectCount++;
    return s;
}

// Adds a type 0 decal (FillA) for a placed object's "xlo_info" node to gTreeShadowList, links it at the head of the
// texture entry for the node's "texture" (made with the node's "prio", default 888, if new), counts it and returns
// it. ringchal.cpp's ObjSet::CreateShadows calls it.
Shadow* CreateShadowEntry(ValueNode* node, const ValMatrix* object_frame) {
    Shadow* shadow = gTreeShadowList->Add();
    FillA(shadow, node, object_frame);
    const char* tex = node->GetValue("texture");
    TexEntry* texture_entry = FindOrAddTexEntry(tex, node->GetInt("prio", kXLPrioDecalDefault));
    shadow->next = texture_entry->head;
    texture_entry->head = shadow;
    gXLObjectCount++;
    return shadow;
}

// Makes the tree shadow list for n shadows; LoadAllPreloaders calls it with its total.
void AllocTreeShadowList(int n) { gTreeShadowList = new ("treeshdwlst") DynamicSimpleArray<Shadow>(n, "treeshdwlst"); }

// Allocates gFanCellItems for the fan cell sizes 4 to 0x40 (doubling), fills it with FillFanCellItems for each size,
// shrinks it and sorts gXLTexEntries with CompareTexEntryPrio; timed with a ScopeTimer.
void XLEndAddObjects(void) {
    ScopeTimer timer("XLEndAddObjects");
    int total = 0;
    for (s16 sz = 4; sz <= 0x40; sz *= 2) {
        int k = 0x400 / (sz * 2);
        total += k * k * 5;
    }
    gFanCellItems = new ("gpobject") DynamicSimpleArray<Item*>(total);
    for (s16 sz = 4; sz <= 0x40; sz *= 2) {
        FillFanCellItems(sz);
    }
    gFanCellItems->Shrink();
    SortArray(gXLTexEntries.data, gXLTexEntries.count, sizeof(TexEntry*), CompareTexEntryPrio);
}

// Switches a decal on or off; the Freestyle arena's object sets and SetTreeShadowOn call it.
void SetXLItemOn(Item* it, u8 on) { it->on = on; }

// Zeroes the two debug counts and empties the fan allocator. The walk over every entry's items does nothing.
void ResetXLStrips(void) {
    gXlObjTriangleCount = 0;
    gXlObjFanCount = 0;
    for (int i = 0; i < gXLTexEntries.count; i++) {
        for (Item* it = gXLTexEntries[i]->head; it; it = it->next) {
        }
    }
    gXlObjFanAllocator->blocks.count = 0;
}

// EndGroundBatch stores the strip's index pointer in each available
// slot and increments gXlObjFanCount only for successful allocations.
void AddStripToCellItems(FanCell* cell, u16** strip) {
    for (Item** pp = cell->items; *pp; pp++) {
        u16** slot = (*pp)->Add(gXlObjFanAllocator);
        if (slot) {
            *slot = *strip;
            gXlObjFanCount++;
        }
    }
}

// n, or 0 when negative; AddStripTriangles adds drawn strip triangles to the count with it.
static inline int Tris(int n) { return n < 0 ? 0 : n; }

// Add the clamped triangle count for a strip after drawing it.
static inline void AddStripTriangles(int count) {
    gXlObjTriangleCount += Tris(count);
}

/* Draws every strip of a list of items. */
static inline void DrawEntryStrips(Item* it, void* verts, int nverts) {
    u16*st;
    int j;
    for (; it; it = it->next) {
        if (!it->head) {
            continue;
        }
        LoadTextureMatrix(0, it->AsObj()->mtx);
        Block<u16*>* c = it->head;
        do {
            for (j = 0; j < c->count; j++) {
                u16** d = c->data;
                st = d[j];
                DrawVertexStrip(verts, nverts, st, st[0] + 1);
                AddStripTriangles(d[j][0] - 1);
            }
            c = c->next;
        } while (c);
        it->Clear();
    }
}

// Draw the markings assigned priority 999 before the world map and ocean. This is when tree shadows draw.
// Each visible shadow has its own texture placement. Discard its waiting triangles if the texture is missing.
// Unused: a road with priority 999 would combine the top-down map, road texture and opacity mask here.
// US settings put all roads after the world map and ocean.
void DrawPrio999Decals(ValVec3* verts, int nverts) {
    u16 **d;
    Block<u16*> *c;
    Item* head;
    int i;
    TexEntry* te;
    u16* st;
    int j;
    for (i = 0; i < gXLTexEntries.count; i++) {
        te = gXLTexEntries[i];
        if (te->prio != kXLPrioBeforeMap) {
            continue;
        }
        head = te->head;
        if (!head) {
            continue;
        }
        if (te->tex != -2) {
            switch (head->type) {
            case kXLObjectDecal:
            case kXLTreeShadow:
                BeginTexturedDrawWorld(te->tex);
                BeginXLObjectFans();
                // Clear items with fan data even when drawing is switched off.
                for (Item* it = te->head; it; it = it->next) {

                    if (!it->head) {
                        continue;
                    }
                    if (it->on) {
                        LoadTextureMatrix(0, it->AsShadow()->mtx);
                        c = it->head;
                        do {
                            for (j = 0; j < c->count; j++) {
                                d = c->data;
                                st = d[j];
                                DrawXLObjectFans(verts, nverts, st, st[0] + 1);
                                AddStripTriangles(d[j][0] - 1);
                            }
                            c = c->next;
                        } while (c);
                    }
                    it->Clear();
                }
                EndXLObjectFans();
                EndTexturedDraw();
                break;
            case kXLRoadObject: {

                BeginTexturedDrawWorld(GetSwlMapTexture());
                BeginVertexStrips();
                SetGroundLayerTexture(te->tex, 1);
                SetGroundLayerTexture(GetRoadOpacityTexture(), 2);
                LoadRoadTexMtx();
                DrawEntryStrips(te->head, verts, nverts);
                SetGroundLayerTexture(-1, 1);
                SetGroundLayerTexture(-1, 2);
                EndVertexStrips();
                EndTexturedDraw();
                break;
            }
            }
        } else {
            for (Item* it = head; it; it = it->next) {
                it->Clear();
            }
        }
    }
}

// GMat::Draw calls this after DrawWorldMapAndOcean. It skips priority 999, which DrawPrio999Decals handles.
// It draws decals and tree shadows as fans and road objects as strips with an opacity texture.
void DrawTransparentObjects(ValVec3* verts, int nverts) {
    // Draw the queued transparent entries (all but priority 999) grouped by texture, then clear their items.
    Item* head;
    Block<u16*> *c;
    u16* st;
    int i;
    int j;
    u16 **d;
    Item* it;
    TexEntry* te;
    for (i = 0; i < gXLTexEntries.count; i++) {
        te = gXLTexEntries[i];
        if (te->prio == kXLPrioBeforeMap) {
            continue;
        }
        head = te->head;
        if (!head) {
            continue;
        }
        if (te->tex != -2) {
            switch (head->type) {

            case kXLObjectDecal:
            case kXLTreeShadow:
                BeginTexturedDrawWorld(te->tex);
                BeginXLObjectFans();
                for (it = te->head; it; it = it->next) {
                    if (!it->head) {
                        continue;
                    }
                    if (it->on) {
                        LoadTextureMatrix(0, it->AsShadow()->mtx);
                        c = it->head;
                        do {
                            for (j = 0; j < c->count; j++) {
                                d = c->data;
                                st = d[j];
                                DrawXLObjectFans(verts, nverts, st, st[0] + 1);
                                AddStripTriangles(d[j][0] - 1);
                            }
                            c = c->next;
                        } while (c);
                    }
                    it->Clear();
                }
                EndXLObjectFans();
                EndTexturedDraw();
                break;
            case kXLRoadObject: {

                // Render layered road-decal strips with the swl map, ground layer, and road opacity textures.
                BeginTexturedDrawWorld(GetSwlMapTexture());
                BeginVertexStrips();
                SetGroundLayerTexture(te->tex, 1);
                SetGroundLayerTexture(GetRoadOpacityTexture(), 2);
                LoadRoadTexMtx();
                DrawEntryStrips(te->head, verts, nverts);
                SetGroundLayerTexture(-1, 1);
                SetGroundLayerTexture(-1, 2);
                EndVertexStrips();
                EndTexturedDraw();
                break;
            }
            }
        } else {
            for (Item* it = head; it; it = it->next) {
                it->Clear();
            }
        }
    }
}

// Skips missing road entries and case-insensitive name matches.
// Otherwise forgets the old texture unless it is -2 and loads the new one.
void SetDecalTextureName(const char* name, int slot) {
    TexEntry* te = gRacingLineTexEntries[slot];
    if (te && strcasecmp(te->name, name) != 0) {
        if (te->tex != -2) {
            gxForgetTexture(te->tex);
        }
        te->SetName(name);
    }
}

namespace {

}  // namespace
