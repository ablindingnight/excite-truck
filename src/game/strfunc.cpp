// Builds truck and track file names and formats statistics such as air spin angles.
// The game writes the formatted text first, then stops if the text and its final zero need more space than allowed.
// Truck effects use a separate copy that keeps up to 63 bytes and replaces spaces with underscores.
// If the truck has an efx.val file and the game finds the "left taillight" joint on the truck model,
// the game looks for "left_taillight" in that file.
// Talks to: raceload, stats, efxman, log and other text users.
#include <stdio.h>
#include "game/common.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include <stdarg.h>



// Checks the length after writing. If the text fits, also puts a zero in the last available byte.
void SafeSprintf(char* buf, int size, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsprintf(buf, fmt, args);
    if (n >= size) {
        GamePanic("strfunc: buffer overflow (%d > %d)", n + 1, size);
    }
    buf[size - 1] = 0;
}

// Copies spaces as underscores and leaves room for a final zero, dropping the end of a long name.
void CopyWithUnderscores(char* dst, int size, const char* src) {
    int i;
    for (i = 0; i < size && src[i]; i++) {
        dst[i] = src[i] == ' ' ? '_' : src[i];
    }
    dst[size - 1 < i ? size - 1 : i] = 0;
}
