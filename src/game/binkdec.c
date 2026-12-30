// Bink video decoder: bundle and plane expansion, FFT/DCT transforms, IDCT, and residue readers.
#include "game/bink_internal.h"
#include "game/ptrint.h"
#include <math.h>
#include <stdlib.h>

/* .data owned by this unit (0x80329DA8-0x80329E2C): the Huffman table pointers; the switch jump tables of
   ExpandPlane follow them. */
// DUMP_DATA gBinkHuffLookups tableptr
const u8* gBinkHuffLookups[16] = {
#include "dumpdata/gBinkHuffLookups.inc"
};

// Starts an empty bundle on data: countBits is the bit length of (u16)(minCount + (width >> 3) * perBlock - 1),
// valueBits is stored, signMask is 1 << (valueBits - 1) when isSigned and 0 otherwise, and cur and end are cleared.
void OpenReadBundle(u8 *data, Bundle8011 *bundle, s32 minCount, u32 width, s32 valueBits, s32 perBlock, s32 isSigned) {
    bundle->countBits = 0x20 - __cntlzw((u16)(minCount + ((width >> 3) * perBlock) - 1));
    bundle->cur = 0;
    bundle->end = 0;
    bundle->valueBits = valueBits;
    if (isSigned)
        bundle->signMask = 1 << (valueBits - 1);
    else
        bundle->signMask = 0;
    bundle->data = data;
}

// Merges two runs of count bytes (src1, src2) into dest, steered by the low bits of bits: a 1 bit takes the next byte
// of src2, a 0 bit the next byte of src1. Stops steering when either run is used up, copies the rest of the other,
// and returns the number of bits consumed.
s32 simpmergesort(u32 bits, u8 *dest, u8 *src1, u8 *src2, s32 count) {
    s32 leftCount = count;
    s32 rightCount = count;
    s32 bitsUsed = 0;
    u8 *out = dest;
    u8 *left = src1;
    u8 *right = src2;
    do {
        bitsUsed++;
        if (bits & 1) {
            *out++ = *right++;
            rightCount--;
        } else {
            *out++ = *left++;
            leftCount--;
        }
        bits >>= 1;
    } while (leftCount != 0 && rightCount != 0);
    if (leftCount != 0) {
        do { *out++ = *left++; leftCount--; } while (leftCount != 0);
    } else if (rightCount != 0) {
        do { *out++ = *right++; rightCount--; } while (rightCount != 0);
    }
    return bitsUsed;
}

// Peeks `width` bits into v without consuming them.
#define BINK_PEEK(v, width)                                               \
    if (avail < (width)) {                                                \
        v = (value | (*next << avail)) & (0xFFFFFFFFU >> (32 - (width))); \
    } else {                                                              \
        v = value & (0xFFFFFFFFU >> (32 - (width)));                      \
    }

// Consumes n bits.
#define BINK_SKIP(n)                         \
    if (avail < (n)) {                       \
        u32 word = *next;                    \
        next++;                              \
        value = word >> ((n) - avail);       \
        avail = avail + 32 - (n);            \
    } else {                                 \
        value >>= (n);                       \
        avail -= (n);                        \
    }

// One merge pass step: merges runs a and b of `size` symbols into dst, steered by up to `width` peeked bits.
#define BINK_MERGE(dst, a, b, size, width)            \
    {                                                 \
        u32 v;                                        \
        BINK_PEEK(v, width);                          \
        v = simpmergesort(v, dst, a, b, size);          \
        BINK_SKIP(v);                                 \
    }

extern const u8* gBinkHuffLookups[16];
extern const u8 gBinkHuffMaxBits[];

// Reads a Huffman tree: picks one of the 16 fixed code tables and reads the symbol order, either explicitly or as
// a series of merge passes over the identity order.
void ReadHuffTable(BitReader8011 *bits, u8 **lookup, u32 *maxBits, u8 *syms) {
    u32 *next;
    u32 value;
    u32 avail;
    u32 table;
    u32 passes;
    u32 bit;
    u32 i;
    u8 tmp2[16];
    u8 tmp[16];

    avail = bits->count;
    next = bits->next;
    value = bits->value;
    BINK_GETBITS(table, 4);
    *lookup = (u8*)gBinkHuffLookups[table];
    *maxBits = gBinkHuffMaxBits[table];
    if (table == 0) {
        for (i = 0; i < 16; i++) {
            syms[i] = i;
        }
    } else {
        BINK_GETBIT(bit);
        if (!(bit & 1)) {
            BINK_GETBITS(passes, 2);
            // Even zero passes can swap adjacent symbols, and each extra pass doubles the group size
            if (passes == 0) {
                for (i = 0; i < 16; i += 2) {
                    BINK_GETBIT(bit);
                    if (bit & 1) {
                        syms[i] = i + 1;
                        syms[i + 1] = i;
                    } else {
                        syms[i] = i;
                        syms[i + 1] = i + 1;
                    }
                }
            } else {
                for (i = 0; i < 16; i += 2) {
                    BINK_GETBIT(bit);
                    if (bit & 1) {
                        tmp[i] = i + 1;
                        tmp[i + 1] = i;
                    } else {
                        tmp[i] = i;
                        tmp[i + 1] = i + 1;
                    }
                }
                if (passes == 1) {
                    BINK_MERGE(syms, &tmp[0], &tmp[2], 2, 3);
                    BINK_MERGE(syms + 4, &tmp[4], &tmp[6], 2, 3);
                    BINK_MERGE(syms + 8, &tmp[8], &tmp[10], 2, 3);
                    BINK_MERGE(syms + 12, &tmp[12], &tmp[14], 2, 3);
                } else {
                    BINK_MERGE(&tmp2[0], &tmp[0], &tmp[2], 2, 3);
                    BINK_MERGE(&tmp2[4], &tmp[4], &tmp[6], 2, 3);
                    BINK_MERGE(&tmp2[8], &tmp[8], &tmp[10], 2, 3);
                    BINK_MERGE(&tmp2[12], &tmp[12], &tmp[14], 2, 3);
                    if (passes == 2) {
                        BINK_MERGE(syms, &tmp2[0], &tmp2[4], 4, 7);
                        BINK_MERGE(syms + 8, &tmp2[8], &tmp2[12], 4, 7);
                    } else {
                        BINK_MERGE(&tmp[0], &tmp2[0], &tmp2[4], 4, 7);
                        BINK_MERGE(&tmp[8], &tmp2[8], &tmp2[12], 4, 7);
                        BINK_MERGE(syms, &tmp[0], &tmp[8], 8, 15);
                    }
                }
            }
        } else {
            // Read count + 1 explicit symbols, then append unused symbols in ascending order
            u32 unused;
            u32 count;
            u8 *p;
            u32 sym;
            BINK_GETBITS(count, 3);
            unused = 0xFFFF;
            for (i = 0; i <= count; i++) {
                u32 s;
                BINK_GETBITS(s, 4);
                syms[i] = s;
                unused &= ~(1 << s);
            }
            p = syms + count;
            sym = 0;
            do {
                if (unused & 1) {
                    *++p = sym;
                }
                sym++;
            } while (unused >>= 1);
        }
    }
    bits->next = next;
    bits->value = value;
    bits->count = avail;
}

// Reads a bundle's Huffman tree.
void StartReadHuff4Bundle(Bundle8011 *bundle, BitReader8011 *bits) {
    ReadHuffTable(bits, &bundle->lookup, &bundle->maxBits, bundle->symbols);
}

// The 16 context trees used for colors (selected by the previous high nibble).
typedef struct BinkColorTrees8011 {
    // The 16 symbols of each context tree; the previous high nibble picks the tree.
    u8 symbols[16][16];  // 0x000
    // Longest code length of each tree: the bits peeked for a lookup.
    u32 maxBits[16];     // 0x100
    // Each tree's table: maxBits peeked bits give the code length (high nibble) and symbol index (low).
    u8 *lookup[16];      // 0x140
    s32 last;            // 0x180 previous high nibble
} BinkColorTrees8011;

// Reads the 16 color context trees, then the bundle's own tree.
void StartReadHuff8Bundle(Bundle8011 *bundle, BitReader8011 *bits, BinkColorTrees8011 *trees) {
    u32 i;
    for (i = 0; i < 16; i++) {
        ReadHuffTable(bits, &trees->lookup[i], &trees->maxBits[i], trees->symbols[i]);
    }
    ReadHuffTable(bits, &bundle->lookup, &bundle->maxBits, bundle->symbols);
    trees->last = 0;
}

const u8 gBinkLongRunLengths[8] = { 4, 8, 12, 32 };  // run lengths of the long-run symbols 12..15 (.sdata2)
typedef struct BitWin8011 {
    // Bits to read next: countBits for the refill's byte count, then maxBits for each Huffman lookup.
    u32 width;
    // Low width bits set: cuts the looked-up code from the bit buffer.
    u32 mask;
} BitWin8011;

// Refills an exhausted bundle (nothing happens while cur != end) with a run-length coded byte list: reads the count,
// then a mode bit. Mode 0 decodes Huffman symbols: one below 12 is stored as a value, 12..15 repeat the last stored
// value (0 until one is stored) for 4, 8, 12 or 32 bytes; mode 1 reads one 4-bit value and fills count bytes with it.
void CheckReadRLEHuff4Bundle(Bundle8011 *bundle, BitReader8011 *reader) {
    u32 *bits;
    u32 fill;
    u32 value, bitCount, count, code, len, s, w;
    u8 *dst, *lookup, *table;
    u32 sym;
    BitWin8011 win;
    if (bundle->cur != bundle->end) return;
    bitCount = reader->count;
    win.width = bundle->countBits;
    bits = reader->next;
    value = reader->value;
    if (bitCount < win.width) {
        u32 next = *bits++;
        count = (value | (next << bitCount)) & (0xFFFFFFFFU >> (32 - win.width));
        value = next >> (win.width - bitCount);
        bitCount = bitCount + 32 - win.width;
    } else {
        count = value & (0xFFFFFFFFU >> (32 - win.width));
        value >>= win.width;
        bitCount -= win.width;
    }
    if (count != 0) {
        dst = bundle->data;
        bundle->cur = dst;
        bundle->end = dst + count;
        if (bitCount == 0) { w = *bits++; bitCount = 31; value = w >> 1; }
        else { w = value; value >>= 1; bitCount--; }
        if ((w & 1) == 0) {
            dst = bundle->data;
            fill = 0;
            table = bundle->symbols;
            lookup = bundle->lookup;
            win.width = bundle->maxBits;
            win.mask = 0xFFFFFFFFU >> (32 - win.width);
            while (count != 0) {
                u8 rl;
                u32 next;
                u32 w;
                if (bitCount >= win.width) {
                    code = value & win.mask;
                    s = lookup[code];
                    code = s & 15;
                    len = s >> 4;
                    sym = table[code];
                    value >>= len;
                    bitCount -= len;
                } else {
                    next = *bits;
                    code = (value | (next << bitCount)) & win.mask;
                    len = lookup[code];
                    sym = table[len & 15];
                    len >>= 4;
                    if (bitCount >= len) { value >>= len; bitCount -= len; }
                    else { value = next >> (len - bitCount); bits++; bitCount = bitCount + 32 - len; }
                }
                if (sym >= 12) {
                    rl = gBinkLongRunLengths[sym - 12];
                    w = fill | (fill << 8);
                    count -= rl;
                    w |= w << 16;
                    /* Run fill: a byte loop over the whole run when dst is unaligned (the word and tail loops after
                     * it then do nothing), whole words when aligned (runs are multiples of 4 bytes). */
                    if ((UPtrInt)dst & 3) {
                        do {
                            *dst++ = w;
                        } while (--rl);
                        while (rl >= 4) {
                            *(u32 *)dst = w;
                            dst += 4;
                            rl -= 4;
                        }
                        for (; rl != 0; rl--) {
                            *dst++ = w;
                        }
                    } else {
                        do {
                            rl = rl - 4;
                            *(u32 *)dst = w;
                            dst += 4;
                        } while (rl);
                    }
                } else {
                    *dst++ = sym;
                    fill = sym;
                    count--;
                }
            }
        } else {
            if (bitCount < 4) {
                u32 next = *bits++;
                code = (value | (next << bitCount)) & 15;
                value = next >> (4 - bitCount);
                bitCount += 28;
            } else {
                code = value & 15; value >>= 4; bitCount -= 4;
            }
            memset(bundle->data, code, count);
        }
    } else {
        bundle->end = bundle->data; bundle->cur = bundle->data + 4;
    }
    reader->next = bits;
    reader->value = value; reader->count = bitCount;
}

// Refills the colors bundle (newer format): each color is a high nibble from the context tree picked by the
// previous high nibble and a low nibble from the bundle's tree, stored sign-magnitude around 128. A set first bit
// means one color followed by a run of copies.
void CheckReadHuff8Bundle(Bundle8011 *bundle, BitReader8011 *bits, BinkColorTrees8011 *trees) {
    u32 *next;
    u32 value;
    u32 count;
    s32 len;
    u32 width;
    u32 e;
    u32 bit;
    u32 last;
    u32 lo;
    u32 word;
    u32 maxBits;
    u8 *dst;
    u8 *lookup;
    u8 *symbols;
    u32 ones;

    if (bundle->cur != bundle->end) return;
    count = bits->count;
    width = bundle->countBits;
    next = bits->next;
    value = bits->value;
    if (count < width) {
        u32 word = *next;
        len = (value | (word << count)) & (0xFFFFFFFFU >> (32 - width));
        value = word >> (width - count);
        count = count + 32 - width;  // bits per input word
        next++;
    } else {
        len = value & (0xFFFFFFFFU >> (32 - width));  // start with all 32 bits set
        value >>= width;
        count -= width;
    }
    if (len != 0) {
        dst = bundle->data;
        maxBits = bundle->maxBits;
        symbols = bundle->symbols;
        bundle->cur = dst;
        lookup = bundle->lookup;
        bundle->end = dst + len;
        last = trees->last;
        if (count == 0) {
            bit = *next;
            value = bit >> 1;
            count = 31;
            next++;
        } else {
            bit = value;
            value >>= 1;
            count--;
        }
        // Encode the run length as a negative count so the loop decodes just one colour
        if (bit & 1) {
            len = -20 - len;
        }
        ones = 0xFFFFFFFFU;
        do {
            u32 w;
            u32 c;
            u32 v;
            len--;
            w = trees->maxBits[last];
            if (count >= w) {
                e = trees->lookup[last][value & (ones >> (32 - w))];
                last = trees->symbols[last][e & 15];  // low nibble indexes the symbol
                e >>= 4;  // remaining bits give the code length
                value >>= e;
                count -= e;
            } else {
                u32 word = *next;
                e = trees->lookup[last][(value | (word << count)) & (ones >> (32 - w))];
                last = trees->symbols[last][e & 15];
                e >>= 4;
                if (count >= e) {
                    value >>= e;
                    count -= e;
                } else {
                    value = word >> (e - count);
                    next++;
                    count = count + 32 - e;
                }
            }
            if (count >= maxBits) {
                e = lookup[value & (ones >> (32 - maxBits))];
                lo = symbols[e & 15];
                e >>= 4;
                value >>= e;
                count -= e;
            } else {
                word = *next;
                e = lookup[(ones >> (32 - maxBits)) & (value | (word << count))];
                lo = symbols[e & 15];
                e >>= 4;
                if (count >= e) {
                    value >>= e;
                    count -= e;
                } else {
                    value = word >> (e - count);
                    next++;
                    count = count + 32 - e;
                }
            }
            c = lo | (last << 4);
            v = c & 0x7F;
            if (c & 0x80) {
                v = (u8)-v;
            }
            *dst++ = v + 128;
        } while (len > 0);
        if (len < -22) {
            memset(bundle->data, bundle->data[0], -(len + 21));
        }
        trees->last = last;
    } else {
        bundle->end = bundle->data;
        bundle->cur = bundle->data + 4;
    }
    bits->next = next;
    bits->value = value;
    bits->count = count;
}

// Refills the colors bundle (older format): like CheckReadHuff8Bundle, with colors stored as plain bytes.
void NewCheckReadHuff8Bundle(Bundle8011 *bundle, BitReader8011 *bits, BinkColorTrees8011 *trees) {
    u32 *next;
    u32 value;
    u32 count;
    s32 len;
    u32 width;
    u32 e;
    u32 bit;
    u32 last;
    u32 lo;
    u32 word;
    u32 maxBits;
    u8 *dst;
    u8 *lookup;
    u8 *symbols;
    u32 ones;

    if (bundle->cur != bundle->end) return;
    count = bits->count;
    width = bundle->countBits;
    next = bits->next;
    value = bits->value;
    if (count < width) {
        u32 word = *next;
        len = (value | (word << count)) & (0xFFFFFFFFU >> (32 - width));
        value = word >> (width - count);
        count = count + 32 - width;
        next++;
    } else {
        len = value & (0xFFFFFFFFU >> (32 - width));
        value >>= width;
        count -= width;
    }
    if (len != 0) {
        dst = bundle->data;
        maxBits = bundle->maxBits;
        symbols = bundle->symbols;
        bundle->cur = dst;
        lookup = bundle->lookup;
        bundle->end = dst + len;
        last = trees->last;
        if (count == 0) {
            bit = *next;
            value = bit >> 1;
            count = 31;
            next++;
        } else {
            bit = value;
            value >>= 1;
            count--;
        }
        // Encode the run length as a negative count so the loop decodes just one colour
        if (bit & 1) {
            len = -20 - len;
        }
        ones = 0xFFFFFFFFU;
        do {
            u32 w;
            len--;
            w = trees->maxBits[last];
            if (count >= w) {
                e = trees->lookup[last][value & (ones >> (32 - w))];
                last = trees->symbols[last][e & 15];
                e >>= 4;
                value >>= e;
                count -= e;
            } else {
                u32 word = *next;
                e = trees->lookup[last][(value | (word << count)) & (ones >> (32 - w))];
                last = trees->symbols[last][e & 15];
                e >>= 4;
                if (count >= e) {
                    value >>= e;
                    count -= e;
                } else {
                    value = word >> (e - count);
                    next++;
                    count = count + 32 - e;
                }
            }
            if (count >= maxBits) {
                e = lookup[value & (ones >> (32 - maxBits))];
                lo = symbols[e & 15];
                e >>= 4;
                value >>= e;
                count -= e;
            } else {
                word = *next;
                e = lookup[(ones >> (32 - maxBits)) & (value | (word << count))];
                lo = symbols[e & 15];
                e >>= 4;
                if (count >= e) {
                    value >>= e;
                    count -= e;
                } else {
                    value = word >> (e - count);
                    next++;
                    count = count + 32 - e;
                }
            }
            *dst++ = lo | (last << 4);
        } while (len > 0);
        if (len < -22) {
            memset(bundle->data, bundle->data[0], -(len + 21));
        }
        trees->last = last;
    } else {
        bundle->end = bundle->data;
        bundle->cur = bundle->data + 4;
    }
    bits->next = next;
    bits->value = value;
    bits->count = count;
}


// Refills an exhausted bundle of unsigned bytes: reads the count, then either that many Huffman-coded values or one
// 4-bit value repeated.

void CheckReadHuff4Bundle(Bundle8011 *bundle, BitReader8011 *bits) {
    u32 *next;
    u32 value;
    u32 count;
    u32 len, bit, fill, e;
    u8 *dst, *lookup, *symbols;
    BitWin8011 w;

    if (bundle->cur != bundle->end) return;
    count = bits->count;
    w.width = bundle->countBits;
    next = bits->next;
    value = bits->value;
    if (count < w.width) {
        u32 word = *next;
        len = (value | (word << count)) & (0xFFFFFFFFU >> (32 - w.width));
        value = word >> (w.width - count);
        count = count + 32 - w.width;
        next++;
    } else {
        len = value & (0xFFFFFFFFU >> (32 - w.width));
        value >>= w.width;
        count -= w.width;
    }
    if (len != 0) {
        bundle->cur = bundle->data;
        bundle->end = bundle->data + len;
        if (count == 0) {
            bit = *next;
            value = bit >> 1;
            count = 31;
            next++;
        } else {
            bit = value;
            value >>= 1;
            count--;
        }
        if (!(bit & 1)) {
            // Look up maxBits at a time but consume only the length in the high nibble
            w.width = bundle->maxBits;
            w.mask = 0xFFFFFFFFU >> (32 - w.width);
            dst = bundle->data;
            lookup = bundle->lookup;
            symbols = bundle->symbols;
            do {
                len--;
                if (count >= w.width) {
                    e = lookup[value & w.mask];
                    *dst++ = symbols[e & 15];
                    e >>= 4;
                    value >>= e;
                    count -= e;
                } else {
                    u32 word = *next;
                    e = lookup[(value | (word << count)) & w.mask];
                    *dst++ = symbols[e & 15];
                    e >>= 4;
                    if (count >= e) {
                        value >>= e;
                        count -= e;
                    } else {
                        value = word >> (e - count);
                        next++;
                        count = count + 32 - e;
                    }
                }
            } while (len != 0);
        } else {
            if (count < 4) {
                u32 word = *next;
                next++;
                fill = (value | (word << count)) & 15;
                value = word >> (4 - count);
                count += 28;
            } else {
                fill = value & 15;
                value >>= 4;
                count -= 4;
            }
            memset(bundle->data, fill, len);
        }
    } else {
        bundle->end = bundle->data;
        bundle->cur = bundle->data + 4;
    }
    bits->next = next;
    bits->value = value;
    bits->count = count;
}

// Refills an exhausted bundle of nibble pairs: reads the count, then that many bytes, each two Huffman-coded
// nibbles (low first).
void CheckReadHuff4PairBundle(Bundle8011 *bundle, BitReader8011 *bits) {
    u32 len;
    u32 *next;
    u32 value;
    u32 count;
    u32 lo, hi, e;
    u32 width;
    u32 maxBits;
    u8 *dst;
    u8 *lookup;
    u8 *symbols;
    u32 ones;

    if (bundle->cur != bundle->end) return;
    count = bits->count;
    width = bundle->countBits;
    next = bits->next;
    value = bits->value;
    if (count < width) {
        u32 word = *next;
        len = (value | (word << count)) & (0xFFFFFFFFU >> (32 - width));
        value = word >> (width - count);
        count = count + 32 - width;
        next++;
    } else {
        len = value & (0xFFFFFFFFU >> (32 - width));
        value >>= width;
        count -= width;
    }
    if (len != 0) {
        dst = bundle->data;
        maxBits = bundle->maxBits;
        bundle->cur = dst;
        bundle->end = dst + len;
        ones = 0xFFFFFFFFU;
        lookup = bundle->lookup;
        symbols = bundle->symbols;
        // Each nibble lookup can peek into the next word and leave it for the following code
        do {
            len--;
            if (count >= maxBits) {
                e = lookup[value & (ones >> (32 - maxBits))];
                lo = symbols[e & 15];
                e >>= 4;
                value >>= e;
                count -= e;
            } else {
                u32 word = *next;
                e = lookup[(ones >> (32 - maxBits)) & (value | (word << count))];
                lo = symbols[e & 15];
                e >>= 4;
                if (count >= e) {
                    value >>= e;
                    count -= e;
                } else {
                    value = word >> (e - count);
                    next++;
                    count = count + 32 - e;
                }
            }
            if (count >= maxBits) {
                e = lookup[value & (ones >> (32 - maxBits))];
                hi = symbols[e & 15];
                e >>= 4;
                value >>= e;
                count -= e;
            } else {
                u32 word = *next;
                e = lookup[(ones >> (32 - maxBits)) & (value | (word << count))];
                hi = symbols[e & 15];
                e >>= 4;
                if (count >= e) {
                    value >>= e;
                    count -= e;
                } else {
                    value = word >> (e - count);
                    next++;
                    count = count + 32 - e;
                }
            }
            *dst++ = lo | (hi << 4);
        } while (len != 0);
    } else {
        bundle->end = bundle->data;
        bundle->cur = bundle->data + 4;
    }
    bits->next = next;
    bits->value = value;
    bits->count = count;
}

// Refills an exhausted bundle (nothing happens while cur != end) of signed bytes: reads the count, then a mode bit.
// Mode 0 reads that many Huffman-coded values; mode 1 reads one 4-bit value and repeats it. Each value other than
// 0 is followed by a sign bit, and a set sign bit negates it.
void CheckReadHuff4SBundle(Bundle8011 *bundle, BitReader8011 *bits) {
    u32 *next;
    u32 value;
    u32 count;
    u32 len;
    u32 width;
    u32 e;
    u32 bit;
    u32 maxBits;
    u8 *dst;
    u8 *lookup;
    u8 *symbols;
    u32 sym;
    u32 word;
    u32 ones;

    if (bundle->cur != bundle->end) return;
    count = bits->count;
    width = bundle->countBits;
    next = bits->next;
    value = bits->value;
    if (count < width) {
        u32 word = *next;
        len = (value | (word << count)) & (0xFFFFFFFFU >> (32 - width));
        value = word >> (width - count);
        count = count + 32 - width;
        next++;
    } else {
        len = value & (0xFFFFFFFFU >> (32 - width));
        value >>= width;
        count -= width;
    }
    if (len != 0) {
        bundle->cur = bundle->data;
        bundle->end = bundle->data + len;
        if (count == 0) {
            bit = *next;
            value = bit >> 1;
            count = 31;
            next++;
        } else {
            bit = value;
            value >>= 1;
            count--;
        }
        if (!(bit & 1)) {
            maxBits = bundle->maxBits;
            ones = 0xFFFFFFFFU;
            dst = bundle->data;
            symbols = bundle->symbols;
            lookup = bundle->lookup;
            // A lookup may peek into the next word without consuming any of its bits
            do {
                len--;
                if (count >= maxBits) {
                    e = lookup[value & (ones >> (32 - maxBits))];
                    sym = symbols[e & 15];
                    e >>= 4;
                    value >>= e;
                    count -= e;
                } else {
                    word = *next;
                    e = lookup[(ones >> (32 - maxBits)) & (value | (word << count))];
                    sym = symbols[e & 15];
                    e >>= 4;
                    if (count >= e) {
                        value >>= e;
                        count -= e;
                    } else {
                        value = word >> (e - count);
                        next++;
                        count = count + 32 - e;
                    }
                }
                if (sym != 0) {
                    if (count == 0) {
                        bit = *next;
                        value = bit >> 1;
                        count = 31;
                        next++;
                    } else {
                        bit = value;
                        value >>= 1;
                        count--;
                    }
                    if (bit & 1) {
                        sym = -sym;
                    }
                }
                *dst++ = sym;
            } while (len != 0);
        } else {
            if (count < 4) {
                u32 word = *next++;
                sym = (value | (word << count)) & 15;
                value = word >> (4 - count);
                count += 28;
            } else {
                sym = value & 15;
                value >>= 4;
                count -= 4;
            }
            if (sym != 0) {
                if (count == 0) {
                    bit = *next;
                    value = bit >> 1;
                    count = 31;
                    next++;
                } else {
                    bit = value;
                    value >>= 1;
                    count--;
                }
                if (bit & 1) {
                    sym = -sym;
                }
            }
            memset(bundle->data, sym, len);
        }
    } else {
        bundle->end = bundle->data;
        bundle->cur = bundle->data + 4;
    }
    bits->next = next;
    bits->value = value;
    bits->count = count;
}

// Refills an exhausted bundle of 16-bit values: reads the count, then the first value (valueBits bits, or valueBits - 1
// bits and a sign bit if not 0 when signMask is set). The rest come in groups of up to 8: a 4-bit width, then per value
// a delta of that width, with a sign bit if not 0, added to the running value; a width of 0 repeats the running value.
void CheckReadDelta16Bundle(Bundle8011 *bundle, BitReader8011 *reader) {
    s32 n;
    u32 count;
    u32 *bits;
    u32 value;
    u32 bitCount;
    s16 *dst;
    s32 val;
    u32 width, mask, code, order, tmp, tmp2;
    s32 run;

    if (bundle->cur != bundle->end) return;
    bitCount = reader->count;
    width = bundle->countBits;
    bits = reader->next;
    value = reader->value;
    if (bitCount < width) {
        u32 next = *bits++;
        count = (value | (next << bitCount)) & (0xFFFFFFFFU >> (32 - width));
        value = next >> (width - bitCount);
        bitCount = bitCount + 32 - width;
    } else {
        count = value & (0xFFFFFFFFU >> (32 - width));
        value >>= width;
        bitCount -= width;
    }
    // Seed the running value or leave cur past end on a zero count
    if (count != 0) {
        dst = (s16 *)bundle->data;
        if (bundle->signMask != 0) {
            width = (u32)bundle->valueBits - 1;
            if (bitCount < width) {
                u32 next = *bits++;
                val = (value | (next << bitCount)) & (0xFFFFFFFFU >> (32 - width));
                value = next >> (width - bitCount);
                bitCount = bitCount + 32 - width;
            } else {
                val = value & (0xFFFFFFFFU >> (32 - width));
                value >>= width;
                bitCount -= width;
            }
            if (val != 0) {
                if (bitCount == 0) { tmp = *bits++; bitCount = 31; value = tmp >> 1; }
                else { tmp = value; value >>= 1; bitCount--; }
                if (tmp & 1) val = -val;
            }
        } else {
            width = (u32)bundle->valueBits;
            if (bitCount < width) {
                u32 next = *bits++;
                val = (value | (next << bitCount)) & (0xFFFFFFFFU >> (32 - width));
                value = next >> (width - bitCount);
                bitCount = bitCount + 32 - width;
            } else {
                val = value & (0xFFFFFFFFU >> (32 - width));
                value >>= width;
                bitCount -= width;
            }
        }
        *dst = val;
        bundle->cur = bundle->data;
        bundle->end = (u8 *)((s16 *)bundle->data + count);
        count--;
        dst++;
        // Read one width for up to eight deltas or repeat the last value if the width is zero
        while (count != 0) {
            n = 8;
            if (count <= 8) n = (s32)count;
            if (bitCount < 4) {
                u32 next = *bits++;
                order = (value | (next << bitCount)) & 15;
                value = next >> (4 - bitCount);
                bitCount = bitCount + 32 - 4;
            } else {
                order = value & 15;
                value >>= 4;
                bitCount -= 4;
            }
            if (order != 0) {
                mask = 0xFFFFFFFFU >> (32 - order);
                run = n;
                while (run != 0) {
                    run--;
                    if (bitCount < order) {
                        u32 next = *bits++;
                        code = (value | (next << bitCount)) & mask;
                        value = next >> (order - bitCount);
                        bitCount = bitCount + 32 - order;
                    } else {
                        code = value & mask;
                        value >>= order;
                        bitCount -= order;
                    }
                    if (code != 0) {
                        if (bitCount == 0) { u32 w = *bits++; bitCount = 31; value = w >> 1; tmp2 = w; }
                        else { tmp2 = value; value >>= 1; bitCount--; }
                        if (tmp2 & 1) code = -code;
                    }
                    val += code;
                    *dst = val;
                    dst++;
                }
            } else {
                radmemset16((u32 *)dst, (u16)val, (n + n));
                dst = (s16 *)((u8 *)dst + (n << 1));
            }
            count -= n;
        }
    } else {
        bundle->end = bundle->data;
        bundle->cur = bundle->data + 4;
    }
    reader->next = bits;
    reader->value = value;
    reader->count = bitCount;
}

// Returns the four-byte-aligned bundle size for ExpandBundleSizes,
// including the minimum count and the blocks across the width.
s32 getbunsize(s32 minCount, u32 width, u32 valueBits, u32 perBlock) {
    u32 bitsPerValue = valueBits;
    u32 temp;
    if (bitsPerValue <= 8U) bitsPerValue = 8;
    else if (bitsPerValue < 0x10U) bitsPerValue = 0x10;
    temp = bitsPerValue * perBlock;
    return (((u32)(minCount * bitsPerValue) >> 3) + ((temp * (width >> 3)) >> 3) + 3) & 0xFFFFFFFC;
}

// Fills out[0..8] with the buffer size getbunsize gives for each of the nine bundles at this width
// (out[1] uses width >> 1).
void ExpandBundleSizes(void* sizes, u32 width) {
    PtrInt* out = (PtrInt*)sizes;
    out[0] = getbunsize(0x200, width, 4, 1);
    out[1] = getbunsize(0x200, width >> 1, 4, 1);
    out[2] = getbunsize(0x200, width, 8, 0x40);
    out[3] = getbunsize(0x200, width, 8, 8);
    out[4] = getbunsize(0x200, width, 5, 1);
    out[5] = getbunsize(0x200, width, 5, 1);
    out[6] = getbunsize(0x200, width, 0xB, 1);
    out[7] = getbunsize(0x200, width, 0xB, 1);
    out[8] = getbunsize(0x200, width, 4, 0x30);
}

extern const u8 gBinkRunPatterns[16][64];
// Huffman lookup table 0: bytes (a u32 initialiser would byte-reverse on a little-endian host).
// ALIGN(32) makes this unit's read-only data start on a 32-byte boundary, as it does in the game. Which of the
// unit's tables carried the mark in the original source is not known.
// DUMP_DATA gBinkHuffLookup0 u8
ALIGN(32) const u8 gBinkHuffLookup0[16] = {
#include "dumpdata/gBinkHuffLookup0.inc"
};
// DUMP_DATA gBinkHuffLookup1 u8
const u8 gBinkHuffLookup1[32] = {
#include "dumpdata/gBinkHuffLookup1.inc"
};
// DUMP_DATA gBinkHuffLookup2 u8
const u8 gBinkHuffLookup2[32] = {
#include "dumpdata/gBinkHuffLookup2.inc"
};
// DUMP_DATA gBinkHuffLookup3 u8
const u8 gBinkHuffLookup3[32] = {
#include "dumpdata/gBinkHuffLookup3.inc"
};
// DUMP_DATA gBinkHuffLookup4 u8
const u8 gBinkHuffLookup4[32] = {
#include "dumpdata/gBinkHuffLookup4.inc"
};
// DUMP_DATA gBinkHuffLookup5 u8
const u8 gBinkHuffLookup5[32] = {
#include "dumpdata/gBinkHuffLookup5.inc"
};
// DUMP_DATA gBinkHuffLookup6 u8
const u8 gBinkHuffLookup6[32] = {
#include "dumpdata/gBinkHuffLookup6.inc"
};
// DUMP_DATA gBinkHuffLookup7 u8
const u8 gBinkHuffLookup7[64] = {
#include "dumpdata/gBinkHuffLookup7.inc"
};
// DUMP_DATA gBinkHuffLookup8 u8
const u8 gBinkHuffLookup8[64] = {
#include "dumpdata/gBinkHuffLookup8.inc"
};
// DUMP_DATA gBinkHuffLookup9 u8
const u8 gBinkHuffLookup9[64] = {
#include "dumpdata/gBinkHuffLookup9.inc"
};
// DUMP_DATA gBinkHuffLookup10 u8
const u8 gBinkHuffLookup10[64] = {
#include "dumpdata/gBinkHuffLookup10.inc"
};
// DUMP_DATA gBinkHuffLookup11 u8
const u8 gBinkHuffLookup11[64] = {
#include "dumpdata/gBinkHuffLookup11.inc"
};
// DUMP_DATA gBinkHuffLookup12 u8
const u8 gBinkHuffLookup12[64] = {
#include "dumpdata/gBinkHuffLookup12.inc"
};
// DUMP_DATA gBinkHuffLookup13 u8
const u8 gBinkHuffLookup13[128] = {
#include "dumpdata/gBinkHuffLookup13.inc"
};
// DUMP_DATA gBinkHuffLookup14 u8
const u8 gBinkHuffLookup14[128] = {
#include "dumpdata/gBinkHuffLookup14.inc"
};
// DUMP_DATA gBinkHuffLookup15 u8
const u8 gBinkHuffLookup15[128] = {
#include "dumpdata/gBinkHuffLookup15.inc"
};
// DUMP_DATA gBinkHuffMaxBits u8
const u8 gBinkHuffMaxBits[16] = {
#include "dumpdata/gBinkHuffMaxBits.inc"
};
// Pattern masks: the pixels of a 4-bit (masks) or 2-bit (scaled masks) pattern nibble that take colour 1 / colour 0.
// Each entry holds four 1-byte pixel lane masks (0x00 or 0xFF) in display order, stored as {u8[4]} so a little-endian
// host keeps raw byte order instead of reversing the lanes, and unioned with u32 for 4-byte alignment and word loads.
// They are separate arrays defined above ExpandPlane: each is addressed from the start of this unit's .rodata.
typedef union BinkMaskWord {
    // The four lane mask bytes in display order; the tables are initialised through this member.
    u8 b[4];
    // The same four bytes as one word, for ExpandPlane's mask-and-OR pixel writes.
    u32 w;
} BinkMaskWord;
// 4-pixel masks, colour 1
// DUMP_DATA bink_masks1 {u8[4]}
const BinkMaskWord bink_masks1[16] = {
#include "dumpdata/bink_masks1.inc"
};
// 4-pixel masks, colour 0
// DUMP_DATA bink_masks0 {u8[4]}
const BinkMaskWord bink_masks0[16] = {
#include "dumpdata/bink_masks0.inc"
};
// doubled 2-pixel masks, colour 1
// DUMP_DATA bink_smasks1 {u8[4]}
const BinkMaskWord bink_smasks1[4] = {
#include "dumpdata/bink_smasks1.inc"
};
// doubled 2-pixel masks, colour 0
// DUMP_DATA bink_smasks0 {u8[4]}
const BinkMaskWord bink_smasks0[4] = {
#include "dumpdata/bink_smasks0.inc"
};

void ReadBPLossless(s16 *block, BitReader8011 *bits);
void ReadBPLossyWithMotion(u8 *dst, s32 dstStride, BitReader8011 *bits, u32 limit, u8 *src, s32 srcStride);
void IntraIdct8x8(void *dest, s32 stride, void *block, s32 quant_index);
void IntraIdct8x8d(void *dest, s32 stride, void *block, s32 quant_index);
void FastmIDCT8x8WithMotion(u8 *dst, s32 stride, s16 *block, s32 q, u8 *src, s32 srcStride);

// Reads `width` bits from reader *br into v.
#define BINK_BR_GETBITS(br, v, width)                                               \
    if ((br)->count < (width)) {                                                    \
        u32 word = *(br)->next;                                                     \
        v = ((br)->value | (word << (br)->count)) & (0xFFFFFFFFU >> (32 - (width))); \
        (br)->value = word >> ((width) - (br)->count);                              \
        (br)->count = (br)->count + 32 - (width);                                   \
        (br)->next++;                                                               \
    } else {                                                                        \
        v = (br)->value & (0xFFFFFFFFU >> (32 - (width)));                          \
        (br)->value >>= (width);                                                    \
        (br)->count -= (width);                                                     \
    }

// Interleaved 8-row walk: rows alternate between the d0/s0 and d1/s1 pointer pairs.
#define BINK_ROWS8_2(ROW, d0, d1, dp, s0, s1, sp) \
    ROW(d0, s0);                                  \
    d0 = d1 + (dp);                               \
    s0 = s1 + (sp);                               \
    ROW(d1, s1);                                  \
    d1 = d0 + (dp);                               \
    s1 = s0 + (sp);                               \
    ROW(d0, s0);                                  \
    d0 = d1 + (dp);                               \
    s0 = s1 + (sp);                               \
    ROW(d1, s1);                                  \
    d1 = d0 + (dp);                               \
    s1 = s0 + (sp);                               \
    ROW(d0, s0);                                  \
    d0 = d1 + (dp);                               \
    s0 = s1 + (sp);                               \
    ROW(d1, s1);                                  \
    d1 = d0 + (dp);                               \
    s1 = s0 + (sp);                               \
    ROW(d0, s0);                                  \
    ROW(d1, s1)

// Same walk for a destination only; ROW gets the row number.
#define BINK_ROWS8_1(ROW, d0, d1, dp) \
    ROW(d0, 0);                       \
    d0 = d1 + (dp);                   \
    ROW(d1, 1);                       \
    d1 = d0 + (dp);                   \
    ROW(d0, 2);                       \
    d0 = d1 + (dp);                   \
    ROW(d1, 3);                       \
    d1 = d0 + (dp);                   \
    ROW(d0, 4);                       \
    d0 = d1 + (dp);                   \
    ROW(d1, 5);                       \
    d1 = d0 + (dp);                   \
    ROW(d0, 6);                       \
    ROW(d1, 7)

#define BINK_ROW_F64(d, s) *(f64 *)(d) = *(f64 *)(s)
#define BINK_ROW_U32(d, s)              \
    ((u32 *)(d))[0] = ((u32 *)(s))[0]; \
    ((u32 *)(d))[1] = ((u32 *)(s))[1]
#define BINK_ROW_U8(d, s) \
    (d)[0] = (s)[0];      \
    (d)[1] = (s)[1];      \
    (d)[2] = (s)[2];      \
    (d)[3] = (s)[3];      \
    (d)[4] = (s)[4];      \
    (d)[5] = (s)[5];      \
    (d)[6] = (s)[6];      \
    (d)[7] = (s)[7]

#define BINK_TMP_F64(d, k) *(f64 *)(d) = ((f64 *)tmp)[k]
#define BINK_RAW_F64(d, k) *(f64 *)(d) = ((f64 *)colors.cur)[k]
#define BINK_RAW_U32(d, k)                                  \
    ((u32 *)(d))[0] = ((u32 *)colors.cur)[(k) * 2];         \
    ((u32 *)(d))[1] = ((u32 *)colors.cur)[(k) * 2 + 1]
#define BINK_RAW_U8(d, k)                \
    (d)[0] = colors.cur[(k) * 8 + 0];    \
    (d)[1] = colors.cur[(k) * 8 + 1];    \
    (d)[2] = colors.cur[(k) * 8 + 2];    \
    (d)[3] = colors.cur[(k) * 8 + 3];    \
    (d)[4] = colors.cur[(k) * 8 + 4];    \
    (d)[5] = colors.cur[(k) * 8 + 5];    \
    (d)[6] = colors.cur[(k) * 8 + 6];    \
    (d)[7] = colors.cur[(k) * 8 + 7]
#define BINK_FILL8(d, k)     \
    ((u32 *)(d))[0] = c;     \
    ((u32 *)(d))[1] = c
#define BINK_FILL16(d)       \
    ((u32 *)(d))[0] = c;     \
    ((u32 *)(d))[1] = c;     \
    ((u32 *)(d))[2] = c;     \
    ((u32 *)(d))[3] = c
#define BINK_PAT8(d, k)                                                             \
    p = *pattern.cur++;                                                             \
    ((u32 *)(d))[0] = (c0 & bink_masks0[p & 15].w) | (c1 & bink_masks1[p & 15].w);  \
    ((u32 *)(d))[1] = (c0 & bink_masks0[p >> 4].w) | (c1 & bink_masks1[p >> 4].w)
// Doubles the two pixels of a u16 into four.
#define BINK_DOUBLE2(w) (((w) << 8) | ((w) & 0xFF)) | (((w) << 16) & 0xFF000000)
#ifdef __MWERKS__
#define BINK_PACK_PAIR(p0, p1) (((p1) | ((p1) << 8)) | (((p0) << 24) | ((p0) << 16)))
#else
// PORT: on little-endian hosts, p0 occupies the low 16 bits and p1 the high 16 bits of the stored u32.
#define BINK_PACK_PAIR(p0, p1) (((p0) | ((p0) << 8)) | (((p1) << 24) | ((p1) << 16)))
#endif

#pragma push
#pragma global_optimizer off  // The optimizer must be off here: it would move one arm out of each if/else on readColors.
// Decodes one Bink plane (8x8 blocks, or 16x16 scaled blocks) into dst, using prev as the previous frame.
// `step` is the block-map step per block (1 for luma, which shares map entries between block pairs, 2 for
// chroma). Stores the number of skipped blocks whose map entry was clear in *skipped and returns the end of the
// plane's data. Structure cross-checked against n100f's ExpandPlane (reference only).
u32 *ExpandPlane(void *dstIn, void *prevIn, u32 width, u32 height, s32 pitch, u32 *data, s32 keyframe, void *blockMapIn,
                 s32 blocksWide, u32 step, void **bufs, u32 flags, u32 *skipped) {
    BinkColorTrees8011 trees;
    s16 block[64];
    Bundle8011 types;
    Bundle8011 subTypes;
    Bundle8011 colors;
    Bundle8011 pattern;
    Bundle8011 xOff;
    Bundle8011 yOff;
    Bundle8011 intraDC;
    Bundle8011 interDC;
    Bundle8011 runs;
    u8 tmp[64];
    BitReader8011 bits;
    s32 x;
    u32 y;
    u8 *dst = dstIn;
    u8 *blockMap = blockMapIn;
    u8 *prev = prevIn;
    u32 idx;
    u32 skipCount;
    void (*readColors)(Bundle8011 *b, BitReader8011 *bits, BinkColorTrees8011 *trees);
    s32 rowSkip;
    s32 i;

    // Initialize bitstream reader and open/prime the nine Bink data bundles.
    rowSkip = pitch * 8 - width;
    idx = 0;
    skipCount = 0;
    bits.start = data;
    bits.next = data;
    bits.count = 0;
    bits.value = 0;
    if (flags & 0x8000) {
        readColors = CheckReadHuff8Bundle;
    } else {
        readColors = NewCheckReadHuff8Bundle;
    }
    OpenReadBundle(bufs[0], &types, 0x200, width, 4, 1, 0);  // 512 values before the width term
    OpenReadBundle(bufs[1], &subTypes, 0x200, width >> 1, 4, 1, 0);
    OpenReadBundle(bufs[2], &colors, 0x200, width, 8, 64, 0);
    OpenReadBundle(bufs[3], &pattern, 0x200, width, 8, 8, 0);
    OpenReadBundle(bufs[4], &xOff, 0x200, width, 5, 1, 1);
    OpenReadBundle(bufs[5], &yOff, 0x200, width, 5, 1, 1);
    OpenReadBundle(bufs[6], &intraDC, 0x200, width, 11, 1, 0);
    OpenReadBundle(bufs[7], &interDC, 0x200, width, 11, 1, 1);
    OpenReadBundle(bufs[8], &runs, 0x200, width, 4, 48, 0);
    StartReadHuff4Bundle(&types, &bits);
    StartReadHuff4Bundle(&subTypes, &bits);
    StartReadHuff8Bundle(&colors, &bits, &trees);
    StartReadHuff4Bundle(&pattern, &bits);
    StartReadHuff4Bundle(&xOff, &bits);
    StartReadHuff4Bundle(&yOff, &bits);
    StartReadHuff4Bundle(&runs, &bits);
    // Decode 8-pixel block rows, refilling every symbol bundle per row.
    for (y = 0; y < height; y += 8) {
        CheckReadRLEHuff4Bundle(&types, &bits);
        CheckReadRLEHuff4Bundle(&subTypes, &bits);
        readColors(&colors, &bits, &trees);
        CheckReadHuff4PairBundle(&pattern, &bits);
        CheckReadHuff4SBundle(&xOff, &bits);
        CheckReadHuff4SBundle(&yOff, &bits);
        CheckReadDelta16Bundle(&intraDC, &bits);
        CheckReadDelta16Bundle(&interDC, &bits);
        CheckReadHuff4Bundle(&runs, &bits);
        for (x = width; x != 0; x -= 8) {
            switch (*types.cur++) {
            case 0: {  // skip: keep the previous frame's block
                u8 *s0;
                u8 *d0;
                u8 *d1;
                u8 *s1;
                s0 = prev;
                d0 = dst;
                d1 = dst + pitch;
                s1 = prev + pitch;
                BINK_ROWS8_2(BINK_ROW_F64, d0, d1, pitch, s0, s1, pitch);
                if (blockMap[idx >> 1] == 0) {
                    skipCount++;
                }
                break;
            }
            case 1:  // scaled: one 8x8 block drawn as 16x16
                if (!((y >> 3) & 1)) {
                    // On even block rows, decode a 2x-scaled 16x16 block subtype.
                    switch (*subTypes.cur++) {
                    case 3: {
                        u32 run;
                        u32 w;
                        u16 *s;
                        u8 *d1;
                        u8 *d0;
                        u32 *next = bits.next;
                        u32 value = bits.value;
                        u32 avail = bits.count;
                        u32 v;
                        BINK_GETBITS(v, 4);
                        d0 = (u8 *)gBinkRunPatterns[v];
                        i = 0;
                        do {
                            BINK_GETBIT(v);
                            if (v & 1) {
                                u8 c = *colors.cur++;
                                for (run = *runs.cur++ + 1; run != 0; run--) {
                                    tmp[d0[i++]] = c;
                                }
                            } else {
                                for (run = *runs.cur++ + 1; run != 0; run--) {
                                    tmp[d0[i++]] = *colors.cur++;
                                }
                            }
                        } while (i < 63);
                        if (i == 63) {
                            tmp[d0[63]] = *colors.cur++;
                        }
                        // Doubled pixels on two destination rows
                        d0 = dst;
                        d1 = dst + pitch;
                        s = (u16 *)tmp;
                        for (i = 0; i < 8; i++) {
                            w = s[0];
                            w = BINK_DOUBLE2(w);
                            ((u32 *)d0)[0] = w;
                            ((u32 *)d1)[0] = w;
                            w = s[1];
                            w = BINK_DOUBLE2(w);
                            ((u32 *)d0)[1] = w;
                            ((u32 *)d1)[1] = w;
                            w = s[2];
                            w = BINK_DOUBLE2(w);
                            ((u32 *)d0)[2] = w;
                            ((u32 *)d1)[2] = w;
                            w = s[3];
                            w = BINK_DOUBLE2(w);
                            ((u32 *)d0)[3] = w;
                            ((u32 *)d1)[3] = w;
                            s += 4;
                            d0 = d1 + pitch;
                            d1 = d0 + pitch;
                        }
                        bits.next = next;
                        bits.value = value;
                        bits.count = avail;
                        break;
                    }
                    case 5: {
                        s32 quant;
                        block[0] = *(s16 *)intraDC.cur;
                        intraDC.cur += 2;
                        ReadBPLossless(block, &bits);
                        BINK_BR_GETBITS(&bits, quant, 4);
                        IntraIdct8x8d(dst, pitch, block, quant);
                        break;
                    }
                    case 6: {
                        u32 c;
                        u8 *d0;
                        u8 *d1;
                        c = *colors.cur++;
                        c |= c << 8;
                        c |= c << 16;
                        d0 = dst;
                        d1 = dst + pitch;
                        BINK_FILL16(d0);
                        for (i = 0; i < 7; i++) {
                            BINK_FILL16(d1);
                            d0 = d1 + pitch;
                            BINK_FILL16(d0);
                            d1 = d0 + pitch;
                        }
                        BINK_FILL16(d1);
                        break;
                    }
                    // Two-color pattern and raw pixel 2x-scaled 16x16 block decoders.
                    case 8: {
                        u32 c0;
                        u32 c1;
                        u8 *d0;
                        u8 *d1;
                        c0 = *colors.cur++;
                        c0 |= c0 << 8;
                        c0 |= c0 << 16;
                        c1 = *colors.cur++;
                        c1 |= c1 << 8;
                        c1 |= c1 << 16;
                        d0 = dst;
                        d1 = dst + pitch;
                        for (i = 0; i < 8; i++) {
                            u32 p = *pattern.cur++;
                            u32 w;
                            w = (c0 & bink_smasks0[p & 3].w) | (c1 & bink_smasks1[p & 3].w);
                            ((u32 *)d0)[0] = w;
                            ((u32 *)d1)[0] = w;
                            w = (c0 & bink_smasks0[(p >> 2) & 3].w) | (c1 & bink_smasks1[(p >> 2) & 3].w);
                            ((u32 *)d0)[1] = w;
                            ((u32 *)d1)[1] = w;
                            w = (c0 & bink_smasks0[(p >> 4) & 3].w) | (c1 & bink_smasks1[(p >> 4) & 3].w);
                            ((u32 *)d0)[2] = w;
                            ((u32 *)d1)[2] = w;
                            w = (c0 & bink_smasks0[p >> 6].w) | (c1 & bink_smasks1[p >> 6].w);
                            ((u32 *)d0)[3] = w;
                            ((u32 *)d1)[3] = w;
                            d0 = d1 + pitch;
                            d1 = d0 + pitch;
                        }
                        break;
                    }
                    case 9: {
                        u32 w;
                        s32 pitch2;
                        u8 *d0;
                        u8 *d1;
                        u32 b;
                        d0 = dst;
                        d1 = dst + pitch;
                        pitch2 = pitch + pitch;
                        if ((UPtrInt)colors.cur & 3) {
                            for (i = 0; i < 8; i++) {
                                b = colors.cur[0];
                                w = colors.cur[1];
                                w = BINK_PACK_PAIR(b, w);
                                ((u32 *)(d0))[0] = w;
                                ((u32 *)(d1))[0] = w;
                                b = colors.cur[2];
                                w = colors.cur[3];
                                w = BINK_PACK_PAIR(b, w);
                                ((u32 *)(d0))[1] = w;
                                ((u32 *)(d1))[1] = w;
                                b = colors.cur[4];
                                w = colors.cur[5];
                                w = BINK_PACK_PAIR(b, w);
                                ((u32 *)(d0))[2] = w;
                                ((u32 *)(d1))[2] = w;
                                b = colors.cur[6];
                                w = colors.cur[7];
                                w = BINK_PACK_PAIR(b, w);
                                ((u32 *)(d0))[3] = w;
                                ((u32 *)(d1))[3] = w;
                                colors.cur += 8;
                                d0 += pitch2;
                                d1 += pitch2;
                            }
                        } else {
                            for (i = 0; i < 8; i++) {
                                w = ((u16 *)colors.cur)[0];
                                w = BINK_DOUBLE2(w);
                                ((u32 *)(d0))[0] = w;
                                ((u32 *)(d1))[0] = w;
                                w = ((u16 *)colors.cur)[1];
                                w = BINK_DOUBLE2(w);
                                ((u32 *)(d0))[1] = w;
                                ((u32 *)(d1))[1] = w;
                                w = ((u16 *)colors.cur)[2];
                                w = BINK_DOUBLE2(w);
                                ((u32 *)(d0))[2] = w;
                                ((u32 *)(d1))[2] = w;
                                w = ((u16 *)colors.cur)[3];
                                w = BINK_DOUBLE2(w);
                                ((u32 *)(d0))[3] = w;
                                ((u32 *)(d1))[3] = w;
                                colors.cur += 8;
                                d0 += pitch2;
                                d1 += pitch2;
                            }
                        }
                        break;
                    }
                    }
                }
                // Mark both covered 8x8 columns in the block map and skip the second.
                blockMap[idx >> 1] = 1;
                idx += step;
                blockMap[idx >> 1] = 1;
                dst += 8;
                prev += 8;
                x -= 8;
                break;
            case 2: {  // motion: copy a block of the previous frame
                u8 *s0;
                u8 *d0;
                u8 *d1;
                u8 *s1;
                blockMap[idx >> 1] = 1;
                s0 = prev + pitch * *(s8 *)yOff.cur++ + *(s8 *)xOff.cur++;
                d0 = dst;
                s1 = s0 + pitch;
                d1 = dst + pitch;
                if (!(((UPtrInt)dst | (UPtrInt)s0) & 7)) {
                    BINK_ROWS8_2(BINK_ROW_F64, d0, d1, pitch, s0, s1, pitch);
                } else if (!(((UPtrInt)dst | (UPtrInt)s0) & 3)) {
                    BINK_ROWS8_2(BINK_ROW_U32, d0, d1, pitch, s0, s1, pitch);
                } else {
                    BINK_ROWS8_2(BINK_ROW_U8, d0, d1, pitch, s0, s1, pitch);
                }
                break;
            }
            case 3: {  // run: runs of one color or of literal colors along a scan order
                u32 run;
                const u8 *scan;
                u32 *next = bits.next;
                u32 value = bits.value;
                u32 avail = bits.count;
                u32 v;
                BINK_GETBITS(v, 4);
                scan = gBinkRunPatterns[v];
                blockMap[idx >> 1] = 1;
                i = 0;
                do {
                    BINK_GETBIT(v);
                    if (v & 1) {
                        u8 c = *colors.cur++;
                        for (run = *runs.cur++ + 1; run != 0; run--) {
                            tmp[scan[i++]] = c;
                        }
                    } else {
                        for (run = *runs.cur++ + 1; run != 0; run--) {
                            tmp[scan[i++]] = *colors.cur++;
                        }
                    }
                } while (i < 63);
                if (i == 63) {
                    tmp[scan[63]] = *colors.cur++;
                }
                {
                    u8 *d0 = dst;
                    u8 *d1 = dst + pitch;
                    BINK_ROWS8_1(BINK_TMP_F64, d0, d1, pitch);
                }
                bits.next = next;
                bits.value = value;
                bits.count = avail;
                break;
            }
            case 4: {  // residue on top of a motion copy
                u8 *src;
                u32 n;
                blockMap[idx >> 1] = 1;
                src = prev + pitch * *(s8 *)yOff.cur++ + *(s8 *)xOff.cur++;
                BINK_BR_GETBITS(&bits, n, 7);
                ReadBPLossyWithMotion(dst, pitch, &bits, n, src, pitch);
                break;
            }
            case 5: {  // intra DCT block
                s32 quant;
                blockMap[idx >> 1] = 1;
                block[0] = *(s16 *)intraDC.cur;
                intraDC.cur += 2;
                ReadBPLossless(block, &bits);
                BINK_BR_GETBITS(&bits, quant, 4);
                IntraIdct8x8(dst, pitch, block, quant);
                break;
            }
            case 6: {  // fill with one color
                u32 c;
                u8 *d0;
                u8 *d1;
                d0 = dst;
                d1 = dst + pitch;
                c = *colors.cur++;
                blockMap[idx >> 1] = 1;
                c |= c << 8;
                c |= c << 16;
                BINK_ROWS8_1(BINK_FILL8, d0, d1, pitch);
                break;
            }
            case 7: {  // inter DCT block on top of a motion copy
                u8 *src;
                s32 quant;
                blockMap[idx >> 1] = 1;
                src = prev + pitch * *(s8 *)yOff.cur++ + *(s8 *)xOff.cur++;
                block[0] = *(s16 *)interDC.cur;
                interDC.cur += 2;
                ReadBPLossless(block, &bits);
                BINK_BR_GETBITS(&bits, quant, 4);
                FastmIDCT8x8WithMotion(dst, pitch, block, quant, src, pitch);
                break;
            }
            case 8: {  // two-color pattern
                u32 c0;
                u32 c1;
                u8 *d0;
                u8 *d1;
                u32 p;
                d0 = dst;
                d1 = dst + pitch;
                c0 = *colors.cur++;
                c1 = *colors.cur++;
                blockMap[idx >> 1] = 1;
                c0 |= c0 << 8;
                c0 |= c0 << 16;
                c1 |= c1 << 8;
                c1 |= c1 << 16;
                BINK_ROWS8_1(BINK_PAT8, d0, d1, pitch);
                break;
            }
            case 9:  // raw pixels
                blockMap[idx >> 1] = 1;
                {
                    u8 *d0 = dst;
                    u8 *d1 = dst + pitch;
                    if (!(((UPtrInt)dst | (UPtrInt)colors.cur) & 7)) {
                        BINK_ROWS8_1(BINK_RAW_F64, d0, d1, pitch);
                    } else if (!(((UPtrInt)dst | (UPtrInt)colors.cur) & 3)) {
                        BINK_ROWS8_1(BINK_RAW_U32, d0, d1, pitch);
                    } else {
                        BINK_ROWS8_1(BINK_RAW_U8, d0, d1, pitch);
                    }
                }
                colors.cur += 64;
                break;
            }
            idx += step;
            dst += 8;
            prev += 8;
        }
        // Advance block map and plane pointers to the next 8-pixel row.
        if (step == 1) {
            if (y & 8) {
                blockMap += blocksWide;
            }
        } else {
            blockMap += blocksWide;
        }
        idx = 0;
        dst += rowSkip;
        prev += rowSkip;
    }
    *skipped = skipCount;
    bits.count = 0;
    return bits.next;
}
#pragma pop

// Decodes a video frame into the next frame buffer (alpha, luma, then the two chroma planes); returns the number
// of skipped blocks in the luma plane (in block pairs).
u32 ExpandBink(void *video, PtrInt blockMap, s32 blocksWide, s32 *data, s32 keyframe, PtrInt bufs, s32 flags,
                s32 videoFlags) {
    s32 cur;
    BinkFrameBuffers8011 *v = video;
    u32 result;
    s32 old = v->current_frame;
    u32 *end;
    if (v->frames[old ^ 1].y.buffer != 0) {
        v->current_frame = old ^ 1;
    }
    cur = v->current_frame;
    result = 0;
    if (videoFlags & 0x100000) {
        if (flags & 0x100000) {
            ExpandPlane(v->frames[cur].a.buffer, v->frames[old].a.buffer, v->width, v->height,
                        v->frames[old].a.pitch, (u32 *)(data + 1), keyframe, (u8 *)blockMap, blocksWide, 1,
                        (void **)bufs, flags, &result);
        }
        data = (s32 *)((u8 *)data + *data);
    }
    result = 0;
    if (!(flags & 0x8000)) {
        data++;
    }
    end = ExpandPlane(v->frames[cur].y.buffer, v->frames[old].y.buffer, v->width, v->height, v->frames[old].y.pitch,
                      (u32 *)data, keyframe, (u8 *)blockMap, blocksWide, 1, (void **)bufs, flags, &result);
    if (!(flags & 0x8000)) {
        end = (u32 *)((u8 *)data + data[-1] - 4);
    }
    result >>= 2;
    if (!(flags & 0x20000)) {
        end = ExpandPlane(v->frames[cur].cr.buffer, v->frames[old].cr.buffer, v->cWidth, v->cHeight,
                          v->frames[old].cr.pitch, end, keyframe, (u8 *)blockMap, blocksWide, 2, (void **)bufs,
                          flags, &result);
        result = 0;
        ExpandPlane(v->frames[cur].cb.buffer, v->frames[old].cb.buffer, v->cWidth, v->cHeight,
                    v->frames[old].cb.pitch, end, keyframe, (u8 *)blockMap, blocksWide, 2, (void **)bufs, flags,
                    &result);
    }
    return result;
}

extern u32 gPushedTotal;  // total size of the pushed allocations
extern u32 gPushedCount;
// pushmalloc: registers *slot for the next batched allocation (popmalloc = popmalloc). Sizes are rounded to
// 32 bytes and padded so consecutive buffers start in different cache sets; the registration arrays double
// when full.
void pushmalloc(void **slot, u32 amount) {
    if (gPushedCapacity == gPushedCount) {
        // One block for the doubled list: the slots, then their sizes.
        void ***slots = radmalloc(gPushedCapacity * (2 * (sizeof(void **) + sizeof(u32))));
        u32 *sizes = (u32 *)((u8 *)slots + gPushedCapacity * (2 * sizeof(void **)));
        memcpy(slots, gPushedSlots, gPushedCapacity * sizeof(void **));
        memcpy(sizes, gPushedSizes, gPushedCapacity * sizeof(u32));
        gPushedCapacity *= 2;
        if (gPushedCapacity != 64) {
            radfree(gPushedSlots);
        }
        gPushedSlots = slots;
        gPushedSizes = sizes;
    }
    amount = (amount + 31) & ~31;
    amount += ((((gPushedTotal >> 5) & 31) + 33 - ((amount >> 5) & 31)) << 5) & 0x3E0;
    gPushedTotal += amount;
    gPushedSizes[gPushedCount] = amount;
    gPushedSlots[gPushedCount++] = slot;
}

// Returns the padded allocation total accumulated since the last popmalloc, which resets it to zero.
u32 GetBinkPushedTotal(void) {
    return gPushedTotal;
}

extern u32 gPushedCount;
// Allocates one block for all the pending buffers, hands each its slice and returns the block.
void *popmalloc(s32 bytes) {
    s32 size = (bytes + 0x1F) & ~0x1F;
    u32 i;
    u8 *block = radmalloc(gPushedTotal + size);
    u8 *p;
    gPushedTotal = 0;
    if (block != 0) {
        p = block + size;
        for (i = 0; i < gPushedCount; i++) {
            *gPushedSlots[i] = p;
            p += gPushedSizes[i];
        }
    }
    gPushedCount = 0;
    return block;
}

// Stores the user allocation and free callbacks for subsequent RAD allocations.
void RADSetMemory(void *malloc_callback, void *free_callback) {
    gRadUserMalloc = malloc_callback;
    gRadUserFree = free_callback;
}

extern void *gRadUserMalloc;
extern void *gRadUserFree;
extern u32 gPushedCount;
extern void *radmalloc(s32);
// Returns 0 for a size of 0 or 0xFFFFFFFF. Else allocates bytes + 0x40 from gRadUserMalloc, or from malloc when it is
// unset or returns 0 (a result of -1 returns 0), and returns a 32-byte-aligned pointer inside the block. The byte
// before it holds the offset, the one before that the mode (3 callback, 0 malloc); mode 3 also stores gRadUserFree.
void *radmalloc(s32 bytes) {
    PtrInt base;
    u8 offset;
    u32 mode;
    PtrInt result;
    if (bytes == 0 || (u32)bytes == 0xFFFFFFFF) return 0;
    if (gRadUserMalloc != 0) {
        result = ((PtrInt (*)(s32))gRadUserMalloc)(bytes + 0x40);
        if (result != 0) {
            if (result == -1) return 0;
            mode = 3;
            goto got_memory;
        }
    }
    result = (PtrInt)malloc(bytes + 0x40);
    if (result == 0) return 0;
    mode = 0;
got_memory:  // the block is from the game's own malloc function (mode 3) or from malloc (mode 0)
    base = result;
    offset = 0x40 - (base & 0x1F);
    result += offset;
    *((u8 *)result - 1) = offset;
    *((u8 *)result - 2) = mode;
    if (mode == 3) *(void **)(result - (4 + sizeof(void *))) = gRadUserFree;  // below the offset and mode bytes
    return (void *)result;
}

// Frees a block from radmalloc: the bytes before it hold the alignment offset and which allocator made it.
void radfree(void *allocation) {
    u8 *ptr = allocation;
    if (ptr == 0) return;
    if (ptr[-2] == 3) ((void (*)(void *))*(void **)(ptr - (4 + sizeof(void *))))(ptr - ptr[-1]);
    else free(ptr - ptr[-1]);
}

// In-place real-data transform of n floats in a, forward when isgn >= 0; builds the weights in w when n > ip[0] * 4,
// the cosines at w + nw when n > ip[1] * 4. Forward: cftfsub, rftfsub, then a[0], a[1] become their sum and difference.
// Backward: a[0], a[1] become half those, then rftbsub, cftbsub. rft*sub needs n > 4, cft*sub n >= 4.
void rdft(int n, int isgn, f32 *a, int *ip, f32 *w)
{
    void makewt(int nw, int *ip, f32 *w);
    void makect(int nc, int *ip, f32 *c);
    void cftfsub(int n, f32 *a, int *ip, int nw, f32 *w);
    void cftbsub(int n, f32 *a, int *ip, int nw, f32 *w);
    void rftfsub(int n, f32 *a, int nc, f32 *c);
    void rftbsub(int n, f32 *a, int nc, f32 *c);
    int nw, nc;
    f32 xi;
    
    nw = ip[0];
    if (n > (nw << 2)) {
        nw = n >> 2;
        makewt(nw, ip, w);
    }
    nc = ip[1];
    if (n > (nc << 2)) {
        nc = n >> 2;
        makect(nc, ip, w + nw);
    }
    if (isgn >= 0) {
        if (n > 4) {
            cftfsub(n, a, ip + 2, nw, w);
            rftfsub(n, a, nc, w + nw);
        } else if (n == 4) {
            cftfsub(n, a, ip + 2, nw, w);
        }
        xi = a[0] - a[1];
        a[0] += a[1];
        a[1] = xi;
    } else {
        a[1] = 0.5f * (a[0] - a[1]);
        a[0] -= a[1];
        if (n > 4) {
            rftbsub(n, a, nc, w + nw);
            cftbsub(n, a, ip + 2, nw, w);
        } else if (n == 4) {
            cftbsub(n, a, ip + 2, nw, w);
        }
    }
}

// In-place cosine transform of n floats in a (isgn >= 0 forward, else backward), with tables as in rdft but n cosine
// entries. Backward folds neighbouring pairs of a, then runs rftbsub, cftbsub, dctsub; forward runs dctsub, cftfsub,
// rftfsub, then a pair fold that puts a[0] - a[1] in a[n - 1] (rft*sub only for n > 4, cft*sub for n >= 4).
void ddct(int n, int isgn, f32 *a, int *ip, f32 *w)
{
    void makewt(int nw, int *ip, f32 *w);
    void makect(int nc, int *ip, f32 *c);
    void cftfsub(int n, f32 *a, int *ip, int nw, f32 *w);
    void cftbsub(int n, f32 *a, int *ip, int nw, f32 *w);
    void rftfsub(int n, f32 *a, int nc, f32 *c);
    void rftbsub(int n, f32 *a, int nc, f32 *c);
    void dctsub(int n, f32 *a, int nc, f32 *c);
    int j, nw, nc;
    f32 xr;
    
    nw = ip[0];
    if (n > (nw << 2)) {
        nw = n >> 2;
        makewt(nw, ip, w);
    }
    nc = ip[1];
    if (n > nc) {
        nc = n;
        makect(nc, ip, w + nw);
    }
    if (isgn < 0) {
        xr = a[n - 1];
        for (j = n - 2; j >= 2; j -= 2) {
            a[j + 1] = a[j] - a[j - 1];
            a[j] += a[j - 1];
        }
        a[1] = a[0] - xr;
        a[0] += xr;
        if (n > 4) {
            rftbsub(n, a, nc, w + nw);
            cftbsub(n, a, ip + 2, nw, w);
        } else if (n == 4) {
            cftbsub(n, a, ip + 2, nw, w);
        }
    }
    dctsub(n, a, nc, w + nw);
    if (isgn >= 0) {
        if (n > 4) {
            cftfsub(n, a, ip + 2, nw, w);
            rftfsub(n, a, nc, w + nw);
        } else if (n == 4) {
            cftfsub(n, a, ip + 2, nw, w);
        }
        xr = a[0] - a[1];
        a[0] += a[1];
        for (j = 2; j < n; j += 2) {
            a[j - 1] = a[j] - a[j + 1];
            a[j] += a[j + 1];
        }
        a[n - 1] = xr;
    }
}

// The float build of the package spells Ooura's atan(1.0) as the float constant pi/4.

void makewt(int nw, int *ip, f32 *w)
{
    int j, nwh, nw0, nw1;
    f32 delta, wn4r, wk1r, wk1i, wk3r, wk3i;
    
    ip[0] = nw;
    ip[1] = 1;
    if (nw > 2) {
        nwh = nw >> 1;
        delta = 0.785398185f / nwh;  // atan(1.0) / nwh
        wn4r = cosf(delta * nwh);
        w[0] = 1;
        w[1] = wn4r;
        if (nwh >= 4) {
            w[2] = 0.5f / cosf(delta * 2);
            w[3] = 0.5f / cosf(delta * 6);
        }
        for (j = 4; j < nwh; j += 4) {
            w[j] = cosf(delta * j);
            w[j + 1] = sinf(delta * j);
            w[j + 2] = cosf(3 * delta * j);
            w[j + 3] = sinf(3 * delta * j);
        }
        nw0 = 0;
        while (nwh > 2) {
            nw1 = nw0 + nwh;
            nwh >>= 1;
            w[nw1] = 1;
            w[nw1 + 1] = wn4r;
            if (nwh >= 4) {
                wk1r = w[nw0 + 4];
                wk3r = w[nw0 + 6];
                w[nw1 + 2] = 0.5f / wk1r;
                w[nw1 + 3] = 0.5f / wk3r;
            }
            for (j = 4; j < nwh; j += 4) {
                wk1r = w[nw0 + 2 * j];
                wk1i = w[nw0 + 2 * j + 1];
                wk3r = w[nw0 + 2 * j + 2];
                wk3i = w[nw0 + 2 * j + 3];
                w[nw1 + j] = wk1r;
                w[nw1 + j + 1] = wk1i;
                w[nw1 + j + 2] = wk3r;
                w[nw1 + j + 3] = wk3i;
            }
            nw0 = nw1;
        }
    }
}


// Sets ip[1] = nc; when nc > 1, with nch = nc >> 1 and delta = 0.785398185f / nch, sets c[0] = cosf(delta * nch) and
// c[nch] = 0.5f * c[0], and for j = 1 to nch - 1, c[j] = 0.5f * cosf(delta * j) and c[nc - j] = 0.5f * sinf(delta * j).
void makect(int nc, int *ip, f32 *c)
{
    int j, nch;
    f32 delta;
    
    ip[1] = nc;
    if (nc > 1) {
        nch = nc >> 1;
        delta = 0.785398185f / nch;  // atan(1.0) / nch
        c[0] = cosf(delta * nch);
        c[nch] = 0.5f * c[0];
        for (j = 1; j < nch; j++) {
            c[j] = 0.5f * cosf(delta * j);
            c[nc - j] = 0.5f * sinf(delta * j);
        }
    }
}


#define CDFT_RECURSIVE_N 512  /* length of the recursive FFT mode, <= (L1 cache size) / 16 */

// rdft and ddct use this forward complex transform. The length selects
// a small fixed transform or a larger pass with bit reversal.
void cftfsub(int n, f32 *a, int *ip, int nw, f32 *w)
{
    void bitrv2(int n, int *ip, f32 *a);
    void bitrv216(f32 *a);
    void bitrv208(f32 *a);
    void cftf1st(int n, f32 *a, f32 *w);
    void cftrec1(int n, f32 *a, int nw, f32 *w);
    void cftrec2(int n, f32 *a, int nw, f32 *w);
    void cftexp1(int n, f32 *a, int nw, f32 *w);
    void cftfx41(int n, f32 *a, int nw, f32 *w);
    void cftf161(f32 *a, f32 *w);
    void cftf081(f32 *a, f32 *w);
    void cftf040(f32 *a);
    void cftx020(f32 *a);
    int m;
    
    if (n > 32) {
        m = n >> 2;
        cftf1st(n, a, &w[nw - m]);
        if (n > CDFT_RECURSIVE_N) {
            cftrec1(m, a, nw, w);
            cftrec2(m, &a[m], nw, w);
            cftrec1(m, &a[2 * m], nw, w);
            cftrec1(m, &a[3 * m], nw, w);
        } else if (m > 32) {
            cftexp1(n, a, nw, w);
        } else {
            cftfx41(n, a, nw, w);
        }
        bitrv2(n, ip, a);
    } else if (n > 8) {
        if (n == 32) {
            cftf161(a, &w[nw - 8]);
            bitrv216(a);
        } else {
            cftf081(a, w);
            bitrv208(a);
        }
    } else if (n == 8) {
        cftf040(a);
    } else if (n == 4) {
        cftx020(a);
    }
}

// For n > 32: a first pass (cftb1st) with &w[nw - n/4], then the four quarters of a (cftrec1/cftrec2 above 512, else
// cftexp1 or cftfx41), then bitrv2conj. For n of 9 to 32 it runs cftf161 with bitrv216neg (n == 32) or cftf081 with
// bitrv208neg; n == 8 runs cftb040, n == 4 runs cftx020. Same shape as cftfsub, but with the b/neg/conj variants.
void cftbsub(int n, f32 *a, int *ip, int nw, f32 *w)
{
    void bitrv2conj(int n, int *ip, f32 *a);
    void bitrv216neg(f32 *a);
    void bitrv208neg(f32 *a);
    void cftb1st(int n, f32 *a, f32 *w);
    void cftrec1(int n, f32 *a, int nw, f32 *w);
    void cftrec2(int n, f32 *a, int nw, f32 *w);
    void cftexp1(int n, f32 *a, int nw, f32 *w);
    void cftfx41(int n, f32 *a, int nw, f32 *w);
    void cftf161(f32 *a, f32 *w);
    void cftf081(f32 *a, f32 *w);
    void cftb040(f32 *a);
    void cftx020(f32 *a);
    int m;
    
    if (n > 32) {
        m = n >> 2;
        cftb1st(n, a, &w[nw - m]);
        if (n > CDFT_RECURSIVE_N) {
            cftrec1(m, a, nw, w);
            cftrec2(m, &a[m], nw, w);
            cftrec1(m, &a[2 * m], nw, w);
            cftrec1(m, &a[3 * m], nw, w);
        } else if (m > 32) {
            cftexp1(n, a, nw, w);
        } else {
            cftfx41(n, a, nw, w);
        }
        bitrv2conj(n, ip, a);
    } else if (n > 8) {
        if (n == 32) {
            cftf161(a, &w[nw - 8]);
            bitrv216neg(a);
        } else {
            cftf081(a, w);
            bitrv208neg(a);
        }
    } else if (n == 8) {
        cftb040(a);
    } else if (n == 4) {
        cftx020(a);
    }
}

// Builds the index table ip (ip[0] = 0; while (m << 3) < l it halves l and sets ip[m + j] = ip[j] + l, doubling m),
// then uses it to swap complex values (float pairs a[j1], a[j1 + 1] and a[k1], a[k1 + 1]) into bit-reversed order.
// Does 4 swaps per (j, k) pair, j < k, when (m << 3) == l (plus one extra swap per k), else 2 per pair.
void bitrv2(int n, int *ip, f32 *a) {
    int j, j1, k, k1, l, m, m2;
    f32 xr, xi, yr, yi;

    ip[0] = 0;
    l = n;
    m = 1;
    while ((m << 3) < l) {
        l >>= 1;
        for (j = 0; j < m; j++) {
            ip[m + j] = ip[j] + l;
        }
        m <<= 1;
    }
    m2 = 2 * m;
    if ((m << 3) == l) {
        for (k = 0; k < m; k++) {
            for (j = 0; j < k; j++) {
                j1 = 2 * j + ip[k];
                k1 = 2 * k + ip[j];
                xr = a[j1];
                xi = a[j1 + 1];
                yr = a[k1];
                yi = a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 += 2 * m2;
                xr = a[j1];
                xi = a[j1 + 1];
                yr = a[k1];
                yi = a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 -= m2;
                xr = a[j1];
                xi = a[j1 + 1];
                yr = a[k1];
                yi = a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 += 2 * m2;
                xr = a[j1];
                xi = a[j1 + 1];
                yr = a[k1];
                yi = a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
            }
            // On the diagonal (j == k), only the middle two of the four complex values trade places
            j1 = 2 * k + m2 + ip[k];
            k1 = j1 + m2;
            xr = a[j1];
            xi = a[j1 + 1];
            yr = a[k1];
            yi = a[k1 + 1];
            a[j1] = yr;
            a[j1 + 1] = yi;
            a[k1] = xr;
            a[k1 + 1] = xi;
        }
    } else {
        for (k = 1; k < m; k++) {
            for (j = 0; j < k; j++) {
                j1 = 2 * j + ip[k];
                k1 = 2 * k + ip[j];
                xr = a[j1];
                xi = a[j1 + 1];
                yr = a[k1];
                yi = a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 += m2;
                xr = a[j1];
                xi = a[j1 + 1];
                yr = a[k1];
                yi = a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
            }
        }
    }
}

// Same table and same pair swaps as bitrv2, but every moved complex value has its imaginary part negated, and the
// imaginary part of the values that are not swapped is negated in place, so a is permuted and conjugated.
void bitrv2conj(int n, int *ip, f32 *a) {
    int j, j1, k, k1, l, m, m2;
    f32 xr, xi, yr, yi;

    ip[0] = 0;
    l = n;
    m = 1;
    while ((m << 3) < l) {
        l >>= 1;
        for (j = 0; j < m; j++) {
            ip[m + j] = ip[j] + l;
        }
        m <<= 1;
    }
    m2 = 2 * m;
    if ((m << 3) == l) {
        for (k = 0; k < m; k++) {
            for (j = 0; j < k; j++) {
                j1 = 2 * j + ip[k];
                k1 = 2 * k + ip[j];
                xr = a[j1];
                xi = -a[j1 + 1];
                yr = a[k1];
                yi = -a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 += 2 * m2;
                xr = a[j1];
                xi = -a[j1 + 1];
                yr = a[k1];
                yi = -a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 -= m2;
                xr = a[j1];
                xi = -a[j1 + 1];
                yr = a[k1];
                yi = -a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 += 2 * m2;
                xr = a[j1];
                xi = -a[j1 + 1];
                yr = a[k1];
                yi = -a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
            }
            // On the diagonal (j == k), conjugate all four values but swap only the middle two
            k1 = 2 * k + ip[k];
            a[k1 + 1] = -a[k1 + 1];
            j1 = k1 + m2;
            k1 = j1 + m2;
            xr = a[j1];
            xi = -a[j1 + 1];
            yr = a[k1];
            yi = -a[k1 + 1];
            a[j1] = yr;
            a[j1 + 1] = yi;
            a[k1] = xr;
            a[k1 + 1] = xi;
            k1 += m2;
            a[k1 + 1] = -a[k1 + 1];
        }
    } else {
        a[1] = -a[1];
        a[m2 + 1] = -a[m2 + 1];
        for (k = 1; k < m; k++) {
            for (j = 0; j < k; j++) {
                j1 = 2 * j + ip[k];
                k1 = 2 * k + ip[j];
                xr = a[j1];
                xi = -a[j1 + 1];
                yr = a[k1];
                yi = -a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
                j1 += m2;
                k1 += m2;
                xr = a[j1];
                xi = -a[j1 + 1];
                yr = a[k1];
                yi = -a[k1 + 1];
                a[j1] = yr;
                a[j1 + 1] = yi;
                a[k1] = xr;
                a[k1 + 1] = xi;
            }
            k1 = 2 * k + ip[k];
            a[k1 + 1] = -a[k1 + 1];
            a[k1 + m2 + 1] = -a[k1 + m2 + 1];
        }
    }
}

// Permutes the 16 complex values (32 floats) of a in place; the values at complex positions 0, 6, 9 and 15 stay
// where they are and the other 12 move to fixed positions.
void bitrv216(f32 *a)
{
    f32 x1r, x1i, x2r, x2i, x3r, x3i, x4r, x4i, 
        x5r, x5i, x7r, x7i, x8r, x8i, x10r, x10i, 
        x11r, x11i, x12r, x12i, x13r, x13i, x14r, x14i;
    
    x1r = a[2];
    x1i = a[3];
    x2r = a[4];
    x2i = a[5];
    x3r = a[6];
    x3i = a[7];
    x4r = a[8];
    x4i = a[9];
    x5r = a[10];
    x5i = a[11];
    x7r = a[14];
    x7i = a[15];
    x8r = a[16];
    x8i = a[17];
    x10r = a[20];
    x10i = a[21];
    x11r = a[22];
    x11i = a[23];
    x12r = a[24];
    x12i = a[25];
    x13r = a[26];
    x13i = a[27];
    x14r = a[28];
    x14i = a[29];
    a[2] = x8r;
    a[3] = x8i;
    a[4] = x4r;
    a[5] = x4i;
    a[6] = x12r;
    a[7] = x12i;
    a[8] = x2r;
    a[9] = x2i;
    a[10] = x10r;
    a[11] = x10i;
    a[14] = x14r;
    a[15] = x14i;
    a[16] = x1r;
    a[17] = x1i;
    a[20] = x5r;
    a[21] = x5i;
    a[22] = x13r;
    a[23] = x13i;
    a[24] = x3r;
    a[25] = x3i;
    a[26] = x11r;
    a[27] = x11i;
    a[28] = x7r;
    a[29] = x7i;
}

// Permutes the 16 complex values (32 floats) of a in place; only position 0 stays, the other 15 move to fixed
// positions (a different permutation from bitrv216). No values are negated.
void bitrv216neg(f32 *a)
{
    f32 x1r, x1i, x2r, x2i, x3r, x3i, x4r, x4i, 
        x5r, x5i, x6r, x6i, x7r, x7i, x8r, x8i, 
        x9r, x9i, x10r, x10i, x11r, x11i, x12r, x12i, 
        x13r, x13i, x14r, x14i, x15r, x15i;
    
    x1r = a[2];
    x1i = a[3];
    x2r = a[4];
    x2i = a[5];
    x3r = a[6];
    x3i = a[7];
    x4r = a[8];
    x4i = a[9];
    x5r = a[10];
    x5i = a[11];
    x6r = a[12];
    x6i = a[13];
    x7r = a[14];
    x7i = a[15];
    x8r = a[16];
    x8i = a[17];
    x9r = a[18];
    x9i = a[19];
    x10r = a[20];
    x10i = a[21];
    x11r = a[22];
    x11i = a[23];
    x12r = a[24];
    x12i = a[25];
    x13r = a[26];
    x13i = a[27];
    x14r = a[28];
    x14i = a[29];
    x15r = a[30];
    x15i = a[31];
    // Write pairs with odd input indices first, then those with even indices. Pair 0 stays in place.
    a[2] = x15r;
    a[3] = x15i;
    a[4] = x7r;
    a[5] = x7i;
    a[6] = x11r;
    a[7] = x11i;
    a[8] = x3r;
    a[9] = x3i;
    a[10] = x13r;
    a[11] = x13i;
    a[12] = x5r;
    a[13] = x5i;
    a[14] = x9r;
    a[15] = x9i;
    a[16] = x1r;
    a[17] = x1i;
    a[18] = x14r;
    a[19] = x14i;
    a[20] = x6r;
    a[21] = x6i;
    a[22] = x10r;
    a[23] = x10i;
    a[24] = x2r;
    a[25] = x2i;
    a[26] = x12r;
    a[27] = x12i;
    a[28] = x4r;
    a[29] = x4i;
    a[30] = x8r;
    a[31] = x8i;
}

// Permutes the 8 complex values (16 floats) of a in place: positions 1 and 4 swap, positions 3 and 6 swap, and the
// others stay.
void bitrv208(f32 *a)
{
    f32 x1r, x1i, x3r, x3i, x4r, x4i, x6r, x6i;
    
    x1r = a[2];
    x1i = a[3];
    x3r = a[6];
    x3i = a[7];
    x4r = a[8];
    x4i = a[9];
    x6r = a[12];
    x6i = a[13];
    a[2] = x4r;
    a[3] = x4i;
    a[6] = x6r;
    a[7] = x6i;
    a[8] = x1r;
    a[9] = x1i;
    a[12] = x3r;
    a[13] = x3i;
}

// Permutes the 8 complex values (16 floats) of a in place; only position 0 stays, the other 7 move to fixed
// positions (a different permutation from bitrv208). No values are negated.
void bitrv208neg(f32 *a)
{
    f32 x1r, x1i, x2r, x2i, x3r, x3i, x4r, x4i, 
        x5r, x5i, x6r, x6i, x7r, x7i;
    
    x1r = a[2];
    x1i = a[3];
    x2r = a[4];
    x2i = a[5];
    x3r = a[6];
    x3i = a[7];
    x4r = a[8];
    x4i = a[9];
    x5r = a[10];
    x5i = a[11];
    x6r = a[12];
    x6i = a[13];
    x7r = a[14];
    x7i = a[15];
    a[2] = x7r;
    a[3] = x7i;
    a[4] = x3r;
    a[5] = x3i;
    a[6] = x5r;
    a[7] = x5i;
    a[8] = x1r;
    a[9] = x1i;
    a[10] = x6r;
    a[11] = x6i;
    a[12] = x2r;
    a[13] = x2i;
    a[14] = x4r;
    a[15] = x4i;
}

// A radix-4 butterfly pass over the four quarters of a (spaced m = 2 * (n >> 3) floats apart, complex pairs), with
// twiddles from w. Does index 0 first, then walks j up from 2 and m - j down in steps of 4 floats, then finishes
// the middle with the constant wn4r = w[1] (csc1 = w[2], csc3 = w[3]).
void cftf1st(int n, f32 *a, f32 *w)
{
    int j, j0, j1, j2, j3, k, m, mh;
    f32 wn4r, csc1, csc3, wk1r, wk1i, wk3r, wk3i, 
        wd1r, wd1i, wd3r, wd3i;
    f32 x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, 
        y0r, y0i, y1r, y1i, y2r, y2i, y3r, y3i;
    
    mh = n >> 3;
    m = 2 * mh;
    j1 = m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[0] + a[j2];
    x0i = a[1] + a[j2 + 1];
    x1r = a[0] - a[j2];
    x1i = a[1] - a[j2 + 1];
    x2r = a[j1] + a[j3];
    x2i = a[j1 + 1] + a[j3 + 1];
    x3r = a[j1] - a[j3];
    x3i = a[j1 + 1] - a[j3 + 1];
    a[0] = x0r + x2r;
    a[1] = x0i + x2i;
    a[j1] = x0r - x2r;
    a[j1 + 1] = x0i - x2i;
    a[j2] = x1r - x3i;
    a[j2 + 1] = x1i + x3r;
    a[j3] = x1r + x3i;
    a[j3 + 1] = x1i - x3r;
    wn4r = w[1];
    csc1 = w[2];
    csc3 = w[3];
    wd1r = 1;
    wd1i = 0;
    wd3r = 1;
    wd3i = 0;
    k = 0;
    // Use interpolated twiddles at j and the next table values at j + 2
    for (j = 2; j < mh - 2; j += 4) {
        k += 4;
        wk1r = csc1 * (wd1r + w[k]);
        wk1i = csc1 * (wd1i + w[k + 1]);
        wk3r = csc3 * (wd3r + w[k + 2]);
        wk3i = csc3 * (wd3i - w[k + 3]);
        wd1r = w[k];
        wd1i = w[k + 1];
        wd3r = w[k + 2];
        wd3i = -w[k + 3];
        j1 = j + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j] + a[j2];
        x0i = a[j + 1] + a[j2 + 1];
        x1r = a[j] - a[j2];
        x1i = a[j + 1] - a[j2 + 1];
        y0r = a[j + 2] + a[j2 + 2];
        y0i = a[j + 3] + a[j2 + 3];
        y1r = a[j + 2] - a[j2 + 2];
        y1i = a[j + 3] - a[j2 + 3];
        x2r = a[j1] + a[j3];
        x2i = a[j1 + 1] + a[j3 + 1];
        x3r = a[j1] - a[j3];
        x3i = a[j1 + 1] - a[j3 + 1];
        y2r = a[j1 + 2] + a[j3 + 2];
        y2i = a[j1 + 3] + a[j3 + 3];
        y3r = a[j1 + 2] - a[j3 + 2];
        y3i = a[j1 + 3] - a[j3 + 3];
        a[j] = x0r + x2r;
        a[j + 1] = x0i + x2i;
        a[j + 2] = y0r + y2r;
        a[j + 3] = y0i + y2i;
        a[j1] = x0r - x2r;
        a[j1 + 1] = x0i - x2i;
        a[j1 + 2] = y0r - y2r;
        a[j1 + 3] = y0i - y2i;
        x0r = x1r - x3i;
        x0i = x1i + x3r;
        a[j2] = wk1r * x0r - wk1i * x0i;
        a[j2 + 1] = wk1r * x0i + wk1i * x0r;
        x0r = y1r - y3i;
        x0i = y1i + y3r;
        a[j2 + 2] = wd1r * x0r - wd1i * x0i;
        a[j2 + 3] = wd1r * x0i + wd1i * x0r;
        x0r = x1r + x3i;
        x0i = x1i - x3r;
        a[j3] = wk3r * x0r + wk3i * x0i;
        a[j3 + 1] = wk3r * x0i - wk3i * x0r;
        x0r = y1r + y3i;
        x0i = y1i - y3r;
        a[j3 + 2] = wd3r * x0r + wd3i * x0i;
        a[j3 + 3] = wd3r * x0i - wd3i * x0r;
        // Swap the twiddle components for the two mirrored positions
        j0 = m - j;
        j1 = j0 + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j0] + a[j2];
        x0i = a[j0 + 1] + a[j2 + 1];
        x1r = a[j0] - a[j2];
        x1i = a[j0 + 1] - a[j2 + 1];
        y0r = a[j0 - 2] + a[j2 - 2];
        y0i = a[j0 - 1] + a[j2 - 1];
        y1r = a[j0 - 2] - a[j2 - 2];
        y1i = a[j0 - 1] - a[j2 - 1];
        x2r = a[j1] + a[j3];
        x2i = a[j1 + 1] + a[j3 + 1];
        x3r = a[j1] - a[j3];
        x3i = a[j1 + 1] - a[j3 + 1];
        y2r = a[j1 - 2] + a[j3 - 2];
        y2i = a[j1 - 1] + a[j3 - 1];
        y3r = a[j1 - 2] - a[j3 - 2];
        y3i = a[j1 - 1] - a[j3 - 1];
        a[j0] = x0r + x2r;
        a[j0 + 1] = x0i + x2i;
        a[j0 - 2] = y0r + y2r;
        a[j0 - 1] = y0i + y2i;
        a[j1] = x0r - x2r;
        a[j1 + 1] = x0i - x2i;
        a[j1 - 2] = y0r - y2r;
        a[j1 - 1] = y0i - y2i;
        x0r = x1r - x3i;
        x0i = x1i + x3r;
        a[j2] = wk1i * x0r - wk1r * x0i;
        a[j2 + 1] = wk1i * x0i + wk1r * x0r;
        x0r = y1r - y3i;
        x0i = y1i + y3r;
        a[j2 - 2] = wd1i * x0r - wd1r * x0i;
        a[j2 - 1] = wd1i * x0i + wd1r * x0r;
        x0r = x1r + x3i;
        x0i = x1i - x3r;
        a[j3] = wk3i * x0r + wk3r * x0i;
        a[j3 + 1] = wk3i * x0i - wk3r * x0r;
        x0r = y1r + y3i;
        x0i = y1i - y3r;
        a[j3 - 2] = wd3i * x0r + wd3r * x0i;
        a[j3 - 1] = wd3i * x0i - wd3r * x0r;
    }
    // Finish the three butterflies at mh - 2, mh and mh + 2
    wk1r = csc1 * (wd1r + wn4r);
    wk1i = csc1 * (wd1i + wn4r);
    wk3r = csc3 * (wd3r - wn4r);
    wk3i = csc3 * (wd3i - wn4r);
    j0 = mh;
    j1 = j0 + m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[j0 - 2] + a[j2 - 2];
    x0i = a[j0 - 1] + a[j2 - 1];
    x1r = a[j0 - 2] - a[j2 - 2];
    x1i = a[j0 - 1] - a[j2 - 1];
    x2r = a[j1 - 2] + a[j3 - 2];
    x2i = a[j1 - 1] + a[j3 - 1];
    x3r = a[j1 - 2] - a[j3 - 2];
    x3i = a[j1 - 1] - a[j3 - 1];
    a[j0 - 2] = x0r + x2r;
    a[j0 - 1] = x0i + x2i;
    a[j1 - 2] = x0r - x2r;
    a[j1 - 1] = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    a[j2 - 2] = wk1r * x0r - wk1i * x0i;
    a[j2 - 1] = wk1r * x0i + wk1i * x0r;
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    a[j3 - 2] = wk3r * x0r + wk3i * x0i;
    a[j3 - 1] = wk3r * x0i - wk3i * x0r;
    x0r = a[j0] + a[j2];
    x0i = a[j0 + 1] + a[j2 + 1];
    x1r = a[j0] - a[j2];
    x1i = a[j0 + 1] - a[j2 + 1];
    x2r = a[j1] + a[j3];
    x2i = a[j1 + 1] + a[j3 + 1];
    x3r = a[j1] - a[j3];
    x3i = a[j1 + 1] - a[j3 + 1];
    a[j0] = x0r + x2r;
    a[j0 + 1] = x0i + x2i;
    a[j1] = x0r - x2r;
    a[j1 + 1] = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    a[j2] = wn4r * (x0r - x0i);
    a[j2 + 1] = wn4r * (x0i + x0r);
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    a[j3] = -wn4r * (x0r + x0i);
    a[j3 + 1] = -wn4r * (x0i - x0r);
    x0r = a[j0 + 2] + a[j2 + 2];
    x0i = a[j0 + 3] + a[j2 + 3];
    x1r = a[j0 + 2] - a[j2 + 2];
    x1i = a[j0 + 3] - a[j2 + 3];
    x2r = a[j1 + 2] + a[j3 + 2];
    x2i = a[j1 + 3] + a[j3 + 3];
    x3r = a[j1 + 2] - a[j3 + 2];
    x3i = a[j1 + 3] - a[j3 + 3];
    a[j0 + 2] = x0r + x2r;
    a[j0 + 3] = x0i + x2i;
    a[j1 + 2] = x0r - x2r;
    a[j1 + 3] = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    a[j2 + 2] = wk1i * x0r - wk1r * x0i;
    a[j2 + 3] = wk1i * x0i + wk1r * x0r;
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    a[j3 + 2] = wk3i * x0r + wk3r * x0i;
    a[j3 + 3] = wk3i * x0i - wk3r * x0r;
}

// First radix-4 pass of cftbsub (n > 32): combines the strips a[j], a[j+m], a[j+2m], a[j+3m] (m = n/4) in place with
// twiddles from w, taking each j together with its mirror m - j. Twin of cftf1st, except that the imaginary parts of
// the a[j] and a[j+2m] terms are negated on input and the x2i/y2i and x3i/y3i terms change sign in the outputs.
void cftb1st(int n, f32 *a, f32 *w)
{
    int j, j0, j1, j2, j3, k, m, mh;
    f32 wn4r, csc1, csc3, wk1r, wk1i, wk3r, wk3i, 
        wd1r, wd1i, wd3r, wd3i;
    f32 x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, 
        y0r, y0i, y1r, y1i, y2r, y2i, y3r, y3i;
    
    mh = n >> 3;
    m = 2 * mh;
    j1 = m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[0] + a[j2];
    x0i = -a[1] - a[j2 + 1];
    x1r = a[0] - a[j2];
    x1i = -a[1] + a[j2 + 1];
    x2r = a[j1] + a[j3];
    x2i = a[j1 + 1] + a[j3 + 1];
    x3r = a[j1] - a[j3];
    x3i = a[j1 + 1] - a[j3 + 1];
    a[0] = x0r + x2r;
    a[1] = x0i - x2i;
    a[j1] = x0r - x2r;
    a[j1 + 1] = x0i + x2i;
    a[j2] = x1r + x3i;
    a[j2 + 1] = x1i + x3r;
    a[j3] = x1r - x3i;
    a[j3 + 1] = x1i - x3r;
    wn4r = w[1];
    csc1 = w[2];
    csc3 = w[3];
    wd1r = 1;
    wd1i = 0;
    wd3r = 1;
    wd3i = 0;
    k = 0;
    // Use interpolated twiddles at j and the next table values at j + 2
    for (j = 2; j < mh - 2; j += 4) {
        k += 4;
        wk1r = csc1 * (wd1r + w[k]);
        wk1i = csc1 * (wd1i + w[k + 1]);
        wk3r = csc3 * (wd3r + w[k + 2]);
        wk3i = csc3 * (wd3i - w[k + 3]);
        wd1r = w[k];
        wd1i = w[k + 1];
        wd3r = w[k + 2];
        wd3i = -w[k + 3];
        j1 = j + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j] + a[j2];
        x0i = -a[j + 1] - a[j2 + 1];
        x1r = a[j] - a[j2];
        x1i = -a[j + 1] + a[j2 + 1];
        y0r = a[j + 2] + a[j2 + 2];
        y0i = -a[j + 3] - a[j2 + 3];
        y1r = a[j + 2] - a[j2 + 2];
        y1i = -a[j + 3] + a[j2 + 3];
        x2r = a[j1] + a[j3];
        x2i = a[j1 + 1] + a[j3 + 1];
        x3r = a[j1] - a[j3];
        x3i = a[j1 + 1] - a[j3 + 1];
        y2r = a[j1 + 2] + a[j3 + 2];
        y2i = a[j1 + 3] + a[j3 + 3];
        y3r = a[j1 + 2] - a[j3 + 2];
        y3i = a[j1 + 3] - a[j3 + 3];
        a[j] = x0r + x2r;
        a[j + 1] = x0i - x2i;
        a[j + 2] = y0r + y2r;
        a[j + 3] = y0i - y2i;
        a[j1] = x0r - x2r;
        a[j1 + 1] = x0i + x2i;
        a[j1 + 2] = y0r - y2r;
        a[j1 + 3] = y0i + y2i;
        x0r = x1r + x3i;
        x0i = x1i + x3r;
        a[j2] = wk1r * x0r - wk1i * x0i;
        a[j2 + 1] = wk1r * x0i + wk1i * x0r;
        x0r = y1r + y3i;
        x0i = y1i + y3r;
        a[j2 + 2] = wd1r * x0r - wd1i * x0i;
        a[j2 + 3] = wd1r * x0i + wd1i * x0r;
        x0r = x1r - x3i;
        x0i = x1i - x3r;
        a[j3] = wk3r * x0r + wk3i * x0i;
        a[j3 + 1] = wk3r * x0i - wk3i * x0r;
        x0r = y1r - y3i;
        x0i = y1i - y3r;
        a[j3 + 2] = wd3r * x0r + wd3i * x0i;
        a[j3 + 3] = wd3r * x0i - wd3i * x0r;
        // Swap the twiddle components for the two mirrored positions
        j0 = m - j;
        j1 = j0 + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j0] + a[j2];
        x0i = -a[j0 + 1] - a[j2 + 1];
        x1r = a[j0] - a[j2];
        x1i = -a[j0 + 1] + a[j2 + 1];
        y0r = a[j0 - 2] + a[j2 - 2];
        y0i = -a[j0 - 1] - a[j2 - 1];
        y1r = a[j0 - 2] - a[j2 - 2];
        y1i = -a[j0 - 1] + a[j2 - 1];
        x2r = a[j1] + a[j3];
        x2i = a[j1 + 1] + a[j3 + 1];
        x3r = a[j1] - a[j3];
        x3i = a[j1 + 1] - a[j3 + 1];
        y2r = a[j1 - 2] + a[j3 - 2];
        y2i = a[j1 - 1] + a[j3 - 1];
        y3r = a[j1 - 2] - a[j3 - 2];
        y3i = a[j1 - 1] - a[j3 - 1];
        a[j0] = x0r + x2r;
        a[j0 + 1] = x0i - x2i;
        a[j0 - 2] = y0r + y2r;
        a[j0 - 1] = y0i - y2i;
        a[j1] = x0r - x2r;
        a[j1 + 1] = x0i + x2i;
        a[j1 - 2] = y0r - y2r;
        a[j1 - 1] = y0i + y2i;
        x0r = x1r + x3i;
        x0i = x1i + x3r;
        a[j2] = wk1i * x0r - wk1r * x0i;
        a[j2 + 1] = wk1i * x0i + wk1r * x0r;
        x0r = y1r + y3i;
        x0i = y1i + y3r;
        a[j2 - 2] = wd1i * x0r - wd1r * x0i;
        a[j2 - 1] = wd1i * x0i + wd1r * x0r;
        x0r = x1r - x3i;
        x0i = x1i - x3r;
        a[j3] = wk3i * x0r + wk3r * x0i;
        a[j3 + 1] = wk3i * x0i - wk3r * x0r;
        x0r = y1r - y3i;
        x0i = y1i - y3r;
        a[j3 - 2] = wd3i * x0r + wd3r * x0i;
        a[j3 - 1] = wd3i * x0i - wd3r * x0r;
    }
    // Finish the three butterflies at mh - 2, mh and mh + 2
    wk1r = csc1 * (wd1r + wn4r);
    wk1i = csc1 * (wd1i + wn4r);
    wk3r = csc3 * (wd3r - wn4r);
    wk3i = csc3 * (wd3i - wn4r);
    j0 = mh;
    j1 = j0 + m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[j0 - 2] + a[j2 - 2];
    x0i = -a[j0 - 1] - a[j2 - 1];
    x1r = a[j0 - 2] - a[j2 - 2];
    x1i = -a[j0 - 1] + a[j2 - 1];
    x2r = a[j1 - 2] + a[j3 - 2];
    x2i = a[j1 - 1] + a[j3 - 1];
    x3r = a[j1 - 2] - a[j3 - 2];
    x3i = a[j1 - 1] - a[j3 - 1];
    a[j0 - 2] = x0r + x2r;
    a[j0 - 1] = x0i - x2i;
    a[j1 - 2] = x0r - x2r;
    a[j1 - 1] = x0i + x2i;
    x0r = x1r + x3i;
    x0i = x1i + x3r;
    a[j2 - 2] = wk1r * x0r - wk1i * x0i;
    a[j2 - 1] = wk1r * x0i + wk1i * x0r;
    x0r = x1r - x3i;
    x0i = x1i - x3r;
    a[j3 - 2] = wk3r * x0r + wk3i * x0i;
    a[j3 - 1] = wk3r * x0i - wk3i * x0r;
    x0r = a[j0] + a[j2];
    x0i = -a[j0 + 1] - a[j2 + 1];
    x1r = a[j0] - a[j2];
    x1i = -a[j0 + 1] + a[j2 + 1];
    x2r = a[j1] + a[j3];
    x2i = a[j1 + 1] + a[j3 + 1];
    x3r = a[j1] - a[j3];
    x3i = a[j1 + 1] - a[j3 + 1];
    a[j0] = x0r + x2r;
    a[j0 + 1] = x0i - x2i;
    a[j1] = x0r - x2r;
    a[j1 + 1] = x0i + x2i;
    x0r = x1r + x3i;
    x0i = x1i + x3r;
    a[j2] = wn4r * (x0r - x0i);
    a[j2 + 1] = wn4r * (x0i + x0r);
    x0r = x1r - x3i;
    x0i = x1i - x3r;
    a[j3] = -wn4r * (x0r + x0i);
    a[j3 + 1] = -wn4r * (x0i - x0r);
    x0r = a[j0 + 2] + a[j2 + 2];
    x0i = -a[j0 + 3] - a[j2 + 3];
    x1r = a[j0 + 2] - a[j2 + 2];
    x1i = -a[j0 + 3] + a[j2 + 3];
    x2r = a[j1 + 2] + a[j3 + 2];
    x2i = a[j1 + 3] + a[j3 + 3];
    x3r = a[j1 + 2] - a[j3 + 2];
    x3i = a[j1 + 3] - a[j3 + 3];
    a[j0 + 2] = x0r + x2r;
    a[j0 + 3] = x0i - x2i;
    a[j1 + 2] = x0r - x2r;
    a[j1 + 3] = x0i + x2i;
    x0r = x1r + x3i;
    x0i = x1i + x3r;
    a[j2 + 2] = wk1i * x0r - wk1r * x0i;
    a[j2 + 3] = wk1i * x0i + wk1r * x0r;
    x0r = x1r - x3i;
    x0i = x1i - x3r;
    a[j3 + 2] = wk3i * x0r + wk3r * x0i;
    a[j3 + 3] = wk3i * x0i - wk3r * x0r;
}

// Runs cftmdl1 on a with the weights at w[nw - 2 * m] (m = n >> 2), then, above CDFT_RECURSIVE_N, recurses on the
// four quarters of a (cftrec1, cftrec2, cftrec1, cftrec1); otherwise it calls cftexp1 on the whole of a.
void cftrec1(int n, f32 *a, int nw, f32 *w)
{
    void cftrec1(int n, f32 *a, int nw, f32 *w);
    void cftrec2(int n, f32 *a, int nw, f32 *w);
    void cftmdl1(int n, f32 *a, f32 *w);
    void cftexp1(int n, f32 *a, int nw, f32 *w);
    int m;
    
    m = n >> 2;
    cftmdl1(n, a, &w[nw - 2 * m]);
    if (n > CDFT_RECURSIVE_N) {
        cftrec1(m, a, nw, w);
        cftrec2(m, &a[m], nw, w);
        cftrec1(m, &a[2 * m], nw, w);
        cftrec1(m, &a[3 * m], nw, w);
    } else {
        cftexp1(n, a, nw, w);
    }
}

// Twin of cftrec1: runs cftmdl2 with the weights at w[nw - n], then, above CDFT_RECURSIVE_N, recurses on the
// four quarters of a (cftrec1, cftrec2, cftrec1, cftrec2); otherwise it calls cftexp2 on the whole of a.
void cftrec2(int n, f32 *a, int nw, f32 *w)
{
    void cftrec1(int n, f32 *a, int nw, f32 *w);
    void cftrec2(int n, f32 *a, int nw, f32 *w);
    void cftmdl2(int n, f32 *a, f32 *w);
    void cftexp2(int n, f32 *a, int nw, f32 *w);
    int m;
    
    m = n >> 2;
    cftmdl2(n, a, &w[nw - n]);
    if (n > CDFT_RECURSIVE_N) {
        cftrec1(m, a, nw, w);
        cftrec2(m, &a[m], nw, w);
        cftrec1(m, &a[2 * m], nw, w);
        cftrec2(m, &a[3 * m], nw, w);
    } else {
        cftexp2(n, a, nw, w);
    }
}

// While l > 128 (l starts at n >> 2, then l >>= 2), applies cftmdl1, cftmdl2, cftmdl1 to a[j], a[k+j], a[2*k+j] for
// k = l, 4l, ... < n and j = k - l stepping by 4k (< n), then cftmdl1 to a[n - l]. The last pass, with l <= 128, does
// the same but runs cftfx41 after each cftmdl1 and cftfx42 after each cftmdl2.
void cftexp1(int n, f32 *a, int nw, f32 *w)
{
    void cftmdl1(int n, f32 *a, f32 *w);
    void cftmdl2(int n, f32 *a, f32 *w);
    void cftfx41(int n, f32 *a, int nw, f32 *w);
    void cftfx42(int n, f32 *a, int nw, f32 *w);
    int j, k, l;
    
    l = n >> 2;
    while (l > 128) {
        for (k = l; k < n; k <<= 2) {
            for (j = k - l; j < n; j += 4 * k) {
                cftmdl1(l, &a[j], &w[nw - (l >> 1)]);
                cftmdl2(l, &a[k + j], &w[nw - l]);
                cftmdl1(l, &a[2 * k + j], &w[nw - (l >> 1)]);
            }
        }
        cftmdl1(l, &a[n - l], &w[nw - (l >> 1)]);
        l >>= 2;
    }
    for (k = l; k < n; k <<= 2) {
        for (j = k - l; j < n; j += 4 * k) {
            cftmdl1(l, &a[j], &w[nw - (l >> 1)]);
            cftfx41(l, &a[j], nw, w);
            cftmdl2(l, &a[k + j], &w[nw - l]);
            cftfx42(l, &a[k + j], nw, w);
            cftmdl1(l, &a[2 * k + j], &w[nw - (l >> 1)]);
            cftfx41(l, &a[2 * k + j], nw, w);
        }
    }
    cftmdl1(l, &a[n - l], &w[nw - (l >> 1)]);
    cftfx41(l, &a[n - l], nw, w);
}

// Like cftexp1 but runs over each half of a (a[j] and a[m + j], m = n / 2): cftmdl1 at j = k - l, j += 2k, then cftmdl2
// at j = 2k - l, j += 4k, for k = l, 4l, ... < m, with l = n / 4 divided by 4 while l > 128. Once l <= 128 each cftmdl1
// is followed by cftfx41 and each cftmdl2 by cftfx42. Called by cftrec2.
void cftexp2(int n, f32 *a, int nw, f32 *w)
{
    void cftmdl1(int n, f32 *a, f32 *w);
    void cftmdl2(int n, f32 *a, f32 *w);
    void cftfx41(int n, f32 *a, int nw, f32 *w);
    void cftfx42(int n, f32 *a, int nw, f32 *w);
    int j, k, l, m;
    
    m = n >> 1;
    l = n >> 2;
    while (l > 128) {
        for (k = l; k < m; k <<= 2) {
            for (j = k - l; j < m; j += 2 * k) {
                cftmdl1(l, &a[j], &w[nw - (l >> 1)]);
                cftmdl1(l, &a[m + j], &w[nw - (l >> 1)]);
            }
            for (j = 2 * k - l; j < m; j += 4 * k) {
                cftmdl2(l, &a[j], &w[nw - l]);
                cftmdl2(l, &a[m + j], &w[nw - l]);
            }
        }
        l >>= 2;
    }
    for (k = l; k < m; k <<= 2) {
        for (j = k - l; j < m; j += 2 * k) {
            cftmdl1(l, &a[j], &w[nw - (l >> 1)]);
            cftfx41(l, &a[j], nw, w);
            cftmdl1(l, &a[m + j], &w[nw - (l >> 1)]);
            cftfx41(l, &a[m + j], nw, w);
        }
        for (j = 2 * k - l; j < m; j += 4 * k) {
            cftmdl2(l, &a[j], &w[nw - l]);
            cftfx42(l, &a[j], nw, w);
            cftmdl2(l, &a[m + j], &w[nw - l]);
            cftfx42(l, &a[m + j], nw, w);
        }
    }
}

// A radix-4 pass over the n floats of a, combining a[j], a[j+m], a[j+2m], a[j+3m] (m = n/4) in place: j = 0, then each
// j with its mirror m - j using twiddles wk1 and wk3 read from w[k..k+3], then the point at mh = n/8 using wn4r = w[1].
void cftmdl1(int n, f32 *a, f32 *w)
{
    int j, j0, j1, j2, j3, k, m, mh;
    f32 wn4r, wk1r, wk1i, wk3r, wk3i;
    f32 x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i;
    
    mh = n >> 3;
    m = 2 * mh;
    j1 = m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[0] + a[j2];
    x0i = a[1] + a[j2 + 1];
    x1r = a[0] - a[j2];
    x1i = a[1] - a[j2 + 1];
    x2r = a[j1] + a[j3];
    x2i = a[j1 + 1] + a[j3 + 1];
    x3r = a[j1] - a[j3];
    x3i = a[j1 + 1] - a[j3 + 1];
    a[0] = x0r + x2r;
    a[1] = x0i + x2i;
    a[j1] = x0r - x2r;
    a[j1 + 1] = x0i - x2i;
    a[j2] = x1r - x3i;
    a[j2 + 1] = x1i + x3r;
    a[j3] = x1r + x3i;
    a[j3 + 1] = x1i - x3r;
    wn4r = w[1];
    k = 0;
    for (j = 2; j < mh; j += 2) {
        k += 4;
        wk1r = w[k];
        wk1i = w[k + 1];
        wk3r = w[k + 2];
        wk3i = -w[k + 3];
        j1 = j + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j] + a[j2];
        x0i = a[j + 1] + a[j2 + 1];
        x1r = a[j] - a[j2];
        x1i = a[j + 1] - a[j2 + 1];
        x2r = a[j1] + a[j3];
        x2i = a[j1 + 1] + a[j3 + 1];
        x3r = a[j1] - a[j3];
        x3i = a[j1 + 1] - a[j3 + 1];
        a[j] = x0r + x2r;
        a[j + 1] = x0i + x2i;
        a[j1] = x0r - x2r;
        a[j1 + 1] = x0i - x2i;
        x0r = x1r - x3i;
        x0i = x1i + x3r;
        a[j2] = wk1r * x0r - wk1i * x0i;
        a[j2 + 1] = wk1r * x0i + wk1i * x0r;
        x0r = x1r + x3i;
        x0i = x1i - x3r;
        a[j3] = wk3r * x0r + wk3i * x0i;
        a[j3 + 1] = wk3r * x0i - wk3i * x0r;
        // At the mirror index, reuse both twiddles with their real and imaginary components exchanged
        j0 = m - j;
        j1 = j0 + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j0] + a[j2];
        x0i = a[j0 + 1] + a[j2 + 1];
        x1r = a[j0] - a[j2];
        x1i = a[j0 + 1] - a[j2 + 1];
        x2r = a[j1] + a[j3];
        x2i = a[j1 + 1] + a[j3 + 1];
        x3r = a[j1] - a[j3];
        x3i = a[j1 + 1] - a[j3 + 1];
        a[j0] = x0r + x2r;
        a[j0 + 1] = x0i + x2i;
        a[j1] = x0r - x2r;
        a[j1 + 1] = x0i - x2i;
        x0r = x1r - x3i;
        x0i = x1i + x3r;
        a[j2] = wk1i * x0r - wk1r * x0i;
        a[j2 + 1] = wk1i * x0i + wk1r * x0r;
        x0r = x1r + x3i;
        x0i = x1i - x3r;
        a[j3] = wk3i * x0r + wk3r * x0i;
        a[j3 + 1] = wk3i * x0i - wk3r * x0r;
    }
    j0 = mh;
    j1 = j0 + m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[j0] + a[j2];
    x0i = a[j0 + 1] + a[j2 + 1];
    x1r = a[j0] - a[j2];
    x1i = a[j0 + 1] - a[j2 + 1];
    x2r = a[j1] + a[j3];
    x2i = a[j1 + 1] + a[j3 + 1];
    x3r = a[j1] - a[j3];
    x3i = a[j1 + 1] - a[j3 + 1];
    a[j0] = x0r + x2r;
    a[j0 + 1] = x0i + x2i;
    a[j1] = x0r - x2r;
    a[j1 + 1] = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    a[j2] = wn4r * (x0r - x0i);
    a[j2 + 1] = wn4r * (x0i + x0r);
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    a[j3] = -wn4r * (x0r + x0i);
    a[j3 + 1] = -wn4r * (x0i - x0r);
}

// Like cftmdl1 (m = n/4 strips, each j with its mirror m - j) but pairs a[j] with a[j+2m] and a[j+m] with a[j+3m] as
// the first plus or minus i times the second, and uses two twiddle sets: wk1/wk3 read forward from w[k] and wd1/wd3
// read backward from w[kr]. The point at mh = n/8 uses wk1r = w[m], wk1i = w[m + 1].
void cftmdl2(int n, f32 *a, f32 *w)
{
    int j, j0, j1, j2, j3, k, kr, m, mh;
    f32 wn4r, wk1r, wk1i, wk3r, wk3i, wd1r, wd1i, wd3r, wd3i;
    f32 x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, y0r, y0i, y2r, y2i;
    
    mh = n >> 3;
    m = 2 * mh;
    wn4r = w[1];
    j1 = m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[0] - a[j2 + 1];
    x0i = a[1] + a[j2];
    x1r = a[0] + a[j2 + 1];
    x1i = a[1] - a[j2];
    x2r = a[j1] - a[j3 + 1];
    x2i = a[j1 + 1] + a[j3];
    x3r = a[j1] + a[j3 + 1];
    x3i = a[j1 + 1] - a[j3];
    y0r = wn4r * (x2r - x2i);
    y0i = wn4r * (x2i + x2r);
    a[0] = x0r + y0r;
    a[1] = x0i + y0i;
    a[j1] = x0r - y0r;
    a[j1 + 1] = x0i - y0i;
    y0r = wn4r * (x3r - x3i);
    y0i = wn4r * (x3i + x3r);
    a[j2] = x1r - y0i;
    a[j2 + 1] = x1i + y0r;
    a[j3] = x1r + y0i;
    a[j3 + 1] = x1i - y0r;
    k = 0;
    kr = 2 * m;
    for (j = 2; j < mh; j += 2) {
        k += 4;
        wk1r = w[k];
        wk1i = w[k + 1];
        wk3r = w[k + 2];
        wk3i = -w[k + 3];
        kr -= 4;
        wd1i = w[kr];
        wd1r = w[kr + 1];
        wd3i = w[kr + 2];
        wd3r = -w[kr + 3];
        j1 = j + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j] - a[j2 + 1];
        x0i = a[j + 1] + a[j2];
        x1r = a[j] + a[j2 + 1];
        x1i = a[j + 1] - a[j2];
        x2r = a[j1] - a[j3 + 1];
        x2i = a[j1 + 1] + a[j3];
        x3r = a[j1] + a[j3 + 1];
        x3i = a[j1 + 1] - a[j3];
        y0r = wk1r * x0r - wk1i * x0i;
        y0i = wk1r * x0i + wk1i * x0r;
        y2r = wd1r * x2r - wd1i * x2i;
        y2i = wd1r * x2i + wd1i * x2r;
        a[j] = y0r + y2r;
        a[j + 1] = y0i + y2i;
        a[j1] = y0r - y2r;
        a[j1 + 1] = y0i - y2i;
        y0r = wk3r * x1r + wk3i * x1i;
        y0i = wk3r * x1i - wk3i * x1r;
        y2r = wd3r * x3r + wd3i * x3i;
        y2i = wd3r * x3i - wd3i * x3r;
        a[j2] = y0r + y2r;
        a[j2 + 1] = y0i + y2i;
        a[j3] = y0r - y2r;
        a[j3 + 1] = y0i - y2i;
        // At the mirrored position, exchange the two twiddle sets and swap their components
        j0 = m - j;
        j1 = j0 + m;
        j2 = j1 + m;
        j3 = j2 + m;
        x0r = a[j0] - a[j2 + 1];
        x0i = a[j0 + 1] + a[j2];
        x1r = a[j0] + a[j2 + 1];
        x1i = a[j0 + 1] - a[j2];
        x2r = a[j1] - a[j3 + 1];
        x2i = a[j1 + 1] + a[j3];
        x3r = a[j1] + a[j3 + 1];
        x3i = a[j1 + 1] - a[j3];
        y0r = wd1i * x0r - wd1r * x0i;
        y0i = wd1i * x0i + wd1r * x0r;
        y2r = wk1i * x2r - wk1r * x2i;
        y2i = wk1i * x2i + wk1r * x2r;
        a[j0] = y0r + y2r;
        a[j0 + 1] = y0i + y2i;
        a[j1] = y0r - y2r;
        a[j1 + 1] = y0i - y2i;
        y0r = wd3i * x1r + wd3r * x1i;
        y0i = wd3i * x1i - wd3r * x1r;
        y2r = wk3i * x3r + wk3r * x3i;
        y2i = wk3i * x3i - wk3r * x3r;
        a[j2] = y0r + y2r;
        a[j2 + 1] = y0i + y2i;
        a[j3] = y0r - y2r;
        a[j3 + 1] = y0i - y2i;
    }
    // The middle butterfly uses one twiddle pair in both component orders
    wk1r = w[m];
    wk1i = w[m + 1];
    j0 = mh;
    j1 = j0 + m;
    j2 = j1 + m;
    j3 = j2 + m;
    x0r = a[j0] - a[j2 + 1];
    x0i = a[j0 + 1] + a[j2];
    x1r = a[j0] + a[j2 + 1];
    x1i = a[j0 + 1] - a[j2];
    x2r = a[j1] - a[j3 + 1];
    x2i = a[j1 + 1] + a[j3];
    x3r = a[j1] + a[j3 + 1];
    x3i = a[j1 + 1] - a[j3];
    y0r = wk1r * x0r - wk1i * x0i;
    y0i = wk1r * x0i + wk1i * x0r;
    y2r = wk1i * x2r - wk1r * x2i;
    y2i = wk1i * x2i + wk1r * x2r;
    a[j0] = y0r + y2r;
    a[j0 + 1] = y0i + y2i;
    a[j1] = y0r - y2r;
    a[j1 + 1] = y0i - y2i;
    y0r = wk1i * x1r - wk1r * x1i;
    y0i = wk1i * x1i + wk1r * x1r;
    y2r = wk1r * x3r - wk1i * x3i;
    y2i = wk1r * x3i + wk1i * x3r;
    a[j2] = y0r - y2r;
    a[j2 + 1] = y0i - y2i;
    a[j3] = y0r + y2r;
    a[j3 + 1] = y0i + y2i;
}

// Runs four consecutive blocks of a through cftf161, cftf162, cftf161, cftf161 (n == 128, blocks 32 floats apart) or
// cftf081, cftf082, cftf081, cftf081 (otherwise, 16 floats apart). Weights: w[nw - 8] for cftf161, w[nw - 32] for
// cftf162, w[nw - 16] for cftf081 and cftf082.
void cftfx41(int n, f32 *a, int nw, f32 *w)
{
    void cftf161(f32 *a, f32 *w);
    void cftf162(f32 *a, f32 *w);
    void cftf081(f32 *a, f32 *w);
    void cftf082(f32 *a, f32 *w);
    
    if (n == 128) {
        cftf161(a, &w[nw - 8]);
        cftf162(&a[32], &w[nw - 32]);
        cftf161(&a[64], &w[nw - 8]);
        cftf161(&a[96], &w[nw - 8]);
    } else {
        cftf081(a, &w[nw - 16]);
        cftf082(&a[16], &w[nw - 16]);
        cftf081(&a[32], &w[nw - 16]);
        cftf081(&a[48], &w[nw - 16]);
    }
}

// Like cftfx41 but the fourth block also uses the second form: cftf161, cftf162, cftf161, cftf162 (n == 128, 32 floats
// apart) or cftf081, cftf082, cftf081, cftf082 (otherwise, 16 floats apart).
void cftfx42(int n, f32 *a, int nw, f32 *w)
{
    void cftf161(f32 *a, f32 *w);
    void cftf162(f32 *a, f32 *w);
    void cftf081(f32 *a, f32 *w);
    void cftf082(f32 *a, f32 *w);
    
    if (n == 128) {
        cftf161(a, &w[nw - 8]);
        cftf162(&a[32], &w[nw - 32]);
        cftf161(&a[64], &w[nw - 8]);
        cftf162(&a[96], &w[nw - 32]);
    } else {
        cftf081(a, &w[nw - 16]);
        cftf082(&a[16], &w[nw - 16]);
        cftf081(&a[32], &w[nw - 16]);
        cftf082(&a[48], &w[nw - 16]);
    }
}

// In place on the 16 complex values a[0..31]: four radix-4 butterflies over a[i], a[i+8], a[i+16], a[i+24],
// some outputs rotated by wn4r = w[1], wk1i = wn4r * w[2] and wk1r = wk1i + w[2], then four more radix-4 butterflies.
void cftf161(f32 *a, f32 *w)
{
    f32 wn4r, wk1r, wk1i, 
        x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, 
        y0r, y0i, y1r, y1i, y2r, y2i, y3r, y3i, 
        y4r, y4i, y5r, y5i, y6r, y6i, y7r, y7i, 
        y8r, y8i, y9r, y9i, y10r, y10i, y11r, y11i, 
        y12r, y12i, y13r, y13i, y14r, y14i, y15r, y15i;
    
    wn4r = w[1];
    wk1i = wn4r * w[2];
    wk1r = wk1i + w[2];
    x0r = a[0] + a[16];
    x0i = a[1] + a[17];
    x1r = a[0] - a[16];
    x1i = a[1] - a[17];
    x2r = a[8] + a[24];
    x2i = a[9] + a[25];
    x3r = a[8] - a[24];
    x3i = a[9] - a[25];
    y0r = x0r + x2r;
    y0i = x0i + x2i;
    y4r = x0r - x2r;
    y4i = x0i - x2i;
    y8r = x1r - x3i;
    y8i = x1i + x3r;
    y12r = x1r + x3i;
    y12i = x1i - x3r;
    x0r = a[2] + a[18];
    x0i = a[3] + a[19];
    x1r = a[2] - a[18];
    x1i = a[3] - a[19];
    x2r = a[10] + a[26];
    x2i = a[11] + a[27];
    x3r = a[10] - a[26];
    x3i = a[11] - a[27];
    y1r = x0r + x2r;
    y1i = x0i + x2i;
    y5r = x0r - x2r;
    y5i = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    y9r = wk1r * x0r - wk1i * x0i;
    y9i = wk1r * x0i + wk1i * x0r;
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    y13r = wk1i * x0r - wk1r * x0i;
    y13i = wk1i * x0i + wk1r * x0r;
    x0r = a[4] + a[20];
    x0i = a[5] + a[21];
    x1r = a[4] - a[20];
    x1i = a[5] - a[21];
    x2r = a[12] + a[28];
    x2i = a[13] + a[29];
    x3r = a[12] - a[28];
    x3i = a[13] - a[29];
    y2r = x0r + x2r;
    y2i = x0i + x2i;
    y6r = x0r - x2r;
    y6i = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    y10r = wn4r * (x0r - x0i);
    y10i = wn4r * (x0i + x0r);
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    y14r = wn4r * (x0r + x0i);
    y14i = wn4r * (x0i - x0r);
    x0r = a[6] + a[22];
    x0i = a[7] + a[23];
    x1r = a[6] - a[22];
    x1i = a[7] - a[23];
    x2r = a[14] + a[30];
    x2i = a[15] + a[31];
    x3r = a[14] - a[30];
    x3i = a[15] - a[31];
    y3r = x0r + x2r;
    y3i = x0i + x2i;
    y7r = x0r - x2r;
    y7i = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    y11r = wk1i * x0r - wk1r * x0i;
    y11i = wk1i * x0i + wk1r * x0r;
    x0r = x1r + x3i;
    x0i = x1i - x3r;
    y15r = wk1r * x0r - wk1i * x0i;
    y15i = wk1r * x0i + wk1i * x0r;
    // Write the four output groups in reverse order, starting with a[24..31]
    x0r = y12r - y14r;
    x0i = y12i - y14i;
    x1r = y12r + y14r;
    x1i = y12i + y14i;
    x2r = y13r - y15r;
    x2i = y13i - y15i;
    x3r = y13r + y15r;
    x3i = y13i + y15i;
    a[24] = x0r + x2r;
    a[25] = x0i + x2i;
    a[26] = x0r - x2r;
    a[27] = x0i - x2i;
    a[28] = x1r - x3i;
    a[29] = x1i + x3r;
    a[30] = x1r + x3i;
    a[31] = x1i - x3r;
    x0r = y8r + y10r;
    x0i = y8i + y10i;
    x1r = y8r - y10r;
    x1i = y8i - y10i;
    x2r = y9r + y11r;
    x2i = y9i + y11i;
    x3r = y9r - y11r;
    x3i = y9i - y11i;
    a[16] = x0r + x2r;
    a[17] = x0i + x2i;
    a[18] = x0r - x2r;
    a[19] = x0i - x2i;
    a[20] = x1r - x3i;
    a[21] = x1i + x3r;
    a[22] = x1r + x3i;
    a[23] = x1i - x3r;
    x0r = y5r - y7i;
    x0i = y5i + y7r;
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    x0r = y5r + y7i;
    x0i = y5i - y7r;
    x3r = wn4r * (x0r - x0i);
    x3i = wn4r * (x0i + x0r);
    x0r = y4r - y6i;
    x0i = y4i + y6r;
    x1r = y4r + y6i;
    x1i = y4i - y6r;
    a[8] = x0r + x2r;
    a[9] = x0i + x2i;
    a[10] = x0r - x2r;
    a[11] = x0i - x2i;
    a[12] = x1r - x3i;
    a[13] = x1i + x3r;
    a[14] = x1r + x3i;
    a[15] = x1i - x3r;
    x0r = y0r + y2r;
    x0i = y0i + y2i;
    x1r = y0r - y2r;
    x1i = y0i - y2i;
    x2r = y1r + y3r;
    x2i = y1i + y3i;
    x3r = y1r - y3r;
    x3i = y1i - y3i;
    a[0] = x0r + x2r;
    a[1] = x0i + x2i;
    a[2] = x0r - x2r;
    a[3] = x0i - x2i;
    a[4] = x1r - x3i;
    a[5] = x1i + x3r;
    a[6] = x1r + x3i;
    a[7] = x1i - x3r;
}

// Variant of cftf161 for 32 floats a[0..31], with twiddles wn4r = w[1], wk1 = w[4..5], wk3 = w[6..7], wk2 = w[8..9]:
// forms a[k] + i*a[k+16] and a[k] - i*a[k+16] for k = 0, 2, ..., 14 and combines them using those twiddles, writing
// sums and differences back. Called by cftfx41 and cftfx42 for the block at a + 32 (cftfx42 also for a + 96).
void cftf162(f32 *a, f32 *w)
{
    f32 wn4r, wk1r, wk1i, wk2r, wk2i, wk3r, wk3i, 
        x0r, x0i, x1r, x1i, x2r, x2i, 
        y0r, y0i, y1r, y1i, y2r, y2i, y3r, y3i, 
        y4r, y4i, y5r, y5i, y6r, y6i, y7r, y7i, 
        y8r, y8i, y9r, y9i, y10r, y10i, y11r, y11i, 
        y12r, y12i, y13r, y13i, y14r, y14i, y15r, y15i;
    
    wn4r = w[1];
    wk1r = w[4];
    wk1i = w[5];
    wk3r = w[6];
    wk3i = w[7];
    wk2r = w[8];
    wk2i = w[9];
    x1r = a[0] - a[17];
    x1i = a[1] + a[16];
    x0r = a[8] - a[25];
    x0i = a[9] + a[24];
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    y0r = x1r + x2r;
    y0i = x1i + x2i;
    y4r = x1r - x2r;
    y4i = x1i - x2i;
    x1r = a[0] + a[17];
    x1i = a[1] - a[16];
    x0r = a[8] + a[25];
    x0i = a[9] - a[24];
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    y8r = x1r - x2i;
    y8i = x1i + x2r;
    y12r = x1r + x2i;
    y12i = x1i - x2r;
    x0r = a[2] - a[19];
    x0i = a[3] + a[18];
    x1r = wk1r * x0r - wk1i * x0i;
    x1i = wk1r * x0i + wk1i * x0r;
    x0r = a[10] - a[27];
    x0i = a[11] + a[26];
    x2r = wk3i * x0r - wk3r * x0i;
    x2i = wk3i * x0i + wk3r * x0r;
    y1r = x1r + x2r;
    y1i = x1i + x2i;
    y5r = x1r - x2r;
    y5i = x1i - x2i;
    x0r = a[2] + a[19];
    x0i = a[3] - a[18];
    x1r = wk3r * x0r - wk3i * x0i;
    x1i = wk3r * x0i + wk3i * x0r;
    x0r = a[10] + a[27];
    x0i = a[11] - a[26];
    x2r = wk1r * x0r + wk1i * x0i;
    x2i = wk1r * x0i - wk1i * x0r;
    y9r = x1r - x2r;
    y9i = x1i - x2i;
    y13r = x1r + x2r;
    y13i = x1i + x2i;
    x0r = a[4] - a[21];
    x0i = a[5] + a[20];
    x1r = wk2r * x0r - wk2i * x0i;
    x1i = wk2r * x0i + wk2i * x0r;
    x0r = a[12] - a[29];
    x0i = a[13] + a[28];
    x2r = wk2i * x0r - wk2r * x0i;
    x2i = wk2i * x0i + wk2r * x0r;
    y2r = x1r + x2r;
    y2i = x1i + x2i;
    y6r = x1r - x2r;
    y6i = x1i - x2i;
    x0r = a[4] + a[21];
    x0i = a[5] - a[20];
    x1r = wk2i * x0r - wk2r * x0i;
    x1i = wk2i * x0i + wk2r * x0r;
    x0r = a[12] + a[29];
    x0i = a[13] - a[28];
    x2r = wk2r * x0r - wk2i * x0i;
    x2i = wk2r * x0i + wk2i * x0r;
    y10r = x1r - x2r;
    y10i = x1i - x2i;
    y14r = x1r + x2r;
    y14i = x1i + x2i;
    x0r = a[6] - a[23];
    x0i = a[7] + a[22];
    x1r = wk3r * x0r - wk3i * x0i;
    x1i = wk3r * x0i + wk3i * x0r;
    x0r = a[14] - a[31];
    x0i = a[15] + a[30];
    x2r = wk1i * x0r - wk1r * x0i;
    x2i = wk1i * x0i + wk1r * x0r;
    y3r = x1r + x2r;
    y3i = x1i + x2i;
    y7r = x1r - x2r;
    y7i = x1i - x2i;
    x0r = a[6] + a[23];
    x0i = a[7] - a[22];
    x1r = wk1i * x0r + wk1r * x0i;
    x1i = wk1i * x0i - wk1r * x0r;
    x0r = a[14] + a[31];
    x0i = a[15] - a[30];
    x2r = wk3i * x0r - wk3r * x0i;
    x2i = wk3i * x0i + wk3r * x0r;
    y11r = x1r + x2r;
    y11i = x1i + x2i;
    y15r = x1r - x2r;
    y15i = x1i - x2i;
    // Combine each group of four complex y values into eight consecutive output floats
    x1r = y0r + y2r;
    x1i = y0i + y2i;
    x2r = y1r + y3r;
    x2i = y1i + y3i;
    a[0] = x1r + x2r;
    a[1] = x1i + x2i;
    a[2] = x1r - x2r;
    a[3] = x1i - x2i;
    x1r = y0r - y2r;
    x1i = y0i - y2i;
    x2r = y1r - y3r;
    x2i = y1i - y3i;
    a[4] = x1r - x2i;
    a[5] = x1i + x2r;
    a[6] = x1r + x2i;
    a[7] = x1i - x2r;
    x1r = y4r - y6i;
    x1i = y4i + y6r;
    x0r = y5r - y7i;
    x0i = y5i + y7r;
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    a[8] = x1r + x2r;
    a[9] = x1i + x2i;
    a[10] = x1r - x2r;
    a[11] = x1i - x2i;
    x1r = y4r + y6i;
    x1i = y4i - y6r;
    x0r = y5r + y7i;
    x0i = y5i - y7r;
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    a[12] = x1r - x2i;
    a[13] = x1i + x2r;
    a[14] = x1r + x2i;
    a[15] = x1i - x2r;
    x1r = y8r + y10r;
    x1i = y8i + y10i;
    x2r = y9r - y11r;
    x2i = y9i - y11i;
    a[16] = x1r + x2r;
    a[17] = x1i + x2i;
    a[18] = x1r - x2r;
    a[19] = x1i - x2i;
    x1r = y8r - y10r;
    x1i = y8i - y10i;
    x2r = y9r + y11r;
    x2i = y9i + y11i;
    a[20] = x1r - x2i;
    a[21] = x1i + x2r;
    a[22] = x1r + x2i;
    a[23] = x1i - x2r;
    x1r = y12r - y14i;
    x1i = y12i + y14r;
    x0r = y13r + y15i;
    x0i = y13i - y15r;
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    a[24] = x1r + x2r;
    a[25] = x1i + x2i;
    a[26] = x1r - x2r;
    a[27] = x1i - x2i;
    x1r = y12r + y14i;
    x1i = y12i - y14r;
    x0r = y13r - y15i;
    x0i = y13i + y15r;
    x2r = wn4r * (x0r - x0i);
    x2i = wn4r * (x0i + x0r);
    a[28] = x1r - x2i;
    a[29] = x1i + x2r;
    a[30] = x1r + x2i;
    a[31] = x1i - x2r;
}

// In place on the 8 complex values a[0..15]: radix-4 butterflies over a[i], a[i+4], a[i+8], a[i+12] for i = 0, 2,
// two outputs rotated by wn4r = w[1], then sums and differences of the butterflies' outputs written back to a.
void cftf081(f32 *a, f32 *w)
{
    f32 wn4r, x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, 
        y0r, y0i, y1r, y1i, y2r, y2i, y3r, y3i, 
        y4r, y4i, y5r, y5i, y6r, y6i, y7r, y7i;
    
    wn4r = w[1];
    x0r = a[0] + a[8];
    x0i = a[1] + a[9];
    x1r = a[0] - a[8];
    x1i = a[1] - a[9];
    x2r = a[4] + a[12];
    x2i = a[5] + a[13];
    x3r = a[4] - a[12];
    x3i = a[5] - a[13];
    y0r = x0r + x2r;
    y0i = x0i + x2i;
    y2r = x0r - x2r;
    y2i = x0i - x2i;
    y1r = x1r - x3i;
    y1i = x1i + x3r;
    y3r = x1r + x3i;
    y3i = x1i - x3r;
    // Use the odd complex inputs for the second butterfly and apply w[1] only to the y5 and y7 pairs.
    x0r = a[2] + a[10];
    x0i = a[3] + a[11];
    x1r = a[2] - a[10];
    x1i = a[3] - a[11];
    x2r = a[6] + a[14];
    x2i = a[7] + a[15];
    x3r = a[6] - a[14];
    x3i = a[7] - a[15];
    y4r = x0r + x2r;
    y4i = x0i + x2i;
    y6r = x0r - x2r;
    y6i = x0i - x2i;
    x0r = x1r - x3i;
    x0i = x1i + x3r;
    x2r = x1r + x3i;
    x2i = x1i - x3r;
    y5r = wn4r * (x0r - x0i);
    y5i = wn4r * (x0r + x0i);
    y7r = wn4r * (x2r - x2i);
    y7i = wn4r * (x2r + x2i);
    // Write the upper half first. In each half the last two complex outputs mix real and imaginary parts.
    a[8] = y1r + y5r;
    a[9] = y1i + y5i;
    a[10] = y1r - y5r;
    a[11] = y1i - y5i;
    a[12] = y3r - y7i;
    a[13] = y3i + y7r;
    a[14] = y3r + y7i;
    a[15] = y3i - y7r;
    a[0] = y0r + y4r;
    a[1] = y0i + y4i;
    a[2] = y0r - y4r;
    a[3] = y0i - y4i;
    a[4] = y2r - y6i;
    a[5] = y2i + y6r;
    a[6] = y2r + y6i;
    a[7] = y2i - y6r;
}

// Variant of cftf081 for the 8 complex values a[0..15], with wn4r = w[1], wk1r = w[4], wk1i = w[5]: forms
// a[k] + i*a[k+8] and a[k] - i*a[k+8] for k = 0, 2, 4, 6, rotates those for k = 2, 6 using wk1r, wk1i and those for
// k = 4 using wn4r, then writes sums and differences back to a.
void cftf082(f32 *a, f32 *w)
{
    f32 wn4r, wk1r, wk1i, x0r, x0i, x1r, x1i, 
        y0r, y0i, y1r, y1i, y2r, y2i, y3r, y3i, 
        y4r, y4i, y5r, y5i, y6r, y6i, y7r, y7i;
    
    wn4r = w[1];
    wk1r = w[4];
    wk1i = w[5];
    y0r = a[0] - a[9];
    y0i = a[1] + a[8];
    y1r = a[0] + a[9];
    y1i = a[1] - a[8];
    x0r = a[4] - a[13];
    x0i = a[5] + a[12];
    y2r = wn4r * (x0r - x0i);
    y2i = wn4r * (x0i + x0r);
    x0r = a[4] + a[13];
    x0i = a[5] - a[12];
    y3r = wn4r * (x0r - x0i);
    y3i = wn4r * (x0i + x0r);
    x0r = a[2] - a[11];
    x0i = a[3] + a[10];
    y4r = wk1r * x0r - wk1i * x0i;
    y4i = wk1r * x0i + wk1i * x0r;
    x0r = a[2] + a[11];
    x0i = a[3] - a[10];
    y5r = wk1i * x0r - wk1r * x0i;
    y5i = wk1i * x0i + wk1r * x0r;
    x0r = a[6] - a[15];
    x0i = a[7] + a[14];
    y6r = wk1i * x0r - wk1r * x0i;
    y6i = wk1i * x0i + wk1r * x0r;
    x0r = a[6] + a[15];
    x0i = a[7] - a[14];
    y7r = wk1r * x0r - wk1i * x0i;
    y7i = wk1r * x0i + wk1i * x0r;
    // Combine the even y indices into a[0..7] and the odd ones into a[8..15]
    x0r = y0r + y2r;
    x0i = y0i + y2i;
    x1r = y4r + y6r;
    x1i = y4i + y6i;
    a[0] = x0r + x1r;
    a[1] = x0i + x1i;
    a[2] = x0r - x1r;
    a[3] = x0i - x1i;
    x0r = y0r - y2r;
    x0i = y0i - y2i;
    x1r = y4r - y6r;
    x1i = y4i - y6i;
    a[4] = x0r - x1i;
    a[5] = x0i + x1r;
    a[6] = x0r + x1i;
    a[7] = x0i - x1r;
    x0r = y1r - y3i;
    x0i = y1i + y3r;
    x1r = y5r - y7r;
    x1i = y5i - y7i;
    a[8] = x0r + x1r;
    a[9] = x0i + x1i;
    a[10] = x0r - x1r;
    a[11] = x0i - x1i;
    x0r = y1r + y3i;
    x0i = y1i - y3r;
    x1r = y5r + y7r;
    x1i = y5i + y7i;
    a[12] = x0r - x1i;
    a[13] = x0i + x1r;
    a[14] = x0r + x1i;
    a[15] = x0i - x1r;
}

// Radix-4 butterfly in place on the 4 complex values a[0..7]. Called by cftfsub when n == 8.
void cftf040(f32 *a) {
    f32 x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i;

    x0r = a[0] + a[4];
    x0i = a[1] + a[5];
    x1r = a[0] - a[4];
    x1i = a[1] - a[5];
    x2r = a[2] + a[6];
    x2i = a[3] + a[7];
    x3r = a[2] - a[6];
    x3i = a[3] - a[7];
    a[0] = x0r + x2r;
    a[1] = x0i + x2i;
    a[4] = x0r - x2r;
    a[5] = x0i - x2i;
    a[2] = x1r - x3i;
    a[3] = x1i + x3r;
    a[6] = x1r + x3i;
    a[7] = x1i - x3r;
}

// Same as cftf040 but with the signs of the x3 terms swapped in a[2], a[3], a[6], a[7]. Called by cftbsub when n == 8.
void cftb040(f32 *a) {
    f32 x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i;

    x0r = a[0] + a[4];
    x0i = a[1] + a[5];
    x1r = a[0] - a[4];
    x1i = a[1] - a[5];
    x2r = a[2] + a[6];
    x2i = a[3] + a[7];
    x3r = a[2] - a[6];
    x3i = a[3] - a[7];
    a[0] = x0r + x2r;
    a[1] = x0i + x2i;
    a[4] = x0r - x2r;
    a[5] = x0i - x2i;
    a[2] = x1r + x3i;
    a[3] = x1i - x3r;
    a[6] = x1r - x3i;
    a[7] = x1i + x3r;
}

// In place on the 2 complex values a[0..3]: a[0], a[1] become the sums a[0] + a[2], a[1] + a[3]; a[2], a[3] the
// differences.
void cftx020(f32 *a) {
    f32 x0r, x0i;

    x0r = a[0] - a[2];
    x0i = a[1] - a[3];
    a[0] += a[2];
    a[1] += a[3];
    a[2] = x0r;
    a[3] = x0i;
}

// For j = 2, 4, ... < n/2 and k = n - j: multiplies xr = a[j] - a[k], xi = a[j+1] + a[k+1] by wkr + i*wki, with
// wkr = 0.5f - c[nc - kk], wki = c[kk] and kk stepping by 2 * nc / (n/2), giving yr, yi; then subtracts yr, yi from
// a[j], a[j+1], adds yr to a[k] and subtracts yi from a[k+1].
void rftfsub(int n, f32 *a, int nc, f32 *c)
{
    int j, k, kk, ks, m;
    f32 wkr, wki, xr, xi, yr, yi;
    
    m = n >> 1;
    ks = 2 * nc / m;
    kk = 0;
    for (j = 2; j < m; j += 2) {
        k = n - j;
        kk += ks;
        wkr = 0.5f - c[nc - kk];
        wki = c[kk];
        xr = a[j] - a[k];
        xi = a[j + 1] + a[k + 1];
        yr = wkr * xr - wki * xi;
        yi = wkr * xi + wki * xr;
        a[j] -= yr;
        a[j + 1] -= yi;
        a[k] += yr;
        a[k + 1] -= yi;
    }
}

// Same as rftfsub but with the signs of the wki terms flipped in yr and yi (yr = wkr * xr + wki * xi,
// yi = wkr * xi - wki * xr). Called by rdft and ddct when isgn < 0 and n > 4, before cftbsub.
void rftbsub(int n, f32 *a, int nc, f32 *c)
{
    int j, k, kk, ks, m;
    f32 wkr, wki, xr, xi, yr, yi;
    
    m = n >> 1;
    ks = 2 * nc / m;
    kk = 0;
    for (j = 2; j < m; j += 2) {
        k = n - j;
        kk += ks;
        wkr = 0.5f - c[nc - kk];
        wki = c[kk];
        xr = a[j] - a[k];
        xi = a[j + 1] + a[k + 1];
        yr = wkr * xr + wki * xi;
        yi = wkr * xi - wki * xr;
        a[j] -= yr;
        a[j + 1] -= yi;
        a[k] += yr;
        a[k + 1] -= yi;
    }
}

// With m = n >> 1 and ks = nc / n, for j = 1 to m - 1 and k = n - j replaces the pair a[j], a[k] by weighted
// combinations using c at kk = j * ks (wkr = c[kk] - c[nc - kk], wki = c[kk] + c[nc - kk]); then scales a[m] by c[0].
void dctsub(int n, f32 *a, int nc, f32 *c) {
    int j, k, kk, ks, m;
    f32 wkr, wki, xr;

    m = n >> 1;
    ks = nc / n;
    kk = 0;
    for (j = 1; j < m; j++) {
        k = n - j;
        kk += ks;
        wkr = c[kk] - c[nc - kk];
        wki = c[kk] + c[nc - kk];
        xr = wki * a[j] - wkr * a[k];
        a[j] = wkr * a[j] + wki * a[k];
        a[k] = xr;
    }
    a[m] *= c[0];
}

#define BINK_A1 2896   // 1/sqrt(2) << 12
#define BINK_A2 2217
#define BINK_A3 3784
#define BINK_A4 -5352
#define BINK_MUL(x, y) (((x) * (y)) >> 11)

// Dequantizes and inverse-transforms an 8x8 block of coefficients (columns, then rows) into 8-bit pixels at dst.
// This is the AAN fast IDCT as laid out in libjpeg's jidctfst.c (same work variables, reused; the BINK_A
// constants are its FIX_ constants at 11 bits). Keep the plain OR chain below.
void fastidct8x8(u8* dst, s32 stride, s16* block, const s32* quant) {
    s32 tmp[64];
    s32* t = tmp;
    s32 i;
    s32 tmp0, tmp1, tmp2, tmp3, tmp4, tmp5, tmp6, tmp7;
    s32 tmp10, tmp11, tmp12, tmp13;
    s32 z5, z10, z11, z12, z13;

    // Pass 1: columns, from the coefficient block into the work array.
    for (i = 0; i < 8; i++) {
        if ((block[8] | block[16] | block[24] | block[32] | block[40] | block[48] | block[56]) == 0) {
            // All AC terms are zero: the column is the dequantized DC value.
            s32 dc = (block[0] * quant[0]) >> 11;
            block++;
            quant++;
            t[0] = dc;
            t[8] = dc;
            t[16] = dc;
            t[24] = dc;
            t[32] = dc;
            t[40] = dc;
            t[48] = dc;
            t[56] = dc;
            t++;
        } else {
            // Even part
            tmp0 = (block[0] * quant[0]) >> 11;
            tmp1 = (block[16] * quant[16]) >> 11;
            tmp2 = (block[32] * quant[32]) >> 11;
            tmp3 = (block[48] * quant[48]) >> 11;
            tmp10 = tmp0 + tmp2;
            tmp11 = tmp0 - tmp2;
            tmp13 = tmp1 + tmp3;
            tmp12 = BINK_MUL(BINK_A1, tmp1 - tmp3) - tmp13;
            tmp0 = tmp10 + tmp13;
            tmp3 = tmp10 - tmp13;
            tmp1 = tmp11 + tmp12;
            tmp2 = tmp11 - tmp12;

            // Odd part
            tmp4 = (block[8] * quant[8]) >> 11;
            tmp5 = (block[24] * quant[24]) >> 11;
            tmp6 = (block[40] * quant[40]) >> 11;
            tmp7 = (block[56] * quant[56]) >> 11;
            z13 = tmp6 + tmp5;
            z10 = tmp6 - tmp5;
            z11 = tmp4 + tmp7;
            z12 = tmp4 - tmp7;
            tmp7 = z11 + z13;
            tmp11 = BINK_MUL(BINK_A1, z11 - z13);
            z5 = BINK_MUL(BINK_A3, z10 + z12);
            tmp10 = BINK_MUL(BINK_A2, z12) - z5;
            tmp12 = z5 + BINK_MUL(BINK_A4, z10);
            tmp6 = tmp12 - tmp7;
            tmp5 = tmp11 - tmp6;
            tmp4 = tmp10 + tmp5;

            block++;
            quant++;
            t[0] = tmp0 + tmp7;
            t[56] = tmp0 - tmp7;
            t[8] = tmp1 + tmp6;
            t[48] = tmp1 - tmp6;
            t[16] = tmp2 + tmp5;
            t[40] = tmp2 - tmp5;
            t[32] = tmp3 + tmp4;
            t[24] = tmp3 - tmp4;
            t++;
        }
    }

    // Pass 2: rows, from the work array to pixels.
    t = tmp;
    for (i = 0; i < 8; i++) {
        // Even part
        tmp10 = t[0] + t[4];
        tmp11 = t[0] - t[4];
        tmp13 = t[2] + t[6];
        tmp12 = BINK_MUL(BINK_A1, t[2] - t[6]) - tmp13;
        tmp0 = tmp10 + tmp13;
        tmp3 = tmp10 - tmp13;
        tmp1 = tmp11 + tmp12;
        tmp2 = tmp11 - tmp12;

        // Odd part
        z13 = t[5] + t[3];
        z10 = t[5] - t[3];
        z11 = t[1] + t[7];
        z12 = t[1] - t[7];
        tmp7 = z11 + z13;
        tmp11 = BINK_MUL(BINK_A1, z11 - z13);
        z5 = BINK_MUL(BINK_A3, z10 + z12);
        tmp10 = BINK_MUL(BINK_A2, z12) - z5;
        tmp12 = z5 + BINK_MUL(BINK_A4, z10);
        tmp6 = tmp12 - tmp7;
        tmp5 = tmp11 - tmp6;
        tmp4 = tmp10 + tmp5;

        dst[0] = (tmp0 + tmp7 + 0x7F) >> 8;
        dst[7] = (tmp0 - tmp7 + 0x7F) >> 8;
        dst[1] = (tmp1 + tmp6 + 0x7F) >> 8;
        dst[6] = (tmp1 - tmp6 + 0x7F) >> 8;
        dst[2] = (tmp2 + tmp5 + 0x7F) >> 8;
        dst[5] = (tmp2 - tmp5 + 0x7F) >> 8;
        dst[4] = (tmp3 + tmp4 + 0x7F) >> 8;
        dst[3] = (tmp3 - tmp4 + 0x7F) >> 8;
        t += 8;
        dst += stride;
    }
}

// Like fastidct8x8, but draws the block at double size (16x16) into dst.
void fastidct8x8d(u8 *dst, s32 stride, s16 *block, const s32 *quant) {
    s32 tmp[64];
    s32 *t;
    s32 i;
    u8 *dst2;
    s32 stride2;
    s32 tmp0;
    s32 tmp1;
    s32 tmp2;
    s32 tmp3;
    s32 tmp4;
    s32 tmp5;
    s32 tmp6;
    s32 tmp7;
    s32 tmp10;
    s32 tmp11;
    s32 tmp12;
    s32 tmp13;
    s32 z5;
    s32 z10;
    s32 z11;
    s32 z12;
    s32 z13;
    dst2 = dst + stride;
    stride2 = stride * 2;
    t = tmp;

    // Pass 1 transforms columns and copies the dequantized top value down each DC-only column
    for (i = 0; i < 8; i++) {
        if ((block[8] | block[16] | block[24] | block[32] | block[40] | block[48] | block[56]) == 0) {
            s32 dc = (block[0] * quant[0]) >> 11;
            block++;
            quant++;
            t[0] = dc;
            t[8] = dc;
            t[16] = dc;
            t[24] = dc;
            t[32] = dc;
            t[40] = dc;
            t[48] = dc;
            t[56] = dc;
            t++;
        } else {
            tmp0 = (block[0] * quant[0]) >> 11;
            tmp1 = (block[16] * quant[16]) >> 11;
            tmp2 = (block[32] * quant[32]) >> 11;
            tmp3 = (block[48] * quant[48]) >> 11;
            tmp10 = tmp0 + tmp2;
            tmp11 = tmp0 - tmp2;
            tmp13 = tmp1 + tmp3;
            tmp12 = BINK_MUL(BINK_A1, tmp1 - tmp3) - tmp13;
            tmp0 = tmp10 + tmp13;
            tmp3 = tmp10 - tmp13;
            tmp1 = tmp11 + tmp12;
            tmp2 = tmp11 - tmp12;
            tmp4 = (block[8] * quant[8]) >> 11;
            tmp5 = (block[24] * quant[24]) >> 11;
            tmp6 = (block[40] * quant[40]) >> 11;
            tmp7 = (block[56] * quant[56]) >> 11;
            z13 = tmp6 + tmp5;
            z10 = tmp6 - tmp5;
            z11 = tmp4 + tmp7;
            z12 = tmp4 - tmp7;
            tmp7 = z11 + z13;
            tmp11 = BINK_MUL(BINK_A1, z11 - z13);
            z5 = BINK_MUL(BINK_A3, z10 + z12);
            tmp10 = BINK_MUL(BINK_A2, z12) - z5;
            tmp12 = z5 + BINK_MUL(BINK_A4, z10);
            tmp6 = tmp12 - tmp7;
            tmp5 = tmp11 - tmp6;
            tmp4 = tmp10 + tmp5;
            block++;
            quant++;
            t[0] = tmp0 + tmp7;
            t[56] = tmp0 - tmp7;
            t[8] = tmp1 + tmp6;
            t[48] = tmp1 - tmp6;
            t[16] = tmp2 + tmp5;
            t[40] = tmp2 - tmp5;
            t[32] = tmp3 + tmp4;
            t[24] = tmp3 - tmp4;
            t++;
        }
    }
    // Pass 2: rows. Each output pixel is written twice across and the row twice down.
    t = tmp;
    for (i = 0; i < 8; i++) {
        u32 w0, w1, w2, w3;

        // Even part
        tmp10 = t[0] + t[4];
        tmp11 = t[0] - t[4];
        tmp13 = t[2] + t[6];
        tmp12 = BINK_MUL(BINK_A1, t[2] - t[6]) - tmp13;
        tmp0 = tmp10 + tmp13;
        tmp3 = tmp10 - tmp13;
        tmp1 = tmp11 + tmp12;
        tmp2 = tmp11 - tmp12;

        // Odd part
        z13 = t[5] + t[3];
        z10 = t[5] - t[3];
        z11 = t[1] + t[7];
        z12 = t[1] - t[7];
        tmp7 = z11 + z13;
        tmp11 = BINK_MUL(BINK_A1, z11 - z13);
        z5 = BINK_MUL(BINK_A3, z10 + z12);
        tmp10 = BINK_MUL(BINK_A2, z12) - z5;
        tmp12 = z5 + BINK_MUL(BINK_A4, z10);
        tmp6 = tmp12 - tmp7;
        tmp5 = tmp11 - tmp6;
        tmp4 = tmp10 + tmp5;

        // Final output stage in libjpeg's order (pixels 0, 7, 1, 6, 2, 5, 4, 3), as in fastidct8x8: each pixel
        // goes into the word that holds its pair of the row (w0 = pixels 0 1, w1 = 2 3, w2 = 4 5, w3 = 6 7), then
        // every pixel is doubled across, the words in the order they were filled.
#ifdef __MWERKS__
        w0 = (u8)((tmp0 + tmp7 + 0x7F) >> 8) << 16;
        w3 = (u8)((tmp0 - tmp7 + 0x7F) >> 8);
        w0 |= (u8)((tmp1 + tmp6 + 0x7F) >> 8);
        w3 |= (u8)((tmp1 - tmp6 + 0x7F) >> 8) << 16;
        w1 = (u8)((tmp2 + tmp5 + 0x7F) >> 8) << 16;
        w2 = (u8)((tmp2 - tmp5 + 0x7F) >> 8);
        w2 |= (u8)((tmp3 + tmp4 + 0x7F) >> 8) << 16;
        w1 |= (u8)((tmp3 - tmp4 + 0x7F) >> 8);
#else
        // PORT: on little-endian hosts, the earlier pixel of each pair goes into the low 16 bits.
        w0 = (u8)((tmp0 + tmp7 + 0x7F) >> 8);
        w3 = (u8)((tmp0 - tmp7 + 0x7F) >> 8) << 16;
        w0 |= (u8)((tmp1 + tmp6 + 0x7F) >> 8) << 16;
        w3 |= (u8)((tmp1 - tmp6 + 0x7F) >> 8);
        w1 = (u8)((tmp2 + tmp5 + 0x7F) >> 8);
        w2 = (u8)((tmp2 - tmp5 + 0x7F) >> 8) << 16;
        w2 |= (u8)((tmp3 + tmp4 + 0x7F) >> 8);
        w1 |= (u8)((tmp3 - tmp4 + 0x7F) >> 8) << 16;
#endif
        w0 |= w0 << 8;
        w3 |= w3 << 8;
        w2 |= w2 << 8;
        w1 |= w1 << 8;
        ((u32 *)dst)[0] = w0;
        ((u32 *)dst)[1] = w1;
        ((u32 *)dst)[2] = w2;
        ((u32 *)dst)[3] = w3;
        dst += stride2;
        ((u32 *)dst2)[0] = w0;
        ((u32 *)dst2)[1] = w1;
        ((u32 *)dst2)[2] = w2;
        ((u32 *)dst2)[3] = w3;
        dst2 += stride2;
        t += 8;
    }
}

// Runs the 8 by 8 inverse transform with the selected 64-entry intra quantization table.
void IntraIdct8x8(void *dest, s32 stride, void *block, s32 quant_index) {
    fastidct8x8(dest, stride, block, gBinkIntraQuant + quant_index * 64);
}

// Uses the selected 64-entry intra table for the 8 by 8 inverse transform with doubled output width and height.
void IntraIdct8x8d(void *dest, s32 stride, void *block, s32 quant_index) {
    fastidct8x8d(dest, stride, block, gBinkIntraQuant + quant_index * 64);
}

extern const s32 gBinkInterQuant[];
// Dequantizes (inter table `q`) and inverse-transforms a block, adding the result to the motion source src.
#pragma push
#pragma global_optimizer off  /* same code as the three switches it replaces (lifetimes, propagation, common_subs off); see ExpandPlane */
// The AAN fast IDCT in the libjpeg jidctfst.c layout: the same work variables serve both passes and are
// assigned again (tmp10..tmp12 hold the even sums first and the odd products later).
void FastmIDCT8x8WithMotion(u8 *dst, s32 stride, s16 *block, s32 q, u8 *src, s32 srcStride) {
    s32 tmp[64];
    s32 i;
    s32 *t;
    const s32 *quant;
    s32 s1, s2, s3, s4, s5, s6, s7;
    s32 tmp0, tmp1, tmp2, tmp3, tmp4, tmp5, tmp6, tmp7;
    s32 tmp10, tmp11, tmp12, tmp13;
    s32 z5, z10, z11, z12, z13;

    quant = gBinkInterQuant + q * 64;
    t = tmp;

    // Pass 1: columns, from the coefficient block into the work array.
    for (i = 8; i != 0; --i) {
        s6 = block[48];
        s5 = block[40];
        s4 = block[32];
        s3 = block[24];
        s7 = block[56];
        s1 = block[8];
        s2 = block[16];
        if ((s7 | (s6 | s5 | (s4 | s3 | (s1 | s2)))) == 0) {
            // All AC terms are zero: the column is the dequantized DC value.
            s32 dc = (block[0] * quant[0]) >> 11;
            block++;
            quant++;
            t[0] = dc;
            t[8] = dc;
            t[16] = dc;
            t[24] = dc;
            t[32] = dc;
            t[40] = dc;
            t[48] = dc;
            t[56] = dc;
            t++;
        } else {
            s32 s0 = block[0];

            // Even part
            tmp0 = (s0 * quant[0]) >> 11;
            tmp1 = (s2 * quant[16]) >> 11;
            tmp2 = (s4 * quant[32]) >> 11;
            tmp3 = (s6 * quant[48]) >> 11;
            tmp10 = tmp0 + tmp2;
            tmp11 = tmp0 - tmp2;
            tmp13 = tmp1 + tmp3;
            tmp12 = BINK_MUL(BINK_A1, tmp1 - tmp3) - tmp13;
            tmp0 = tmp10 + tmp13;
            tmp3 = tmp10 - tmp13;
            tmp1 = tmp11 + tmp12;
            tmp2 = tmp11 - tmp12;

            // Odd part
            tmp4 = (s1 * quant[8]) >> 11;
            tmp5 = (s3 * quant[24]) >> 11;
            tmp6 = (s5 * quant[40]) >> 11;
            tmp7 = (s7 * quant[56]) >> 11;
            z13 = tmp6 + tmp5;
            z10 = tmp6 - tmp5;
            z11 = tmp4 + tmp7;
            z12 = tmp4 - tmp7;
            tmp7 = z11 + z13;
            tmp11 = BINK_MUL(BINK_A1, z11 - z13);
            z5 = BINK_MUL(BINK_A3, z10 + z12);
            tmp10 = BINK_MUL(BINK_A2, z12) - z5;
            tmp12 = z5 + BINK_MUL(BINK_A4, z10);
            tmp6 = tmp12 - tmp7;
            tmp5 = tmp11 - tmp6;
            tmp4 = tmp10 + tmp5;

            block++;
            quant++;
            t[0] = tmp0 + tmp7;
            t[56] = tmp0 - tmp7;
            t[8] = tmp1 + tmp6;
            t[48] = tmp1 - tmp6;
            t[16] = tmp2 + tmp5;
            t[40] = tmp2 - tmp5;
            t[32] = tmp3 + tmp4;
            t[24] = tmp3 - tmp4;
            t++;
        }
    }

    // Pass 2: rows, from the work array onto the motion-compensated source.
    t = tmp;
    for (i = 0; i < 8; i++) {
        // Even part
        tmp10 = t[0] + t[4];
        tmp11 = t[0] - t[4];
        tmp13 = t[2] + t[6];
        tmp12 = BINK_MUL(BINK_A1, t[2] - t[6]) - tmp13;
        tmp0 = tmp10 + tmp13;
        tmp3 = tmp10 - tmp13;
        tmp1 = tmp11 + tmp12;
        tmp2 = tmp11 - tmp12;

        // Odd part
        z13 = t[5] + t[3];
        z10 = t[5] - t[3];
        z11 = t[1] + t[7];
        z12 = t[1] - t[7];
        tmp7 = z11 + z13;
        tmp11 = BINK_MUL(BINK_A1, z11 - z13);
        z5 = BINK_MUL(BINK_A3, z10 + z12);
        tmp10 = BINK_MUL(BINK_A2, z12) - z5;
        tmp12 = z5 + BINK_MUL(BINK_A4, z10);
        tmp6 = tmp12 - tmp7;
        tmp5 = tmp11 - tmp6;
        tmp4 = tmp10 + tmp5;

        dst[0] = src[0] + ((tmp0 + tmp7 + 0x7F) >> 8);
        dst[7] = src[7] + ((tmp0 - tmp7 + 0x7F) >> 8);
        dst[1] = src[1] + ((tmp1 + tmp6 + 0x7F) >> 8);
        dst[6] = src[6] + ((tmp1 - tmp6 + 0x7F) >> 8);
        dst[2] = src[2] + ((tmp2 + tmp5 + 0x7F) >> 8);
        dst[5] = src[5] + ((tmp2 - tmp5 + 0x7F) >> 8);
        dst[3] = src[3] + ((tmp3 - tmp4 + 0x7F) >> 8);
        dst[4] = src[4] + ((tmp3 + tmp4 + 0x7F) >> 8);
        src += srcStride;
        dst += stride;
        t += 8;
    }
}
#pragma pop

// Reads the AC coefficients of an 8x8 DCT block (block[0], the DC, is set by the caller) bit plane by bit plane,
// using the same coefficient list scheme as the residue reader, then stores them in natural order.
void ReadBPLossless(s16 *block, BitReader8011 *bits) {
    u32 planes;
    u32 width;
    u8 *start;
    u32 bit;
    u32 esc;
    u8 *end;
    u8 *p;
    s32 mask;
    u32 *next;
    s32 val;
    u32 value;
    u32 avail;
    s32 sign;
    s32 low;
    u32 e;
    u32 v;
    u8 list[144];
    s16 tmp[64] = {0};

    avail = bits->count;
    next = bits->next;
    value = bits->value;
    BINK_GETBITS(planes, 4);
    // Pack the coefficient index above a two-bit operation tag
    start = &list[68];
    start[0] = (4 << 2) + 0;
    start[1] = (24 << 2) + 0;
    start[2] = (44 << 2) + 0;
    start[3] = (1 << 2) + 3;
    start[4] = (2 << 2) + 3;
    start[5] = (3 << 2) + 3;
    end = start + 6;
    mask = 1 << (planes - 1);
    for (width = planes; width > 1; width--) {
        sign = 1 << (width - 1);
        low = sign - 1;
        p = start;
        while (p < end) {
            e = *p;
            if (e != 0) {
                BINK_GETBIT(bit);
                if (bit & 1) {
                    switch (e & 3) {
                    case 0:
                        e = e >> 2;
                        *p = ((e + 4) << 2) + 1;
                        goto group4;
                    case 1:
                        e = e >> 2;
                        *p = (e << 2) + 2;
                        *end++ = ((e + 4) << 2) + 2;
                        *end++ = ((e + 8) << 2) + 2;
                        *end++ = ((e + 12) << 2) + 2;
                        continue;
                    case 2:
                        *p = 0;
                        e = e >> 2;
                        p++;
                    // Decode four coefficients and put each escape at the front of the list for a later plane
                    group4:  // case 0 jumps here too
                        BINK_GETESC(esc, v, width);
                        if (esc) {
                            *--start = ((e) << 2) + 3;
                        } else {
                            val = mask | (v & low);
                            val = v & sign ? -val : val;
                            tmp[e] = val;
                        }
                        BINK_GETESC(esc, v, width);
                        if (esc) {
                            *--start = ((e + 1) << 2) + 3;
                        } else {
                            val = mask | (v & low);
                            val = v & sign ? -val : val;
                            tmp[e + 1] = val;
                        }
                        BINK_GETESC(esc, v, width);
                        if (esc) {
                            *--start = ((e + 2) << 2) + 3;
                        } else {
                            val = mask | (v & low);
                            val = v & sign ? -val : val;
                            tmp[e + 2] = val;
                        }
                        BINK_GETESC(esc, v, width);
                        if (esc) {
                            *--start = ((e + 3) << 2) + 3;
                        } else {
                            val = mask | (v & low);
                            val = v & sign ? -val : val;
                            tmp[e + 3] = val;
                        }
                        continue;
                    case 3:
                        BINK_GETBITS(v, width);
                        val = mask | (v & low);
                        val = v & sign ? -val : val;
                        *p = 0;
                        tmp[e >> 2] = val;
                        break;
                    }
                }
            }
            p++;
        }
        mask >>= 1;
    }
    // Read only the sign for each new nonzero value on the last plane
    if (planes != 0) {
        p = start;
        while (p < end) {
            e = *p;
            if (e != 0) {
                BINK_GETBIT(bit);
                if (bit & 1) {
                    switch (e & 3) {
                    case 0:
                        e = e >> 2;
                        *p = ((e + 4) << 2) + 1;
                        goto group4s;
                    case 1:
                        e = e >> 2;
                        *p = (e << 2) + 2;
                        *end++ = ((e + 4) << 2) + 2;
                        *end++ = ((e + 8) << 2) + 2;
                        *end++ = ((e + 12) << 2) + 2;
                        continue;
                    case 2:
                        *p = 0;
                        e = e >> 2;
                        p++;
                    group4s:  // case 0 jumps here too
                        BINK_GETBIT(bit);
                        if (bit & 1) {
                            *--start = ((e) << 2) + 3;
                        } else {
                            BINK_GETBIT(bit);
                            tmp[e] = -(bit & 1) | 1;
                        }
                        BINK_GETBIT(bit);
                        if (bit & 1) {
                            *--start = ((e + 1) << 2) + 3;
                        } else {
                            BINK_GETBIT(bit);
                            tmp[e + 1] = -(bit & 1) | 1;
                        }
                        BINK_GETBIT(bit);
                        if (bit & 1) {
                            *--start = ((e + 2) << 2) + 3;
                        } else {
                            BINK_GETBIT(bit);
                            tmp[e + 2] = -(bit & 1) | 1;
                        }
                        BINK_GETBIT(bit);
                        if (bit & 1) {
                            *--start = ((e + 3) << 2) + 3;
                        } else {
                            BINK_GETBIT(bit);
                            tmp[e + 3] = -(bit & 1) | 1;
                        }
                        continue;
                    case 3:
                        BINK_GETBIT(bit);
                        *p = 0;
                        tmp[e >> 2] = -(bit & 1) | 1;
                        break;
                    }
                }
            }
            p++;
        }
    }
    bits->next = next;
    bits->value = value;
    bits->count = avail;

    // Restore natural order in pairs after copying the first AC value separately
    block[1] = tmp[1];
    ((u32 *)block)[1] = ((u32 *)tmp)[2];
    ((u32 *)block)[2] = ((u32 *)tmp)[4];
    ((u32 *)block)[3] = ((u32 *)tmp)[6];
    ((u32 *)block)[4] = ((u32 *)tmp)[1];
    ((u32 *)block)[5] = ((u32 *)tmp)[3];
    ((u32 *)block)[6] = ((u32 *)tmp)[5];
    ((u32 *)block)[7] = ((u32 *)tmp)[7];
    ((u32 *)block)[8] = ((u32 *)tmp)[12];
    ((u32 *)block)[9] = ((u32 *)tmp)[22];
    ((u32 *)block)[10] = ((u32 *)tmp)[8];
    ((u32 *)block)[11] = ((u32 *)tmp)[10];
    ((u32 *)block)[12] = ((u32 *)tmp)[13];
    ((u32 *)block)[13] = ((u32 *)tmp)[23];
    ((u32 *)block)[14] = ((u32 *)tmp)[9];
    ((u32 *)block)[15] = ((u32 *)tmp)[11];
    ((u32 *)block)[16] = ((u32 *)tmp)[14];
    ((u32 *)block)[17] = ((u32 *)tmp)[16];
    ((u32 *)block)[18] = ((u32 *)tmp)[24];
    ((u32 *)block)[19] = ((u32 *)tmp)[26];
    ((u32 *)block)[20] = ((u32 *)tmp)[15];
    ((u32 *)block)[21] = ((u32 *)tmp)[17];
    ((u32 *)block)[22] = ((u32 *)tmp)[25];
    ((u32 *)block)[23] = ((u32 *)tmp)[27];
    ((u32 *)block)[24] = ((u32 *)tmp)[18];
    ((u32 *)block)[25] = ((u32 *)tmp)[20];
    ((u32 *)block)[26] = ((u32 *)tmp)[28];
    ((u32 *)block)[27] = ((u32 *)tmp)[30];
    ((u32 *)block)[28] = ((u32 *)tmp)[19];
    ((u32 *)block)[29] = ((u32 *)tmp)[21];
    ((u32 *)block)[30] = ((u32 *)tmp)[29];
    ((u32 *)block)[31] = ((u32 *)tmp)[31];
}

// Reads the residue of an 8x8 block into `block` (signed bytes), bit plane by bit plane, stopping after
// `limit` + 1 values. Each list entry is coefficient << 2 | mode: 0 = group of 16 untouched, 1 = group of 16 to
// split, 2 = group of 4, 3 = single coefficient.
void readlossy(s8* block, BitReader8011* bits, u32 limit) {
    s32 i;
    s32 planes;
    s32 nm;
    s32 k;
    u8* start;
    u32 bit;
    u8* end;
    u8* p;
    s32 mask;
    s32 nzCount;
    u32 n = 0;
    u8* nz_p;
    u32* next;
    u32 value;
    u32 avail;
    u32 e;
    u8 nz[64];
    u8 list[128];
    // Read the 3-bit starting plane count and seed the four initial worklist entries.
    avail = bits->count;
    next = bits->next;
    value = bits->value;
    if (avail < 3) {
        u32 word = *next;
        next++;
        planes = (value | (word << avail)) & 7;
        value = word >> (3 - avail);
        avail += 29;
    } else {
        planes = value & 7;
        value >>= 3;
        avail -= 3;
    }
    start = &list[68];
    start[0] = 4 << 2;
    start[1] = 24 << 2;
    start[2] = 44 << 2;
    start[3] = (0 << 2) | 2;
    end = start + 4;
    mask = 1 << planes;
    nzCount = 0;
    for (k = planes + 1; k != 0; k--) {
        nm = -mask;
        nz_p = nz;
        // Refine previously discovered non-zero coefficients at the current bit plane.
        for (i = 0; i < nzCount; i++) {
            if (avail == 0) {
                bit = *next;
                avail = 31;  // one bit used from the new word
                next++;
                value = bit >> 1;
            } else {
                bit = value;
                value >>= 1;
                avail--;
            }
            ;
            if (bit & 1) {
                block[*nz_p] += (block[*nz_p] < 0) ? nm : (mask);
                if ((n++) == limit) {
                    goto done;
                }
            }
            nz_p++;
        }

        // Walk the active worklist to split groups and decode newly non-zero entries.
        p = start;
        while (p < end) {
            e = *p;
            if (e != 0) {
                if (avail == 0) {
                    bit = *next;
                    avail = 31;
                    next++;
                    value = bit >> 1;
                } else {
                    bit = value;
                    value >>= 1;
                    avail--;
                }
                ;
                if (bit & 1) {
                    switch (e & 3) {
                        case 0:
                            e = e >> 2;
                            *p = ((e + 4) << 2) + 1;
                            goto group4;

                        // Four groups of four from a single entry
                        case 1:
                            e = e >> 2;
                            *p = (e << 2) + 2;
                            *end++ = ((e + 4) << 2) + 2;
                            *end++ = ((e + 8) << 2) + 2;
                            *end++ = ((e + 12) << 2) + 2;
                            continue;

                        case 2:
                            *p = 0;
                            e = e >> 2;
                            p++;
                            group4:  // case 0 jumps here too
                        // Decode 4 entries (e..e+3): defer zeros, read signs for non-zeros.
                        if (avail == 0) {
                            bit = *next;
                            avail = 31;
                            next++;
                            value = bit >> 1;
                        } else {
                            bit = value;
                            value >>= 1;
                            avail--;
                        }

                            ;
                            if (bit & 1) {
                            *(--start) = (e << 2) + 3;
                        } else {
                            nz[nzCount++] = e;
                            if (avail == 0) {
                                bit = *next;
                                avail = 31;
                                next++;
                                value = bit >> 1;
                            } else {
                                bit = value;
                                value >>= 1;
                                avail--;
                            }
                            ;
                            block[e] = (bit & 1) ? nm : (mask);
                            if ((n++) == limit) {
                                goto done;
                            }
                        }
                            if (avail == 0) {
                            bit = *next;
                            avail = 31;
                            next++;
                            value = bit >> 1;
                        } else {
                            bit = value;
                            value >>= 1;
                            avail--;
                        }
                            ;
                            if (bit & 1) {
                            *(--start) = ((e + 1) << 2) + 3;
                        } else {
                            nz[nzCount++] = e + 1;
                            if (avail == 0) {
                                bit = *next;
                                avail = 31;
                                next++;
                                value = bit >> 1;
                            } else {
                                bit = value;
                                value >>= 1;
                                avail--;
                            }
                            ;
                            block[e + 1] = (bit & 1) ? nm : (mask);
                            if ((n++) == limit) {
                                goto done;
                            }
                        }
                            if (avail == 0) {
                            bit = *next;
                            avail = 31;
                            next++;
                            value = bit >> 1;
                        } else {
                            bit = value;
                            value >>= 1;
                            avail--;
                        }
                            ;
                            if (bit & 1) {
                            *(--start) = ((e + 2) << 2) + 3;
                        } else {
                            nz[nzCount++] = e + 2;
                            if (avail == 0) {
                                bit = *next;
                                avail = 31;
                                next++;
                                value = bit >> 1;
                            } else {
                                bit = value;
                                value >>= 1;
                                avail--;
                            }
                            ;
                            block[e + 2] = (bit & 1) ? nm : (mask);
                            if ((n++) == limit) {
                                goto done;
                            }
                        }
                            if (avail == 0) {
                            bit = *next;
                            avail = 31;
                            next++;
                            value = bit >> 1;
                        } else {
                            bit = value;
                            value >>= 1;
                            avail--;
                        }
                            ;
                            if (bit & 1) {
                            *(--start) = ((e + 3) << 2) + 3;
                        } else {
                            nz[nzCount++] = e + 3;
                            if (avail == 0) {
                                bit = *next;
                                avail = 31;
                                next++;
                                value = bit >> 1;
                            } else {
                                bit = value;
                                value >>= 1;
                                avail--;
                            }
                            ;
                            block[e + 3] = (bit & 1) ? nm : (mask);
                            if ((n++) != limit) {
                                continue;
                            }
                            goto done;
                        }
                            continue;

                        // Sign for a deferred coefficient
                        case 3:
                            e = e >> 2;
                            nz[nzCount++] = e;
                            if (avail == 0) {
                            bit = *next;
                            avail = 31;
                            next++;
                            value = bit >> 1;
                        } else {
                            bit = value;
                            value >>= 1;
                            avail--;
                        }
                            ;
                            block[e] = (bit & 1) ? nm : (mask);
                            if ((n++) == limit) {
                            goto done;
                        }
                            *p = 0;
                            break;

                    }

                }
            }
            p++;
        }

        mask >>= 1;
    }

    // Write updated bit-reader cursor and buffered bits back to the caller.
    done:  // also reached from inside the loops when the limit is reached
    bits->next = next;

    bits->value = value;
    bits->count = avail;
}

// Adds a residue read from the bitstream to an 8x8 block: dst = src + residue (the residue is stored in Bink's
// coefficient order, 2x2 groups within 4x4 quadrants).
void ReadBPLossyWithMotion(u8 *dst, s32 dstStride, BitReader8011 *bits, u32 limit, u8 *src, s32 srcStride) {
    s8 block[64] = {0};
    u8 *row = dst;
    u8 *ref = src;

    readlossy(block, bits, limit);
    // Add residue in pairs by output row, starting the third row at block[24]
    row[0] = block[0] + ref[0];
    row[1] = block[1] + ref[1];
    row[2] = block[4] + ref[2];
    row[3] = block[5] + ref[3];
    row[4] = block[8] + ref[4];
    row[5] = block[9] + ref[5];
    row[6] = block[12] + ref[6];
    row[7] = block[13] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[2] + ref[0];
    row[1] = block[3] + ref[1];
    row[2] = block[6] + ref[2];
    row[3] = block[7] + ref[3];
    row[4] = block[10] + ref[4];
    row[5] = block[11] + ref[5];
    row[6] = block[14] + ref[6];
    row[7] = block[15] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[24] + ref[0];
    row[1] = block[25] + ref[1];
    row[2] = block[44] + ref[2];
    row[3] = block[45] + ref[3];
    row[4] = block[16] + ref[4];
    row[5] = block[17] + ref[5];
    row[6] = block[20] + ref[6];
    row[7] = block[21] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[26] + ref[0];
    row[1] = block[27] + ref[1];
    row[2] = block[46] + ref[2];
    row[3] = block[47] + ref[3];
    row[4] = block[18] + ref[4];
    row[5] = block[19] + ref[5];
    row[6] = block[22] + ref[6];
    row[7] = block[23] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[28] + ref[0];
    row[1] = block[29] + ref[1];
    row[2] = block[32] + ref[2];
    row[3] = block[33] + ref[3];
    row[4] = block[48] + ref[4];
    row[5] = block[49] + ref[5];
    row[6] = block[52] + ref[6];
    row[7] = block[53] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[30] + ref[0];
    row[1] = block[31] + ref[1];
    row[2] = block[34] + ref[2];
    row[3] = block[35] + ref[3];
    row[4] = block[50] + ref[4];
    row[5] = block[51] + ref[5];
    row[6] = block[54] + ref[6];
    row[7] = block[55] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[36] + ref[0];
    row[1] = block[37] + ref[1];
    row[2] = block[40] + ref[2];
    row[3] = block[41] + ref[3];
    row[4] = block[56] + ref[4];
    row[5] = block[57] + ref[5];
    row[6] = block[60] + ref[6];
    row[7] = block[61] + ref[7];
    row += dstStride;
    ref += srcStride;
    row[0] = block[38] + ref[0];
    row[1] = block[39] + ref[1];
    row[2] = block[42] + ref[2];
    row[3] = block[43] + ref[3];
    row[4] = block[58] + ref[4];
    row[5] = block[59] + ref[5];
    row[6] = block[62] + ref[6];
    row[7] = block[63] + ref[7];
}

/* .sdata owned by this unit (0x80559948-0x80559954), in address order. */
extern u32 gPushedSizeBuffer[0x20];
extern void **gPushedSlotBuffer[0x20];
void ***gPushedSlots = gPushedSlotBuffer;
u32 *gPushedSizes = gPushedSizeBuffer;
u32 gPushedCapacity = 0x20;

// .rodata tables of this unit (0x802F65C0-0x802F8E40): the Huffman and mask tables are defined above ExpandPlane
// (they must be); the IDCT and scan tables follow here.
// DUMP_DATA gBinkIntraQuant s32
const s32 gBinkIntraQuant[1024] = {
#include "dumpdata/gBinkIntraQuant.inc"
};
// DUMP_DATA gBinkInterQuant s32
const s32 gBinkInterQuant[1024] = {
#include "dumpdata/gBinkInterQuant.inc"
};
// DUMP_DATA gBinkRunPatterns u8
const u8 gBinkRunPatterns[16][64] = {
#include "dumpdata/gBinkRunPatterns.inc"
};

/* .bss owned by this unit (0x8041D628-0x8041D728), in REVERSE address order: this C unit emits globals last-defined first. */
void **gPushedSlotBuffer[0x20];  // the first 0x20 slots (gPushedCapacity)
u32 gPushedSizeBuffer[0x20];     // and their sizes

/* .sbss owned by this unit (0x8055DEF0-0x8055DF00), in REVERSE address order: this C unit emits globals last-defined first. */
void *gRadUserFree;
void *gRadUserMalloc;
u32 gPushedCount;
u32 gPushedTotal;
