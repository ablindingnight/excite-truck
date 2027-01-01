// Race pause menu. Replay has separate controls. The closing, post-race and results overlays block
// both the pause request and the missing-controller check for that player.
// 1. When the race accepts Plus, the menu opens on Resume and pauses physics. The Wii Remote that
//    opened it controls it. Up and Down wrap through Resume, Restart, Sound and Quit. On this list press 2
//    to choose, or 1 or Plus to resume. Press 1 in the volume menu to return to the pause menu with Sound selected.
// 2. Restart asks physics to start over, disables awards for the player cars and clears the race's
//    pending achievements. Quit asks for confirmation, initially No. Yes aborts the race. During a
//    Tutorial task, Quit skips confirmation and requests a restart at the lesson list.
// 3. During normal racing, outside HOME, popups, the loading wait and world fades, and when Tutorial
//    allows a pause, the first player allowed to pause whose controller is disconnected gets a warning.
//    That player owns the menu. The warning ignores buttons until every such player has a controller.
//    Reconnecting then reveals the pause choices without resuming the race.
// Unused: the E3 demo would hide Sound. The shipped game starts with demo mode off.
// Talks to: gameloop changes modes, overlay and tutorial gate the warning, ovlayout reads esclyt.val,
// and physics, mixer and sound handle pausing and the menu sounds.
#include "game/overlay.h"
#include "game/common.h"
#include "game/layoutart.h"
#include "game/tutorial.h"
#include "game/league.h"
#include "game/physics.h"
#include "game/mixer.h"
#include "game/rjoy.h"
#include "game/stub16.h"
#include "game/cmdline.h"
#include "game/escape.h"
#include "game/uidraw.h"
#include "game/ovlayout.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/gart.h"
#include "game/keycode.h"
#include "game/dashhelper.h"


// Text keys for the four pause menu items, in menu order (item 3, quit, asks for confirmation).
static const char* gEscapeMenuTextKeys[] = {
    "Pause:RESUME",
    "Pause:RESTART",
    "Pause:OPTIONS",
    "Pause:QUIT",
};


s32 gEscapeMenuItem;                  // selected item
u8 gEscapeMenuActive;                   // menu still active when left
bool gEscapeConfirming;                 // confirm dialog up
bool gEscapeConfirmYes;                 // confirm "yes" selected
bool gMissingControllerShown;                 // missing controller popup up
int (*gEscapeMenuCallback)(int item);     // item callback
void (*gEscapeMenuDrawCallback)(void);        // background draw callback
VolumeHandle* gEscapeVolumeHandle;
ILayout* gEscapeLayout;
Sound2D* gPauseOnSound;
Sound2D* gPauseOffSound;
s32 gMissingController;  // missing controller index

// Unused: the E3 switch would hide Options. Normal startup leaves it clear.
static int AreEscapeOptionsAllowed(void) { return OptE3Demo() == 0; }

// Hides only item 2 when escape options are disallowed. Otherwise every item passes the visibility test.
static int IsEscapeMenuItemShown(int item) {
    if (AreEscapeOptionsAllowed()) {
        return 1;
    }
    return item != 2;
}

// All pause choices pass the enable check. Only the unused E3 option would hide item 2 from navigation.
static int IsEscapeMenuItemEnabled(int item) { return 1; }

// Keys for the quit confirmation: up and down switch between yes and no; escape, 'S' or no cancels the dialog;
// 'X' or enter on yes sends the quit item to the callback. Returns 1 when the key was used.
static int HandleEscapeConfirmKey(int key) {
    switch (key) {
    case kKeyUp:
        if (!gEscapeConfirmYes) {
            gEscapeConfirmYes = 1;
            UpdateUIPulse(1);
        }
        break;
    case kKeyDown:
        if (gEscapeConfirmYes) {
            gEscapeConfirmYes = 0;
            UpdateUIPulse(1);
        }
        break;
    case kKeyEscape:
    case 'S':
        gEscapeConfirmYes = 0;
    case 'X':
    case '\r':
        if (gEscapeConfirmYes) {
            if (IsEscapeMenuItemEnabled(gEscapeMenuItem)) {
                gEscapeMenuActive = 0;
                if (!gEscapeMenuCallback(gEscapeMenuItem)) {
                    gEscapeMenuActive = 1;
                }
            }
        } else {
            gEscapeConfirming = 0;
        }
        break;
    default:
        return 0;
    }
    PlayDashPressSound();
    return 1;
}

// Draws the quit confirmation: dimmed background, title (the chosen item's name), message, the two choices with the
// selected one pulsing, and the cancel and ok prompts.
static void DrawEscapeConfirm(void) {
    const char** text;
    int i;
    ValMatrix cam;
    char name[32];
    char label[32];
    TextElem item;

    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
    DrawDashSolidRect(0x7F000000, -428.0f, 241.0f, 855.0f, 482.0f);
    if (gEscapeLayout) {
        const char* choices[2] = {"Generic:YES", "Generic:NO"};
        DrawLayoutTextF(gEscapeLayout, "confirm_title", "%s", GetLocalizedString(gEscapeMenuTextKeys[gEscapeMenuItem]));
        DrawLayoutTextF(gEscapeLayout, "confirm_msg", "%s", GetLocalizedString("Pause:CONFIRM"));
        for (i = 0, text = choices; i < 2; i++, text++) {
            SafeSprintf(name, sizeof(name), "item%d_button", i + 1);
            SafeSprintf(label, sizeof(label), "item%d", i + 1);
            item = *gEscapeLayout->Find(label);
            u8 alpha = 0xFF;
            f32 pulse = 0.0f;
            int selected = (i == 0 && gEscapeConfirmYes) || (i == 1 && !gEscapeConfirmYes);
            if (selected) {
                GetUIPulseGlow(&alpha, &pulse, &item.color, 1);
            }
            GartElem* art = gEscapeLayout->FindGart(name);
            if (art) {
                if (!IsEscapeMenuItemEnabled(i)) {
                    art->color = (art->color & 0xFFFFFF) | 0x80000000;
                }
                DrawLayoutArtPart(gEscapeLayout, art, "menu_artset", selected ? 1 : 2);
                if (selected) {
                    GartElem button = *art;
                    button.pos.x -= 0.5f * button.w * pulse;
                    button.pos.y -= 0.5f * button.h * pulse;
                    button.w *= 1.0f + pulse;
                    button.h *= 1.0f + pulse;
                    button.color = ARGB(alpha, button.color >> 16, button.color >> 8, button.color);
                    DrawLayoutArtPart(gEscapeLayout, &button, "menu_artset", 1);
                }
            }
            DrawTextElementf(&item, "%s", GetLocalizedString(*text));
        }
        DrawTextElemDefault(gEscapeLayout->Find("cancel_prompt"));
        DrawTextElemDefault(gEscapeLayout->Find("ok_prompt"));
    }
    FlushDashDrawing();
    ResetTevAlpha();
}

// The first player whose controller is disconnected (and who can open the pause menu), or -1.
static int FindMissingController(void) {
    for (int i = 0; i < LeagueGetPlayerCount(); i++) {
        if (PlayerOverlayAllowsEscapeMenu(i) && !GetControllerConnectionStatus(GetPlayerController(i))) {
            return i;
        }
    }
    return -1;
}

// The scan checks the player's assigned controller. The player index selects the warning text.
static void DrawMissingControllerPopup(void) {
    f32 x;
    f32 y;
    if (gEscapeLayout) {
        GartElem* box = gEscapeLayout->FindGart("popup_box");
        if (box) {
            box->DrawOverlayBox(0x96FFFFFF, gEscapeLayout->FindSet("popup_box_art"));
        }
        DrawTextElemDefault(gEscapeLayout->Find("missing_ctrl_title"));
        TextElem* msg = gEscapeLayout->Find("missing_ctrl_msg");
        if (msg) {
            const char* names[2] = {"Pause:MISSING_CTRL_0", "Pause:MISSING_CTRL_1"};
            LayoutToScreenPos(&x, &y, msg->pos.x, msg->pos.y, msg->elemJust);
            DrawFormattedText(msg->scale, msg->color, msg->just, x, y, box->w - 34.0f, "%s",
                        GetLocalizedString(names[gMissingController]));
            FlushDashDrawing();
        }
    }
}

// Loads the pause menu layout (esclyt.val), the pause on and off sounds and a volume handle, and resets the menu state.
void InitEscapeMenu(void) {
    gEscapeMenuActive = 0;
    gEscapeConfirming = 0;
    gMissingControllerShown = 0;
    gEscapeMenuItem = 0;
    gEscapeMenuCallback = 0;
    gEscapeMenuDrawCallback = 0;
    gEscapeVolumeHandle = AllocateVolumeHandle("escape-menu");
    SetVolumeClamped(gEscapeVolumeHandle, 1.0f);
    gEscapeLayout = LoadOverlayLayout("esclyt.val");
    gPauseOnSound = CreateSound2D("pauseon.sfx", kSndClassUi);
    gPauseOffSound = CreateSound2D("pauseoff.sfx", kSndClassUi);
    gMissingController = -1;
}

// Frees what InitEscapeMenu made, clears the active, confirming and missing-controller flags (gameloop_end calls it).
void FreeEscapeMenu(void) {
    if (gPauseOnSound) {
        delete gPauseOnSound;
        gPauseOnSound = 0;
    }
    if (gPauseOffSound) {
        delete gPauseOffSound;
        gPauseOffSound = 0;
    }
    if (gEscapeLayout) {
        delete gEscapeLayout;
        gEscapeLayout = 0;
    }
    FreeVolumeHandle(&gEscapeVolumeHandle);
    gEscapeMenuActive = 0;
    gEscapeConfirming = 0;
    gMissingControllerShown = 0;
}

// Opens the menu with the item callback and a background draw callback; the callback gets the chosen item, and a
// nonzero return closes the menu.
void OpenEscapeMenu(int (*callback)(int), void (*draw)(void), int item) {
    gEscapeMenuCallback = callback;
    gEscapeMenuActive = 1;
    gEscapeConfirming = 0;
    gEscapeConfirmYes = 0;
    gMissingControllerShown = 0;
    gEscapeMenuDrawCallback = draw;
    gEscapeMenuItem = item;
    gMissingController = FindMissingController();
}

// Opens the menu in its missing-controller form, which shows the popup instead of the items.
void ShowMissingControllerMenu(int (*callback)(int), void (*draw)(void), int item) {
    OpenEscapeMenu(callback, draw, item);
    gMissingControllerShown = 1;
}

// Pause: plays the pause-on sound, pauses physics unless a network session is active, sets the sound primary-only
// flag, selects item 0 and sets the escape-menu volume handle to 0.
void EnterEscapeMenu(void) {
    if (gPauseOnSound) {
        gPauseOnSound->SetVolume(GetEffectsVolume());
        gPauseOnSound->Play();
    }
    if (!IsNetworkSessionActive()) {
        PausePhysics();
    }
    SetPrimaryOnlyFlag();
    gEscapeMenuItem = 0;
    SetVolumeClamped(gEscapeVolumeHandle, 0.0f);
    UpdateUIPulse(1);
}

// Unpause: plays the pause-off sound, restores volume, and resumes physics unless the menu was still marked active.
void LeaveEscapeMenu(void) {
    if (gPauseOffSound) {
        gPauseOffSound->SetVolume(GetEffectsVolume());
        gPauseOffSound->Play();
    }
    SetVolumeClamped(gEscapeVolumeHandle, 1.0f);
    ClearSoundPrimaryOnly();
    if (gEscapeMenuActive) {
        DebugPrint("escape: leave with still active!");
        gEscapeMenuActive = 0;
    } else {
        ResumePhysics();
    }
}

// Clears the warning when no eligible player is missing a controller. The pause menu stays open.
void UpdateMissingController(void) {
    if (gMissingControllerShown) {
        gMissingController = FindMissingController();
        if (gMissingController == -1) {
            gMissingControllerShown = 0;
        }
    }
}

// Draws the menu: the confirmation if open, otherwise the game's background callback, dimmed screen and then either
// the missing controller popup or the title and items (the selected item pulses). Items that are hidden are skipped.
void DrawEscapeMenu(void) {
    ValMatrix cam;
    const char** text;
    char name[32];
    int i;
    char label[32];
    TextElem item;

    if (gEscapeConfirming) {
        DrawEscapeConfirm();
        return;
    }
    if (gEscapeMenuDrawCallback) {
        gEscapeMenuDrawCallback();
    }
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
    DrawDashSolidRect(0x7F000000, -428.0f, 241.0f, 855.0f, 482.0f);
    if (gMissingControllerShown) {
        DrawMissingControllerPopup();
        return;
    }
    if (gEscapeLayout) {
        DrawLayoutTextF(gEscapeLayout, "title", "%s", GetLocalizedString("Pause:TITLE"));
        for (i = 0, text = gEscapeMenuTextKeys; i < 4; i++, text++) {
            if (IsEscapeMenuItemShown(i)) {
                SafeSprintf(name, sizeof(name), "item%d_button", i);
                SafeSprintf(label, sizeof(label), "item%d", i);
                bool selected = i == gEscapeMenuItem;
                item = *gEscapeLayout->Find(label);
                u8 alpha = 0xFF;
                f32 pulse = 0.0f;
                if (selected) {
                    GetUIPulseGlow(&alpha, &pulse, &item.color, 1);
                }
                if (!IsEscapeMenuItemEnabled(i)) {
                    item.color = (item.color & 0xFFFFFF) | 0x80000000;
                }
                // Dim disabled art in the layout. Pulse a copy of the selected button so its stored size stays fixed.
                GartElem* art = gEscapeLayout->FindGart(name);
                if (art) {
                    if (!IsEscapeMenuItemEnabled(i)) {
                        art->color = (art->color & 0xFFFFFF) | 0x80000000;
                    }
                    DrawLayoutArtPart(gEscapeLayout, art, "menu_artset", selected ? 1 : 2);
                    if (selected) {
                        GartElem button = *art;
                        button.pos.x -= 0.5f * button.w * pulse;
                        button.pos.y -= 0.5f * button.h * pulse;
                        button.w *= 1.0f + pulse;
                        button.h *= 1.0f + pulse;
                        button.color = ARGB(alpha, button.color >> 16, button.color >> 8, button.color);
                        DrawLayoutArtPart(gEscapeLayout, &button, "menu_artset", 1);
                    }
                }
                DrawTextElementf(&item, "%s", GetLocalizedString(*text));
            }
        }
        DrawTextElemDefault(gEscapeLayout->Find("cancel_prompt"));
        DrawTextElemDefault(gEscapeLayout->Find("ok_prompt"));
    }
    FlushDashDrawing();
    ResetTevAlpha();
}

// The quit confirmation handles keys first. While the controller warning is shown, return unhandled.
// On the main list, Escape or S chooses Resume. X or Enter takes the highlighted row.
int HandleEscapeMenuKey(int key) {
    if (gEscapeConfirming) {
        return HandleEscapeConfirmKey(key);
    }
    if (gMissingControllerShown) {
        return 0;
    }
    switch (key) {
    case kKeyEscape:
        gEscapeMenuActive = 0;
        if (!gEscapeMenuCallback(0)) {
            gEscapeMenuActive = 1;
        }
        break;
    case kKeyUp:
        gEscapeMenuItem = (gEscapeMenuItem + 3) % 4;
        while (!IsEscapeMenuItemShown(gEscapeMenuItem) || !IsEscapeMenuItemEnabled(gEscapeMenuItem)) {
            gEscapeMenuItem = (gEscapeMenuItem + 3) % 4;
        }
        UpdateUIPulse(1);
        break;
    case kKeyDown:
        gEscapeMenuItem = (gEscapeMenuItem + 1) % 4;
        while (!IsEscapeMenuItemShown(gEscapeMenuItem) || !IsEscapeMenuItemEnabled(gEscapeMenuItem)) {
            gEscapeMenuItem = (gEscapeMenuItem + 1) % 4;
        }
        UpdateUIPulse(1);
        break;
    case 'S':
        gEscapeMenuItem = 0;
    case 'X':
    case '\r':
        if (gEscapeMenuItem == 3 && !IsTutorialTaskActive()) {
            gEscapeConfirming = 1;
            gEscapeConfirmYes = 0;
            break;
        }
        if (IsEscapeMenuItemEnabled(gEscapeMenuItem)) {
            gEscapeMenuActive = 0;
            if (!gEscapeMenuCallback(gEscapeMenuItem)) {
                gEscapeMenuActive = 1;
            }
        }
        break;
    default:
        return 0;
    }
    PlayDashPressSound();
    return 1;
}

// Reads the pause menu flag. Its choice callback always returns 1. The volume menu can reopen the pause menu.
int IsEscapeMenuActive(void) { return gEscapeMenuActive; }

// Index of a player with a missing controller, or -1 (also -1 while the menu is open).
int CheckForMissingController(void) {
    if (gEscapeMenuActive) {
        return -1;
    }
    return FindMissingController();
}
