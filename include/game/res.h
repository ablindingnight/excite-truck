#ifndef GAME_RES_H
#define GAME_RES_H
// res.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class AsyncResource;
#endif

struct ResEntry;
class ResourceSet;

#ifdef __cplusplus
extern "C" {
#endif

int ResourceExists(const char* name);
void*ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
int ReleaseResource(void* res);
void ResourceSetForget(const char* name);
void LoadResourceSetNow(const char* name);
void ForEachResourceInSet(int (*cb)(ResEntry*, u32, ResourceSet*, void*), void* arg, const char* setName);

#ifdef __cplusplus
}
#endif

// res.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

void WaitForResourceSet(const char* name);
void QueueResourceSet(const char* name);
void ReleaseResourceSet(const char* name);
void WaitForAsyncResourceSet(const char* name);
int IsResourceSetLoaded(const char* name);

#ifdef __cplusplus
}
#endif

struct StreamBuf;
extern "C" {
StreamBuf* CreateResourceStreamBuf(s32 size);
void FreeResourceStreamBuf(StreamBuf* stream);
int OpenStreamBuf(StreamBuf* stream, const char* name, u32 type, u32* info);
s32 GetStreamBufPosition(StreamBuf* stream);
void UpdateStreamBuf(StreamBuf* stream);
int ReadStreamBuf(StreamBuf* stream, void* dst, s32 bytes);
}


#ifdef __cplusplus
extern "C" {
#endif
void DeleteAsyncResource(AsyncResource* resource);
AsyncResource* ResourceGetStream(const char* name, u32 type, u32* info);
int InitializeTocLib(void);
void ReloadTocLibrary(void);
void ResourceEnd(void);
#ifdef __cplusplus
}
#endif

#endif
