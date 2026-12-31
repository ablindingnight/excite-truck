// Tire list: a pool of 32 tire records allocated at startup and freed at shutdown.
#include "game/mem.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/tirelist.h"


struct Tire {
    // Leaves each tire record untouched. The list initializer then clears the word at offset 0x50 in all 32.
    Tire(void) {}
    u8 pad0[0x50];
    // Only zeroed by InitializeTireList; nothing else uses the tire pool.
    s32 f50;  // offset 0x50
    u8 pad54[0x64 - 0x54];
};

Tire* gTireArray;

// Allocates 32 tires and sets the f50 field of each one to zero.
void InitializeTireList(void) {
    gTireArray = new ("tire_list") Tire[32];
    for (int i = 0; i < 32; i++) {
        gTireArray[i].f50 = 0;
    }
}

// Deletes the tire array and clears the global pointer.
void FreeTireList(void) {
    delete[] gTireArray;
    gTireArray = 0;
}
