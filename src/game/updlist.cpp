// Updatable registry (0x801D0CF0-0x801D0FA4): objects register themselves in a fixed list and get their
// per-frame hooks called in registration order. Names are guesses.
// RegisterUpdatable / UpdateUpdatables; phystask runs them. Users include carelem, crashmode, drawlist
// and pathman.
#include "game/common.h"
#include "game/updlist.h"
#include "game/moduletag.h"

#include "game/updatable.h"

static Updatable* gUpdateList[16];
s32 gUpdateListCount;

extern "C" {

void ClearUpdateList(void) { gUpdateListCount = 0; }

void DeleteAllUpdatables(void) {
    for (int i = gUpdateListCount - 1; i >= 0; i--) {
        delete gUpdateList[i];
    }
    gUpdateListCount = 0;
}


}  // extern "C"

Updatable::~Updatable(void) { DecrementUpdatableCount(); }

extern "C" {

void RegisterUpdatable(Updatable* updatable) { gUpdateList[gUpdateListCount++] = updatable; }

void DecrementUpdatableCount(void) { gUpdateListCount--; }

void InitUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->Init();
    }
}

void EndUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->End();
    }
}

void ResetUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->Reset();
    }
}

void UpdateUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->Update();
    }
}

}  // extern "C"
