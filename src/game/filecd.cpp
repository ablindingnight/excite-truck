// Read-only Wii disc files. FileInit starts DVD services once for menus, Excite Race, Challenge, Versus and
// Tutorial. The same 16 file slots serve later races and replays. Close and failed opens return their slots.
// 1. For a blocking read, start up to 128 KiB into a shared buffer and run KeepSystemAlive while waiting.
//    Copy just the requested bytes that fit after alignment. FileReadBytes repeats for the rest.
// 2. For streaming, strmfile.cpp reads straight into the caller's buffer. The file position advances at submission.
//    res.cpp checks for DVD status zero before using the data.
// Creating log.log fails here. Save data goes through rmemcard.cpp to NAND.
// Talks to: file, strmfile, res, sysupdate, log, DVD.
#include "game/file.h"
#include <string.h>
#include "game/common.h"
#include "game/sysupdate.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/DVD/dvd.h>
#include <revolution/DVD/dvdfs.h>
#include <revolution/OS/OSError.h>
#include <revolution/VI/vi.h>

extern u8 gDiscReadBuffer[0x20000];  // read buffer

namespace {
// Read is compiled without the global optimizer: its test of sync, which is always 0, is still in the game's code.
// In-class definitions use the setting at the closing brace, so the pragmas surround the whole class.
#pragma push
#pragma global_optimizer off
class FileCD : public File {
public:
    // FileDisk::OpenCD uses this to trim the path and open the file on DVD.
    // The saved size stays zero if DVDOpen fails.
    FileCD(FileSystem* disk, const char* name) {
        this->disk = disk;
        if (strncmp(name, ".\\", 2) == 0) {
            name += 2;
        }
        if (*name == '\\') {
            name++;
        }
        strcpy(this->name, name);
        memset(&info, 0, sizeof(info));
        pos = 0;
        size = 0;
        char path[0x100];
        strcpy(path, this->name);
        open = DVDOpen(path, &info) != 0;
        if (open) {
            size = info.size;
        }
    }
    // Closes the DVD file only if it opened and calls DebugPrint if the close fails.
    virtual ~FileCD(void) {
        if (open && !DVDClose(&info)) {
            DebugPrint("filecd: error closing file %s", name);
        }
    }
    // Moves to position (0 up to the file size); returns 0 otherwise.
    virtual int Seek(s32 position) {
        if (position >= 0 && position <= size) {
            pos = position;
            return 1;
        }
        return 0;
    }
    // Returns the DVD length cached at open for GetFileSize. The append path that would seek there is unused.
    virtual s32 Size(void) { return size; }
    // Gives FileClose the disc file system responsible for deleting this open file.
    virtual FileSystem* Disk(void) { return disk; }
    // Start at the previous multiple of 4 and round the transfer up to 32 bytes, capped at 0x20000 including
    // the leading bytes to skip. Unused: the synchronous branch (sync stays zero) and drive-status retry
    // (DVDReadAsyncPrio returns 1). A zero-length request returns 0 without touching the drive.
    virtual s32 Read(void* dst, s32 len) {
        if (len == 0) {
            return 0;
        }
        s32 aligned = pos & ~3;
        s32 skip = pos - aligned;
        s32 n = (len + skip + 0x1F) & ~0x1F;  // round up to 32 bytes
        if (n > 0x20000) {
            n = 0x20000;
        }
        s32 got;
        int sync = 0;
        for (;;) {
            if (sync) {
                got = DVDReadPrio(&info, gDiscReadBuffer, n, aligned, 2);
            } else {
                got = DVDReadAsyncPrio(&info, gDiscReadBuffer, n, aligned, NULL, 2);
                if (got > 0) {
                    for (;;) {
                        if (DVDGetCommandBlockStatus(&info.block) == 0) {
                            break;
                        }
                        KeepSystemAlive();
                    }
                    got = n;
                }
            }
            if (got >= 0) {
                break;
            }
            s32 drive_status = DVDGetDriveStatus();
            if (drive_status == 0) {
                break;
            }
            OSReport("filecd: DVD status = %d\n", drive_status);
            VIFlush();
            VIWaitForRetrace();
        }
        s32 cnt = got - skip;
        if (cnt > len) {
            cnt = len;
        }
        if (cnt > 0) {
            memcpy(dst, gDiscReadBuffer + skip, cnt);
            pos += cnt;
            return cnt;
        }
        if (cnt == 0) {
            return 0;
        }
        return -1;
    }
    // Advance before completion. Unused: the failure panic, since DVDReadAsyncPrio returns 1.
    virtual int ReadAsync(void* dst, s32 len) {
        if (DVDReadAsyncPrio(&info, dst, len, pos, NULL, 2) <= 0) {
            GamePanic("filecd: DVDRead fails!");
        }
        pos += len;
        return 1;
    }
    // Reports completion only for DVD status zero. A busy or error status returns false.
    virtual int IsDone(void) { return DVDGetCommandBlockStatus(&info.block) == 0; }
    // Unused because no output file opens. A disc write would call GamePanic and never return.
    virtual s32 Write(const void* src, s32 len) {
        GamePanic("filecd: write not supported (%s)", name);
        return -1;
    }
    // Unused position query. Would include bytes requested by an asynchronous read even before it finishes.
    virtual s32 Tell(void) { return pos; }
    // Unused relative seek. Adds the signed offset to the current position and lets Seek check the bounds.
    virtual int Skip(s32 n) { return Seek(pos + n); }
    // Unused flush operation on a read-only disc file. It submits no DVD command.
    virtual void Flush(void) {}
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);

    DVDFileInfo info;  // offset 0x4
    // The path given to DVDOpen: the name without a leading ".\" or "\".
    char name[0x40];   // offset 0x40
    u8 open;           // offset 0x80
    // File length in bytes; 0 if DVDOpen failed.
    s32 size;          // offset 0x84
    // Read position in bytes; ReadAsync moves it on before the read is done.
    s32 pos;           // offset 0x88
    FileSystem* disk;  // offset 0x8C
};
#pragma pop

class FileDisk : public FileSystem {
public:
    // Starts DVD services, marks the disk ready and reports startup.
    FileDisk(void) {
        DVDInit();
        ok = 1;
        OSReport("filecd: started DVD services");
    }
    // Unused in normal play. Destroying the disc file system would do no extra DVD cleanup.
    virtual ~FileDisk(void) {}
    // Returns null because the disc file system does not support file creation.
    virtual File* Create(const char* name) {
        DebugPrint("filecd: create not supported (%s)", name);
        return NULL;
    }
    // Tries to open an existing disc file and returns null if the DVD open fails.
    virtual File* Open(const char* name) { return OpenCD(name); }
    // Unused disc hook. Would return null without logging the unsupported request because DebugPrint is silent.
    virtual File* OpenWrite(const char* name) {
        DebugPrint("filecd: open writable not supported (%s)", name);
        return NULL;
    }
    // Unused: no append caller. Would seek to the end on a successful open but return null without closing.
    virtual File* OpenAppend(const char* name) {
        FileCD* file = OpenCD(name);
        if (file) {
            file->Seek(file->Size());
        }
        return NULL;
    }
    // Deletes the disc file so its destructor closes the DVD handle and its pool slot becomes reusable.
    virtual void Close(File* f) { delete f; }
    // Unused report route for FilePrintf handle -666. Would pass the supplied text to OSReport as a string.
    virtual void Print(const char* text) { OSReport("%s", text); }
    static void* operator new(size_t size, const char* tag);
    static void operator delete(void* p);
    // Opens a file on the disc (a leading ".\" or "\" is dropped from the name); NULL when DVDOpen fails.
    FileCD* OpenCD(const char* name) {
        FileCD* file = new ("fdo") FileCD(this, name);
        if (file->open) {
            return file;
        }
        delete file;
        return NULL;
    }

    // Always 1, so CreateFileDisk never returns NULL for it.
    u8 ok;  // offset 0x4
};


}  // namespace

struct FileNode {
    u8 used;        // offset 0x0
    // Room for one FileCD; it starts at offset 1, so the object need not be 4-byte aligned.
    u8 data[sizeof(FileCD)];  // offset 0x1
};

u8 gFileDiskStorage[sizeof(FileDisk)];
void* gFileAllocFailReturn;
u8 gDiscReadBuffer[0x20000];  // read buffer
FileNode gFileNodes[0x10];

// Uses the static FileDisk buffer for the disc file system, ignoring the allocation size and tag.
void* FileDisk::operator new(size_t size, const char* tag) { return gFileDiskStorage; }

// Unused in normal play. A delete would leave the disc file system's static storage in place.
void FileDisk::operator delete(void* p) {}

// File objects come from a fixed table of 16.
void* FileCD::operator new(size_t size, const char* tag) {
    for (int i = 0; i < 0x10; i++) {
        if (!gFileNodes[i].used) {
            gFileNodes[i].used = 1;
            return gFileNodes[i].data;
        }
    }
    GamePanic("filecd: out of nodes (%s)", tag);
    return gFileAllocFailReturn;
}

// FileDisk frees a slot on close or a failed open. A pointer that
// matches none of the sixteen slots triggers a panic.
void FileCD::operator delete(void* p) {
    for (int i = 0; i < 0x10; i++) {
        if (p == gFileNodes[i].data) {
            gFileNodes[i].used = 0;
            return;
        }
    }
    GamePanic("FileDisk: can't find node 0x%p", p);
}

// Creates the disc file system for FileInit, discarding it and returning null if setup fails.
FileSystem* CreateFileDisk(void) {
    FileDisk* disk = new ("fds") FileDisk;
    if (disk->ok) {
        return disk;
    }
    delete disk;
    return NULL;
}

