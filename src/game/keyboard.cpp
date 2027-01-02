// On-screen keyboard for creating a profile in an empty slot. The profile screen supplies space for the name.
// Choosing Done with a nonempty name sets the profile name and requests a save.
// 1. Start on the first digit with capitals on. Four rows have ten keys each. The last row has three
//    wide keys: Caps, Space and Done. Arrows wrap. Moving straight back from a wide key can restore
//    the column that led to it.
// 2. Press 2 to use a key. Space cannot start a name. Press 1 to erase the last character, or to
//    back out when empty. Unused: the on-screen backspace action. No key in the table has type 4.
// 3. The buffer ends in an underscore while there is room. On screen all empty spaces show underscores.
//    The next space blinks, or the last character when full. At ten characters the selection jumps
//    to Done. Choosing another character then replaces the last one. Done needs a nonempty name.
// The keyboard loads and releases namebox.img but never draws it. The key boxes and blinking highlight are
// coloured rectangles. The selected key can glow and grow as the highlight pulses.
// Talks to: profile, nameent (opens namenter.lyt and adds the cursor), locale (wide key labels), image,
// gtext (name and key labels), uidraw (rectangles).
#include "game/common.h"
#include "game/image.h"
#include "game/gtext.h"
#include "game/gtime.h"
#include "game/uidraw.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/red.h"
#include "game/mathutil.h"
#include "game/menustate.h"
#include <string.h>
#include "game/strcopy.h"
#include <math.h>





// A key. label: NULL ends its row; two letters are lower and upper case; empty special-key ones get localized text.
struct KeyDef {
    const char* label;
    // Width in keys of 32 units: caps 2, space and done 4.
    int width;
    int type;  // 1 character, 2 space, 3 caps, 4 backspace, 5 done
};

// DUMP_DATA gKeyboardKeys {cstr,s32,s32} group=16
KeyDef gKeyboardKeys[5][16] = {
#include "dumpdata/gKeyboardKeys.inc"
};

// Moving between rows of different lengths remembers the column you came from, so going back returns to it.
int gKeyboardSavedColumn = -1;  // the column remembered when moving between rows
int gKeyboardMovedColumn = -1;  // the column it was moved to

#include "game/namechooser.h"
#include "game/strcat.h"
#include "game/keycode.h"





// Number of keys in a row (a NULL label ends the row).
int CountKeyboardEntries(int row) {
    KeyDef* k = gKeyboardKeys[row];
    int n = 0;
    for (int i = 0; i < 16; i++) {
        if (k[i].label == NULL) {
            return n;
        }
        n++;
    }
    return n;
}

// Left edge of a key in key-width units (the sum of the widths before it).
int CalculateKeyXPosition(int col, int row) {
    KeyDef* k = gKeyboardKeys[row];
    int x = 0;
    for (int i = 0; i < col; i++) {
        x += k[i].width;
    }
    return x;
}

// The key of the row that covers x, or the last key with a width when x is past the end.
int FindKeyIndexFromXPosition(int x, int row) {
    KeyDef* k = gKeyboardKeys[row];
    int start = 0;
    int last = 0;
    for (int i = 0; i < 16; i++) {
        int end = start + k[i].width;
        if (k[i].width > 0) {
            last = i;
        }
        if (x >= start && x < end) {
            return i;
        }
        start = end;
    }
    return last;
}

// Accepts columns from zero through the row's entry count inclusive, one past the last entry.
int IsKeyboardColumnValid(int col, int row) {
    return col >= 0 && col <= CountKeyboardEntries(row);
}

// Wrap the selection. A vertical move uses the old key's left edge unless it restores a remembered
// column across rows of different lengths. Returns 1 if the selection changed.
int UpdateKeyboardSelection(int* col, int* row, int dx, int dy) {
    int oldCol = *col;
    int oldRow = *row;
    *row = oldRow + dy;
    if (*row < 0) {
        *row = 4;
    } else if (*row > 4) {
        *row = 0;
    }
    if (*row != oldRow) {
        int pos = CalculateKeyXPosition(*col, oldRow);
        pos = FindKeyIndexFromXPosition(pos, *row);
        if (CountKeyboardEntries(oldRow) != CountKeyboardEntries(*row)) {
            if (IsKeyboardColumnValid(gKeyboardSavedColumn, *row) && *col == gKeyboardMovedColumn) {
                pos = gKeyboardSavedColumn;
                gKeyboardSavedColumn = gKeyboardMovedColumn;
                gKeyboardMovedColumn = pos;
            } else {
                int c = *col;
                gKeyboardMovedColumn = pos;
                gKeyboardSavedColumn = c;
            }
        } else {
            gKeyboardMovedColumn = -1;
            gKeyboardSavedColumn = -1;
        }
        *col = pos;
    }
    *col += dx;
    if (*col < 0) {
        *col = CountKeyboardEntries(*row) - 1;
    } else if (*col > CountKeyboardEntries(*row) - 1) {
        *col = 0;
    }
    if (*col != gKeyboardMovedColumn) {
        gKeyboardSavedColumn = -1;
        gKeyboardMovedColumn = -1;
    }
    if (oldCol != *col || oldRow != *row) {
        UpdateUIPulse(0);
        return 1;
    }
    return 0;
}

// The '_' on the end of the name is the cursor, not part of the name.
void RemoveTrailingUnderscore(char* text) {
    int n = strlen(text);
    if (n > 0 && text[n - 1] == '_') {
        text[n - 1] = 0;
    }
}

// Put the cursor back on the end if there is room.
void AppendUnderscoreIfNeeded(char* text, int max) {
    int n = strlen(text);
    if ((n == 0 || text[n - 1] != '_') && n + 1 < max) {
        StrNCat(text, "_", max);
    }
}

// Edit buf in place; names are limited to 10 characters (max is capped at 11).
NameChooser::NameChooser(char* buf, int max) {
    this->buf = buf;
    this->max = max;
    this->max = (this->max > 11) ? 11 : this->max;
    unk34 = 0;
    col = 0;
    row = 0;
    caps = 1;
    done = 0;
}

// Loads the font and selector box and fills empty Caps, Space and Done labels. Restores a missing
// cursor if there is room. The name entry dialog supplies it on first entry.
void NameChooser::Enter(void) {
    font = gTextGetFont("uifnt_o.gtx");
    box = gxGetImage("namebox.img");
    if (box == NULL) {
        DebugPrint("mname: Error getting selector box");
    }
    AppendUnderscoreIfNeeded(buf, max);
    for (int r = 0; r < 5; r++) {
        for (int i = 0; i < CountKeyboardEntries(r); i++) {
            KeyDef* k = &gKeyboardKeys[r][i];
            switch (k->type) {
            case 3:
                if (k->label == NULL || strlen(k->label) < 1) {
                    k->label = GetLocalizedString("NameEntry:CAPS");
                }
                break;
            case 2:
                if (k->label == NULL || strlen(k->label) < 1) {
                    k->label = GetLocalizedString("NameEntry:SPACE");
                }
                break;
            case 5:
                if (k->label == NULL || strlen(k->label) < 1) {
                    k->label = GetLocalizedString("NameEntry:DONE");
                }
                break;
            }
        }
    }
}

// Removes the trailing underscore from the name and releases the box image and the font.
void NameChooser::Exit(void) {
    RemoveTrailingUnderscore(buf);
    ReleaseImage(box);
    box = NULL;
    ReleaseGTextFont(font);
    font = 0;
}

// Adds no cleanup when the name dialog deletes its chooser. Exit releases the selector image and font.
NameChooser::~NameChooser(void) {}

// Unused property callback. Would mark the attached widget dirty, but the chooser watches no values.
void NameChooser::Changed(int key, void* value) { MarkDirty(); }

// Draw the key grid (table capacity 5 rows of 16; the data has up to 10 keys a row) (each key 32 units wide per unit
// of width, 38 high), then the name with a blinking cursor.
void NameChooser::Draw(void) {
    bool sel;
    KeyDef* rowp;
    KeyDef* k;
    const char* label;
    int pass;
    int r;
    f32 px;
    f32 py;
    CalculateScreenPosition(&px, &py, x, y);
    // Draw all key backgrounds and the unselected labels first. Draw the selected key's glow and label last.
    for (pass = 0; pass < 2; pass++) {
        rowp = gKeyboardKeys[0];
        for (r = 0; r < 5; r++, rowp += 16) {
            k = rowp;
            f32 ky = py - 38.0f * r;
            f32 kx = px;
            for (int c = 0; c < 16; c++, k++) {
                sel = r == row && c == col;
                label = k->label;
                if (label != NULL) {
                    f32 scale = (k->type == 1) ? 0.6f : 0.45f;
                    u32 color = sel ? 0xE00000FF : 0xE0FFFFFF;
                    char text[32];
                    if (k->type == 1 && strlen(label) == 2) {
                        text[0] = label[caps];
                        text[1] = 0;
                    } else {
                        SafeStrCopy(text, label, sizeof(text));
                    }
                    u8 flash = 0;
                    f32 t = 0.0f;
                    u32 box;
                    if (sel) {
                        u32 c2 = 0;
                        GetUIPulseGlow(&flash, &t, &c2, 0);
                        color = c2;
                        box = 0xFFC34C05;
                    } else if (k->type == 1) {
                        box = 0x50000000;
                    } else if ((k->type == 5 || k->type == 2) && Length() == 0) {
                        box = 0x78000000;
                        color = 0x28000000;
                    } else {
                        box = 0x50000078;
                    }
                    if (pass == 0 || (sel && flash)) {
                        f32 gx = 0.0f;
                        f32 gy = 0.0f;
                        if (pass == 1) {
                            gx = 32.0f * t;
                            gy = 38.0f * t;
                            box = ARGB(flash, box >> 16, box >> 8, box);
                        }
                        DrawColoredQuad(box, (1.0f + kx) - gx, gy + (ky - 1.0f), gx + ((kx + 32.0f * k->width) - 2.0f),
                                    (2.0f + (ky - 38.0f)) - gy, 0.0f);
                    }
                    if (sel == (pass == 1)) {
                        DrawColoredText(text, font, -3.0f + (kx + 0.5f * (32.0f * k->width)), ky - 19.0f, color, 0x14,
                                        scale, 0.0f, 1.0f);
                    }
                }
                kx += 32.0f * k->width;
            }
        }
    }
    // Draw the current name characters above the grid with a blinking highlight on the active cursor slot.
    u32 color;
    int n;
    f32 nx = 50.0f + px;
    f32 ny = 37.0f + py;
    n = max - 1;
    int len = Length();
    int last = len < n - 1 ? len : n - 1;
    bool blink = (f32)fmod(GetElapsedSeconds(), 0.6f) > 0.3f;
    for (int i = 0; i < n; i++) {
        int cursor = blink && i == last;
        color = cursor ? 0xFF000000 : 0xFFFFFFFF;
        char ch[2] = {0};
        ch[0] = buf[i];
        if (cursor) {
            DrawColoredQuad(0x80FFFF00, 2.0f + (nx + 23.0f * i), (17.0f + ny) - 2.0f,
                            4.0f + ((nx + 23.0f * (i + 1)) - 3.0f), ny - 17.0f, 0.0f);
        }
        DrawColoredText(i < Length() ? ch : "_", font, nx + 23.0f * (0.5f + i), ny, color, 0x14, 0.57f, 0.0f, 1.0f);
    }
}

// Accepts the selected character, space, Caps or Done. At capacity a new character replaces the last one.
// Unused: type 4 would erase a character. The player uses the 1 button for that instead.
void NameChooser::Accept(void) {
    CalculateTextWidth(font, "WWWWWWWW", 1.0f);
    KeyDef* k = &gKeyboardKeys[row][col];
    switch (k->type) {
    case 4:
        Backspace();
        break;
    case 1:
    case 2:
        if (Length() >= max - 1) {
            Backspace();
        }
        if (Length() + 1 < max) {
            RemoveTrailingUnderscore(buf);
            char text[32] = {0};
            if (k->type == 2) {
                if (buf[0]) {
                    SafeStrCopy(text, " ", 32);
                } else {
                    text[0] = 0;
                }
            } else {
                const char* label = k->label;
                if (strlen(label) == 2) {
                    text[1] = 0;
                    text[0] = label[caps];
                } else {
                    SafeStrCopy(text, label, sizeof(text));
                }
            }
            StrNCat(buf, text, max);
            AppendUnderscoreIfNeeded(buf, max);
            if (max == Length() + 1) {
                for (int r = 0; r < 5; r++) {
                    for (int c = 0; c < 16; c++) {
                        if (gKeyboardKeys[r][c].type == 5) {
                            row = r;
                            col = c;
                            break;
                        }
                    }
                }
            }
        }
        break;
    case 3:
        Caps();
        break;
    case 5:
        if (strlen(buf) > 1) {
            done = 1;
            RemoveTrailingUnderscore(buf);
        }
        break;
    }
}

// Drops the last character of the name (if any) and puts the underscore back when there is room.
void NameChooser::Backspace(void) {
    RemoveTrailingUnderscore(buf);
    if (strlen(buf) != 0) {
        int n = strlen(buf);
        buf[n - 1] = 0;
    }
    AppendUnderscoreIfNeeded(buf, max);
}

// Toggles which character in each paired key label is drawn and entered.
void NameChooser::Caps(void) { caps = !caps; }

// Move the highlight with the arrows. Button 2 activates the highlighted key. Only Done with a nonempty
// name accepts the name. Button 1 erases the last character. With an empty name, the keyboard leaves
// Button 1 for the menu to handle as Back.
int NameChooser::Key(int key) {
    switch (key) {
    case kKeyLeft:
        UpdateKeyboardSelection(&col, &row, -1, 0);
        break;
    case kKeyRight:
        UpdateKeyboardSelection(&col, &row, 1, 0);
        break;
    case kKeyUp:
        UpdateKeyboardSelection(&col, &row, 0, -1);
        break;
    case kKeyDown:
        UpdateKeyboardSelection(&col, &row, 0, 1);
        break;
    case kKeyEnter:
        Accept();
        break;
    case kKeyEscape:
        if (Length() > 0) {
            Backspace();
            break;
        }
        return 0;
    default:
        return 0;
    }
    return 1;
}

// Reports whether Done was accepted with more than the cursor in the buffer. The dialog poll reads this flag.
int NameChooser::IsDone(void) { return done; }

// Length of the name without the cursor.
int NameChooser::Length(void) {
    int n = strlen(buf);
    if (n > 0 && buf[n - 1] == '_') {
        n--;
    }
    return n;
}
