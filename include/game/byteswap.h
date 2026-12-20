#ifndef GAME_BYTESWAP_H
#define GAME_BYTESWAP_H

#include <types.h>

// Byte reversal of loaded file data. The game's data files are little-endian and the console is big-endian,
// so every loader reverses the bytes of each 16- and 32-bit field in place after reading. Use SwapWord and
// SwapHalf; SwapWordLocal is an alias of SwapWord that caches the byte pointer locally. Helper names unproven.
//
// PORT: on a little-endian host the file data is already in host order and NOTHING must be reversed. This
// header controls file-to-host conversion: without __MWERKS__ the Swap helpers are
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

static inline void SwapWord(void* p) { ReverseWordBytes((unsigned char*)p); }

// Two bytes.
static inline void SwapHalfB(unsigned char* p) {
    unsigned char t = p[0];
    p[0] = p[1];
    p[1] = t;
}

static inline void SwapHalf(void* p) { SwapHalfB((unsigned char*)p); }

// The same, with the byte pointer in a local: the field's address is then computed once, before the bytes.
static inline void SwapWordLocal(void* p) {
    unsigned char* b = (unsigned char*)p;
    ReverseWordBytes(b);
}

// Reverses `count` words. Helper name unproven.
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

// Sixteen bytes.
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
