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

// Empties the update list (count 0) without deleting; InitializeRacePhysics calls it.
void ClearUpdateList(void) { gUpdateListCount = 0; }

// Deletes updatables in reverse registration order and resets the list count to zero.
void DeleteAllUpdatables(void) {
    for (int i = gUpdateListCount - 1; i >= 0; i--) {
        delete gUpdateList[i];
    }
    gUpdateListCount = 0;
}

// Appends an updatable to gUpdateList, unchecked; every Updatable's constructor calls it.
void RegisterUpdatable(Updatable* updatable) { gUpdateList[gUpdateListCount++] = updatable; }

// Drops the list count by one without looking for the updatable; ~Updatable calls it.
void DecrementUpdatableCount(Updatable* updatable) { gUpdateListCount--; }

// Calls Init on the update list from index zero up, checking the current count each time.
void InitUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->Init();
    }
}

// Calls End in forward list order. Race cleanup deletes the entries separately in reverse order.
void EndUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->End();
    }
}

// Calls Reset on the registered entries in forward order without clearing the update list.
void ResetUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->Reset();
    }
}

// Calls Update in forward list order between the car body step and active object updates in UpdatePhobs.
void UpdateUpdatables(void) {
    for (int i = 0; i < gUpdateListCount; i++) {
        gUpdateList[i]->Update();
    }
}
