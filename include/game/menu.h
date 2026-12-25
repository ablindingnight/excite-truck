#ifndef GAME_MENU_H
#define GAME_MENU_H

#include "game/common.h"

// MenuItem::arg0: an int, or for type-16 items (sub-menu / picker) a pointer to the item's state. Pointer-sized on
// the PC; a plain int on the Wii.
#ifdef __MWERKS__
typedef int MenuArg;
#else
#include <stdint.h>
typedef intptr_t MenuArg;
#endif

// Menu records handed to UIDoMappedDialog: five words per item, ended by an item whose type is
// 0x7B (MenuItem(void)).
#include "game/captionctx.h"

// Key and callback items have the empty name "", written in their constructors below. Every unit that makes such an
// item gets its own copy of the string and the linker keeps one, the first unit's: uiapi's for keys and stub19's for
// the three callbacks.

enum MenuCallbackType {
    kMenuCallbackOpen = 0,
    kMenuCallbackClose = 1,
    kMenuCallbackFade = 2,
    kMenuCallbackStyleFade = 3,
};

struct MenuItem {
    // A text item with the default caption (captionctx.h).
    MenuItem(const char* n, const char* t, const NoCaption& none) {
        CaptionContext c(none);
        type = 3;
        name = n;
        data = t;
        arg0 = c.value;
        arg1 = 0;
    }
    MenuItem(const char* label, f32* volume, const struct MenuRange& range);  // a slider item (defined out of line)
    MenuItem(const char* n, int t, const void* d, MenuArg a0, int a1) {
        type = t;
        name = n;
        data = d;
        arg0 = a0;
        arg1 = a1;
    }
    MenuItem(const char* n, const char* t, int context) {
        type = 3;
        name = n;
        data = t;
        arg0 = context;
        arg1 = 0;
    }
    // A control (type 5).
    MenuItem(const char* n, class UICustomControl* s) {
        name = n;
        type = 5;
        data = s;
        arg0 = 0;
        arg1 = 0;
    }
    // A key (type 6) and what it does or returns.
    MenuItem(int key, int result, int (*action)(int) = 0) {
        type = 6;
        name = "";
        data = (const void*)action;
        arg0 = result;
        arg1 = key;
    }
    // Callbacks (type 8): while the menu fades, when it closes and when it opens.
    MenuItem(void (*f)(int, float*, float)) {
        type = 8;
        name = "";
        data = (const void*)f;
        arg0 = kMenuCallbackFade;
        arg1 = 0;
    }
    MenuItem(void (*f)(struct Window*)) {
        type = 8;
        name = "";
        data = (const void*)f;
        arg0 = kMenuCallbackClose;
        arg1 = 0;
    }
    MenuItem(void (*f)(void)) {
        type = 8;
        name = "";
        data = (const void*)f;
        arg0 = kMenuCallbackOpen;
        arg1 = 0;
    }
    // A button (type 0): runs the callback with its argument and, without one, returns the argument.
    MenuItem(const char* n, int (*f)(int), int arg) {
        type = 0;
        name = n;
        data = (const void*)f;
        arg0 = arg;
        arg1 = 0;
    }
    // The end of a list.
    MenuItem(void) {
        type = 123;
        name = 0;
        data = 0;
        arg0 = 0;
        arg1 = 0;
    }
    const char* name;  // offset 0x0
    int type;          // offset 0x4
    const void* data;  // offset 0x8
    MenuArg arg0;      // offset 0xC (a pointer for type-16 items)
    int arg1;          // offset 0x10
};

struct MenuDesc {
    const char* layout;  // offset 0x0
    MenuItem* items;     // offset 0x4
    int (*poll)(int*);   // offset 0x8
    struct UILayout* foreLayout;  // offset 0xC (UIMapping::layout)
    struct UILayout* backLayout;  // offset 0x10 (UIMapping::back)
};

// A slider row (type 9): the int argument words carry the range's two floats as their bits. The game reads each
// row's lo and hi back as ints, so the cast is real. Helper name unproven
inline MenuItem SliderRow(const char* label, f32* value, f32 lo, f32 hi) {
    return MenuItem(label, 9, value, *(int*)&lo, *(int*)&hi);
}

static MenuItem sMenuEnd;  // the end row

int MenuDoRollCall(int flag);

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
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int modal);

#endif
