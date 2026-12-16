// World display graph (0x801EAFD4-0x801EC1D4): the "GRAF" resource (version 0x15) of group, model and
// special nodes with two display lists, fixed up and endian-swapped on load, the per-type model
// handlers ("Simple Model", "Sky", ...) created from a factory table, the parallax sky model and the
// lightning flash overlay. Names are guesses apart from the strings.
// Talks to: model, mlist, mrender, groundvis, res, efxman, world.
#include "game/common.h"
#include "game/joint.h"
#include "game/model.h"
#include "game/modelinfo.h"
#include "game/tobj.h"
#include "game/res.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sunelev.h"
#include "game/worldstate.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include <math.h>

struct GKid {
    s32 key;            // offset 0x0
    struct GNode* node; // offset 0x4
};

struct GNode {
    s32 type;     // offset 0x0
    GNode* next;  // offset 0x4
    union {
        struct {
            s32 a;      // offset 0x8
            s32 b;      // offset 0xC
            s32 c;      // offset 0x10
            s32 count;  // offset 0x14
            GKid kids[1]; // offset 0x18
        } group;
        struct {
            GNode* child; // offset 0x8
            s32 a;        // offset 0xC
            s32 b;        // offset 0x10
            s32 c;        // offset 0x14
            s32 d;        // offset 0x18
            s32 e;        // offset 0x1C
        } sub;
        TObj* model;    // offset 0x8
    };
};

struct GrafRes {
    GNode* root;  // offset 0x0
    void* list0;  // offset 0x4
    void* list1;  // offset 0x8
};

class GrafVisitor {
public:
    virtual void Visit(TObj* m, ModelInfo* info, s32 model) = 0;  // 0x8
};

// The track-model handler base (game/trackmod.h), declared here without bodies: retail has the empty default slots
// among graf's own functions, and graf emits no table for the class.
struct TNode;
class TrackMod {
public:
    virtual ~TrackMod(void);
    virtual void Swap(TObj* o);                                // 0xC
    virtual void Init(TObj* o);                                // 0x10
    virtual void Release(TObj* o);                             // 0x14
    virtual void Apply(void);                                  // 0x18
    virtual void Update(void);                                 // 0x1C
    virtual void Draw(TObj* list) = 0;                         // 0x20
    virtual void DrawTree(TNode* tree);                        // 0x24
    virtual void Add(void* scene, const TObj* o, s32 id);      // 0x28
    virtual void Link(TObj* o, void* list0, s32 piece0, void* list1, s32 piece1);  // 0x2C
};

struct GrafFactory {
    const char* name;
    TrackMod* (*create)(void);
};

extern "C" {
void mrModelFixup(ModelInfo* info, const char* name);
s32 GetOrCreateModelInstance(const char* name, ModelInfo* model, s32 inst, const char* prefix);
void BuildModelDisplayLists(ModelInfo* model);
void FreeModelPrims(ModelInfo* model);
void ReleaseModel(s32 h);
void mrFullscreenAdd(u32 color);
void SwapAndRelocateMList(void* l, void* base);
void SortAndInitializeRenderBatches(void* l);
void ReleaseMList(void* l);
void CalcMList(void* l, int a, int b, int c, f32 x, f32 y);
void FlushRenderQueue(int pass);
void ClearDrawnMList(void);
void DrawModelPriority(int a);
void mrDrawFinalPriority(void);
void DrawTerChunks(void);
void CalculateBillboardFrame(ValMatrix* f);
int IsFixedNearFar(void);
void DrawStaticObList(void);
void DrawShadowVolumePass(int a);
void DrawManualFabric(void);
void DrawRaceGroundMarkings(int a);
void DrawTrackObjectEffects(int a);
void ReflectWaterCamera(const ValMatrix* cam, f32 fov);

void InitGroundVis(void);
void ShutdownGroundVis(void);
void PrepareGroundSceneResources(void);
void LoadGroundTrees(void);
void BuildGroundForCurrentView(void);
void DrawGround(void);
void DrawGroundSky(void);
}




extern "C" {
TrackMod* CreateGenericTrackModifier(void);
TrackMod* CreatePointFacingHandler(void);
TrackMod* CreateAxisFacingTrackModifier(void);
TrackMod* CreateSkyTrackModifier(void);
TrackMod* CreateMultiFacingTrackModifier(void);
TrackMod* CreateRotatorTrackModifier(void);
TrackMod* CreateSunTMH(void);
TrackMod* CreatePinkTriangleManager(void);
TrackMod* CreateAmbientColorModifier(void);
TrackMod* CreateShadowColorTrackModifier(void);
TrackMod* CreateSunIntensityHandler(void);
TrackMod* CreateFogColorHandler(void);
TrackMod* CreateOptTerrain(void);
TrackMod* CreateLinearPathTMH(void);
TrackMod* CreateLinearDroneTMH(void);
TrackMod* CreateXfaderTrackModifier(void);
TrackMod* CreateFlareSource(void);
TrackMod* CreateWaterTrackModifier(void);
TrackMod* CreateHermitePathTMH(void);
TrackMod* CreateHermiteDroneTMH(void);
TrackMod* CreateFabricTMH(void);
TrackMod* CreateFacingTestTrackModifier(void);
TrackMod* CreateScrollingTrackModifier(void);
TrackMod* CreateSanityTMH(void);
}

const GrafFactory gTrackModifierFactories[25] = {
    {"Simple Model", CreateGenericTrackModifier},     {"Point-Facing", CreatePointFacingHandler}, {"Axis-Facing", CreateAxisFacingTrackModifier},
    {"Sky", CreateSkyTrackModifier},              {"Multi-Facing", CreateMultiFacingTrackModifier}, {"Rotator", CreateRotatorTrackModifier},
    {"Sun", CreateSunTMH},              {"Animation", CreatePinkTriangleManager},    {"Unknown", CreatePinkTriangleManager},
    {"Ambient", CreateAmbientColorModifier},          {"Shadow", CreateShadowColorTrackModifier},       {"SunBright", CreateSunIntensityHandler},
    {"FogColor", CreateFogColorHandler},         {"Optional Terrain", CreateOptTerrain}, {"Linear Path", CreateLinearPathTMH},
    {"Linear Drone", CreateLinearDroneTMH},     {"Cross Fader", CreateXfaderTrackModifier},  {"Flare Source", CreateFlareSource},
    {"Water", CreateWaterTrackModifier},            {"Hermite path", CreateHermitePathTMH}, {"Hermite drone", CreateHermiteDroneTMH},
    {"Fabric", CreateFabricTMH},           {"Facing Test", CreateFacingTestTrackModifier},  {"Scrolling", CreateScrollingTrackModifier},
    {"Sanity", CreateSanityTMH},
};

s32 gSkyModel = -1;  // psky.mod
s32 gLightningModel = -1;  // litening.mod

f32 gGrafBoxCullParams[2];  // Box-cull distance parameters: squared distance bias, then distance multiplier.
GrafRes* gGrafResource;
f32 gParallaxScale;      // parallax scale

TrackMod* gModelHandlers[24];

class GrafReleaser : public GrafVisitor {
public:
    void Visit(TObj* m, ModelInfo* info, s32 model);
};

extern "C" {

void fixup_display_list(GNode* n, u32 base);
void FixupGrafPointer(void* p, u32 base);
void FixupGrafModelPointer(void* p, u32 base);
void init_display_list(GNode* n);
void CreateGrafModelHandler(TrackMod** slot, TrackMod* (*create)(void));
void DestroyGModelHandler(TrackMod** slot);
void FixupGrafListPointer(u32* p, u32 base);

s32 fn_801EAFD4(GNode* n) {
    if (n->type == 0x103) {
        return n->sub.e;
    }
    if (n->type == 0x101) {
        return n->sub.a;
    }
    return 0;
}

void TraverseGrafTree(GNode* root, GrafVisitor* visitor) {
    GNode* n = root;
    while (n) {
        if (n->type & 0x100) {
            fn_801EAFD4(n);
            TraverseGrafTree(n->sub.child, visitor);
        } else {
            switch (n->type) {
            case 0:
                for (int i = 0; i < n->group.count; i++) {
                    TraverseGrafTree(n->group.kids[i].node, visitor);
                }
                break;
            case 4:
                if (n->model) {
                    visitor->Visit(n->model, n->model->info, n->model->model);
                }
                break;
            }
        }
        n = n->next;
    }
}

TrackMod* CreateSanityTMH(void) { return 0; }

int ValidateDisplayType(int type) { return type >= 0 && type < 24; }

TrackMod* GetModelHandler(TObj* m) { return gModelHandlers[m->type]; }

void ResetGrafCullParameters(void) {
    gGrafBoxCullParams[0] = 1.0f;
    gGrafBoxCullParams[1] = 1.0f;
}

void FixupModelResources(TObj* m) {
    SwapWord(&m->model);
    SwapWord(&m->info);
    SwapWord(&m->next);
    m->info = (ModelInfo*)((u8*)m + (u32)m->info);
    mrModelFixup(m->info, "simple_model");
    if (m->kind == 1) {
        SwapWord(&m->type);
        SwapWord(&m->slot);
        SwapWord(&m->piece1);
        SwapWord(&m->piece0);
        for (int i = 0; i < 3; ++i) {
            SwapWord(&(&m->pos.x)[i]);
        }
    }
}

void fixup_display_list(GNode* root, u32 base) {
    GNode* n = root;
    while (n) {
        SwapWord(&n->type);
        FixupGrafPointer(&n->next, base);
        switch (n->type) {
        case 0:
            SwapWord(&n->group.a);
            SwapWord(&n->group.b);
            SwapWord(&n->group.c);
            SwapWord(&n->group.count);
            for (int i = 0; i < n->group.count; i++) {
                SwapWord(&n->group.kids[i].key);
                FixupGrafPointer(&n->group.kids[i].node, base);
                fixup_display_list(n->group.kids[i].node, base);
            }
            break;
        case 0x101:
            SwapWord(&n->sub.a);
            FixupGrafPointer(&n->sub.child, base);
            fixup_display_list(n->sub.child, base);
            break;
        case 0x102:
        case 0x103:
            SwapWord(&n->sub.a);
            SwapWord(&n->sub.b);
            SwapWord(&n->sub.c);
            SwapWord(&n->sub.d);
            FixupGrafPointer(&n->sub.child, base);
            fixup_display_list(n->sub.child, base);
            if (n->type == 0x103) {
                SwapWord(&n->sub.e);
            }
            break;
        case 4: {
            FixupGrafModelPointer(&n->model, base);
            SwapWord(&n->model->kind);
            FixupModelResources(n->model);
            if (n->model->info->nElems <= 0) {
                n->model = 0;
            }
            TObj* m = n->model;
            if (m && m->kind == 1) {
                if (ValidateDisplayType(m->type)) {
                    GetModelHandler(m)->Swap(m);
                } else {
                    DebugPrint("graf: unrecognized model type %d", m->type);
                    m->type = 8;
                }
            }
            break;
        }
        default:
            GamePanic("fixup_display_list: unrecognized DisplayNodeType %d", n->type);
            break;
        }
        n = n->next;
    }
}

void FixupGrafPointer(void* p, u32 base) {
    SwapWord(p);
    if (*(u32*)p) {
        *(u32*)p += base;
    }
}

void FixupGrafModelPointer(void* p, u32 base) {
    SwapWord(p);
    if (*(u32*)p) {
        *(u32*)p += base;
    }
}

}  // extern "C"

void TrackMod::Swap(TObj* o) {}

extern "C" {

void init_display_list(GNode* root) {
    GNode* n = root;
    while (n) {
        switch (n->type) {
        case 0:
            for (int i = 0; i < n->group.count; i++) {
                init_display_list(n->group.kids[i].node);
            }
            break;
        case 0x101:
        case 0x102:
        case 0x103:
            fn_801EAFD4(n);
            init_display_list(n->sub.child);
            break;
        case 4: {
            TObj* m = n->model;
            if (m) {
                m->model = GetOrCreateModelInstance("graf", m->info, 0, 0);
                BuildModelDisplayLists(m->info);
                if (m->kind == 1) {
                    GetModelHandler(m)->Init(m);
                    GetModelHandler(m)->Link(m, gGrafResource->list0, m->piece0, gGrafResource->list1, m->piece1);
                }
            }
            break;
        }
        default:
            GamePanic("init_display_list: unexpected display node type %d", n->type);
            break;
        }
        n = n->next;
    }
}

}  // extern "C"

void TrackMod::Link(TObj* o, void* list0, s32 piece0, void* list1, s32 piece1) { Add(list0, o, piece0); }

void TrackMod::Add(void* scene, const TObj* o, s32 id) {}

void TrackMod::Init(TObj* o) {}

extern "C" {

void ReleaseGrafModels(GNode* root) {
    GrafReleaser releaser;
    TraverseGrafTree(root, &releaser);
}

void CreateGrafModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        CreateGrafModelHandler(&gModelHandlers[i], gTrackModifierFactories[i].create);
    }
}

void DeleteGrafModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        DestroyGModelHandler(&gModelHandlers[i]);
    }
}

void StartModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        gModelHandlers[i]->Apply();
    }
}

}  // extern "C"

void TrackMod::Apply(void) {}

extern "C" {

void CreateGrafModelHandler(TrackMod** slot, TrackMod* (*create)(void)) { *slot = create(); }

void DestroyGModelHandler(TrackMod** slot) {
    if (*slot) {
        delete *slot;
    }
    *slot = 0;
}

int LoadGrafResource(const char* name) {
    bool swapped;
    bool first;
    s32 size;
    u32 ver;
    gGrafResource = (GrafRes*)ResourceGet(name, 'GRAF', &ver, &size, &first, &swapped);
    if (gGrafResource) {
        if (ver == 0x15) {
            ResetGrafCullParameters();
            CreateGrafModelHandlers();
            if (swapped) {
                FixupGrafPointer(gGrafResource, (u32)gGrafResource);
                fixup_display_list(gGrafResource->root, (u32)gGrafResource);
                FixupGrafListPointer((u32*)&gGrafResource->list0, (u32)gGrafResource);
                FixupGrafListPointer((u32*)&gGrafResource->list1, (u32)gGrafResource);
                SwapAndRelocateMList(gGrafResource->list0, gGrafResource->list0);
                SwapAndRelocateMList(gGrafResource->list1, gGrafResource->list1);
            }
            init_display_list(gGrafResource->root);
            StartModelHandlers();
        } else {
            GamePanic("bad graf version %d", ver, 0x15);
        }
    } else {
        InitGroundVis();
    }
    gParallaxScale = 0.5f;
    const char* sky = "psky.mod";
    if (ResourceExists(sky)) {
        ValMatrix* parallax_scale;
        s32 model = gSkyModel = mrModelLoad(sky, 0, 0);
        parallax_scale = 0;
        if (FindJointMatrixByName(model, "parallax_scale", &parallax_scale)) {
            gParallaxScale = parallax_scale->rot.x.x;
        }
    } else {
        gSkyModel = -1;
    }
    gLightningModel = mrModelLoad("litening.mod", 0, 0);
    return gGrafResource != 0;
}

void FixupGrafListPointer(u32* p, u32 base) {
    SwapWord(p);
    if (*p) {
        *p += base;
    }
}

void UnloadGrafResource(void) {
    mrModelUnload(gLightningModel);
    gLightningModel = -1;
    if (gSkyModel != -1) {
        mrModelUnload(gSkyModel);
        gSkyModel = -1;
    }
    if (gGrafResource) {
        ReleaseGrafModels(gGrafResource->root);
        DeleteGrafModelHandlers();
        ReleaseResource(gGrafResource);
        gGrafResource = 0;
    } else {
        ShutdownGroundVis();
    }
}

void PrepareTrackRenderResources(void) {
    if (gGrafResource) {
        SortAndInitializeRenderBatches(gGrafResource->list0);
        SortAndInitializeRenderBatches(gGrafResource->list1);
    } else {
        PrepareGroundSceneResources();
    }
}

void ClearGrafLists(void) {
    if (gGrafResource) {
        ReleaseMList(gGrafResource->list0);
        ReleaseMList(gGrafResource->list1);
    }
}

void UpdateModelHandlers(void) {
    if (gGrafResource) {
        for (u32 i = 0; i < 24; i++) {
            gModelHandlers[i]->Update();
        }
    }
}

}  // extern "C"

void TrackMod::Update(void) {}

extern "C" {

void ReflectWaterForView(int view) {
    if (GetViewCount() > 1) {
        ReflectWaterCamera(GetViewCamera(view), GetViewFov(view));
    }
}

void PrepareGroundForView(void) {
    if (!gGrafResource) {
        BuildGroundForCurrentView();
        if (GetViewCount() == 1) {
            ReflectWaterCamera(GetViewCamera(-1), GetViewFov(-1));
        }
    }
}

void DrawTrackGraf(void) {
    if (gGrafResource) {
        ValMatrix f;
        BeginModelQueue();
        DrawTerChunks();
        CalculateBillboardFrame(&f);
        mrSetBillboardBoneVectors(&f);
        int alt = IsFixedNearFar();
        CalcMList(alt ? gGrafResource->list1 : gGrafResource->list0, 0, 0, 0, gGrafBoxCullParams[0], gGrafBoxCullParams[1]);
        FlushRenderQueue(0);
        DrawModelPriority(1);
        if (!alt) {
            PushCameraDepthScale(1.1f);
            FlushRenderQueue(1);
            DrawModelPriority(2);
            DrawModelPriority(3);
            DrawRaceGroundMarkings(0);
            RestoreCameraProjection();
            FlushRenderQueue(2);
            DrawTrackObjectEffects(0);
            DrawModelPriority(4);
        }
        DrawStaticObList();
        mrSetBillboardBoneVectors(&f);
        FlushRenderQueue(3);
        DrawAllTexPriorities();
        if (!alt) {
            DrawShadowVolumePass(0);
            DrawManualFabric();
            FlushRenderQueue(4);
        }
        mrDrawFinalPriority();
        ClearDrawnMList();
    } else {
        DrawGround();
    }
}

void SetGrafCullDistanceBias(f32 distance_bias) { gGrafBoxCullParams[0] = distance_bias * distance_bias; }


void DrawSkyAndLightning(void) {
    if (gGrafResource) {
        gModelHandlers[3]->Draw(0);
        if (gSkyModel != -1) {
            ValMatrix cam;
            GetRenderCamera(&cam);
            f32 s = 1.0f - gParallaxScale;
            cam.pos.x *= s;
            cam.pos.y *= s;
            cam.pos.z *= s;
            cam.rot.Identity();
            DrawWholeModel(gSkyModel, &cam);
        }
        gModelHandlers[6]->Draw(0);
        WView* view = &GetWorld()->views[GetCurrentViewIndex()];
        if (!(FAbs(view->lightning) <= __float_epsilon[0])) {
            int brightness = ClampByte(255.0f * view->lightning);
            mrFullscreenAdd(ARGB(0xFF, brightness, brightness, brightness));
            ValMatrix* camera_frame = GetCameraMatrix();
            ValMatrix m;
            m.pos.x = camera_frame->pos.x;
            m.pos.y = camera_frame->pos.y;
            m.pos.z = camera_frame->pos.z;
            m.rot.SetRotY(view->ang);
            f32 k = 2.0f * view->lightning;
            SetDrawAlpha(1.0f < k ? 1.0f : k);
            DrawWholeModel(gLightningModel, &m);
            ResetTevAlpha();
        }
    } else {
        DrawGroundSky();
    }
}

f32 GetSkyParallaxScale(void) { return gParallaxScale; }

void LoadTrackTrees(void) {
    if (!gGrafResource) {
        LoadGroundTrees();
    }
}

}  // extern "C"

void GrafReleaser::Visit(TObj* m, ModelInfo* info, s32 model) {
    if (m->model != -1) {
        FreeModelPrims(info);
        ReleaseModel(m->model);
    }
    if (m->kind == 1) {
        GetModelHandler(m)->Release(m);
    }
}

void TrackMod::Release(TObj* o) {}

