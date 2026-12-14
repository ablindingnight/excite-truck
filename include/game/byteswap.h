#ifndef GAME_BYTESWAP_H
#define GAME_BYTESWAP_H

#include <types.h>

// Byte reversal of loaded file data. The game's data files are little-endian and the console is big-endian,
// so every loader reverses the bytes of each 16- and 32-bit field in place after reading. Use SwapWord and
// SwapHalf; SwapWordLocal is for the few places that only match with it. Helper names unproven.
//
// PORT: on a little-endian host the file data is already in host order and NOTHING must be reversed. This
// header controls file-to-host conversion: without __MWERKS__ the Swap helpers are
// empty. ReverseWordBytes below always reverses bytes. A big-endian port target would define GAME_FILE_DATA_NEEDS_SWAP.

#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)

// Four bytes.
static inline void SwapWordB(unsigned char* p) {
    unsigned char t = p[0];
    p[0] = p[3];
    p[3] = t;
    t = p[1];
    p[1] = p[2];
    p[2] = t;
}

static inline void SwapWord(void* p) { SwapWordB((unsigned char*)p); }

// Two bytes.
static inline void SwapHalfB(unsigned char* p) {
    unsigned char t = p[0];
    p[0] = p[1];
    p[1] = t;
}

static inline void SwapHalf(void* p) { SwapHalfB((unsigned char*)p); }

// Four bytes, through a byte pointer local.
static inline void SwapWordLocal(void* p) {
    unsigned char* b = (unsigned char*)p;
    unsigned char t = b[0];
    b[0] = b[3];
    b[3] = t;
    t = b[1];
    b[1] = b[2];
    b[2] = t;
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
static inline void SwapBytesN(unsigned char*, int) {}
static inline void SwapBytes16(unsigned char*) {}

#endif

// Always reverse a four-byte word. The calling loader decides whether to swap.
static inline void ReverseWordBytes(unsigned char* p) {
    unsigned char a = p[0];
    unsigned char b = p[3];
    p[0] = b;
    p[3] = a;
    a = p[1];
    b = p[2];
    p[1] = b;
    p[2] = a;
}

// Each record contains two three-component vectors.
static inline void SwapVectorPairs(unsigned char* p, int n) {
    for (int i = 0; i < n; i++, p += 0x18) {
        for (int j = 0; j < 6; j++) {
            SwapWordLocal(p + j * 4);
        }
    }
}

// A zero offset denotes a null reference in the loaded data.
template <class T>
static inline void RelocateOffset(T* p, T base) {
    if (*p) {
        *p += base;
    }
}

// Convert a non-null file offset to a pointer into the loaded model.
template <class T>
void Relocate(T*& p, u32 base) {
    if (p) {
        p = (T*)((u8*)p + base);
    }
}

#endif
