#ifndef GAME_RESOURCESET_H
#define GAME_RESOURCESET_H
#include "game/common.h"

struct ResEntry;

struct ResData {
    ResEntry* entry;  // offset 0x0
    u32 magic;        // offset 0x4 ('MGI!')
    u8 body[4];       // offset 0x8
};

struct ResEntry {
    char name[0x20];  // offset 0x0
    u32 type;         // offset 0x20
    u32 info;         // offset 0x24
    s32 size;         // offset 0x28
    s32 offset;       // offset 0x2C
    u32 crc;          // offset 0x30
    u32 flags;        // offset 0x34 (1 got, 2 referenced, 4 extracted, 8 resident)
    s32 refs;         // offset 0x38
    ResData* data;    // offset 0x3C
    void* mem;        // offset 0x40
};

struct ResTocHeader {
    u32 version;     // offset 0x0
    u32 size;        // offset 0x4
    u32 createTime;  // offset 0x8
    u32 count;       // offset 0xC
    u32 loadSize;    // offset 0x10
};

struct ResToc {
    u32 version;          // offset 0x0
    u32 size;             // offset 0x4
    u32 createTime;       // offset 0x8
    u32 count;            // offset 0xC
    u32 loadSize;         // offset 0x10
    ResEntry entries[1];  // offset 0x14
};

struct ResSetHeader {
    u32 magic;         // offset 0x0 ('RST0')
    u32 headerSize;    // offset 0x4
    u32 version;       // offset 0x8
    u32 flags;         // offset 0xC (1: TOC in the library)
    u32 fileSize;      // offset 0x10
    u32 createTime;    // offset 0x14
    s32 baseOffset;    // offset 0x18
    u32 unk1C;
    s32 resCount;      // offset 0x20
    s32 loadSize;      // offset 0x24
    u32 unk28;
    u32 tocCrc;        // offset 0x2C
    u32 unk30;
};

class ResourceSet {
public:
    inline ResourceSet(void);
    inline ResourceSet(const char* set_name, const char* set_path, ResSetHeader* header, int file);
    ~ResourceSet(void);

    inline void Init(const char* set_name, const char* set_path, ResSetHeader* header, int file);

    inline void Unload(void);

    char name[0x20];     // offset 0x0
    char path[0x40];     // offset 0x20
    ResEntry* entries;   // offset 0x60
    ResToc* toc;         // offset 0x64
    ResSetHeader hdr;    // offset 0x68
    s32 refs;            // offset 0x9C
    void* mem;           // offset 0xA0
    s32 fd;              // offset 0xA4 (first sector)
    ResourceSet* next;   // offset 0xA8
    u8 loaded;           // offset 0xAC
    u8 pending;          // offset 0xAD
};

#endif
