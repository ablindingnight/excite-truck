#ifndef GAME_ESCAPE_H
#define GAME_ESCAPE_H
// escape.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void InitEscapeMenu(void);
void FreeEscapeMenu(void);
void OpenEscapeMenu(int(*callback)(int), void(*draw)(void), int item);
void ShowMissingControllerMenu(int(*callback)(int), void(*draw)(void), int item);
void EnterEscapeMenu(void);
void LeaveEscapeMenu(void);
void UpdateMissingController(void);
void DrawEscapeMenu(void);
int HandleEscapeMenuKey(int key);
int IsEscapeMenuActive(void);
int CheckForMissingController(void);

#endif
