#ifndef GAME_VOLDASH_H
#define GAME_VOLDASH_H
// In-race Sound Options. gameloop supplies the return path and the switch to track music.
#include "game/common.h"

void InitVolumeDash(void);
void FreeVolumeDash(void);
void OpenVolumeDash(void);
void CloseVolumeDash(void);
bool IsVolumeDashOpen(void);
void DrawVolumeDash(void);
void UpdateVolumeDash(void);
int HandleVolumeDashKey(int key);
void SetVolumeDashCallbacks(int (*key_callback)(int, int), void (*draw_callback)(void));

#endif
