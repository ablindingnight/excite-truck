#ifndef GAME_MCSYS_H
#define GAME_MCSYS_H
// mcsys.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int MemCardSystemSave(void);
int SaveMemCard(void);
void fn_802E712C(void);

int MemCardSystemLoad(void);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void MemCardSystemEndOperation(void);
void ResetMemCardChunks(void);
#ifdef __cplusplus
}
#endif

#endif
