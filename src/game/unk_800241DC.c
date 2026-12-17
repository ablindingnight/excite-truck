// Code 0x800241DC-0x800242CC, imported from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_800241DC_.c). Unit name is provisional.
#include <types.h>

// A binary search (bsearch-shaped: key, base, count, element size, compare), library-style code: built with the
// runtime flags and exceptions on (-Cpp_exceptions on), since the original object has an exception table entry
// (extab 8 + extabindex 12 bytes). compare(key, element) < 0 searches below, > 0 above; element 0 is tried first.
void* search_sorted_array(const void* key, const void* base, u32 count, u32 size,
                          int (*compare)(const void*, const void*)) {
    const void* candidate;
    u32 low;
    u32 high;
    u32 mid;
    int result;
    if (key == 0 || base == 0 || count == 0 || size == 0 || compare == 0)
        return 0;
    result = compare(key, base);
    if (result == 0)
        return (void*)base;
    if (result < 0)
        return 0;
    high = count - 1;
    low = 1;
    while (low <= high) {
        mid = (low + high) >> 1;
        candidate = (const u8*)base + size * mid;
        result = compare(key, candidate);
        if (result == 0)
            return (void*)candidate;
        if (result < 0)
            high = mid - 1;
        else
            low = mid + 1;
    }
    return 0;
}
