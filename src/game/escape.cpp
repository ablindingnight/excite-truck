// In-race pause ("escape") menu (0x8000C7CC-0x8000D7D8): resume/restart/options/quit, the
// confirmation dialog and the "missing controller" popup, drawn from esclyt.val. "escape:" in its
// debug message suggests escape.cpp; function names are guesses.
// Talks to: gameloop, overlay, ovlayout, dashhelper, locale, mixer.
#include "game/common.h"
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

// Camera: common.h's PlainValMatrix.
extern "C" {
void UpdateUIPulse(int unk);
void PlayNextSound(void);
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h);
const char* GetLocalizedString(const char* key);
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...);
int SafeSprintf(char* buf, int size, const char* fmt, ...);
void GetUIPulseGlow(u8* alpha, f32* scale, u32* color, int unk);
void DrawLayoutArtPart(ILayout* layout, GartElem* item, const char* set, int index);
void DrawTextElementf(TextElem* item, const char* fmt, ...);
void DrawTextElemDefault(TextElem* item);
void FlushDashDrawing(void);
void ResetTevAlpha(void);
}  // extern "C"
int fn_800075A0(int);
extern "C" {
int GetPlayerController(int player);
int GetControllerConnectionStatus(int pad);
int LeagueGetPlayerCount(void);
void DrawOverlayBox(GartElem* item, u32 color, gArtSet* set);
void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, u32 unk);
void DrawFormattedText(f32 scale, u32 color, u32 flags, f32 x, f32 y, f32 w, const char* fmt, ...);
void* AllocateVolumeHandle(const char* name);
void SetVolumeClamped(void* p, f32 value);
ILayout* LoadOverlayLayout(const char* name);
Sound2D* CreateSound2D(const char* name, int flags);
void FreeVolumeHandle(void** p);
f32 GetEffectsVolume(void);
int fn_80265D64(void);
void PausePhysics(void);
void SetPrimaryOnlyFlag(void);
void ClearSoundPrimaryOnly(void);
void DebugPrint(const char* fmt, ...);
void ResumePhysics(void);
int IsTutorialTaskActive(void);
}
int OptE3Demo(void);

static const char* lbl_802FC098[] = {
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
void* gEscapeVolumeHandle;
ILayout* gEscapeLayout;
Sound2D* gPauseOnSound;
Sound2D* gPauseOffSound;
s32 gMissingController;  // missing controller index

static int fn_8000C7CC(void) { return OptE3Demo() == 0; }

static int IsEscapeMenuItemShown(int item) {
    if (fn_8000C7CC()) {
        return 1;
    }
    return item != 2;
}

static int IsEscapeMenuItemEnabled(int item) { return 1; }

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
    PlayNextSound();
    return 1;
}

static void DrawEscapeConfirm(void) {
    const char** text;
    int i;
    PlainValMatrix cam;
    char name[32];
    char label[32];
    TextElem item;

    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    DrawDashSolidRect(0x7F000000, -428.0f, 241.0f, 855.0f, 482.0f);
    if (gEscapeLayout) {
        const char* choices[2] = {"Generic:YES", "Generic:NO"};
        DrawLayoutTextF(gEscapeLayout, "confirm_title", "%s", GetLocalizedString(lbl_802FC098[gEscapeMenuItem]));
        DrawLayoutTextF(gEscapeLayout, "confirm_msg", "%s", GetLocalizedString("Pause:CONFIRM"));
        for (i = 0, text = choices; i < 2; i++, text++) {
            SafeSprintf(name, sizeof(name), "item%d_button", i + 1);
            SafeSprintf(label, sizeof(label), "item%d", i + 1);
            item = *gEscapeLayout->Find(label);
            int selected = 0;
            u8 alpha = 0xFF;
            f32 pulse = 0.0f;
            if ((i == 0 && gEscapeConfirmYes) || (i == 1 && !gEscapeConfirmYes)) {
                selected = 1;
            }
            if (selected) {
                GetUIPulseGlow(&alpha, &pulse, &item.color, 1);
            }
            GartElem* art = gEscapeLayout->FindBox(name);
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

static int FindMissingController(void) {
    for (int i = 0; i < LeagueGetPlayerCount(); i++) {
        if (fn_800075A0(i) && !GetControllerConnectionStatus(GetPlayerController(i))) {
            return i;
        }
    }
    return -1;
}

static void DrawMissingControllerPopup(void) {
    f32 x;
    f32 y;
    if (gEscapeLayout) {
        GartElem* box = gEscapeLayout->FindBox("popup_box");
        if (box) {
            DrawOverlayBox(box, 0x96FFFFFF, gEscapeLayout->FindSet("popup_box_art"));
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
    gPauseOnSound = CreateSound2D("pauseon.sfx", 0);
    gPauseOffSound = CreateSound2D("pauseoff.sfx", 0);
    gMissingController = -1;
}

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

void ShowMissingControllerMenu(int (*callback)(int), void (*draw)(void), int item) {
    OpenEscapeMenu(callback, draw, item);
    gMissingControllerShown = 1;
}

void EnterEscapeMenu(void) {
    if (gPauseOnSound) {
        gPauseOnSound->SetVolume(GetEffectsVolume());
        gPauseOnSound->Play();
    }
    if (!fn_80265D64()) {
        PausePhysics();
    }
    SetPrimaryOnlyFlag();
    gEscapeMenuItem = 0;
    SetVolumeClamped(gEscapeVolumeHandle, 0.0f);
    UpdateUIPulse(1);
}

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

void UpdateMissingController(void) {
    if (gMissingControllerShown) {
        gMissingController = FindMissingController();
        if (gMissingController == -1) {
            gMissingControllerShown = 0;
        }
    }
}

void DrawEscapeMenu(void) {
    PlainValMatrix cam;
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
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    DrawDashSolidRect(0x7F000000, -428.0f, 241.0f, 855.0f, 482.0f);
    if (gMissingControllerShown) {
        DrawMissingControllerPopup();
        return;
    }
    if (gEscapeLayout) {
        DrawLayoutTextF(gEscapeLayout, "title", "%s", GetLocalizedString("Pause:TITLE"));
        for (i = 0, text = lbl_802FC098; i < 4; i++, text++) {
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
                GartElem* art = gEscapeLayout->FindBox(name);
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
    PlayNextSound();
    return 1;
}

int IsEscapeMenuActive(void) { return gEscapeMenuActive; }

int CheckForMissingController(void) {
    if (gEscapeMenuActive) {
        return -1;
    }
    return FindMissingController();
}
