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
void fn_802E4C14(int) {}

void fn_802E4C18(int) {}
}

VirtualMemory* AllocateVirtualMemory(int n) { return new ("vmem") VirtualMemory(n); }

VirtualMemory* VirtualMemoryCreate(int n) { return AllocateVirtualMemory(n); }

// Copies the resource name into the sector lookup's 260-byte path buffer, reserving the last byte for termination.
void CopyStringWithLimit(char* dst, const char* src, int n) {
    SafeStrCopy(dst, src, n);
}

void OnDebugCarLightRead(void) {}

// Deletes the byte array, clears the buffer pointer and sets the recorded size to zero.
VirtualMemory::~VirtualMemory(void) {
    delete[] buf;
    buf = 0;
    size = 0;
}

u8* VirtualMemory::Lock(int offset, int flags) { return Addr(offset); }

u8* VirtualMemory::Addr(int offset) { return buf + offset; }

void VirtualMemory::Unlock(int offset) {}

void VirtualMemory::Reset(void) {}

int VirtualMemory::vf1C(void) { return 1; }
