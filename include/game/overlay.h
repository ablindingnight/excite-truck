// Race and replay overlays and choices.
#ifndef GAME_OVERLAY_H
#define GAME_OVERLAY_H

#include "game/common.h"

void InitRaceOverlays(void);
void ShutdownRaceOverlays(void);
void ResetRaceOverlays(void);
void ResetOverlaysForReplay(void);
void DrawRaceOverlay(void);
void DrawReplayOverlay(int unused);
void DrawReplayResultsMenu(int selection);
void DrawClearDashMode(void);
int IsReplayChosen(void);
int IsRetryChosen(void);
int HandleRaceOverlayKey(int key);
int SendOverlayKey(int player, u32 type, int key);
int PlayerOverlayAllowsEscapeMenu(int player);

#endif
