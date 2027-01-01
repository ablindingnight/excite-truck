// Unused: separate display, audio and screen adjustment menus. The main menu opens a newer Options
// screen instead of the old one that leads here.
// The old code prepares both selectors, but display.lyt has just the display selector and audio.lyt
// just the audio selector. Both wrap around. A widescreen Wii would override a standard display request.
// The sound choices are mono, stereo and Dolby Pro Logic II. The mixer ignores changes from this menu.
// Neither layout has an Adjust button. Opening the adjustment page directly would stop the game
// because s_adjust.lyt is missing. Even with a layout the arrow keys would make no adjustment.
// Talks to: uioptions, uiapi, locale, mixer, mrender, carrival.
#include "game/mrender.h"
#include "game/mem.h"
#include <stdarg.h>
#include "game/common.h"
#include "game/mathutil.h"
#include "game/uiapi.h"
#include "game/carrival.h"
#include "game/mixer.h"
#include "game/uianime.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/menuwidget_inl.h"
#include "game/keycode.h"
#include "game/setmenu.h"


// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.
// Steps *value through a NULL-terminated list of labels.
class StringMulti : public MenuWidget {
public:
    // SetupDisplayAudioMenu uses this for both selectors. Each keeps the value
    // pointer and a list of label pointers counted up to the null terminator.
    StringMulti(int* value, const char* label, ...) {
        va_list args;
        va_start(args, label);
        count = 0;
        do {
            count++;
        } while (va_arg(args, const char*) != NULL);
        va_end(args);
        labels = new ("StringMulti") const char*[count];
        va_start(args, label);
        int i = 0;
        do {
            labels[i++] = label;
            label = va_arg(args, const char*);
        } while (label != NULL);
        va_end(args);
        this->value = value;
    }
    // Unused options menu. Frees the choice's array of label pointers, leaving the localized strings alone.
    virtual ~StringMulti(void) { delete[] labels; }
    // Unused options menu. Moves the sound or display index back one choice, wrapping from first to last.
    virtual void Prev(void) { *value = (*value + count - 1) % count; }
    // Unused options menu. Advances the sound or display index, wrapping from the last choice to the first.
    virtual void Next(void) { *value = (*value + 1) % count; }
    // Unused options menu. Returns the localized label at the current sound or display index.
    virtual const char* Current(void) { return labels[*value]; }

    const char** labels;  // offset 0x10
    int count;            // offset 0x14
    int* value;           // offset 0x18
};


int gMenuSoundMode;  // sound mode
int gMenuDisplayType;  // widescreen mode
int gAppliedSoundMode;  // sound mode applied
int gAppliedDisplayType;  // widescreen mode applied
int gDisplayMenuSlide;

// Unused: would ask to hide the rivals group when rivals are off. Neither layout has anything in that group.
void HideRivalsOption(void) {
    if (!AreRivalsEnabled()) {
        UIHideGroup(0x1F);
    }
}

// Unused Escape callback for the old options dialogs. Sets the menu animation to forward and returns 1.
int AdjustMenuForward(int) { return AdvanceMenu(); }

// Unused: would request a vertical slide of up to five units per poll. With the cursor on the third menu
// item the group would slide back towards its starting position. Elsewhere it would slide up to 70 units
// away. Neither layout has anything in the group to move. The final call skips the slide. Every call would
// send display changes to the renderer and sound changes to the mixer, which ignores them.
int UpdateDisplayAudioMenu(int* result) {
    if (result) {
        int left = UIGetMenuIndex() == 2;
        int adjust = gDisplayMenuSlide;
        int v;
        if (left) {
            v = adjust - 5;
            v = MaxI(0, v);
        } else {
            v = adjust + 5;
            v = MinI(70, v);
        }
        int d = v - adjust;
        gDisplayMenuSlide += d;
        if (d) {
            UIMoveGroup(7, 0, d);
        }
    }
    if (gMenuDisplayType != gAppliedDisplayType) {
        gAppliedDisplayType = gMenuDisplayType;
        DebugPrint("WSM: %d", gMenuDisplayType);
        SetDisplayType(gMenuDisplayType);
    }
    if (gMenuSoundMode != gAppliedSoundMode) {
        gAppliedSoundMode = gMenuSoundMode;
        MixerSetSoundMode(gMenuSoundMode);
    }
    return 0;
}

// Unused screen adjustment callback. Ignores the arrow key's step and returns zero.
int AdjustMenuOnStep(int) { return 0; }

// Unused: would request the missing s_adjust.lyt layout and stop before accepting input.
void ShowAdjustMenu(void) {
    MenuItem items[] = {
        MenuItem(kKeyEscape, -1, AdjustMenuForward),
        MenuItem(kKeyUp, -10, AdjustMenuOnStep),
        MenuItem(kKeyDown, 10, AdjustMenuOnStep),
        MenuItem(kKeyLeft, -1, AdjustMenuOnStep),
        MenuItem(kKeyRight, 1, AdjustMenuOnStep),
        MenuItem(UiAnimeTick),
        MenuItem(HideRivalsOption),
        sMenuEnd,
    };
    MenuDesc desc = {"s_adjust.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Unused: would prepare both selectors from the current settings and run the given layout.
// An Adjust button would request the missing adjustment page. Other results end the loop
// and check once more for changed settings.
void SetupDisplayAudioMenu(const char* layout) {
    gAppliedDisplayType = gMenuDisplayType = GetDisplayType();
    StringMulti display(&gMenuDisplayType, GetLocalizedString("Display:STANDARD"),
                        GetLocalizedString("Display:WIDESCREEN"), NULL);
    gAppliedSoundMode = gMenuSoundMode = GetSoundMode();
    StringMulti audio(&gMenuSoundMode, GetLocalizedString("Audio:MONO"), GetLocalizedString("Audio:STEREO"),
                      GetLocalizedString("Audio:DOLBY_PRO_LOGIC_II"), NULL);
    MenuItem items[] = {
        MenuItem("display", 16, NULL, (MenuArg)&display, 0),
        MenuItem("audio", 16, NULL, (MenuArg)&audio, 0),
        MenuItem(kKeyEscape, -1, AdjustMenuForward),
        MenuItem("adjust", UIMAP_BUTTON, NULL, 3, 0),
        MenuItem(UiAnimeTick),
        MenuItem(HideRivalsOption),
        sMenuEnd,
    };
    MenuDesc desc = {layout, items, UpdateDisplayAudioMenu, 0, 0};
    for (;;) {
        gDisplayMenuSlide = 0;
        if (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) != 3) {
            break;
        }
        ShowAdjustMenu();
    }
    UpdateDisplayAudioMenu(NULL);
}

// Unused audio.lyt dialog. Offers mono, stereo and Dolby Pro Logic II on the old options screen.
void LoadAudioLayout(void) { SetupDisplayAudioMenu("audio.lyt"); }

// Unused display.lyt dialog. Offers standard and widescreen on the old options screen.
void LoadDisplayLayout(void) { SetupDisplayAudioMenu("display.lyt"); }
