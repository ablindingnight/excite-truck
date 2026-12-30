#ifndef GAME_HEAPMARK_H
#define GAME_HEAPMARK_H
// Scoped heap usage snapshot taken at event start for leak diagnostics (used by gamedo and garage).
#include "game/common.h"
#include "game/mem.h"

int GetHeapMarkExtra(void);

// Heap use at the start of an event, for leak checks.
class HeapMark {
public:
    // Stores the name and the bytes used on heaps 0 and 1; the extra mark is always 0. Nothing reads them back.
    HeapMark(const char* name) {
        this->name = name;
        heap0 = GetHeapUsedBytes(0);
        heap1 = GetHeapUsedBytes(1);
        other = GetHeapMarkExtra();
    }
    // Discards the saved heap readings without comparing them or reporting leaks.
    ~HeapMark(void) {}

    const char* name;
    int heap0;
    int heap1;
    int other;
};

#endif
