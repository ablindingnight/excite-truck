#ifndef GAME_SWAP_H
#define GAME_SWAP_H

// Exchanges two values.
template <class T>
inline void Swap(T& a, T& b) {
    T tmp = a;
    a = b;
    b = tmp;
}

#endif
