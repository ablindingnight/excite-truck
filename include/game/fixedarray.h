#ifndef GAME_FIXEDARRAY_H
#define GAME_FIXEDARRAY_H

#include "game/arraybase.h"

template <typename T, int N>
class FixedArray : public ArrayBase<T> {
public:
    FixedArray(void) {
        this->data = buf;
        this->cap = N;
        this->count = 0;
    }
    T buf[N];  // offset 0xC
};

#endif
