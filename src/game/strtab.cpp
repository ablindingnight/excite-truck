// String tables (0x8012F150-0x8012F31C): 'STAB' resources holding fixed-stride rows of strings with one
// column per language, byte-swapped on first load. Names are guesses.
// Main functions: LoadStringTable, ReleaseStringTable. Called from: gart.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/byteswap.h"

struct StringTable {
    u32 count;        // offset 0x0
    u32 unk4;
    u32 column[16];   // offset 0x8 (byte offset of each language within a row)
    u32 stride;       // offset 0x48
    char data[4];     // offset 0x4C
};

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
int ReleaseResource(void* p);
}


extern "C" {

StringTable* LoadStringTable(const char* name) {
    bool swap;
    u32 version;
    StringTable* t = (StringTable*)ResourceGet(name, 'STAB', &version, 0, 0, &swap);
    if (!t) {
        GamePanic("Can't find string table %s", name);
    }
    if (version != 0) {
        GamePanic("Wrong string table version %x (expecting %x) in %s", version, 0, name);
    }
    if (swap) {
        SwapWord(&t->count);
        SwapWord(&t->unk4);
        for (int i = 0; i < 16; i++) {
            SwapWord(&t->column[i]);
        }
        SwapWord(&t->stride);
    }
    return t;
}

int ReleaseStringTable(StringTable* t) { return ReleaseResource(t); }

u32 GetStringTableCount(StringTable* t) { return t->count; }

const char* GetStringTableEntry(StringTable* t, int row, int lang) { return t->data + t->stride * row + t->column[lang]; }

}  // extern "C"
