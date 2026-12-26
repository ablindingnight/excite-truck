#ifndef GAME_WIDGETWIN_H
#define GAME_WIDGETWIN_H
// widgetwin.cpp creates and runs modal windows and tracks their fade.
// The group functions show, hide, enable and move widgets in a window.

class UIWidget;
class Window;
// widgetwin.cpp's functions that other files call, as it defines them.
#include "game/common.h"

u8* GetUiWindowOpenedFlag(void);
void InitWidgetWindows(void);
void WidgetWindowsEnd(void);
Window* CreateWidgetWindow(const char* background, s32 x, s32 y, s32 width, s32 height, s32 f);
void DeleteUnmanagedWindow(Window* w);
// The result is a small int (a button's result, a movie's -2), never a pointer, even where widgets.cpp casts a void* context.
void SetWidgetWindowResult(s32 result);
void HideWidgetGroup(Window* window, int group, f32 t);
void ShowWidgetGroup(Window* window, int group, f32 t);
int WidgetWindowIsGroupVisible(Window* window, int group);
void WidgetWindowEnableGroup(Window* window, int group);
void WidgetWindowDisableGroup(Window* window, int group);
void WidgetWindowMoveGroup(Window* window, int group, int dx, int dy);
Window* GetActiveWidgetWindow(void);
void WidgetWindowAddWidget(Window* w, UIWidget* widget, int group);
s32 RunWindow(Window* w);
void SkipWindowCloseSound(void);
f32 GetWidgetWindowFade(void);

#endif
