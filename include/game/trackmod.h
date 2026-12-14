#ifndef GAME_TRACKMOD_H
#define GAME_TRACKMOD_H

#include "game/common.h"
#include "game/tobj.h"

extern "C" void mrModelDraw(void* model);

// The track-model handler base (trackmod.cpp), shared by trackmod, drone and fabric, which each had their own copy.
// Every slot is inline or pure (no key function): trackmod emits the table the linker keeps, and fabric and drone
// keep their dead weak copies as zero blocks (FACTS 2026-11-17 08:29; WEAK-TABLE-FIRST-DEFINITION-WINS). graf.cpp's retail copies of the default slots sit
// among graf's own functions, so graf keeps a declaration without virtuals that defines them in place.
// Slot names are guesses.
struct TNode;

class TrackMod {
public:
    virtual ~TrackMod(void) {}
    virtual void Swap(TObj* o) {}                                  // 0xC
    virtual void Init(TObj* o) {}                                  // 0x10
    virtual void Unk14(void) {}                                    // 0x14
    virtual void Apply(void) {}                                    // 0x18
    virtual void Unk1C(void) {}                                    // 0x1C
    virtual void Draw(TObj* list) = 0;                             // 0x20
    virtual void DrawTree(TNode* tree) {}                          // 0x24
    virtual void Add(void* scene, const TObj* o, s32 id) {}        // 0x28
    virtual void Link(int a, void* b, int c, void* d, int e) {     // 0x2C
        Add(b, (const TObj*)a, c);
    }

protected:
    static void DrawModels(TObj* list) {
        for (; list; list = list->next) {
            mrModelDraw(list->model);
        }
    }
};

#endif
