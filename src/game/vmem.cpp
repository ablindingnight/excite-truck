// Virtual memory buffer: a heap block handed out by offset, plus a bounded string copy.
#include "game/mem.h"
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/vmem.h"

// Records the requested byte count and allocates that many bytes for the virtual memory buffer.
inline VirtualMemory::VirtualMemory(int n) {
    size = n;
    buf = new ("vmem_buf") u8[n];
    DebugPrint("VirtualMemory: %d K", n / 1024);
}

// C name: still address names (fn_XXXXXXXX); they can switch once they have real names.
extern "C" {
// Does nothing; UpdatePhysicsState calls it with 1 at the start of each step.
void fn_802E4C14(int) {}

// Does nothing; RunPhysicsTicks calls it with 1 and FinishVideoFrame with 0.
void fn_802E4C18(int) {}
}

// Allocates a VirtualMemory of n bytes; VirtualMemoryCreate is its only caller.
VirtualMemory* AllocateVirtualMemory(int n) { return new ("vmem") VirtualMemory(n); }

// Makes a VirtualMemory heap (AllocateVirtualMemory); FramePool::Initialize makes the replay heap with it.
VirtualMemory* VirtualMemoryCreate(int n) { return AllocateVirtualMemory(n); }

// Copies the resource name into the sector lookup's 260-byte path buffer, reserving the last byte for termination.
void CopyStringWithLimit(char* dst, const char* src, int n) {
    SafeStrCopy(dst, src, n);
}

// Unused: only HandleDebugInput calls it, and LOD debug mode 4 is never selected. Does nothing.
void OnDebugCarLightRead(void) {}

// Deletes the byte array, clears the buffer pointer and sets the recorded size to zero.
VirtualMemory::~VirtualMemory(void) {
    delete[] buf;
    buf = 0;
    size = 0;
}

// Unused: only ProcessReplayData locks frames, and packet playback never runs. Returns Addr(offset); flags unread.
u8* VirtualMemory::Lock(int offset, int flags) { return Addr(offset); }

// Unused: only Lock calls it, and nothing reaches Lock. The buffer address at offset, unchecked.
u8* VirtualMemory::Addr(int offset) { return buf + offset; }

// Unused: only ProcessReplayData unlocks frames, and packet playback never runs. Does nothing.
void VirtualMemory::Unlock(int offset) {}

// Does nothing; FramePool::Reset calls it as the replay pool is set up.
void VirtualMemory::Reset(void) {}

// Unused: nothing calls the heap's vf1C slot. Returns 1.
int VirtualMemory::vf1C(void) { return 1; }
