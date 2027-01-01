// Race setup reserves 20 KiB for snapshots of the physics simulation. The game never writes or plays back
// these snapshots, even with snapshot storage enabled after the race. Retry, Restart and replay keep the buffer
// until race cleanup frees it. Choosing View Replay runs the race again from controls recorded separately.
// This file also copies a resource name before the game looks up its location on disc. The copy keeps up to
// 259 bytes of the name and adds a terminating zero.
// Talks to: physreplay, res, physics, phystask, vidsetup.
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
// Runs but does nothing: the game ignores the value it sends at the start of each physics update.
void fn_802E4C14(int) {}

// Runs but does nothing: the game ignores both signals, one before counting physics steps and one at frame end.
void fn_802E4C18(int) {}
}

// Allocates a VirtualMemory of n bytes; VirtualMemoryCreate is its only caller.
VirtualMemory* AllocateVirtualMemory(int n) { return new ("vmem") VirtualMemory(n); }

// Reserves the byte buffer for physics snapshots when the game sets up the replay queue.
VirtualMemory* VirtualMemoryCreate(int n) { return AllocateVirtualMemory(n); }

// Copies the resource name into the sector lookup's 260-byte path buffer, reserving the last byte for termination.
void CopyStringWithLimit(char* dst, const char* src, int n) {
    SafeStrCopy(dst, src, n);
}

// Unused: the game never selects the detail level debug screen. This would do nothing after a light check.
void OnDebugCarLightRead(void) {}

// Deletes the byte array, clears the buffer pointer and sets the recorded size to zero.
VirtualMemory::~VirtualMemory(void) {
    delete[] buf;
    buf = 0;
    size = 0;
}

// Unused: the game would locate a snapshot by its byte offset alone, ignoring the extra read options.
u8* VirtualMemory::Lock(int offset, int flags) { return Addr(offset); }

// Unused: the snapshot reader would add the byte offset to the buffer address without checking the bounds.
u8* VirtualMemory::Addr(int offset) { return buf + offset; }

// Unused: releasing a physics snapshot would do nothing.
void VirtualMemory::Unlock(int offset) {}

// Runs but does nothing: setting up the snapshot queue leaves the contents of the byte buffer alone.
void VirtualMemory::Reset(void) {}

// Unused: the game never asks for this number. The answer would always be one.
int VirtualMemory::vf1C(void) { return 1; }
