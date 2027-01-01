// Reads the .tab files that give each picture's position on a sheet of artwork and its default size on screen.
// Each table uses rows of equal length with room in the header for the positions of up to 16 columns.
// The first time the game reads a new copy in memory, it reverses the byte order of each number
// in the header and leaves the text unchanged.
// Each row describes one picture. The game reads a number from the start of each of six text columns.
// The first two pairs give opposite corners on the sheet. The last two numbers give the picture's
// width and height on screen. After reading all the pictures the game releases the table.
// Talks to: gart, res.
#include "game/common.h"
#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/byteswap.h"
#include "game/strtab.h"

struct StringTable {
    // count is the rows, stride the bytes per row; unk4 is only byte-swapped.
    u32 count;        // offset 0x0
    u32 unk4;
    u32 column[16];   // offset 0x8 (byte offset of each column within a row)
    u32 stride;       // offset 0x48
    // Rows at stride * row + column[c]; the only user, gart.cpp, reads c 0-5 as u0, v0, u1, v1, width, height.
    char data[4];     // offset 0x4C
};



// Gets the 'STAB' resource called name, panicking if it is missing or its version is not 0. When it needs swapping,
// byte-swaps count, unk4, the 16 column words and stride. Returns the table.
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
        SwapWords(t->column, 16);
        SwapWord(&t->stride);
    }
    return t;
}

// Drops the art loader's table reference and reports whether the resource entry exists with zero references left.
int ReleaseStringTable(StringTable* t) { return ReleaseResource(t); }

// Returns the row count that bounds the art loader's loop over picture definitions.
u32 GetStringTableCount(StringTable* t) { return t->count; }

// Returns the string address at the row stride offset plus column[lang] (gart, the only caller, passes 0-5).
const char* GetStringTableEntry(StringTable* t, int row, int lang) {
    return t->data + t->stride * row + t->column[lang];
}
