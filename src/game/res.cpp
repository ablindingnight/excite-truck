// Loads the files for menus, trucks and courses from archives on disc.
// At startup the game opens tocres.res, a library of contents lists. An archive can also carry
// its own list. The game reverses the byte order of the little-endian headers and checks each
// file loaded with the archive against its stored checksum.
// The background queue reads one archive at a time. Repeat requests for the same archive
// share the load. After a successful read the archive joins the loaded list, but the game still has
// to wait for that archive before using it. Asking too early can stop the game.
// A request can name the archive as well as the file. Names ignore case. The first match wins,
// even if another archive has a usable copy. An ordinary request needs the file in memory.
// A leading star lets the game fetch a file separately from disc. The file type must also match.
// Textures can request a stream instead. A stream read shorter than the file skips the checksum.
// The game counts uses of archives and files separately. A separately loaded file is freed
// when its last user lets go. Files loaded with an archive stay in memory until the archive closes.
// Releasing an archive waits for the load. Closing it with a separate copy still in use stops the game.
// Otherwise the archive closes when its last user leaves.
// Talks to: sysinit, app, raceload, world, texture, loadpool, animstream, file, strmfile, bg, crc.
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
    // Unused: the terrain editor would refresh an existing contents list if the replacement opened,
    // had the expected format and file count, and carried a different creation time.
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

// Unused: the terrain editor would look for .res, .trk and .car archives and try to refresh
// the matching .toc files. The game never enters terrain editing.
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

// Prepare an archive with one user. Copy its name, path and header, or clear the header at the
// start of a background read. Mark the archive open even before the files are ready.
// Keep the first disc sector for streaming. A direct load can leave that sector unknown if the
// search fails. A separate file fetch without streaming uses the archive path instead.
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

// Reverse the byte order of the file details, keep the low 16 bits of the extra information
// and clear the use count and loading history.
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

// Runs but does nothing: the inspection step is empty. The loader checks the checksum separately.
void CheckResourceData(void* p, const char* what) {}

// Locate the file in the archive and compare its checksum. A match makes the file available in memory.
// Marking the same file available twice stops the game.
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

// Allocate a stream reader from a shared pool of 32. Startup keeps the pool alive between reads.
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

// Return a reader to the pool. The pool is freed if the user count reaches zero.
void AsyncResource::operator delete(void* p) {
    gAsyncResourcePool->Free(p);
    if (--gAsyncResourcePoolUsers == 0) {
        delete gAsyncResourcePool;
        gAsyncResourcePool = 0;
    }
}

// Create the pool and give the first reader back without dropping the startup use count.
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

// Check the archive signature, format version 8, 52-byte header and, when supplied, file size.
// Runs but does nothing: the game calculates a checksum of the first 48 bytes and ignores the result.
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

// Record a failed read and wait 50 milliseconds. The direct loaders allow ten attempts including the first.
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

// Read the archive header and the portion meant to stay in memory. Use the contents list in
// the library if the header calls for one. Otherwise the loaded portion starts with the list.
// A failed checksum discards the archive and reports failure. A missing or mismatched library
// list stops the game.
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

// Try the archive name with the path prefix. There is no second search path.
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

// Runs but does nothing: the name search tests whether a later match can replace the first
// but always keeps the first match.
int IsResEntryOverride(ResEntry* a, ResEntry* b) {
    if ((a->flags & 0x20) && (b->flags & 0x10)) {
        return 1;
    }
    return 0;
}

// Find the first matching file and return its archive and position in the contents list. Ignore case.
// The part before the last slash names the archive. A normal request misses if the first match is outside
// memory. A leading star, a stream request or a wait by file name allows that match.
// Waiting by file name can find an archive still loading. Other searches stop the game if the first
// match still needs a wait, or if a search misses and a queued archive lists the requested name.
// That check against queued lists drops the leading star but keeps any archive prefix.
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

// Fetch the file, reading it separately if needed. A failed read or wrong type returns no data.
// Success adds one user. The game can report whether the file had any users just before this request.
// The first user to ask whether to reverse the file's byte order gets a yes, even if earlier users
// never asked. Later requests get a no until the separate copy is freed or the archive closes.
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

// Runs but does nothing: the game checks for files still in use and unused track files without
// showing a report. When the archive closes, a separate check stops the game if any file loaded
// separately has yet to be freed.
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

// Count another user of an open archive or load it and put it first in the list. A reported read
// failure allows up to ten attempts in total. If the archive still cannot load, the game exits.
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

// Check for a file in memory. A leading star also accepts a file still on disc.
// Checking before the archive wait can stop the game.
int ResourceExists(const char* name) {
    int idx;
    return FindResourceEntry(name, &idx, 0) != 0;
}

// Get a file. A failed checksum allows another try, up to ten attempts in all.
// Each successful request needs a matching release.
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

// Return the byte count of all 2048-byte disc sectors touched by the file, including padding.
s32 AsyncResource::Span(void) {
    s32 start = entry->offset + set->hdr.baseOffset;
    return ((start + entry->size + 0x7FF) & ~0x7FF) - (start & ~0x7FF);
}

// Start a read at the sector containing the requested position. Skip the leading bytes in that
// sector when returning the data. If the file is already in memory, copy the whole file from
// its beginning, even for a request for part of it.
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

// Return the data once ready and report the full file size if asked. Requests shorter than the
// file skip the checksum. A mismatch starts another read from the beginning and returns no data yet.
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


// Prepare an idle archive reader with enough space for the requested number of bytes rounded
// up to a whole 2048-byte sector.
inline AsyncResourceSet::AsyncResourceSet(s32 size, const char* name) {
    state = 1;
    handle = -1;
    bufSize = (size + 0x7FF) & ~0x7FF;
    UseMem2ForNextAlloc();
    SetMemAlignment(0x80);
    buf = (u8*)MemAllocPhys(name, bufSize);
    fileSize = 0;
}

// Return the reader to idle. Close an unfinished read and unload the archive, or remove a
// finished archive from the loaded list before unloading it. Keep the buffer for reuse.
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

// Start a disc read for the full buffer capacity, regardless of the file length.
// Record a deadline of 500 milliseconds plus one millisecond per 3000 buffer bytes.
// The game does not use that deadline to stop the read.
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

// Try to start the archive read and report whether it started. The game supplies one path.
// If opening that path fails, there is no alternative to try.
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

// When the read finishes, reverse the header's byte order. Stop the game if the portion meant
// to stay in memory exceeds the buffer space after the header and padding. Check each file that
// fits in the data read. Success puts the archive first on the loaded list. A checksum failure
// leaves the reader idle. The queue can then retry the same path.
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

// Check once for completion, discard the old archive or unfinished read, and try to start a new
// read from the first path. Return whether the read started.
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
    // Reserve one of 32 places for an archive. If all are taken, the queue can wait for the oldest
    // read and try again. Finishing a read alone does not free its place.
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
    // Allow 128 bytes beyond the load size in the archive's contents list. A missing list stops the game.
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

    // If the oldest request has not started, begin reading its archive. When that read finishes,
    // copy the request's user count to the archive and take the request off the queue. Continue
    // with the next request. A finished archive still needs a wait before use. Ignore another
    // request to advance the queue while this work is in progress.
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
    // Wait for the oldest pending read, checking every ten milliseconds while servicing the system.
    // Then advance the queue.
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
    // Count another user of a pending archive or queue a new request. If the queue still has
    // no room on the second try, report failure so the game can load the archive directly.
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
    // Wait for the named archive if necessary, then free its reader and return its place to the pool.
    // Report whether the archive had a place in the pool.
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
    // Wait for the named request to finish, checking every ten milliseconds while servicing the system.
    // Then advance the queue. Allow access to the loaded archive even if its request already left the queue.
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

// Add a user to a loaded archive. For a new archive try the background queue first.
// If there is no queue or the queue has no room, load the archive directly.
void QueueResourceSet(const char* name) {
    AsyncSetQueue* q;
    if (!FindResourceByName(gLoadedResourceSets, name) && (q = gAsyncSetQueuePtr) != 0) {
        if (q->Add(name)) {
            return;
        }
    }
    get_resource_set(name, &gLoadedResourceSets);
}

// Wait for the named archive before dropping one use. At zero users release the archive
// through its background reader, or close it directly if it has no such reader.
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

// Test whether the archive has joined the loaded list. The caller may still need to wait before using its files.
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
    // Total bytes covered by the file's disc sectors, including padding, then the current byte position.
    s32 total;            // offset 0x24
    s32 pos;              // offset 0x28
};

// Allocate two equal buffers together starting on a 128-byte boundary. Both begin idle at position zero.
// Video setup reserves eight pairs of 16 KiB buffers. No US track objects request streamed animations.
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

// Unused: the animation reader would cancel both previous reads, rewind and open the file twice.
// Either open could fail. With both open, it would record the sector span and start filling the buffers.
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

// Unused: would return the current byte position for an animation read failure.
s32 GetStreamBufPosition(StreamBuf* stream) { return stream->pos; }

// Unused: the animation reader would mark finished reads ready and start the next read after
// the last buffered data or read in progress, or at the current position if farther along.
// It would refill an idle buffer with an open file or reuse a ready buffer after passing its end.
// Reaching the exact end would not free that buffer for reuse. The last read would shrink to fit
// the remaining sectors. With no bytes left the buffer would stay idle.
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

// Unused: would copy the requested bytes from a ready buffer containing the starting position,
// advance by that many bytes and report success. The read would fail if no such buffer were ready
// or if the new position would reach or pass the end of the file's disc sectors.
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
