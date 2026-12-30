// A small association table: up to 16 (key, key) -> pointer entries with lookup,
// insert and remove-by-value. Called by: ball, physics, playcar.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/assoc.h"

struct AssocEntry {
    s32 a;        // offset 0x0
    s32 b;        // offset 0x4
    void* value;  // offset 0x8
};

static AssocEntry gAssocEntries[16];
s32 gAssocEntryCount;
s32 lbl_8055E8DC;  // written, never read

// Resets the count without clearing the entries. Also zeros lbl_8055E8DC, which has no reader.
void ResetAssocEntries(void) {
    gAssocEntryCount = 0;
    lbl_8055E8DC = 0;
}

void ShutdownAssocTable(void) {}

// Returns the first value matching both keys, or null. The only
// caller is behind DbgFlag(8), which stays off in this build.
void* FindAssocEntry(s32 a, s32 b) {
    for (int i = 0; i < gAssocEntryCount; i++) {
        if (a == gAssocEntries[i].a && b == gAssocEntries[i].b) {
            return gAssocEntries[i].value;
        }
    }
    return 0;
}

// Appends the two keys and value pointer to the 16-entry table without checking capacity.
void AddAssocEntry(void* value, s32 a, s32 b) {
    gAssocEntries[gAssocEntryCount].b = b;
    gAssocEntries[gAssocEntryCount].a = a;
    gAssocEntries[gAssocEntryCount].value = value;
    gAssocEntryCount++;
}

// Removes every entry holding value, moving the last entry into each gap (so the order changes); ~Ball calls it.
void RemoveAssocValue(void* value) {
    int i = 0;
    while (i < gAssocEntryCount) {
        if (gAssocEntries[i].value == value) {
            gAssocEntries[i] = gAssocEntries[--gAssocEntryCount];
        } else {
            i++;
        }
    }
}
