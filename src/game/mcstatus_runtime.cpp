// Runs but does nothing: when the keyboard opens for a new profile, the game checks whether to show
// a privacy warning. The game never marks a Wii Remote as needing that warning.
// Unused: the message would warn that another wireless receiver might pick up the name being entered.
// Talks to: nameent, joy, rjoy, uiapi.
#include "game/common.h"
#include "game/mcstatus_runtime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/joy.h"
#include "game/uiapi.h"



// Runs but does nothing: name entry checks the first Wii Remote. A disconnected Wii Remote cannot
// trigger the warning, and the game never sets the warning for a connected one.
// Unused: if the menu accepted input from any Wii Remote, the game would check all four.
void ShowWirelessWarning(void) {
    JoyStatus all;
    JoyStatus one;
    int ch = GetInputChannel();
    int warn = 0;
    if (ch == -1) {
        for (int i = 0; i < 4; i++) {
            if (ReadJoyStatus(&all, i) && (all.info.b & 1)) {
                warn = 1;
            }
        }
    } else if (ReadJoyStatus(&one, ch) && (one.info.b & 1)) {
        warn = 1;
    }
    if (warn) {
        ShowOkDialog("Wireless Warning", "Any information you enter might be picked up by another wireless receiver");
    }
}
