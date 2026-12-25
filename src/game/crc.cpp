// CRC-32: MSB-first, polynomial 0x04C11DB7, with the first four bytes taken
// inverted as the initial value (no augmentation). Used for resource and save-data checks.
// Main function: ComputeCrc32. Called from: res and mcsys.
#include "game/common.h"
#include "game/moduletag.h"


// DUMP_DATA gCrcTable u32
static const u32 gCrcTable[256] = {
#include "dumpdata/gCrcTable.inc"
};

// Returns the CRC-32 (see the file header) of len bytes at data; under 4 bytes it starts from gCrcTable[128] instead.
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
