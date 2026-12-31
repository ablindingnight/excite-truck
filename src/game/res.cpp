// Resource sets ("res:" in its messages): .res archives of named, typed,
// CRC-checked resources with a table of contents (stored in the set, or in the tocres.res library),
// loaded synchronously or through a background queue, plus double-buffered streaming of single
// resources. Little-endian headers are byte-swapped on load.
// QueueResourceSet loads in the background (AsyncSetQueue task), WaitForResourceSet blocks,
// ReleaseResourceSet frees. Talks to: file, strmfile, crc, bg, kernel; used by every loader.
#include "game/bg.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include <stddef.h>
#include "game/sysupdate.h"
#include "game/file.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/res.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/bgobject.h"
#include "game/pool.h"
#include "game/byteswap.h"
#include "game/strcopy.h"
#include "game/strcat.h"
#include "game/vmem.h"
#include "game/strmfile.h"

u32 ComputeCrc32(const void* data, s32 len);   // crc
extern "C" {
char* strlwr(char* s);
                      // MemFree
}



struct ResEntry;

#include "game/asyncresset.h"
#include "game/asyncres.h"









class ResourceSet;

u8 gResourcesInitialized;
u8 gResourceReadFailed;           // a read failed
class TocLib* gTocLibrary;
ResourceSet* gLoadedResourceSets;  // loaded sets
const char* gResourcePathPrefix = "\\";

void CheckResourceData(void* p, const char* what);
void NoteResourceReadError(void);
void FixResourceEntryHeader(ResEntry* entry);
void SwapResSetHeader(ResSetHeader* h);
int ValidateResourceToc(ResourceSet* set, u8* base, s32 size);
int FindResSector(const char* name);
void RemoveResourceSetFromList(ResourceSet** list, ResourceSet* set);
ResourceSet* FindResourceByName(ResourceSet* list, const char* name);
void CheckPendingResourceGet(const char* name);

/* The header swap uses a byte-swap loop, unlike Swap4. */
// Turns a four-character type code into a printable string (for messages).
static inline void FourCC(char* text, u32 type) {
    *(u32*)text = type;
    SwapWord(text);
    text[4] = 0;
}


inline ResToc* GetToc(const char* name);


class TocLib {
public:
    // Loads tocres.res during startup so its tables of contents are available before the asynchronous queue starts.
    TocLib(void) { LoadResourceSetNow("tocres.res"); }
    // Would drop the tocres.res reference on shutdown. The shipped front end never returns to this cleanup.
    ~TocLib(void) { ResourceSetForget("tocres.res"); }
    // Reads one table of contents again if its file has changed.
    void ReloadFile(const char* name) {
        int fd;
        ResTocHeader th;
        fd = LoadFileWithName(name);
        if (fd != -1) {
            FileSeekToPosition(fd, 0x14);
            ReadFileBuffer(fd, &th, 0x14);
            if (th.version == 0) {
                ResToc* toc = GetToc(name);
                if (toc) {
                    if (th.createTime != toc->createTime) {
                        if (toc->count == th.count) {
                            DebugPrint("res(%s): reloading TOC! ", name);
                            toc->createTime = th.createTime;
                            toc->loadSize = th.loadSize;
                            ReadFileBuffer(fd, toc->entries, th.count * sizeof(ResEntry));
                        } else {
                            DebugPrint("res(%s): Can't reload TOC, res_count mismatch! (new %d old %d)",
                                        name, th.count, toc->count);
                        }
                    }
                    ReleaseResource(toc);
                } else {
                    DebugPrint("reload: no eth for %s", name);
                }
            } else {
                DebugPrint("reload: not a set, afaict %s", name);
            }
            FileClose(&fd);
        } else {
            DebugPrint("reload: failed even to open %s", name);
        }
    }
    void Reload(void);
};

// Loads a set's external table of contents (setname.toc, type 'ETOC') from the library and fixes its byte order.
inline ResToc* GetToc(const char* name) {
    u32 i;
    char buf[0x80];
    bool swap;
    u32 info;
    ResToc* toc;
    SafeStrCopy(buf, name, 0x80);
    if (*strrchr(buf, '.')) {
        char* dot = strrchr(buf, '.');
        *dot = 0;
    }
    StrNCat(buf, ".toc", 0x80);
    strlwr(buf);
    toc = (ResToc*)ResourceGet(buf, 'ETOC', &info, 0, 0, &swap);
    if (toc && swap) {
        SwapWord(&toc->version);
        SwapWord(&toc->size);
        SwapWord(&toc->createTime);
        SwapWord(&toc->count);
        SwapWord(&toc->loadSize);
        if (toc->version != 0 || toc->size != 0x14) {
            GamePanic("res: Bad external toc version/size (%d != %d || %d != %d)", toc->version, 0,
                        toc->size, 0x14);
        }
        for (i = 0; i < toc->count; i++) {
            FixResourceEntryHeader(&toc->entries[i]);
        }
    }
    return toc;
}

// Rereads the table of contents of every *.res, *.trk and *.car file.
inline void TocLib::Reload(void) {
    const char* patterns[] = {"*.res", "*.trk", "*.car"};
    u32 k;
    for (k = 0; k < sizeof(patterns) / sizeof(patterns[0]); k++) {
        char name[0x80];
        u32 h = FindFirstFile(patterns[k], name, sizeof(name));
        if (h != -1) {
            do {
                *strrchr(name, '.') = 0;
                StrNCat(name, ".toc", sizeof(name));
                ReloadFile(name);
            } while (FileFindNext(h, name, sizeof(name)));
            FileFindClose(h);
        }
    }
}

// Starts the asynchronous loader's embedded resource set unloaded so it can be destroyed safely before its first open.
inline ResourceSet::ResourceSet(void) { loaded = 0; }

// Clears loaded before calling Init with the set name, path, header and file. Init marks the set loaded.
inline ResourceSet::ResourceSet(const char* set_name, const char* set_path, ResSetHeader* header, int file) {
    loaded = 0;
    Init(set_name, set_path, header, file);
}

// Copies the name and path, copies or clears the header and marks the set loaded with one reference.
// fd holds the file's starting sector in the stream table, or -1 on lookup failure. AsyncResource::Load adds
// the sector offset to this base for nonresident entries.
inline void ResourceSet::Init(const char* set_name, const char* set_path, ResSetHeader* header, int file) {
    SafeStrCopy(name, set_name, sizeof(name));
    SafeStrCopy(path, set_path, sizeof(path));
    next = 0;
    entries = 0;
    if (header != 0) {
        hdr = *header;
    } else {
        memset(&hdr, 0, sizeof(hdr));
    }
    refs = 1;
    mem = 0;
    fd = file;
    loaded = 1;
    toc = 0;
    pending = 0;
}

// Frees a set's memory and releases its table of contents. A resource still extracted at this point is an error.
inline void ResourceSet::Unload(void) {
    int i;
    for (i = 0; i < hdr.resCount; i++) {
        if (entries[i].flags & 4) {
            GamePanic("res: extracted resource memory not freed until set unload. (%s)", &entries[i]);
        }
        entries[i].flags &= ~0xF;
    }
    if (toc) {
        ReleaseResource(toc);
    }
    if (mem) {
        MemFreeType2(mem);
    }
    loaded = 0;
}

// Unloads the set if it is loaded.
inline ResourceSet::~ResourceSet(void) {
    if (loaded) {
        Unload();
    }
}

// Returns the entry's byte offset within the set file, including the header's data base offset.
inline s32 AsyncResource::Start(void) const { return entry->offset + set->hdr.baseOffset; }

s32 gAsyncResourcePoolUsers;  // AsyncResource count
Pool* gAsyncResourcePool;

// Byte-swaps one table entry (the file stores them the other way round) and clears its runtime counters and flags.
void FixResourceEntryHeader(ResEntry* entry) {
    SwapWord(&entry->type);
    SwapWord(&entry->info);
    SwapWord(&entry->size);
    SwapWord(&entry->offset);
    SwapWord(&entry->crc);
    entry->refs = 0;
    entry->flags = 0;
    entry->info &= 0xFFFF;
}

// Empty data inspection hook. The resource loader performs its checksum comparisons separately.
void CheckResourceData(void* p, const char* what) {}

// Points the entry at its data inside the loaded set and checks its CRC. On success it is marked resident (flag 8).
int ResourceSet::ValidateChecksum(int idx, ResEntry* entry, u8* base) {
    int ok;
    entry->data = (ResData*)(base + entry->offset - offsetof(ResData, body));
    CheckResourceData(entry->data->body, "toc fixup");
    ok = (entry->crc - ComputeCrc32(entry->data->body, entry->size)) == 0;
    if (ok) {
        if (entry->flags & 8) {
            DebugPrint("*************************************");
            DebugPrint("** DID YOU KNOW? Only non-resident **");
            DebugPrint("**   resources may be extracted!   **");
            DebugPrint("*************************************");
            GamePanic("%s[%d]/%s was already resident!", this, idx, entry);
        }
        entry->flags |= 8;
    } else {
        DebugPrint("res: crc failure on %s[%d]/%s", this, idx, entry);
    }
    return ok;
}

// AsyncResource objects come from a shared pool, created with the first one and freed with the last.
void* AsyncResource::operator new(size_t size, const char* name) {
    void* p;
    if (gAsyncResourcePoolUsers == 0) {
        gAsyncResourcePool = new ("AsyncResource::pool") Pool("AsyncResource::pool", 32, sizeof(AsyncResource));
    }
    p = gAsyncResourcePool->Alloc();
    if (p) {
        gAsyncResourcePoolUsers++;
    }
    return p;
}

// Gives the block back to the pool; the pool is deleted along with the last one.
void AsyncResource::operator delete(void* p) {
    gAsyncResourcePool->Free(p);
    if (--gAsyncResourcePoolUsers == 0) {
        delete gAsyncResourcePool;
        gAsyncResourcePool = 0;
    }
}

// Allocates and returns one async resource slot to the pool, keeping the pool's user count incremented on success.
void CreateResourcePool(void) {
    void* p = AsyncResource::operator new(sizeof(AsyncResource), "baz");  // creates the pool first
    gAsyncResourcePool->Free(p);
}

// Resets the user count and deletes the pool.
void FreeAsyncResourcePool(void) {
    gAsyncResourcePoolUsers = 0;
    delete gAsyncResourcePool;
    gAsyncResourcePool = 0;
}

// Checks the set header: cookie 'RST0', version 8, header size 0x34, and the file size when it is known.
int ValidateResourceSetHeader(ResSetHeader* h, const char* name, u32 fileSize) {
    u32 magic;
    ComputeCrc32(h, 0x30);
    magic = h->magic;
    if (magic != 'RST0') {
        char s[5];
        FourCC(s, 'RST0');
        DebugPrint("res: bad set header on %s: bad cookie '0x%x' != '0x%x'", name, magic, s);
    } else if (h->version != 8) {
        DebugPrint("res: bad set header on %s: bad version '%d' != '%d'", name, h->version, 8);
    } else if (h->headerSize != 0x34) {
        DebugPrint("res: bad set header on %s: bad header size '%d' != '%d'", name, h->headerSize, 0x34);
    } else if (h->fileSize != fileSize && fileSize != 0) {
        DebugPrint("res: bad set header on %s: bad file size '%d' != '%d'", name, h->fileSize, fileSize);
    } else {
        return 1;
    }
    return 0;
}

// Records that a read failed (the callers retry up to ten times), and waits 50 ms.
void NoteResourceReadError(void) {
    gResourceReadFailed = 1;
    BusyWaitMilliseconds(50);
}

// Byte-swaps every field of the header.
void SwapResSetHeader(ResSetHeader* h) {
    SwapWordLocal(&h->magic);
    SwapWordLocal(&h->headerSize);
    SwapWordLocal(&h->version);
    SwapWordLocal(&h->flags);
    SwapWordLocal(&h->fileSize);
    SwapWordLocal(&h->createTime);
    SwapWordLocal(&h->baseOffset);
    SwapWordLocal(&h->unk1C);
    SwapWordLocal(&h->resCount);
    SwapWordLocal(&h->loadSize);
    SwapWordLocal(&h->unk28);
    SwapWordLocal(&h->tocCrc);
    SwapWordLocal(&h->headerCrc);
}

// For a set with its own table of contents: checks the table's CRC, then each entry that lies within the loaded
// size.
int ResourceSet::Validate(s32 size) {
    ResEntry* e = entries;
    s32 count = hdr.resCount;
    u8* base = (u8*)e;
    u32 crc = hdr.tocCrc;
    int ok = crc == ComputeCrc32(e, count * sizeof(ResEntry));
    if (ok) {
        int i;
        for (i = 0; i < count; e++, i++) {
            FixResourceEntryHeader(e);
            if (e->offset + e->size <= size && !ValidateChecksum(i, e, base)) {
                ok = 0;
                break;
            }
        }
    } else {
        DebugPrint("res: Bad TOC crc on %s", name);
    }
    return ok;
}

// Reads the header from the file, byte-swaps it and checks it; returns whether that all worked.
int LoadResourceHeader(int fd, ResSetHeader* header, const char* name, u32 fileSize) {
    int ok = 0;
    if (FileReadExact(fd, header, sizeof(ResSetHeader))) {
        SwapResSetHeader(header);
        ok = ValidateResourceSetHeader(header, name, fileSize);
    }
    return ok;
}

// Opens the file and reads its header; closes it again and returns -1 when the header is not good.
int OpenResourceSetFile(const char* path, ResSetHeader* h) {
    int fd = LoadFileWithName(path);
    if (fd != -1 && !LoadResourceHeader(fd, h, path, GetFileSize(fd))) {
        FileClose(&fd);
        fd = -1;
    }
    return fd;
}

// Start sector (and size) of a file on the disc image, or -1.
int FindResourceSector(const char* name, s32* sizeOut) {
    char path[0x104];
    s32 sector = -1;
    s32 size;
    int h;
    CopyStringWithLimit(path, name, sizeof(path));
    h = LoadStreamFile(path);
    if (h != -1) {
        GetStreamFileOffsetAndSize(h, &sector, &size);
        if (sizeOut) {
            *sizeOut = size;
        }
    }
    return sector;
}

// Looks up the set file's starting stream sector without requesting its size, returning -1 on failure.
int FindResSector(const char* name) { return FindResourceSector(name, 0); }

// For a set whose table of contents is kept in the tocres.res library: finds that table, checks that it matches the
// set header (creation time, resource count, load size), and checks each entry that lies within the loaded size.
int ValidateResourceToc(ResourceSet* set, u8* base, s32 size) {
    int ok;
    ResEntry* entries;
    ResEntry* e;
    u32 i;
    if (!gTocLibrary) {
        GamePanic("res(%s): TOC library unavailable, can't load.", set);
    }
    ResToc* const toc = GetToc(set->name);
    if (!toc) {
        GamePanic("res(%s): Library has no TOC for set.", set);
    }
    if (set->hdr.createTime != toc->createTime) {
        GamePanic("res(%s): TOC mismatch (create_time) (%d != %d)", set, set->hdr.createTime, toc->createTime);
    }
    if (set->hdr.resCount != toc->count) {
        GamePanic("res(%s): TOC mismatch (res_count) (%d != %d)", set, set->hdr.resCount, toc->count);
    }
    if (set->hdr.loadSize != toc->loadSize) {
        GamePanic("res(%s): TOC mismatch (load_size) (%d != %d)", set, set->hdr.loadSize, toc->loadSize);
    }
    entries = toc->entries;
    e = entries;
    ok = 1;
    for (i = 0; i < toc->count; e++, i++) {
        if (e->offset + e->size <= size && !set->ValidateChecksum(i, e, base)) {
            ok = 0;
            break;
        }
    }
    set->entries = entries;
    set->toc = toc;
    return ok;
}

// Loads a whole set: reads the header, reads the body into aligned memory, and validates it. A set with header flag 1
// takes its table of contents from the library, otherwise the table sits at the start of the body.
// A failed check frees the set and gives back 0.
ResourceSet* LoadResourceSet(const char* path, const char* name) {
    ResSetHeader hdr;
    ResourceSet* set = 0;
    int fd = OpenResourceSetFile(path, &hdr);
    if (fd != -1) {
        s32 size;
        void* mem;
        int ok;
        set = new ("res:ResourceSetNode") ResourceSet(name, path, &hdr, FindResSector(path));
        size = hdr.loadSize;
        UseMem2ForNextAlloc();
        SetMemAlignment(0x80);
        mem = MemAllocPhys(name, size);
        FileSeekToPosition(fd, set->hdr.baseOffset);
        ReadFileBuffer(fd, mem, size);
        set->mem = mem;
        if (hdr.flags & 1) {
            set->entries = 0;
            ok = ValidateResourceToc(set, (u8*)mem, size);
        } else {
            set->entries = (ResEntry*)set->mem;
            ok = set->Validate(size);
        }
        if (!ok) {
            NoteResourceReadError();
            delete set;
            set = 0;
        }
        FileClose(&fd);
    }
    return set;
}

// Stripped from ET; only their strings remain.
static void ResCacheSets(void) {
    DebugPrint("tracks,tracks2,");
    DebugPrint("car,car2,");
    DebugPrint("uicar.res");
}

// Unused cache report retained for its format string. DebugPrint would produce no output here.
static void ResCacheReport(const char* name, s32 bytes, s32 ms, f32 kps) {
    DebugPrint("rescache: %s: copied %d bytes in %d ms (%.1f K/s)", name, bytes, ms, kps);
}

static char sTrackExtension[] = ".trk";

// For try 0 the path prefix plus the name; NULL for any other try.
char* FormatResourcePath(char* buf, const char* name, int i) {
    char* path = 0;
    if (i == 0) {
        sprintf(buf, "%s%s", gResourcePathPrefix, name);
        path = buf;
    }
    return path;
}

// Builds the prefixed resource path for index zero and returns null for every later search index.
char* MakeResPath(const char* name, char* buf, int i) { return FormatResourcePath(buf, name, i); }

// Empty failure hook. It starts no file read when opening or validating a resource set fails.
void LoadAsyncResourceFile(const char* path) {}

// Empty notification just before a successfully loaded resource set joins the loaded list.
void OnResSetOpened(ResourceSet* set) {}

// Tries each candidate path for the set in turn until one loads.
ResourceSet* LoadResourceSetByName(const char* name) {
    char buf[0x40];
    ResourceSet* set = 0;
    int i;
    char* path;
    DebugPrint("res: loading %s", name);
    for (i = 0;; i++) {
        path = MakeResPath(name, buf, i);
        if (!path) {
            break;
        }
        set = LoadResourceSet(path, name);
        if (set) {
            OnResSetOpened(set);
            break;
        }
        LoadAsyncResourceFile(path);
    }
    return set;
}

// Splits "set/resource" at the last slash; a plain name has an empty set name.
void ExtractResourcePath(char* setName, int setLen, char* resName, int resLen, const char* src) {
    char* p;
    SafeStrCopy(setName, src, setLen);
    p = strrchr(setName, '/');
    if (p) {
        *p = 0;
        SafeStrCopy(resName, p + 1, resLen);
    } else {
        *setName = 0;
        SafeStrCopy(resName, src, resLen);
    }
}

// A leading '*' marks a name that should be found even when it is not yet resident; the star is stripped off.
const char* ParseStarPrefix(const char* name, bool* star) {
    *star = *name == '*';
    if (*name == '*') {
        name++;
    }
    return name;
}

// Whether a has flag 0x20 and b has flag 0x10.
int IsResEntryOverride(ResEntry* a, ResEntry* b) {
    if ((a->flags & 0x20) && (b->flags & 0x10)) {
        return 1;
    }
    return 0;
}

// Finds a resource by "set/name" (or plain name) in the loaded sets. Without flag 1 or a star, the entry must already
// be resident. A set that is still loading in the background is an error unless flag 2 (quiet) is given.
// Returns the set and stores the entry's index in idx.
ResourceSet* FindResourceEntry(const char* name, int* idx, int flags) {
    bool star;
    char resName[0x100];
    char setName[0x100];
    int any = flags & 1;
    int quiet = (flags >> 1) & 1;
    ResourceSet* found;
    ResourceSet* set;
    name = ParseStarPrefix(name, &star);
    ExtractResourcePath(setName, sizeof(setName), resName, sizeof(resName), name);
    if (star && !setName[0]) {
        DebugPrint("res: *%s is a meaningless resource name.", name);
    }
    *idx = -1;
    found = 0;
    for (set = gLoadedResourceSets; set; set = set->next) {
        if (!setName[0] || !strcasecmp(set->name, setName)) {
            int i;
            for (i = 0; i < set->hdr.resCount; i++) {
                if (!strcasecmp(set->entries[i].name, resName)) {
                    if (*idx != -1) {
                        IsResEntryOverride(&found->entries[*idx], &set->entries[i]);
                    } else {
                        found = set;
                        *idx = i;
                    }
                }
            }
        }
    }
    if (found && found->pending && !quiet) {
        GamePanic("res(%s/%s): Get-Before-Wait failure! Resource set still in flight.",
                    found ? found->name : "?", name);
    }
    if (!any && found && !star && !(found->entries[*idx].flags & 8)) {
        found = 0;
    }
    if (!found && !quiet) {
        CheckPendingResourceGet(name);
    }
    return found;
}

// Extracts one non-resident resource: reads it from the set file into its own aligned memory and checks its CRC.
// Returns 1 when it is resident afterwards.
int LoadResourceFile(ResourceSet* set, int idx) {
    ResEntry* e = &set->entries[idx];
    if (!(e->flags & 8)) {
        s32 size = e->size + 0x80;
        u8* mem;
        UseMem2ForNextAlloc();
        SetMemAlignment(0x80);  // next allocation on a 128-byte boundary
        mem = (u8*)MemAllocPhys(e->name, size);
        if (mem) {
            u32 start = GetMilliseconds();
            int fd = LoadFileWithName(set->path);
            if (fd != -1) {
                ResData* d = (ResData*)(mem + 0x80 - offsetof(ResData, body));
                d->entry = e;
                d->magic = 'MGI!';
                FileSeekToPosition(fd, e->offset + set->hdr.baseOffset);
                ReadFileBuffer(fd, d->body, e->size);
                if (e->crc == ComputeCrc32(d->body, e->size)) {
                    e->flags |= 0xC;
                    e->data = d;
                    e->mem = mem;
                    CheckResourceData(d->body, "extracted res");
                    DebugPrint("EXTRACTION: LOADED %s/%s %d msec", set, e, GetMilliseconds() - start);
                } else {
                    DebugPrint("res: crc failure on extraction: %s", e);
                    NoteResourceReadError();
                }
                FileClose(&fd);
            }
            if (!(e->flags & 8)) {
                MemFreeType2(mem);
            }
        }
    }
    return (e->flags >> 3) & 1;
}

// Gets a resource's data, extracting it first if needed, and counts a reference. The resource must have the expected
// type. first is set when this is its first reference; got on the first fetch since the set was loaded or the
// extracted memory was last freed.
void* LoadResourceData(const char* name, u32 type, u32* info, s32* sizeOut, bool* first, bool* got) {
    int idx;
    void* data = 0;
    ResourceSet* set = FindResourceEntry(name, &idx, 0);
    if (set) {
        if (LoadResourceFile(set, idx)) {
            ResEntry* e = &set->entries[idx];
            if (type == e->type) {
                e->flags |= 2;
                if (got) {
                    u32 was = e->flags & 1;
                    e->flags |= 1;
                    *got = was == 0;
                }
                if (sizeOut) {
                    *sizeOut = e->size;
                }
                if (first) {
                    *first = e->refs == 0;
                }
                if (e->refs++ == 0) {
                    e->data->magic = 'MGI!';
                    e->data->entry = e;
                }
                *info = e->info;
                data = e->data->body;
                CheckResourceData(data, "ResourceGet");
            } else {
                char want[5];
                char have[5];
                FourCC(want, type);
                FourCC(have, e->type);
                DebugPrint("res: ResourceGet(\"%s\"): Expected type '%s', got type '%s'", name, want, have);
            }
        } else {
            DebugPrint("res: Can't make %s resident.", name);
        }
    }
    return data;
}

// Before a set is unloaded, reports resources still in use and, for track sets, resources never referenced.
void ResourceSet::ValidateReferences(void) {
    int i;
    for (i = 0; i < hdr.resCount; i++) {
        ResEntry* e = &entries[i];
        if (e->refs > 0) {
            DebugPrint("ResourceSetUnload(\"%s\"): \"%s\" still used by %d", name, e, e->refs);
        }
    }
    if (strstr(name, sTrackExtension) && strcasecmp(name, "uitrack.trk")) {
        for (i = 0; i < hdr.resCount; i++) {
            ResEntry* e = &entries[i];
            if ((e->flags & 0xA) == 8) {
                DebugPrint("res: %s: never referenced %s", name, e);
            }
        }
    }
}

// Always permits the unload routine to proceed to reference checks, list removal and deletion.
int ResourceSet::CanUnload(void) { return 1; }

// Checks the set's references, takes it out of the list and, if there is a set, unloads it when loaded and deletes it
// (ResourceSet::CanUnload always says yes).
void UnloadResourceSet(ResourceSet** list, ResourceSet* set) {
    if (set->CanUnload()) {
        set->ValidateReferences();
        RemoveResourceSetFromList(list, set);
        delete set;
    }
}

// Unlinks the set from the list.
void RemoveResourceSetFromList(ResourceSet** list, ResourceSet* set) {
    ResourceSet* s;
    while ((s = *list) != 0) {
        if (s == set) {
            *list = set->next;
            return;
        }
        list = &s->next;
    }
}

// Drops one reference. At zero the callback runs and an extracted resource's memory is freed.
// Returns 1 when no references remain.
int DecrementResourceReference(void* data, void (*cb)(void*, void*), void* arg) {
    ResEntry* e = ((ResData*)((u8*)data - offsetof(ResData, body)))->entry;
    if (!e) {
        return 0;
    }
    if (e->refs) {
        e->refs--;
    } else {
        DebugPrint("Someone tried to forget \"%s\" too many times!", e);
    }
    if (e->refs == 0) {
        if (cb) {
            cb(data, arg);
        }
        if (e->flags & 4) {
            MemFreeType2(e->mem);
            e->flags &= ~0xC;
            e->mem = 0;
            e->data = 0;
            e->flags &= ~1;
        }
    }
    return e->refs == 0;
}

// The first set in the list with that name (ignoring case); NULL if none.
ResourceSet* FindResourceByName(ResourceSet* list, const char* name) {
    ResourceSet* s = list;
    while (s) {
        if (!strcasecmp(name, s->name)) {
            break;
        }
        s = s->next;
    }
    return s;
}

// Finds a loaded set by name and counts a reference, or loads it (retrying up to 10 times after a bad read)
// and adds it to the list. Quits the game if it cannot be loaded.
ResourceSet* get_resource_set(const char* name, ResourceSet** list) {
    ResourceSet* set = FindResourceByName(*list, name);
    if (!set) {
        int tries;
        for (tries = 0; tries < 10; tries++) {
            gResourceReadFailed = 0;
            set = LoadResourceSetByName(name);
            if (set) {
                set->next = *list;
                *list = set;
            } else if (gResourceReadFailed) {
                DebugPrint("get_resource_set(%s): BAD READ, retrying", name);
                KeepSystemAlive();
            }
            if (!gResourceReadFailed || set) {
                break;
            }
        }
        if (!set) {
            DebugPrint("Can't load resource set \"%s\"", name);
            ExitWithCallbacks(2);
        }
    } else {
        set->refs++;
    }
    return set;
}

void CreateResourcePool(void);
void CreateAsyncSetQueue(void);

// Starts the resource system: the async resource pool, the table of contents library and the background set queue.
int InitializeTocLib(void) {
    CreateResourcePool();
    gResourcesInitialized = 1;
    gTocLibrary = new ("toclib") TocLib;
    CreateAsyncSetQueue();
    return 1;
}


// Queues a set and waits for it to finish.
void LoadResourceSetNow(const char* name) {
    QueueResourceSet(name);
    WaitForResourceSet(name);
}

// Waits for a named resource set and drops one reference if found, triggering removal when the count reaches zero.
void ResourceSetForget(const char* name) { ReleaseResourceSet(name); }


// Reloads the table of contents library, if there is one.
void ReloadTocLibrary(void) {
    if (gTocLibrary) {
        gTocLibrary->Reload();
    }
}

// Tests a matching entry. A star bypasses the resident bit check, but a pending set can still trigger GamePanic.
int ResourceExists(const char* name) {
    int idx;
    return FindResourceEntry(name, &idx, 0) != 0;
}

// Public get: LoadResourceData with up to 10 retries after a bad read. Give the data back with ReleaseResource.
void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got) {
    void* data;
    int tries;
    for (tries = 0; tries < 10; tries++) {
        gResourceReadFailed = 0;
        data = LoadResourceData(name, type, info, size, first, got);
        if (!gResourceReadFailed || data) {
            break;
        }
        DebugPrint("ResourceGet(%s): BAD READ, retrying", name);
        KeepSystemAlive();
    }
    return data;
}

// Calls cb for each resident resource in the named set (or in every set when setName is 0), stopping when it returns 0.
void ForEachResourceInSet(int (*cb)(ResEntry*, u32, ResourceSet*, void*), void* arg, const char* setName) {
    ResourceSet* set;
    for (set = gLoadedResourceSets; set; set = set->next) {
        if (!setName || !strcasecmp(set->name, setName)) {
            int i;
            for (i = 0; i < set->hdr.resCount; i++) {
                ResEntry* e = &set->entries[i];
                if ((e->flags & 8) && !cb(e, e->type, set, arg)) {
                    return;
                }
            }
        }
    }
}

// Releases a resource without a callback and reports whether an entry exists with zero references afterward.
int ReleaseResource(void* res) { return DecrementResourceReference(res, 0, 0); }

// Drops a reference, calls the optional callback at zero and returns false for a missing entry or nonzero count.
int ReleaseResourceWithCallback(void* p, void (*cb)(void*, void*), void* arg) {
    return DecrementResourceReference(p, cb, arg);
}

void DeleteAsyncSetQueue(void);

// Shuts the resource system down; any set still loaded is an error.
void ResourceEnd(void) {
    ResourceSet* s;
    DeleteAsyncSetQueue();
    FreeAsyncResourcePool();
    delete gTocLibrary;
    gTocLibrary = 0;
    gResourcesInitialized = 0;
    if ((s = gLoadedResourceSets) != 0) {
        for (; s; s = s->next) {
            DebugPrint("res: set never unloaded: %s with %d refs", s, s->refs);
        }
        GamePanic("ResourceEnd: sets remain loaded.");
    }
}

// The name of the entry that the resource data belongs to; "res:unknown" for NULL or data without the resource magic.
const char* GetResourceName(void* data) {
    const char* name = "res:unknown";
    if (data) {
        ResData* res = (ResData*)((u8*)data - offsetof(ResData, body));
        if (res->magic == 'MGI!') {
            name = res->entry->name;
        }
    }
    return name;
}

// Looks up a resource for streaming instead of loading it whole.
AsyncResource* ResourceGetStream(const char* name, u32 type, u32* info) {
    int idx;
    AsyncResource* r = 0;
    ResourceSet* set = FindResourceEntry(name, &idx, 1);
    if (set) {
        ResEntry* e = &set->entries[idx];
        if (e->type == type) {
            *info = e->info;
            r = new ("AsyncResource") AsyncResource;
            r->entry = e;
            r->set = set;
        } else {
            char want[5];
            char have[5];
            FourCC(want, type);
            FourCC(have, e->type);
            DebugPrint("ResourceGetStream: type mismatch (%s != %s)", want, have);
        }
    }
    return r;
}

// Bytes to read to cover the resource, counted in 2048-byte sectors.
s32 AsyncResource::Span(void) {
    s32 start = entry->offset + set->hdr.baseOffset;
    return ((start + entry->size + 0x7FF) & ~0x7FF) - (start & ~0x7FF);
}

// Starts reading n bytes at offset offs of the resource into dst (read by sector). A resident resource is copied
// instead.
void AsyncResource::Load(u8* dst, s32 n, s32 offs) {
    if (!(entry->flags & 8)) {
        s32 pos = offs + Start();
        handle = ReadStreamSector(set->fd + pos / 0x800, dst, n);
        buf = dst + (pos & 0x7FF);
        size = n;
    } else {
        DebugPrint("ResourceStreamLoad(%s): resource already resident", entry);
        memcpy(dst, entry->data->body, entry->size);
        buf = dst;
        handle = -1;
        size = n;
    }
}

// Returns the data once the read is done and its CRC matches (a partial read skips the check), else 0.
u8* AsyncResource::Poll(s32* sizeOut) {
    ResEntry* e;
    u8* data = 0;
    if (handle != -1 && IsStreamReadDone(handle)) {
        CloseStreamFile(handle);
        handle = -1;
    }
    if (handle == -1 && buf) {
        e = entry;
        if (size < e->size || ComputeCrc32(buf, e->size) == e->crc) {
            data = buf;
            if (sizeOut) {
                *sizeOut = e->size;
            }
        } else {
            DebugPrint("AsyncResource: Bad crc on %s", e);
            Load(buf - ((entry->offset + set->hdr.baseOffset) & 0x7FF), size, 0);
        }
    }
    return data;
}

// When a stream is open, closes it and forgets the buffer; with no stream open it does nothing.
void AsyncResource::Cancel(void) {
    if (handle != -1) {
        CloseStreamFile(handle);
        handle = -1;
        buf = 0;
    }
}

// Cancels the resource if its handle is not -1, then deletes it in either case.
void DeleteAsyncResource(AsyncResource* resource) {
    if (resource->handle != -1) {
        resource->Cancel();
    }
    delete resource;
}


// A background-loaded set. state is 1 when idle, 2 while the file is read and 3 once it is loaded and in the list.
inline AsyncResourceSet::AsyncResourceSet(s32 size, const char* name) {
    state = 1;
    handle = -1;
    bufSize = (size + 0x7FF) & ~0x7FF;
    UseMem2ForNextAlloc();
    SetMemAlignment(0x80);
    buf = (u8*)MemAllocPhys(name, bufSize);
    fileSize = 0;
}

// State 2: closes the stream (if open) and unloads the set. State 3: checks the set's references, takes it out of the
// loaded list and unloads it (no stream is closed). Other states: nothing. Then the state is 1.
inline void AsyncResourceSet::Reset(void) {
    switch (state) {
    case 2:
        if (handle != -1) {
            CloseStreamFile(handle);
            handle = -1;
        }
        set.Unload();
        break;
    case 3:
        set.ValidateReferences();
        RemoveResourceSetFromList(&gLoadedResourceSets, &set);
        set.Unload();
        break;
    }
    state = 1;
}

// Starts reading the set file by sector and records a deadline of 500 ms plus the size divided by 3000.
inline int AsyncResourceSet::Open(const char* name, char* path) {
    int ok = 0;
    s32 size;
    int sector = FindResourceSector(path, &size);
    if (sector != -1) {
        fileSize = bufSize;
        if (fileSize <= bufSize) {
            handle = ReadStreamSector(sector, buf, fileSize);
            if (handle != -1) {
                state = 2;
                set.Init(name, path, 0, sector);
                ok = 1;
                deadline = GetMilliseconds() + 500 + fileSize / 3000;
            }
        }
    }
    return ok;
}

// Adds no further readiness test once the asynchronous stream read has finished.
inline int AsyncResourceSet::Ready(void) { return 1; }

// Copies the raw set header from the completed read into the loader's set before byte swapping.
inline void AsyncResourceSet::CopyHeader(ResSetHeader* dest, const ResSetHeader* src) { *dest = *src; }

// Tries the resource paths one after another until one opens; returns whether any did.
inline int AsyncResourceSet::StartLoad(const char* name) {
    char path0[0x40];
    int ok = 0;
    do {
        char* path = MakeResPath(name, path0, tries);
        if (!path) {
            break;
        }
        ok = Open(name, path);
        tries++;
    } while (!ok);
    return ok;
}

// When the read has finished: swaps the header, validates the set like LoadResourceSet does, and adds it to the loaded
// list. On failure it resets and tries the next path.
inline void AsyncResourceSet::Update(void) {
    if (state == 2 && IsStreamReadDone(handle) && Ready()) {
        int ok;
        CloseStreamFile(handle);
        handle = -1;
        CopyHeader(&set.hdr, (ResSetHeader*)buf);
        SwapResSetHeader(&set.hdr);
        set.mem = 0;
        if (set.hdr.baseOffset + set.hdr.loadSize > bufSize) {
            GamePanic("res: resident size exceeded buf! (%d > %d)", bufSize, set.hdr.loadSize);
        }
        if (set.hdr.flags & 1) {
            set.entries = 0;
            ok = ValidateResourceToc(&set, buf + set.hdr.baseOffset, fileSize - set.hdr.baseOffset);
        } else {
            set.entries = (ResEntry*)(buf + set.hdr.baseOffset);
            ok = set.Validate(fileSize - set.hdr.baseOffset);
        }
        if (ok) {
            OnResSetOpened(&set);
            set.next = gLoadedResourceSets;
            gLoadedResourceSets = &set;
            state = 3;
        } else {
            Reset();
            LoadAsyncResourceFile(set.path);
            tries++;
            StartLoad(set.name);
        }
    }
}

// Update (which takes in a read only if it is already finished), then Reset (which drops an unfinished one), starts
// the tries again from the first path and begins loading.
inline int AsyncResourceSet::Restart(const char* name) {
    Update();
    Reset();
    tries = 0;
    return StartLoad(name);
}

// Restarts the loader with the requested name and reports whether it could start a read.
inline int AsyncResourceSet::Reload(const char* name) { return Restart(name); }

// Updates the async resource set once and then resets it without looping for completion.
inline void AsyncResourceSet::Finish(void) {
    Update();
    Reset();
}

// 0 when idle, 1 while loading, 2 when loaded.
inline int AsyncResourceSet::Status(void) {
    Update();
    switch (state) {
    case 1:
        return 0;
    case 2:
        return 1;
    case 3:
        return 2;
    }
    return 0;
}

// Update (which takes in a read only if it is already finished), Reset, frees the buffer and sets the state to 0.
inline AsyncResourceSet::~AsyncResourceSet(void) {
    Update();
    Reset();
    MemFreeType2(buf);
    state = 0;
}

s32 gAsyncResourceSetPoolUsers;  // AsyncResourceSet count
Pool* gAsyncResourceSetPool;

// Takes a block from a pool of 32 sets, made on first use.
void* AsyncResourceSet::operator new(size_t size, const char* name) {
    void* p;
    if (gAsyncResourceSetPoolUsers == 0) {
        gAsyncResourceSetPool =
            new ("AsyncResourceSet::pool") Pool("AsyncResourceSet::pool", 32, sizeof(AsyncResourceSet));
    }
    p = gAsyncResourceSetPool->Alloc();
    if (p) {
        gAsyncResourceSetPoolUsers++;
    }
    return p;
}

// Gives the block back to the pool; the pool is deleted along with the last one.
void AsyncResourceSet::operator delete(void* p) {
    gAsyncResourceSetPool->Free(p);
    if (--gAsyncResourceSetPoolUsers == 0) {
        delete gAsyncResourceSetPool;
        gAsyncResourceSetPool = 0;
    }
}

// Creates an asynchronous resource set with the buffer size rounded up to a multiple of 0x800 bytes.
AsyncResourceSet* CreateAsyncResourceSet(s32 size, const char* name) {
    return new ("arsb") AsyncResourceSet(size, name);
}

// Restarts loading the named resource set and returns whether a load started.
int RestartAsyncResourceSet(AsyncResourceSet* resource_set, const char* name) {
    return resource_set->Reload(name);
}

// Polls once and resets the asynchronous set to idle without waiting in a loop or freeing the loader.
void FinishAsyncResourceSet(AsyncResourceSet* resource_set) { resource_set->Finish(); }

// Polls the asynchronous set and returns 0 for idle, 1 for a read in progress or 2 for loaded.
int GetAsyncResourceSetStatus(AsyncResourceSet* resource_set) { return resource_set->Status(); }

// Deletes an asynchronous set loader, resetting its state and freeing its read buffer.
void DeleteAsyncResourceSet(AsyncResourceSet* resource_set) { delete resource_set; }

struct QueueNode {
    QueueNode* link;          // offset 0x0 (pool lists)
    QueueNode* next;          // offset 0x4 (pending list)
    // How many Adds asked for this name; passed on to the loaded set.
    s32 refs;                 // offset 0x8
    char name[0x40];          // offset 0xC
    AsyncResourceSet* async;  // offset 0x4C

    // Copies the name, creates the async set with the original name and size and starts with one reference.
    void Init(const char* n, s32 size) {
        SafeStrCopy(name, n, sizeof(name));
        async = CreateAsyncResourceSet(size, n);
        refs = 1;
    }
    // Finishes and deletes the asynchronous resource set, clears its pointer and empties the node name.
    void Free(void) {
        FinishAsyncResourceSet(async);
        DeleteAsyncResourceSet(async);
        async = 0;
        name[0] = 0;
    }
};

struct NodePool {
    // Moves the first free node to the front of the used list. A null
    // return lets the queue flush and try again.
    QueueNode* Alloc(void) {
        QueueNode* n = free;
        QueueNode* r = 0;
        if (n) {
            r = n;
            free = n->link;
            n->link = used;
            used = n;
        }
        return r;
    }
    // Returns the head of the allocated node list, which includes sets no longer waiting in the load queue.
    QueueNode* Used(void) { return used; }
    // AsyncSetQueue::Remove returns a node to the free list here only if
    // it was on the used list.
    void Free(QueueNode* n) {
        int found = 0;
        QueueNode** p = &used;
        while (*p) {
            if (*p == n) {
                *p = (*p)->link;
                found = 1;
                break;
            }
            p = &(*p)->link;
        }
        if (found) {
            n->link = free;
            free = n;
        }
    }

    QueueNode* nodes;  // offset 0x0
    s32 cap;           // offset 0x4
    QueueNode* used;   // offset 0x8
    QueueNode* free;   // offset 0xC
};

struct NodeList {
    // Links the node through the current tail pointer, moves tail to the node's next field and clears that link.
    void Append(QueueNode* n) {
        *tail = n;
        tail = &n->next;
        n->next = 0;
    }
    // Removes and returns the front pending QueueNode for
    // AsyncSetQueue::Process, resetting tail when the list empties.
    QueueNode* PopFront(void) {
        QueueNode* n = head;
        QueueNode* r = 0;
        if (n) {
            r = n;
            head = n->next;
            if (!head) {
                tail = &head;
            }
            n->next = 0;
        }
        return r;
    }
    // Returns the oldest pending set node without removing it, or null for an empty queue.
    QueueNode* First(void) { return head; }

    QueueNode* head;   // offset 0x0
    // The last node's next field, or head when the list is empty.
    QueueNode** tail;  // offset 0x4
};

struct TocSizer {
    // Adds 128 bytes to the load size from the table of contents for
    // each new queue entry. A missing entry triggers GamePanic.
    s32 LoadSize(const char* name) {
        ResToc* toc = GetToc(name);
        s32 size;
        if (!toc) {
            GamePanic("res(%s): No toc entry.", name);
        }
        size = toc->loadSize + 0x80;
        ReleaseResource(toc);
        return size;
    }
};

// Whether a set's table of contents lists a resource.
static inline int TocHas(ResToc* toc, const char* name) {
    int in = 0;
    u32 i;
    for (i = 0; i < toc->count; i++) {
        if (!strcasecmp(toc->entries[i].name, name)) {
            in = 1;
            break;
        }
    }
    return in;
}

class AsyncSetQueue : public BgObject {
public:
    // Looks up a queued set's table of contents so the pending resource search can test it and release it.
    ResToc* NodeToc(QueueNode* n) { return GetToc(n->name); }
    // CreateAsyncSetQueue registers this background task with an empty queue
    // and all 32 nodes on the free list.
    AsyncSetQueue(void) {
        int i;
        pool.cap = 32;
        pool.nodes = storage;
        pool.free = 0;
        pool.used = 0;
        for (i = 0; i < pool.cap - 1; i++) {
            pool.nodes[i].link = &pool.nodes[i + 1];
        }
        QueueNode* last = &pool.nodes[pool.cap - 1];
        last->link = 0;
        pool.free = pool.nodes;
        pending.head = 0;
        pending.tail = &pending.head;
        RegisterBgTaskObject(this, "AsyncSetQueue");
        busy = 0;
    }
    // Would unregister the queue from background updates. The shipped menu loop never reaches this teardown.
    virtual ~AsyncSetQueue(void) { RemoveBgObject(this); }
    virtual void Update(void);

    // Advances the front pending resource set for Update, Add, Flush and Wait,
    // starting idle loads and popping finished sets while busy guards re-entry.
    void Process(void) {
        if (!busy) {
            int done;
            busy = 1;
            do {
                QueueNode* n;
                done = 0;
                n = pending.First();
                if (n) {
                    switch (GetAsyncResourceSetStatus(n->async)) {
                    case 0:
                        n->async->Reload(n->name);
                        break;
                    case 1:
                        break;
                    case 2: {
                        ResourceSet* set = FindResourceByName(gLoadedResourceSets, n->name);
                        set->refs = n->refs;
                        set->pending = 1;
                        pending.PopFront();
                        done = 1;
                        break;
                    }
                    }
                }
            } while (done);
            busy = 0;
        }
    }
    // Waits for the first pending request to reach status 2, keeping the
    // system alive between polls, then lets Process advance the queue.
    void Flush(void) {
        QueueNode* n = pending.head;
        if (n) {
            while (GetAsyncResourceSetStatus(n->async) != 2) {
                KeepSystemAlive();
                BusyWaitMilliseconds(10);
            }
            Process();
        }
    }
    // Queues a set for loading (or counts another user of it).
    int Add(const char* name) {
        int found = 0;
        QueueNode* n;
        for (n = pending.First(); n; n = n->next) {
            if (!strcasecmp(n->name, name)) {
                n->refs++;
                found = 1;
                break;
            }
        }
        if (!found) {
            DebugPrint("res: Queueing %s...", name);
            n = pool.Alloc();
            if (!n) {
                Flush();
                n = pool.Alloc();
            }
            if (n) {
                n->Init(name, sizer.LoadSize(name));
                pending.Append(n);
                Process();
                found = 1;
            }
        }
        return found;
    }
    // Frees a queued set.
    int Remove(const char* name) {
        int found = 0;
        for (QueueNode* n = pending.First(); n; n = n->next) {
            if (!strcasecmp(n->name, name)) {
                Wait(name);
                break;
            }
        }
        for (QueueNode* n = pending.First(); n; n = n->next) {
            if (!strcasecmp(n->name, name)) {
                GamePanic("res: wtf!  this node should not be in the fifo anymore");
            }
        }
        for (QueueNode* n = pool.Used(); n; n = n->link) {
            if (!strcasecmp(n->name, name)) {
                n->Free();
                pool.Free(n);
                found = 1;
                break;
            }
        }
        return found;
    }
    // Wait polls a matching queued load in 10 ms steps, calling KeepSystemAlive, then runs Process.
    // It clears the loaded set's pending flag even if the queue had no match.
    void Wait(const char* name) {
        for (QueueNode* n = pending.First(); n; n = n->next) {
            if (!strcasecmp(name, n->name)) {
                s32 start = GetMilliseconds();
                s32 next = start + 2000;
                while (GetAsyncResourceSetStatus(n->async) != 2) {
                    KeepSystemAlive();
                    BusyWaitMilliseconds(10);
                    s32 now = GetMilliseconds();
                    if (now > next) {
                        DebugPrint("res: waiting for %s...", n->name);
                        next = now + 2000;
                    }
                }
                Process();
                DebugPrint("res: wait(%s) took %d msec", n->name, GetMilliseconds() - start);
                break;
            }
        }
        ResourceSet* set = FindResourceByName(gLoadedResourceSets, name);
        if (set) {
            set->pending = 0;
        } else {
            DebugPrint("res: Someone was waiting for %s, but it just wasn't pending!", name);
        }
    }
    // Waits for the set that holds a resource.
    void WaitForResource(const char* name) {
        int idx;
        ResourceSet* set = FindResourceEntry(name, &idx, 3);
        if (!set) {
            QueueNode* n = FindNodeFor(name);
            if (n) {
                Wait(n->name);
            }
        } else {
            Wait(set->name);
        }
    }
    // Scans pending sets for WaitForResource and CheckGet, returning the
    // first queued node whose TOC contains name (or null if none does).
    QueueNode* FindNodeFor(const char* name) {
        QueueNode* found = 0;
        QueueNode* n = pending.head;
        while (n && !found) {
            ResToc* toc = NodeToc(n);
            if (TocHas(toc, name)) {
                found = n;
            }
            ReleaseResource(toc);
            n = n->next;
        }
        return found;
    }
    // Calls GamePanic if a pending set's table of contents contains the requested resource name.
    void CheckGet(const char* name) {
        QueueNode* found = FindNodeFor(name);
        if (found) {
            GamePanic("res-CRIP(%s/%s): Get-Before-Wait error! Must wait for set.", found->name, name);
        }
    }

    TocSizer sizer;          // offset 0x4

    NodePool pool;           // offset 0x8
    QueueNode storage[32];   // offset 0x18
    NodeList pending;        // offset 0xA18
    // Set while Process runs, so it cannot re-enter.
    u8 busy;                 // offset 0xA20
};

AsyncSetQueue* gAsyncSetQueuePtr;

// Asks the global async set queue to check for a pending resource by name if the queue exists.
void CheckPendingResourceGet(const char* name) {
    AsyncSetQueue* q = gAsyncSetQueuePtr;
    if (q) {
        q->CheckGet(name);
    }
}

// Allocates and stores an async set queue only if the table of contents library exists.
void CreateAsyncSetQueue(void) {
    if (gTocLibrary) {
        gAsyncSetQueuePtr = new ("AsyncSetQ") AsyncSetQueue;
    }
}

// Deletes the global asynchronous set queue if present and clears its pointer.
void DeleteAsyncSetQueue(void) {
    if (gAsyncSetQueuePtr) {
        delete gAsyncSetQueuePtr;
        gAsyncSetQueuePtr = 0;
    }
}

// Queues an unloaded set if possible. Otherwise get_resource_set
// adds a reference to a loaded set or loads a missing one directly.
void QueueResourceSet(const char* name) {
    AsyncSetQueue* q;
    if (!FindResourceByName(gLoadedResourceSets, name) && (q = gAsyncSetQueuePtr) != 0) {
        if (q->Add(name)) {
            return;
        }
    }
    get_resource_set(name, &gLoadedResourceSets);
}

// Waits for the named set to finish loading, then drops one reference; at 0 it frees the async queue's entry for the
// set if there is one, else unloads the set from gLoadedResourceSets.
void ReleaseResourceSet(const char* name) {
    WaitForResourceSet(name);
    ResourceSet* set = FindResourceByName(gLoadedResourceSets, name);
    if (set && --set->refs == 0) {
        AsyncSetQueue* q = gAsyncSetQueuePtr;
        if (q && q->Remove(name)) {
            return;
        }
        UnloadResourceSet(&gLoadedResourceSets, set);
    }
}

// Calls Wait with the supplied set name if the global asynchronous set queue exists.
void WaitForResourceSet(const char* name) {
    AsyncSetQueue* q = gAsyncSetQueuePtr;
    if (q) {
        q->Wait(name);
    }
}

// Checks for the name in the loaded set list, even if the queue still marks the set pending.
int IsResourceSetLoaded(const char* name) { return FindResourceByName(gLoadedResourceSets, name) != 0; }

// Passes a resource name to the async queue if present so it can find and wait for the containing set.
void WaitForAsyncResourceSet(const char* name) {
    AsyncSetQueue* q = gAsyncSetQueuePtr;
    if (q) {
        q->WaitForResource(name);
    }
}

struct StreamSlot {
    u8* buf;             // offset 0x0
    AsyncResource* res;  // offset 0x4
    // The stream offset of the data in buf.
    s32 pos;             // offset 0x8
    s32 state;           // offset 0xC (0 idle, 1 loading, 2 ready)
};

struct StreamBuf {
    // Returns the two slots for video shutdown and for animation refills that no shipped stream requests.
    StreamSlot* Slots(void) { return slots; }
    // Bytes in each slot.
    s32 size;             // offset 0x0
    StreamSlot slots[2];  // offset 0x4
    // The stream resource's length; pos is the read position in it.
    s32 total;            // offset 0x24
    s32 pos;              // offset 0x28
};

// Makes a stream buffer for reads of size bytes: one zeroed "resbuf" StreamBuf and a 0x80-aligned "resbufb" block of
// 2 * size bytes split into its two slots (no read, state 0), with pos and total 0.
StreamBuf* CreateResourceStreamBuf(s32 size) {
    StreamBuf* b = new ("resbuf") StreamBuf;
    u8* data;
    memset(b, 0, sizeof(StreamBuf));
    b->size = size;
    SetMemAlignment(0x80);
    data = new ("resbufb") u8[size * 2];
    b->slots[0].res = 0;
    b->slots[0].buf = data;
    b->slots[0].state = 0;
    b->slots[1].res = 0;
    b->slots[1].buf = data + size;
    b->slots[1].state = 0;
    b->pos = 0;
    b->total = 0;
    return b;
}

// Cancels and deletes the async resource of each slot that has one, then frees the buffer block and the StreamBuf.
void FreeResourceStreamBuf(StreamBuf* stream) {
    StreamSlot* slot = stream->Slots();
    int i;
    for (i = 0; i < 2; i++, slot++) {
        if (slot->res) {
            slot->res->Cancel();
            DeleteAsyncResource(slot->res);
            slot->res = 0;
        }
    }
    delete[] stream->slots[0].buf;
    delete stream;
}

// Starts streaming the named resource: cancels both slots' reads, rewinds pos, opens the stream (type, info) for each
// slot and takes total from its span, then queues the first reads (UpdateStreamBuf). Returns 0 if an open fails.
int OpenStreamBuf(StreamBuf* stream, const char* name, u32 type, u32* info) {
    StreamSlot* s;
    StreamSlot* slots = stream->slots;
    int j;
    int i;
    for (s = slots, i = 0; i < 2; i++, s++) {
        if (s->res) {
            s->res->Cancel();
            DeleteAsyncResource(s->res);
            s->res = 0;
            s->state = 0;
        }
    }
    stream->pos = 0;
    for (j = 0; j < 2; j++, slots++) {
        slots->res = ResourceGetStream(name, type, info);
        if (!slots->res) {
            return 0;
        }
        stream->total = slots->res->Span();
    }
    UpdateStreamBuf(stream);
    return 1;
}

// The unused animation reader would report this byte offset to the silent debug printer on a failed frame read.
s32 GetStreamBufPosition(StreamBuf* stream) { return stream->pos; }

// Marks finished reads ready and finds where the loaded or loading data ends (at least pos); then each idle slot with
// a stream, and each ready slot wholly behind pos, starts reading the next size bytes from there (cut at total), or
// goes idle at the end.
void UpdateStreamBuf(StreamBuf* stream) {
    StreamSlot* s;
    StreamSlot* slots = stream->Slots();
    s = slots;
    s32 streamEnd = stream->pos;
    for (int i = 0; i < 2; i++, s++) {
        if (s->state) {
            if (s->state == 1 && s->res->Poll(0)) {
                s->state = 2;
            }
            const s32 slotEnd = s->pos + stream->size;
            if (slotEnd > streamEnd) {
                streamEnd = slotEnd;
            }
        }
    }
    s = slots;
    for (int i = 0; i < 2; i++, s++) {
        if ((s->state == 0 && s->res) || (s->state == 2 && s->pos + stream->size < stream->pos)) {
            s32 start;
            s32 n;
            s->pos = streamEnd;
            start = streamEnd;
            n = stream->size;
            streamEnd += n;
            if (start + n > stream->total) {
                n = stream->total - start;
            }
            if (n > 0) {
                s->res->Load(s->buf, n, start);
                s->state = 1;
            } else {
                s->state = 0;
            }
        }
    }
}

// Copies bytes from the stream's current pos into dst and advances pos, returning 1, when a ready slot (state 2) holds
// pos. Returns 0 when pos + bytes reaches total or no ready slot holds pos.
int ReadStreamBuf(StreamBuf* stream, void* dst, s32 bytes) {
    int i;
    if (stream->pos + bytes >= stream->total) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        StreamSlot* slot = &stream->slots[i];
        if (slot->state == 2 && stream->pos >= slot->pos && stream->pos < slot->pos + stream->size) {
            memcpy(dst, slot->buf + (stream->pos - slot->pos), bytes);
            stream->pos += bytes;
            return 1;
        }
    }
    return 0;
}

// Services the pending resource queue in the background, starting reads and removing completed requests in order.
void AsyncSetQueue::Update(void) { Process(); }
