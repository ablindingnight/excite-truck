#ifndef GAME_FILE_H
#define GAME_FILE_H
// file.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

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

#endif
