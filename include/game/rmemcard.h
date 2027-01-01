#ifndef GAME_RMEMCARD_H
#define GAME_RMEMCARD_H
// Wii save files. Reads wait for pending writes. A successful SaveGameFile queues the data for writing.
#include "game/common.h"

class CardTask;

void InitializeMemoryCard(void);
void EndMemoryCardOperation(void);
int IsMemCardPresent(void);
void HandleMemcardAsyncError(void);
void MemCardSetStatusCallback(void (*callback)(int));
void MemCardSetSaveMenuCallback(void (*callback)(CardTask*));
void MemCardSetFormatPromptCallback(int (*callback)(void));
void MemCardSetSavePromptCallback(int (*callback)(void));
void MemCardSetOverwritePromptCallback(int (*callback)(void));
void MemCardSetNotFoundCallback(int (*callback)(void));
void MemCardSetOutOfRoomCallback(int (*callback)(void));
void MemCardSetCorruptSettingsCallback(void (*callback)(void));
int ReadMemoryCardFile(const char* name, void* dst, s32 size);
int SaveGameFile(const char* name, const void* data, s32 size);

#endif
