// ParseOptions in cmdline.cpp passes the argument of the -wmapgen switch to SetWMapGen.
// A stripped unit: 1 empty function and its statics. Called by: cmdline.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub14.h"


// Unused at startup with the empty command line. The -wmapgen handler would ignore its argument.
void SetWMapGen(const char*) {}
