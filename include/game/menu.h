#ifndef GAME_MENU_H
#define GAME_MENU_H
// Menu rows, dialog results and window positions.
// uiapi.cpp runs UIDoMappedDialog and mroll.cpp runs MenuDoRollCall.

#include "game/common.h"

#include "game/menuitem.h"

// A slider row (type 9): the int argument words carry the range's two floats as their bits. The game reads each
// row's lo and hi back as ints, so the cast is real.
inline MenuItem SliderRow(const char* label, f32* value, f32 lo, f32 hi) {
    return MenuItem(label, UIMAP_FLOAT_RANGE, value, *(int*)&lo, *(int*)&hi);
}

static MenuItem sMenuEnd;  // the end row

int MenuDoRollCall(int smallCaptions);  // mroll.cpp: 0 = race, 1 = backed out or controller 1 or 2 not connected

// What UIDoMappedDialog and the OK / yes-no boxes return. The keys give these by custom: Escape backs out,
// Enter accepts. A dialog built with its own items can return other numbers.
enum UIDialogResult {
    kUIDialogBack = -1,       // Escape in most dialogs
    kUIDialogOk = -2,         // Enter, the "ok" button
    kUIDialogYes = -2,        // the "yes" button
    kUIDialogNo = -3,         // the "no" button, and Escape in the yes/no box
    kUIDialogTimedOut = -234  // popwarn's demo timer ran out
};
// A window position (x or y) that centres the window on the screen.
enum UIWindowPos { kUICentred = -999 };
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int windowFlags);

#endif
