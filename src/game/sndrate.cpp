// One function that returns 12000. Its only caller scales it by 0.001 and stores the result where nothing reads it, so
// what the number measures is not shown; the file's name is a guess. Called by: playcar.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sndrate.h"


// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {

s32 fn_801293A4(void) { return 12000; }

}  // extern "C"
