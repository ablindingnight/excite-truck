#ifndef GAME_PTRINT_H
#define GAME_PTRINT_H

// PtrInt: an integer that holds a pointer. The game kept some pointers in s32 variables and converts them at each
// use. PtrInt is s32 on the Wii and pointer-sized on the PC (a 64-bit pointer does not fit in an s32).
// Cast through PtrInt, never through s32/u32, when such a variable stores or compares a pointer.
#ifdef __MWERKS__
#include "types.h"
typedef s32 PtrInt;
typedef u32 UPtrInt;  // the unsigned form (for pointer compares written as (u32)p == (u32)q)
#else
#include <stdint.h>
typedef intptr_t PtrInt;
typedef uintptr_t UPtrInt;
#endif

#endif
