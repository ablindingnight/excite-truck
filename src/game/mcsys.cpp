// One Wii save ("foo.bar") shared by Excite Race, Challenge, Versus and Tutorial. At startup the game registers
// seven chunks, including profiles, options and career progress. Retry, Restart and replay keep that registration.
// 1. At the front end, check the 'MCSH' header, CRC32 of the padded data and each saved cookie, version and size
//    before copying any chunk. A read failure asks for a new save. A bad header, checksum or chunk does not.
// 2. On save, copy each owner's bytes between its pre-save and saved callbacks, if present. "Saved" is before I/O.
//    rmemcard.cpp takes a copy for the background task. Success here means the task accepted the request.
// MemCardSystemPrepare and OnLoadMemoryCardSystem run but do nothing.
// Talks to: app, mmain, rmemcard, crc, ident, options, stats, achieve, pathcareer, trackmusic, rep.
#include <string.h>
#include "game/common.h"
#include "game/mcsys.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mcchunk.h"
#include "game/rmemcard.h"

u32 ComputeCrc32(const void* data, s32 len);  // checksum

// A registered chunk; cb gets the MemCardChunkEvents (mcchunk.h).
struct MemCardChunk {
    // Four-character id that matches a saved chunk to this one.
    u32 cookie;          // offset 0x0
    // A saved chunk is loaded only when its version and size also match.
    u32 version;         // offset 0x4
    // The size bytes saved from here and loaded back.
    void* data;          // offset 0x8
    s32 size;            // offset 0xC
    void (*cb)(int ev);  // offset 0x10
};

struct ChunkHeader {
    // The chunk's cookie, version and size as saved; its bytes follow the previous chunk's in data.
    u32 cookie;   // offset 0x0
    u32 version;  // offset 0x4
    s32 size;     // offset 0x8
};

struct MemCardHeader {
    // Left zero: the banner is written separately, as banner.bin.
    u8 banner[0x2040];       // offset 0x0
    // magic 'MCSH', version 4 and headerSize 0x20D0 are all checked on load.
    u32 magic;               // offset 0x2040
    u32 version;             // offset 0x2044
    u32 headerSize;          // offset 0x2048
    // Bytes of data, and checksum is their CRC32.
    s32 dataSize;            // offset 0x204C
    u32 checksum;            // offset 0x2050
    // Chunks used of the chunks table.
    s32 count;               // offset 0x2054
    ChunkHeader chunks[10];  // offset 0x2058
    // The chunks' bytes, in table order.
    u8 data[1];              // offset 0x20D0
};

s32 gMemCardChunkCount;  // chunks
u8 lbl_8055FFC4;  // written, never read
u8 lbl_8055FFC5;  // written, never read
char gCookieText[8];  // cookie as text
const char* gSaveFileName[2] = {"foo.bar", NULL};  // save file
MemCardChunk gMemCardChunks[10];

// Zeros the ten chunk records and count, then sets lbl_8055FFC4 to 1 and lbl_8055FFC5 to 0.
void ResetMemCardChunks(void) {
    memset(gMemCardChunks, 0, sizeof(gMemCardChunks));
    gMemCardChunkCount = 0;
    lbl_8055FFC4 = 1;
    lbl_8055FFC5 = 0;
}

// Unused: empty shutdown hook. The front-end loop never returns to ShutdownSystems (popwarn.cpp).
void MemCardSystemEndOperation(void) {}

// Copies the four cookie bytes in memory order into a shared buffer and adds a null terminator.
const char* MemCardCookieToString(u32 cookie) {
    gCookieText[4] = 0;
    memcpy(gCookieText, &cookie, 4);
    return gCookieText;
}

// Registers size bytes at data as the save chunk cookie, with its version and event callback cb (may be 0); a cookie
// added twice is fatal. Owners such as ident, options and stats add theirs.
void AddMemCardChunk(u32 cookie, u32 version, void* data, s32 size, void (*cb)(int)) {
    DebugPrint("chunk: %s (%x) %d bytes", MemCardCookieToString(cookie), version, size);
    for (int i = 0; i < gMemCardChunkCount; i++) {
        if (cookie == gMemCardChunks[i].cookie) {
            GamePanic("MemCardSystem: cookie %x already added", cookie);
        }
    }
    MemCardChunk* c = &gMemCardChunks[gMemCardChunkCount];
    c->cookie = cookie;
    c->version = version;
    c->data = data;
    c->size = size;
    gMemCardChunkCount++;
    c->cb = cb;
}

// Empty in the game. LoadMemoryCardSystem (mmain) calls it with 1 before MemCardSystemLoad.
void OnLoadMemoryCardSystem(int) {}

u32 GetMemCardFileSize(void);
int FindMemCardChunk(u32 cookie, u32 version, s32 size);

// Validate the entries listed in the file, then copy in file order between each owner's pre-load and loaded
// callbacks. On failure with a missing chunk, notify all registered callbacks. Request a new save only for a failed
// read. The diagnostic prints do nothing (log.cpp). Returns zero on success and failure.
int MemCardSystemLoad(void) {
    u32 total;
    int i;
    MemCardHeader* h;
    u8 loaded[10];
    total = GetMemCardFileSize();
    s32 dataSize = total - 0x20D0;
    h = (MemCardHeader*)MemAlloc("mcs_data", total);
    memset(h, 0, 0x20D0);
    memset(h->data, 0, dataSize);
    for (i = 0; i < 10; i++) {
        loaded[i] = 0;
    }
    int ok = 0;
    int failed = 0;
    if (!ReadMemoryCardFile(gSaveFileName[0], h, total)) {
        DebugPrint("MemCardSystemLoad fails");
        failed = 1;
    } else if (h->dataSize != dataSize) {
        DebugPrint("memcard: size mismatch %d vs %d", h->dataSize, dataSize);
    } else if (h->magic != 'MCSH' || h->version != 4 || h->headerSize != 0x20D0 ||
               (u32)h->dataSize != (u32)dataSize) {
        DebugPrint("MemCardSystemLoad: bad/corrupt header");
        DebugPrint("(%x, %x, %d, %d)", h->magic, h->version, h->headerSize, h->dataSize);
        DebugPrint("data_size = %d", dataSize);
    } else {
        // Verify the CRC32 and chunk table, then copy each chunk and fire pre/post-load callbacks.
        u32 sum = ComputeCrc32(h->data, h->dataSize);
        if (sum != h->checksum) {
            DebugPrint("Memcard: bad checksum (%x != %x)", sum, h->checksum);
        } else {
            u8* p = h->data;
            ok = 1;
            for (i = 0; i < h->count; i++) {
                ChunkHeader* c = &h->chunks[i];
                if (FindMemCardChunk(c->cookie, c->version, c->size) < 0) {
                    ok = 0;
                }
            }
            if (ok) {
                for (int j = 0; j < h->count; j++) {
                    ChunkHeader* ch = &h->chunks[j];
                    int idx = FindMemCardChunk(ch->cookie, ch->version, ch->size);
                    if (idx >= 0) {
                        loaded[idx] = 1;
                        MemCardChunk* m = &gMemCardChunks[idx];
                        if (m->cb) {
                            m->cb(kChunkPreLoad);
                        }
                        memcpy(m->data, p, m->size);
                        if (m->cb) {
                            m->cb(kChunkLoaded);
                        }
                    } else {
                        ok = 0;
                    }
                    p += ch->size;
                }
            }
        }
    }
    MemFreeType1(h);
    // Notify chunk callbacks if any registered chunk missed loading; trigger save if read failed.
    if (!ok) {
        int missing = 0;
        for (i = 0; i < gMemCardChunkCount; i++) {
            if (!loaded[i]) {
                missing = 1;
            }
        }
        if (missing) {
            for (i = 0; i < gMemCardChunkCount; i++) {
                if (gMemCardChunks[i].cb) {
                    gMemCardChunks[i].cb(kChunkNotLoaded);
                }
            }
        }
        if (!failed) {
            DebugPrint("Loading error...");
        } else {
            MemCardSystemSave();
        }
    }
    return 0;
}

// Builds the 'MCSH' save image from every registered chunk (each copied between kChunkPreSave and kChunkSaved) with
// a CRC32 of the data, and returns SaveGameFile("foo.bar", ...).
int MemCardSystemSave(void) {
    MemCardChunk* m;
    ChunkHeader* ch;
    int i;
    u32 total = GetMemCardFileSize();
    MemCardHeader* h = (MemCardHeader*)MemAlloc("mcs_data", total);
    memset(h, 0, 0x20D0);
    h->magic = 'MCSH';
    h->version = 4;
    h->headerSize = 0x20D0;
    h->dataSize = total - 0x20D0;
    h->count = gMemCardChunkCount;
    memset(h->data, 0, total - 0x20D0);
    u8* p = h->data;
    for (i = 0; i < gMemCardChunkCount; i++) {
        m = &gMemCardChunks[i];
        ch = &h->chunks[i];
        ch->cookie = m->cookie;
        ch->version = m->version;
        ch->size = m->size;
        if (m->cb) {
            m->cb(kChunkPreSave);
        }
        memcpy(p, m->data, m->size);
        if (m->cb) {
            m->cb(kChunkSaved);
        }
        p += m->size;
    }
    h->checksum = ComputeCrc32(h->data, h->dataSize);
    DebugPrint("memcard: writing file (%d blocks, %d bytes)", (s32)(total + 0x1FFF) / 0x2000, total);
    int r = SaveGameFile(gSaveFileName[0], h, total);
    MemFreeType1(h);
    return r;
}

// Returns whether the save task accepted the packed game data. The NAND write can still fail later.
int SaveMemCard(void) { return MemCardSystemSave(); }

// Runs but does nothing at startup and before the front-end load. The manual profile reload is unused.
void MemCardSystemPrepare(void) {}

// Adds the chunk sizes to 0x20D0 and rounds the total file size up to a multiple of 0x2000.
u32 GetMemCardFileSize(void) {
    s32 total = 0x20D0;
    for (int i = 0; i < gMemCardChunkCount; i++) {
        total += gMemCardChunks[i].size;
    }
    return (total + 0x1FFF) & ~0x1FFF;
}

// Returns the first matching cookie index or -1 if absent. A size or version mismatch on that entry
// calls silent DebugPrint and returns -1. MemCardSystemLoad checks saved chunks here.
int FindMemCardChunk(u32 cookie, u32 version, s32 size) {
    for (int i = 0; i < gMemCardChunkCount; i++) {
        MemCardChunk* c = &gMemCardChunks[i];
        if (c->cookie == cookie) {
            if (c->version != version || c->size != size) {
                DebugPrint("MemCardSystem: bad chunk format for %x", cookie);
                return -1;
            }
            return i;
        }
    }
    return -1;
}
