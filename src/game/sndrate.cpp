// Sound sample rate accessor (returns 12000). Called by: playcar. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sndrate.h"


// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {

s32 fn_801293A4(void) { return 12000; }

}  // extern "C"
