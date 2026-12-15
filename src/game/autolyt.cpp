// Layout files (0x8022E0EC-0x8022E9E0): loads .lyt layouts (byte-swapping them when needed) and
// builds a plain fallback layout from a menu description. Names are guesses apart from the
// messages.
// Talks to: res (loading), locale; called from uiapi when a menu window opens.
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

extern "C" {
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

// One element of a layout.
struct LytElem {
    int type;        // offset 0x0
    int flags;        // offset 0x4
    int x;           // offset 0x8
    int y;           // offset 0xC
    int kind;       // offset 0x10
    int w;           // offset 0x14
    int h;           // offset 0x18
    f32 size;        // offset 0x1C
    char res[0x20];  // offset 0x20
    char text[0x40]; // offset 0x40
    int unk80;       // offset 0x80
    int unk84;       // offset 0x84
    int window;       // offset 0x88
    int group;       // offset 0x8C
    int unk90;       // offset 0x90
    int unk94;       // offset 0x94
    int unk98;       // offset 0x98
    u32 color;       // offset 0x9C
    int unkA0;       // offset 0xA0
    int unkA4;       // offset 0xA4
    int unkA8;       // offset 0xA8
    int unkAC;       // offset 0xAC
    int unkB0;       // offset 0xB0
    u8 padB4[0x80];
};

struct LytFile {
    u32 unk0;
    u8 pad4[0x60];
    LytElem* elems;  // offset 0x64
};

static inline LytElem* NextElem(LytFile* f, int& n) { return &f->elems[n++]; }


extern "C" {

LytFile* LoadLayoutFile(const char* name) {
    u32 version;
    s32 size;
    bool swapped;
    LytFile* f = (LytFile*)ResourceGet(name, 'LAYT', &version, &size, 0, &swapped);
    if (f) {
        if (version != 5) {
            GamePanic("Wrong layout version in %s: %x != %x", name, version, 5);
        }
        if (swapped) {
            LytElem* elem = f->elems = (LytElem*)(f + 1);
            SwapWord(&f->unk0);
            for (;;) {
                SwapWord(&elem->type);
                SwapWord(&elem->flags);
                SwapWord(&elem->x);
                SwapWord(&elem->y);
                SwapWord(&elem->kind);
                SwapWord(&elem->w);
                SwapWord(&elem->h);
                SwapWord(&elem->size);
                SwapWord(&elem->unk80);
                SwapWord(&elem->unk84);
                SwapWord(&elem->window);
                SwapWord(&elem->group);
                SwapWord(&elem->unk90);
                SwapWord(&elem->unk94);
                SwapWord(&elem->unk98);
                SwapWord(&elem->color);
                SwapWord(&elem->unkA0);
                SwapWord(&elem->unkA4);
                SwapWord(&elem->unkA8);
                SwapWord(&elem->unkAC);
                SwapWord(&elem->unkB0);
                if (elem->type == 0) {
                    break;
                }
                if (elem->text[0] == '|') {
                    SafeStrCopy(elem->text, GetLocalizedString(elem->text + 1), sizeof(elem->text));
                }
                elem++;
            }
        }
    } else {
        GamePanic("Can't get layout %s", name);
    }
    return f;
}

void ReleaseLytFile(LytFile* f) { ReleaseResource(f); }

// From layout functions the linker stripped: only their messages survive in .data.
static const char* CantWriteMsg(void) { return "Can't write %s"; }        /* Helper name unproven */
static const char* CorruptLayoutMsg(void) { return "Corrupt layout %s"; }  /* Helper name unproven */

// Builds a plain column of labels and widgets for a menu that has no layout file.
LytFile* BuildMenuLayout(const MenuDesc* desc) {
    LytFile* f = new ("autolyt") LytFile;
    memset(f, 0, sizeof(LytFile));
    f->elems = new ("autoitem") LytElem[0x100];
    memset(f->elems, 0, sizeof(LytElem) * 0x100);
    int n = 0;
    LytElem* elem = NextElem(f, n);
    elem->type = 0x21;
    elem->flags = 6;
    elem->x = 0;
    elem->y = 0;
    elem->w = 640;
    elem->h = 480;
    strcpy(elem->text, "savebkg1.img");
    elem = NextElem(f, n);
    elem->type = 0x1C;
    strcpy(elem->text, desc->layout);
    elem->x = 320;
    elem->y = 30;
    elem->w = 32;
    elem->h = 32;
    elem->flags = 12;
    elem->size = 40.0f;
    strcpy(elem->res, "uifnt.gtx");
    elem->unk90 = -1;
    elem->color = 0xFF000000;
    elem->unkB0 = 26;
    elem->unk84 = 2;
    int y = 90;
    for (MenuItem* item = desc->items; item->type != 0x7B; item++) {
        int row_step = 30;
        int label = 1;
        int t = item->type;
        if (t == 6) {
            continue;
        }
        if (t == 9) {
            elem = NextElem(f, n);
            elem->type = 0x32;
            elem->x = 270;
            elem->y = y;
            elem->w = 138;
            elem->h = 14;
            strcpy(elem->res, item->name);
        } else if (t == 3) {
            elem = NextElem(f, n);
            elem->type = 0x1C;
            sprintf(elem->text, "#%s", item->name);
            elem->x = 300;
            elem->y = y;
            elem->w = 32;
            elem->h = 32;
            elem->flags = 12;
            elem->size = 20.0f;
            strcpy(elem->res, "uifnt.gtx");
            elem->unk90 = -1;
            elem->color = 0xFF000000;
            elem->unkB0 = 26;
            elem->unk84 = 2;
        } else if (t == 16 || t == 7) {
            elem = NextElem(f, n);
            elem->type = (t == 16) ? 0x31 : 10;
            elem->x = 300;
            elem->y = y;
            elem->w = 114;
            elem->h = 35;
            strcpy(elem->res, item->name);
            strcpy(elem->text, "Multi");
        } else if (t == 0) {
            label = 0;
            elem = NextElem(f, n);
            elem->type = 2;
            elem->flags = 25;
            elem->x = 200;
            elem->y = y;
            elem->w = 114;
            elem->h = 35;
            strcpy(elem->res, item->name);
            strcpy(elem->text, item->name);
        } else if (t == 2) {
            if (item != desc->items && item[-1].type == 9 && strcmp(item->name, item[-1].name) == 0) {
                continue;
            }
            elem = NextElem(f, n);
            elem->type = 7;
            elem->x = 200;
            elem->y = y;
            elem->w = 114;
            elem->h = 35;
            strcpy(elem->res, item->name);
            strcpy(elem->text, "%d");
        } else if (t == 12) {
            elem = NextElem(f, n);
            elem->type = 9;
            elem->x = 200;
            elem->y = y;
            elem->w = 114;
            elem->h = 35;
            strcpy(elem->res, item->name);
            strcpy(elem->text, "text");
        } else if (t == 10) {
            elem = NextElem(f, n);
            elem->type = 0x17;
            elem->x = 200;
            elem->y = y;
            elem->w = 200;
            elem->h = 80;
            strcpy(elem->res, item->name);
            row_step = elem->h + 5;
        } else if (t == 5) {
            if (item->name) {
                elem = NextElem(f, n);
                elem->type = 26;
                elem->x = 200;
                elem->y = y;
                elem->w = 200;
                elem->h = 50;
                strcpy(elem->res, item->name);
                row_step = 50;
            }
        }
        if (label && item->name) {
            elem = NextElem(f, n);
            elem->type = 0x1C;
            strcpy(elem->text, item->name);
            elem->x = 100;
            elem->y = y;
            elem->w = 32;
            elem->h = 32;
            elem->flags = 12;
            elem->size = 20.0f;
            strcpy(elem->res, "uifnt.gtx");
            elem->unk90 = -1;
            elem->color = 0xFF000000;
            elem->unkB0 = 26;
            elem->unk84 = 2;
        }
        y += row_step;
    }
    return f;
}

void FreeLytFile(LytFile* f) {
    delete[] f->elems;
    delete f;
}

}  // extern "C"

