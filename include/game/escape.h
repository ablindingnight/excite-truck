#ifndef GAME_ESCAPE_H
#define GAME_ESCAPE_H
// Race pause menu and controller warning. gameloop owns the mode, the selected action and the return path.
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
