// Models (0x802C5390-0x802C82C0, model.cpp): loading and byte-swapping "MODL" ModelInfo resources
// (elements = display-list prims with their surface lists, plus MRJT/MRBN/SPHL extras), model instances
// with per-instance texture nodes, and the render queue: surfaces are bucketed per texture node, sorted by
// priority band and drawn texture by texture. Names are guesses apart from the strings.
// Talks to: texture, drsurf, bonemgr, mrender, gx, res; used by nearly every drawn object.
#include <string.h>
#include "game/common.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/remap.h"
#include "game/modelinfo.h"
#include "game/byteswap.h"

void* operator new[](size_t size, const char* tag);

extern "C" {
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
void DCStoreRangeNoSync(void* p, u32 n);
}

// MVec3: valvec3.h's ValVec3.
struct MSphere {
    ValVec3 c;  // offset 0x0
    f32 r;    // offset 0xC
};

#include "game/mtx33.h"
#include "game/strcopy.h"
#include "game/mathutil.h"

struct MFrame {
    Mtx33 r;  // offset 0x0
    ValVec3 t;   // offset 0x24
};

struct MPrim {
    u8 pad[0x18];
    f32 size;  // offset 0x18
};

struct TexNode;

// One render request: a prim queued on a texture node (0x14).
struct RNode {
    MPrim* prim;   // offset 0x0
    u8 clip;       // offset 0x4
    void* mtx;     // offset 0x8
    u32 mat;       // offset 0xC
    RNode* next;   // offset 0x10
};

struct TexNode {
    TexNode(void) { refs = 0; }
    s32 tex;       // offset 0x0
    u16 refs;      // offset 0x4
    s16 prio;      // offset 0x6
    RNode* list;   // offset 0x8
    s32 key;       // offset 0xC
};

struct MSurf {
    u32 type;           // offset 0x0
    char name[16];      // offset 0x4
    TexNode* tex[1];    // offset 0x14 (one per instance)
};

struct MSurfList {
    s32 n;           // offset 0x0
    MSurf** surfs;   // offset 0x4
};

struct MElem {
    s32 bit;          // offset 0x0
    u32 flags;        // offset 0x4
    MSurfList* list;  // offset 0x8
    MPrim* prim;      // offset 0xC
};

struct MExtra {
    u32 tag;     // offset 0x0
    u32 size;    // offset 0x4
    s32 n;       // offset 0x8
};

struct ModelNode {
    ModelNode(void) { refs = 0; }
    ModelInfo* Info(void) const { return info; }
    s32 refs;            // offset 0x0
    ModelInfo* info;     // offset 0x4
    s32 inst;            // offset 0x8
    MSphere* spheres;    // offset 0xC
};

struct Bin {
    TexNode** first;  // offset 0x0
    s32 count;        // offset 0x4
};

struct LightSrc {
    u32 mtx;        // offset 0x0
    ValVec3 pos;      // offset 0x4
    u8 pad[0x10];
};

template <class T>
struct ItemPool {
    ItemPool(void) {
        data = 0;
        max = 0;
        count = 0;
    }
    void Init(int n, const char* tag) {
        max = n;
        data = new (tag) T[n];
        count = 0;
    }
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

extern "C" {
void* ResourceGet(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
int ReleaseResourceWithCallback(void* res, void (*cb)(void*, void*), void* user);
const char* GetResourceName(void* res);
int ResourceExists(const char* name);
const MFrame* GetCameraMatrix(void);
void BeginTexturedDraw(s32 tex);
void BeginTexturedDrawWithMatrix(s32 tex, const MFrame* light_set);
void EndTexturedDraw(void);
int IsOutsideScene(void);
int TestPointVisibility(const ValVec3* center, u8* visible, f32* depth, f32 radius);
int TestSphereVisibility(const ValVec3* center, u8* visible, f32 radius);
const ValVec3* GetLightDirection(void);
s32 SwapCullMode(s32 v);
s32 LoadTextureKind(const char* name, s32 kind);
const char* GetTextureName(s32 id);
int HasTextureZHint(s32 id);
s32 GetTexturePriority(s32 id);
s32 GetTexturePriority2(s32 id);
void NoteTextureDrawSize(s32 id, f32 dist, f32 scale);
void* AddLightSet(const MFrame* m);
void UseGxLightSet(void* m);
void DrawSurfWithState(MPrim* p);
void FixupSurf(MPrim* p, u32 base, const char* name);
void fn_802D6C44(MPrim* p);
void fn_802D6C48(MPrim* p);
void SetShadowExtrusion(f32 f);
void SetDrawMirrored(u8 on);
struct BoneCmd;
struct BVec;
struct CamFrame34;
BoneCmd* NewBoneVectorCmdWithWords(int start, const BVec* v, int n, int wstart, const u32* w, int wn);
BoneCmd* NewBoneVectorCmd(int start, const BVec* v, int n);
BoneCmd* CreateCameraBoneCommand(int start, const CamFrame34* v, int n);
BoneCmd* fn_802DA918(f32 a, f32 b, f32 c);
void ApplyBoneCmd(u32 mat);
void fn_802DABA4(const f32* p);
void drSetWaterWavePeriod(void);
void drSetWaterWaveAmplitude(void);
void SetModelClip(u8 clip);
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
s32 lbl_8055D00C = 1;


// Surface types drawn through texture nodes.
static inline int IsQueued(u32 type) {
    int ok = 0;
    if (type < 13) {
        int skip;
        ok = 1;
        switch (type) {
        case 4:
        case 6:
        case 9:
        case 11:
            skip = 1;
            break;
        default:
            skip = 0;
            break;
        }
        if (skip) {
            ok = 0;
        }
    }
    return ok;
}



static inline void Transform(ValVec3* out, const ValVec3* in, const MFrame* frame) {
    MulVecM(out, in, &frame->r);
    out->x = out->x + frame->t.x;
    out->y = out->y + frame->t.y;
    out->z = out->z + frame->t.z;
}

extern "C" {

ModelNode* GetModelNodeSlot(s32 i) { return &gModelNodes.data[i]; }

ModelInfo* GetModelInfoByIndex(s32 i) { return gModelNodes.data[i].info; }

void SetupRenderNode(MElem* elem, TexNode* texture_node, void* mtx, u32 mat, u8 clip) {
    RNode* n = gSurfaceNodes.Alloc();
    if (n) {
        n->prim = elem->prim;
        n->clip = clip;
        n->mtx = mtx;
        if (elem->flags & 1) {
            n->mat = mat;
        } else {
            n->mat = 0xFFFFFFFF;
        }
        n->next = texture_node->list;
        texture_node->list = n;
    }
}

void ClearSurfaceNodes(void) { gSurfaceNodes.count = 0; }

int CompareTextureNodes(const void* left, const void* right) {
    TexNode* right_node = *(TexNode**)right;
    TexNode* left_node = *(TexNode**)left;
    if (left_node->prio != right_node->prio) {
        return left_node->prio - right_node->prio;
    }
    return strcasecmp(GetTextureName(left_node->tex), GetTextureName(right_node->tex));
}

Bin* GetTexPriorityBin(int pri) { return &gTexPriorityBins[pri - 1]; }

int GetTexPriorityBand(s16 prio) { return (u8)(prio >> 8); }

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

void DrawTexNodeList(TexNode* texture_node) {
    if (texture_node->list) {
        BeginTexturedDraw(texture_node->tex);
        for (RNode* n = texture_node->list; n; n = n->next) {
            UseGxLightSet(n->mtx);
            if (n->mat != 0xFFFFFFFF) {
                ApplyBoneCmd(n->mat);
            }
            SetModelClip(n->clip);
            DrawSurfWithState(n->prim);
        }
        EndTexturedDraw();
        texture_node->list = 0;
    }
}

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
        DrawTexNodeList(*first);
        first++;
    }
    SetModelClip(1);
}

MPrim* fn_802C57B0(MPrim* prim) { return prim; }

/* Helper name unproven: draws the queued surfaces of one element. */
static inline void DrawElemSurfs(MElem* elem, int inst, void* mtx, u32 mat, u8 cl, f32 dist) {
    MSurfList* sl = elem->list;
    for (int j = 0; j < sl->n; j++) {
        if (IsQueued(sl->surfs[j]->type)) {
            TexNode* texture_node = sl->surfs[j]->tex[inst];
            SetupRenderNode(elem, texture_node, mtx, mat, cl);
            NoteTextureDrawSize(texture_node->tex, dist, fn_802C57B0(elem->prim)->size);
        }
    }
}

void DrawModelElements(s32 i, void* mtx, u32 mat, u8 clip, f32 dist) {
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
            DrawElemSurfs(elem, inst, mtx, mat, c, dist);
        }
    }
    if (!gModelQueueing) {
        DrawTexPriorityBin(-1);
    }
}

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

u16 MakeTexturePriority(int band, int priority) { return band << 8 | priority; }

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

void ReleaseTexNode(TexNode* texture_node) {
    gxForgetTexture(texture_node->tex);
    if (--texture_node->refs == 0) {
        gTexNodesChanged = 1;
    }
}

static inline u32 Twice(u32 x) { return x * 2; }

u16 make_sorted_surface_priority(u32 a, u32 b) { return MakeTexturePriority(5, 100) + (u16)Twice(a) + (u16)b; }

void SetZOnlyTexture(MSurf* surface, s32 inst, MSurf* base) {
    u32 type = surface->type;
    s32 tex = LoadTextureByName("zonly.tex", 0);
    surface->tex[inst] = FindOrCreateTexNode(tex, type, base->tex[inst]->prio - 1);
}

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

void ForEachModelPrim(ModelInfo* info, void (*fn)(MPrim*)) {
    for (int i = 0; i < info->nElems; i++) {
        fn(info->elems[i].prim);
    }
}

void fn_802C5E6C(void* res, void* info) { ForEachModelPrim((ModelInfo*)info, fn_802D6C44); }

MExtra* FindExtraByTag(ModelInfo* info, u32 tag);

MSphere* GetModelSpheres(ModelInfo* info) {
    MExtra* x = FindExtraByTag(info, 'SPHL');
    if (x) {
        return (MSphere*)&x->n;
    }
    return 0;
}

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

TexNode* FindTexNodeByTex(s32 tex) {
    TexNode* t = gTextureNodes.data;
    for (int i = 0; i < gTextureNodes.count; i++, t++) {
        if (t->refs && t->tex == tex) {
            return t;
        }
    }
    return 0;
}

void InitializeModelBuffers(void) {
    gModelNodes.Init(640, "model:modelnode[]");
    gSurfaceNodes.Init(2048, "model:surfnode[]");
    gTextureNodes.Init(1024, "model:texnode[]");
    gSortedTextureNodes.Init(1024, "model:sort[]");
    gTextureRemaps.Init(128, "model:remap[]");
    gModelLightSource.mtx = 0xFFFFFFFF;
    lbl_8055D00C = 1;
}

const char* GetModelName(s32 i);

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

/* Macro name unproven: one word byte-swapped through its own block temporary. */
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
#define MSWAP4(p) { u8* b_ = (u8*)(p); u8 t = b_[0]; b_[0] = b_[3]; b_[3] = t; t = b_[1]; b_[1] = b_[2]; b_[2] = t; }
#else
#define MSWAP4(p) {}  // PC: the little-endian file data is already native (see byteswap.h)
#endif
// Names unproven: the joint and bone tables of a model file.
struct MJoint {
    u32 words[12];  // offset 0x0
    u8 rest[0x20];  // offset 0x30
};

struct MJointTable : MExtra {
    u8 padC[0x20];     // offset 0xC
    MJoint joints[1];  // offset 0x2C
};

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
    u32 words[12];  // offset 0x0
    u32 unk30;      // offset 0x30
    u32 unk34;      // offset 0x34
};

struct MBoneTable : MExtra {
    u32 padC;        // offset 0xC
    MBone bones[1];  // offset 0x10
};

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
            b = (u8*)(w + 1);
            t = b[0];
            b[0] = b[3];
            b[3] = t;
            t = b[1];
            b[1] = b[2];
            b[2] = t;
#endif
        }
        SwapWord(&p->unk30);
        SwapWord(&p->unk34);
        p++;
    }
}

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
    f32* f = &info->radius;
    for (int k = 0; k < 4; k += 2) {
        SwapWord(&f[k]);
        SwapWord(&f[k + 1]);
    }
    for (int k = 0; k < 6; k += 2) {
        SwapWord(&info->box[k]);
        SwapWord(&info->box[k + 1]);
    }
    SwapWord(&info->pad44);
    Relocate(info->elems, base);
    int i;
    for (i = 0; i < info->nElems; i++) {
        MElem* elem = &info->elems[i];
        SwapWord((u32*)&elem->bit);
        SwapWord(&elem->flags);
        SwapWord(&elem->list);
        SwapWord(&elem->prim);
        Relocate(elem->prim, base);
        FixupSurf(elem->prim, base, name);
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

ModelInfo* LoadModelInfo(const char* name) {
    u8 swapped;
    u8 first;
    u32 size;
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
            ForEachModelPrim(m, fn_802D6C48);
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

void ReleaseModelInfo(ModelInfo* model) { ReleaseResourceWithCallback(model, fn_802C5E6C, model); }

void fn_802C6C30(void) {}

ModelInfo* GetModelInfo(s32 i) { return GetModelInfoByIndex(i); }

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

void mrModelUnload(s32 i) {
    if (i == -1) {
        DebugPrint("mrModelUnload: unloading MODEL_INVALID!!");
        return;
    }
    ModelInfo* info = GetModelInfoByIndex(i);
    ReleaseModelNode(i);
    ReleaseModelInfo(info);
}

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

void BuildModelDisplayLists(ModelInfo* model) { ForEachModelPrim(model, fn_802D6C48); }

void FreeModelPrims(ModelInfo* model) { ForEachModelPrim(model, fn_802D6C44); }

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

void ReleaseModel(s32 i) { ReleaseModelNode(i); }

void mrModelDraw(s32 i) {
    if (i != -1) {
        ModelInfo* info = GetModelNodeSlot(i)->info;
        u8 clip;
        f32 dist;
        if (TestPointVisibility(&info->center, &clip, &dist, info->radius)) {
            DrawModelElements(i, 0, 0xFFFFFFFF, clip, dist);
        }
    }
}

void DrawModelMasked(s32 i, const MFrame* mtx, u32 mat, u32 mask) {
    if (i != -1) {
        u32 old = gModelElementMask;
        gModelElementMask = mask;
        ModelNode* slot = GetModelNodeSlot(i);
        ValVec3 c;
        Transform(&c, &slot->info->center, mtx);
        u8 clip;
        f32 dist;
        f32 r = slot->info->radius;
        if (TestPointVisibility(&c, &clip, &dist, r)) {
            DrawModelElements(i, AddLightSet(mtx), mat, clip, dist);
        }
        gModelElementMask = old;
    }
}

void fn_802C729C(s32 i, f32 range) {
    ModelInfo* info;
    MSphere* sp;
    int e;
    f32 radius;
    if (gModelLightSource.mtx != 0xFFFFFFFF && i != -1) {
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
                    DrawElemSurfs(&info->elems[e], 0, (void*)gModelLightSource.mtx, 0xFFFFFFFF, 0, radius);
                }
            }
        }
    }
}

void DrawWholeModel(s32 i, const MFrame* frame) { DrawModelMasked(i, frame, 0xFFFFFFFF, 0xFFFFFFFF); }

void DrawModelWithMask(s32 i, u32 mask) {
    if (i != -1) {
        u32 old = gModelElementMask;
        gModelElementMask = mask;
        ModelInfo* info = GetModelNodeSlot(i)->info;
        u8 clip;
        f32 dist;
        if (TestPointVisibility(&info->center, &clip, &dist, info->radius)) {
            DrawModelElements(i, 0, 0xFFFFFFFF, clip, dist);
        }
        gModelElementMask = old;
    }
}

void DrawModelWithTexture(s32 i, const MFrame* frame, s32 tex) {
    ModelNode* slot = GetModelNodeSlot(i);
    ModelInfo* info = slot->Info();
    ValVec3 c;
    Transform(&c, &slot->info->center, frame);
    u8 clip;
    f32 dist;
    f32 r = slot->info->radius;
    if (TestPointVisibility(&c, &clip, &dist, r)) {
        if (gModelQueueing) {
            TexNode* texture_node = FindTexNodeByTex(tex);
            void* mtx = AddLightSet(frame);
            for (int e = 0; e < info->nElems; e++) {
                SetupRenderNode(&info->elems[e], texture_node, mtx, 0xFFFFFFFF, clip);
            }
        } else {
            BeginTexturedDrawWithMatrix(tex, frame);
            SetModelClip(clip);
            for (int e = 0; e < info->nElems; e++) {
                DrawSurfWithState(info->elems[e].prim);
            }
            EndTexturedDraw();
        }
    }
}

void mrSetBillboardBoneVectors(const f32* bone_vectors) { fn_802DABA4(bone_vectors); }

void UseLightSetForFrame(const MFrame* frame) { UseGxLightSet(AddLightSet(frame)); }

void UseDefaultLightSet(void) { UseGxLightSet(0); }

void GetModelBounds(s32 i, f32* a, f32* b, f32* c, f32* d, f32* e, f32* g) {
    ModelNode* slot = GetModelNodeSlot(i);
    *a = slot->info->box[0];
    *b = slot->info->box[1];
    *c = slot->info->box[2];
    *d = slot->info->box[3];
    *e = slot->info->box[4];
    *g = slot->info->box[5];
}

void GetModelBox(s32 i, f32* box) { GetModelBounds(i, box, box + 1, box + 2, box + 3, box + 4, box + 5); }

f32 GetModelRadius(s32 i) { return GetModelNodeSlot(i)->info->radius; }


u32 ParseHexMask(char* name) {
    u32 v = 0;
    while (*name) {
        char c = *name;
        v <<= 4;
        v |= (c >= '0' && c <= '9') ? c - '0' : c - 'A' + 10;
        name++;
    }
    return v;
}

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

void ClearTextureRemaps(void) { gTextureRemaps.count = 0; }

const char* GetModelName(s32 i) { return GetResourceName(GetModelInfoByIndex(i)); }

BoneCmd* mrCreateBoneVectorCommand(int start, const BVec* bone_vectors, int n) { return NewBoneVectorCmd(start, bone_vectors, n); }

BoneCmd* NewBoneFrameCmd(int start, const CamFrame34* bone_frames, int n) { return CreateCameraBoneCommand(start, bone_frames, n); }

BoneCmd* fn_802C7A3C(f32 a, f32 b, f32 c) { return fn_802DA918(a, b, c); }

BoneCmd* mrCreateBoneVectorWordCommand(int start, const BVec* bone_vectors, int n, int wstart, const u32* words, int word_count) { return NewBoneVectorCmdWithWords(start, bone_vectors, n, wstart, words, word_count); }

void BeginModelQueue(void) {
    gModelQueueing = 1;
    ClearSurfaceNodes();
}

void DrawAllTexPriorities(void) {
    for (int i = 0; i < 9; i++) {
        DrawTexPriorityBin(i);
    }
    gModelQueueing = 0;
}

void DrawModelPriority(int pri) {
    UseDefaultLightSet();
    DrawTexPriorityBin(pri);
    if (pri == 9) {
        ClearSurfaceNodes();
    }
}

void fn_802C7AD4(void) { DrawModelPriority(9); }

void SetModelMirrored(u8 on) { SetDrawMirrored(on); }

void DrawModelShadowVolume(s32 i, const MFrame* frame, u32 mask, f32 t) {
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
                DrawSurfWithState(info->elems[e].prim);
            }
        }
    }
}


void mrDrawScrollingModelInRange(s32 i, const MFrame* frame, s32 cull_mode, f32 a, f32 b, f32 range) {
    u32 mat = (u32)fn_802C7A3C(a, b, range);
    s32 saved = SwapCullMode(cull_mode);
    u32 old = gModelElementMask;
    gModelElementMask = 8;
    ModelNode* slot = GetModelNodeSlot(i);
    ValVec3 c;
    Transform(&c, &slot->info->center, frame);
    u8 clip;
    f32 dist;
    f32 r = slot->info->radius;
    if (TestPointVisibility(&c, &clip, &dist, r)) {
        void* mtx = AddLightSet(frame);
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
                    const ValVec3* eye = &GetCameraMatrix()->t;
                    near = PSVECDistance(&w, eye) - sp->r < range;
                }
                if (near) {
                    DrawElemSurfs(elem, inst, mtx, mat, cl, dist);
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

void fn_802C8218(int on) {
    int mode = 1;
    if (on) {
        mode = 2;
    }
    lbl_8055D00C = mode;
}

void mrSetWaterWavePeriod(f32) { drSetWaterWavePeriod(); }

void mrSetWaterWaveAmplitude(f32) { drSetWaterWaveAmplitude(); }

}  // extern "C"

