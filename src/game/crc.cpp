// CRC-32 checksums help detect damaged game resources and save data.
// The loader calculates a checksum for the resource set header and ignores the result.
// If the table of contents passes its own check, the loader checks each resource that fits in the loaded data
// and stops at the first mismatch. The loader also checks resources read separately from the set.
// When streaming a resource, the game skips the check if it asked for fewer bytes than the whole resource.
// Otherwise a mismatch makes the game request the data again from the start of the resource.
// The game stores a checksum of the save data when writing. On load, after the save header passes, a checksum
// mismatch stops the game from applying the saved data.
// Talks to: res, mcsys.
#include "game/common.h"
#include "game/moduletag.h"


// DUMP_DATA gCrcTable u32
static const u32 gCrcTable[256] = {
#include "dumpdata/gCrcTable.inc"
};

// Start with the first four bytes inverted, high byte first, and process the rest. For fewer than four bytes,
// start with the value at table index 128 and process all the bytes. Work most significant bit first
// (polynomial 0x04C11DB7), then invert the result without padding.
u32 ComputeCrc32(const void* data, s32 len) {
    const u8* src_byte = (const u8*)data;
    u32 crc;
    if (len >= 4) {
        crc = src_byte[0] << 24;
        crc |= src_byte[1] << 16;
        crc |= src_byte[2] << 8;
        crc |= src_byte[3];
        crc = ~crc;
        src_byte += 4;
        len -= 4;
    } else {
        crc = gCrcTable[128];
    }
    for (int i = 0; i < len; i++) {
        crc = (crc << 8 | *src_byte++) ^ gCrcTable[crc >> 24];
    }
    return ~crc;
}
