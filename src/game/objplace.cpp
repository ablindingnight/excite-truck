// Scattered ground models come from the material sets in umat.val. Each set reads mat1, mat2 and
// so on until the first gap. Each layer gives its object entries runs in a table of 128 slots.
// An object's weight is its run length. Gaps and the model name "nul" both leave bare ground.
// A shuffled list of numbers sets the random gap before each run. The shipped layers keep each run together.
// Unused with these tables: shuffling the finished slots, trimming excess weight, swaying models
// and turning them to face the camera.
// When the ground set changes, skagbag uses the low seven bits of each point ID to find a list
// for each of six possible layers. An absent layer, empty slot or "nul" entry gives no list.
// A named model that fails to load stops the game.
// Each view rebuilds the visible lists. Ground visibility picks the material layer and queues
// the point's position, ID and opacity. The shared pool has 96 blocks of 64 positions.
// If another block is needed when the pool is full, the game counts and drops that placement.
// The low four ID bits pick one of 16 rotations and scales prepared for the object.
// The race draw needs a ground weight table. The car screen also draws the lists.
// Ground shutdown releases the pool and the sets.
// Talks to: umat, groundvis, skagbag, world, model, texture, mrender.
#include "game/objplace.h"
#include "game/mem.h"
#include "game/texture.h"
#include "game/res.h"
#include <string.h>
#include "game/common.h"
#include "game/umat.h"
#include "game/gndtex.h"
#include "game/modelinfo.h"
#include "game/model.h"
#include "game/random.h"
#include "game/rvec.h"
#include "game/vec3_inl.h"

#include "game/tedash.h"
#include "game/world.h"
#include "game/swlmap.h"
#include "game/mrender.h"

#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/blockalloc.h"
#include <math.h>
#include "game/trackmod.h"
#include "game/gmat.h"

namespace {

// One queued instance.
struct ObjLoc {
    u16 id;     // offset 0x0: the skag point's id; Draw uses its low four bits for the rotation
    RVec3 pos;  // offset 0x4
    f32 alpha;  // offset 0x10: the fade alpha DrawGroundModel takes (1 or the cell's fade)
};

}  // namespace

struct ObjList : BlockList<ObjLoc, 64> {};

namespace {

// Swaps two elements by unsigned index.
template <class T>
inline void SwapAt(T* a, u32 i, u32 j) {
    T t = a[i];
    a[i] = a[j];
    a[j] = t;
}

// Swaps each entry except the last with a randomly chosen later entry.
template <class T>
void Shuffle(T* a, int n) {
    for (int i = 0; i < n - 1; i++) {
        int j = RandomIntInRange(0, i + 1, n);
        SwapAt(a, i, j);
    }
}

}  // namespace

namespace {

typedef BlockAllocator<ObjLoc, 64> ObjAllocator;

struct ObjModel {
    // Unused default constructor. Sets the texture handle to -2 and leaves the model pointer unset.
    ObjModel(void) { tex = -2; }
    ObjModel(ValueNode* source);
    // Releases the ground object's texture when loaded (tex != -2) and
    // drops its model info reference if present.
    ~ObjModel(void) {
        if (tex != -2) {
            gxForgetTexture(tex);
            tex = -2;
        }
        if (model) {
            ReleaseModelInfo(model);
        }
    }
    ModelInfo* model;  // offset 0x0
    // The surface of the model's first primitive; only it is drawn.
    Surf* surf;        // offset 0x4
    // -2 when no texture is loaded.
    s32 tex;      // offset 0x8
};

struct ObjRot {
    // The rows of m, scaled.
    void Set(const Mat3& m) {
        ScaleVector(&rot.x, m.x, scale);
        ScaleVector(&rot.y, m.y, scale);
        ScaleVector(&rot.z, m.z, scale);
    }
    // Picks a scale within the supplied bounds and sets a random Y rotation over a full turn.
    void Randomize(const ObjScale& limits) {
        scale = GetRandomFloatInRange(0, limits.min, limits.max);
        SetRotY(GetRandomFloatInRange(0, 0.0f, 2.0f * M_PI));
    }
    // Builds a Y rotation and scales all three axes by the stored scale.
    void SetRotY(f32 angle) {
        rot.SetRotY(angle);
        Set(rot);
    }
    // Rotation with scale folded in; Draw rewrites it for axis_facing and sway.
    Mat3 rot;   // offset 0x0
    f32 scale;  // offset 0x24
};

struct ObjectPlacer {
    ObjectPlacer(ValueNode* node);
    // Deletes the placement model when its material's placers are freed.
    ~ObjectPlacer(void) { SafeDelete(model); }

    void InitializeFromConfig(ValueNode* node);
    void Draw(ValMatrix* x);
    // Slots it takes out of the material's 128 (data "weight", default 1); trimmed if over.
    s32 weight;        // offset 0x0
    // Data "axis_facing": its objects turn to the camera.
    u8 facing;         // offset 0x4
    // Data "sway_radius": above 0, the up axis circles by this much.
    f32 sway;          // offset 0x8
    ObjModel* model;   // offset 0xC
    // Instances queued by QueueObjLoc for Draw.
    ObjList list;      // offset 0x10
    // 16 random turns and scales; an instance uses rots[id & 15].
    ObjRot rots[16];   // offset 0x18
    ObjScale scale;    // offset 0x298: dirty asks for new rotations
    // The data's "model" value, also the density tweaker's label.
    const char* name;  // offset 0x2A4
};

struct MatPlacer {
    void GetTweakers(SimpleArray<ObjItem>* out, u8** clumpyOut);
    MatPlacer(ValueNode* node, int index);
    // Deletes each ObjectPlacer in placers and resets the list count to zero.
    ~MatPlacer(void) {
        for (int k = 0; k < placers.count; k++) {
            delete placers[k];
        }
        placers.count = 0;
    }

    void InitializeFromConfig(ValueNode* node, int index);
    void Rebuild(void);
    // Counts placers when clearing lists. The weight trim also asks for this count, but shipped totals stay below 128.
    int NumPlacers(void) const { return placers.count; }
    // Sums the placer weights. An empty list gives zero.
    int TotalWeight(void) {
        int total = 0;
        for (int i = 0; i < placers.count; i++) {
            total += placers[i]->weight;
        }
        return total;
    }
    void Draw(void);
    void Update(void);
    // Set, never read.
    s32 index;                                // offset 0x0
    // Data "clumpy" (default 1): 0 shuffles the slots. Only the terrain editor changes it.
    u8 clumpy;                                // offset 0x4
    // clumpy at the last Update; a change makes Update just Rebuild.
    u8 wasClumpy;                             // offset 0x5
    // 0 to 127 shuffled once: the random gap before each placer's slots.
    s32 order[128];                           // offset 0x8
    // A skag point takes slot id & 127; 0 places nothing.
    ObjectPlacer* slots[128];                 // offset 0x208
    FixedSimpleArray<ObjectPlacer*, 16> placers;     // offset 0x408
};

}  // namespace

// The layers of a set: room for six. Count() and At() are ordinary functions, defined further down beside the
// two functions that call them.
struct LayerList : SimpleArray<MatPlacer*> {
    // Starts the set's material list empty with room for six pointers in its own buffer.
    LayerList(void) : SimpleArray<MatPlacer*>(buf, 6) {}
    int Count(void);
    MatPlacer** At(int i);
    MatPlacer* buf[6];  // offset 0xC
};

struct SetPlacer {
    LayerList layers;
    SetPlacer(void);
    void ClearLists(void);
    // Deletes the MatPlacer for each layer and clears the layer count.
    ~SetPlacer(void) {
        for (int j = 0; j < layers.count; j++) {
            delete layers.data[j];
        }
        layers.count = 0;
    }

    const char* name;  // offset 0x24
};

namespace {

// A SetPlacer read from a node's mat1, mat2, ... children; the base constructor stays out of line.
struct NodeSetPlacer : SetPlacer {
    NodeSetPlacer(ValueNode* node);
};

}  // namespace

bool HasChildNode(ValueNode* node, const char* name);

u32 gGroundObjectTriangleCount;  // triangles drawn
u32 gGroundObjectsDrawn;  // objects drawn
s32 gObjectsDropped;  // instances dropped
ObjAllocator* gObjLocAllocator;
FixedSimpleArray<SetPlacer*, 16> gSetPlacers;

// Only its string survives in the game.
void ObjDebug(void) { DebugPrint("gmat_set"); }

// Tries to load the ground object's texture. The model constructor panics if the returned handle is -2.
s32 LoadObjPlaceTexture(const char* name) { return LoadOptionalTexture(name); }

// The triangle count of an indexed surface ('SIND'), the vertex count minus 2 for an 'NDL2' surface, and 1000 for any
// other kind.
s32 GetModelDataTriCount(const MPrim* model) {
    switch (model->surface.magic) {
    case 'SIND':
        return model->indexed.ntris;
    case 'NDL2':
        return model->surface.nverts - 2;
    }
    return 1000;
}

// Whether the node is called object (ignoring case).
bool IsObjectValueNode(ValueNode* node) { return strcasecmp("object", node->GetName()) == 0; }

// Adds the drawn-object and triangle counters to the debug stats and creates the instance block pool (0x60 blocks,
// each of 64 instances).
void InitGroundObjects(void) {
    AddTedashStat("gobjects", &gGroundObjectsDrawn);
    AddTedashStat("gobject-tris", &gGroundObjectTriangleCount);
    gObjLocAllocator = new ("objloc-allocator") ObjAllocator(0x60);
}

// Loads the node's model (the name "nul" means none) and the texture its first element names; a missing model or
// texture, or a model without a surface, is a fatal error.
inline ObjModel::ObjModel(ValueNode* source) {
    MPrim* prim;
    const char* file = source->GetValue("model");
    tex = -2;
    if (strcasecmp(file, "nul") == 0) {
        model = 0;
    } else {
        model = LoadModelWithLoader(LoadModelInfo, file);
        if (model) {
            MElem* elem = model->elems;
            const char* tex = GetImageRefName(elem);
            prim = elem->prim;
            bool ok = false;
            if (prim) {
                this->tex = LoadTextureWithLoader(LoadObjPlaceTexture, tex);
                if (this->tex == -2) {
                    GamePanic("gobject: Can't find texture %s", tex);
                }
                surf = &prim->surface;
                ok = true;
            }
            if (!ok) {
                GamePanic("gobject: model %s provides neither color nor normal IndexedSurface.", file);
            }
        } else {
            GamePanic("gobject: Can't load model %s", file);
        }
    }
}

// Reads the model, weight (1), sway_radius (0), min_scale and max_scale (1) and axis_facing (off), then makes 16
// entries, each a random Y rotation with a random scale between min and max.
inline void ObjectPlacer::InitializeFromConfig(ValueNode* node) {
    list.Clear();
    weight = node->GetInt("weight", 1);
    name = node->GetValue("model");
    sway = node->GetFloat("sway_radius", 0.0f);
    scale.min = node->GetFloat("min_scale", 1.0f);
    scale.max = node->GetFloat("max_scale", 1.0f);
    facing = node->GetBool("axis_facing", 0);
    u32 k;
    ObjRot* r = rots;
    for (k = 0; k < 16; k++, r++) {
        r->Randomize(scale);
    }
    scale.dirty = 0;
}

// Creates the object model from the node, then initializes the placement settings from the same node.
inline ObjectPlacer::ObjectPlacer(ValueNode* node) {
    model = new ("GroundObject") ObjModel(node);
    InitializeFromConfig(node);
}

// Shuffles the 128 slot order, reads clumpy (on), makes an ObjectPlacer for each object child and fills the slots.
inline void MatPlacer::InitializeFromConfig(ValueNode* node, int index) {
    clumpy = 0;
    wasClumpy = 0;
    for (int i = 0; i < ARRAY_SIZE(order); i++) {
        order[i] = i;
    }
    Shuffle(order, 128);
    clumpy = wasClumpy = node->GetBool("clumpy", 1);
    ValueNode* c;
    for (int k = 0; (c = node->GetChildAt(k)) != 0; k++) {
        if (IsObjectValueNode(c)) {
            ObjectPlacer* p = new ("ObjectPlacer") ObjectPlacer(c);
            placers.Push(p);
        }
    }
    Rebuild();
    this->index = index;
}

// Initializes a material layer from its configuration node and records its layer index.
inline MatPlacer::MatPlacer(ValueNode* node, int i) {
    InitializeFromConfig(node, i);
}

// Spreads the weighted objects over the 128 slots, with gaps when the weights leave room. When the weights add up to
// more than 128 it first takes 1 off each positive weight in turn, from a random placer, until they fit; the placers
// keep the lowered weights.
inline void MatPlacer::Rebuild(void) {
    int total = 0;
    for (int i = 0; i < placers.count; i++) {
        total += placers[i]->weight;
    }
    if (total > 128) {
        int k = RandomIntInRange(0, 0, NumPlacers());
        do {
            int w;
            ObjectPlacer* p = placers[k];
            w = p->weight;
            if (w > 0) {
                p->weight = w - 1;
                total--;
            }
            k = (k + 1) % placers.count;
        } while (total > 128);
    }
    memset(slots, 0, sizeof(slots));
    int left = 128 - total;
    int free = left;
    int at = 0;
    for (int i = 0; i < placers.count; i++) {
        int share = left * 2 / placers.count;
        ObjectPlacer* p = placers[i];
        int lim = MinI(share, free);
        if (lim > 0) {
            int gap = order[i & 127] % lim;
            for (int k = 0; k < gap; k++) {
                slots[at++] = 0;
            }
            free -= gap;
        }
        for (int k = 0; k < p->weight; k++) {
            slots[at++] = p;
        }
    }
    if (!clumpy) {
        Shuffle(slots, 128);
    }
}

// If out is given, adds an ObjItem for each placer while out has room: its name and pointers to its weight (density)
// and scale. If clumpyOut is given, sets it to point at the layer's clumpy flag.
inline void MatPlacer::GetTweakers(SimpleArray<ObjItem>* out, u8** clumpyOut) {
    if (out) {
        for (int k = 0; k < placers.count && out->HasRoom(); k++) {
            ObjectPlacer* p = placers[k];
            ObjItem* t = out->Add();
            t->name = p->name;
            t->density = &p->weight;
            t->scale = &p->scale;
        }
    }
    if (clumpyOut) {
        *clumpyOut = &clumpy;
    }
}

// Deletes the instance block pool and every set.
void FreeObjectPlacerSets(void) {
    SafeDelete(gObjLocAllocator);
    for (int i = 0; i < gSetPlacers.count; i++) {
        delete gSetPlacers[i];
    }
    gSetPlacers.count = 0;
}

// Makes a layer from each of mat1, mat2, ... up to the first one that is missing, and takes the set's name.
inline NodeSetPlacer::NodeSetPlacer(ValueNode* node) {
    for (int i = 1;; i++) {
        char name[16];
        SafeSprintf(name, 16, "mat%d", i);
        if (!HasChildNode(node, name)) {
            break;
        }
        MatPlacer* m = new ("ObjectSetPlacer") MatPlacer(node->FindChild(name), i - 1);
        layers.Push(m);
    }
    this->name = node->GetValue("name");
}

// Makes a set from the node and adds it; ignored once all 16 sets are there.
void AddSetPlacer(ValueNode* node) {
    if (!gSetPlacers.HasRoom()) {
        return;
    }
    SetPlacer* set = new ("umat-DLO-SetPlacer") NodeSetPlacer(node);
    *gSetPlacers.Add() = set;
}

// Calls the supplied model loader with the name and passes its result back unchanged.
ModelInfo* LoadModelWithLoader(ModelLoader load, const char* name) { return load(name); }

// Tests for the next numbered material child. The first missing mat entry ends layer loading.
bool HasChildNode(ValueNode* node, const char* name) { return node->FindChild(name) != 0; }

// Leaves layer storage to LayerList and the set name to NodeSetPlacer.
SetPlacer::SetPlacer(void) {}

// Returns the first set placer in gSetPlacers whose name matches, ignoring case, or 0 when none does.
SetPlacer* FindSetPlacerByName(const char* name) {
    SetPlacer* set = 0;
    for (int i = 0; i < gSetPlacers.count; i++) {
        if (strcasecmp(name, gSetPlacers[i]->name) == 0) {
            set = gSetPlacers[i];
            break;
        }
    }
    return set;
}

// Empties every placer list of the set.
inline void SetPlacer::ClearLists(void) {
    int k;
    for (int i = 0; i < layers.count; i++) {
        MatPlacer* m = layers.data[i];
        gObjLocAllocator->blocks.count = 0;
        for (k = 0; k < m->NumPlacers(); k++) {
            ObjectPlacer* p = m->placers[k];
            p->list.tail = 0;
            p->list.head = 0;
        }
    }
}

// Clears the placement lists and zeros gObjectsDropped. The drop count is incremented but never consulted.
void ResetSetPlacer(SetPlacer* set) {
    set->ClearLists();
    gObjectsDropped = 0;
}

// Resets the object and triangle counts and draws each layer for DrawUIGround and DrawGroundPlacers.
void DrawSetPlacer(SetPlacer* placer) {
    LayerList& layers = placer->layers;
    gGroundObjectsDrawn = 0;
    gGroundObjectTriangleCount = 0;
    for (int i = 0; i < layers.Count(); i++) {
        (*layers.At(i))->Draw();
    }
}

// Returns the number of layer pointers in use.
int LayerList::Count(void) {
    return this->count;
}

// Draws the queued instances with the object's model, each at its position and alpha with rotation rots[id & 15].
// When scale.dirty is set, the 16 rotations first get a new random scale and yaw. Facing objects then take the
// billboard frame; others with sway above 0 get rot.y x and z of sway times a sine and cosine of the world time.
inline void ObjectPlacer::Draw(ValMatrix* x) {
    Block<ObjLoc>* b;
    b = this->list.head;
    if (!b) {
        return;
    }
    if (scale.dirty) {
        ObjRot* r = rots;
        for (u32 k = 0; k < 16; k++, r++) {
            r->Randomize(scale);
        }
        scale.dirty = 0;
    }
    if (this->facing) {
        ValMatrix face;
        CalculateBillboardFrame(&face);
        ObjRot* r = this->rots;
        for (int k = 0; k < 16; k++, r++) {
            r->Set(face.rot);
        }
    } else if (this->sway > 0.0f) {
        f32 t = GetWorldTime();
        ObjRot* r = this->rots;
        for (int k = 0; k < sizeof(this->rots) / sizeof(this->rots[0]); k++, r++) {
            r->rot.y.x = this->sway * sinf(fmodf(M_PI * k / 5.0f + t, 2.0f * M_PI));
            r->rot.y.z = this->sway * cosf(fmodf(M_PI * k / 5.0f + (2.0f * t), 2.0f * M_PI));
        }
    }
    BeginTexturedDrawWorld(GetSwlMapTexture());
    BeginGroundModelBatch(this->model->surf, this->model->tex);
    do {
        int n = b->count;
        for (int k = 0; k < n; k++) {
            ObjLoc* l = &b->data[k];
            x->pos = l->pos;
            x->rot = this->rots[l->id & 15].rot;
            DrawGroundModel(this->model->surf, x, l->alpha);
        }
        b = b->next;
    } while (b);
    EndGroundModelBatch();
    EndTexturedDraw();
}

// Calls Draw on each ObjectPlacer with a local matrix for that iteration.
inline void MatPlacer::Draw(void) {
    for (int i = 0; i < placers.count; i++) {
        ValMatrix x;
        placers[i]->Draw(&x);
    }
}

// Returns the address of the indexed MatPlacer pointer without checking the index.
MatPlacer** LayerList::At(int i) {
    return &this->data[i];
}

// A valid layer receives both output pointers. An invalid layer leaves both outputs
// untouched and calls the silent DebugPrint.
void ExtractTweakersFromLayer(SimpleArray<ObjItem>* out, u8** clumpy, SetPlacer* set, int layer) {
    if (layer >= 0 && layer < set->layers.count) {
        set->layers.data[layer]->GetTweakers(out, clumpy);
    } else {
        DebugPrint("GetTweakers(%d): This layer index is out of range (%d->%d)", layer, 0, set->layers.count);
    }
}

// Calls Update on every material layer of the supplied set in list order.
void UpdateSetPlacer(SetPlacer* placer) {
    LayerList& layers = placer->layers;
    for (int i = 0; i < layers.Count(); i++) {
        (*layers.At(i))->Update();
    }
}

// Unused: after a density or grouping change, the terrain editor would rebuild a layer's list of 128
// scenery choices, including empty spaces. Scenery points reuse the list every 128 point numbers.
// If grouping stayed the same, only surplus choices would be replaced. The game never opens the editor.
inline void MatPlacer::Update(void) {
    if (wasClumpy != clumpy) {
        Rebuild();
    } else {
        ObjectPlacer* old[128];
        FixedSimpleArray<ObjectPlacer*, 128> removed;
        FixedSimpleArray<ObjectPlacer*, 128> added;
        memcpy(old, slots, sizeof(slots));
        Rebuild();
        for (int k = 0; k < 128; k++) {
            removed.Push(old[k]);
        }
        for (int k = 0; k < 128; k++) {
            added.Push(slots[k]);
        }
        for (int i = 0; i < removed.count;) {
            int j = added.Find(removed[i]);
            if (j != -1) {
                added.RemoveAt(j);
                removed.RemoveAt(i);
            } else {
                i++;
            }
        }
        ObjectPlacer** s;
        for (int k = 0; added.count > 0; k = (k + 1) % 128) {
            s = &old[order[k]];
            if (*s == removed[0]) {
                *s = added[0];
                added.RemoveAt(0);
                removed.RemoveAt(0);
            }
        }
        memcpy(slots, old, sizeof(slots));
    }
    wasClumpy = clumpy;
}

// Returns the instance list of the placer in the set's slot id & 127 for the given layer, or 0 when the layer is out of
// range, the slot is empty or that placer has no model loaded.
ObjList* GetPlacedObjectList(SetPlacer* set, u16 id, int layer) {
    ObjList* r = 0;
    if (layer >= 0 && layer < set->layers.count) {
        ObjectPlacer* p = set->layers.data[layer]->slots[id & 127];
        r = 0;
        if (p) {
            r = 0;
            if (p->model->model) {
                r = &p->list;
            }
        }
    }
    return r;
}

// Adds an instance (pos, id, alpha) to the list from gObjLocAllocator; when no entry can be added it counts the
// instance in gObjectsDropped instead.
void QueueObjLoc(ObjList* list, const ValVec3* pos, u16 id, f32 alpha) {
    ObjLoc* l = list->Add(gObjLocAllocator);
    if (l) {
        l->pos = *pos;
        l->id = id;
        l->alpha = alpha;
    } else {
        gObjectsDropped++;
    }
}

// Unused terrain editor query. Returns the layer count for cycling object layers, with 6 kept as a special choice.
int GetGroundObjectLayerCount(SetPlacer* v) { return v->layers.count; }
