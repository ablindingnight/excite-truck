#ifndef GAME_IDENT_H
#define GAME_IDENT_H
// ident.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

int IdentGetCurrentSlot(void);
const char*IdentGetSlotName(int slot);
char*IdentGetDefaultName(int slot);
void IdentSelectSlot(int slot);

typedef void (*IdentCallback)(int slot, int event);
typedef void (*IdentFieldClear)(void);

void IdentRegisterCallback(IdentCallback cb);
void IdentClearSlot(void);
BOOL IdentIsSlotEmpty(int slot);
void IdentMarkSlotUsed(void);
void IdentInit(void);
BOOL IdentIsSlotUsed(int slot);
void IdentRegisterField(s32 a, s32 b, void** ptr, u32 size, IdentFieldClear clear);
void IdentSetDefaultName(const char* name, int slot);
void IdentSetSlotName(const char* name);
void IdentShutdown(void);

#endif
