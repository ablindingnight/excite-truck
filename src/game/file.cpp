// File handles for disc resources, HOME and streaming in Excite Race, Challenge, Versus and Tutorial.
// KernelInit clears 16 slots and creates the disc file system. LoadFileWithName returns the first free
// slot number on success, -1 on open failure. Running out of slots is fatal. FileClose frees the slot
// and sets the caller's id to -1. FileShutdown checks for open files before deleting the file system.
// FileReadBytes collects chunks and returns the count through the length pointer, or a negative read error.
// On a short read FileReadExact returns false and ReadFileBuffer panics. Stream reads advance the disc
// position when submitted. IsFileReadDone polls for completion.
// The nand: and sd: prefixes have no handlers here. InitSdFileSystem runs but gets a null pointer.
// GetFileSystem falls back to the disc, where FileCreate fails even for the startup log. GetFileSystemForPath
// falls back to a null writable file system. Save games go through rmemcard.cpp's NAND calls.
// Unused: directory searches (terrain editor), FilePrintf and WriteFileData (no output handle).
// fn_802E3D00 runs but does nothing.
// Talks to: kernel, filecd, res, homebtn, strmfile, log, sdmp3, sysconfig.
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "game/common.h"
#include "game/file.h"
#include "game/log.h"
#include "game/moduletag.h"

class File;

class FileSystem;

class FileFinder {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual s32 FindFirst(const char* pattern, char* name, s32 n);
    virtual s32 FindNext(s32 handle, char* name, s32 n);
    virtual void FindClose(s32 handle);
};

FileSystem* CreateFileDisk(void);  // disc file system

struct FileEntry {
    char name[0x20];  // offset 0x0: the file name (first 0x20 bytes)
    u8 used;          // offset 0x20: 1 while the slot is in use
    File* f;          // offset 0x24: the open file
};

FileSystem* gDiscFileSystem;  // disc
FileSystem* gWritableFileSystem;  // writable
FileSystem* gNandFileSystem;  // nand
FileSystem* gSdFileSystem;  // sd
struct FileTable {
    // Open file slots; a file's id is its index.
    FileEntry e[0x10];  // offset 0x0
    u8 pad[0x10];       // offset 0x280
};

FileTable gOpenFiles;

// True for a path that starts with "nand:".
int IsNandPath(const char* path) {
    const char* prefix = "nand:";
    return strncmp(path, prefix, strlen(prefix)) == 0;
}

// True for a path that starts with "sd:".
int IsPathOnSdCard(const char* path) {
    const char* prefix = "sd:";
    return strncmp(path, prefix, strlen(prefix)) == 0;
}

// The NAND or SD file system for a "nand:" or "sd:" path, if that file system exists; else NULL.
FileSystem* GetSpecialFileSystem(const char* path) {
    if (path && IsNandPath(path) && gNandFileSystem) {
        return gNandFileSystem;
    }
    if (path && IsPathOnSdCard(path) && gSdFileSystem) {
        return gSdFileSystem;
    }
    return NULL;
}

// The special file system for the path, else the disc.
FileSystem* GetFileSystem(const char* path) {
    FileSystem* fs = GetSpecialFileSystem(path);
    if (fs) {
        return fs;
    }
    return gDiscFileSystem;
}

// The special file system for the path, else the writable one.
FileSystem* GetFileSystemForPath(const char* path) {
    FileSystem* fs = GetSpecialFileSystem(path);
    if (fs) {
        return fs;
    }
    return gWritableFileSystem;
}

// Unused editor search helper. The default disc file system supplies no finder for directory scans.
FileFinder* GetDefaultFileFinder(void) { return GetFileSystem(NULL)->Finder(); }

// The slot for file id; panics on a bad file_id or a slot not in use. The range test lets 16 through, one past the
// 16 slots.
FileEntry* ValidateFileEntry(int id, const char* file, int line) {
    if (id < 0 || id == -1 || id > 0x10) {
        GamePanic("file: bad file_id %d (%s, %d)", id, file, line);
    }
    if (!gOpenFiles.e[id].used) {
        GamePanic("file: %d|%s not in use (%s, %d)", id, gOpenFiles.e[id].name, file, line);
    }
    return &gOpenFiles.e[id];
}

void ReportOpenFiles(void);

// Clears the open-file entries and calls CreateFileDisk only if gDiscFileSystem is null.
void FileInit(void) {
    memset(gOpenFiles.e, 0, sizeof(gOpenFiles.e));
    if (!gDiscFileSystem) {
        gDiscFileSystem = CreateFileDisk();
    }
}

// ShutdownSystems reports open files before deleting the disc
// file system and any writable file system.
void FileShutdown(void) {
    ReportOpenFiles();
    delete gDiscFileSystem;
    gDiscFileSystem = NULL;
    if (gWritableFileSystem) {
        delete gWritableFileSystem;
        gWritableFileSystem = NULL;
    }
}

// FileShutdown scans up to 16 slots and panics on the first open file, naming it.
void ReportOpenFiles(void) {
    for (int i = 0; i < 0x10; i++) {
        if (gOpenFiles.e[i].used) {
            GamePanic("file: %s still in use", gOpenFiles.e[i].name);
        }
    }
}

// Puts the file in the first free of the 16 slots and returns its number; a fatal error when all are in use.
int AddFileEntry(const char* name, File* file) {
    for (int i = 0; i < 0x10; i++) {
        if (!gOpenFiles.e[i].used) {
            gOpenFiles.e[i].used = 1;
            strncpy(gOpenFiles.e[i].name, name, sizeof(gOpenFiles.e[i].name));
            gOpenFiles.e[i].f = file;
            return i;
        }
    }
    GamePanic("file: too many files (%s)", name);
    return -1;
}

// Creates the file through GetFileSystem (so a plain name goes to the disc, which cannot create files); returns its
// number, or -1 on failure.
int FileCreate(const char* name) {
    File* file = GetFileSystem(name)->Create(name);
    if (file) {
        return AddFileEntry(name, file);
    }
    return -1;
}

// Opens the file through GetFileSystem; returns its number, or -1 on failure.
int LoadFileWithName(const char* name) {
    File* file = GetFileSystem(name)->Open(name);
    if (file) {
        return AddFileEntry(name, file);
    }
    return -1;
}

// Closes the file, frees its slot and sets *id to -1.
void FileClose(int* id) {
    FileEntry* entry = ValidateFileEntry(*id, "file.cpp", 228);
    File* file = entry->f;
    file->Disk()->Close(file);
    entry->f = NULL;
    entry->used = 0;
    *id = -1;
}

// Checks the file entry and returns the disc file's original byte length, independent of its read position.
s32 GetFileSize(int id) { return ValidateFileEntry(id, "file.cpp", 293)->f->Size(); }

void FileReadBytes(int id, void* buf, s32* len);

// Reads exactly len bytes, or panics.
void ReadFileBuffer(int id, void* buf, s32 len) {
    FileEntry* entry = ValidateFileEntry(id, "file.cpp", 304);
    s32 n = len;
    FileReadBytes(id, buf, &n);
    if (n != len) {
        GamePanic("file: can't read %d bytes from %s", len, entry->name);
    }
}

// Reads until a read returns 0 or less: the file ends, a read fails, or the 0-byte read that follows the last of the
// *len bytes; *len gets the count read (negative after a failed read).
void FileReadBytes(int id, void* buf, s32* len) {
    FileEntry* entry = ValidateFileEntry(id, "file.cpp", 322);
    s32 want = *len;
    s32 got = 0;
    while (want > 0) {
        s32 read_count = entry->f->Read(buf, want - got);
        if (read_count < 0) {
            got = read_count;
            break;
        }
        if (read_count <= 0) {
            break;
        }
        got += read_count;
        buf = (u8*)buf + read_count;
    }
    *len = got;
}

// Submits a DVD stream read at the current offset. Rejection panics. Acceptance advances the position before polling.
int ReadFileAsync(int id, void* buf, s32 len) { return ValidateFileEntry(id, "file.cpp", 350)->f->ReadAsync(buf, len); }

// Checks whether the disc command for this stream file has returned to status zero.
int IsFileReadDone(int id) { return ValidateFileEntry(id, "file.cpp", 364)->f->IsDone(); }

// True if all len bytes were read.
int FileReadExact(int id, void* buf, s32 len) {
    s32 n = len;
    FileReadBytes(id, buf, &n);
    return n == len;
}

// Sets the disc position from zero through file size inclusive. Out-of-range seeks fail without moving it.
int FileSeekToPosition(int id, s32 pos) { return ValidateFileEntry(id, "file.cpp", 427)->f->Seek(pos); }

// Unused: no output file opens. Writing through a disc handle would panic.
int WriteFileData(int id, const void* buf, s32 len) {
    return ValidateFileEntry(id, "file.cpp", 451)->f->Write(buf, len) == len;
}

// Unused: formats output for a file, or for the disc file system's Print when id is -666.
void FilePrintf(int id, const char* fmt, ...) {
    char buf[0x400];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    if (id != -666) {
        WriteFileData(id, buf, strlen(buf));
    } else if (GetFileSystem(NULL)) {
        GetFileSystem(NULL)->Print(buf);
    }
}

// Unused: the terrain editor's search would return -1 because the disc file system has no finder.
s32 FindFirstFile(const char* pattern, char* name, s32 n) {
    FileFinder* finder = GetDefaultFileFinder();
    if (finder) {
        return finder->FindFirst(pattern, name, n);
    }
    return -1;
}

// Unused: would advance the search for TocLib::Reload and LoadBrushFiles.
// A missing finder triggers a panic.
s32 FileFindNext(s32 handle, char* name, s32 n) {
    FileFinder* finder = GetDefaultFileFinder();
    if (finder) {
        return finder->FindNext(handle, name, n);
    }
    GamePanic("FileFindNext: not supported");
    return 0;
}

// Unused: would close the search handle for TocLib::Reload and LoadBrushFiles.
void FileFindClose(s32 handle) {
    FileFinder* finder = GetDefaultFileFinder();
    if (finder) {
        finder->FindClose(handle);
    } else {
        GamePanic("FileFindClose: not supported");
    }
}

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
// Empty hook at track preload, world shutdown and after a mapped window runs. UI setup always selects mode 1.
void fn_802E3D00(void) {}
}

// Opens the file through GetFileSystemForPath (so a plain name goes to the writable file system); -1 on failure.
int LoadFileFromSystem(const char* name) {
    FileSystem* fs = GetFileSystemForPath(name);
    if (fs) {
        File* file = fs->Open(name);
        if (file) {
            return AddFileEntry(name, file);
        }
    }
    return -1;
}

// Unused: a request to create a layout, sound list, world model or image file would return -1.
// The game has no writable file system for these paths, so it could not create the file.
int CreateFileFromName(const char* name) {
    FileSystem* fs = GetFileSystemForPath(name);
    if (fs) {
        File* file = fs->Create(name);
        if (file) {
            return AddFileEntry(name, file);
        }
    }
    return -1;
}

// Stores a null SD file system during MP3 setup. The factory supplies no file handler.
void InitSdFileSystem(void) { gSdFileSystem = CreateSdFileSystem(); }
