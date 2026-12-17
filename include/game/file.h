#ifndef GAME_FILE_H
#define GAME_FILE_H
// file.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class FileFinder;
class FileSystem;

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
    virtual ~File(void) {}
};

class FileSystem {
public:
    virtual ~FileSystem(void) {}
    virtual File* Create(const char* name) = 0;
    virtual File* Open(const char* name) = 0;
    virtual File* OpenWrite(const char* name) = 0;
    virtual File* OpenAppend(const char* name) = 0;
    virtual void Close(File* f) = 0;
    virtual void Print(const char* s) = 0;
    virtual class FileFinder* Finder(void);
};

#ifdef __cplusplus
class FileSystem;
extern "C" {
#endif

FileSystem* CreateSdFileSystem(void);
void FileClose(int* id);
int CreateFileFromName(const char* name);
void FilePrintf(int id, const char* fmt, ...);
int LoadFileWithName(const char* name);
s32 GetFileSize(int id);
void ReadFileBuffer(int id, void* buf, s32 len);
int ReadFileAsync(int id, void* buf, s32 len);
int FileSeekToPosition(int id, s32 pos);
int WriteFileData(int id, const void* buf, s32 len);
void fn_802E3D00(void);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
int FileCreate(const char* name);
void FileInit(void);
void FileShutdown(void);
void InitSdFileSystem(void);
int IsFileReadDone(int id);
int LoadFileFromSystem(const char* name);
#ifdef __cplusplus
}
#endif

#endif
