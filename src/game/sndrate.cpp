// Supplies a fixed number when the game sets up a player truck's driver. The game multiplies 12000 by
// 0.001 to get about 12, then subtracts 5 to get about 7. Neither stored result is ever read.
// Talks to: playcar.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sndrate.h"


// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {

// Always returns 12000. Driver setup sets a lower limit of 0.5 on the subtraction result, which already exceeds 0.5.
s32 fn_801293A4(void) { return 12000; }

}  // extern "C"
