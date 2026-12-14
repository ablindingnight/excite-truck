#ifndef GAME_ARRAYREF_H
#define GAME_ARRAYREF_H
// A counted view over caller-owned storage (data, count, cap): the dtor clears it. One declaration for every unit
// (port ODR work, 2026-11-16). Find returns the first matching index or -1. Names unproven.
#include "game/common.h"

template <class T>
struct ArrayRef {
    ArrayRef(void) {}  // ovlayout's FixedList fills the fields itself
    ArrayRef(T* d, int n) {
        data = d;
        cap = n;
        count = 0;
    }
    ~ArrayRef(void) {
        data = 0;
        count = 0;
        cap = 0;
    }
    int Count(void) const { return count; }
    T* Next(void) { return &data[count++]; }
    T* At(int i) { return &data[i]; }

    int Find(T v) const {
        int i;
        for (i = 0; i < count; i++) {
            if (data[i] == v) {
                return i;
            }
        }
        return -1;
    }

    // Fill the gap with the last element. Order is not preserved.
    void RemoveAt(int i) {
        if (i >= 0 && i < count) {
            int last = count - 1;
            if (i != last) {
                data[i] = data[last];
            }
            count--;
        }
    }

    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 cap;    // offset 0x8
};

#endif
