// Drawable registry: Updatables that also draw; they register in a second list and get their draw
// hooks called in order (or reverse order). Called by: carbody, carelem, cargear, phystask.
#include "game/carelem.h"
#include "game/common.h"
#include "game/updlist.h"
#include "game/moduletag.h"
#include "game/drawlist.h"

#include "game/updatable.h"

class Drawable;

static Drawable* gDrawList[16];
s32 gCarElemCount;
s32 gDrawListCount;

#include "game/drawable.h"

// Appends a car notification receiver to the 16-slot list without a capacity check. Initialization visits it in order.
Drawable::Drawable(void) { gDrawList[gDrawListCount++] = this; }

// Pops and clears the last registration without searching for this object. Destruction must follow reverse order.
Drawable::~Drawable(void) { gDrawList[--gDrawListCount] = 0; }

// Sends the new car's index to each drawable in forward list order.
void NotifyCarInit(s32 car) {
    for (int i = 0; i < gDrawListCount; i++) {
        gDrawList[i]->OnCarInit(car);
    }
}

// Sends the destroyed car's index to each drawable in reverse list order.
void NotifyCarDestroyed(s32 car) {
    for (int i = gDrawListCount - 1; i >= 0; i--) {
        gDrawList[i]->OnCarDestroyed(car);
    }
}
