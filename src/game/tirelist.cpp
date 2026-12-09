// Tire list (0x801AFAC8-0x801AFC28): a pool of 32 tire records allocated at startup and freed at shutdown.
// Names are guesses apart from the "tire_list" allocation tag.
#include "game/common.h"
#include "game/moduletag.h"

void* operator new[](size_t size, const char* tag);

struct Tire {
    Tire(void) {}
    u8 pad0[0x50];
    s32 f50;  // offset 0x50
    u8 pad54[0x64 - 0x54];
};

Tire* gTireArray;

extern "C" {

void InitializeTireList(void) {
    gTireArray = new ("tire_list") Tire[32];
    for (int i = 0; i < 32; i++) {
        gTireArray[i].f50 = 0;
    }
}

void FreeTireList(void) {
    delete[] gTireArray;
    gTireArray = 0;
}

}  // extern "C"
