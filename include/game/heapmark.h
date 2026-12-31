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

    // Write-only: the mark's tag ("msingle:do_event()", "choosevehicle1", "choosevehicle2"); nothing reads it.
    const char* name;
    // Write-only: bytes used on heap 0 at the mark (GetHeapUsedBytes); nothing reads it.
    int heap0;
    // Write-only: bytes used on heap 1 at the mark (GetHeapUsedBytes); nothing reads it.
    int heap1;
    // Write-only: GetHeapMarkExtra(), always 0; nothing reads it.
    int other;
};

#endif
