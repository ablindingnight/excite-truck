#ifndef GAME_FIXEDARR_H
#define GAME_FIXEDARR_H
// An ArrayRef over N elements of its own storage. Names unproven.
#include "game/arrayref.h"

template <class T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    T& Back(void) { return *this->At(this->count - 1); }
    T storage[N];  // offset 0xC
};

#endif
