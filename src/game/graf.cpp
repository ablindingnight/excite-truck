// World display graph: the "GRAF" resource (version 0x15) of group, model and
// special nodes with two display lists, fixed up and endian-swapped on load, the per-type model
// handlers ("Simple Model", "Sky", ...) created from a factory table, the parallax sky model and the
// lightning flash overlay.
// Talks to: model, mlist, mrender, groundvis, res, efxman, world.
#include "game/shadowvol.h"
#include "game/camproj.h"
#include "game/graf.h"
#include "game/water.h"
#include "game/common.h"
#include "game/mlist.h"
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
#include "game/groundvis.h"
#include "game/efxman.h"
#include "game/trackobj.h"
#include "game/vec3_inl.h"
#include "game/fabric.h"

class MList;  // mlist.cpp: the batched render lists

struct GKid {
    // Byte-swapped, never read. The disc has no track.grf, so no node of this tree loads.
    s32 key;            // offset 0x0
    struct GNode* node; // offset 0x4
};

struct GNode {
    // Unused: 0 group, 0x101 to 0x103 one child (sub), 4 model.
    s32 type;     // offset 0x0
    GNode* next;  // offset 0x4
    union {
        struct {
            // Unused: a, b and c are byte-swapped and never read.
            s32 a;      // offset 0x8
            s32 b;      // offset 0xC
            s32 c;      // offset 0x10
            s32 count;  // offset 0x14
            GKid kids[1]; // offset 0x18
        } group;
        struct {
            GNode* child; // offset 0x8
            // Unused: GetGrafSubNodeParam returns it for type 0x101; its callers drop the result.
            s32 a;        // offset 0xC
            // Unused: b, c and d are byte-swapped and never read.
            s32 b;        // offset 0x10
            s32 c;        // offset 0x14
            s32 d;        // offset 0x18
            // Unused: only in 0x103 nodes; GetGrafSubNodeParam returns it, and its callers drop the result.
            s32 e;        // offset 0x1C
        } sub;
        TObj* model;    // offset 0x8
    };
};

// Unused: list0 and list1 are the track.grf's lists; DrawTrackGraf draws list0, or list1 when IsFixedNearFar.
struct GrafRes {
    GNode* root;  // offset 0x0
    MList* list0;  // offset 0x4
    MList* list1;  // offset 0x8
};

class GrafVisitor {
public:
    virtual void Visit(TObj* m, ModelInfo* info, s32 model) = 0;  // 0x8
};

#include "game/trackmod.h"
#include "game/terchunk.h"

struct GrafFactory {
    // Never read.
    const char* name;
    // Unused: makes handler i for a track.grf (none ships); only the first 24 entries would be used.
    TrackMod* (*create)(void);
};




TrackMod* CreateLinearPathTMH(void);
TrackMod* CreateLinearDroneTMH(void);
TrackMod* CreateHermitePathTMH(void);
TrackMod* CreateHermiteDroneTMH(void);
TrackMod* CreateFabricTMH(void);
TrackMod* CreateSanityTMH(void);

// By TObj::type. Only the first 24 are ever made (gModelHandlers); "Sanity" is in the table but out of reach.
// "Animation" and "Unknown" share a factory whose handler draws nothing; a type out of range becomes "Unknown" (8).
// The names are never read; graf makes the handlers by index.
const GrafFactory gTrackModifierFactories[25] = {
    {"Simple Model", CreateGenericTrackModifier},
    {"Point-Facing", CreatePointFacingHandler},
    {"Axis-Facing", CreateAxisFacingTrackModifier},
    {"Sky", CreateSkyTrackModifier},
    {"Multi-Facing", CreateMultiFacingTrackModifier},
    {"Rotator", CreateRotatorTrackModifier},
    {"Sun", CreateSunTMH},
    {"Animation", CreatePinkTriangleManager},
    {"Unknown", CreatePinkTriangleManager},
    {"Ambient", CreateAmbientColorModifier},
    {"Shadow", CreateShadowColorTrackModifier},
    {"SunBright", CreateSunIntensityHandler},
    {"FogColor", CreateFogColorHandler},
    {"Optional Terrain", CreateOptTerrain},
    {"Linear Path", CreateLinearPathTMH},
    {"Linear Drone", CreateLinearDroneTMH},
    {"Cross Fader", CreateXfaderTrackModifier},
    {"Flare Source", CreateFlareSource},
    {"Water", CreateWaterTrackModifier},
    {"Hermite path", CreateHermitePathTMH},
    {"Hermite drone", CreateHermiteDroneTMH},
    {"Fabric", CreateFabricTMH},
    {"Facing Test", CreateFacingTestTrackModifier},
    {"Scrolling", CreateScrollingTrackModifier},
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

// Turns a file offset into a pointer: byte order first, then the base. Zero stays a null pointer.
template <class T>
// Swaps the byte order of the pointer and, when it is not null, adds the base address to it.
void FixupGrafPointer(T*& p, u32 base) {
    SwapWord(&p);
    if (p) {
        p = (T*)((u8*)p + base);
    }
}

void fixup_display_list(GNode* root, u32 base);
void init_display_list(GNode* root);
void CreateGrafModelHandler(TrackMod** slot, TrackMod* (*create)(void));
void DestroyGModelHandler(TrackMod** slot);

// For a node of type 0x103 the sub node's e; for 0x101 its a; otherwise 0.
s32 GetGrafSubNodeParam(GNode* n) {
    if (n->type == 0x103) {
        return n->sub.e;
    }
    if (n->type == 0x101) {
        return n->sub.a;
    }
    return 0;
}

// Walks the graf node tree from root (the next chain, sub nodes and group kids) and calls visitor->Visit for each
// model node that has a model.
void TraverseGrafTree(GNode* root, GrafVisitor* visitor) {
    GNode* n = root;
    while (n) {
        if (n->type & 0x100) {
            GetGrafSubNodeParam(n);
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

// Unused Sanity factory returns null. The handler loop stops before this final table entry.
TrackMod* CreateSanityTMH(void) { return 0; }

// Unused track.grf fixup would accept handler indices 0 through 23 before swapping a model.
int ValidateDisplayType(int type) { return type >= 0 && type < 24; }

// Unused track.grf path looks up a model's handler by type without a bounds check in this accessor.
TrackMod* GetModelHandler(TObj* m) { return gModelHandlers[m->type]; }

// Unused without track.grf. Sets both box culling parameters to 1.
void ResetGrafCullParameters(void) {
    gGrafBoxCullParams[0] = 1.0f;
    gGrafBoxCullParams[1] = 1.0f;
}

// Swaps the byte order of the object's fields, turns its info offset into a pointer and fixes up the model info
// ("simple_model"); for a kind 1 object also swaps its type, slot, pieces and position.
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
        SwapWords(&m->pos, 3);
    }
}

// Byte-swaps the graf node tree from root and makes its offsets pointers from base; models with no elements are
// dropped, and kind 1 ones of a known type are swapped by their handler.
void fixup_display_list(GNode* root, u32 base) {
    GNode* n = root;
    while (n) {
        SwapWord(&n->type);
        FixupGrafPointer(n->next, base);
        switch (n->type) {
        case 0:
            SwapWord(&n->group.a);
            SwapWord(&n->group.b);
            SwapWord(&n->group.c);
            SwapWord(&n->group.count);
            for (int i = 0; i < n->group.count; i++) {
                SwapWord(&n->group.kids[i].key);
                FixupGrafPointer(n->group.kids[i].node, base);
                fixup_display_list(n->group.kids[i].node, base);
            }
            break;
        case 0x101:
            SwapWord(&n->sub.a);
            FixupGrafPointer(n->sub.child, base);
            fixup_display_list(n->sub.child, base);
            break;
        case 0x102:
        case 0x103:
            SwapWord(&n->sub.a);
            SwapWord(&n->sub.b);
            SwapWord(&n->sub.c);
            SwapWord(&n->sub.d);
            FixupGrafPointer(n->sub.child, base);
            fixup_display_list(n->sub.child, base);
            if (n->type == 0x103) {
                SwapWord(&n->sub.e);
            }
            break;
        case 4: {
            FixupGrafPointer(n->model, base);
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


// Sets up the graf node tree from root: each model gets a "graf" model instance and display lists, a kind 1 one
// also its handler's Init and Link into list0 and list1.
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
            GetGrafSubNodeParam(n);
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


// Unused without track.grf. Traverses the tree to release model resources and run kind 1 release hooks.
void ReleaseGrafModels(GNode* root) {
    GrafReleaser releaser;
    TraverseGrafTree(root, &releaser);
}

// Makes each of the 24 model handlers with its track modifier factory.
void CreateGrafModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        CreateGrafModelHandler(&gModelHandlers[i], gTrackModifierFactories[i].create);
    }
}

// Destroys the 24 model handlers.
void DeleteGrafModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        DestroyGModelHandler(&gModelHandlers[i]);
    }
}

// Applies each of the 24 model handlers.
void StartModelHandlers(void) {
    for (u32 i = 0; i < 24; i++) {
        gModelHandlers[i]->Apply();
    }
}


// Unused without track.grf. Would store one factory result per slot for indices 0 to 23, excluding Sanity.
void CreateGrafModelHandler(TrackMod** slot, TrackMod* (*create)(void)) { *slot = create(); }

// Deletes the handler in the slot, if any, and clears the slot.
void DestroyGModelHandler(TrackMod** slot) {
    if (*slot) {
        delete *slot;
    }
    *slot = 0;
}

// Loads graf resource name with its nodes and model handlers (InitGroundVis when it is missing), then the sky and
// lightning models; returns whether the graf loaded.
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
                FixupGrafPointer(gGrafResource->root, (u32)gGrafResource);
                fixup_display_list(gGrafResource->root, (u32)gGrafResource);
                FixupGrafPointer(gGrafResource->list0, (u32)gGrafResource);
                FixupGrafPointer(gGrafResource->list1, (u32)gGrafResource);
                SwapAndRelocateMList(gGrafResource->list0, (u32)gGrafResource->list0);
                SwapAndRelocateMList(gGrafResource->list1, (u32)gGrafResource->list1);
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
        gSkyModel = mrModelLoad(sky, 0, 0);
        parallax_scale = 0;
        if (FindJointMatrixByName(gSkyModel, "parallax_scale", &parallax_scale)) {
            gParallaxScale = parallax_scale->rot.x.x;
        }
    } else {
        gSkyModel = -1;
    }
    gLightningModel = mrModelLoad("litening.mod", 0, 0);
    return gGrafResource != 0;
}

// Unloads the lightning and sky models and, with a graf resource, releases its models, handlers and the resource
// itself; without one it shuts the ground visibility down.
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

// With a graf resource, sorts and sets up the render batches of its two lists; otherwise prepares the ground scene.
void PrepareTrackRenderResources(void) {
    if (gGrafResource) {
        SortAndInitializeRenderBatches(gGrafResource->list0);
        SortAndInitializeRenderBatches(gGrafResource->list1);
    } else {
        PrepareGroundSceneResources();
    }
}

// Releases the graf resource's two lists.
void ClearGrafLists(void) {
    if (gGrafResource) {
        ReleaseMList(gGrafResource->list0);
        ReleaseMList(gGrafResource->list1);
    }
}

// Updates each of the 24 model handlers, when there is a graf resource.
void UpdateModelHandlers(void) {
    if (gGrafResource) {
        for (u32 i = 0; i < 24; i++) {
            gModelHandlers[i]->Update();
        }
    }
}


// With more than one view, sets up the water reflection for that view's camera and field of view.
void ReflectWaterForView(int view) {
    if (GetViewCount() > 1) {
        ReflectWaterCamera(GetViewCamera(view), GetViewFov(view));
    }
}

// Without a graf resource: builds the ground for the current view and, with one view, sets up the water reflection.
void PrepareGroundForView(void) {
    if (!gGrafResource) {
        BuildGroundForCurrentView();
        if (GetViewCount() == 1) {
            ReflectWaterCamera(GetViewCamera(-1), GetViewFov(-1));
        }
    }
}

// Draws the track: with a graf resource, its terrain chunks and MList through the render queues and model priorities;
// else the ground. With IsFixedNearFar it draws list1 instead of list0 and skips queues 1, 2 and 4 with model
// priorities 2-4, the ground markings, the track object effects, the shadow volumes and the manual fabric.
void DrawTrackGraf(void) {
    if (gGrafResource) {
        ValMatrix f;
        BeginModelQueue();
        DrawTerChunks();
        CalculateBillboardFrame(&f);
        mrSetBillboardBoneVectors(&f);
        int fixedNearFar = IsFixedNearFar();
        CalcMList(fixedNearFar ? gGrafResource->list1 : gGrafResource->list0, 0, 0, 0, gGrafBoxCullParams[0],
                  gGrafBoxCullParams[1]);
        FlushRenderQueue(0);
        DrawModelPriority(1);
        if (!fixedNearFar) {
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
        if (!fixedNearFar) {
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

// Stores 4 from the track loader's bias of 2. The culling pass that reads it needs the absent track.grf.
void SetGrafCullDistanceBias(f32 distance_bias) { gGrafBoxCullParams[0] = Sq(distance_bias); }


// With the graf resource: draws model handler 3, the sky model (when there is one) at the camera position scaled by 1
// - gParallaxScale (no rotation), handler 6, and, when the view has lightning, a gray full-screen flash of 255 *
// lightning and the lightning model turned by the view's angle at alpha min(1, 2 * lightning). Without the resource
// it draws the ground sky.
void DrawSkyAndLightning(void) {
    if (gGrafResource) {
        gModelHandlers[3]->Draw(0);
        if (gSkyModel != -1) {
            ValMatrix cam;
            GetRenderCamera(&cam);
            f32 s = 1.0f - gParallaxScale;
            ScaleVector(&cam.pos, cam.pos, s);
            cam.rot.Identity();
            DrawWholeModel(gSkyModel, &cam);
        }
        gModelHandlers[6]->Draw(0);
        CamView* view = &GetWorld()->views[GetCurrentViewIndex()];
        if (!(FAbs(view->lightning) <= FLT_EPSILON)) {
            int brightness = ClampByte(255.0f * view->lightning);
            mrFullscreenAdd(ARGB(0xFF, brightness, brightness, brightness));
            ValMatrix* camera_frame = GetCameraMatrix();
            ValMatrix m;
            m.pos = camera_frame->pos;
            m.rot.SetRotY(view->angle);
            f32 k = 2.0f * view->lightning;
            SetDrawAlpha(MinF(1.0f, k));
            DrawWholeModel(gLightningModel, &m);
            ResetTevAlpha();
        }
    } else {
        DrawGroundSky();
    }
}

// Returns the sky scale used to place the sun flare test along its direction. It stays at 0.5 without psky.mod.
f32 GetSkyParallaxScale(void) { return gParallaxScale; }

// Loads the ground trees when there is no graf resource.
void LoadTrackTrees(void) {
    if (!gGrafResource) {
        LoadGroundTrees();
    }
}

// Frees the model's primitives and the model, if it has one; for a kind 1 object also lets its model handler release
// it.
void GrafReleaser::Visit(TObj* m, ModelInfo* info, s32 model) {
    if (m->model != -1) {
        FreeModelPrims(info);
        ReleaseModel(m->model);
    }
    if (m->kind == 1) {
        GetModelHandler(m)->Release(m);
    }
}

