// At startup the game reads its build date and version but neither displays nor saves that text.
// The game also collects tags for parts of the program, putting each new tag at the front of a list.
// Nothing uses the list after startup.
// Talks to: kernel, log, moduletag, world, app.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/version.h"

ModuleTag* gModuleTags;

char gBuildString[] = "Oct 10 2006 02:53:03 N-DBG RVL22-NTSC CW-0x4200 RLS dave_b ";

// Returns the fixed build description. The game discards the text at startup without creating a log file.
const char* GetBuildString(void) {
    return gBuildString;
}

// Writes the digit '1' in the first byte of the new tag and puts the tag first in the list.
void RegisterModuleTag(ModuleTag* tag) {
    memset(tag, '1', 1);
    tag->next = gModuleTags;
    gModuleTags = tag;
}

// Runs but does nothing: race setup and cleanup both reach this empty step.
extern "C" void fn_8000D878(void) {}
