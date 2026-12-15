// Code 0x800241DC-0x800242CC, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_800241DC_.c), where its functions match exactly. Unit name is provisional.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.

// A binary search (bsearch-shaped: key, base, count, element size, compare), library-style code: built with the
// runtime flags and exceptions on (-Cpp_exceptions on), since the original object has an exception table entry
// (extab 8 + extabindex 12 bytes). compare(key, element) < 0 searches below, > 0 above; element 0 is tried first.
int search_sorted_array(int key, int base, unsigned int count, unsigned int size, int (*compare)(int, int *)) {
    int *candidate;
    unsigned int low;
    unsigned int high;
    unsigned int mid;
    int result;
    if (key == 0 || base == 0 || count == 0 || size == 0 || compare == 0)
        return 0;
    result = compare(key, (int *)base);
    if (result == 0)
        return base;
    if (result < 0)
        return 0;
    high = count - 1;
    low = 1;
    while (low <= high) {
        mid = (low + high) >> 1;
        candidate = (int *)(base + size * mid);
        result = compare(key, candidate);
        if (result == 0)
            return (int)candidate;
        if (result < 0)
            high = mid - 1;
        else
            low = mid + 1;
    }
    return 0;
}

