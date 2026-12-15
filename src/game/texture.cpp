// Textures (0x802CA0E4-0x802CCBC0, texture.cpp): the 512-slot texture table (reference-counted "TEX "
// tt_texture resources by name, render targets, the null and lightmap textures) and the mip0 texture
// cache that streams the full-resolution level of big textures (".tm0") into a 1.5M SimpleHeap by
// on-screen size, discarding the least useful ones a couple of frames later. Names are guesses apart
// from the strings.
// Talks to: drtex (hardware objects), res, gndtex; used by all drawing code.
#include <string.h>
#include "game/common.h"
#include "game/mem.h"
#include "game/kernel.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/asyncres.h"
#include "game/byteswap.h"
#include "game/strcopy.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

// A tt_texture header ("TEX " resource, version 15).
struct TTHeader {
    u16 w;        // offset 0x0
    u16 h;        // offset 0x2
    s8 fmt;       // offset 0x4
    u8 flags;     // offset 0x5 (0x80: fixed up)
    u8 wrapS;     // offset 0x6
    u8 wrapT;     // offset 0x7
    u8 prio;      // offset 0x8
    u8 prio2;     // offset 0x9
    u8 alpha_ref;      // offset 0xA
    u8 mips;      // offset 0xB
    u16 zhint;    // offset 0xC
    u8 padE[6];
    u32 data;     // offset 0x14
};

// What the GX layer gets to build a texture object (0x34).
struct GXTexDesc {
    s32 format;   // offset 0x0
    s32 mode;     // offset 0x4
    s32 flags;    // offset 0x8
    s32 zhint;    // offset 0xC
    s32 wrapS;    // offset 0x10
    s32 wrapT;    // offset 0x14
    s32 mips;     // offset 0x18
    u8 alpha_ref;     // offset 0x1C
    s32 fmt;      // offset 0x20
    s32 w;        // offset 0x24
    s32 h;        // offset 0x28
    struct TexImage* data;  // offset 0x2C (relocated TTHeader::data)
    struct GXTex* user;     // offset 0x30
};

struct TexListEntry {
    s32 refs;         // offset 0x0
    char name[32];    // offset 0x4
    s32 key;          // offset 0x24
    GXTex* gx;        // offset 0x28
    TTHeader* res;    // offset 0x2C
    u8 shared;        // offset 0x30 (resource supplied by the caller)
    s32 kind;         // offset 0x34
    f32 size;         // offset 0x38 (smallest on-screen size this frame)
    s32 mip0Bytes;    // offset 0x3C
    GXTex* mip0;      // offset 0x40
    void* mip0Mem;    // offset 0x44
    s32 uses;         // offset 0x48
};

extern "C" {
void* ResourceGet(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
int ReleaseResource(void* res);
AsyncResource* ResourceGetStream(const char* name, u32 type, u32* version);
void DeleteAsyncResource(AsyncResource* resource);
int IsOutsideScene(void);
void SwizzlePalettedTexture(GXTexDesc* d, const char* name);
GXTex* drCreateTexture(const GXTexDesc* d, const char* name);
void ReleaseTextureResources(GXTex* gx);
int HasFreeTextureSlot(void);
GXTex* LoadTextureHandle(void);
void drReleaseTexture(GXTex* gx);
void LoadTextureObject(GXTex* gx, int map);
void BindLightmapTexture(GXTex* gx);
void SetRenderTargetTexture(GXTex* gx);
void CopyEfbToRenderTarget(void);
void BeginTextureRenderTarget(void* gx);
void EndTextureRenderTarget(void* gx);
void SetGroundTextureSlot(int i, GXTex* gx);
}

struct SimpleHeap;

struct HeapBlock {
    u32 magic;         // offset 0x0
    s32 size;          // offset 0x4
    HeapBlock* next;   // offset 0x8
    SimpleHeap* owner; // offset 0xC
};

struct SimpleHeap {
    SimpleHeap(void* mem, s32 heap_bytes, u32 alignment) {
        used = 0;
        align = alignment - 1;
        HeapBlock* initial_block = (HeapBlock*)mem;
        initial_block->magic = 0xABCFEED0;
        initial_block->next = 0;
        initial_block->size = heap_bytes - ((align + 0x10) & ~align);
        initial_block->owner = this;
        free = initial_block;
        strict = 1;
    }
    ~SimpleHeap(void) {
        if (used) {
            Dump("~SimpleHeap");
            GamePanic("SimpleHeap Destroyed with pending allocations");
        }
    }
    void* Alloc(s32 n);
    static void ReportAllocationFailure(s32 size) {
        GamePanic("SimpleHeap: out of memory for %d byte allocation.", size);
    }
    void Dump(const char* who) {
        DebugPrint("SimpleHeap dump: %s", who);
        DebugPrint("Allocated:");
        u32 total = 0;
        for (HeapBlock* b = used; b; b = b->next) {
            DebugPrint("\tuser ptr %8.8p: %d", b + 1, b->size);
            total += b->size;
        }
        DebugPrint("\t%dK total", total >> 10);
        u32 total2 = 0;
        DebugPrint("Free:");
        for (HeapBlock* b = free; b; b = b->next) {
            DebugPrint("\tuser ptr %8.8p: %d", b + 1, b->size);
            total2 += b->size;
        }
        DebugPrint("\t%dK total", total2 >> 10);
    }
    void UnlinkUsedBlock(HeapBlock* block) {
        HeapBlock* used_block;
        for (HeapBlock** used_link = &used; (used_block = *used_link) != 0; used_link = &used_block->next) {
            if (used_block == block) {
                *used_link = block->next;
                break;
            }
        }
    }
    HeapBlock** ReleaseBlock(void* allocation) {
        HeapBlock* block = (HeapBlock*)((u8*)allocation - (align + 1));
        UnlinkUsedBlock(block);
        block->next = free;
        free = block;
        return &free;
    }
    void CoalesceFreeBlocks(HeapBlock**& block_link) {
        int merged;
        do {
            merged = 0;
            HeapBlock* block;
            HeapBlock* other_block;
            for (HeapBlock** free_link = &free; (other_block = *free_link) != 0; free_link = &other_block->next) {
                block = *block_link;
                int adjacent = 1;
                if ((1 + ((u8*)block + align) + block->size) != (u8*)other_block &&
                    (1 + ((u8*)other_block + align) + other_block->size) != (u8*)block) {
                    adjacent = 0;
                }
                if (adjacent) {
                    HeapBlock** first = block_link;
                    if ((1 + ((u8*)other_block + align) + other_block->size) == (u8*)block) {
                        first = free_link;
                        free_link = block_link;
                    }
                    (*first)->size += (*free_link)->size + ((align + 0x10) & ~align);
                    *free_link = (*free_link)->next;
                    block_link = first;
                    merged = 1;
                    break;
                }
            }
        } while (merged);
    }
    void Free(void* allocation) {
        HeapBlock** block_link = ReleaseBlock(allocation);
        CoalesceFreeBlocks(block_link);
    }

    u8 strict;         // offset 0x0
    s32 align;         // offset 0x4
    HeapBlock* free;   // offset 0x8
    HeapBlock* used;   // offset 0xC
};

namespace {

// A streaming load of one mip0 (0x18).
struct MipLoad {
    AsyncResource* res; // offset 0x0
    s32 tex;            // offset 0x4
    void* mem;          // offset 0x8
    GXTex* gx;          // offset 0xC
    s32 wait;           // offset 0x10 (-1 loading, else discards still pending)
    MipLoad* next;      // offset 0x14
};

// A mip0 discarded but kept until the GPU is done with it (0x14).
struct MipDiscard {
    const char* name;   // offset 0x0
    GXTex* gx;          // offset 0x4
    s32 frame;          // offset 0x8
    MipLoad* load;      // offset 0xC
    MipDiscard* next;   // offset 0x10
};

struct MipSlot {
    void Init(s32 i) { tex = i; }
    s32 tex;         // offset 0x0
    s32 state;       // offset 0x4 (0 none, 1 loading, 2 resident)
    f32 score;       // offset 0x8
    s32 frame;       // offset 0xC
    MipSlot* next;   // offset 0x10
};

struct MipHeap {
    void* mem;          // offset 0x0
    SimpleHeap* heap;   // offset 0x4
    s32 size;           // offset 0x8
    s32 unkC;           // offset 0xC
    s32 unk10;          // offset 0x10
    s32 unk14;          // offset 0x14
};

struct TexCache {
    TexCache(void);
    ~TexCache(void) {
        delete[] loadPool;
        delete[] discardPool;
        heapRef = 0;
        delete mip.heap;
        delete[] (u8*)mip.mem;
        mip.mem = 0;
        mip.heap = 0;
        mip.size = 0;
    }

    MipLoad* loads;          // offset 0x0
    MipLoad* freeLoads;      // offset 0x4
    MipLoad* loadPool;       // offset 0x8
    MipDiscard* discards;    // offset 0xC
    MipDiscard* freeDiscards; // offset 0x10
    MipDiscard* discardPool; // offset 0x14
    s32 loadedBytes;         // offset 0x18
    u32 startTime;           // offset 0x1C
    MipHeap mip;             // offset 0x20
    MipHeap* heapRef;        // offset 0x38
    MipSlot slots[512];      // offset 0x3C
    MipSlot* resident;       // offset 0x283C
    MipSlot* cut;            // offset 0x2840
    MipSlot* best;           // offset 0x2844
    s32 frame;               // offset 0x2848
};


}  // namespace


TexListEntry* gTextureList;
s32 gNullTexture;     // null texture
s32 gBoundTexture;     // bound texture
TexCache* gTextureCache;
extern "C" f32 gTextureSizeScale;

const char* gNullTextureName = "null.tex";
s32 gLightMapTexture = -1;  // lightmap

extern "C" {

void InitTexCache(void);
void DestroyTextureCache(void);
void UnloadTextureMip(s32 id);
void DropTextureRef(s32 id);
TexListEntry* AllocTexListEntry(void);
TTHeader* CreateTextureHeader(u16 w, u16 h, u8 fmt, u8 flags, u16 zhint, u8 wrapT);
void ReleaseTexResources(GXTex* gx);
void LogTextureEvent(const char* name, const char* what);
void MoveMipLoad(MipLoad** to, MipLoad** from, MipLoad* load);
void UnlinkMipLoadNode(MipLoad** list, MipLoad* load);
void MoveMipDiscard(MipDiscard** to, MipDiscard** from, MipDiscard* discard);
void UnlinkMipDiscardNode(MipDiscard** list, MipDiscard* discard);
void ForgetMipLoadInDiscards(TexCache* cache, MipLoad* load);
void LoadTextureMipmap(TexCache* cache, MipLoad* load);
void LoadTextureResource(TexCache* cache, MipLoad* load, s32 id);
static int QueueTextureMipDiscard(TexCache* cache, s32 id, s32 frame, MipLoad* load);
SimpleHeap* GetTexCacheHeap(TexCache* cache);

// Stripped from the DOL; only their strings remain.
int TexBitsPerTexel(int fmt) {
    GamePanic("texture: get_bits_per_texel: unknown tex type %d", fmt);
    return 0;
}

void InitializeTextureList(void) {
    gTextureList = new ("texlist") TexListEntry[512];
    InitTexCache();
    for (int i = 0; i < 512; i++) {
        memset(&gTextureList[i], 0, sizeof(TexListEntry));
    }
    gBoundTexture = -2;
    gNullTexture = LoadTextureByName(gNullTextureName, 0);
    if (gNullTexture == -1) {
        GamePanic("texture: could not load %s!!", gNullTextureName);
    }
    gLightMapTexture = LoadTextureByName("gclmap.tex", 0);
    if (gLightMapTexture != -1) {
        DebugPrint("texture: loaded lightmap");
        BindLightmapTexture(gTextureList[gLightMapTexture].gx);
    } else {
        DebugPrint("texture: can't load lightmap (pre-genesis)");
    }
}

void ReleaseTextureCache(void) {
    if (gLightMapTexture != -1) {
        gxForgetTexture(gLightMapTexture);
        gLightMapTexture = -1;
    }
    gxForgetTexture(gNullTexture);
    gNullTexture = -1;
    for (int i = 0; i < 512; i++) {
        if (gTextureList[i].refs) {
            GamePanic("gxTexture: texture %d (%s) still in use", i, gTextureList[i].name);
        }
    }
    DestroyTextureCache();
    delete[] gTextureList;
    gTextureList = 0;
}

GXTex* GetGxTexture(s32 id) { return gTextureList[id].gx; }

// name.ext -> name.tm0
char* StripExtensionAndAddTm0(char* dst, int capacity, const char* name) {
    SafeStrCopy(dst, name, capacity);
    char* dot = strrchr(dst, '.');
    *dot = 0;
    const char* ext = ".tm0";
    char* write_ptr = dst;
    while (*write_ptr) {
        capacity--;
        write_ptr++;
    }
    if (capacity > 0) {
        SafeStrCopy(write_ptr, ext, capacity);
    }
    return dst;
}

const char* gMip0Name = "mip-0";

s32 LoadTextureSpan(const char* name) {
    char buf[32];
    u32 ver;
    s32 span = 0;
    StripExtensionAndAddTm0(buf, 32, name);
    AsyncResource* stream = ResourceGetStream(buf, 'TEX ', &ver);
    if (stream) {
        span = stream->Span();
        DeleteAsyncResource(stream);
    }
    return span;
}

void InitializeTextureDescriptor(GXTexDesc* desc, const TTHeader* header, s32 mode, u32 data, s32 user) {
    memset(desc, 0, sizeof(GXTexDesc));
    desc->flags = header->mips & 1;
    desc->format = header->flags & 0x7F;
    desc->wrapT = header->wrapT;
    desc->wrapS = header->wrapS;
    desc->zhint = header->zhint;
    desc->mips = header->mips;
    desc->alpha_ref = header->alpha_ref;
    desc->mode = mode;
    desc->fmt = header->fmt;
    desc->w = header->w;
    desc->h = header->h;
    desc->data = (struct TexImage*)header->data;
    desc->user = (struct GXTex*)data;
    if (user == 2) {
        desc->flags |= 1;
    } else if (user == 6) {
        desc->flags |= 2;
    } else if (user == 5) {
        desc->flags |= 4;
    }
}

GXTex* CreateSceneTexture(const TTHeader* header, const char* name, int render_target, u32 data, s32 kind) {
    GXTexDesc desc;
    if (!IsOutsideScene() && name != gMip0Name) {
        DebugPrint("texture: create %s in scene", name);
    }
    InitializeTextureDescriptor(&desc, header, render_target == 1 ? 3 : 1, data, kind);
    return drCreateTexture(&desc, name);
}

void FixupTextureHeader(TTHeader* header, const char* name, u32 data, s32 kind) {
    if (!(header->flags & 0x80)) {
        GXTexDesc desc;
        SwapWord(&header->data);
        SwapHalf(&header->w);
        SwapHalf(&header->h);
        SwapHalf(&header->zhint);
        header->data = (u32)((u8*)header + header->data);  // offset -> pointer
        InitializeTextureDescriptor(&desc, header, 0, data, kind);
        SwizzlePalettedTexture(&desc, name);
        header->flags |= 0x80;
    }
}

TTHeader* LoadTextureHeader(const char* name, s32 kind) {
    u32 ver;
    u32 size;
    u8 first = 0;
    u8 swapped = 0;
    TTHeader* h = (TTHeader*)ResourceGet(name, 'TEX ', &ver, &size, &first, &swapped);
    if (h) {
        if ((u32)h & 0x7F) {
            GamePanic("tt_texture(%s) misaligned (0x%x)", name, h);
        }
        if (ver != 15) {
            GamePanic("tt_texture(%s) bad version (%d)", name, ver);
        }
        if (swapped) {
            FixupTextureHeader(h, name, 0, kind);
        }
    }
    return h;
}

// A model material's type (the MMT_* names GetMaterialTypeName prints).
enum MaterialType {
    kMmtBaseLayer = 0,
    kMmtUntexturedBaseLayer = 1,
    kMmtBaseLayerWithSimpleSpecular = 2,
    kMmtChrome = 3,
    kMmtEnvLayer = 4,
    kMmtDecalLayer = 5,
    kMmtDecalEnvLayer = 6,
    kMmtZWrite = 7,
    kMmtGlass = 8,
    kMmtGlassEnvLayer = 9,
    kMmtGlassDecal = 10,
    kMmtGlassDecalEnvLayer = 11,
    kMmtDirtLayer = 12,
    kMmtInvalid = 13,
    kMmtUnknown = 14
};

const char* GetMaterialTypeName(u32 type) {
    switch (type) {
    case kMmtBaseLayer:
        return "MMT_BASELAYER";
    case kMmtBaseLayerWithSimpleSpecular:
        return "MMT_BASELAYER_WITH_SIMPLE_SPECULAR";
    case kMmtChrome:
        return "MMT_CHROME";
    case kMmtEnvLayer:
        return "MMT_ENVLAYER";
    case kMmtDecalLayer:
        return "MMT_DECAL_LAYER";
    case kMmtDecalEnvLayer:
        return "MMT_DECAL_ENVLAYER";
    case kMmtZWrite:
        return "MMT_ZWRITE";
    case kMmtGlass:
        return "MMT_GLASS";
    case kMmtGlassEnvLayer:
        return "MMT_GLASS_ENVLAYER";
    case kMmtGlassDecal:
        return "MMT_GLASS_DECAL";
    case kMmtGlassDecalEnvLayer:
        return "MMT_GLASS_DECAL_ENVLAYER";
    case kMmtDirtLayer:
        return "MMT_DIRT_LAYER";
    case kMmtInvalid:
        return "MMT_INVALID";
    case kMmtUntexturedBaseLayer:
        return "MMT_UNTEXTURED_BASELAYER";
    case kMmtUnknown:
        return "MMT_UNKNOWN";
    }
    return "<unknown>";
}

int CanShareCachedTextureKind(const char* name, s32 kind, s32 cur) { return 1; }

int IsSpecialTextureName(const char* name) { return *name == '*'; }

int HasPathSlash(const char* name) { return strchr(name, '/') != 0; }

const char* GetTextureExtractName(const char* name) {
    if (IsSpecialTextureName(name)) {
        const char* separator = strchr(name, '/');
        if (!separator) {
            GamePanic("texture: bad extraction name %s", name);
        }
        return separator + 1;
    }
    return name;
}

s32 LoadTextureFile(const char* name, s32 key, TTHeader* res, s32 kind) {
    if (strlen(name) >= 16 && !IsSpecialTextureName(name) && !HasPathSlash(name)) {
        GamePanic("texture: \"%s\" is too long (%d >= %d)", name, strlen(name), 16);
    }
    if (strlen(name) >= 32) {
        GamePanic("texture: \"%s\" is really too long (%d >= %d)", name, strlen(name), 32);
    }
    if (*name == 0 && kind == 1) {
        name = "white.tex";
    }
    bool shared = res != 0;
    if (*name == 0 || *name == '.' || *name == '#') {
        return -1;
    }
    int slot = -1;
    int i;
    for (i = 0; i < 512; i++) {
        TexListEntry* t = &gTextureList[i];
        if (t->refs > 0) {
            if (strcasecmp(t->name, GetTextureExtractName(name)) == 0 && t->key == key && !shared) {
                if (!CanShareCachedTextureKind(name, kind, gTextureList[i].kind)) {
                    DebugPrint("texture: disabling caching on %s", name);
                    gTextureList[i].mip0Bytes = 0;
                    gTextureList[i].kind = 14;
                }
                t->refs++;
                return i;
            }
        } else if (slot < 0) {
            slot = i;
        }
    }
    if (slot < 0) {
        GamePanic("Out of textures (%s)", name);
    }
    if (!shared) {
        res = LoadTextureHeader(name, kind);
        if (!res) {
            DebugPrint("texture: missing texture %s", name);
            res = LoadTextureHeader("badtex.tex", 14);
        }
    } else {
        FixupTextureHeader(res, name, 0, kind);
    }
    if (!res) {
        return -1;
    }
    TexListEntry* t = &gTextureList[slot];
    t->shared = shared;
    t->refs = 1;
    t->uses = 0;
    t->key = key;
    if (!IsSpecialTextureName(name)) {
        SafeStrCopy(t->name, name, 32);
        s32 span = shared ? 0 : LoadTextureSpan(name);
        t->mip0Bytes = span;
        if (span < 16000) {
            t->mip0Bytes = 0;
        }
    } else {
        DebugPrint("texture: WARNING: extraction texture %s", name);
        const char* src = GetTextureExtractName(name);
        SafeStrCopy(t->name, src, 32);
        t->mip0Bytes = 0;
    }
    t->mip0 = 0;
    t->mip0Mem = 0;
    t->res = res;
    t->kind = kind;
    t->gx = CreateSceneTexture(res, name, 0, 0, kind);
    gBoundTexture = -2;
    return slot;
}

s32 LoadTextureByName(const char* name, s32 key) { return LoadTextureFile(name, key, 0, 14); }

s32 LoadTextureResourceHeader(const char* name, TTHeader* res) { return LoadTextureFile(name, 0, res, 14); }

s32 LoadTextureKind(const char* name, s32 kind) { return LoadTextureFile(name, 0, 0, kind); }

void gxForgetTexture(s32 id) {
    if (id == -1) {
        return;
    }
    if (id >= 0 && id < 512 && gTextureList[id].refs <= 0) {
        GamePanic("gxForgetTexture: \"%s\" refcount = %d", gTextureList[id].name, gTextureList[id].refs);
    }
    TexListEntry* entry = &gTextureList[id];
    if (entry->shared) {
        DropTextureRef(id);
        return;
    }
    if (--entry->refs == 0 && entry->res) {
        UnloadTextureMip(id);
        ReleaseResource(entry->res);
        entry->res = 0;
        ReleaseTextureResources(entry->gx);
    }
}

void DropTextureRef(s32 id) {
    if (id == -1) {
        return;
    }
    TexListEntry* entry = &gTextureList[id];
    if (--entry->refs == 0 && entry->res) {
        entry->res = 0;
        ReleaseTextureResources(entry->gx);
    }
}

void ClearBoundTexture(void) { gBoundTexture = -2; }

void BindTexture(s32 id) {
    if (id == gBoundTexture) {
        return;
    }
    gBoundTexture = id;
    if (id == -1) {
        BindTexture(gNullTexture);
        return;
    }
    TexListEntry* entry = &gTextureList[id];
    entry->uses++;
    if (entry->mip0) {
        LoadTextureObject(entry->mip0, 0);
    } else {
        LoadTextureObject(entry->gx, 0);
    }
}

void SetGroundLayerTexture(s32 id, int stage) {
    if (id == -1) {
        SetGroundTextureSlot(stage, 0);
    } else {
        SetGroundTextureSlot(stage, gTextureList[id].gx);
    }
}

int IsTextureIdInUse(s32 id) {
    int ok = 0;
    if (id >= 0 && id < 512 && gTextureList[id].refs > 0) {
        ok = 1;
    }
    return ok;
}

const char* GetTextureName(s32 id) {
    if (id == -1) {
        return "TEXTURE_NULL";
    }
    if (IsTextureIdInUse(id)) {
        return gTextureList[id].name;
    }
    return "(INVALID)";
}

void SetTextureName(s32 id, const char* name) {
    if (IsTextureIdInUse(id)) {
        SafeStrCopy(gTextureList[id].name, name, 32);
    }
}

void SetTexturePriorities(s32 id, u8 priority, u8 priority2) {
    if (IsTextureIdInUse(id)) {
        gTextureList[id].res->prio = priority;
        gTextureList[id].res->prio2 = priority2;
    }
}

int HasTextureZHint(s32 id) {
    if (id == -1) {
        return 0;
    }
    u16* z = &gTextureList[id].res->zhint;
    return *z != kBlendNone;
}

int GetTexturePriority(s32 id) {
    if (id == -1) {
        return 5;
    }
    return gTextureList[id].res->prio;
}

int GetTexturePriority2(s32 id) {
    if (id == -1) {
        return 50;
    }
    return gTextureList[id].res->prio2;
}

void TexSummary(void) {
    DebugPrint("gxTextureSummary:");
    for (int i = 0; i < 512; i++) {
        if (gTextureList[i].refs) {
            DebugPrint("%16s : %4d", gTextureList[i].name, gTextureList[i].uses);
        }
    }
}

TexListEntry* AllocTexListEntry(void) {
    int slot = -1;
    for (int i = 1; i < 512; i++) {
        if (gTextureList[i].refs == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        GamePanic("tex: Out of texture slots");
    }
    return &gTextureList[slot];
}

void TexGrab(void) { GamePanic("gxGrabTexture not supported"); }

void TexGrabOpaque(s32 id) {
    if (id == -1) {
        GamePanic("gxGrabOpaqueTexture: grabbing NULL texture");
    }
}

void TexCopy(void) { GamePanic("gxCopyTexture not supported"); }

s32 CreateRenderTargetTexture(u16 w, u16 h, int unused, u32 flags) {
    const char* name = "rtarg";
    int z = kBlendAlpha;
    u8 wrap = 3;
    if (flags & 0x20) {
        wrap = 2;
    }
    if (flags & 0x40) {
        wrap &= ~2;
    }
    int fmt = (flags & 1) ? 3 : 2;
    TexListEntry* entry = AllocTexListEntry();
    memset(entry, 0, sizeof(TexListEntry));
    entry->refs = 1;
    entry->key = 0;
    entry->mip0Bytes = 0;
    entry->mip0 = 0;
    entry->mip0Mem = 0;
    entry->kind = 14;
    strcpy(entry->name, name);
    entry->res = CreateTextureHeader(w, h, 1, fmt, z, wrap);
    entry->gx = CreateSceneTexture(entry->res, "<rt>", 1, 0, entry->kind);
    return entry - gTextureList;
}

s32 gCurrentRenderTexture = -2;

void DestroyTextureEntry(s32 id) {
    TexListEntry* entry = &gTextureList[id];
    ReleaseTextureResources(entry->gx);
    delete entry->res;
    entry->res = 0;
    entry->refs = 0;
}

void BeginRenderTarget(s32 id) { BeginTextureRenderTarget(gTextureList[id].gx); }

void EndRenderTarget(s32 id) { EndTextureRenderTarget(gTextureList[id].gx); }

void SetRenderTexture(s32 id) {
    if (id != -1 && id != -2) {
        SetRenderTargetTexture(gTextureList[id].gx);
        gCurrentRenderTexture = id;
    } else {
        CopyEfbToRenderTarget();
        gCurrentRenderTexture = -2;
    }
}

TTHeader* CreateTextureHeader(u16 w, u16 h, u8 fmt, u8 flags, u16 zhint, u8 wrapT) {
    TTHeader* header = new ("tt tex") TTHeader;
    header->w = w;
    header->h = h;
    header->fmt = fmt;
    header->flags = flags;
    header->zhint = zhint;
    header->wrapS = 0;
    header->prio = 5;
    header->prio2 = 50;
    header->wrapT = wrapT;
    header->mips = 2;
    header->data = 0;
    header->alpha_ref = 0;
    return header;
}

GXTex* LoadTextureMip0(void* res, u32 data, s32 kind) {
    TTHeader* h = (TTHeader*)res;
    FixupTextureHeader(h, "mip0", 0, kind);
    return CreateSceneTexture(h, gMip0Name, 0, data, kind);
}

void ReleaseTexResources(GXTex* gx) { ReleaseTextureResources(gx); }

void LogTextureEvent(const char* name, const char* what) {}

u8 gTextureCacheEnabled = 1;    // mip0 streaming on

s32 GetTextureMaxDimension(s32 id) {
    TTHeader* header = gTextureList[id].res;
    s32 w = header->w;
    s32 height = header->h;
    if (height > w) {
        return height;
    }
    return w;
}

}  // extern "C"

inline TexCache::TexCache(void) {
    mip.mem = 0;
    mip.heap = 0;
    mip.unkC = 0;
    mip.unk10 = 0;
    mip.unk14 = 0;
    mip.size = 0x177000;
    SetMemAlignment(0x80);
    UseMem2ForNextAlloc();
    mip.mem = new ("mip0-memory") u8[0x177000];
    mip.heap = new ("mip0-allocator") SimpleHeap(mip.mem, 0x177000, 0x80);
    mip.heap->strict = 0;
    heapRef = &mip;
    loadPool = new ("mip0-ic[]") MipLoad[2];
    freeLoads = loadPool;
    loads = 0;
    loadPool[0].next = &loadPool[1];
    loadPool[1].next = 0;
    discardPool = new ("og[]") MipDiscard[10];
    freeDiscards = discardPool;
    discards = 0;
    int i;
    for (i = 0; i < 9; i++) {
        discardPool[i].next = &discardPool[i + 1];
    }
    discardPool[i].next = 0;
    memset(&loadedBytes, 0, 8);
    best = 0;
    memset(slots, 0, sizeof(slots));
    s32 n = 0;
    i = 0;
    while (n < 512) {
        slots[i].tex = n++;
        i++;
    }
    frame = 0;
}

extern "C" {

void InitTexCache(void) {
    gTextureCache = new ("texcache") TexCache;
}



void DestroyTextureCache(void) {
    TexCache* cache = gTextureCache;
    if (cache) {
        cache->~TexCache();
        operator delete(cache);
    }
    gTextureCache = 0;
}

// Inline boundary supported by MWCC register allocation: l expansion v54 is inside window 41.5..63.5; five helper-free forms miss (68-71 rows).
// Original helper structure and name unconfirmed.
static inline void CancelMipLoads(TexCache* cache, s32 id, HeapBlock**& cursor) {
    for (MipLoad* load = cache->loads; load; load = load->next) {
        if (load->tex == id) {
            for (MipDiscard* discard = cache->discards; discard; discard = discard->next) {
                if (discard->load == load) {
                    discard->load = 0;
                }
            }
            if (load->wait == -1) {
                load->res->Cancel();
            }
            DeleteAsyncResource(load->res);
            load->res = 0;
            drReleaseTexture(load->gx);
            load->gx = 0;
            SimpleHeap* heap = cache->heapRef->heap;
            cursor = cache->heapRef->heap->ReleaseBlock(load->mem);
            heap->CoalesceFreeBlocks(cursor);
            load->mem = 0;
            MoveMipLoad(&cache->freeLoads, &cache->loads, load);
            break;
        }
    }
}

static inline SimpleHeap* TextureHeap(TexCache* cache) { return cache->heapRef->heap; }

void UnloadTextureMip(s32 id) {
    HeapBlock** cursor;
    TexCache* cache = gTextureCache;
    MipSlot* slot = &cache->slots[id];
    if (slot->state == 2) {
        TexListEntry* entry = &gTextureList[id];
        ReleaseTexResources(entry->mip0);
        entry->mip0 = 0;
        SimpleHeap* heap = TextureHeap(cache);
        cursor = heap->ReleaseBlock(entry->mip0Mem);
        heap->CoalesceFreeBlocks(cursor);
        entry->mip0Mem = 0;
        LogTextureEvent(entry->name, "quick-unload");
    } else if (slot->state == 1) {
        CancelMipLoads(cache, id, cursor);
    }
    slot->state = 0;
}

void MoveMipLoad(MipLoad** to, MipLoad** from, MipLoad* load) {
    UnlinkMipLoadNode(from, load);
    load->next = *to;
    *to = load;
}

void UnlinkMipLoadNode(MipLoad** list, MipLoad* load) {
    int found = 0;
    MipLoad* cursor;
    while ((cursor = *list) != 0) {
        if (cursor == load) {
            *list = load->next;
            load->next = 0;
            found = 1;
            break;
        }
        list = &cursor->next;
    }
    if (!found) {
        GamePanic("tex:unlink_node: can't find node!");
    }
}

void ProcessTextureDiscards(TexCache* cache, s32 frame) {
    MipLoad* load;
    MipDiscard* discard = cache->discards;
    while (discard) {
        if (discard->frame <= frame) {
            LogTextureEvent(discard->name, "DISCARDED");
            ReleaseTexResources(discard->gx);
            discard->gx = 0;
            MoveMipDiscard(&cache->freeDiscards, &cache->discards, discard);
            load = discard->load;
            if (load) {
                if (--load->wait == 0) {
                    load->wait = -1;
                    load->res->Load((u8*)load->mem, gTextureList[load->tex].mip0Bytes, 0);
                    LogTextureEvent(gTextureList[load->tex].name, "LOADING");
                }
                discard->load = 0;
            }
            discard = cache->discards;
        } else {
            discard = discard->next;
        }
    }
}

void MoveMipDiscard(MipDiscard** to, MipDiscard** from, MipDiscard* discard) {
    UnlinkMipDiscardNode(from, discard);
    discard->next = *to;
    *to = discard;
}

void UnlinkMipDiscardNode(MipDiscard** list, MipDiscard* discard) {
    int found = 0;
    MipDiscard* cursor;
    while ((cursor = *list) != 0) {
        if (cursor == discard) {
            *list = discard->next;
            discard->next = 0;
            found = 1;
            break;
        }
        list = &cursor->next;
    }
    if (!found) {
        GamePanic("tex:unlink_node: can't find node!");
    }
}

// Starts loading the best candidate mip0, evicting resident ones that score worse if needed.
// Slot a scores lower than b (so a can be evicted for b).
static inline int Below(MipSlot* a, MipSlot* b) { return a->score < b->score; }

void StartBestMipLoad(TexCache* cache) {
    if (cache->best && cache->freeLoads) {
        MipSlot* slot;
        MipSlot** resident_link;
        for (resident_link = &cache->resident; (slot = *resident_link) != 0; resident_link = &slot->next) {
            if (Below(slot, cache->best)) {
                cache->cut = slot;
                *resident_link = 0;
                break;
            }
        }
        s32 id = cache->best->tex;
        int started = 0;
        MipSlot* victim = cache->resident;
        TexListEntry* t;
        MipLoad* load = cache->freeLoads;
        if (load) {
            if (HasFreeTextureSlot()) {
                t = &gTextureList[id];
                load->wait = 0;
                for (;;) {
                    load->mem = GetTexCacheHeap(cache)->Alloc(t->mip0Bytes);
                    if (load->mem || !victim) {
                        break;
                    }
                    if (!QueueTextureMipDiscard(cache, victim->tex, victim->frame + 2, load)) {
                        break;
                    }
                    victim->state = 0;
                    victim = victim->next;
                    load->wait++;
                }
                if (load->mem) {
                    LoadTextureResource(cache, load, id);
                    if (load->wait == 0) {
                        LoadTextureMipmap(cache, load);
                    }
                    started = 1;
                } else {
                    ForgetMipLoadInDiscards(cache, load);
                    load->wait = 0;
                }
            } else if (victim && gTextureList[victim->tex].mip0Mem) {
                if (QueueTextureMipDiscard(cache, victim->tex, victim->frame + 2, 0)) {
                    victim->state = 0;
                }
            }
        }
        if (started) {
            cache->best->state = 1;
        }
    }
}

void ForgetMipLoadInDiscards(TexCache* cache, MipLoad* load) {
    for (MipDiscard* discard = cache->discards; discard; discard = discard->next) {
        if (discard->load == load) {
            discard->load = 0;
        }
    }
}

void LoadTextureMipmap(TexCache* cache, MipLoad* load) {
    load->wait = -1;
    load->res->Load((u8*)load->mem, gTextureList[load->tex].mip0Bytes, 0);
    LogTextureEvent(gTextureList[load->tex].name, "LOADING");
}

void LoadTextureResource(TexCache* cache, MipLoad* load, s32 id) {
    char buf[32];
    u32 ver;
    load->res = ResourceGetStream(StripExtensionAndAddTm0(buf, 32, gTextureList[id].name), 'TEX ', &ver);
    load->tex = id;
    load->gx = LoadTextureHandle();
    if (!load->res) {
        GamePanic("tex: Can't load %s...how did tm0_bytes get set to nonzero?", buf);
    }
    if (ver != 15) {
        GamePanic("tex: bad tex version on %s (%d != %d)", buf, ver, 15);
    }
    MoveMipLoad(&cache->loads, &cache->freeLoads, load);
}

static inline void DiscardMip(TexCache* cache, s32 id, s32 frame, MipLoad* load, HeapBlock**& cursor, int& ok) {
    ok = 0;
    MipDiscard* discard = cache->freeDiscards;
    if (discard) {
        TexListEntry* entry = &gTextureList[id];
        discard->gx = entry->mip0;
        discard->frame = frame;
        discard->load = load;
        discard->name = entry->name;
        MoveMipDiscard(&cache->discards, &cache->freeDiscards, discard);
        entry->mip0 = 0;
        SimpleHeap* heap = TextureHeap(cache);
        cursor = heap->ReleaseBlock(entry->mip0Mem);
        heap->CoalesceFreeBlocks(cursor);
        entry->mip0Mem = 0;
        ok = 1;
        LogTextureEvent(entry->name, "DISCARDING");
    }
}

static inline int QueueTextureMipDiscard(TexCache* cache, s32 id, s32 frame, MipLoad* load) {
    HeapBlock** cursor;
    int ok;
    DiscardMip(cache, id, frame, load, cursor, ok);
    return ok;
}


void TexCacheInflate(s32 kilobytes) { DebugPrint("texcache: won't inflate cache to %dK", kilobytes); }

void TexZHint(s32 id) {
    DebugPrint("the z hint is %x", gTextureList[id].res->zhint);
    GamePanic("texture.cpp");
}

}  // extern "C"

inline void* SimpleHeap::Alloc(s32 size) {
    s32 mask;
    s32 bestSize;
    HeapBlock** l;
    s32 spacing;
    spacing = align;
    mask = ~spacing;
    s32 n = (size + spacing) & mask;
    void* res;
    HeapBlock* split;
    HeapBlock** best;
    HeapBlock* s;
    s32 rest;
    res = 0;
    best = 0;
    bestSize = 0x7FFFFFFF;
    for (l = &free; *l; l = &(*l)->next) {
        HeapBlock* b = *l;
        if (b->size >= n && bestSize > b->size) {
            best = l;
            bestSize = b->size;
        }
    }
    if (best) {
        HeapBlock* b = *best;
        split = 0;
        HeapBlock* next = b->next;
        rest = b->size - n;
        s32 hdr = mask & (spacing + 0x10);
        if (rest > hdr + 0x20) {
            s = (HeapBlock*)((u8*)b + spacing + (n + 1));
            s->magic = 0xABCFEED0;
            s->next = 0;
            s->size = rest - ((align + 0x10) & ~align);
            s->owner = this;
            b->size = n;
            split = s;
        }
        if (split) {
            split->next = next;
            *best = split;
        } else {
            *best = next;
        }
        b->next = used;
        used = b;
        res = (u8*)b + align + 1;
    }
    if (!res && strict) {
        ReportAllocationFailure(n);
    }
    return res;
}

extern "C" {

SimpleHeap* GetTexCacheHeap(TexCache* cache) { return cache->heapRef->heap; }

void ProcessTextureLoadCompletion(TexCache* cache) {
    for (;;) {
        MipLoad* load;
        s32 done = -2;
        for (load = cache->loads; load; load = load->next) {
            if (load->wait == -1) {
                s32 n;
                TTHeader* header = (TTHeader*)load->res->Poll(&n);
                if (header) {
                    TexListEntry* entry = &gTextureList[load->tex];
                    entry->mip0Mem = load->mem;
                    entry->mip0 = LoadTextureMip0(header, (u32)load->gx, gTextureList[load->tex].kind);
                    load->gx = 0;
                    DeleteAsyncResource(load->res);
                    load->res = 0;
                    load->mem = 0;
                    MoveMipLoad(&cache->freeLoads, &cache->loads, load);
                    LogTextureEvent(entry->name, "LOADED");
                    cache->loadedBytes += entry->mip0Bytes;
                    done = load->tex;
                    break;
                }
            }
        }
        if (done == -2) {
            break;
        }
        cache->slots[done].state = 2;
    }
}

void SetTextureSizeScale(int w, f32 fov) { gTextureSizeScale = 2.0f * fov / w; }

void NoteTextureDrawSize(s32 id, f32 dist, f32 scale) {
    if (id == -1) {
        return;
    }
    TexListEntry* entry = &gTextureList[id];
    if (!gTextureCacheEnabled) {
        return;
    }
    if (!entry->mip0Bytes) {
        return;
    }
    f32 d = 1.0f > dist ? 1.0f : dist;
    f32 v = scale * (gTextureSizeScale * d);
    entry->size = entry->size < v ? entry->size : v;
}

void TouchTexture(s32 id) {
    if (id != -1) {
        NoteTextureDrawSize(id, 1.0f, 0.00001f);
        gTextureList[id].uses = 1000000;
    }
}

void ResetTextureCacheStats(void) {
    static s32 frame;
    for (int i = 0; i < 512; i++) {
        gTextureList[i].size = 1e12f;
        gTextureList[i].uses = 0;
    }
    TexCache* cache = gTextureCache;
    cache->best = 0;
    cache->resident = 0;
    cache->cut = 0;
    if (!(u8)frame++) {
        cache->startTime = GetMilliseconds();
    }
}

f32 gTextureSizeScale;     // size scale

void SetTextureCacheEnabled(u8 on) { gTextureCacheEnabled = on; }

int IsTextureCacheEnabled(void) { return gTextureCacheEnabled; }

int HasFreeMipLoads(void) {
    TexCache* cache = gTextureCache;
    bool full = cache && !cache->freeLoads;
    if (full) {
        return 0;
    }
    return 1;
}

static inline int ScoreLess(const MipSlot* a, const MipSlot* b) { return a->score < b->score; }

static inline void Rank(TexCache* cache, MipSlot* slot, f32 score) {
    if (slot->state == 0 && score < 0.75f && (!cache->best || ScoreLess(slot, cache->best))) {
        cache->best = slot;
    }
    if (slot->state == 2) {
        MipSlot* resident_slot;
        MipSlot** resident_link = &cache->resident;
        while ((resident_slot = *resident_link) != 0) {
            if (ScoreLess(resident_slot, slot)) {
                break;
            }
            resident_link = &resident_slot->next;
        }
        slot->next = resident_slot;
        *resident_link = slot;
    }
}

static inline void RankVisibleTexture(int i) {
    TexListEntry* entry = &gTextureList[i];
    int stream = entry->mip0Bytes != 0;
    if (entry->refs > 0 && stream) {
        if (entry->uses > 0) {
            f32 dim = (f32)(GetTextureMaxDimension(i) * 2);
            TexCache* cache = gTextureCache;
            MipSlot* slot = &cache->slots[i];
            f32 score = dim * entry->size - 1.0f;
            slot->score = score;
            if (slot->state == 2) {
                slot->frame = cache->frame;
            }
            Rank(cache, slot, score);
        } else {
            TexCache* cache = gTextureCache;
            MipSlot* slot = &cache->slots[i];
            f32 score = 4.0f;
            slot->score = score;
            Rank(cache, slot, score);
        }
    }
}

// Inline boundary supported by MWCC register allocation: s expansion v68 is inside window 66.5..121.5; five helper-free forms miss (52-59 rows).
// Original helper structure and name unconfirmed.
static inline void DiscardOneResident(TexCache* cache, HeapBlock**& cursor, int& ok) {
    for (MipSlot* slot = cache->resident; slot; slot = slot->next) {
        if (slot->state == 2) {
            DiscardMip(cache, slot->tex, slot->frame + 2, 0, cursor, ok);
            if (ok) {
                slot->state = 0;
            }
            break;
        }
    }
}

void UpdateTextureCache(void) {
    for (int i = 0; i < 512; i++) {
        RankVisibleTexture(i);
    }
    if (!gTextureCacheEnabled) {
        TexCache* cache = gTextureCache;
        HeapBlock** cursor;
        int ok;
        DiscardOneResident(cache, cursor, ok);
    }
    TexCache* cache = gTextureCache;
    ProcessTextureLoadCompletion(cache);
    StartBestMipLoad(cache);
    ProcessTextureDiscards(cache, cache->frame);
    cache->frame++;
    gBoundTexture = -2;
}

}  // extern "C"
