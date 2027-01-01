// Sets up each truck's engine before its gearbox. The engine supplies the torque curve and redline
// that the gearbox needs to work out when to shift.
// Race setup lists the engine and gearbox managers in that order. Restarting the race or watching
// a replay keeps the list. Removing a truck notifies the gearbox first, then the engine.
// Neither takes any action on removal. Race cleanup takes both off the list, gearbox first.
// Talks to: carbody, carelem, cargear, phystask, updlist.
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

// Adds the engine or gearbox manager to the end of the list without checking the limit of 16 entries.
Drawable::Drawable(void) { gDrawList[gDrawListCount++] = this; }

// Clears the last entry without searching. Race cleanup removes entries in reverse order.
Drawable::~Drawable(void) { gDrawList[--gDrawListCount] = 0; }

// Passes the new truck's number to the engine first, then the gearbox.
void NotifyCarInit(s32 car) {
    for (int i = 0; i < gDrawListCount; i++) {
        gDrawList[i]->OnCarInit(car);
    }
}

// Runs but does nothing: the gearbox and engine both ignore the departing truck's number.
void NotifyCarDestroyed(s32 car) {
    for (int i = gDrawListCount - 1; i >= 0; i--) {
        gDrawList[i]->OnCarDestroyed(car);
    }
}
