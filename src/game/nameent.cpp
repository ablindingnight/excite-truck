// Opens the on-screen keyboard when the player chooses an empty profile. A name can have up to ten characters.
// With the keyboard selected, Back erases one character at a time. Pressing Back with the name empty
// cancels entry and leaves the profile empty.
// DONE accepts a nonempty name. The profile screen then selects the empty profile, clears its data,
// sets the new name and tries to save.
// Runs but does nothing: the game checks whether to show a wireless privacy warning, but the Wii Remotes
// never report the condition that would trigger it.
// Unused: a separate menu would edit a default player name. The game's Options screen never opens that menu.
// Talks to: profile, keyboard, uiapi, mcstatus_runtime, ident, mcsys.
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

// Close the keyboard once the player chooses DONE with a nonempty name.
int CheckIfDone(int* result) {
    if (gNameChooserPtr->IsDone()) {
        *result = -2;
        return 1;
    }
    return 0;
}

// Hide the Back label while checking for the wireless privacy warning, then show the label again.
// The game also tries to hide items behind a popup, but this layout has no such items.
void ShowNameEntryWarning(void) {
    UIHideGroup(kNameGroupBack);
    ShowWirelessWarning();
    UIHideGroup(kUIGroupBehindPopup);
    UIShowGroup(kNameGroupBack);
}

// Add an underscore as the cursor and let the player edit the name. Report whether the player accepted
// the name. The profile screen handles saving.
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

// Unused: the old options menu would start with the default name unless it contained "Player-",
// "Guest" or "Driver-" anywhere. In those cases the keyboard would start empty.
// Confirming a different, nonempty name would replace the default.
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
