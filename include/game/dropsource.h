#ifndef GAME_DROPSOURCE_H
#define GAME_DROPSOURCE_H
// Declares Droplet and DropSource for rectangular precipitation droplet emitters.
// DropSource::DropSource is defined in stub13.cpp; used by precip.cpp.

#include "game/common.h"

// One rectangular droplet emitter of a source (0x30).
struct Droplet {
    // The rotated normal sets the projected area for splash count and reflects the rain direction for spray velocity.
    ValVec3 n;       // offset 0x0
    // Local corner of the splash patch. Two random fractions of its edge vectors offset each drop before rotation.
    ValVec3 origin;  // offset 0xC
    // First edge of the rain emission area. A random fraction of it offsets the starting point from origin.
    ValVec3 sv;      // offset 0x18
    // Second edge of the rain emission area. Its random offset adds to the one along sv before the point is rotated.
    ValVec3 tv;      // offset 0x24
};

// Per-car entry in gDropSources with up to four droplets for SplashRainOnCars.
struct DropSource {
    DropSource(void);
    // Consecutive rain patches starting at source1. Only Wolf and wolf_e supply them, with three apiece.
    Droplet drops[4];  // offset 0x0
    // Patches read from the car's efx.val "droplet" node (source1 on, at most 4); 0 without one, so no rain splashes.
    s32 count;         // offset 0xC0
};

#endif
