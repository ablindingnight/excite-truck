// Build stamp and the ModuleTag list.
// GetBuildString is called from log; RegisterModuleTag is how each unit adds itself to the list.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/version.h"

ModuleTag* gModuleTags;

char gBuildString[] = "Oct 10 2006 02:53:03 N-DBG RVL22-NTSC CW-0x4200 RLS dave_b ";

// Returns the stored build identification string for the startup log's silent debug print.
const char* GetBuildString(void) {
    return gBuildString;
}

// Sets the tag's first byte to the character '1' and prepends the tag to the module list.
void RegisterModuleTag(ModuleTag* tag) {
    memset(tag, '1', 1);
    tag->next = gModuleTags;
    gModuleTags = tag;
}

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" void fn_8000D878(void) {}
