#ifndef GAME_IDENT_H
#define GAME_IDENT_H
// ident.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

enum IdentitySlotLimits {
    kIdentitySlotCount = 4,
};


typedef void (*IdentCallback)(int slot, int event);
typedef void (*IdentFieldClear)(void);

void IdentRegisterField(s32 a, s32 b, void** ptr, u32 size, IdentFieldClear clear);
void IdentInit(void);
void IdentShutdown(void);
void IdentSelectSlot(int slot);
int IdentGetCurrentSlot(void);
void IdentSetSlotName(const char* name);
void IdentClearSlot(void);
void IdentMarkSlotUsed(void);
const char*IdentGetSlotName(int slot);
BOOL IdentIsSlotUsed(int slot);
BOOL IdentIsSlotEmpty(int slot);
void IdentRegisterCallback(IdentCallback cb);
void IdentSetDefaultName(const char* name, int slot);
char*IdentGetDefaultName(int slot);

#endif
