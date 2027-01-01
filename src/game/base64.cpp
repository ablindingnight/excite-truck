// Reads the positions and orientations of track objects and rings from text in the track files.
// The game's Base64 alphabet starts with lowercase letters, then uppercase letters, digits, comma and period.
// Each group of four characters gives three bytes, with the high byte first.
// If the text length is not a multiple of four characters, the read fails without writing anything.
// Otherwise the game checks complete groups until the requested bytes are filled or the text ends.
// A bad character in a group it checks stops the read and leaves earlier bytes in place.
// Even a short read succeeds if all the groups read were valid.
// Unused: fabric would read row and column densities here, but the game files omit both settings.
// Talks to: trackobj, valtable, fabric.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/base64.h"


char gBase64Chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,.";
u8 gBase64DecodeTable[256];

// On first use, numbers the alphabet from 0 to 63. Other characters give the error value 255.
u8 DecodeBase64Char(char character) {
    static u8 init = 1;
    if (init) {
        init = 0;
        memset(gBase64DecodeTable, 0xFF, sizeof(gBase64DecodeTable));
        for (int i = 0; i < 64; i++) {
            gBase64DecodeTable[gBase64Chars[i]] = i;
        }
    }
    return gBase64DecodeTable[character];
}

// Packs six bits from each of four characters into 24 bits. At the first bad character, stops and returns
// a high byte of 255 with all three data bytes zero.
u32 DecodeBase64Quad(const char* text) {
    u32 decoded = 0;
    for (int i = 0; i < 4; i++) {
        decoded <<= 6;
        u8 sextet = DecodeBase64Char(text[i]);
        if (!(sextet & 0xC0)) {
            decoded |= sextet;
        } else {
            decoded = 0xFF000000;
            break;
        }
    }
    return decoded;
}

// Returns zero without writing if the length is not a multiple of four. Even for one or two more bytes,
// a group must have four valid characters. On a bad character, returns zero and keeps the bytes already
// written. Returns one on filling the request or reaching the end of the text, whichever comes first.
int DecodeBase64String(void* out, s32 size, const char* in) {
    s32 len = strlen(in);
    int ok = 1;
    if (len & 3) {
        return 0;
    }
    for (s32 i = 0, n = 0; i < len && n < size; i += 4) {
        u32 decoded = DecodeBase64Quad(in + i);
        if (!(decoded & 0xFF000000)) {
            for (int shift = 16; n < size && shift >= 0; shift -= 8) {
                ((u8*)out)[n++] = decoded >> shift;
            }
        } else {
            ok = 0;
            break;
        }
    }
    return ok;
}
