#ifndef GAME_FILE_H
#define GAME_FILE_H
// File and file system interfaces. file.cpp manages the handles. sysconfig.cpp supplies CreateSdFileSystem.
#include "game/common.h"

class FileFinder;
class FileSystem;

// The file interface: all pure apart from the empty destructor.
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
    // Leaves closing an open disc file to FileCD when the file is deleted.
    virtual ~File(void) {}
};

// File access by path. Without a NAND or SD handler for the path, GetFileSystem returns the disc file system.
// GetFileSystemForPath returns gWritableFileSystem instead, which stays null.
class FileSystem {
public:
    // Checks nothing on destruction. Before deletion FileShutdown calls GamePanic on the first open file.
    virtual ~FileSystem(void) {}
    virtual File* Create(const char* name) = 0;
    virtual File* Open(const char* name) = 0;
    virtual File* OpenWrite(const char* name) = 0;
    virtual File* OpenAppend(const char* name) = 0;
    virtual void Close(File* f) = 0;
    virtual void Print(const char* s) = 0;
    // Returns no directory finder, so the default disc search fails at FindFirstFile with -1.
    virtual class FileFinder* Finder(void) { return NULL; }
};

void FileInit(void);
void FileShutdown(void);
int FileCreate(const char* name);
int LoadFileWithName(const char* name);
void FileClose(int* id);
s32 GetFileSize(int id);
void ReadFileBuffer(int id, void* buf, s32 len);
int ReadFileAsync(int id, void* buf, s32 len);
int IsFileReadDone(int id);
int FileSeekToPosition(int id, s32 pos);
int WriteFileData(int id, const void* buf, s32 len);
void FilePrintf(int id, const char* fmt, ...);

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
void fn_802E3D00(void);
}

int LoadFileFromSystem(const char* name);
int CreateFileFromName(const char* name);
int FileReadExact(int id, void* buf, s32 len);
s32 FindFirstFile(const char* pattern, char* name, s32 n);
s32 FileFindNext(s32 handle, char* name, s32 n);
void FileFindClose(s32 handle);
void InitSdFileSystem(void);
FileSystem* CreateSdFileSystem(void);

#endif
