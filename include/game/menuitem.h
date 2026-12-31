#ifndef GAME_MENUITEM_H
#define GAME_MENUITEM_H

// The menu records (MenuItem rows and the MenuDesc that lists them), alone so uiapi.h can read them without menu.h's
// statics.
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

// What a menu item is (MenuItem::type): the widget it makes or the job it does in
// UIDoMappedDialog. UIMAP_ is the game's own prefix ("UIMAP_FUNC: bad func %d").
// 0xC, 0xD and 0x10 (16: a sub-menu or picker, see MenuArg) stay numbers so far. Not UIWidgetKind (uiapi.h).
enum UIMapKind {
    UIMAP_BUTTON = 0,          // runs its callback, or returns its argument
    UIMAP_BOOL = 1,
    UIMAP_INT = 2,             // an int value
    UIMAP_TEXT = 3,
    UIMAP_BINDING = 4,
    UIMAP_CONTROL = 5,         // a UICustomControl (a custom handler)
    UIMAP_KEY = 6,             // a key and what it does or returns
    UIMAP_CHOICES = 7,         // string choices
    UIMAP_FUNC = 8,            // a window callback (open, close, fade, style fade)
    UIMAP_FLOAT_RANGE = 9,     // a slider
    UIMAP_STRING_LIST = 0xA,
    UIMAP_LIST_VIEW = 0xB,     // a list viewport
    UIMAP_CYCLE_LIST = 0xE,
    UIMAP_TAB_NAMES = 0xF,
    UIMAP_SWF = 0x11,
    UIMAP_DYNO_TEXTURE = 0x12,
    UIMAP_MODEL_VIEW = 0x13,
    UIMAP_ANIM_INDEX = 0x14,   // a number that replaces the widget's animation index
    UIMAP_END = 0x7B           // ends the list (MenuItem(void))
};

// One entry in a MenuDesc item array. Its type selects how the menu uses
// the name, data and arguments for a widget, key or callback.
struct MenuItem {
    // A text item with the default caption (captionctx.h).
    MenuItem(const char* n, const char* t, const NoCaption& none) {
        CaptionContext c(none);
        type = UIMAP_TEXT;
        name = n;
        data = (void*)t;
        arg0 = c.value;
        arg1 = 0;
    }
    MenuItem(const char* label, f32* volume, const struct MenuRange& range);  // a slider item (defined out of line)
    // Stores the supplied menu type, name, data pointer and both arguments without interpreting them.
    MenuItem(const char* n, int t, const void* d, MenuArg a0, int a1) {
        type = t;
        name = n;
        data = (void*)d;
        arg0 = a0;
        arg1 = a1;
    }
    // Makes a text item with the text pointer in data and the context in the first argument.
    MenuItem(const char* n, const char* t, int context) {
        type = UIMAP_TEXT;
        name = n;
        data = (void*)t;
        arg0 = context;
        arg1 = 0;
    }
    // A control (type 5).
    MenuItem(const char* n, class UICustomControl* s) {
        name = n;
        type = UIMAP_CONTROL;
        data = s;
        arg0 = 0;
        arg1 = 0;
    }
    // A key (type 6) and what it does or returns.
    MenuItem(int key, int result, int (*action)(int) = 0) {
        type = UIMAP_KEY;
        name = "";
        data = (void*)action;
        arg0 = result;
        arg1 = key;
    }
    // Callbacks (type 8): while the menu fades, when it closes and when it opens.
    MenuItem(void (*f)(int, float*, float)) {
        type = UIMAP_FUNC;
        name = "";
        data = (void*)f;
        arg0 = kMenuCallbackFade;
        arg1 = 0;
    }
    // Stores the window callback as an unnamed item to run when the menu closes.
    MenuItem(void (*f)(struct Window*)) {
        type = UIMAP_FUNC;
        name = "";
        data = (void*)f;
        arg0 = kMenuCallbackClose;
        arg1 = 0;
    }
    // Stores the no-argument callback as an unnamed item to run when the menu opens.
    MenuItem(void (*f)(void)) {
        type = UIMAP_FUNC;
        name = "";
        data = (void*)f;
        arg0 = kMenuCallbackOpen;
        arg1 = 0;
    }
    // A button (type 0): runs the callback with its argument and, without one, returns the argument.
    MenuItem(const char* n, int (*f)(int), int arg) {
        type = UIMAP_BUTTON;
        name = n;
        data = (void*)f;
        arg0 = arg;
        arg1 = 0;
    }
    // The end of a list.
    MenuItem(void) {
        type = UIMAP_END;
        name = 0;
        data = 0;
        arg0 = 0;
        arg1 = 0;
    }
    // Name a widget is matched by (case-insensitive, with or without a leading #); "" for entries without one.
    const char* name;  // offset 0x0
    int type;          // offset 0x4
    void* data;        // offset 0x8: what the item works on (a value, text or callback)
    MenuArg arg0;      // offset 0xC (a pointer for type-16 items)
    // Key code or float upper limit bits. No US layout uses the integer slider's upper limit.
    int arg1;          // offset 0x10
    // A float item (sliders, arrows, numeric fields) keeps its float here; the other kinds keep ints, strings or code.
    float* FloatValue(void) const { return (float*)data; }
};

// Dialog setup passed to UIDoMappedDialog. Pairs a layout name and item array
// with a poll callback and pointers to the foreground and background layouts.
struct MenuDesc {
    // The dialog's .lyt file name; OpenMappedWindow loads it.
    const char* layout;  // offset 0x0
    // The dialog's item array, ended by a UIMAP_END entry; widgets find theirs by name and type.
    MenuItem* items;     // offset 0x4
    // Optional dialog poll. A nonzero return sets the window result to the value written through the pointer.
    int (*poll)(int*);   // offset 0x8
    mutable struct UILayout* foreLayout;  // offset 0xC: the foreground layout, once loaded
    mutable struct UILayout* backLayout;  // offset 0x10: the background layout, once loaded
};

#endif
