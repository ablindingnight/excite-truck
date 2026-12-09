// Wireless privacy warning shown by name entry, and memory card status registration.
// Unit boundary reconstructed (warning + startup). Retail source boundary unverified. User-approved 2026-11-17.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/joy.h"

extern "C" {
s32 GetInputChannel(void);
int ReadJoyStatus(JoyStatus* info, int ch);
void ShowOkDialog(const char* title, const char* msg);
}

MenuItem lbl_804988D8;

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
