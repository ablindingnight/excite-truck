// Updatable registry: objects register themselves in a fixed list and get their
// per-frame hooks called in registration order.
// RegisterUpdatable / UpdateUpdatables; phystask runs them. Users include carelem, crashmode, drawlist
// and pathman.
#include "game/common.h"
#include "game/updlist.h"
#include "game/moduletag.h"

#include "game/updatable.h"

static Updatable* gUpdateList[16];
s32 gUpdateListCount;

void ClearUpdateList(void) { gUpdateListCount = 0; }

// Deletes updatables in reverse registration order and resets the list count to zero.
void DeleteAllUpdatables(void) {
    for (int i = gUpdateListCount - 1; i >= 0; i--) {
        delete gUpdateList[i];
    }
    gUpdateListCount = 0;
}

void RegisterUpdatable(Updatable* updatable) { gUpdateList[gUpdateListCount++] = updatable; }

void DecrementUpdatableCount(Updatable* updatable) { gUpdateListCount--; }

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
