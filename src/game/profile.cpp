// Player profile management: loading, saving, creating, deleting, and displaying profile slots
// on memory card. Talks to: achieve, ident, mcsys, rmemcard, uiapi, locale. Called by: popwarn.
#include "game/achieve.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include "game/uiapi.h"
#include "game/ident.h"
#include "game/rmemcard.h"
#include "game/mcsys.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include <string.h>  // strlen as the intrinsic: the cursor read before it is reused after it (Key's delete loop)
#include "game/menustate.h"
#include "game/mathutil.h"
#include "game/keycode.h"
#include "game/eventpath.h"

// Depth value used when drawing profile menu text. Name unproven.
const f32 kProfileTextDepth = 1;

// Both states are file-local (unnamed namespace): retail's Key reaches its keyboard rows from the .data section base
// (ordinary pooled literals, not weak @STRING@ objects), and those rows sit after the vtables, i.e. Key is compiled in
// the deferred phase (an inline method reached only through the vtable). Names unproven.
namespace {
// The name text being edited: text with a cursor, drawn in a font; active is set by the first edit or cursor move.
class ProfileTextState : public MenuState {
public:
    virtual ~ProfileTextState(void) {}
    virtual void Enter(void);
    virtual void Draw(void);
    virtual int Key(int key);
    char displayed[20]; // Physical span; original field semantics remain unknown.
    char* text;
    int cursor;
    GTextStyle font;
    bool active;
};
// An on-screen keyboard of 4 rows by 10 columns: digits then letters (the top row is !@#$%^&*() with the upper case
// set), then '.' and space; the last two cells of the bottom row are BS (backspace) and OK. The name holds up to 16
// characters.
class ProfileKeyboardState : public MenuState {
public:
    virtual ~ProfileKeyboardState(void);
    virtual void Enter(void);
    virtual int Key(int key) {
        switch (key) {
            case kKeyPause: {
                ToggleShift();
                break;
            }
            case kKeyUp:
                this->row = (this->row + 3) % 4;
                break;
            case kKeyDown:
                this->row = (this->row + 1) % 4;
                break;
            case kKeyLeft:
                this->column = (this->column + 9) % 10;
                break;
            case kKeyRight:
                this->column = (this->column + 1) % 10;
                break;
            case kKeyEnter: {
                // row is declared before column: retail colours the column read after the row read (native colour fit).
                int row;
                int column = this->column;
                if (column == 9 && this->row == 3) return 0;
                if (column == 8 && this->row == 3) {
                    int i = textItem.cursor;
                    if (i == 0) break;
                    int length = strlen(textItem.text);
                    if (length == 0) break;
                    for (; i <= length; i++)
                        textItem.text[i - 1] = textItem.text[i];
                    textItem.cursor = textItem.cursor - 1;
                    textItem.text[length - 1] = 0;
                    textItem.active = 1;
                } else {
                    row = this->row;
                    const char* keys =
                        upper ? "!@#$%^&*()ABCDEFGHIJKLMNOPQRSTUVWXYZ. " : "1234567890abcdefghijklmnopqrstuvwxyz. ";
                    char ch = keys[row * 10 + column];
                    if (!textItem.active) {
                        memset(textItem.text, 0, 17);
                        textItem.cursor = 0;
                    }
                    int length = strlen(textItem.text);
                    if (length == 16) break;
                    for (int i = length; i > textItem.cursor; i--)
                        textItem.text[i] = textItem.text[i - 1];
                    textItem.text[textItem.cursor] = ch;
                    textItem.active = 1;
                    textItem.cursor = textItem.cursor + 1;
                }
                break;
            }
            default:
                return 0;
        }
        return 1;
    }
    virtual void Draw(void) {
        f32 x, y;
        CalculateScreenPosition(&x, &y, this->x, this->y);
        f32 cellHeight;
        f32 cellWidth = (f32)w / 10.0f;
        cellHeight = Mul((f32)h, 0.25f);
        f32 border;
        f32 left;
        f32 top;
        left = x + cellWidth * (f32)this->column;
        top = y - cellHeight * (f32)this->row;
        // right/bottom are unused: the target still converts column+1 and row+1 (xoris/stw) but drops the float math.
        f32 right = x + cellWidth * (f32)(this->column + 1);
        f32 bottom = y - cellHeight * (f32)(this->row + 1);
        border = 4.0f;
        DrawColoredQuad(0xFFAF7F00, left, top, left + cellWidth, top - border, 0.0f);
        DrawColoredQuad(0xFFAF7F00, left, top - cellHeight, left + cellWidth, border + (top - cellHeight), 0.0f);
        DrawColoredQuad(0xFFAF7F00, left, top, left + border, top - cellHeight, 0.0f);
        DrawColoredQuad(0xFFAF7F00, left + cellWidth, top, (left + cellWidth) - border, top - cellHeight, 0.0f);
        f32 half = 0.5f;
        y = y - cellHeight * half;
        f32 startX = x + cellWidth * half;
        for (int row = 0; row < 4; row++) {
            x = startX;
            for (int column = 0; column < 10; column++) {
                if (row == 3 && column == 9) DrawTextFormatted(&font, x, y, "%cOK", 1);
                else if (row == 3 && column == 8) DrawTextFormatted(&font, x, y, "%cBS", 1);
                else {
                    const char* keys =
                        upper ? "!@#$%^&*()ABCDEFGHIJKLMNOPQRSTUVWXYZ. " : "1234567890abcdefghijklmnopqrstuvwxyz. ";
                    DrawTextFormatted(&font, x, y, "%c%c", 1, keys[row * 10 + column]);
                }
                x = x + cellWidth;
            }
            y = y - cellHeight;
        }
    }
    ProfileTextState textItem;
    int column, row;
    bool upper;
    char shiftLabel[10];
    void ToggleShift() {
        upper = !upper;
        const char* key = upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER";
        SafeStrCopy(shiftLabel, GetLocalizedString(key), sizeof(shiftLabel));
    }
    GTextStyle font;
};
}
#ifdef __MWERKS__  // the Wii sizes: the pointers make them larger on a 64-bit PC
typedef char CheckProfileFontSize[sizeof(GTextStyle) == 0x14 ? 1 : -1];
typedef char CheckProfileTextSize[sizeof(ProfileTextState) == 0x4C ? 1 : -1];
typedef char CheckProfileKeyboardSize[sizeof(ProfileKeyboardState) == 0x8C ? 1 : -1];
#endif


extern "C" {
int RunNameEntryMenu(char* name, int maxLen);
extern char gProfileMenuSlotNames[kIdentitySlotCount][18];
extern int gProfileMenuIcons[kIdentitySlotCount];
extern char* gSelectedSlotName;

// Forward declarations for bodies defined below.
void UpdateSlotLabels(void);
int DisplayProfileMenu(void);
int ShowProfileSelectionMenu(int* slot, int (*confirm)(int), int create);

extern u8 gProfileSlotAvailable[8];
extern u8 gDemoProfileMenuShown;
extern u8 gProfileMenuTransitionInEnabled;
// Remember whether the profile screen needs an entrance after the previous dialog.
class ProfileMenu {
public:
    ProfileMenu() : entering(true) {}

    int Show(MenuDesc& desc) {
        if (entering && gProfileMenuTransitionInEnabled) {
            UIPlayTransitionIn(desc.layout);
        }
        int result = UIDoMappedDialog(&desc, -999, -999, 1);
        if (result == -1) {
            entering = true;
            UIPlayTransitionOut(desc.layout);
        } else {
            entering = false;
        }
        return result;
    }

private:
    bool entering;
};


// The name entry screen's setup (dead in the shipped build; only its strings remain).
/* Helper names unproven */
void* LoadNameLayout(const char* name);
int LoadNameFont(const char* name);
void* FindNameWidget(void* lyt, const char* name);
void SetNameText(void* w, const char* fmt, ...);


}



extern "C" {


}


extern "C" {


extern char gProfileSelectSlotNames[kIdentitySlotCount][18];
extern char gProfileSelectInfo[kIdentitySlotCount][100];
// Achievement result is retained as an opaque register-sized word: both this
// build's producer and consumer are four-byte stubs, so no pointee type is inferred.
}

extern "C" {


// Original BSS is exactly the following physical spans, without dummy data.
char gProfileMenuSlotNames[kIdentitySlotCount][18];
int gProfileMenuIcons[kIdentitySlotCount];
char gProfileSelectSlotNames[kIdentitySlotCount][18];
char gProfileSelectInfo[kIdentitySlotCount][100];
char* gSelectedSlotName;
u8 gDemoProfileMenuShown;
u8 gProfileMenuTransitionInEnabled;


// Five-word menu item records for the profile screens.


}


// Definitions in address order.
extern "C" {
void ShowSoundtrackMenu(void) {}

}

ProfileKeyboardState::~ProfileKeyboardState(void) {}

// Unused (stripped by the linker); defined here, after the destructor, because retail's weak ~ProfileTextState follows
// ~ProfileKeyboardState and its strings open .data. It constructs a keyboard state: retail's .data keeps a zero-filled
// MenuState table copy (FACTS 2026-11-17 08:29/13:25), which the unit emits only when it builds a MenuState.
// NOTE (legitimate source: invented name and body, linker-stripped in retail; AIDS_VERDICTS row).
static void SetupNameEntry(int upper, const char* name, int len) {
    void* lyt = LoadNameLayout("profile_name.lyt");
    int font = LoadNameFont("uifnt.gtx");
    const char* shift = upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER";
    SetNameText(FindNameWidget(lyt, "name_field"), name, len);
    SetNameText(FindNameWidget(lyt, "name_widget"), shift, font);
    new ProfileKeyboardState;
}

extern "C" {
// Slot label and selection-icon refresh, 8024C464-8024C524. Fills the 4 slot names and icons of the profile menu:
// icon 0 is an empty slot or not the current slot, 1 is the current slot not yet used, 2 is the current slot used.
void UpdateSlotLabels(void) {
    char* name = &gProfileMenuSlotNames[0][0];
    int* icon = gProfileMenuIcons;
    for (int slot = 0; slot < 4; slot++, name += 18, icon++) {
        SafeSprintf(name, 18, "%s", IdentGetSlotName(slot));
        if (!IdentIsSlotEmpty(slot) && slot == IdentGetCurrentSlot()) {
            if (IdentIsSlotUsed(slot)) *icon = 2;
            else *icon = 1;
        } else *icon = 0;
    }
}

// Loads the memory card data and refreshes the slot labels.
int LoadProfileData(void) {
    fn_802E712C();
    MemCardSystemLoad();
    UpdateSlotLabels();
    return 0;
}

int SaveAndUpdateSlotLabels(void) {
    MemCardSystemSave();
    UpdateSlotLabels();
    return 0;
}

// Selects a slot; an empty slot first asks for a name (cancelling returns 0) and then is cleared, named and saved.
int SelectOrCreateProfileSlot(int slot) {
    if (IdentIsSlotEmpty(slot)) {
        char name[18] = {0};
        if (RunNameEntryMenu(name, 18)) {
            IdentSelectSlot(slot);
            IdentClearSlot();
            IdentSetSlotName(name);
            MemCardSystemSave();
            UpdateSlotLabels();
            return 1;
        }
        return 0;
    }
    gSelectedSlotName = gProfileMenuSlotNames[slot];
    IdentSelectSlot(slot);
    UpdateSlotLabels();
    return 1;
}

// For each slot hides layout group slot + 1 when its 3 career paths and 2 challenge paths are all done, else group
// slot + 11, and sets the current slot's menu index to (slot << 1) + that flag.
void RefreshProfileSlotIcons(void) {
    int current = IdentGetCurrentSlot();
    
    for (int slot = 0; slot < 4; slot++) {
        unsigned int valid = 1;
        for (int j = 0; j < 3; j++) if (!IsCareerPathDoneInSlot(j, slot)) valid = 0;
        for (int j = 0; j < 2; j++) if (!IsChallengePathDoneInSlot(j, slot)) valid = 0;
        if (valid) UIHideGroup(slot + 1);
        else UIHideGroup(slot + 11);
        if (slot == current) UISetMenuIndex((slot << 1) + valid);
    }
}


int ValidateProfileCreation(int slot) {
    return !IdentIsSlotEmpty(slot) || ShowYesNoDialogWithPoll(GetLocalizedString("Profile:TITLE"),
                                                              GetLocalizedString("Profile:CONFIRM_CREATE"), 0);
}

// The demo profile screen: select or create a slot, or load (4) or save (5); returns 1 unless cancelled.
int DisplayProfileMenu(void) {
    MenuItem items[] = {
        MenuItem(RefreshProfileSlotIcons),
        MenuItem("slot_1",gProfileMenuSlotNames[0], NoCaption()),
        MenuItem("slot_1", ValidateProfileCreation, 0),
        MenuItem("icon_1",2,&gProfileMenuIcons[0],0,0),
        MenuItem("slot_2",gProfileMenuSlotNames[1], NoCaption()),
        MenuItem("slot_2", ValidateProfileCreation, 1),
        MenuItem("icon_2",2,&gProfileMenuIcons[1],0,0),
        MenuItem("slot_3",gProfileMenuSlotNames[2], NoCaption()),
        MenuItem("slot_3", ValidateProfileCreation, 2),
        MenuItem("icon_3",2,&gProfileMenuIcons[2],0,0),
        MenuItem("slot_4",gProfileMenuSlotNames[3], NoCaption()),
        MenuItem("slot_4", ValidateProfileCreation, 3),
        MenuItem("icon_4",2,&gProfileMenuIcons[3],0,0),
        MenuItem("load",0,0,4,0),
        MenuItem("save",0,0,5,0),
        MenuItem(kKeyEscape, -1),
        sMenuEnd
    };
    MenuDesc desc={"demoprofile.lyt",0,0,0,0};
    desc.items = items;
    UpdateSlotLabels();
    static ProfileMenu menu;
    int done = 0;
    int result = -1;
    while (!done) {
        result = menu.Show(desc);
        switch (result) {
            case -1:
                done = 1;
                break;
            case 4:
                LoadProfileData();
                break;
            case 5:
                SaveAndUpdateSlotLabels();
                break;
            default:
                done = SelectOrCreateProfileSlot(result);
                break;
        }
    }
    return result != -1;
}

u8 gProfileSlotAvailable[8];

// Fills the slot names and info text (AchievementsGetForSlot(0, slot), a category 0 value) for the profile selection
// menu, and which slots can be picked (empty ones only if emptyAvailable).
void InitializePlayerProfiles(int emptyAvailable) {
    for (int slot = 0; slot < 4; slot++) {
        char* name = gProfileSelectSlotNames[slot];
        char* description = gProfileSelectInfo[slot];
        if (IdentIsSlotEmpty(slot)) {
            const char* src = GetLocalizedString("PlayerName:EMPTY");
            SafeStrCopy(name, src, 18);
            memset(description, 0, 100);
            gProfileSlotAvailable[slot] = emptyAvailable;
        } else {
            char key[100];
            SafeSprintf(key, 100, "PlayerName:%d", slot + 1);
            const char* src = GetLocalizedString(key);
            SafeStrCopy(name, src, 18);
            FormatIntegerBuffer(description, 100, AchievementsGetForSlot(0, slot));
            gProfileSlotAvailable[slot] = 1;
        }
    }
}

void InitProfileSlotMenu(void) {
    u8* available = gProfileSlotAvailable;
    for (int i = 0; i < kIdentitySlotCount; i++, available++) {
        if (!*available) {
            UIDisableGroup(i + 1);
        }
    }
    UISetMenuIndex(IdentGetCurrentSlot());
}

// Shows the profile selection menu; confirm is called when a slot is chosen. Returns 1 and the slot, or 0 if
// cancelled.
int ShowProfileSelectionMenu(int* slot, int (*confirm)(int), int create) {
    MenuItem items[] = {
        MenuItem(InitProfileSlotMenu),
        MenuItem("slot_1",gProfileSelectSlotNames[0], NoCaption()),
        MenuItem("info_1",gProfileSelectInfo[0], NoCaption()),
        MenuItem("slot_1", confirm, 0),
        MenuItem("slot_2",gProfileSelectSlotNames[1], NoCaption()),
        MenuItem("info_2",gProfileSelectInfo[1], NoCaption()),
        MenuItem("slot_2", confirm, 1),
        MenuItem("slot_3",gProfileSelectSlotNames[2], NoCaption()),
        MenuItem("info_3",gProfileSelectInfo[2], NoCaption()),
        MenuItem("slot_3", confirm, 2),
        MenuItem("slot_4",gProfileSelectSlotNames[3], NoCaption()),
        MenuItem("info_4",gProfileSelectInfo[3], NoCaption()),
        MenuItem("slot_4", confirm, 3),
        MenuItem("load",0,0,4,0),
        MenuItem("save",0,0,5,0),
        MenuItem(kKeyEscape, -1),
        sMenuEnd
    };
    MenuDesc desc={"demoprofile.lyt",0,0,0,0};
    desc.items = items;
    InitializePlayerProfiles(create);
    int result = UIDoMappedDialog(&desc, -999, -999, 1);
    if (result == -1) return 0;
    if (slot) *slot = result;
    return 1;
}

// An empty slot is accepted at once; a used one asks for confirmation.
int ValidateProfileOverwrite(int slot) {
    if (IdentIsSlotEmpty(slot)) return 1;
    const char* message = "Do you really want overwrite this profile?";
    const char* title = "Create Profile";
    return ShowYesNoDialogWithPoll(title, message, 0);
}

int SelectProfileToOverwrite(int* slot) { return ShowProfileSelectionMenu(slot, ValidateProfileOverwrite, 1); }
int SelectProfileToLoad(int* slot) { return ShowProfileSelectionMenu(slot, 0, 0); }

int RunDemoProfileMenu(void) {
    gDemoProfileMenuShown = 1;
    return DisplayProfileMenu();
}

// Picks a slot to overwrite, then clears it, gives it the default name and saves to the memory card if one is
// present.
void InitializeProfileSlot(void) {
    int slot;
    if (SelectProfileToOverwrite(&slot)) {
        IdentSelectSlot(slot);
        IdentClearSlot();
        IdentSetSlotName(IdentGetDefaultName(slot));
        if (IsMemCardPresent()) {
            SaveMemCard();
        }
    }
}

void SelectAndLoadProfile(void) {
    int slot;
    if (SelectProfileToLoad(&slot)) {
        IdentSelectSlot(slot);
    }
}

}

void ProfileTextState::Enter(void) {
    int fontHeight = GetGTextFontHeight(font.font);
    font.scale = (f32)h / (f32)fontHeight;
}

int ProfileTextState::Key(int key) {
    switch (key) {
    case 0x6F: {
        int length = strlen(text);
        int next = cursor + 1;
        if (length < next) next = length;
        cursor = next;
        active = 1;
        break;
    }
    case 0x20: {
        active = 1;
        int next = cursor - 1;
        cursor = MaxI(0, next);
        break;
    }
    default: return 0;
    }
    return 1;
}

void ProfileTextState::Draw(void) {
    f32 x, y;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    if (active) font.color = 0xFFFFFFFF;
    else {
        font.color = 0xFF000000;
        DrawColoredQuad(0xFFFFFFFF, x, y, x + font.Width(text), y - (f32)H(), 0.0f);
    }
    font.Draw(displayed, x, y, kProfileTextDepth);
    // Original prefix starts at sp+0x10; capacity 18 is inferred from slot names,
    // not independently recoverable from the non-bounds-checked sprintf call.
    char prefix[18];
    sprintf(prefix, "%*.*s", cursor, cursor, text);
    f32 width = font.Width(prefix);
    f32 cursorX = x + width;
    DrawColoredQuad(0xFFFFD03F, cursorX - kProfileTextDepth, y, kProfileTextDepth + cursorX,
               y - (f32)h, 0.0f);
}

void ProfileKeyboardState::Enter(void) {
    f32 cellWidth;
    f32 width = (f32)w;
    f32 cellHeight = (f32)h / 4.0f;
    cellWidth = width / 10.0f;
    f32 textWidth = font.Width("BS");
    f32 fitWidth = (cellWidth - 5.5f) / textWidth;
    int fontHeight = GetGTextFontHeight(font.font);
    f32 heightGap = cellHeight - 5.5f;
    f32 fitHeight = heightGap / (f32)fontHeight;
    font.scale = MinF(fitHeight, fitWidth);
    upper = 0;
    ToggleShift();
}
