#ifndef GAME_MENU_H
#define GAME_MENU_H

#include "game/common.h"

// MenuItem::arg0: an int, or for type-16 items (sub-menu / picker) a pointer to the item's state. Pointer-sized on
// the PC; plain int under MWCC (the Wii layout, code-identical). Port hazard ptr2int, 2026-11-16.
#ifdef __MWERKS__
typedef int MenuArg;
#else
#include <stdint.h>
typedef intptr_t MenuArg;
#endif

// Menu records handed to UIDoMappedDialog: five words per item, ended by an item whose type is
// 0x7B (MenuItem(void)).
#include "game/captionctx.h"

// The empty names of key and callback items. Probably "" in their constructors below: the linker keeps one copy of each
// such string, the first unit's. Spelled as data here, since the copies elsewhere would cost their units' data scores.
extern "C" char gEmptyKeyItemName[8];
extern char gEmptyFadeCallbackName[4];
extern char gEmptyWindowCallbackName[4];
extern char gEmptyCallbackName[8];

struct MenuItem {
    // Caption text with the context passed by reference.
    MenuItem(const CaptionContext& context, const char* n, const char* t) {
        type = 3;
        name = n;
        data = t;
        // The address of CaptionContext also names its first int member.
        arg0 = *reinterpret_cast<const int*>(&context);
        arg1 = 0;
    }

    MenuItem(const char* n, CaptionContext context, const char* t) {
        name = n;
        type = 3;
        data = t;
        arg0 = context.value;
        arg1 = 0;
    }

    // A text item (type 3).
    MenuItem(const char* n, const char* t, CaptionContext context = CaptionContext()) {
        type = 3;
        name = n;
        data = t;
        arg0 = (int)context.value;
        arg1 = 0;
    }
    // A text item with the default caption (captionctx.h).
    MenuItem(const char* n, const char* t, const NoCaption& none) {
        CaptionContext c(none);
        type = 3;
        name = n;
        data = t;
        arg0 = c.value;
        arg1 = 0;
    }
    MenuItem(const char* n, f32* v, const struct MenuRange& r);  // a slider item (defined out of line)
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
    MenuItem(const char* n, class MenuState* s) {
        name = n;
        type = 5;
        data = s;
        arg0 = 0;
        arg1 = 0;
    }
    // A key (type 6) and what it does or returns.
    MenuItem(int key, int result, int (*action)(int) = 0) {
        type = 6;
        name = gEmptyKeyItemName;
        data = (const void*)action;
        arg0 = result;
        arg1 = key;
    }
    // Callbacks (type 8): while the menu fades, when it closes and when it opens.
    MenuItem(void (*f)(int, float*, float)) {
        type = 8;
        name = gEmptyFadeCallbackName;
        data = (const void*)f;
        arg0 = 2;
        arg1 = 0;
    }
    MenuItem(void (*f)(struct Window*)) {
        type = 8;
        name = gEmptyWindowCallbackName;
        data = (const void*)f;
        arg0 = 1;
        arg1 = 0;
    }
    MenuItem(void (*f)(void)) {
        type = 8;
        name = gEmptyCallbackName;
        data = (const void*)f;
        arg0 = 0;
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
    int unkC;            // offset 0xC
    int unk10;           // offset 0x10
};

extern "C" int UIDoMappedDialog(MenuDesc* desc, int x, int y, int modal);

static MenuItem sMenuEnd;  // the end row

#endif
