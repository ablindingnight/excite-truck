// A stripped unit (0x802789A8-0x80278A1C): 3 empty functions and its statics. Names are guesses.
#include "game/common.h"
#include "game/blendpair.h"

#include "game/unkstatics16.h"

ModuleTag lbl_8055F5D0;
static UnkStatic123 lbl_804A16D0;
static const u16 lbl_8055F5D8 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055F5DA = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055F5DC = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
static inline u32 Default7FValue(void) { return 0x7F000000u; }
const u32 lbl_8055F5E0 = Default7FValue();

extern "C" {

void fn_802789A8(void) {}

void fn_802789AC(void) {}

void fn_802789B0(void) {}

}  // extern "C"

// NonMatching: the sinit is one of the epilogue-scheduled kind.
