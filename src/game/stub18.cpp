// AppInit in app.cpp calls OnAppInit during startup and OnAppMemCardCallbacksSet after installing the card callbacks.
// AppShutdown calls OnAppShutdown between road sound and unlocks shutdown.
// A stripped unit: 3 empty functions and its statics.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/blendpair.h"
#include "game/halfblack.h"

#include "game/unkstatics16.h"
#include "game/stub18.h"


// Does nothing between unlock initialization and road sound startup.
void OnAppInit(void) {}

// Leaves the newly installed memory card callbacks unchanged.
void OnAppMemCardCallbacksSet(void) {}

// Unused because the front end loops. Would do nothing between road sound and unlock shutdown.
void OnAppShutdown(void) {}
