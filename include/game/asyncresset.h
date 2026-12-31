#ifndef GAME_ASYNCRESSET_H
#define GAME_ASYNCRESSET_H
// Resource archives (.res): file headers, table of contents, background loader (res.cpp).
// ResData::entry: its TOC entry, set as the data loads; release by data pointer and GetResourceName use it.
#include "game/common.h"

struct ResEntry;

// Loaded resource payload header ('MGI!') stored inside a mounted ResourceSet.
struct ResData {
    ResEntry* entry;  // offset 0x0
    u32 magic;        // offset 0x4 ('MGI!')
    // Start of the resource bytes. Reads and CRC checks use the entry size, which can exceed the four bytes shown.
    u8 body[4];       // offset 0x8
};

// One named, typed, CRC-checked entry inside a resource set's table of contents.
// ResEntry::mem: the separate extraction buffer (LoadResourceFile); at zero references flag 4 frees and clears it.
struct ResEntry {
    // Name from the resource table. Set and library lookups ignore case. The sample cache uses it too.
    char name[0x20];  // offset 0x0
    // Four-character type from the file. Both load and stream lookups check it after matching the name.
    u32 type;         // offset 0x20
    // Resource info passed to data and stream callers. Header fixup swaps the word and keeps the low 16 bits.
    u32 info;         // offset 0x24
    // Body size in bytes (byte-swapped on load); the CRC checks, the loads and the 2 KB read span use it.
    s32 size;         // offset 0x28
    // Byte offset of the resource body from the set's base. Add baseOffset for a file position.
    s32 offset;       // offset 0x2C
    // Expected CRC-32 of the body. Validation and extraction compare it. An async read shorter than the entry skips the
    // comparison.
    u32 crc;          // offset 0x30
    u32 flags;        // offset 0x34 (1 got, 2 referenced, 4 extracted, 8 resident)
    // ResourceGet increments this count. A release at zero calls DebugPrint and still runs the zero-count path.
    s32 refs;         // offset 0x38
    // Header before the body. At zero references, flag 4 frees the separate allocation and clears this pointer.
    ResData* data;    // offset 0x3C
    void* mem;        // offset 0x40
};

// Fixed header at the start of a resource set's table-of-contents block.
struct ResTocHeader {
    // Only the unused terrain editor reload would read this copy of the version. Zero permits the TOC lookup.
    u32 version;     // offset 0x0
    // Unused: only the never-run TOC reload reads this header, and it skips size (ResToc::size's copy).
    u32 size;        // offset 0x4
    // Unused terrain editor reload. A changed timestamp would refresh a known table only if the entry count matched.
    u32 createTime;  // offset 0x8
    // Entry count in the unused editor reload header. ReloadFile would read entries only if both counts match.
    u32 count;       // offset 0xC
    // The unused TOC reload would replace the byte count only for a new timestamp and an unchanged entry count.
    u32 loadSize;    // offset 0x10
};

// Table-of-contents header followed by the inline array of ResEntry records.
struct ResToc {
    // External TOC version. When the resource needs swapping, GetToc swaps this word and requires zero.
    u32 version;          // offset 0x0
    // External TOC size field. GetToc requires 0x14 on the byte-swap path before fixing the entries.
    u32 size;             // offset 0x4
    // Checked against the set creation time. A mismatch triggers GamePanic. The terrain editor reload path is unused.
    u32 createTime;       // offset 0x8
    // Number of external table entries. Validation requires the set header's resCount to match before checking them.
    u32 count;            // offset 0xC
    // Load size checked against the set header. TocSizer adds 0x80 to this value.
    u32 loadSize;         // offset 0x10
    // The count entries, inline: ReloadFile reads them, GetToc swaps each; validation and name lookups scan them.
    ResEntry entries[1];  // offset 0x14
};

// On-disc 'RST0' archive header for a .res resource set.
struct ResSetHeader {
    u32 magic;         // offset 0x0 ('RST0')
    // Resource set header size in bytes. Validation requires 0x34 after the header words are swapped.
    u32 headerSize;    // offset 0x4
    // Resource set format version. Validation requires 8 before checking the header and file sizes.
    u32 version;       // offset 0x8
    u32 flags;         // offset 0xC (1: TOC in the library)
    // File size recorded in the set header. A caller-supplied size of zero skips the comparison.
    u32 fileSize;      // offset 0x10
    // Creation time used to match the set to its external table of contents. A mismatch triggers GamePanic.
    u32 createTime;    // offset 0x14
    // File offset of the loaded part of the set. Add an entry offset to get the start of that resource in the file.
    s32 baseOffset;    // offset 0x18
    // Swapped with the header (SwapResSetHeader), then never read.
    u32 unk1C;
    // Entry count for the table CRC and scans. A separate table of contents must report the same count.
    s32 resCount;      // offset 0x20
    // Bytes to read from baseOffset. An external table must agree. The async buffer must fit offset plus size.
    s32 loadSize;      // offset 0x24
    // Swapped with the header (SwapResSetHeader), then never read.
    u32 unk28;
    // CRC of the inline entry array before fixup. Only tocres.res uses it in the US data. Flag 1 selects the library.
    u32 tocCrc;        // offset 0x2C
    // The loader swaps this word but discards the header checksum it computes. It checks the entry table separately.
    u32 headerCrc;     // offset 0x30
};

// Reference-counted mounted .res archive managed by res.cpp.
class ResourceSet {
public:
    inline ResourceSet(void);
    inline ResourceSet(const char* set_name, const char* set_path, ResSetHeader* header, int file);
    ~ResourceSet(void);

    inline void Init(const char* set_name, const char* set_path, ResSetHeader* header, int file);

    inline void Unload(void);
    int Validate(s32 size);
    int ValidateChecksum(int idx, ResEntry* entry, u8* base);
    void ValidateReferences(void);
    int CanUnload(void);

    // The set's file name (at most 31 characters, from Init); set-name lookups match it ignoring case.
    char name[0x20];     // offset 0x0
    // Copied path for opening individual entries. The validation failure hook that receives it does nothing.
    char path[0x40];     // offset 0x20
    // Points into the external toc, the loaded set memory or the async buffer at baseOffset.
    ResEntry* entries;   // offset 0x60
    // External TOC for sets with header bit 0 set. Unload releases it and leaves the pointer in place.
    ResToc* toc;         // offset 0x64
    // The .res file's header (byte-swapped): resource count, data base offset, create time for the TOC check.
    ResSetHeader hdr;    // offset 0x68
    // Set reference count. Starts at one, can be replaced by the queued count and triggers removal or unload at zero.
    s32 refs;            // offset 0x9C
    // Owned block for a synchronous set. Async loading leaves this null because the enclosing set owns the buffer.
    void* mem;           // offset 0xA0
    s32 fd;              // offset 0xA4 (first sector)
    // Link in the loaded set list. Insertion prepends the set and removal rewrites the link that led to it.
    ResourceSet* next;   // offset 0xA8
    // Set by Init and cleared by Unload. The destructor calls Unload only while this is set.
    u8 loaded;           // offset 0xAC
    // Set when the queue finishes loading and cleared by Wait. A nonquiet lookup while set calls GamePanic.
    u8 pending;          // offset 0xAD
};

// Background-streamed .res archive loader polled by AsyncSetQueue (res.cpp).
// The name is the game's: res.cpp's pool tag "AsyncResourceSet::pool".
class AsyncResourceSet {
public:
    inline AsyncResourceSet(s32 size, const char* name);
    inline ~AsyncResourceSet(void);
    static void* operator new(size_t size, const char* name);
    static void operator delete(void* p);

    // Opens the file's sector into the buffer and starts the set.
    inline int Open(const char* name, char* path);

    int Restart(const char* name);
    int StartLoad(const char* name);
    void Reset(void);
    static void CopyHeader(ResSetHeader* dest, const ResSetHeader* src);
    int Ready(void);
    void Finish(void);
    void Update(void);
    int Status(void);
    int Reload(const char* name);

    // A successful stream request records 500 ms plus one ms per 3000 buffer bytes from now. No timeout reads it.
    s32 deadline;     // offset 0x0
    // The set being streamed: Open inits it; Update copies in and swaps its header and points its memory at the buffer.
    ResourceSet set;  // offset 0x4
    // Read handle, with -1 for none. Update waits for both read completion and Ready before closing it.
    s32 handle;       // offset 0xB4
    // Internal states 1, 2 and 3 mean idle, reading and loaded. Status updates the set and reports 0, 1 and 2.
    s32 state;        // offset 0xB8
    // Only index 0 yields a path. Open attempts and failed validation each advance the index. Restart resets it.
    s32 tries;        // offset 0xBC
    // Open reads bufSize bytes. Update subtracts the base offset from this size for validation.
    s32 fileSize;     // offset 0xC0
    // Never written or read (the constructor skips it); meaning unknown (s32 between fileSize and buf).
    s32 unkC4;
    // Sector read buffer. The header starts at byte zero and any inline entries start at baseOffset.
    u8* buf;          // offset 0xC8
    // Capacity rounded up to a multiple of 2048 bytes. Open uses this for the read size, ignoring the file size.
    s32 bufSize;      // offset 0xCC
};

AsyncResourceSet* CreateAsyncResourceSet(s32 size, const char* name);
int RestartAsyncResourceSet(AsyncResourceSet* resource_set, const char* name);
void FinishAsyncResourceSet(AsyncResourceSet* resource_set);
int GetAsyncResourceSetStatus(AsyncResourceSet* resource_set);
void DeleteAsyncResourceSet(AsyncResourceSet* resource_set);

#endif
