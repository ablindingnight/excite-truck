#ifndef GAME_HEAPMARK_H
#define GAME_HEAPMARK_H
// Scoped heap usage snapshot taken at event start for leak diagnostics (used by gamedo and garage).
// Names unproven.
#include "game/common.h"
#include "game/mem.h"

extern "C" {
int GetHeapMarkExtra(void);
}

// Heap use at the start of an event, for leak checks.
class HeapMark {
public:
    HeapMark(const char* name) {
        this->name = name;
        heap0 = GetHeapUsedBytes(0);
        heap1 = GetHeapUsedBytes(1);
        other = GetHeapMarkExtra();
    }
    ~HeapMark(void) {}

    const char* name;
    int heap0;
    int heap1;
    int other;
};

#endif
