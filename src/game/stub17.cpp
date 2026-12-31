// AppMain in app.cpp calls RunGxTest when OptGxTest selects the graphics test.
// A stripped unit: 1 empty function and its statics. Called by: app.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/stub17.h"



// Unused graphics test hook. Startup supplies no -gx_test option and the test body is empty.
void RunGxTest(void) {}
