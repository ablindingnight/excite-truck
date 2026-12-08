// World display graph (0x801EAFD4-0x801EC1D4): the "GRAF" resource (version 0x15) of group, model and
// special nodes with two display lists, fixed up and endian-swapped on load, the per-type model
// handlers ("Simple Model", "Sky", ...) created from a factory table, the parallax sky model and the
// lightning flash overlay. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/worldstate.h"
#include "game/byteswap.h"
#include "game/mathutil.h"

struct GModel {
    s32 kind;    // offset 0x0 (1: typed model)
    s32 handle;  // offset 0x4
    void* res;   // offset 0x8
    s32 unkC;    // offset 0xC
    s32 type;    // offset 0x10
    s32 unk14;   // offset 0x14
    s32 unk18;   // offset 0x18
    s32 unk1C;   // offset 0x1C
    s32 unk20;   // offset 0x20
    s32 unk24;   // offset 0x24
    s32 unk28;   // offset 0x28
};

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
        GModel* model;    // offset 0x8
    };
};

struct GrafRes {
    GNode* root;  // offset 0x0
    void* list0;  // offset 0x4
    void* list1;  // offset 0x8
};

class GModelHandler {
public:
    virtual ~GModelHandler(void);                                            // 0x8
    virtual void Fixup(GModel* m);                                           // 0xC
    virtual void Init(GModel* m);                                            // 0x10
    virtual void Release(GModel* m);                                         // 0x14
    virtual void Start(void);                                                // 0x18
    virtual void Update(void);                                               // 0x1C
    virtual void Draw(int a);                                                // 0x20
    virtual void vf24(void);
    virtual void vf28(void* a, void* b);                                     // 0x28
    virtual void Attach(GModel* m, void* l0, s32 a, void* l1, s32 b);        // 0x2C
};

class GrafVisitor {
public:
    virtual void Visit(GModel* m, void* res, s32 handle) = 0;  // 0x8
};

struct GrafFactory {
    const char* name;
    GModelHandler* (*create)(void);
};

// GFrame: common.h's PlainValMatrix.

// The track-model handler base (trackmod.cpp's TrackMod, the same class as GModelHandler above): graf defines its
// empty default slots in place. Declared here as far as those definitions need, without virtuals: retail graf emits
// no TrackMod table (its copies are the linker-blanked weak tables in drone/fabric). Port: same member names.
struct TObj;
class TrackMod {
public:
    void Swap(TObj* o);
    void Init(TObj* o);
    void Unk14(void);
    void Apply(void);
    void Unk1C(void);
    void Add(void* scene, const TObj* o, s32 id);
    void Link(int a, void* b, int c, void* d, int e);
};

extern "C" {
void* ResourceGet(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
void ReleaseResource(void* res);
int ResourceExists(const char* name);
void mrModelFixup(void* res, const char* name);
s32 GetOrCreateModelInstance(const char* tag, void* res, int a, int b);
void BuildModelDisplayLists(void* res);
void fn_802C6FB4(void* res);
void ReleaseModel(s32 h);
s32 mrModelLoad(const char* name, int a, int b);
void mrModelUnload(s32 model);
int FindJointMatrixByName(s32 model, const char* name, f32** out);
void DrawWholeModel(s32 model, const PlainValMatrix* m);
void GetRenderCamera(PlainValMatrix* cam);
PlainValMatrix* GetCameraMatrix(void);
void HandleFullscreenUnsupported(u32 color);
void SetDrawAlpha(f32 a);
void ResetTevAlpha(void);
void SwapAndRelocateMList(void* l, void* base);
void SortAndInitializeRenderBatches(void* l);
void ReleaseMList(void* l);
void CalcMList(void* l, int a, int b, int c, f32 x, f32 y);
void FlushRenderQueue(int pass);
void ClearDrawnMList(void);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void DrawModelPriority(int a);
void fn_802C7AD4(void);
void fn_802C7730(PlainValMatrix* f);
void PushCameraDepthScale(f32 a);
void RestoreCameraProjection(void);
void DrawTerChunks(void);
void CalculateBillboardFrame(PlainValMatrix* f);
int fn_801EA470(void);
void DrawStaticObList(void);
void DrawShadowVolumePass(int a);
void DrawManualFabric(void);
void fn_80287A34(int a);
void fn_802879E4(int a);
int GetViewCount(void);
int GetCurrentViewIndex(void);
void* GetViewCamera(int i);
f32 GetViewFov(int i);
void ReflectWaterCamera(void* cam, f32 a);

void InitGroundVis(void);
void ShutdownGroundVis(void);
void fn_802AEA44(void);
void fn_802AEAA8(void);
void BuildGroundForCurrentView(void);
void DrawGround(void);
void fn_802B05D8(void);
double cos(double x);
double sin(double x);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);
}

extern f32 __float_epsilon[];  // FLT_EPSILON



extern "C" {
GModelHandler* CreateGenericTrackModifier(void);
GModelHandler* CreatePointFacingHandler(void);
GModelHandler* CreateAxisFacingTrackModifier(void);
GModelHandler* CreateSkyTrackModifier(void);
GModelHandler* CreateMultiFacingTrackModifier(void);
GModelHandler* CreateRotatorTrackModifier(void);
GModelHandler* CreateSunTMH(void);
GModelHandler* CreatePinkTriangleManager(void);
GModelHandler* CreateAmbientColorModifier(void);
GModelHandler* CreateShadowColorTrackModifier(void);
GModelHandler* CreateSunIntensityHandler(void);
GModelHandler* CreateFogColorHandler(void);
GModelHandler* CreateOptTerrain(void);
GModelHandler* CreateLinearPathTMH(void);
GModelHandler* CreateLinearDroneTMH(void);
GModelHandler* CreateXfaderTrackModifier(void);
GModelHandler* CreateFlareSource(void);
GModelHandler* CreateWaterTrackModifier(void);
GModelHandler* CreateHermitePathTMH(void);
GModelHandler* CreateHermiteDroneTMH(void);
GModelHandler* CreateFabricTMH(void);
GModelHandler* CreateFacingTestTrackModifier(void);
GModelHandler* CreateScrollingTrackModifier(void);
GModelHandler* fn_801EB0E8(void);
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
    {"Sanity", fn_801EB0E8},
};

s32 gSkyModel = -1;  // psky.mod
s32 gLightningModel = -1;  // litening.mod

ModuleTag lbl_8055EB88;
u32 lbl_8055EB90 = ARGB(0xFF, 0xFF, 0, 0);
extern const f32 lbl_8055EB94 = DegToRad(45.0f);
f32 lbl_8055EB98[2];   // display list fog/lod parameters
GrafRes* gGrafResource;
f32 gParallaxScale;      // parallax scale

GModelHandler* gModelHandlers[24];

class GrafReleaser : public GrafVisitor {
public:
    void Visit(GModel* m, void* res, s32 handle);
};

extern "C" {

void fixup_display_list(GNode* n, u32 base);
void FixupGrafPointer(void* p, u32 base);
void FixupGrafModelPointer(void* p, u32 base);
void init_display_list(GNode* n);
void fn_801EB96C(GModelHandler** slot, GModelHandler* (*create)(void));
void DestroyGModelHandler(GModelHandler** slot);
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

void TraverseGrafTree(GNode* root, GrafVisitor* v) {
    GNode* n = root;
    while (n) {
        if (n->type & 0x100) {
            fn_801EAFD4(n);
            TraverseGrafTree(n->sub.child, v);
        } else {
            switch (n->type) {
            case 0:
                for (int i = 0; i < n->group.count; i++) {
                    TraverseGrafTree(n->group.kids[i].node, v);
                }
                break;
            case 4:
                if (n->model) {
                    v->Visit(n->model, n->model->res, n->model->handle);
                }
                break;
            }
        }
        n = n->next;
    }
}

GModelHandler* fn_801EB0E8(void) { return 0; }

int ValidateDisplayType(int type) { return type >= 0 && type < 24; }

GModelHandler* GetModelHandler(GModel* m) { return gModelHandlers[m->type]; }

void fn_801EB128(void) {
    lbl_8055EB98[0] = 1.0f;
    lbl_8055EB98[1] = 1.0f;
}

void FixupModelResources(GModel* m) {
    SwapWordV(&m->handle);
    SwapWordV(&m->res);
    SwapWordV(&m->unkC);
    m->res = (u8*)m + (u32)m->res;
    mrModelFixup(m->res, "simple_model");
    if (m->kind == 1) {
        SwapWordV(&m->type);
        SwapWordV(&m->unk14);
        SwapWordV(&m->unk18);
        SwapWordV(&m->unk1C);
        for (int i = 0; i < 3; ++i) {
            SwapWordV((u8*)m + 32 + 4 * i);
        }
    }
}

void fixup_display_list(GNode* root, u32 base) {
    GNode* n = root;
    while (n) {
        SwapWordV(&n->type);
        FixupGrafPointer(&n->next, base);
        switch (n->type) {
        case 0:
            SwapWordV(&n->group.a);
            SwapWordV(&n->group.b);
            SwapWordV(&n->group.c);
            SwapWordV(&n->group.count);
            for (int i = 0; i < n->group.count; i++) {
                SwapWordV(&n->group.kids[i].key);
                FixupGrafPointer(&n->group.kids[i].node, base);
                fixup_display_list(n->group.kids[i].node, base);
            }
            break;
        case 0x101:
            SwapWordV(&n->sub.a);
            FixupGrafPointer(&n->sub.child, base);
            fixup_display_list(n->sub.child, base);
            break;
        case 0x102:
        case 0x103:
            SwapWordV(&n->sub.a);
            SwapWordV(&n->sub.b);
            SwapWordV(&n->sub.c);
            SwapWordV(&n->sub.d);
            FixupGrafPointer(&n->sub.child, base);
            fixup_display_list(n->sub.child, base);
            if (n->type == 0x103) {
                SwapWordV(&n->sub.e);
            }
            break;
        case 4: {
            FixupGrafModelPointer(&n->model, base);
            SwapWordV(&n->model->kind);
            FixupModelResources(n->model);
            if (*(s32*)n->model->res <= 0) {
                n->model = 0;
            }
            GModel* m = n->model;
            if (m && m->kind == 1) {
                if (ValidateDisplayType(m->type)) {
                    GetModelHandler(m)->Fixup(m);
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
    SwapWordV(p);
    if (*(u32*)p) {
        *(u32*)p += base;
    }
}

void FixupGrafModelPointer(void* p, u32 base) {
    SwapWordV(p);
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
            GModel* m = n->model;
            if (m) {
                m->handle = GetOrCreateModelInstance("graf", m->res, 0, 0);
                BuildModelDisplayLists(m->res);
                if (m->kind == 1) {
                    GetModelHandler(m)->Init(m);
                    GetModelHandler(m)->Attach(m, gGrafResource->list0, m->unk1C, gGrafResource->list1, m->unk18);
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

void TrackMod::Link(int a, void* b, int c, void* d, int e) { ((GModelHandler*)this)->vf28(b, (void*)a); }

void TrackMod::Add(void* scene, const TObj* o, s32 id) {}

void TrackMod::Init(TObj* o) {}

extern "C" {

void ReleaseGrafModels(GNode* root) {
    GrafReleaser v;
    TraverseGrafTree(root, &v);
}

void CreateGrafModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        fn_801EB96C(&gModelHandlers[i], gTrackModifierFactories[i].create);
    }
}

void DeleteGrafModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        DestroyGModelHandler(&gModelHandlers[i]);
    }
}

void StartAllSprites(void) {
    for (u32 i = 0; i < 24; i++) {
        gModelHandlers[i]->Start();
    }
}

}  // extern "C"

void TrackMod::Apply(void) {}

extern "C" {

void fn_801EB96C(GModelHandler** slot, GModelHandler* (*create)(void)) { *slot = create(); }

void DestroyGModelHandler(GModelHandler** slot) {
    if (*slot) {
        delete *slot;
    }
    *slot = 0;
}

int LoadGrafResource(const char* name) {
    u8 swapped;
    u8 first;
    u32 size;
    u32 ver;
    gGrafResource = (GrafRes*)ResourceGet(name, 'GRAF', &ver, &size, &first, &swapped);
    if (gGrafResource) {
        if (ver == 0x15) {
            fn_801EB128();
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
            StartAllSprites();
        } else {
            GamePanic("bad graf version %d", ver, 0x15);
        }
    } else {
        InitGroundVis();
    }
    gParallaxScale = 0.5f;
    const char* sky = "psky.mod";
    if (ResourceExists(sky)) {
        f32* p;
        s32 m = gSkyModel = mrModelLoad(sky, 0, 0);
        p = 0;
        if (FindJointMatrixByName(m, "parallax_scale", &p)) {
            gParallaxScale = *p;
        }
    } else {
        gSkyModel = -1;
    }
    gLightningModel = mrModelLoad("litening.mod", 0, 0);
    return gGrafResource != 0;
}

void FixupGrafListPointer(u32* p, u32 base) {
    SwapWordV(p);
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

void fn_801EBC2C(void) {
    if (gGrafResource) {
        SortAndInitializeRenderBatches(gGrafResource->list0);
        SortAndInitializeRenderBatches(gGrafResource->list1);
    } else {
        fn_802AEA44();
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

void TrackMod::Unk1C(void) {}

extern "C" {

void ReflectWaterForView(int view) {
    if (GetViewCount() > 1) {
        ReflectWaterCamera(GetViewCamera(view), GetViewFov(view));
    }
}

void fn_801EBD70(void) {
    if (!gGrafResource) {
        BuildGroundForCurrentView();
        if (GetViewCount() == 1) {
            ReflectWaterCamera(GetViewCamera(-1), GetViewFov(-1));
        }
    }
}

void DrawTrackGraf(void) {
    if (gGrafResource) {
        PlainValMatrix f;
        BeginModelQueue();
        DrawTerChunks();
        CalculateBillboardFrame(&f);
        fn_802C7730(&f);
        int alt = fn_801EA470();
        CalcMList(alt ? gGrafResource->list1 : gGrafResource->list0, 0, 0, 0, lbl_8055EB98[0], lbl_8055EB98[1]);
        FlushRenderQueue(0);
        DrawModelPriority(1);
        if (!alt) {
            PushCameraDepthScale(1.1f);
            FlushRenderQueue(1);
            DrawModelPriority(2);
            DrawModelPriority(3);
            fn_80287A34(0);
            RestoreCameraProjection();
            FlushRenderQueue(2);
            fn_802879E4(0);
            DrawModelPriority(4);
        }
        DrawStaticObList();
        fn_802C7730(&f);
        FlushRenderQueue(3);
        DrawAllTexPriorities();
        if (!alt) {
            DrawShadowVolumePass(0);
            DrawManualFabric();
            FlushRenderQueue(4);
        }
        fn_802C7AD4();
        ClearDrawnMList();
    } else {
        DrawGround();
    }
}

void fn_801EBEF4(f32 v) { lbl_8055EB98[0] = v * v; }


void DrawSkyAndLightning(void) {
    if (gGrafResource) {
        gModelHandlers[3]->Draw(0);
        if (gSkyModel != -1) {
            PlainValMatrix cam;
            GetRenderCamera(&cam);
            f32 s = 1.0f - gParallaxScale;
            cam.origin.x *= s;
            cam.origin.y *= s;
            cam.origin.z *= s;
            cam.basis.x.x = 1.0f;
            cam.basis.x.y = 0.0f;
            cam.basis.x.z = 0.0f;
            cam.basis.y.x = 0.0f;
            cam.basis.y.y = 1.0f;
            cam.basis.y.z = 0.0f;
            cam.basis.z.x = 0.0f;
            cam.basis.z.y = 0.0f;
            cam.basis.z.z = 1.0f;
            DrawWholeModel(gSkyModel, &cam);
        }
        gModelHandlers[6]->Draw(0);
        WView* o = &GetWorld()->views[GetCurrentViewIndex()];
        if (!(FAbs(o->lightning) <= __float_epsilon[0])) {
            int a = (int)(255.0f * o->lightning);
            a = a > 0 ? a : 0;
            int c = 0xFF;
            if (a < 0xFF) {
                c = a;
            }
            HandleFullscreenUnsupported(ARGB(0xFF, c, c, c));
            PlainValMatrix* cf = GetCameraMatrix();
            PlainValMatrix m;
            m.origin.x = cf->origin.x;
            m.origin.y = cf->origin.y;
            m.origin.z = cf->origin.z;
            f32 ang = o->ang;
            f32 co = cos(ang);
            f32 si = sin(ang);
            m.basis.x.x = co;
            m.basis.x.y = 0.0f;
            m.basis.x.z = -si;
            m.basis.y.x = 0.0f;
            m.basis.y.y = 1.0f;
            m.basis.y.z = 0.0f;
            m.basis.z.x = si;
            m.basis.z.y = 0.0f;
            m.basis.z.z = co;
            f32 k = 2.0f * o->lightning;
            SetDrawAlpha(1.0f < k ? 1.0f : k);
            DrawWholeModel(gLightningModel, &m);
            ResetTevAlpha();
        }
    } else {
        fn_802B05D8();
    }
}

f32 GetSkyParallaxScale(void) { return gParallaxScale; }

void fn_801EC11C(void) {
    if (!gGrafResource) {
        fn_802AEAA8();
    }
}

}  // extern "C"

void GrafReleaser::Visit(GModel* m, void* res, s32 handle) {
    if (m->handle != -1) {
        fn_802C6FB4(res);
        ReleaseModel(m->handle);
    }
    if (m->kind == 1) {
        GetModelHandler(m)->Release(m);
    }
}

void TrackMod::Unk14(void) {}

