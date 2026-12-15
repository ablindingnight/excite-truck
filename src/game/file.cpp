// Files (0x802E321C-0x802E3DF8, file.cpp): the file id table over the file systems (the disc, and
// "nand:"/"sd:" paths on their own file systems), with reads, writes, printf and directory search.
// Names are guesses apart from the file name and messages.
// Talks to: filecd (disc) and the NAND and SD layers; used by res and the save code.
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
    virtual s32 FindFirst(void* a, void* b, void* c);
    virtual s32 FindNext(void* a, void* b, void* c);
    virtual void FindClose(void* a);
};

class File {
public:
    virtual s32 Read(void* dst, s32 len) = 0;
    virtual s32 Write(const void* src, s32 len) = 0;
    virtual int ReadAsync(void* dst, s32 len) = 0;
    virtual int IsDone(void) = 0;
    virtual s32 Size(void) = 0;
    virtual s32 Tell(void) = 0;
    virtual int Seek(s32 pos) = 0;
    virtual int Skip(s32 n) = 0;
    virtual void Flush(void) = 0;
    virtual FileSystem* Disk(void) = 0;
    virtual ~File(void);
};

class FileSystem {
public:
    virtual ~FileSystem(void);
    virtual File* Create(const char* name) = 0;
    virtual File* Open(const char* name) = 0;
    virtual File* OpenWrite(const char* name) = 0;
    virtual File* OpenAppend(const char* name) = 0;
    virtual void Close(File* f) = 0;
    virtual void Print(const char* s) = 0;
    virtual FileFinder* Finder(void);
};

extern "C" {
FileSystem* CreateFileDisk(void);  // disc file system
}

struct FileEntry {
    char name[0x20];  // offset 0x0
    u8 used;          // offset 0x20
    File* f;          // offset 0x24
};

FileSystem* gDiscFileSystem;  // disc
FileSystem* gWritableFileSystem;  // writable
FileSystem* gNandFileSystem;  // nand
FileSystem* gSdFileSystem;  // sd
struct FileTable {
    FileEntry e[0x10];  // offset 0x0
    u8 pad[0x10];       // offset 0x280
};

FileTable gOpenFiles;

extern "C" {

int IsNandPath(const char* path) {
    const char* prefix = "nand:";
    return strncmp(path, prefix, strlen(prefix)) == 0;
}

int IsPathOnSdCard(const char* path) {
    const char* prefix = "sd:";
    return strncmp(path, prefix, strlen(prefix)) == 0;
}

FileSystem* GetSpecialFileSystem(const char* path) {
    if (path && IsNandPath(path) && gNandFileSystem) {
        return gNandFileSystem;
    }
    if (path && IsPathOnSdCard(path) && gSdFileSystem) {
        return gSdFileSystem;
    }
    return NULL;
}

FileSystem* GetFileSystem(const char* path) {
    FileSystem* fs = GetSpecialFileSystem(path);
    if (fs) {
        return fs;
    }
    return gDiscFileSystem;
}

FileSystem* GetFileSystemForPath(const char* path) {
    FileSystem* fs = GetSpecialFileSystem(path);
    if (fs) {
        return fs;
    }
    return gWritableFileSystem;
}

FileFinder* GetDefaultFileFinder(void) { return GetFileSystem(NULL)->Finder(); }

}  // extern "C"

FileFinder* FileSystem::Finder(void) { return NULL; }

extern "C" {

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

void FileInit(void) {
    memset(gOpenFiles.e, 0, sizeof(gOpenFiles.e));
    if (!gDiscFileSystem) {
        gDiscFileSystem = CreateFileDisk();
    }
}

void FileShutdown(void) {
    ReportOpenFiles();
    delete gDiscFileSystem;
    gDiscFileSystem = NULL;
    if (gWritableFileSystem) {
        delete gWritableFileSystem;
        gWritableFileSystem = NULL;
    }
}

void ReportOpenFiles(void) {
    for (int i = 0; i < 0x10; i++) {
        if (gOpenFiles.e[i].used) {
            GamePanic("file: %s still in use", gOpenFiles.e[i].name);
        }
    }
}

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

int FileCreate(const char* name) {
    File* file = GetFileSystem(name)->Create(name);
    if (file) {
        return AddFileEntry(name, file);
    }
    return -1;
}

int LoadFileWithName(const char* name) {
    File* file = GetFileSystem(name)->Open(name);
    if (file) {
        return AddFileEntry(name, file);
    }
    return -1;
}

void FileClose(int* id) {
    FileEntry* entry = ValidateFileEntry(*id, "file.cpp", 228);
    File* file = entry->f;
    file->Disk()->Close(file);
    entry->f = NULL;
    entry->used = 0;
    *id = -1;
}

s32 GetFileSize(int id) { return ValidateFileEntry(id, "file.cpp", 293)->f->Size(); }

void FileReadBytes(int id, void* buf, s32* len);

void ReadFileBuffer(int id, void* buf, s32 len) {
    FileEntry* entry = ValidateFileEntry(id, "file.cpp", 304);
    s32 n = len;
    FileReadBytes(id, buf, &n);
    if (n != len) {
        GamePanic("file: can't read %d bytes from %s", len, entry->name);
    }
}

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

int ReadFileAsync(int id, void* buf, s32 len) { return ValidateFileEntry(id, "file.cpp", 350)->f->ReadAsync(buf, len); }

int IsFileReadDone(int id) { return ValidateFileEntry(id, "file.cpp", 364)->f->IsDone(); }

int FileReadExact(int id, void* buf, s32 len) {
    s32 n = len;
    FileReadBytes(id, buf, &n);
    return n == len;
}

int FileSeekToPosition(int id, s32 pos) { return ValidateFileEntry(id, "file.cpp", 427)->f->Seek(pos); }

int WriteFileData(int id, const void* buf, s32 len) {
    return ValidateFileEntry(id, "file.cpp", 451)->f->Write(buf, len) == len;
}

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

s32 FindFirstFile(void* a, void* b, void* c) {
    FileFinder* finder = GetDefaultFileFinder();
    if (finder) {
        return finder->FindFirst(a, b, c);
    }
    return -1;
}

s32 FileFindNext(void* a, void* b, void* c) {
    FileFinder* finder = GetDefaultFileFinder();
    if (finder) {
        return finder->FindNext(a, b, c);
    }
    GamePanic("FileFindNext: not supported");
    return 0;
}

void FileFindClose(void* a) {
    FileFinder* finder = GetDefaultFileFinder();
    if (finder) {
        finder->FindClose(a);
    } else {
        GamePanic("FileFindClose: not supported");
    }
}

void fn_802E3D00(void) {}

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

void InitSdFileSystem(void) { gSdFileSystem = CreateSdFileSystem(); }

}  // extern "C"
