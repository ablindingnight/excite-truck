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

#endif
