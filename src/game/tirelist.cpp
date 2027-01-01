// Race physics reserves 32 tire records of 100 bytes each and sets four bytes in each record to zero.
// The game never reads the records. Retry, Restart and replay keep the same list until race cleanup frees it.
// Talks to: phystask, mem.
#include "game/mem.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/tirelist.h"


struct Tire {
    // Leaves the record untouched. Race setup clears only the four bytes starting at offset 0x50.
    Tire(void) {}
    u8 pad0[0x50];
    // Set to zero during race setup and never read.
    s32 f50;  // offset 0x50
    u8 pad54[0x64 - 0x54];
};

Tire* gTireArray;

// Reserves the 32 records and writes zero at offset 0x50 in each one.
void InitializeTireList(void) {
    gTireArray = new ("tire_list") Tire[32];
    for (int i = 0; i < 32; i++) {
        gTireArray[i].f50 = 0;
    }
}

// Frees the list and clears its address at race cleanup.
void FreeTireList(void) {
    delete[] gTireArray;
    gTireArray = 0;
}
