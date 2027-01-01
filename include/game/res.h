#ifndef GAME_RES_H
#define GAME_RES_H
// Archive loading, file requests and streaming for menus and races.
#include "game/common.h"

class AsyncResource;

struct ResEntry;
class ResourceSet;

// Video setup reserves pairs of buffers for animation files. The US game leaves them empty.

struct StreamBuf;

int InitializeTocLib(void);
void LoadResourceSetNow(const char* name);
void ResourceSetForget(const char* name);
void ReloadTocLibrary(void);
int ResourceExists(const char* name);
void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
void ForEachResourceInSet(int (*cb)(ResEntry*, u32, ResourceSet*, void*), void* arg, const char* setName);
int ReleaseResource(void* res);
int ReleaseResourceWithCallback(void* p, void (*cb)(void*, void*), void* arg);
void ResourceEnd(void);
AsyncResource* ResourceGetStream(const char* name, u32 type, u32* info);
void DeleteAsyncResource(AsyncResource* resource);
void QueueResourceSet(const char* name);
void ReleaseResourceSet(const char* name);
void WaitForResourceSet(const char* name);
int IsResourceSetLoaded(const char* name);
void WaitForAsyncResourceSet(const char* name);
StreamBuf* CreateResourceStreamBuf(s32 size);
void FreeResourceStreamBuf(StreamBuf* stream);
int OpenStreamBuf(StreamBuf* stream, const char* name, u32 type, u32* info);
s32 GetStreamBufPosition(StreamBuf* stream);
void UpdateStreamBuf(StreamBuf* stream);
int ReadStreamBuf(StreamBuf* stream, void* dst, s32 bytes);
const char* GetResourceName(void* data);

#endif
