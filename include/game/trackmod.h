#ifndef GAME_TRACKMOD_H
#define GAME_TRACKMOD_H

#include "game/common.h"
#include "game/tobj.h"

#include "game/model.h"

// The track-model handler base (trackmod.cpp), shared by trackmod, drone and fabric, which each had their own copy.
// Every slot is inline or pure (no key function): trackmod emits the table the linker keeps, and fabric and drone
// keep their dead weak copies as zero blocks (FACTS 2026-11-17 08:29; WEAK-TABLE-FIRST-DEFINITION-WINS). graf calls them all, so the kept copies
// of the default slots are graf's.
// Slot names are guesses.
struct TNode;
class MList;  // mlist.cpp: the batched render list

class TrackMod {
public:
    virtual ~TrackMod(void) {}
    virtual void Swap(TObj* o) {}                                  // 0xC
    virtual void Init(TObj* o) {}                                  // 0x10
    virtual void Release(TObj* o) {}                               // 0x14
    virtual void Apply(void) {}                                    // 0x18
    virtual void Update(void) {}                                   // 0x1C
    virtual void Draw(TObj* list) = 0;                             // 0x20
    virtual void DrawTree(TNode* tree) {}                          // 0x24
    virtual void Add(MList* scene, const TObj* o, s32 id) {}        // 0x28
    virtual void Link(TObj* o, MList* list0, s32 piece0, MList* list1, s32 piece1) {  // 0x2C
        Add(list0, o, piece0);
    }

protected:
    static void DrawModels(TObj* list) {
        for (; list; list = list->next) {
            mrModelDraw(list->model);
        }
    }
};

extern "C" {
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
}

#endif
