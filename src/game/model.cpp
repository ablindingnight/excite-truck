// Load and draw trucks, scenery and other models. Group visible surfaces that can be
// drawn together with the same texture.
// 1. Build drawing commands the first time a model is loaded. Models can include joints,
//    bones and a sphere around each part for checking whether that part is in view.
// 2. Copies with the same model and instance number share texture choices. For ordinary
//    textures, replace names for that instance before looking in the requested folder.
//    A different folder alone does not give a copy its own textures.
// 3. Normally, check whether the sphere around the model is in view, then check the
//    selected parts and their spheres, if present. Group surfaces by texture, surface type
//    and drawing priority. Within a group, draw the last surface added first.
// 4. Draw immediately unless gathering several models to draw together. Draw lower priority
//    numbers first, then sort ties by texture name. Draw one band of priorities at a time
//    or draw all remaining groups together.
// 5. Unloading a copy releases one use of both the instance and the model. Free the texture
//    choices after the last use of the instance and the drawing commands after the last use of the model.
// Talks to: res, texture, drsurf, bonemgr, mrender, gx, groundvis, trackobj, world.
#include "game/bonemgr.h"
#include "game/plainvec.h"
#include "game/drsurf.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/gx.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/remap.h"
#include "game/modelinfo.h"
#include "game/byteswap.h"


struct MSphere {
    // An element's bounding sphere, in model space.
    ValVec3 c;  // offset 0x0
    f32 r;    // offset 0xC
};

#include "game/mtx33.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include <revolution/OS/OSCache.h>
#include <stdlib.h>
#include "game/stub15.h"

// One render request: a prim queued on a texture node (0x14).
struct RNode {
    MPrim* prim;   // offset 0x0
    u8 clip;       // offset 0x4
    u32 light_set;  // offset 0x8
    u32 bone_command;  // offset 0xC, a BoneCmd* (0: the rest pose; 0xFFFFFFFF: none)
    RNode* next;   // offset 0x10
};

struct TexNode {
    // Starts each of the 1024 texture nodes with zero references so the pool can reuse it.
    TexNode(void) { refs = 0; }
    void DrawList(void);
    s32 tex;       // offset 0x0
    u16 refs;      // offset 0x4
    // Priority band in the high byte, order within it in the low byte.
    s16 prio;      // offset 0x6
    // Render requests queued this frame, emptied by DrawList.
    RNode* list;   // offset 0x8
    // Keeps apart nodes with the same texture and priority.
    s32 key;       // offset 0xC
};

struct ModelNode {
    // Starts each of 640 model slots with zero references. Allocation can reuse slots with nonpositive counts.
    ModelNode(void) { refs = 0; }
    // Unused slot info lookup for DrawModelWithTexture. DrawMorph always gets a zero texture flag.
    ModelInfo* Info(void) const { return info; }
    s32 refs;            // offset 0x0
    ModelInfo* info;     // offset 0x4
    // Which tex[] entry of the model's surfaces this instance uses.
    s32 inst;            // offset 0x8
    // One sphere per element, 0 when the model has none.
    MSphere* spheres;    // offset 0xC
};

struct Bin {
    // A priority band's run of gSortedTextureNodes.
    TexNode** first;  // offset 0x0
    s32 count;        // offset 0x4
};

struct LightSrc {
    // Nothing calls mrDrawModelLightRange; light_set stays 0xFFFFFFFF (off) and pos is never set.
    u32 light_set;  // offset 0x0
    ValVec3 pos;      // offset 0x4
    u8 pad[0x10];
};

template <class T>
struct ItemPool {
    // Starts the item pool with no storage, zero capacity and no items in use.
    ItemPool(void) {
        data = 0;
        max = 0;
        count = 0;
    }
    // Allocates a tagged array of n items, sets the pool capacity to n and resets its used count.
    void Init(int n, const char* tag) {
        max = n;
        data = new (tag) T[n];
        count = 0;
    }
    // Returns the next slot and increments count while there is capacity. A full pool returns null without advancing.
    T* Alloc(void) {
        if (count < max) {
            return &data[count++];
        }
        return 0;
    }
    s32 count;  // offset 0x0
    s32 max;    // offset 0x4
    T* data;    // offset 0x8
};

void DrawSurfWithState(Surf* p);
extern "C" {
f32 PSVECSquareDistance(const ValVec3* a, const ValVec3* b);
f32 PSVECDistance(const ValVec3* a, const ValVec3* b);
}

ItemPool<RNode> gSurfaceNodes;
Bin gTexPriorityBins[9];
ItemPool<TexNode*> gSortedTextureNodes;    // sorted texture nodes
ItemPool<ModelNode> gModelNodes;   // model instances
ItemPool<TexNode> gTextureNodes;     // texture nodes
ItemPool<Remap> gTextureRemaps;       // texture remaps
LightSrc gModelLightSource;

u8 gModelQueueing;   // queueing (draw later)
u8 gTexNodesChanged;

u32 gModelElementMask = 0xFFFFFFFF;  // element mask
s32 lbl_8055D00C = 1;  // written, never read


// Normally skip surface types 4, 6, 9 and 11 when grouping surfaces for drawing.
// Drawing the whole model with one replacement texture bypasses this exclusion.
static inline bool IsNeverQueued(u32 type) {
    switch (type) {
    case 4:
    case 6:
    case 9:
    case 11:
        return true;
    }
    return false;
}

// Surface types drawn through texture nodes.
static inline bool IsQueued(u32 type) {
    bool queued = false;
    if (type < 13) {
        queued = true;
        if (IsNeverQueued(type)) {
            queued = false;
        }
    }
    return queued;
}



// Transforms a point by the frame's rotation and then adds the frame position.
static inline void Transform(ValVec3* out, const ValVec3* in, const ValMatrix* frame) {
    MulVecM(out, in, &frame->rot);
    AddVec(out, out, &frame->pos);
}

// Returns the address of the indexed model slot without checking the index.
ModelNode* GetModelNodeSlot(s32 i) { return &gModelNodes.data[i]; }

// Looks up the model information pointer directly by slot index.
ModelInfo* GetModelInfoByIndex(s32 i) { return gModelNodes.data[i].info; }

// If the surface pool has room, prepends a primitive to the texture node's list. Keeps bone_command
// when element flag 1 is set and stores 0xFFFFFFFF otherwise.
void SetupRenderNode(MElem* elem, TexNode* texture_node, u32 light_set, u32 bone_command, u8 clip) {
    RNode* n = gSurfaceNodes.Alloc();
    if (n) {
        n->prim = elem->prim;
        n->clip = clip;
        n->light_set = light_set;
        if (elem->flags & 1) {
            n->bone_command = bone_command;
        } else {
            n->bone_command = 0xFFFFFFFF;
        }
        n->next = texture_node->list;
        texture_node->list = n;
    }
}

// Restarts surface allocation at slot zero on queue setup, on immediate draws and after priority 9.
void ClearSurfaceNodes(void) { gSurfaceNodes.count = 0; }

// Orders texture nodes by priority, then by texture name.
int CompareTextureNodes(const void* left, const void* right) {
    TexNode* right_node = *(TexNode**)right;
    TexNode* left_node = *(TexNode**)left;
    if (left_node->prio != right_node->prio) {
        return left_node->prio - right_node->prio;
    }
    return strcasecmp(GetTextureName(left_node->tex), GetTextureName(right_node->tex));
}

// Maps one-based priorities to nine bins. Draws with nonpositive priority use the whole sorted list.
Bin* GetTexPriorityBin(int pri) { return &gTexPriorityBins[pri - 1]; }

// The band is the high byte of the priority.
int GetTexPriorityBand(s16 prio) { return (u8)(prio >> 8); }

// When the nodes changed, sorts the nodes in use and splits them into 9 bins by band (band 0 lands in bin 1; bin k
// ends where the band exceeds k; a band above 9 would run past the array).
void BuildTexturePriorityBins(void) {
    if (gTexNodesChanged) {
        TexNode* t;
        gSortedTextureNodes.count = 0;
        for (int i = 0; i < gTextureNodes.count; i++) {
            t = &gTextureNodes.data[i];
            if (t->refs) {
                TexNode** texture_node_slot = gSortedTextureNodes.Alloc();
                if (texture_node_slot) {
                    *texture_node_slot = t;
                }
            }
        }
        qsort(gSortedTextureNodes.data, gSortedTextureNodes.count, sizeof(TexNode*), CompareTextureNodes);
        int pri = 1;
        Bin* b = GetTexPriorityBin(1);
        b->first = gSortedTextureNodes.data;
        for (int j = 0; j < gSortedTextureNodes.count; j++) {
            TexNode* t = gSortedTextureNodes.data[j];
            while (pri < GetTexPriorityBand(t->prio) && pri <= 9) {
                b->count = &gSortedTextureNodes.data[j] - b->first;
                b = GetTexPriorityBin(++pri);
                b->first = &gSortedTextureNodes.data[j];
            }
        }
        b->count = &gSortedTextureNodes.data[gSortedTextureNodes.count] - b->first;
        while (++pri <= 9) {
            GetTexPriorityBin(pri)->count = 0;
        }
        gTexNodesChanged = 0;
    }
}

// Draws a node's queued primitives with its texture, then empties its list.
void TexNode::DrawList(void) {
    if (list) {
        BeginTexturedDraw(tex);
        for (RNode* n = list; n; n = n->next) {
            UseGxLightSet(n->light_set);
            if (n->bone_command != 0xFFFFFFFF) {
                ApplyBoneCmd((BoneCmd*)n->bone_command);
            }
            SetModelClip(n->clip);
            DrawSurfWithState(&n->prim->surface);
        }
        EndTexturedDraw();
        list = 0;
    }
}

// Draws the nodes of one bin; a priority of 0 or less draws them all.
void DrawTexPriorityBin(int pri) {
    s32 n;
    TexNode** first;
    BuildTexturePriorityBins();
    if (pri > 0) {
        Bin* b = GetTexPriorityBin(pri);
        first = b->first;
        n = b->count;
    } else {
        n = gSortedTextureNodes.count;
        first = gSortedTextureNodes.data;
    }
    for (int i = 0; i < n; i++) {
        (*first)->DrawList();
        first++;
    }
    SetModelClip(1);
}

// Passes the primitive pointer through unchanged for the surface size lookup.
MPrim* fn_802C57B0(MPrim* prim) { return prim; }

// Skip separate environment-map layers and unknown material types. For each remaining surface, queue
// the model part under the texture this instance uses, unless all 2,048 draw entries are taken.
// Even when the queue is full, the texture cache tracks the smallest estimated pixel footprint for that
// texture this frame. This requires caching to be on, a valid texture and a highest-detail level set
// aside for streaming.
static inline void QueueElemSurfs(MElem* elem, int inst, u32 light_set, u32 bone_command, u8 cl, f32 dist) {
    MSurfList* sl = elem->list;
    for (int j = 0; j < sl->n; j++) {
        if (IsQueued(sl->surfs[j]->type)) {
            TexNode* texture_node = sl->surfs[j]->tex[inst];
            SetupRenderNode(elem, texture_node, light_set, bone_command, cl);
            NoteTextureDrawSize(texture_node->tex, dist, fn_802C57B0(elem->prim)->surface.size);
        }
    }
}

// Queues the elements of a model that are in the element mask and not culled by their sphere; draws them at once
// unless queueing is on.
void DrawModelElements(s32 i, u32 light_set, u32 bone_command, u8 clip, f32 dist) {
    ModelNode* slot;
    s32 inst;
    u8 c;
    ModelInfo* info;
    int e;
    MElem* elem;

    slot = GetModelNodeSlot(i);
    info = slot->info;
    if (!gModelQueueing) {
        ClearSurfaceNodes();
    }

    inst = slot->inst;
    for (e = 0; e < info->nElems; e++) {
        elem = &info->elems[e];
        if (gModelElementMask & (1 << elem->bit)) {
            c = clip;
            if (slot->spheres && !TestSphereVisibility(&slot->spheres[e].c, &c, slot->spheres[e].r)) {
                continue;
            }
            QueueElemSurfs(elem, inst, light_set, bone_command, c, dist);
        }
    }
    if (!gModelQueueing) {
        DrawTexPriorityBin(-1);
    }
}

// Gives the replacement name from the remap table for this name and instance, or copies the name.
void RemapInstanceTexName(char* dst, int capacity, const char* name, s32 inst) {
    for (int i = 0; i < gTextureRemaps.count; i++) {
        Remap* r = &gTextureRemaps.data[i];
        if (strcasecmp(name, r->from) == 0 && inst == r->inst) {
            SafeStrCopy(dst, r->to, capacity);
            return;
        }
    }
    SafeStrCopy(dst, name, capacity);
}

// A priority has the band in the high byte and the priority in the low byte.
u16 MakeTexturePriority(int band, int priority) { return band << 8 | priority; }

// Finds the node in use with this texture, key and priority; otherwise reuses an unused node or adds one (a fatal
// error if the table is full).
TexNode* FindOrCreateTexNode(s32 tex, s32 key, u16 prio) {
    TexNode* empty = 0;
    TexNode* texture_node = gTextureNodes.data;
    TexNode* found = 0;
    for (int i = 0; i < gTextureNodes.count; i++, texture_node++) {
        if (texture_node->refs != 0) {
            if (texture_node->key == key && texture_node->prio == prio && texture_node->tex == tex) {
                found = texture_node;
                break;
            }
        } else {
            empty = texture_node;
        }
    }
    if (!found) {
        if (!empty) {
            empty = gTextureNodes.Alloc();
            if (!empty) {
                GamePanic("model: out of texnodes!");
            }
        }
        empty->tex = tex;
        empty->refs = 0;
        found = empty;
        empty->prio = prio;
        empty->list = 0;
        empty->key = key;
        gTexNodesChanged = 1;
    }
    found->refs++;
    return found;
}

// Calls gxForgetTexture on every release and sets gTexNodesChanged when the decremented reference count reaches zero.
void ReleaseTexNode(TexNode* texture_node) {
    gxForgetTexture(texture_node->tex);
    if (--texture_node->refs == 0) {
        gTexNodesChanged = 1;
    }
}

// Computes a 16-bit sorted priority as MakeTexturePriority(5, 100) plus twice the surface type and the Z hint.
u16 make_sorted_surface_priority(u32 a, u32 b) {
    return MakeTexturePriority(5, 100) + ((u16)(a << 1) + (u16)b);
}

// Sets this instance's zonly.tex node using the surface type and the base surface's priority minus one.
void SetZOnlyTexture(MSurf* surface, s32 inst, MSurf* base) {
    u32 type = surface->type;
    s32 tex = LoadTextureByName("zonly.tex", 0);
    surface->tex[inst] = FindOrCreateTexNode(tex, type, base->tex[inst]->prio - 1);
}

// Gives surface->tex[inst] a texture node for its remapped texture ("<prefix>/<name>" if that exists), with
// make_sorted_surface_priority when sorted, else the texture's own priority.
void LoadTextureWithPrefix(MSurf* surface, s32 inst, int sorted, const char* prefix) {
    char name[0x100];
    char path[0x100];
    RemapInstanceTexName(name, 0x100, surface->name, inst);
    if (prefix) {
        SafeSprintf(path, 0x100, "%s/%s", prefix, name);
        if (ResourceExists(path)) {
            SafeStrCopy(name, path, 0x100);
        }
    }
    u32 type = surface->type;
    s32 tex = LoadTextureKind(name, type);
    u16 prio;
    if (sorted) {
        prio = make_sorted_surface_priority(type, HasTextureZHint(tex));
    } else {
        prio = MakeTexturePriority(GetTexturePriority(tex), GetTexturePriority2(tex));
    }
    surface->tex[inst] = FindOrCreateTexNode(tex, type, prio);
}

// Calls the supplied function once per model element in order, passing that element's primitive pointer.
void ForEachModelPrim(ModelInfo* info, void (*fn)(MPrim*)) {
    for (int i = 0; i < info->nElems; i++) {
        fn(info->elems[i].prim);
    }
}

// When resource references reach zero, calls the empty drFreeSurface hook on each model element's primitive.
void ReleaseModelSurfaces(void* res, void* info) { ForEachModelPrim((ModelInfo*)info, drFreeSurface); }

MExtra* FindExtraByTag(ModelInfo* info, u32 tag);

// Returns the model's SPHL data starting at the extra's n field, or zero if the tag is missing.
MSphere* GetModelSpheres(ModelInfo* info) {
    MExtra* x = FindExtraByTag(info, 'SPHL');
    if (x) {
        return (MSphere*)&x->n;
    }
    return 0;
}

// The first of info's extras tagged tag, or 0; GetModelSpheres looks up 'SPHL' with it.
MExtra* FindExtraByTag(ModelInfo* info, u32 tag) {
    MExtra* found = 0;
    for (int i = 0; i < info->nExtras; i++) {
        MExtra* x = info->extras[i];
        if (x->tag == tag) {
            found = x;
            break;
        }
    }
    return found;
}

// Unused: would find the first texture still in use with the requested number, or give the caller no match.
// Only the spinning ring pickup would ask for one while drawing, and the game never shows that pickup.
// Its drawing code also always keeps the normal textures.
TexNode* FindTexNodeByTex(s32 tex) {
    TexNode* t = gTextureNodes.data;
    for (int i = 0; i < gTextureNodes.count; i++, t++) {
        if (t->refs && t->tex == tex) {
            return t;
        }
    }
    return 0;
}

// Allocates the five model, surface, texture, sort and remap pools and
// resets the light set to all ones.
void InitializeModelBuffers(void) {
    gModelNodes.Init(640, "model:modelnode[]");
    gSurfaceNodes.Init(2048, "model:surfnode[]");
    gTextureNodes.Init(1024, "model:texnode[]");
    gSortedTextureNodes.Init(1024, "model:sort[]");
    gTextureRemaps.Init(128, "model:remap[]");
    gModelLightSource.light_set = 0xFFFFFFFF;
    lbl_8055D00C = 1;
}


// Looks up each referenced model name for silent DebugPrint, then frees the five model and texture pools
// created by InitializeModelBuffers. ShutdownRenderState calls this.
void mrModelEnd(void) {
    for (int i = 0; i < gModelNodes.count; i++) {
        if (gModelNodes.data[i].refs > 0) {
            DebugPrint("mrModelEnd: model %d not destroyed, will try to get name...", i);
            DebugPrint("mrModelEnd: (unfreed model name is %s)", GetModelName(i));
        }
    }
    delete[] gTextureRemaps.data;
    gTextureRemaps.data = 0;
    gTextureRemaps.max = 0;
    gTextureRemaps.count = 0;
    delete[] gTextureNodes.data;
    gTextureNodes.count = 0;
    gTextureNodes.data = 0;
    gTextureNodes.max = 0;
    delete[] gSortedTextureNodes.data;
    gSortedTextureNodes.data = 0;
    gSortedTextureNodes.max = 0;
    gSortedTextureNodes.count = 0;
    delete[] gSurfaceNodes.data;
    gSurfaceNodes.data = 0;
    gSurfaceNodes.max = 0;
    gSurfaceNodes.count = 0;
    delete[] gModelNodes.data;
    gModelNodes.count = 0;
    gModelNodes.data = 0;
    gModelNodes.max = 0;
}

/* One word byte-swapped through its own block temporary. */
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
#define MSWAP4(p) { u8* b_ = (u8*)(p); u8 t = b_[0]; b_[0] = b_[3]; b_[3] = t; t = b_[1]; b_[1] = b_[2]; b_[2] = t; }
#else
#define MSWAP4(p) {}  // PC: the little-endian file data is already native (see byteswap.h)
#endif
// The joint and bone tables of a model file.
// The swap loop starts at the first matrix, 0x20 bytes past the first joint name.
// The decoded JointEntry in jointdata.h starts at the name. Both advance by 0x50.
struct MJoint {
    u32 words[12];  // offset 0x0
    u8 rest[0x20];  // offset 0x30
};

struct MJointTable : MExtra {
    u8 padC[0x20];     // offset 0xC
    MJoint joints[1];  // offset 0x2C
};

// Byte-swaps an 'MRJT' joint table for mrModelFixup: its count n, then each joint's 12-word matrix, 0x20 bytes in,
// after its name (JointEntry, jointdata.h).
static inline void FixJoints(MJointTable* joints) {
    SwapWord(&joints->n);
    int j;
    u32* w;
    MJoint* p = joints->joints;
    for (j = 0; j < joints->n; j++) {
        w = p->words;
        for (int k = 0; k < 12; w += 2, k += 2) {
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
            MSWAP4(w)
            MSWAP4(w + 1)
#endif
        }
        p++;
    }
}

struct MBone {
    // The bone's rest frame matrix, as words for byte swapping.
    u32 words[12];  // offset 0x0
    // Parent bone index; below 1 the bone hangs from the identity.
    u32 parent;      // offset 0x30
    // Skin matrix this bone writes, negative for none; numDest of them are queued.
    u32 dest;      // offset 0x34
};

struct MBoneTable : MExtra {
    u32 numDest;        // offset 0xC
    MBone bones[1];  // offset 0x10
};

// Byte-swaps an 'MRBN' bone table for mrModelFixup: its count n, then each bone's 12 words, parent and dest.
static inline void FixBones(MBoneTable* bones) {
    SwapWord(&bones->n);
    u32* w;
    MBone* p = bones->bones;
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
    u8 t;
#endif
    int j;
    for (j = 0; j < bones->n; j++) {
        w = p->words;
        for (int k = 0; k < 12; w += 2, k += 2) {
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
            u8* b = (u8*)w;
            t = b[0];
            b[0] = b[3];
            b[3] = t;
            t = b[1];
            b[1] = b[2];
            b[2] = t;
            b = (u8*)(w + 1);  // the pair's second word
            t = b[0];
            b[0] = b[3];
            b[3] = t;
            t = b[1];
            b[1] = b[2];
            b[2] = t;
#endif
        }
        SwapWord(&p->parent);
        SwapWord(&p->dest);
        p++;
    }
}

// Byte-swaps a loaded model in place and turns its file offsets into pointers (nothing when that is already done): the
// header, each element and its surface, each extra ('MRJT' joints, 'MRBN' bones, 'SPHL' spheres; another tag panics),
// then each surface list and its surfaces.
void mrModelFixup(ModelInfo* info, const char* name) {
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
    if ((u32)info->nElems < 16000 && (u32)info->nExtras < 16000) {
#else
    // PORT: "already fixed up?" is tested by the counts looking small (little-endian counts read huge on the
    // big-endian Wii). On a little-endian host the counts always look small: test whether elems is still a file
    // offset instead (fixed-up data points into MEM1/MEM2).
    if ((u32)info->elems >= 0x80000000u) {
#endif
        return;
    }
    u32 base = (u32)info;
    SwapWord(&info->nElems);
    SwapWord(&info->elems);
    SwapWord(&info->nExtras);
    SwapWord(&info->extras);
    SwapWord(&info->nLists);
    SwapWord(&info->lists);
    SwapWord(&info->maxInst);
    SwapWords(&info->radius, 4);
    SwapWords(info->box, 6);
    SwapWord(&info->pad44);
    Relocate(info->elems, base);
    int i;
    for (i = 0; i < info->nElems; i++) {
        MElem* elem = &info->elems[i];
        SwapWord(&elem->bit);
        SwapWord(&elem->flags);
        SwapWord(&elem->list);
        SwapWord(&elem->prim);
        Relocate(elem->prim, base);
        FixupSurf(&elem->prim->surface, base, name);
        Relocate(elem->list, base);
    }
    Relocate(info->extras, base);
    for (i = 0; i < info->nExtras; i++) {
        SwapWord(&info->extras[i]);
        Relocate(info->extras[i], base);
        MExtra* x = info->extras[i];
        SwapWord(&x->tag);
        SwapWord(&x->size);
        switch (x->tag) {
            case 'MRJT': {
                FixJoints((MJointTable*)x);
                break;
            }
            case 'MRBN': {
                FixBones((MBoneTable*)x);
                break;
            }
            case 'SPHL': {
                MSphere* s;
                int j;
                s = (MSphere*)&x->n;
                for (j = 0; j < info->nElems; j++) {
                    MSWAP4(&s->c.x)
                    MSWAP4(&s->c.y)
                    MSWAP4(&s->c.z)
                    MSWAP4(&s->r)
                    s++;
                }
                break;
            }
            default:
                GamePanic("mrModelFixup: unknown extra type 0x%x in %s", x->tag, name);
                break;
        }
    }
    Relocate(info->lists, base);
    for (i = 0; i < info->nLists; i++) {
        SwapWord(&info->lists[i]);
        Relocate(info->lists[i], base);
        MSurfList* l = info->lists[i];
        SwapWord(&l->n);
        SwapWord(&l->surfs);
        Relocate(l->surfs, base);
        for (int j = 0; j < l->n; j++) {
            SwapWord(&l->surfs[j]);
            Relocate(l->surfs[j], base);
            SwapWord(&l->surfs[j]->type);
        }
    }
}

// Load the named model or stop the game if loading fails. When the model needs byte
// swapping, require file version 12 and convert the model's numbers and file offsets
// for use in memory. Build the drawing commands on the first load.
ModelInfo* LoadModelInfo(const char* name) {
    bool swapped;
    bool first;
    s32 size;
    u32 ver;
    ModelInfo* m = (ModelInfo*)ResourceGet(name, 'MODL', &ver, &size, &first, &swapped);
    if (m) {
        if (swapped) {
            if (ver != 12) {
                GamePanic("Bad MOD version: %04x; expecting %04x (%s)", ver, 12, name);
            }
            DCStoreRangeNoSync(m, size);
            mrModelFixup(m, name);
        }
        if (first) {
            ForEachModelPrim(m, drBuildSurfaceDisplayList);
        }
        return m;
    }
    GamePanic("Couldn't load ModelInfo %s", name);
    return 0;
}

// The model visibility toggle report (dead in the shipped build; only its strings remain).
static void ReportModelToggle(const char* name, s32 i, int on) {
    if (on) {
        DebugPrint("%s %d ok ON", name, i);
    } else {
        DebugPrint("%s %d ok OFF", name, i);
    }
}

// Drops a model resource reference. At zero, ReleaseModelSurfaces visits each primitive with empty drFreeSurface.
void ReleaseModelInfo(ModelInfo* model) {
    ReleaseResourceWithCallback(model, ReleaseModelSurfaces, model);
}

// Empty world setup hook called just after dashboard gauge initialization.
void OnDashboardGaugesInitialized(void) {}

// Returns the model info pointer stored in the indexed model node without checking the index.
ModelInfo* GetModelInfo(s32 i) {
    return GetModelInfoByIndex(i);
}

// Drops one reference to model node i; the last releases the texture node of each surface for the node's instance and
// clears its info and spheres, so GetOrCreateModelInstance can reuse it. mrModelUnload and ReleaseModel call it.
void ReleaseModelNode(s32 i) {
    ModelNode* slot = GetModelNodeSlot(i);
    if (--slot->refs <= 0) {
        for (int j = 0; j < slot->info->nLists; j++) {
            MSurfList* l = slot->info->lists[j];
            for (int k = 0; k < l->n; k++) {
                MSurf* surface = l->surfs[k];
                TexNode* texture_node = surface->tex[slot->inst];
                surface->tex[slot->inst] = 0;
                ReleaseTexNode(texture_node);
            }
        }
        slot->info = 0;
        slot->spheres = 0;
    }
}

// The model info pointer is saved before releasing the node. The last
// release clears the pointer in the node.
void mrModelUnload(s32 i) {
    if (i == -1) {
        DebugPrint("mrModelUnload: unloading MODEL_INVALID!!");
        return;
    }
    ModelInfo* info = GetModelInfoByIndex(i);
    ReleaseModelNode(i);
    ReleaseModelInfo(info);
}

// Whether any surface of info has a nonzero type; GetOrCreateModelInstance then passes sorted to LoadTextureWithPrefix.
int ModelHasTypedSurfs(ModelInfo* info) {
    for (int i = 0; i < info->nLists; i++) {
        MSurfList* l = info->lists[i];
        for (int j = 0; j < l->n; j++) {
            if (l->surfs[j]->type) {
                return 1;
            }
        }
    }
    return 0;
}

// Reuse the texture choices for a loaded model with the same instance number.
// For a new combination, look up the spheres around the parts and prepare textures
// for each surface, looking in the requested folder for ordinary textures.
// Count one more use and return the combination's position in the list of loaded models.
s32 GetOrCreateModelInstance(const char* name, ModelInfo* model, s32 inst, const char* prefix) {
    ModelNode* found = 0;
    ModelNode* empty = 0;
    ModelNode* s = gModelNodes.data;
    for (int i = 0; i < gModelNodes.count; i++, s++) {
        if (s->refs > 0) {
            if (s->inst == inst && s->info == model) {
                found = s;
                break;
            }
        } else {
            empty = s;
        }
    }
    if (!found) {
        if (!empty) {
            empty = gModelNodes.Alloc();
            if (!empty) {
                GamePanic("Can't build model! (Increase MAX_MODELS)");
            }
        }
        empty->refs = 0;
        empty->info = model;
        empty->inst = inst;
        empty->spheres = GetModelSpheres(model);
        if (inst >= model->maxInst) {
            GamePanic("model: tried to create instance %d, but max is %d: %s", inst, model->maxInst, name);
        }
        int sorted = ModelHasTypedSurfs(model);
        for (int j = 0; j < model->nLists; j++) {
            MSurfList* l = model->lists[j];
            for (int k = 0; k < l->n; k++) {
                MSurf* surface = l->surfs[k];
                if (surface->type == 7) {
                    SetZOnlyTexture(surface, empty->inst, l->surfs[0]);
                } else {
                    LoadTextureWithPrefix(surface, empty->inst, sorted, prefix);
                }
            }
        }
        found = empty;
    }
    found->refs++;
    return found - gModelNodes.data;
}

// Calls drBuildSurfaceDisplayList for each model element's primitive. The callback does nothing in this build.
void BuildModelDisplayLists(ModelInfo* model) {
    ForEachModelPrim(model, drBuildSurfaceDisplayList);
}

// Calls drFreeSurface for each model element's primitive. The callback does nothing in this build.
void FreeModelPrims(ModelInfo* model) {
    ForEachModelPrim(model, drFreeSurface);
}

// Calls DebugPrint inside a scene and still passes the loaded model info to GetOrCreateModelInstance.
s32 mrModelLoad(const char* name, s32 inst, const char* prefix) {
    if (!IsOutsideScene()) {
        DebugPrint("mrModelLoad(%s) in scene!", name);
    }
    return GetOrCreateModelInstance(name, LoadModelInfo(name), inst, prefix);
}

// The async model loader's checks (dead in the shipped build; only its strings remain).
static void AsyncModelChecks(const char* name, s32 have, s32 need, int created) {
    if (have < need) {
        GamePanic("ModelLoadAsync(%s): buffer too small (%d < %d)!", name, have, need);
    }
    if (!created) {
        GamePanic("ModelLoadAsync(%s): AsyncResourceCreate fails!", name);
    }
}

// Drops a model node reference and releases its texture references if the count reaches zero or less.
void ReleaseModel(s32 i) {
    ReleaseModelNode(i);
}

// Draws model i with no frame when its bounding sphere shows, under the current gModelElementMask; -1 draws nothing.
void mrModelDraw(s32 i) {
    if (i != -1) {
        ModelInfo* info = GetModelNodeSlot(i)->info;
        u8 clip;
        f32 dist;
        if (TestSphereVisibilityDepth(&info->center, &clip, &dist, info->radius)) {
            DrawModelElements(i, 0, 0xFFFFFFFF, clip, dist);
        }
    }
}

// Draws model i at frame with only the elements whose bit is in mask, when its bounding sphere is visible there
// (nothing when i is -1); gModelElementMask is put back after.
void DrawModelMasked(s32 i, const ValMatrix* frame, u32 bone_command, u32 mask) {
    if (i != -1) {
        u32 old = gModelElementMask;
        gModelElementMask = mask;
        ModelNode* slot = GetModelNodeSlot(i);
        ValVec3 c;
        Transform(&c, &slot->info->center, frame);
        u8 clip;
        f32 dist;
        f32 r = slot->info->radius;
        if (TestSphereVisibilityDepth(&c, &clip, &dist, r)) {
            DrawModelElements(i, AddLightSet(frame), bone_command, clip, dist);
        }
        gModelElementMask = old;
    }
}

// Queues model i's bit-2 elements whose sphere comes within range of gModelLightSource.pos; nothing while its light_set
// is 0xFFFFFFFF or i is -1. Nothing calls it, and only InitializeModelBuffers sets gModelLightSource (light_set to
// 0xFFFFFFFF; pos is never written), so it never queues anything.
void mrDrawModelLightRange(s32 i, f32 range) {
    ModelInfo* info;
    MSphere* sp;
    int e;
    f32 radius;
    if (gModelLightSource.light_set != 0xFFFFFFFF && i != -1) {
        info = GetModelInfoByIndex(i);
        if (info->nElems > 0) {
            radius = 1000.0f;
            sp = GetModelSpheres(info);
            for (e = 0; e < info->nElems; e++) {
                if (info->elems[e].bit == 2) {
                    if (sp && !(PSVECSquareDistance(&gModelLightSource.pos, &sp[e].c) <
                                (range + sp[e].r) * (range + sp[e].r))) {
                        continue;
                    }
                    QueueElemSurfs(&info->elems[e], 0, gModelLightSource.light_set, 0xFFFFFFFF, 0, radius);
                }
            }
        }
    }
}

// Requests a visibility-tested draw with every element mask bit set and bone command 0xFFFFFFFF.
void DrawWholeModel(s32 i, const ValMatrix* frame) {
    DrawModelMasked(i, frame, 0xFFFFFFFF, 0xFFFFFFFF);
}

// mrModelDraw with only the elements whose bit is in mask (gModelElementMask is put back after); terchunk calls it.
void DrawModelWithMask(s32 i, u32 mask) {
    if (i != -1) {
        u32 old = gModelElementMask;
        gModelElementMask = mask;
        ModelInfo* info = GetModelNodeSlot(i)->info;
        u8 clip;
        f32 dist;
        if (TestSphereVisibilityDepth(&info->center, &clip, &dist, info->radius)) {
            DrawModelElements(i, 0, 0xFFFFFFFF, clip, dist);
        }
        gModelElementMask = old;
    }
}

// Draws every element of model i at frame with texture tex if its bounding sphere is visible, queued on tex's
// texture node while gModelQueueing. betarace's DrawMorph uses it.
void DrawModelWithTexture(s32 i, const ValMatrix* frame, s32 tex) {
    ModelNode* slot = GetModelNodeSlot(i);
    ModelInfo* info = slot->Info();
    ValVec3 c;
    Transform(&c, &slot->info->center, frame);
    u8 clip;
    f32 dist;
    f32 r = slot->info->radius;
    if (TestSphereVisibilityDepth(&c, &clip, &dist, r)) {
        if (gModelQueueing) {
            TexNode* texture_node = FindTexNodeByTex(tex);
            u32 light_set = AddLightSet(frame);
            for (int e = 0; e < info->nElems; e++) {
                SetupRenderNode(&info->elems[e], texture_node, light_set, 0xFFFFFFFF, clip);
            }
        } else {
            BeginTexturedDrawWithMatrix(tex, frame);
            SetModelClip(clip);
            for (int e = 0; e < info->nElems; e++) {
                DrawSurfWithState(&info->elems[e].prim->surface);
            }
            EndTexturedDraw();
        }
    }
}

// Sets four billboard bone vectors from the frame's X and Y axes scaled by plus and minus ten.
void mrSetBillboardBoneVectors(const ValMatrix* frame) {
    SetBillboardBoneVectors(frame);
}

// Saves and selects the frame and current light state, selecting light set zero if the table is full.
void UseLightSetForFrame(const ValMatrix* frame) {
    UseGxLightSet(AddLightSet(frame));
}

// Selects light set zero, restoring the identity model matrix when switching from another set.
void UseDefaultLightSet(void) {
    UseGxLightSet(0);
}

// The model box stores a minimum and maximum for each axis in X, Y, Z
// order. GetModelBox passes six consecutive output slots.
void GetModelBounds(s32 i, f32* minX, f32* maxX, f32* minY, f32* maxY, f32* minZ, f32* maxZ) {
    ModelNode* slot = GetModelNodeSlot(i);
    *minX = slot->info->box[0];
    *maxX = slot->info->box[1];
    *minY = slot->info->box[2];
    *maxY = slot->info->box[3];
    *minZ = slot->info->box[4];
    *maxZ = slot->info->box[5];
}

// Writes six model bounds in order as min X, max X, min Y, max Y, min Z and max Z.
void GetModelBox(s32 i, f32* box) {
    GetModelBounds(i, box, box + 1, box + 2, box + 3, box + 4, box + 5);
}

// Returns the bounding sphere radius stored in the indexed model's info.
f32 GetModelRadius(s32 i) {
    return GetModelNodeSlot(i)->info->radius;
}


// The group mask reader expects hexadecimal digits and uppercase A
// through F. Each character shifts the previous value left four bits.
u32 ParseHexMask(const char* name) {
    u32 v = 0;
    while (*name) {
        v <<= 4;
        v |= (*name >= '0' && *name <= '9') ? *name - '0' : *name - 'A' + 10;
        name++;
    }
    return v;
}

// Appends count remaps to gTextureRemaps, which RemapInstanceTexName reads when a model instance loads its textures;
// each one's out, when set, gets -1. betarace, chunks and wheelmod call it.
void AddModelRemaps(const Remap* src, int count) {
    for (int i = 0; i < count; i++) {
        if (src->out) {
            *src->out = -1;
        }
        Remap* d = gTextureRemaps.Alloc();
        *d = *src;
        src++;
    }
}

// Discards all active texture remaps by zeroing the count while keeping the allocated array.
void ClearTextureRemaps(void) {
    gTextureRemaps.count = 0;
}

// Returns the indexed model's resource name or the fallback name if the info is null or lacks the resource tag.
const char* GetModelName(s32 i) {
    return GetResourceName(GetModelInfoByIndex(i));
}

// Creates a bone command with the supplied starting index and a copy of the requested vectors.
BoneCmd* mrCreateBoneVectorCommand(int start, const ValVec3* bone_vectors, int n) {
    return NewBoneVectorCmd(start, bone_vectors, n);
}

// Creates a bone matrix command that copies the requested frames starting at the supplied bone index.
BoneCmd* NewBoneFrameCmd(int start, const ValMatrix* bone_frames, int n) {
    return NewBoneMatrixCmd(start, bone_frames, n);
}

// Builds a texture scroll command from a, b and the reciprocal of c squared.
BoneCmd* mrCreateTextureScrollCommand(f32 a, f32 b, f32 c) {
    return NewTextureScrollCmd(a, b, c);
}

// Creates a command with copies of the bone vectors and the extra words.
BoneCmd* mrCreateBoneVectorWordCommand(int start, const ValVec3* bone_vectors, int n, int wstart, const u32* words,
                                       int word_count) {
    return NewBoneVectorCmdWithWords(start, bone_vectors, n, wstart, words, word_count);
}

// Enables model queueing and resets the surface node count.
void BeginModelQueue(void) {
    gModelQueueing = 1;
    ClearSurfaceNodes();
}

// Draws every queued texture node and ends queueing. Pass 0 already draws all bins (DrawTexPriorityBin(0)), so passes
// 1-8 and a later mrDrawFinalPriority find empty lists.
void DrawAllTexPriorities(void) {
    for (int i = 0; i < 9; i++) {
        DrawTexPriorityBin(i);
    }
    gModelQueueing = 0;
}

// Uses the default light set to draw the priority bin. Only priority 9 clears the surface nodes afterward.
void DrawModelPriority(int pri) {
    UseDefaultLightSet();
    DrawTexPriorityBin(pri);
    if (pri == 9) {
        ClearSurfaceNodes();
    }
}

// Draws texture priority 9 and then clears the surface nodes.
void mrDrawFinalPriority(void) {
    DrawModelPriority(9);
}

// Sets the mirrored drawing flag that reverses the choice of front or back face culling.
void SetModelMirrored(u8 on) {
    SetDrawMirrored(on);
}

// Draws model i's elements in mask at frame, extruded by t (SetShadowExtrusion), when its bounding sphere, moved
// t / 2 along the light direction and grown by t / 2, is visible.
void DrawModelShadowVolume(s32 i, const ValMatrix* frame, u32 mask, f32 t) {
    ModelNode* slot = GetModelNodeSlot(i);
    u8 clip = 1;
    ValVec3 c;
    Transform(&c, &slot->info->center, frame);
    const ValVec3* d = GetLightDirection();
    f32 k = 0.5f * t;
    c.x = c.x + d->x * k;
    c.y = c.y + d->y * k;
    c.z = c.z + d->z * k;
    if (TestSphereVisibility(&c, &clip, k + slot->info->radius)) {
        SetShadowExtrusion(t);
        SetModelClip(clip);
        UseLightSetForFrame(frame);
        ModelInfo* info = GetModelInfo(i);
        for (int e = 0; e < info->nElems; e++) {
            if (mask & (1 << info->elems[e].bit)) {
                DrawSurfWithState(&info->elems[e].prim->surface);
            }
        }
    }
}


// If model i is visible at frame, draws its bit-3 elements with cull_mode, handing each with flag 1 a texture scroll
// command (a, b, range); skips those whose sphere is range or more from the camera.
void mrDrawScrollingModelInRange(s32 i, const ValMatrix* frame, s32 cull_mode, f32 a, f32 b, f32 range) {
    u32 scrollCmd = (u32)mrCreateTextureScrollCommand(a, b, range);
    s32 saved = SwapCullMode(cull_mode);
    u32 old = gModelElementMask;
    gModelElementMask = 8;
    ModelNode* slot = GetModelNodeSlot(i);
    ValVec3 c;
    Transform(&c, &slot->info->center, frame);
    u8 clip;
    f32 dist;
    f32 r = slot->info->radius;
    if (TestSphereVisibilityDepth(&c, &clip, &dist, r)) {
        u32 light_set = AddLightSet(frame);
        ModelInfo* info = slot->info;
        if (!gModelQueueing) {
            ClearSurfaceNodes();
        }
        int inst = slot->inst;
        for (int e = 0; e < info->nElems; e++) {
            MElem* elem = &info->elems[e];
            if (gModelElementMask & (1 << elem->bit)) {
                u8 cl = clip;
                int near;
                if (!slot->spheres) {
                    near = 1;
                } else {
                    MSphere* sp = &slot->spheres[e];
                    ValVec3 w;
                    Transform(&w, &sp->c, frame);
                    const ValVec3* eye = &GetCameraMatrix()->pos;
                    near = PSVECDistance(&w, eye) - sp->r < range;
                }
                if (near) {
                    QueueElemSurfs(elem, inst, light_set, scrollCmd, cl, dist);
                }
            }
        }
        if (!gModelQueueing) {
            DrawTexPriorityBin(-1);
        }
    }
    gModelElementMask = old;
    SwapCullMode(saved);
}

// Stores mode 1 for zero and mode 2 otherwise. WorldBeginCommon passes zero.
void fn_802C8218(int on) {
    int mode = 1;
    if (on) {
        mode = 2;
    }
    lbl_8055D00C = mode;
}

// The value goes nowhere: drSetWaterWavePeriod and drSetWaterWaveAmplitude are empty stubs that take no argument.
void mrSetWaterWavePeriod(f32) {
    drSetWaterWavePeriod();
}

// Ignores the wave amplitude and calls the empty drSetWaterWaveAmplitude function.
void mrSetWaterWaveAmplitude(f32) {
    drSetWaterWaveAmplitude();
}
