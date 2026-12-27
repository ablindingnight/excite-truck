#ifndef GAME_MODULETAG_H
#define GAME_MODULETAG_H
// Each source file that includes this header gets a private ModuleTag.
// Its constructor links the tag into the module list in version.cpp.
#include "game/common.h"

// Every unit that includes this gets its own tag.
static ModuleTag sModuleTag;

#endif
