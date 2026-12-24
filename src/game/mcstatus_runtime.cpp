// Wireless privacy warning shown by name entry, and memory card status registration.
// Called by: nameent. Where this unit begins and ends is unproven.
#include "game/common.h"
#include "game/mcstatus_runtime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/joy.h"
#include "game/uiapi.h"

extern "C" {
}


extern "C" void ShowWirelessWarning(void) {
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
