// Memory card system (0x802E6B50-0x802E72B8): the save file built from registered data chunks (each
// with a cookie, version and size), saved behind a checksummed 'MCSH' header and loaded back only
// if every chunk's format still matches. Names are guesses apart from the messages.
// Main functions: AddMemCardChunk, MemCardSystemSave, MemCardSystemLoad.
// Talks to: rmemcard (I/O), crc; chunk owners include ident, options, stats, achieve, pathcareer.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/mcchunk.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
void* memcpy(void* dst, const void* src, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
u8* MemAllocType1(const char* tag, u32 size);
void MemFreeType1(void* p);
u32 ComputeCrc32(const void* data, s32 len);  // checksum
int ReadMemoryCardFile(const char* name, void* buf, u32 size);  // read save file
int SaveGameFile(const char* name, void* buf, u32 size);  // write save file
}

// A registered chunk; cb gets the MemCardChunkEvents (mcchunk.h).
struct MemCardChunk {
    u32 cookie;          // offset 0x0
    u32 version;         // offset 0x4
    void* data;          // offset 0x8
    s32 size;            // offset 0xC
    void (*cb)(int ev);  // offset 0x10
};

struct ChunkHeader {
    u32 cookie;   // offset 0x0
    u32 version;  // offset 0x4
    s32 size;     // offset 0x8
};

struct MemCardHeader {
    u8 banner[0x2040];       // offset 0x0
    u32 magic;               // offset 0x2040
    u32 version;             // offset 0x2044
    u32 headerSize;          // offset 0x2048
    s32 dataSize;            // offset 0x204C
    u32 checksum;            // offset 0x2050
    s32 count;               // offset 0x2054
    ChunkHeader chunks[10];  // offset 0x2058
    u8 data[1];              // offset 0x20D0
};

s32 gMemCardChunkCount;  // chunks
u8 lbl_8055FFC4;
u8 lbl_8055FFC5;
char gCookieText[8];  // cookie as text
const char* gSaveFileName[2] = {"foo.bar", NULL};  // save file
MemCardChunk gMemCardChunks[10];

extern "C" {

void ResetMemCardChunks(void) {
    memset(gMemCardChunks, 0, sizeof(gMemCardChunks));
    gMemCardChunkCount = 0;
    lbl_8055FFC4 = 1;
    lbl_8055FFC5 = 0;
}

void fn_802E6B94(void) {}

const char* MemCardCookieToString(u32 cookie) {
    gCookieText[4] = 0;
    memcpy(gCookieText, &cookie, 4);
    return gCookieText;
}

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

void fn_802E6CA4(int) {}

u32 GetMemCardFileSize(void);
int FindMemCardChunk(u32 cookie, u32 version, s32 size);
int MemCardSystemSave(void);

int MemCardSystemLoad(void) {
    u32 total;
    int i;
    MemCardHeader* h;
    u8 loaded[10];
    total = GetMemCardFileSize();
    s32 dataSize = total - 0x20D0;
    h = (MemCardHeader*)MemAllocType1("mcs_data", total);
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

int MemCardSystemSave(void) {
    MemCardChunk* m;
    ChunkHeader* ch;
    int i;
    u32 total = GetMemCardFileSize();
    MemCardHeader* h = (MemCardHeader*)MemAllocType1("mcs_data", total);
    memset(h, 0, 0x20D0);
    h->magic = 'MCSH';
    h->version = 4;
    h->headerSize = 0x20D0;
    h->dataSize = total - 0x20D0;
    h->count = gMemCardChunkCount;
    memset(h->data, 0, total - 0x20D0);
    u8* p = h->data;
    m = gMemCardChunks;
    ch = h->chunks;
    for (i = 0; i < gMemCardChunkCount; m++, ch++, i++) {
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

int SaveMemCard(void) { return MemCardSystemSave(); }

void fn_802E712C(void) {}

u32 GetMemCardFileSize(void) {
    s32 total = 0x20D0;
    for (int i = 0; i < gMemCardChunkCount; i++) {
        total += gMemCardChunks[i].size;
    }
    return (total + 0x1FFF) & ~0x1FFF;
}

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

}  // extern "C"
