// A stripped unit (0x80265D38-0x80265DCC): 21 empty virtual stubs and its statics. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

u32 lbl_8055F460 = ARGB(0x7F, 0, 0, 0);

// The StackAlloc overflow message (bonemgr's inline StackAlloc::Alloc prints it). Retail places it in this unit's
// .data, between credits and cammgr; ownership by this stripped unit is inferred from that position (unproven).
extern char lbl_80346798[] = "StackAlloc(%s:%d)::insufficient memory (max %dK)";

extern "C" {

void fn_80265D38(void*, s32) {}

void fn_80265D3C(void*) {}

void fn_80265D40(void*, s32) {}

void fn_80265D44(void*) {}

void fn_80265D48(void) {}

void fn_80265D4C(void) {}

void fn_80265D50(void) {}

void fn_80265D54(int) {}

int fn_80265D58(void) { return 0; }

void fn_80265D60(void) {}

int fn_80265D64(void) { return 0; }

int fn_80265D6C(void) { return 0; }

void fn_80265D74(void) {}

void fn_80265D78(void) {}

int fn_80265D7C(int) { return 0; }

void fn_80265D84(void) {}

void fn_80265D88(void) {}

void fn_80265D8C(void*) {}

void fn_80265D90(void) {}

void fn_80265D94(void) {}

int fn_80265D98(void) { return 0; }

}  // extern "C"
