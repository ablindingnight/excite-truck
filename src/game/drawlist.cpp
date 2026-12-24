// Drawable registry: Updatables that also draw; they register in a second list and get their draw
// hooks called in order (or reverse order). Called by: carbody, carelem, cargear, phystask.
#include "game/carelem.h"
#include "game/common.h"
#include "game/updlist.h"
#include "game/moduletag.h"
#include "game/drawlist.h"

extern "C" {
}

#include "game/updatable.h"

class Drawable;

static Drawable* gDrawList[16];
s32 gCarElemCount;
s32 gDrawListCount;

#include "game/drawable.h"

Drawable::Drawable(void) { gDrawList[gDrawListCount++] = this; }

Drawable::~Drawable(void) { gDrawList[--gDrawListCount] = 0; }

extern "C" {

void NotifyCarInit(s32 car) {
    for (int i = 0; i < gDrawListCount; i++) {
        gDrawList[i]->OnCarInit(car);
    }
}

void NotifyCarDestroyed(s32 car) {
    for (int i = gDrawListCount - 1; i >= 0; i--) {
        gDrawList[i]->OnCarDestroyed(car);
    }
}

}  // extern "C"
