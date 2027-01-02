// The profile screen ("Choose a Profile", demoprofile.lyt): pick or create one of the 4 save slots (ident.cpp).
// The title leads here. Back returns to the title. Main menu Back or confirming Erase Data in Options returns here.
// The game tries to load one save file at startup. Each profile has a name, truck paint, achievement totals,
// career progress, high scores, stats, volume settings, an icon set and track music choices.
// 1. On open (RefreshProfileSlotIcons): each slot has two buttons on one spot (groups 1-4 and 11-14). A slot whose 3
//    Excite Race tiers and 2 Challenge paths have every event at S (eventpath.cpp "done") shows the second (styles.val
//    style 230, barprofperf.art), else the first (style 23, bar5.art); label: name or "(Empty)"; cursor: current slot.
// 2. Choosing an existing profile opens the main menu with that profile active, without rereading the save file.
// 3. An empty slot asks "Do you want to create a new profile here?" Yes opens the keyboard. Button 1 erases one
//    character or returns to profiles if the name is empty. Choosing Done with a name resets the profile, sets its
//    name, requests a save and opens the main menu even if saving is disabled.
// Unused: the alternate keyboard (SetupNameEntry has no caller and profile_name.lyt is absent), the soundtrack
// menu and the entrance movie (never enabled). This screen lacks Load and Save buttons. The main menu lacks the
// New Game and Load buttons for a second profile picker. Runs but shows nothing: the icons (no icon_1-4 controls)
// and the exit movie on Back. profile.lyt and profile_pop.lyt ship but are never loaded.
// Talks to: popwarn, ident, mcsys, nameent, eventpath, achieve, uiapi, locale.
#include "game/achieve.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/nameent.h"
#include "game/profile.h"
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
#include "game/menustate.h"
#include "game/mathutil.h"
#include "game/keycode.h"
#include "game/eventpath.h"

// Draw depth of the unused name keyboard's text (see top); its cursor quad is also 2 x this wide.
const f32 kProfileTextDepth = 1;

// Both states are file-local (unnamed namespace).
namespace {
// Unused: (see top) the keyboard's name text, with a cursor, drawn in font; active is set by the first edit or move.
class ProfileTextState : public UICustomControl {
public:
    // The unused profile keyboard's text control has no cleanup of its own.
    virtual ~ProfileTextState(void) {}
    virtual void Enter(void);
    virtual void Draw(void);
    virtual int Key(int key);
    char displayed[20]; // Physical span; original field semantics remain unknown.
    // Unused, like the whole keyboard (SetupNameEntry has no caller); text is never pointed at a buffer.
    char* text;
    int cursor;
    GTextStyle font;
    bool active;
};
// Unused: (see top) an on-screen keyboard of 4 rows by 10 columns: digits then letters (the top row is !@#$%^&*() with
// the upper case set), then '.' and space; the last two cells of the bottom row are BS (backspace) and OK. The name
// holds up to 16 characters.
class ProfileKeyboardState : public UICustomControl {
public:
    virtual ~ProfileKeyboardState(void);
    virtual void Enter(void);
    // The four-row keyboard wraps the selection and edits up to sixteen characters.
    // Its setup has no caller. New profiles use RunNameEntryMenu.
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
    // Draws the four-row profile keyboard and frames the selected key.
    // Only SetupNameEntry creates this control, and that function has no caller.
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
        // right/bottom are unused.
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
    // The selected key, in 10 columns and 4 rows; (8, 3) is BS and (9, 3) OK.
    int column, row;
    bool upper;
    // Copied by ToggleShift, never read.
    char shiftLabel[10];
    // Unused: (see top) toggles uppercase mode and copies the matching localized shift label.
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


// Forward declarations for bodies defined below.
void UpdateSlotLabels(void);
int DisplayProfileMenu(void);
int ShowProfileSelectionMenu(int* slot, int (*confirm)(int), int create);

extern u8 gProfileMenuTransitionInEnabled;
// Remember whether the profile screen needs an entrance after the previous dialog.
class ProfileMenu {
public:
    // Marks the first profile menu visit as an entry. The separate switch for playing the entry transition stays off.
    ProfileMenu() : entering(true) {}

    // Runs DisplayProfileMenu's dialog. No movie plays: the entrance needs gProfileMenuTransitionInEnabled (never
    // set), and UIPlayVideo drops the exit on Back (-1, re-arming entering) while MenuDoDemo's movie is pushed, as it
    // always is. No transin or transout movie ships either (video/ has credits, missing and uisingle only).
    int Show(MenuDesc& desc) {
        if (entering && gProfileMenuTransitionInEnabled) {
            UIPlayTransitionIn(desc.layout);
        }
        int result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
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


// Unused: (see top) the name keyboard's setup helpers, declared only; main.dol keeps just the strings passed to them.
void* LoadNameLayout(const char* name);
int LoadNameFont(const char* name);
void* FindNameWidget(void* lyt, const char* name);
void SetNameText(void* w, const char* fmt, ...);






// Original BSS is exactly the following physical spans, without dummy data.
char gProfileMenuSlotNames[kIdentitySlotCount][18];
int gProfileMenuIcons[kIdentitySlotCount];
char gProfileSelectSlotNames[kIdentitySlotCount][18];
char gProfileSelectInfo[kIdentitySlotCount][100];
char* gSelectedSlotName;
u8 gDemoProfileMenuShown;
u8 gProfileMenuTransitionInEnabled;


// Unused: only uioptions.cpp RunOptionsScreen calls it, and nothing calls that. Empty.
void ShowSoundtrackMenu(void) {}

// Empty destructor for the profile name keyboard that the shipped menus do not create.
ProfileKeyboardState::~ProfileKeyboardState(void) {}

// Unused: (stripped by the linker) it constructs a keyboard state. Its body is invented.
static void SetupNameEntry(int upper, const char* name, int len) {
    void* lyt = LoadNameLayout("profile_name.lyt");
    int font = LoadNameFont("uifnt.gtx");
    const char* shift = upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER";
    SetNameText(FindNameWidget(lyt, "name_field"), name, len);
    SetNameText(FindNameWidget(lyt, "name_widget"), shift, font);
    new ProfileKeyboardState;
}

// Set the label for each of the four profiles to its name or "(Empty)". Each profile has two buttons
// that share the label, with only one shown at a time.
// The game also chooses icons that the layout never displays. The current profile's icon number matches
// its state. All other icon numbers are zero. Empty profiles have state 0. Preparing a save sets filled
// profiles to 1 before writing the file, even if the write fails. A successful load restores the saved
// states. Naming a profile or recording results sets it to 2, the only state counted as used for icons.
void UpdateSlotLabels(void) {
    for (int slot = 0; slot < kIdentitySlotCount; slot++) {
        SafeSprintf(gProfileMenuSlotNames[slot], sizeof(gProfileMenuSlotNames[slot]), "%s", IdentGetSlotName(slot));
        if (!IdentIsSlotEmpty(slot) && slot == IdentGetCurrentSlot()) {
            if (IdentIsSlotUsed(slot)) {
                gProfileMenuIcons[slot] = 2;
            } else {
                gProfileMenuIcons[slot] = 1;
            }
        } else {
            gProfileMenuIcons[slot] = 0;
        }
    }
}

// Unused: demoprofile.lyt has no load button (result 4). Would reload the save file and refresh the slot labels.
int LoadProfileData(void) {
    MemCardSystemPrepare();
    MemCardSystemLoad();
    UpdateSlotLabels();
    return 0;
}

// Unused: demoprofile.lyt has no save button (result 5). Would request a save, refresh the slot labels and return 0.
int SaveAndUpdateSlotLabels(void) {
    MemCardSystemSave();
    UpdateSlotLabels();
    return 0;
}

// Makes the slot current and returns 1 (a filled one also sets gSelectedSlotName, never read); an empty one first
// asks for a name (Back returns 0: the screen shows again), then is cleared, named and saved (MemCardSystemSave).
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

// For each slot hides group slot + 1 when its 3 career paths and 2 challenge paths are done (every event at S), else
// its twin, group slot + 11; then menu index (slot << 1) + that flag, for the current slot (twins share one spot).
void RefreshProfileSlotIcons(void) {
    int current = IdentGetCurrentSlot();
    
    for (int slot = 0; slot < 4; slot++) {
        unsigned int allPathsDone = 1;
        for (int j = 0; j < 3; j++) if (!IsCareerPathDoneInSlot(j, slot)) allPathsDone = 0;
        for (int j = 0; j < 2; j++) if (!IsChallengePathDoneInSlot(j, slot)) allPathsDone = 0;
        if (allPathsDone) UIHideGroup(slot + 1);
        else UIHideGroup(slot + 11);
        if (slot == current) UISetMenuIndex((slot << 1) + allPathsDone);
    }
}


// Accepts a filled slot at once; an empty one asks "Create Profile" Yes/No (starts on Yes) and is accepted on Yes.
int ValidateProfileCreation(int slot) {
    return !IdentIsSlotEmpty(slot) || ShowYesNoDialogWithPoll(GetLocalizedString("Profile:TITLE"),
                                                              GetLocalizedString("Profile:CONFIRM_CREATE"), 0);
}

// The profile screen (see top): loops until a slot is current (returns 1) or Back (0). Load (4), save (5): never.
int DisplayProfileMenu(void) {
    MenuItem items[] = {
        MenuItem(RefreshProfileSlotIcons),
        MenuItem("slot_1",gProfileMenuSlotNames[0], NoCaption()),
        MenuItem("slot_1", ValidateProfileCreation, 0),
        MenuItem("icon_1",UIMAP_INT,&gProfileMenuIcons[0],0,0),
        MenuItem("slot_2",gProfileMenuSlotNames[1], NoCaption()),
        MenuItem("slot_2", ValidateProfileCreation, 1),
        MenuItem("icon_2",UIMAP_INT,&gProfileMenuIcons[1],0,0),
        MenuItem("slot_3",gProfileMenuSlotNames[2], NoCaption()),
        MenuItem("slot_3", ValidateProfileCreation, 2),
        MenuItem("icon_3",UIMAP_INT,&gProfileMenuIcons[2],0,0),
        MenuItem("slot_4",gProfileMenuSlotNames[3], NoCaption()),
        MenuItem("slot_4", ValidateProfileCreation, 3),
        MenuItem("icon_4",UIMAP_INT,&gProfileMenuIcons[3],0,0),
        MenuItem("load",UIMAP_BUTTON,0,4,0),
        MenuItem("save",UIMAP_BUTTON,0,5,0),
        MenuItem(kKeyEscape, kUIDialogBack),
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

// Unused: (see top) would fill the selection menu's labels ("???": no US text for PlayerName:N or :EMPTY), info texts
// (lifetime score, achievement category 0; no info widget) and which slots can be picked (empty: if emptyAvailable).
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
            SafeSprintf(key, 100, "PlayerName:%d", slot + 1);  // 100 bytes including NUL
            const char* src = GetLocalizedString(key);
            SafeStrCopy(name, src, 18);
            FormatIntegerBuffer(description, 100, AchievementsGetForSlot(0, slot));
            gProfileSlotAvailable[slot] = 1;
        }
    }
}

// Unused: (see top) would disable groups 1-4 for slots that can't be picked and set menu index = the current slot,
// which with two buttons a slot (the twins) lands on slot current / 2, rounded down.
void InitProfileSlotMenu(void) {
    u8* available = gProfileSlotAvailable;
    for (int i = 0; i < kIdentitySlotCount; i++, available++) {
        if (!*available) {
            UIDisableGroup(i + 1);
        }
    }
    UISetMenuIndex(IdentGetCurrentSlot());
}

// Unused: (see top) would show demoprofile.lyt with confirm called on a slot press; returns 0 on Back, else 1 with
// the result in *slot (if given): 0 to 3, the slot (the layout has no load or save button, so 4 and 5 never come).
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
        MenuItem("load",UIMAP_BUTTON,0,4,0),
        MenuItem("save",UIMAP_BUTTON,0,5,0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd
    };
    MenuDesc desc={"demoprofile.lyt",0,0,0,0};
    desc.items = items;
    InitializePlayerProfiles(create);
    int result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (result == -1) return 0;
    if (slot) *slot = result;
    return 1;
}

// Unused: (see top) an empty slot is accepted at once; a filled one asks for confirmation.
int ValidateProfileOverwrite(int slot) {
    if (IdentIsSlotEmpty(slot)) return 1;
    const char* message = "Do you really want overwrite this profile?";
    return ShowYesNoDialogWithPoll("Create Profile", message, 0);
}

// Unused: main_2.lyt has no new_game button (result 1). Would allow empty slots and ask before overwriting filled ones.
int SelectProfileToOverwrite(int* slot) { return ShowProfileSelectionMenu(slot, ValidateProfileOverwrite, 1); }
// Unused: main_2.lyt has no load button (result 2). An empty slot would disable its button in groups 1-4 but leave
// its twin in groups 11-14 enabled.
int SelectProfileToLoad(int* slot) { return ShowProfileSelectionMenu(slot, 0, 0); }

// MenuDoDemo's profile screen: sets the never-read gDemoProfileMenuShown and returns DisplayProfileMenu's result.
int RunDemoProfileMenu(void) {
    gDemoProfileMenuShown = 1;
    return DisplayProfileMenu();
}

// Unused: (main menu result 1, see top) would pick a slot to overwrite, then clear it, give it the default name and
// save (IsMemCardPresent is always 1).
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

// Unused: (main menu result 2, see top) would ask for a profile and make it current; nothing is read from the save.
void SelectAndLoadProfile(void) {
    int slot;
    if (SelectProfileToLoad(&slot)) {
        IdentSelectSlot(slot);
    }
}

// Sets the initial font scale to the control height divided by the font height.
void ProfileTextState::Enter(void) {
    int fontHeight = GetGTextFontHeight(font.font);
    font.scale = (f32)h / (f32)fontHeight;
}

// Moves the name cursor: key 0x6F one right (not past the end of text), key 0x20 one left (not below 0); either sets
// active and returns 1. Other keys return 0.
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

// Draws displayed in font at the control's position: white text while active, else black text over a white quad as
// wide as text; then a 0xFFFFD03F cursor quad after the first cursor characters of text.
void ProfileTextState::Draw(void) {
    f32 x, y;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    if (active) font.color = 0xFFFFFFFF;
    else {
        font.color = 0xFF000000;
        DrawColoredQuad(0xFFFFFFFF, x, y, x + font.Width(text), y - (f32)H(), 0.0f);
    }
    font.Draw(displayed, x, y, kProfileTextDepth);
    char prefix[18];
    sprintf(prefix, "%*.*s", cursor, cursor, text);
    f32 width = font.Width(prefix);
    f32 cursorX = x + width;
    DrawColoredQuad(0xFFFFD03F, cursorX - kProfileTextDepth, y, kProfileTextDepth + cursorX,
               y - (f32)h, 0.0f);
}

// Sets font.scale to the smaller of (h / 4 - 5.5) / the font height and (w / 10 - 5.5) / the width of "BS" at the
// current scale, then clears upper and toggles shift: upper ends set, with shiftLabel from "UIKeyboard:SHIFT_UPPER".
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
