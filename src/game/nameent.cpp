// Name entry: the on-screen keyboard menu that asks for a player name and fills the caller's buffer
// (RunNameEntryMenu stores nothing). Its one live caller, the profile screen, makes the result a new slot's name
// (profile.cpp). EditDefaultPlayerName, which would store it as the slot's default name, is unused.
// Layout "namenter.lyt". Talks to: keyboard, ident, opsound.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/mcstatus_runtime.h"
#include "game/nameent.h"
#include "game/uiapi.h"
#include "game/ident.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/red.h"



// The keyboard (keyboard.cpp).
#include "game/namechooser.h"

#include "game/stringlist.h"
#include "game/keycode.h"
#include "game/menucaption.h"

// The "Back" button of "namenter.lyt", as it numbers it.
enum NameEntryGroup { kNameGroupBack = 12 };

NameChooser* gNameChooserPtr;

// Ends the dialog with result -2 once the name chooser is done.
int CheckIfDone(int* result) {
    if (gNameChooserPtr->IsDone()) {
        *result = -2;
        return 1;
    }
    return 0;
}

// Hides layout group 12, shows the wireless warning (a dialog only when a controller reports it), hides group 31 and
// shows group 12 again.
void ShowNameEntryWarning(void) {
    UIHideGroup(kNameGroupBack);
    ShowWirelessWarning();
    UIHideGroup(kUIGroupBehindPopup);
    UIShowGroup(kNameGroupBack);
}

// Runs the keyboard dialog (namenter.lyt) on name, after appending a '_' to it; returns whether the dialog ended with
// anything but -1.
int RunNameEntryMenu(char* name, int maxLen) {
    strcat(name, "_");
    gNameChooserPtr = new ("name_chooser") NameChooser(name, maxLen);
    StringList list(10, 32);
    for (int i = 0; i < 10; i++) {
        list.Add("ENTER NAME", 0);
    }
    MenuItem items[] = {
        MenuItem(ShowNameEntryWarning),
        CaptionItem("player", "", 4),
        MenuItem("namechooser", UIMAP_CONTROL, gNameChooserPtr, 0, 0),
        MenuItem("circle_list", UIMAP_STRING_LIST, &list, 0, 0),
        MenuItem(UiAnimeTick),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"namenter.lyt", items, CheckIfDone, 0, 0};
    int ok = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) != kUIDialogBack;
    delete gNameChooserPtr;
    gNameChooserPtr = NULL;
    return ok;
}

// Unused: only uioptions.cpp RunOptionsScreen calls it, and nothing calls that. Edits the slot's default name with
// room for 19 characters, starting empty when the current one contains Player-, Guest or Driver-; stores the result
// when it changed and is not empty.
void EditDefaultPlayerName(int slot) {
    char name[32];
    strcpy(name, IdentGetDefaultName(slot));
    if (strstr(name, "Player-") || strstr(name, "Guest") || strstr(name, "Driver-")) {
        strcpy(name, "");
    }
    if (RunNameEntryMenu(name, 19) && strcmp(IdentGetDefaultName(slot), name) && strcmp(name, "")) {
        IdentSetDefaultName(name, slot);
    }
}
