// Sorts lists in place using the order each part of the game requests.
// For example, the unlock schedule puts lower point requirements first and keeps tied entries in the order read.
// Talks to: aiobst, multievt, unlocks, xlobj.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sortwrap.h"
#include <stdlib.h>


// Sorts the array in place with qsort using the supplied element size and comparator.
void SortArray(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*)) {
    qsort(base, n, size, cmp);
}
