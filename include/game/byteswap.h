#ifndef GAME_BYTESWAP_H
#define GAME_BYTESWAP_H
// File loaders use the swap helpers for byte order and Relocate for pointers.
// When swapping is off, Relocate still adds the base to non-null pointers.

#include <types.h>

// Convert little-endian file fields to host order when the loader requests a swap.
// Use SwapHalf for 16-bit fields and SwapWord for 32-bit fields. SwapWordLocal saves the byte pointer first.
//
// PORT: on a little-endian host the file data is already in host order and NOTHING must be reversed. This
// header controls file-to-host conversion: with neither __MWERKS__ nor GAME_FILE_DATA_NEEDS_SWAP the Swap helpers are
// empty. ReverseWordBytes below always reverses bytes. A big-endian port target would define GAME_FILE_DATA_NEEDS_SWAP.

// Always reverse a four-byte word. The calling loader decides whether to swap.
static inline void ReverseWordBytes(unsigned char* p) {
    unsigned char t = p[0];
    p[0] = p[3];
    p[3] = t;
    t = p[1];
    p[1] = p[2];
    p[2] = t;
}

#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)

// On the swap path, reverses all four bytes in place. The little-endian port's alternate body does nothing.
static inline void SwapWord(void* p) { ReverseWordBytes((unsigned char*)p); }

// Two bytes.
static inline void SwapHalfB(unsigned char* p) {
    unsigned char t = p[0];
    p[0] = p[1];
    p[1] = t;
}

// On the swap path, exchanges the first two bytes in place. The little-endian port's alternate body does nothing.
static inline void SwapHalf(void* p) { SwapHalfB((unsigned char*)p); }

// The same, with the byte pointer in a local: the field's address is then computed once, before the bytes.
static inline void SwapWordLocal(void* p) {
    unsigned char* b = (unsigned char*)p;
    ReverseWordBytes(b);
}

// Reverses `count` words.
static inline void SwapWords(void* p, int count) {
    u32* w = (u32*)p;
    for (int j = 0; j < count; j++) {
        SwapWord(&w[j]);
    }
}

// N bytes.
static inline void SwapBytesN(unsigned char* p, int n) {
    int i;
    for (i = 0; i < n / 2; i++) {
        unsigned char t = p[i];
        p[i] = p[n - 1 - i];
        p[n - 1 - i] = t;
    }
}

// Reverses the order of 16 bytes as one run (not word by word).
static inline void SwapBytes16(unsigned char* p) {
    for (int i = 0; i < 8; i++) {
        unsigned char t = p[i];
        p[i] = p[15 - i];
        p[15 - i] = t;
    }
}

#else  // PORT: file data is already in host byte order

static inline void SwapWord(void*) {}
static inline void SwapWordLocal(void*) {}
static inline void SwapHalf(void*) {}
static inline void SwapWords(void*, int) {}
static inline void SwapBytesN(unsigned char*, int) {}
static inline void SwapBytes16(unsigned char*) {}

#endif

// Each record contains two three-component vectors.
static inline void SwapVectorPairs(unsigned char* p, int n) {
    for (int i = 0; i < n; i++, p += 0x18) {
        for (int j = 0; j < 6; j++) {
            SwapWordLocal(p + j * 4);
        }
    }
}

// Turns a file offset into a pointer into the loaded data. Zero stays a null pointer.
template <class T>
void Relocate(T*& p, u32 base) {
    if (p) {
        p = (T*)((u8*)p + base);
    }
}

#endif
