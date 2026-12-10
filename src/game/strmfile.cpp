// Stream files (0x802E72B8-0x802E7578): a table of up to 256 named stream files laid out on a virtual
// sector range, with lookup by sector or name and sector reads. Names are guesses apart from the message.
// InitStreamFile is called from kernel.cpp. Talks to: file.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/strcopy.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
int strcasecmp(const char* a, const char* b);
s32 LoadFileWithName(const char* name);  // open
void FileClose(s32* f);           // close
s32 GetFileSize(s32 f);             // file size
void FileSeekToPosition(s32 f, s32 pos);   // seek
void ReadFileAsync(s32 f, void* buf, s32 len);  // read
int IsFileReadDone(int id);
}

struct StrmFile {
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


extern "C" {

int BytesToSectors(int bytes) { return (bytes + 0x7FF) / 0x800; }

int FindSectorIndex(s32 sector) {
    for (int i = 0; i < gStrmEntryCount; i++) {
        if (sector >= gStreamFiles[i].start && sector < gStreamFiles[i].end) {
            return i;
        }
    }
    return -1;
}

void InitStreamFile(void) {
    gStrmSectorCount = 0;
    gStrmEntryCount = 0;
    gStreamFileOpen = 1;
}

void StrmEnd(void) {
    gStreamFileOpen = 0;
    DebugPrint("StrmEnd: used %d of %d entries, %d sectors", gStrmEntryCount, 0x100, gStrmSectorCount);
}

int LoadStreamFile(const char* name) {
    for (int i = 0; i < gStrmEntryCount; i++) {
        if (strcasecmp(name, gStreamFiles[i].name) == 0) {
            return i;
        }
    }
    s32 f = LoadFileWithName(name);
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

void GetStreamFileOffsetAndSize(int idx, s32* start, s32* size) {
    StrmFile* e = &gStreamFiles[idx];
    *start = e->start;
    *size = e->size;
}

s32 ReadStreamSector(s32 sector, void* buf, s32 len) {
    int idx = FindSectorIndex(sector);
    if (idx < 0) {
        return -1;
    }
    StrmFile* e = &gStreamFiles[idx];
    s32 f = LoadFileWithName(e->name);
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

int fn_802E7544(int id) { return IsFileReadDone(id); }

void CloseStreamFile(s32 f) { FileClose(&f); }

}  // extern "C"
