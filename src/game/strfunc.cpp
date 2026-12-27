// String helpers ("strfunc:" in its message): a sprintf wrapper that panics on
// overflow after formatting, and a bounded copy that turns spaces into underscores.
// Main functions: SafeSprintf, CopyWithUnderscores. Used to build file and resource names.
#include <stdio.h>
#include "game/common.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include <stdarg.h>



// Formats with vsprintf, then panics if the length is at least size.
// On success it also writes a zero at buf[size - 1].
void SafeSprintf(char* buf, int size, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsprintf(buf, fmt, args);
    if (n >= size) {
        GamePanic("strfunc: buffer overflow (%d > %d)", n + 1, size);
    }
    buf[size - 1] = 0;
}

// Copies spaces as underscores. With positive size, terminates at the end of the copy or the last byte if full.
void CopyWithUnderscores(char* dst, int size, const char* src) {
    int i;
    for (i = 0; i < size && src[i]; i++) {
        dst[i] = src[i] == ' ' ? '_' : src[i];
    }
    dst[size - 1 < i ? size - 1 : i] = 0;
}
