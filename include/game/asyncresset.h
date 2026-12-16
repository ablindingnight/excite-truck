#ifndef GAME_ASYNCRESSET_H
#define GAME_ASYNCRESSET_H
#include "game/resourceset.h"

class AsyncResourceSet {
public:
    inline AsyncResourceSet(s32 size, const char* name);
    inline ~AsyncResourceSet(void);
    static void* operator new(size_t size, const char* name);
    static void operator delete(void* p);

    inline void Stop(void);
    // Opens the file's sector into the buffer and starts the set.
    inline int Open(const char* name, char* path);
    inline int Begin(const char* name);

    int Restart(const char* name);
    int StartLoad(const char* name);
    void Reset(void);
    static void CopyHeader(ResSetHeader* dest, const ResSetHeader* src);
    int Ready(void);
    void Finish(void);
    void Update(void);
    int Status(void);
    int Reload(const char* name);

    s32 deadline;     // offset 0x0
    ResourceSet set;  // offset 0x4
    s32 handle;       // offset 0xB4
    s32 state;        // offset 0xB8
    s32 tries;        // offset 0xBC
    s32 fileSize;     // offset 0xC0
    s32 unkC4;
    u8* buf;          // offset 0xC8
    s32 bufSize;      // offset 0xCC
};

#endif
