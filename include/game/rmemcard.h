#ifndef GAME_RMEMCARD_H
#define GAME_RMEMCARD_H
// rmemcard.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class CardTask;
extern "C" {
#endif

void MemCardSetStatusCallback(void (*callback)(int));
void MemCardSetSaveMenuCallback(void (*callback)(CardTask*));
void MemCardSetFormatPromptCallback(int (*callback)(void));
void MemCardSetSavePromptCallback(int (*callback)(void));
void MemCardSetOverwritePromptCallback(int (*callback)(void));
void MemCardSetNotFoundCallback(int (*callback)(void));
void MemCardSetOutOfRoomCallback(int (*callback)(void));
void MemCardSetCorruptSettingsCallback(void (*callback)(void));

int IsMemCardPresent(void);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void EndMemoryCardOperation(void);
void HandleMemcardAsyncError(void);
void InitializeMemoryCard(void);
#ifdef __cplusplus
}
#endif

#endif
