// Returns 12000. HybridDriver multiplies it by 0.001 to get t, then stores t and MaxF(0.5f, t - 5.0f).
// Neither global is read.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sndrate.h"


// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {

// Returns 12000 milliseconds. Driver setup derives 12 and 7 seconds from it, but neither value is read.
s32 fn_801293A4(void) { return 12000; }

}  // extern "C"
