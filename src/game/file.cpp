// Files (0x802E321C-0x802E3DF8, file.cpp): the file id table over the file systems (the disc, and
// "nand:"/"sd:" paths on their own file systems), with reads, writes, printf and directory search.
// Names are guesses apart from the file name and messages.
// Talks to: filecd (disc) and the NAND and SD layers; used by res and the save code.
#include <stdarg.h>
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
size_t strlen(const char* s);
int strncmp(const char* a, const char* b, size_t n);
char* strncpy(char* dst, const char* src, size_t n);
void* memset(void* dst, int c, size_t n);
int vsprintf(char* buf, const char* fmt, va_list args);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
}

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
FileSystem* fn_802E98C8(void);  // SD file system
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

int AddFileEntry(const char* name, File* f) {
    for (int i = 0; i < 0x10; i++) {
        if (!gOpenFiles.e[i].used) {
            gOpenFiles.e[i].used = 1;
            strncpy(gOpenFiles.e[i].name, name, sizeof(gOpenFiles.e[i].name));
            gOpenFiles.e[i].f = f;
            return i;
        }
    }
    GamePanic("file: too many files (%s)", name);
    return -1;
}

int FileCreate(const char* name) {
    File* f = GetFileSystem(name)->Create(name);
    if (f) {
        return AddFileEntry(name, f);
    }
    return -1;
}

int LoadFileWithName(const char* name) {
    File* f = GetFileSystem(name)->Open(name);
    if (f) {
        return AddFileEntry(name, f);
    }
    return -1;
}

void FileClose(int* id) {
    FileEntry* e = ValidateFileEntry(*id, "file.cpp", 228);
    File* f = e->f;
    f->Disk()->Close(f);
    e->f = NULL;
    e->used = 0;
    *id = -1;
}

s32 GetFileSize(int id) { return ValidateFileEntry(id, "file.cpp", 293)->f->Size(); }

void FileReadBytes(int id, void* buf, s32* len);

void ReadFileBuffer(int id, void* buf, s32 len) {
    FileEntry* e = ValidateFileEntry(id, "file.cpp", 304);
    s32 n = len;
    FileReadBytes(id, buf, &n);
    if (n != len) {
        GamePanic("file: can't read %d bytes from %s", len, e->name);
    }
}

void FileReadBytes(int id, void* buf, s32* len) {
    FileEntry* e = ValidateFileEntry(id, "file.cpp", 322);
    s32 want = *len;
    s32 got = 0;
    while (want > 0) {
        s32 r = e->f->Read(buf, want - got);
        if (r < 0) {
            got = r;
            break;
        }
        if (r <= 0) {
            break;
        }
        got += r;
        buf = (u8*)buf + r;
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
    FileFinder* f = GetDefaultFileFinder();
    if (f) {
        return f->FindFirst(a, b, c);
    }
    return -1;
}

s32 FileFindNext(void* a, void* b, void* c) {
    FileFinder* f = GetDefaultFileFinder();
    if (f) {
        return f->FindNext(a, b, c);
    }
    GamePanic("FileFindNext: not supported");
    return 0;
}

void FileFindClose(void* a) {
    FileFinder* f = GetDefaultFileFinder();
    if (f) {
        f->FindClose(a);
    } else {
        GamePanic("FileFindClose: not supported");
    }
}

void fn_802E3D00(void) {}

int LoadFileFromSystem(const char* name) {
    FileSystem* fs = GetFileSystemForPath(name);
    if (fs) {
        File* f = fs->Open(name);
        if (f) {
            return AddFileEntry(name, f);
        }
    }
    return -1;
}

int CreateFileFromName(const char* name) {
    FileSystem* fs = GetFileSystemForPath(name);
    if (fs) {
        File* f = fs->Create(name);
        if (f) {
            return AddFileEntry(name, f);
        }
    }
    return -1;
}

void InitSdFileSystem(void) { gSdFileSystem = fn_802E98C8(); }

}  // extern "C"
