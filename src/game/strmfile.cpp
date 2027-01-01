// Reads files such as tracks and music from disc while other work continues.
// The game keeps space for 256 file names and ignores letter case when looking for a name on the
// list. On first finding a file, measure its size, round up to whole 2048-byte sectors and assign
// the next consecutive sector numbers in the game's list. These numbers follow discovery order.
// To read a sector, reopen the matching file and count from that file's first sector to find where
// to start. The game can check later whether the read has finished and close the file. Closing the
// file leaves its place in the list intact.
// Talks to: kernel, res, file, filecd.
#include <string.h>
#include "game/common.h"
#include "game/file.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/strmfile.h"


struct StrmFile {
    // The files are laid end to end in a made-up sector space: this one is [start, end), 2 KB each.
    s32 start;  // offset 0x0
    s32 end;    // offset 0x4
    s32 size;   // offset 0x8
    u8 padC[4];
    char name[0x80];  // offset 0x10
};

static StrmFile gStreamFiles[256];
s32 gStrmEntryCount;  // count
s32 gStrmSectorCount;  // sectors used
u8 gStreamFileOpen;   // open


// The number of 0x800 byte sectors that bytes take, rounded up.
int BytesToSectors(int bytes) { return (bytes + 0x7FF) / 0x800; }

// The entry whose sector range holds the sector; -1 if none does.
int FindSectorIndex(s32 sector) {
    for (int i = 0; i < gStrmEntryCount; i++) {
        if (sector >= gStreamFiles[i].start && sector < gStreamFiles[i].end) {
            return i;
        }
    }
    return -1;
}

// Empties the table (no entries, no sectors used) and marks the stream files open.
void InitStreamFile(void) {
    gStrmSectorCount = 0;
    gStrmEntryCount = 0;
    gStreamFileOpen = 1;
}

// Mark file streaming closed at shutdown. Nothing checks that mark. The file and sector counts
// remain in place until the next startup.
void StrmEnd(void) {
    gStreamFileOpen = 0;
    DebugPrint("StrmEnd: used %d of %d entries, %d sectors", gStrmEntryCount, 0x100, gStrmSectorCount);
}

// The entry index for a file name (ignoring case). A new name is opened to get its size, then added after the sectors
// used so far (the file is closed again); -1 if the file cannot be opened.
int LoadStreamFile(const char* name) {
    for (int i = 0; i < gStrmEntryCount; i++) {
        if (strcasecmp(name, gStreamFiles[i].name) == 0) {
            return i;
        }
    }
    int f = LoadFileWithName(name);
    if (f != -1) {
        int k = gStrmEntryCount++;
        StrmFile* e = &gStreamFiles[k];
        SafeStrCopy(e->name, name, 0x80);
        s32 size = GetFileSize(f);
        s32 n = BytesToSectors(size);
        e->start = gStrmSectorCount;
        e->end = gStrmSectorCount + n;
        gStrmSectorCount = e->end;
        e->size = size;
        FileClose(&f);
        return k;
    }
    return -1;
}

// Gives an entry's first sector and its size in bytes.
void GetStreamFileOffsetAndSize(int idx, s32* start, s32* size) {
    StrmFile* e = &gStreamFiles[idx];
    *start = e->start;
    *size = e->size;
}

// Starts a read at the requested sector. Rounds the remaining file size up to a multiple of 32 bytes,
// then caps the read at the requested length. Returns the open file number for checking progress and
// closing the file. An unknown sector or a failed open returns -1.
s32 ReadStreamSector(s32 sector, void* buf, s32 len) {
    int idx = FindSectorIndex(sector);
    if (idx < 0) {
        return -1;
    }
    StrmFile* e = &gStreamFiles[idx];
    int f = LoadFileWithName(e->name);
    if (f == -1) {
        return -1;
    }
    s32 off = (sector - e->start) << 11;
    FileSeekToPosition(f, off);
    s32 n = (e->size - off + 0x1F) & ~0x1F;
    if (n > len) {
        n = len;
    }
    ReadFileAsync(f, buf, n);
    return f;
}

// Tests for DVD command status zero for asynchronous resource and set reads.
int IsStreamReadDone(int id) { return IsFileReadDone(id); }

// Closes the stream file through a local copy of the handle, leaving the caller to mark its own handle invalid.
void CloseStreamFile(int file) { FileClose(&file); }
