// Layout files: loads .lyt layouts (byte-swapping them when needed) and
// builds a plain fallback layout from a menu description. Names are guesses apart from the
// messages.
// Talks to: res (loading), locale; called from uiapi when a menu window opens.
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
                SwapWord(&elem->window);
                SwapWord(&elem->group);
                SwapWord(&elem->offColor);
                SwapWord(&elem->onColor);
                SwapWord(&elem->highlightColor);
                SwapWord(&elem->field9c);
                SwapWord(&elem->fielda0);
                SwapWord(&elem->fielda4);
                SwapWord(&elem->fielda8);
                SwapWord(&elem->fieldac);
                SwapWord(&elem->fieldb0);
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

void ReleaseLytFile(UILayout* f) { ReleaseResource(f); }

// From layout functions the linker stripped: only their messages survive in .data.
static const char* CantWriteMsg(void) { return "Can't write %s"; }        /* Helper name unproven */
static const char* CorruptLayoutMsg(void) { return "Corrupt layout %s"; }  /* Helper name unproven */

// Builds a plain column of labels and widgets for a menu that has no layout file.
UILayout* BuildMenuLayout(const UIMapping* desc) {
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
    strcpy(elem->name, desc->name);
    elem->x = 320;
    elem->y = 30;
    elem->dx = 32;
    elem->dy = 32;
    elem->flags = 12;
    elem->scale = 40.0f;
    strcpy(elem->style, "uifnt.gtx");
    elem->offColor = -1;
    elem->field9c = 0xFF000000;
    elem->fieldb0 = 26;
    elem->field84 = 2;
    int y = 90;
    // Map each menu style entry to its matching widget descriptor (slider, choice, button, etc.).
    for (UIStyle* item = desc->styles; item->kind != UIMAP_END; item++) {
        int row_step = 30;
        int label = 1;
        int t = item->kind;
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
            elem->flags = 12;
            elem->scale = 20.0f;
            strcpy(elem->style, "uifnt.gtx");
            elem->offColor = -1;
            elem->field9c = 0xFF000000;
            elem->fieldb0 = 26;
            elem->field84 = 2;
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
            if (item != desc->styles && item[-1].kind == UIMAP_FLOAT_RANGE && strcmp(item->name, item[-1].name) == 0) {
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
        } else if (t == 10) {
            elem = &f->descs[n++];
            elem->type = kWidgetListBox;
            elem->x = 200;
            elem->y = y;
            elem->dx = 200;
            elem->dy = 80;
            strcpy(elem->style, item->name);
            row_step = elem->dy + 5;
        } else if (t == 5) {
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
            elem->flags = 12;
            elem->scale = 20.0f;
            strcpy(elem->style, "uifnt.gtx");
            elem->offColor = -1;
            elem->field9c = 0xFF000000;
            elem->fieldb0 = 26;
            elem->field84 = 2;
        }
        y += row_step;
    }
    return f;
}

void FreeLytFile(UILayout* f) {
    delete[] f->descs;
    delete f;
}

