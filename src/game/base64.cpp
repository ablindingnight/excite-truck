// Base64 decoding (0x8012F7E0-0x8012FAB8) with a URL-ish alphabet ending in ",.": a lazily built
// reverse table, 4-character groups, and whole-string decode. Names are guesses.
// Used to read packed values in fabric, trackobj and valtable.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void* memset(void* p, int c, size_t n);
size_t strlen(const char* s);
}

char gBase64Chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,.";
u8 gBase64DecodeTable[256];

extern "C" {

u8 DecodeBase64Char(char c) {
    static u8 init = 1;
    if (init) {
        init = 0;
        memset(gBase64DecodeTable, 0xFF, sizeof(gBase64DecodeTable));
        for (int i = 0; i < 64; i++) {
            gBase64DecodeTable[gBase64Chars[i]] = i;
        }
    }
    return gBase64DecodeTable[c];
}

u32 DecodeBase64Quad(const char* s) {
    const char* p = s;
    u32 v = 0;
    for (int i = 0; i < 4; i++, p++) {
        v <<= 6;
        u8 d = DecodeBase64Char(*p);
        if (!(d & 0xC0)) {
            v |= d;
        } else {
            v = 0xFF000000;
            break;
        }
    }
    return v;
}

int DecodeBase64String(u8* out, s32 size, const char* in) {
    s32 len = strlen(in);
    int ok = 1;
    if (len & 3) {
        return 0;
    }
    for (s32 i = 0, n = 0; i < len && n < size; i += 4) {
        u32 v = DecodeBase64Quad(in + i);
        if (!(v & 0xFF000000)) {
            for (int shift = 16; n < size && shift >= 0; shift -= 8) {
                out[n++] = v >> shift;
            }
        } else {
            ok = 0;
            break;
        }
    }
    return ok;
}

}  // extern "C"
