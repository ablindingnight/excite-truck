#ifndef GAME_WIDGETWIN_H
#define GAME_WIDGETWIN_H

class UIWidget;
class Window;
// widgetwin.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void SetWidgetWindowResult(s32 result);
void SkipWindowCloseSound(void);

Window* GetActiveWidgetWindow(void);
void WidgetWindowAddWidget(Window* w, UIWidget* widget, int group);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
Window* CreateWidgetWindow(const char* background, s32 x, s32 y, s32 width, s32 height, s32 f);
void DeleteUnmanagedWindow(Window* w);
u8* GetUiWindowOpenedFlag(void);
f32 GetWidgetWindowFade(void);
void HideWidgetGroup(Window* window, int group, f32 t);
void InitWidgetWindows(void);
s32 RunWindow(Window* w);
void ShowWidgetGroup(Window* window, int group, f32 t);
void WidgetWindowDisableGroup(Window* window, int group);
void WidgetWindowEnableGroup(Window* window, int group);
int WidgetWindowIsGroupVisible(Window* window, int group);
void WidgetWindowMoveGroup(Window* window, int group, int a, int b);
void WidgetWindowsEnd(void);
#ifdef __cplusplus
}
#endif

#endif
