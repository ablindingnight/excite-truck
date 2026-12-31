// Settings menus: the display and audio menus (each a pair of option
// cyclers, a screen adjust entry and back/exit), the screen adjust page, and the option cycler
// itself, which steps an int through a NULL-terminated list of labels.
// The cyclers (StringMulti) pick standard or widescreen and mono or stereo; the screen-adjust page is
// "s_adjust.lyt". Talks to: locale, mrender, opsound.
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

// Hides layout group 0x1F when rivals are not enabled.
void HideRivalsOption(void) {
    if (!AreRivalsEnabled()) {
        UIHideGroup(0x1F);
    }
}

// Unused Escape callback for the old options dialogs. Sets the menu animation to forward and returns 1.
int AdjustMenuForward(int) { return AdvanceMenu(); }

// With a non-NULL result it moves layout group 7 vertically by 5 a call (UIMoveGroup), the slide going toward 0 while
// UIGetMenuIndex() is 2 and toward 70 otherwise (it stays between 0 and 70). Then applies the display type and the
// sound mode when either was changed by its cycler.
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

// Shows the screen adjust page (s_adjust.lyt) until it is left with Escape.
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

// Runs the display and audio menu on the given layout, with the cyclers starting at the current display type
// (standard or widescreen) and sound mode (mono, stereo or Dolby Pro Logic II). Choosing the adjust entry (result 3)
// opens the adjust page and then comes back; any other result ends it, applying the settings once more.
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
