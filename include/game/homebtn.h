#ifndef GAME_HOMEBTN_H
#define GAME_HOMEBTN_H
// homebtn.cpp's functions that other files call, as it defines them. Names are guesses.
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

int IsHomeButtonActive(void);
void SetUIActive(u8 idle);

void CleanupHomeButtonResources(void);
void DrawHomeMenu(void);
void HandleHomeButtonActivation(void);
void InitializeHomeButtonMenu(void);
void RequestHomeMenu(void);
void RunHomeMenu(void);

#ifdef __cplusplus
}
#endif

#endif
