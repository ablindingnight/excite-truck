#ifndef GAME_VMEM_H
#define GAME_VMEM_H
// Storage for physics snapshots the game never takes. The game calls this storage "VirtualMemory".
#include "game/common.h"

// Race setup reserves this space for the replay queue.
// Unused: the game would find a snapshot by counting bytes from the start of this space.
class VirtualMemory {
public:
    VirtualMemory(int n);
    virtual ~VirtualMemory(void);
    virtual u8* Lock(int offset, int flags);  // the flags are not used here
    virtual u8* Addr(int offset);
    virtual void Unlock(int offset);
    virtual void Reset(void);
    virtual int vf1C(void);
    // Owned byte array. Addr adds the requested byte offset directly, with no bounds check.
    u8* buf;   // offset 0x4
    // The replay heap records 0x5000 bytes at creation. Address lookup adds the offset without consulting this count.
    s32 size;  // offset 0x8
};

VirtualMemory* AllocateVirtualMemory(int n);
VirtualMemory* VirtualMemoryCreate(int n);
// C name: still address names (fn_XXXXXXXX); they can switch once they have real names.
extern "C" {
void fn_802E4C18(int);
void fn_802E4C14(int);
}
void CopyStringWithLimit(char* dst, const char* src, int n);

#endif
