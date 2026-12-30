#ifndef GAME_TRACKMOD_H
#define GAME_TRACKMOD_H
// TrackMod supplies handlers for special course models. The display graph calls
// Init and Link for kind 1 models and calls Apply on all 24 handlers at startup.

#include "game/common.h"
#include "game/tobj.h"

#include "game/model.h"

// The track-object handler base (TrackMod; trackmod.cpp, derived also by drone and fabric). graf.cpp
// makes and calls the handlers only when a track.grf loads, and no .grf ships, so none runs in the
// retail game. CalculateBillboardFrame and NormalizeVec3, declared here, are live.
struct TNode;
class MList;  // mlist.cpp: the batched render list

// Track renderer interface for gModelHandlers. Object type selects the handler
// for byte swapping and scene linking.
class TrackMod {
public:
    // Unused track handler teardown. Leaves deletion and clearing of the handler slot to the graph manager.
    virtual ~TrackMod(void) {}
    // Leaves the model's handler data in place during byte swapping. No track graph ships to invoke this hook.
    virtual void Swap(TObj* o) {}                                  // 0xC
    // Unused graph hook. Does no handler setup between building a model's display lists and linking it.
    virtual void Init(TObj* o) {}                                  // 0x10
    // Unused without a track graph. Does no handler cleanup for kind 1, even when the visitor has no model to release.
    virtual void Release(TObj* o) {}                               // 0x14
    // Adds no startup work after linking the graph's models. The shipped tracks skip the entire handler loop.
    virtual void Apply(void) {}                                    // 0x18
    // Leaves handler state unchanged on a graph update. The missing graph keeps the per-frame loop inactive.
    virtual void Update(void) {}                                   // 0x1C
    // graf calls Draw only on Sky (handler 3) and Sun (handler 6), with a null list; nothing calls DrawTree.
    virtual void Draw(TObj* list) = 0;                             // 0x20
    // Unused tree draw hook. The graph renderer calls Draw for the sky and sun instead.
    virtual void DrawTree(TNode* tree) {}                          // 0x24
    // Adds no scene instance for the first piece passed by the default Link. No shipped graph calls it.
    virtual void Add(MList* scene, const TObj* o, s32 id) {}        // 0x28
    // Default: adds o to list0 as piece0 and ignores list1 and piece1. Only the unused track.grf setup links.
    virtual void Link(TObj* o, MList* list0, s32 piece0, MList* list1, s32 piece1) {  // 0x2C
        Add(list0, o, piece0);
    }

protected:
    // Follows next from the head and passes each object's model to mrModelDraw in list order.
    static void DrawModels(TObj* list) {
        for (; list; list = list->next) {
            mrModelDraw(list->model);
        }
    }
};

void CalculateBillboardFrame(ValMatrix* billboard_frame);
TrackMod* CreateGenericTrackModifier(void);
TrackMod* CreatePointFacingHandler(void);
TrackMod* CreateAxisFacingTrackModifier(void);
TrackMod* CreateSkyTrackModifier(void);
TrackMod* CreateSunTMH(void);
TrackMod* CreateAmbientColorModifier(void);
TrackMod* CreateShadowColorTrackModifier(void);
TrackMod* CreateSunIntensityHandler(void);
TrackMod* CreateFogColorHandler(void);
TrackMod* CreateRotatorTrackModifier(void);
TrackMod* CreateMultiFacingTrackModifier(void);
TrackMod* CreateOptTerrain(void);
TrackMod* CreateXfaderTrackModifier(void);
TrackMod* CreateFlareSource(void);
TrackMod* CreateWaterTrackModifier(void);
TrackMod* CreatePinkTriangleManager(void);
TrackMod* CreateFacingTestTrackModifier(void);
TrackMod* CreateScrollingTrackModifier(void);
void NormalizeVec3(ValVec3* v);

#endif
