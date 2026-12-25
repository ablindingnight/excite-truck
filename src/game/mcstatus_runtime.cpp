// Wireless privacy warning shown by name entry, and memory card status registration.
// Called by: nameent. Where this unit begins and ends is unproven.
#include "game/common.h"
#include "game/mcstatus_runtime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/joy.h"
#include "game/uiapi.h"



// Shows the "Wireless Warning" box when the owning pad (any pad when GetInputChannel is -1) has bit 0 of info.b set;
// rjoy sets only 0x10 and 0x20 there, so the box does not show. ShowNameEntryWarning calls it.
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
