// Updatable registry (0x801D0CF0-0x801D0FA4): objects register themselves in a fixed list and get their
// per-frame hooks called in registration order. Names are guesses.
#include "game/common.h"

#include "game/updatable.h"

static Updatable* lbl_80438818[16];
ModuleTag lbl_8055E8E0;
s32 lbl_8055E8E8;

extern "C" {

void ClearUpdateList(void) { lbl_8055E8E8 = 0; }

void DeleteAllUpdatables(void) {
    for (int i = lbl_8055E8E8 - 1; i >= 0; i--) {
        delete lbl_80438818[i];
    }
    lbl_8055E8E8 = 0;
}

void DecrementUpdatableCount(void);

}  // extern "C"

Updatable::~Updatable(void) { DecrementUpdatableCount(); }

extern "C" {

void RegisterUpdatable(Updatable* u) { lbl_80438818[lbl_8055E8E8++] = u; }

void DecrementUpdatableCount(void) { lbl_8055E8E8--; }

void fn_801D0E0C(void) {
    for (int i = 0; i < lbl_8055E8E8; i++) {
        lbl_80438818[i]->vf0C();
    }
}

void fn_801D0E70(void) {
    for (int i = 0; i < lbl_8055E8E8; i++) {
        lbl_80438818[i]->vf18();
    }
}

void fn_801D0ED4(void) {
    for (int i = 0; i < lbl_8055E8E8; i++) {
        lbl_80438818[i]->vf10();
    }
}

void fn_801D0F38(void) {
    for (int i = 0; i < lbl_8055E8E8; i++) {
        lbl_80438818[i]->vf14();
    }
}

}  // extern "C"
