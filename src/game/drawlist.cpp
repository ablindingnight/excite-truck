// Drawable registry (0x801D0FA4-0x801D1184): Updatables that also draw; they register in a second list
// and get their draw hooks called in order (or reverse order). Names are guesses.
#include "game/common.h"

extern "C" {
void RegisterUpdatable(class Updatable* u);  // register
void DecrementUpdatableCount(void);                // unregister
}

#include "game/updatable.h"

inline Updatable::~Updatable(void) { DecrementUpdatableCount(); }

class Drawable;

static Drawable* lbl_80438858[16];
ModuleTag lbl_8055E8F0;
s32 gCarElemCount;
s32 lbl_8055E8FC;

#include "game/drawable.h"

Drawable::Drawable(void) { lbl_80438858[lbl_8055E8FC++] = this; }

Drawable::~Drawable(void) { lbl_80438858[--lbl_8055E8FC] = 0; }

extern "C" {

void fn_801D108C(s32 a) {
    for (int i = 0; i < lbl_8055E8FC; i++) {
        lbl_80438858[i]->vf1C(a);
    }
}

void fn_801D1100(s32 a) {
    for (int i = lbl_8055E8FC - 1; i >= 0; i--) {
        lbl_80438858[i]->vf20(a);
    }
}

}  // extern "C"
