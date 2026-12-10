// AI hooks (0x8013A1E8-0x8013A264): empty per-race and per-car callbacks the AI driver calls into.
// Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"


extern "C" {

void fn_8013A1E8(int n) {}

void fn_8013A1EC(void) {}

void fn_8013A1F0(void) {}

void AiStubModeDraw(void) {}

int AiStubModeKey(int) { return 0; }

void fn_8013A200(s32 idx) {}

void fn_8013A204(s32 idx) {}

void fn_8013A208(void) {}

}  // extern "C"
