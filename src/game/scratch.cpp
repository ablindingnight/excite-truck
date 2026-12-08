// 16K scratch buffer (0x801293B4-0x80129400): a shared save/restore area. Names are guesses.
#include "game/common.h"

extern "C" {
void* memcpy(void* dst, const void* src, size_t n);
}

ModuleTag lbl_8055DFB8;
u8 gScratchMemory[0x4000];
s32 lbl_8055DFC0;
u8* gScratchBuffer;

extern "C" {

void InitScratchBuffer(void) { gScratchBuffer = gScratchMemory; }

void fn_801293C4(void) {}

void SetScratchOwner(s32 owner) { lbl_8055DFC0 = owner; }

void fn_801293D0(void) { lbl_8055DFC0 = 0; }

void CopyCourseData(void* dst) { memcpy(dst, gScratchBuffer, 0x4000); }

void CopyTextureData(const void* src) { memcpy(gScratchBuffer, src, 0x4000); }

}  // extern "C"
