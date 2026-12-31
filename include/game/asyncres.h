#ifndef GAME_ASYNCRES_H
#define GAME_ASYNCRES_H
// A resource streamed from a resource set (res.cpp; ResourceGetStream opens one): loadpool and texture read
// through it. AsyncResource is the game's own name ("AsyncResource::pool",
// "AsyncResource: Bad crc on %s").
#include "game/common.h"

struct ResEntry;
class ResourceSet;

// ResourceGetStream links an entry to its set. Load copies resident
// data immediately or keeps a read handle for Poll.
class AsyncResource {
public:
    // Initializes a resource pool slot with no open handle or bound entry before ResourceGetStream fills it.
    AsyncResource(void) { Clear(); }
    // Clears the slot without canceling a read. DeleteAsyncResource handles cancellation before deletion.
    ~AsyncResource(void) { Clear(); }
    static void* operator new(size_t size, const char* name);
    static void operator delete(void* p);

    // Sets handle to -1, nulls buf, entry and set, zeros size and restores magic without touching the buffer data.
    void Clear(void) {
        handle = -1;
        buf = 0;
        entry = 0;
        set = 0;
        size = 0;
        magic = 0x19AFEE2A;
    }
    s32 Span(void);
    void Load(u8* dst, s32 n, s32 offs);
    s32 Start(void) const;  // file offset of the resource (inline, res.cpp)
    u8* Poll(s32* sizeOut);
    void Cancel(void);

    // Always 0x19AFEE2A (Clear); nothing tests it.
    u32 magic;          // offset 0x0
    // Matching resource entry. Its offset and size determine the sector range and flag 8 selects a resident copy.
    ResEntry* entry;    // offset 0x4
    // Resource set supplying the base offset for the entry and the starting sector for stream reads.
    ResourceSet* set;   // offset 0x8
    // A value of -1 means no open stream. Poll can still have a buffer to check after a close or a resident copy.
    s32 handle;         // offset 0xC
    // Start of the requested data in dst, past the sector padding. A resident copy starts at dst.
    u8* buf;            // offset 0x10
    // Requested bytes. A short request skips CRC. Poll reports the full entry size and retries bad CRCs at offset 0.
    s32 size;           // offset 0x14
};

#endif
