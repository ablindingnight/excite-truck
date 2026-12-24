// Base64 decoding with a URL-ish alphabet ending in ",.": a lazily built reverse table,
// 4-character groups, and whole-string decode. Called by: fabric, trackobj, valtable. Names are guesses.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/base64.h"


char gBase64Chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,.";
u8 gBase64DecodeTable[256];

extern "C" {

// The value 0 to 63 of a character of the alphabet; 0xFF for any other character. The reverse table is built on the
// first call.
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

// Decodes 4 characters of 6 bits each into a 24 bit value; any character outside the alphabet gives 0xFF000000.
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

// Decodes the string 4 characters (3 bytes) at a time into out, stopping once size bytes are written (characters
// after that are not looked at). Returns 0 when the length is not a multiple of 4 or a group read has a bad
// character, else 1.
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

}  // extern "C"
