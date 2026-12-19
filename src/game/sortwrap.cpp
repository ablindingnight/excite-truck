// A one-function unit (0x80265DCC-0x80265DD8): forwards to qsort. Names are guesses.
// The function is SortArray. Called from: aiobst, multievt, unlocks, xlobj.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));


extern "C" void SortArray(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*)) {
    qsort(base, n, size, cmp);
}
