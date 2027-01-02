// Places trees on the course, draws them and detects hits and close passes by trucks.
// For each tree type in treeclass.val, the game looks for placements under the same name
// in version 2 of treelist.trl. It sets each tree on the ground and adds a shadow if configured.
// US courses have no prebuilt ground map (swlmap.tex), so each tree gets a cylinder to detect hits.
// A wider cylinder detects close passes unless the tree type disables Tree Runs or uses the fragile
// tree surface. Tree Runs are on by default. The stunt rules decide which passes count.
// The game updates shaking trees before drawing. As ground detail increases, the nearby tree model
// fades in before the distant camera-facing picture fades out. Both can show together.
// The picture requires a distant model with at most ten triangles in its first mesh.
// With one race view, water reflections can show these pictures up to 300 metres from the camera.
// Reflections on the truck search nearby patches of ground separately. Split screen skips trees
// in both kinds of reflection. Destroying a tree hides it and its shadow.
// Resetting race physics restores both. Ground cleanup releases the placements and models.
// Runs but does nothing: resetting the world also asks for a tree reset, which leaves all trees as they are.
// Talks to: groundvis, graf, treehit, xlobj, faninfo, surftype, stunts, water, cenvmap, model.
#include <stddef.h>
#include "game/xlobj.h"
#include "game/terrpick.h"
#include "game/ground.h"
#include "game/mem.h"
#include "game/texture.h"
#include "game/res.h"
#include <string.h>
#include "game/common.h"
#include "game/modelinfo.h"
#include "game/model.h"
#include "game/treehit.h"
#include "game/trackobj.h"
#include "game/mrender.h"
#include "game/gndtex.h"
#include "game/sysupdate.h"
#include "game/tedash.h"
#include "game/surftype.h"
#include "game/groundvis.h"
#include "game/world.h"
#include "game/swlmap.h"

#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/faninfo.h"
#include "game/tree.h"
#include <revolution/MTX/vec.h>
#include <math.h>
#include "game/collshape.h"
#include "game/rmtx.h"
#include "game/shapes.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/trackmod.h"
#include "game/gmat.h"
#include "game/umat.h"
#include "game/floatops.h"

// Query cell scale.
const f32 kTreeCellScale = 2;



// A fan-grid draw cell (0x10): which placed trees it covers.
// next: the next cell in the same fan cell's list.
struct TCell {
    TCell* next;  // offset 0x0
    // Fan-grid cell x the cell is linked into.
    s16 x;        // offset 0x4
    s16 z;        // offset 0x6
    // Trees from first on in the set's list.
    s16 count;    // offset 0x8
    // Index in the set's list of the cell's first tree.
    s16 first;    // offset 0xA
    // -1 after a draw (and at load); each frame 1 (lod < 8), the blend (lod 8) or 0, from SetFanCellTreeFade.
    f32 fade;     // offset 0xC
    void Swap();
};

class CollShape;

#include "game/simplearray.h"
#include "game/safedelete.h"
#include "game/vecmul.h"
#include "game/vec3_inl.h"
#include "game/preload.h"
#include "game/v2.h"

// The arrays as stored in the file (count, then data offset).
template <class T>
struct TFileArray {
    u32 n;   // offset 0x0
    T* data; // offset 0x4
};

// Allocates a list under the given tag. The list shares all its entries with the file.
template <class T>
SimpleArray<T>* CopyFileArray(const char* tag, TFileArray<T>* f) {
    SimpleArray<T>* a = new (tag) SimpleArray<T>(f->data, f->n);
    a->count += f->n;
    return a;
}

// Turns a file offset into a pointer.
template <class T>
T* Rebase(T* off, u8* base) {
    return (T*)((u8*)off + (u32)base);
}

struct TreeSet {
    // Deletes the copied near cells, frame cells and tree list in that order via SafeDelete.
    ~TreeSet(void) {
        SafeDelete(near);
        SafeDelete(frames);
        SafeDelete(list);
    }
    // A copy of the list entry's placed trees of this type, each set up by InitTreeRec.
    SimpleArray<TreeRec>* list;  // offset 0x0
    // Cells drawn as models (DrawTreeModels) and by the far batch.
    SimpleArray<TCell>* frames;  // offset 0x4
    // Cells drawn as billboards (DrawTreeBillboards); FindTreeForCell tests membership here.
    SimpleArray<TCell>* near;    // offset 0x8
};

// A trunk cylinder.
struct TCyl {
    // Midpoint of "cyl_p1" and "cyl_p2" in the model's space.
    RVec3 center;  // offset 0x0
    // Unit direction from "cyl_p2" to "cyl_p1", in the model's space.
    RVec3 axis;    // offset 0xC
    // Half the distance from cyl_p1 to cyl_p2; the run solid adds 2.5.
    f32 half;     // offset 0x18
    // "rad": trunk radius before the tree's scale; the run solid adds 7.5.
    f32 rad;      // offset 0x1C
};

// Each tree type has a near model and a far model.
struct TreeModel {
    ModelInfo* model;
    // The model's first primitive, drawn for every tree of the type.
    MPrim* prim;
    // The model's texture (GetTreeTexture), forgotten on Release.
    s32 texture;
    // Triangles in prim; a far model must have at most 10 to be drawn as billboards.
    s32 tris;

    void Load(const char* name);
    // Forgets the texture and releases model info, clearing only the model pointer.
    void Release(void) {
        gxForgetTexture(texture);
        ReleaseModelInfo(model);
        model = 0;
    }
};

// A tree type (0x60).
struct TreeType {
    // "name": the treelist.trl entry this type takes its trees from.
    const char* name;  // offset 0x0
    // "tree_shadow" child; with one, the type's trees get shadows.
    ValueNode* shadow; // offset 0x4
    // "near_model": drawn as models in the set's frames cells (DrawTreeModels).
    TreeModel near;      // offset 0x8
    // "far_model": drawn as camera-facing billboards.
    TreeModel far;       // offset 0x18
    // Index into treehit.cpp's tree classes (InitializeTreeClass).
    s32 cls;           // offset 0x28
    // "surf_type" (default "tree", 115) for the trunk solid; tree_fragile (116) types get no run solid.
    s32 surf;          // offset 0x2C
    // "tree_run" (default 1): adds the wider surface-1003 solid; one shipped type turns it off.
    u8 run;            // offset 0x30
    TCyl cyl;          // offset 0x34
    // "base_rad": the tree sinks by it times the ground normal's horizontal length.
    f32 baseRad;       // offset 0x54
    // Null when treelist.trl has no entry for the type.
    TreeSet* set;      // offset 0x58
    // "sway_radius" (default 0; no shipped file sets it); never read.
    f32 sway;          // offset 0x5C
};

struct TListEntry {
    char name[0x20];             // offset 0x0
    // Placed trees ("frame_list" copy), byte-swapped at load.
    TFileArray<TreeRec> list;    // offset 0x20
    // Cells for the model pass (TreeSet::frames).
    TFileArray<TCell> frames;    // offset 0x28
    // Cells for the billboard pass (TreeSet::near).
    TFileArray<TCell> near;      // offset 0x30
};

struct TListFile {
    u32 n;               // offset 0x0
    // n entries, rebased from a file offset at load.
    TListEntry* entries; // offset 0x4
};

struct TRot {
    f32 x;      // offset 0x0
    f32 z;      // offset 0x4
    // Facing: the stored z axis's x, z, normalized.
    f32 dx;     // offset 0x8
    // Facing: the stored z axis's z, normalized with dx.
    f32 dz;     // offset 0xC
    // Length of the stored z axis; scales the model and its solids.
    f32 scale;  // offset 0x10
};


class TreePreloader : public Preloader {
public:
    virtual s32 Size(void);
    virtual void Load(void);
    virtual ~TreePreloader(void);
};

u32 gTreesDrawn;  // trees drawn
u32 gTreeTriangleCount;  // triangles drawn
bool gTreesCollide; // trees collide
ValueTable* gTreeClassTable;
TListFile* gTreeListFile;
TreePreloader* gTreePreloaderPtr;

FixedSimpleArray<TreeType, 16> gTreeTypes;

// GetTreeTexture's loader: LoadOptionalTexture, so it loads the texture (GetTreeTexture checked it exists).
s32 CheckResourceExists(const char* name) { return LoadOptionalTexture(name); }

// True when the node is named "dyno"; IsTreeDyno's test.
int IsTreeDynoNode(ValueNode* node) { return strcasecmp("dyno", node->GetName()) == 0; }

// LoadTreeClassData's filter for treeclass.val: the dyno nodes become tree types.
int IsTreeDyno(ValueNode* node) { return IsTreeDynoNode(node); }

// Finds the fan cell by x, z and size and prepends the tree cell to its linked list.
void AddTreeCellToFanCell(s16 x, s16 z, s16 size, TCell* c) {
    FanCell* f = GetFanCell(x, z, size);
    c->next = f->head;
    f->head = c;
}

// Returns the largest power of two up to 512 that divides x + 512.
s16 GetFanCellSize(s16 x) {
    int m = 0x1FF;
    s16 v = x + 0x200;
    while (v & m) {
        m >>= 1;
    }
    return m + 1;
}

// Links each tree cell at the head of its fan cell's list, using X to select the fan cell size.
void LinkTreeCells(SimpleArray<TCell>* a) {
    for (int i = 0; i < a->count; i++) {
        TCell* c = a->At(i);
        AddTreeCellToFanCell(c->x, c->z, GetFanCellSize(c->x), c);
    }
}

// The model's first primitive (its first element's prim); TreeModel::Load keeps it for drawing.
MPrim* GetModelPrim(ModelInfo* model) { return model->elems->prim; }

// Checks the model's image resource before loading the texture and calls GamePanic if it is missing.
s32 GetTreeTexture(const ModelInfo* model) {
    const char* name = GetImageRefName(model->elems);
    if (!ResourceExists(name)) {
        GamePanic("tree: Missing texture %s", name);
    }
    return LoadTextureWithLoader(CheckResourceExists, name);
}

// Scales the ground normal's XZ length by the trunk base radius to get the tree's downward offset.
f32 ScaledHorizontalLength(const RVec3* v, f32 k) {
    return k * (f32)sqrt(Sq(v->x) + Sq(v->z));
}


// Builds the grounded, scaled tree matrix and its cylinder collision frame
// for InitTreeRec, writing the terrain normal out to normal.
void TransformTreeMatrix(ValMatrix* src, ValMatrix* dst, RVec3* normal, const TRot* placement,
                         const TreeType* tree_type) {
    src->pos.x = placement->x;
    src->pos.y = 0.0f;
    src->pos.z = placement->z;
    src->rot.z.x = placement->dx;
    src->rot.z.y = 0.0f;
    src->rot.z.z = placement->dz;
    src->rot.y.x = 0.0f;
    src->rot.y.y = 1.0f;
    src->rot.y.z = 0.0f;
    PSVECCrossProduct(&src->rot.y, &src->rot.z, &src->rot.x);
    RVec3 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    GetGroundPointAndNormal(&src->pos, &up, 0);
    *normal = up;
    src->pos.y -= ScaledHorizontalLength(&up, tree_type->baseRad);
    RVec3 c;
    MulVecM(&c, &tree_type->cyl.center, src->rot);
    ScaleVector(&c, c, placement->scale);
    AddVec3(&dst->pos, src->pos, c);
    MulVecM(&dst->rot.z, &tree_type->cyl.axis, src->rot);
    dst->rot.x.x = 1.0f;
    dst->rot.x.y = 0.0f;
    dst->rot.x.z = 0.0f;
    PSVECCrossProduct(&dst->rot.z, &dst->rot.x, &dst->rot.y);
    PSVECCrossProduct(&dst->rot.y, &dst->rot.z, &dst->rot.x);
    PSVECNormalize(&dst->rot.y, &dst->rot.y);
    PSVECNormalize(&dst->rot.x, &dst->rot.x);
    f32 s = placement->scale;
    ScaleVector(&src->rot.x, src->rot.x, s);
    ScaleVector(&src->rot.y, src->rot.y, s);
    ScaleVector(&src->rot.z, src->rot.z, s);
}

// Builds a tube with the scaled cylinder radius and half height and assigns the supplied surface.
CollShape* CreateTreeVolume(const TCyl* cylinder, int id, f32 scale) {
    f32 k = 50000.0f;
    f32 r = cylinder->rad * scale;
    f32 h = cylinder->half * scale;
    TubeShape* s = new ("tree-volume") TubeShape(k, r, h);
    s->SetSurface(id);
    return s;
}

// Sets the tree's matrix and its cylinder frame from the placement and registers it with RegisterTreeHit. When
// gTreesCollide, adds a "tree-volume" solid (surf) with that handle as event and sets drop to mtx.pos.y less its y; a
// tree_run type not of surface 0x74 adds one more, radius 7.5 and half 2.5 larger, surface 1003. Else vol, drop are 0.
void InitTreeRec(TreeRec* tr, const TRot* placement, const TreeType* tree_type) {
    ValMatrix m;
    TransformTreeMatrix(&tr->mtx, &m, (RVec3*)tr, placement, tree_type);
    s32 hit = RegisterTreeHit(&tr->mtx, tree_type->cls);
    if (gTreesCollide) {
        f32 s = placement->scale;
        tr->vol = AddSolObj(CreateTreeVolume(&tree_type->cyl, tree_type->surf, s), &m, hit);
        tr->drop = tr->mtx.pos.y - tr->vol->pos.y;
        if (tree_type->run && tree_type->surf != 0x74) {
            TCyl c;
            c = tree_type->cyl;
            c.rad += 7.5f;
            c.half += 2.5f;
            AddSolObj(CreateTreeVolume(&c, 1003, placement->scale), &m, hit);
        }
    } else {
        tr->vol = 0;
        tr->drop = 0.0f;
    }
    tr->hit = 0;
}

// Reads a tree class's trunk cylinder from its two end points.
static inline void ReadCyl(TreeType* tree_type, ValueNode* node) {
    const ValVec3 p1 = node->GetVec3("cyl_p1");
    const ValVec3 p2 = node->GetVec3("cyl_p2");
    tree_type->cyl.center = RVec3(Lerp(p1.x, p2.x, 0.5f), Lerp(p1.y, p2.y, 0.5f), Lerp(p1.z, p2.z, 0.5f));
    SubtractVec3(&tree_type->cyl.axis, p1, p2);
    tree_type->cyl.half = PSVECMag(&tree_type->cyl.axis) / 2.0f;
    PSVECNormalize(&tree_type->cyl.axis, &tree_type->cyl.axis);
}

// Loads the tree model and stores its first primitive, texture ID and the triangle count reported for that primitive.
inline void TreeModel::Load(const char* name) {
    model = LoadModelWithLoader(LoadModelInfo, name);
    prim = GetModelPrim(model);
    texture = GetTreeTexture(model);
    tris = GetModelDataTriCount(prim);
}

// Loads treeclass.val and, for each dyno tree class, adds a tree type with its name, shadow, far and near models,
// sway_radius, tree_run (default 1), surface type (default "tree"), class, and trunk cylinder (rad and base_rad).
void LoadTreeClassData(void) {
    TreeType* t;
    gTreeClassTable = LoadTableWithLoader(TryLoadValueTable, "treeclass.val");
    if (gTreeClassTable) {
        ValueNode* node;
        for (int i = 0; (node = gTreeClassTable->GetChild(i)) != 0; i++) {
            if (IsTreeDyno(node)) {
                t = gTreeTypes.Add();
                t->name = node->GetValue("name");
                t->shadow = node->FindChild("tree_shadow");
                t->far.Load(node->GetValue("far_model"));
                t->near.Load(node->GetValue("near_model"));
                t->sway = node->GetFloat("sway_radius", 0.0f);
                t->run = node->GetBool("tree_run", 1);
                t->surf = GetSurfaceTypeId(node->GetString("surf_type", "tree"));
                t->cls = InitializeTreeClass(node);
                ReadCyl(t, node);
                t->cyl.rad = node->GetFloat("rad");
                t->baseRad = node->GetFloat("base_rad");
                t->set = 0;
            }
        }
    }
}

// For each tree type, deletes its tree set and releases its far and near models, then empties gTreeTypes and frees
// gTreeClassTable (treeclass.val). FreeTrees calls it.
void FreeTreeTypeList(void) {
    for (int i = 0; i < gTreeTypes.count; i++) {
        TreeType& t = gTreeTypes[i];
        SafeDelete(t.set);
        t.far.Release();
        t.near.Release();
    }
    gTreeTypes.count = 0;
    if (gTreeClassTable) {
        FreeValueTable(gTreeClassTable);
        gTreeClassTable = 0;
    }
}

// Returns the set's list count if shadow and set are present, or zero otherwise.
s32 CountTreeShadows(TreeType* t) {
    s32 n = 0;
    if (t->shadow && t->set) {
        n = t->set->list->count;
    }
    return n;
}

// For a type with a "tree_shadow" node and a tree set, adds a tree shadow at each tree's x and z (scale mtx.rot.y.y)
// and keeps it in the tree's hit. TreePreloader::Load calls it for every type.
void AddTreeShadowsOfType(TreeType* t) {
    TreeRec* tr;
    if (t->shadow && t->set) {
        int n = t->set->list->count;
        for (int i = 0; i < n; i++) {
            tr = t->set->list->At(i);
            V2C p;
            p.SetXZ(tr->mtx.pos);
            f32 s = tr->mtx.rot.y.y;
            tr->hit = AddTreeShadow(t->shadow, &p, s);
        }
    }
}

// Returns the first matching tree list entry by name, or null on a miss.
TListEntry* FindListEntryByName(TListFile* list_file, const char* name) {
    for (u32 i = 0; i < list_file->n; i++) {
        if (strcmp(list_file->entries[i].name, name) == 0) {
            return &list_file->entries[i];
        }
    }
    return 0;
}

void LoadListFile(TListFile* list_file, u8* base);
void InitTreeRec(TreeRec* tr, const TRot* placement, const TreeType* tree_type);

// Makes the tree set of one list entry.
static inline TreeSet* CreateTreeSet(TListEntry* entry, TreeType* tree_type) {
    TreeRec* tr;
    TreeSet* s = new ("treelist") TreeSet;
    if (s) {
        s->list = CopyFileArray("tree:frame_list", &entry->list);
        s->frames = CopyFileArray("tree:near_list", &entry->frames);
        s->near = CopyFileArray("tree:near_list", &entry->near);
        int n = s->list->count;
        for (int j = 0; j < n; j++) {
            tr = &s->list->data[j];
            TRot r;
            r.x = tr->mtx.pos.x;
            r.z = tr->mtx.pos.z;
            r.scale = PSVECMag(&tr->mtx.rot.z);
            r.dx = tr->mtx.rot.z.x;
            r.dz = tr->mtx.rot.z.z;
            f32 inv = 1.0f / (f32)sqrt(Len2(r.dx, r.dz));
            r.dx *= inv;
            r.dz *= inv;
            InitTreeRec(&s->list->data[j], &r, tree_type);
            if ((j & 0x3F) == 0) {
                KeepSystemAlive();
            }
        }
        LinkTreeCells(s->frames);
        LinkTreeCells(s->near);
    }
    return s;
}

// Gets "treelist.trl" ('TLST'), which must be version 2 (any other is fatal), byte-swaps and relocates it when it comes
// swapped, and gives each tree type the tree set of the list entry with its name (0 when there is none).
void LoadTreeListFile(void) {
    u32 version = 0;
    bool swapped;
    gTreeListFile = (TListFile*)ResourceGet("treelist.trl", 'TLST', &version, 0, 0, &swapped);
    if (gTreeListFile) {
        if (version == 2) {
            if (swapped) {
                LoadListFile(gTreeListFile, (u8*)(gTreeListFile + 1));  // offsets count from the header's end
            }
            for (int i = 0; i < gTreeTypes.count; i++) {
                TreeType* t = &gTreeTypes[i];
                TListEntry* e = FindListEntryByName(gTreeListFile, t->name);
                if (e) {
                    t->set = CreateTreeSet(e, t);
                } else {
                    t->set = 0;
                }
            }
        } else {
            GamePanic("tree: bad treelist version %d", version);
        }
    }
}

void FixFileArrayHeader(TFileArray<TCell>* a, u8* base);
void FixTreeArray(TFileArray<TreeRec>* a, u8* base);

// Rebases three arrays from the end of the file header, swaps only the matrix per tree and calls Swap on each cell.
static inline void FixEntry(TListEntry* entry, u8* base) {
    FixTreeArray(&entry->list, base);
    FixFileArrayHeader(&entry->frames, base);
    FixFileArrayHeader(&entry->near, base);
}

// Swaps the tree list header, rebases its entries from the header's end and fixes each entry.
void LoadListFile(TListFile* list_file, u8* base) {
    SwapWord(&list_file->n);
    SwapWord(&list_file->entries);
    list_file->entries = Rebase(list_file->entries, base);
    for (u32 i = 0; i < list_file->n; i++) {
        FixEntry(&list_file->entries[i], base);
    }
}

/* Byte-swaps one cell read from the file and clears its fade. */
inline void TCell::Swap() {
    SwapHalf(&x);
    SwapHalf(&z);
    SwapHalf(&count);
    SwapHalf(&first);
    fade = -1.0f;
}

// Rebases the cell array after swapping its header. Each cell is swapped and its fade set to -1.
void FixFileArrayHeader(TFileArray<TCell>* a, u8* base) {
    SwapWord(&a->n);
    SwapWord(&a->data);
    a->data = Rebase(a->data, base);
    for (u32 i = 0; i < a->n; i++) {
        a->data[i].Swap();
    }
}

// Swaps and rebases the tree list array header, then swaps only the matrix in each record.
void FixTreeArray(TFileArray<TreeRec>* a, u8* base) {
    SwapWord(&a->n);
    SwapWord(&a->data);
    a->data = Rebase(a->data, base);
    for (u32 i = 0; i < a->n; i++) {
        SwapWords(&a->data[i].mtx, sizeof(a->data[i].mtx) / sizeof(u32));
    }
}

// The race view and water reflection draw trees on patches of ground marked for that view.
// The search for trees to reflect on the truck ignores those marks.
static inline bool Live(TCell* cell) { return cell->fade >= 0.0f; }

// Sets tree Y to volume Y plus the stored drop only if the volume exists and current tree Y exceeds -2000.
static inline void Settle(TreeRec* tr) {
    if (tr->vol && tr->mtx.pos.y > -2000.0f) {
        tr->mtx.pos.y = tr->vol->pos.y + tr->drop;
    }
}

// The trees of one type close to the camera, drawn as models; the cells are marked as drawn (fade -1).
static inline void DrawTreeModels(TreeType* t, SimpleArray<TreeRec>* trees, SimpleArray<TCell>* cells) {
    BeginTexturedDrawWorld(GetSwlMapTexture());
    BeginGroundModelBatch(&t->near.prim->surface, t->near.texture);
    for (int j = 0; j < cells->count; j++) {
        TCell* c = &(*cells)[j];
        f32 a = LerpRange(0.375f, 0.475f, 0.0f, 1.0f, c->fade);
        if (Live(c) && a > 0.1f) {
            MPrim* prim = t->near.prim;
            s32 tris = t->near.tris;
            for (int n = c->first; n < c->first + c->count; n++) {
                TreeRec* tr = &(*trees)[n];
                Settle(tr);
                DrawGroundModel(&prim->surface, &tr->mtx, a);
                gTreesDrawn++;
                gTreeTriangleCount += tris;
            }
            c->fade = -1.0f;
        }
    }
    EndGroundModelBatch();
    EndTexturedDraw();
}

// The same for the trees further away, drawn as flat pictures that face the camera.
static inline void DrawTreeBillboards(TreeType* t, SimpleArray<TreeRec>* trees, SimpleArray<TCell>* cells) {
    if (t->far.tris <= 10) {
        BeginTexturedDrawWorld(GetSwlMapTexture());
        BeginGroundModelBatch(&t->far.prim->surface, t->far.texture);
        ValMatrix cam;
        ValMatrix m;
        CalculateBillboardFrame(&cam);
        for (int j = 0; j < cells->count; j++) {
            TCell* c = &(*cells)[j];
            if (Live(c)) {
                f32 a = LerpRange(0.525f, 0.625f, 1.0f, 0.0f, c->fade);
                if (a > 0.1f) {
                    MPrim* prim = t->far.prim;
                    s32 tris = t->far.tris;
                    for (int n = c->first; n < c->first + c->count; n++) {
                        TreeRec* tr = &(*trees)[n];
                        Settle(tr);
                        f32 s = tr->mtx.rot.y.y;
                        m.pos = tr->mtx.pos;
                        ScaleVector(&m.rot.x, cam.rot.x, s);
                        ScaleVector(&m.rot.y, cam.rot.y, s);
                        ScaleVector(&m.rot.z, cam.rot.z, s);
                        DrawGroundModel(&prim->surface, &m, a);
                        gTreesDrawn++;
                        gTreeTriangleCount += tris;
                    }
                }
                c->fade = -1.0f;
            }
        }
        EndGroundModelBatch();
        EndTexturedDraw();
    }
}

// Zeroes gTreeTriangleCount and gTreesDrawn, then for each tree type with a set draws its frames cells with the near
// model and its near cells as camera-facing far-model pictures (when the far model has at most 10 triangles).
void DrawAllTrees(void) {
    gTreeTriangleCount = 0;
    gTreesDrawn = 0;
    for (int i = 0; i < gTreeTypes.count; i++) {
        TreeType* t = &gTreeTypes[i];
        if (t->set) {
            DrawTreeModels(t, t->set->list, t->set->frames);
            DrawTreeBillboards(t, t->set->list, t->set->near);
        }
    }
}

// Starts the tree hit system, loads the tree classes, registers the "tree-count" and "tree-tri-count" stats, sets
// gTreesCollide to !HasSwlmap(), loads the tree list file when HasSwlmap() and makes gTreePreloaderPtr.
void InitTrees(void) {
    InitializeTreeHitSystem();
    LoadTreeClassData();
    AddTedashStat("tree-count", &gTreesDrawn);
    AddTedashStat("tree-tri-count", &gTreeTriangleCount);
    int x = HasSwlmap();
    gTreesCollide = x == 0;
    if (x) {
        LoadTreeListFile();
    }
    gTreePreloaderPtr = new ("tree-ixfg") TreePreloader;
}

// Calls LoadTreeListFile before initializing tree obstacles.
void LoadTrees(void) {
    LoadTreeListFile();
    InitializeTreeObstacles();
}

void FreeTreePreloader(TreePreloader** preloader);

// ShutdownGroundVis frees the tree types, releases any tree list
// file and cleans up tree data and the preloader.
void FreeTrees(void) {
    FreeTreeTypeList();
    if (gTreeListFile) {
        ReleaseResource(gTreeListFile);
        gTreeListFile = 0;
    }
    CleanUpTreeData();
    FreeTreePreloader(&gTreePreloaderPtr);
}

// Deletes a nonnull tree preloader and clears the caller's pointer to it.
void FreeTreePreloader(TreePreloader** preloader) {
    if (*preloader) {
        delete *preloader;
        *preloader = 0;
    }
}

// Does nothing; FreeTrees deletes the preloader through FreeTreePreloader.
TreePreloader::~TreePreloader(void) {}

// DrawAllTrees for DrawUIGround (the car screen); unlike UpdateAndDrawTrees it skips shakes and the enable test.
void DrawTrees(void) { DrawAllTrees(); }

// Updates tree shakes at world time, then calls DrawAllTrees if trees are enabled.
void UpdateAndDrawTrees(void) {
    UpdateTreeShakeAnimations(GetWorldTime());
    if (AreTreesEnabled()) {
        DrawAllTrees();
    }
}

// The trees of one type out to `range`, as flat pictures that fade out over the last 50 m.
static inline void DrawFarBillboards(TreeType* t, SimpleArray<TreeRec>* trees, SimpleArray<TCell>* cells, f32 range) {
    if (t->far.tris <= 10) {
        BeginTexturedDrawWorld(GetSwlMapTexture());
        BeginGroundModelBatch(&t->far.prim->surface, t->far.texture);
        f32 r2 = Sq(range);
        f32 fade = 50.0f;
        f32 in = range - fade;
        f32 span = r2 - Sq(in);
        ValMatrix cam;
        CalculateBillboardFrame(&cam);
        const ValVec3* eye = &GetViewCamera(-1)->pos;
        for (int j = 0; j < cells->count; j++) {
            TCell* c = &(*cells)[j];
            if (Live(c)) {
                MPrim* prim = t->far.prim;
                for (int n = c->first; n < c->first + c->count; n++) {
                    TreeRec* tr = &(*trees)[n];
                    f32 d = PSVECSquareDistance(&tr->mtx.pos, eye);
                    if (d <= r2) {
                        f32 a = (r2 - d) / span;
                        a = MinF(1.0f, a);
                        ValMatrix m;
                        f32 s = tr->mtx.rot.y.y;
                        m.pos = tr->mtx.pos;
                        ScaleVector(&m.rot.x, cam.rot.x, s);
                        ScaleVector(&m.rot.y, cam.rot.y, s);
                        ScaleVector(&m.rot.z, cam.rot.z, s);
                        DrawGroundModel(&prim->surface, &m, a);
                    }
                }
            }
        }
        EndGroundModelBatch();
        EndTexturedDraw();
    }
}

// When AreTreesEnabled (inside BeginGroundDraw/EndGroundDraw), zeroes the tree counters and draws each type's live
// frames cells within range of view camera -1 as far-model pictures fading over the last 50 (far model <= 10 tris).
void RenderFarTreeBatch(f32 range) {
    BeginGroundDraw();
    if (AreTreesEnabled()) {
        gTreeTriangleCount = 0;
        gTreesDrawn = 0;
        for (int i = 0; i < gTreeTypes.count; i++) {
            TreeType* t = &gTreeTypes[i];
            if (t->set) {
                DrawFarBillboards(t, t->set->list, t->set->frames, range);
            }
        }
    }
    EndGroundDraw();
}

// Sets the fade of every tree cell in the fan cell's list to 1.0f when lod is below 8, to blend when it is 8 and to
// 0.0f above 8.
void SetFanCellTreeFade(FanCell* fan_cell, s16 lod, f32 blend) {
    f32 v;
    if (lod < 8) {
        v = 1.0f;
    } else if (lod == 8) {
        v = blend;
    } else {
        v = 0.0f;
    }
    for (TCell* tree_cell = fan_cell->head; tree_cell; tree_cell = tree_cell->next) {
        tree_cell->fade = v;
    }
}

// Finds the tree record containing this matrix and sets the shadow item's on flag if the item exists.
void SetTreeShadowOn(ValMatrix* m, u8 on) {
    TreeRec* tr = (TreeRec*)((u8*)m - offsetof(TreeRec, mtx));
    if (tr->hit) {
        SetXLItemOn(tr->hit, on);
    }
}

// Returns the tree type whose set's near cell array holds cell (by address), or 0 when no type does.
TreeType* FindTreeForCell(TCell* cell) {
    int in;
    TreeType* t = gTreeTypes.data;
    for (int i = 0; i < gTreeTypes.count; i++, t++) {
        if (t->set) {
            in = 0;
            TCell* const start = t->set->near->At(0);
            if (cell >= start && cell < start + t->set->near->Count()) {
                in = 1;
            }
            if (in) {
                return t;
            }
        }
    }
    return 0;
}

// For each tree cell in the nine fan cells around pos / kTreeCellScale whose type has a set and a far model of at most
// 10 triangles, calls cb with the far texture, first tree position, sizeof(TreeRec), tree count, half width and height.
void ForEachNearbyTree(const ValVec3* pos, TreeQuery cb) {
    s16 bx = ((s16)(pos->x / kTreeCellScale) / 128) * 128 + 0x40;
    s16 bz = ((s16)(pos->z / kTreeCellScale) / 128) * 128 + 0x40;
    for (int i = -0x80; i <= 0x80; i += 0x80) {
        for (int j = -0x80; j <= 0x80; j += 0x80) {
            FanCell* f = GetFanCell(bx + i, bz + j, 0x40);
            for (TCell* c = f->head; c; c = c->next) {
                TreeType* t = FindTreeForCell(c);
                if (t->set && t->far.tris <= 10) {
                    TreeRec* tr = &t->set->list->data[c->first];
                    ModelInfo* m = t->far.model;
                    f32 w = m->box[1] - m->box[0];
                    f32 h = m->box[3] - m->box[2];
                    cb(t->far.texture, &tr->mtx.pos, sizeof(TreeRec), c->count, w / 2.0f, h);
                }
            }
        }
    }
}

// Sums the tree shadow counts across all tree types.
s32 TreePreloader::Size(void) {
    s32 n = 0;
    for (int i = 0; i < gTreeTypes.count; i++) {
        n += CountTreeShadows(&gTreeTypes[i]);
    }
    return n;
}

// Visits every tree type to add shadows, with the helper skipping types that lack a shadow or tree set.
void TreePreloader::Load(void) {
    for (int i = 0; i < gTreeTypes.count; i++) {
        AddTreeShadowsOfType(&gTreeTypes[i]);
    }
}
