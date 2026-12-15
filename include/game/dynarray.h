#ifndef GAME_DYNARRAY_H
#define GAME_DYNARRAY_H
// A counted array that owns its storage ("dsa_buf"): aiobst, orbit and ovlayout carried copies. Names unproven.
#include "game/arrayref.h"

template <class T>
struct DynArray {
    DynArray(int n, const char* tag = "dsa_buf") : a(new (tag) T[n], n) { alloc = a.data; }
    ~DynArray(void) { delete[] alloc; }
    T* Add(void) { return &a.data[a.count++]; }
    void Push(T v) {
        T* p = &a.data[a.count++];
        *p = v;
    }
    int Count(void) const { return a.count; }
    T* At(int i) { return &a.data[i]; }
    void Remove(int k) {
        if (k >= 0 && k < a.count) {
            int last = a.count - 1;
            if (k != last) {
                a.data[k] = a.data[last];
            }
            a.count--;
        }
    }
    ArrayRef<T> a;  // offset 0x0
    T* alloc;       // offset 0xC
};

#endif
