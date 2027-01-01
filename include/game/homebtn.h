#ifndef GAME_HOMEBTN_H
#define GAME_HOMEBTN_H
// Wii HOME Menu (homebtn.cpp). The showing flag, pending request and wait loop are separate.
#include <types.h>

int IsHomeButtonActive(void);
// Pass 1 while the UI or world is up. A HOME opening then leaves the caller's frame loop in charge.
void SetUIActive(u8 idle);

void CleanupHomeButtonResources(void);
void DrawHomeMenu(void);
void HandleHomeButtonActivation(void);
void InitializeHomeButtonMenu(void);
// rjoy.cpp requests the menu. sysupdate.cpp calls RunHomeMenu, which waits only for a kernel-idle opening.
void RequestHomeMenu(void);
void RunHomeMenu(void);

#endif
