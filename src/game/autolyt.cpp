// Menu layouts on the way to Excite Race, Challenge, Versus and Tutorial. OpenMappedWindow asks for a named
// .lyt file. A missing file or a version other than 5 stops the game. On the first fetch of the loaded data,
// LoadLayoutFile fixes the descriptor pointer and byte order and replaces names starting with '|' with local text.
// uiapi builds each entry's widgets, up to the end entry. Closing the mapped window drops the resource reference.
// Unused: the plain menu builder and its cleanup. They need a name starting with '$'. The sole such menu is
// the garage's truck tune menu, which needs a dialog result of 3 that neither the truck nor the paint picker gives.
// No layout sets the flag that loads the shared back.lyt.
// The two spare error strings have no callers. Talks to: uiapi, res, locale, tunemenu.
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/res.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/menu.h"
#include "game/byteswap.h"
#include "game/uiapi.h"


// Gets the version-5 'LAYT' layout name (panics otherwise); on its first fetch byte-swaps the header word and each
// UIDesc up to kWidgetEnd, localizing the names that start with '|'.
UILayout* LoadLayoutFile(const char* name) {
    u32 version;
    s32 size;
    bool swapped;
    // Load a version-5 LAYT resource and panic if missing or the version mismatches.
    UILayout* f = (UILayout*)ResourceGet(name, 'LAYT', &version, &size, 0, &swapped);
    if (f) {
        if (version != 5) {
            GamePanic("Wrong layout version in %s: %x != %x", name, version, 5);
        }
        // On the first fetch (ResourceGet's flag): swap unk0, point descs past the header, and swap each descriptor
        // up to kWidgetEnd, replacing '|'-prefixed names with the localized string.
        if (swapped) {
            UIDesc* elem = f->descs = (UIDesc*)(f + 1);
            SwapWord(&f->unk0);
            for (;;) {
                SwapWord(&elem->type);
                SwapWord(&elem->flags);
                SwapWord(&elem->x);
                SwapWord(&elem->y);
                SwapWord(&elem->kind);
                SwapWord(&elem->dx);
                SwapWord(&elem->dy);
                SwapWord(&elem->scale);
                SwapWord(&elem->field80);
                SwapWord(&elem->field84);
                SwapWord(&elem->group);
                SwapWord(&elem->animIndex);
                SwapWord(&elem->offColor);
                SwapWord(&elem->onColor);
                SwapWord(&elem->highlightColor);
                SwapWord(&elem->param0);
                SwapWord(&elem->param1);
                SwapWord(&elem->param2);
                SwapWord(&elem->param3);
                SwapWord(&elem->param4);
                SwapWord(&elem->param5);
                if (elem->type == kWidgetEnd) {
                    break;
                }
                if (elem->name[0] == '|') {
                    SafeStrCopy(elem->name, GetLocalizedString(elem->name + 1), sizeof(elem->name));
                }
                elem++;
            }
        }
    } else {
        GamePanic("Can't get layout %s", name);
    }
    return f;
}

// Drops a loaded layout reference. A generated foreground has separate cleanup.
void ReleaseLytFile(UILayout* f) { ReleaseResource(f); }

// Unused: from layout functions the linker stripped. Only their messages survive in .data.
static const char* CantWriteMsg(void) { return "Can't write %s"; }
// Unused: error text. Layout loading reports a missing file or a version mismatch directly.
static const char* CorruptLayoutMsg(void) { return "Corrupt layout %s"; }

// Unused: the plain menu builder's standard font at the given scale.
static inline void SetPlainFont(UIDesc* elem, f32 scale) {
    elem->flags = 12;
    elem->scale = scale;
    strcpy(elem->style, "uifnt.gtx");
    elem->offColor = -1;
    elem->param0 = 0xFF000000;
    elem->param5 = 26;
    elem->field84 = 2;
}

// Unused: a '$' name requests this column of labels and widgets explicitly. A missing .lyt never gets here.
UILayout* BuildMenuLayout(const MenuDesc* desc) {
    UILayout* f = new ("autolyt") UILayout;
    memset(f, 0, sizeof(UILayout));
    f->descs = new ("autoitem") UIDesc[0x100];
    memset(f->descs, 0, sizeof(UIDesc) * 0x100);
    // Start the fallback layout with a full-screen background image and centered title.
    int n = 0;
    UIDesc* elem = &f->descs[n++];
    elem->type = kWidgetArt;
    elem->flags = 6;
    elem->x = 0;
    elem->y = 0;
    elem->dx = 640;
    elem->dy = 480;
    strcpy(elem->name, "savebkg1.img");
    elem = &f->descs[n++];
    elem->type = kWidgetStyledText;
    strcpy(elem->name, desc->layout);
    elem->x = 320;
    elem->y = 30;
    elem->dx = 32;
    elem->dy = 32;
    SetPlainFont(elem, 40.0f);
    int y = 90;
    // Map each menu style entry to its matching widget descriptor (slider, choice, button, etc.).
    for (MenuItem* item = desc->items; item->type != UIMAP_END; item++) {
        int row_step = 30;
        int label = 1;
        int t = item->type;
        if (t == UIMAP_KEY) {
            continue;
        }
        if (t == UIMAP_FLOAT_RANGE) {
            elem = &f->descs[n++];
            elem->type = kWidgetSimpleSlider;
            elem->x = 270;
            elem->y = y;
            elem->dx = 138;
            elem->dy = 14;
            strcpy(elem->style, item->name);
        } else if (t == UIMAP_TEXT) {
            elem = &f->descs[n++];
            elem->type = kWidgetStyledText;
            sprintf(elem->name, "#%s", item->name);
            elem->x = 300;
            elem->y = y;
            elem->dx = 32;
            elem->dy = 32;
            SetPlainFont(elem, 20.0f);
        } else if (t == 16 || t == UIMAP_CHOICES) {
            elem = &f->descs[n++];
            elem->type = (t == 16) ? kWidgetMutableChoice : kWidgetStringChoice;
            elem->x = 300;
            elem->y = y;
            elem->dx = 114;
            elem->dy = 35;
            strcpy(elem->style, item->name);
            strcpy(elem->name, "Multi");
        } else if (t == UIMAP_BUTTON) {
            label = 0;
            elem = &f->descs[n++];
            elem->type = kWidgetButton;
            elem->flags = 25;
            elem->x = 200;
            elem->y = y;
            elem->dx = 114;
            elem->dy = 35;
            strcpy(elem->style, item->name);
            strcpy(elem->name, item->name);
        } else if (t == UIMAP_INT) {
            if (item != desc->items && item[-1].type == UIMAP_FLOAT_RANGE && strcmp(item->name, item[-1].name) == 0) {
                continue;
            }
            elem = &f->descs[n++];
            elem->type = kWidgetIntNumber;
            elem->x = 200;
            elem->y = y;
            elem->dx = 114;
            elem->dy = 35;
            strcpy(elem->style, item->name);
            strcpy(elem->name, "%d");
        } else if (t == 12) {
            elem = &f->descs[n++];
            elem->type = kWidgetSpinControl;
            elem->x = 200;
            elem->y = y;
            elem->dx = 114;
            elem->dy = 35;
            strcpy(elem->style, item->name);
            strcpy(elem->name, "text");
        } else if (t == UIMAP_STRING_LIST) {
            elem = &f->descs[n++];
            elem->type = kWidgetListBox;
            elem->x = 200;
            elem->y = y;
            elem->dx = 200;
            elem->dy = 80;
            strcpy(elem->style, item->name);
            row_step = elem->dy + 5;
        } else if (t == UIMAP_CONTROL) {
            if (item->name) {
                elem = &f->descs[n++];
                elem->type = kWidgetCustom;
                elem->x = 200;
                elem->y = y;
                elem->dx = 200;
                elem->dy = 50;
                strcpy(elem->style, item->name);
                row_step = 50;
            }
        }
        // Add a left-hand caption label for non-button rows and step down to the next row.
        if (label && item->name) {
            elem = &f->descs[n++];
            elem->type = kWidgetStyledText;
            strcpy(elem->name, item->name);
            elem->x = 100;
            elem->y = y;
            elem->dx = 32;
            elem->dy = 32;
            SetPlainFont(elem, 20.0f);
        }
        y += row_step;
    }
    return f;
}

// Unused: deletes the generated descriptor array before deleting its layout.
void FreeLytFile(UILayout* f) {
    delete[] f->descs;
    delete f;
}

