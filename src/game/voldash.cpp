// Code 0x8020CF68-0x8020DE24, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8020CF68_.c), where its functions match exactly.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.
// C++ (it has a static initializer and calls through vtables); the fn_ functions keep C linkage.
// What it holds: the volume dash ("volume-dash", vollyt.val), the in-race music and effects volume overlay
// that gameloop opens (InitVolumeDash, SetVolumeDashCallbacks), saved to the options.
// Talks to: gameloop, mixer, ovlayout, dashhelper, uidraw, physics.

#include "game/common.h"
#include "game/mrender.h"
#include "game/physics.h"
#include "game/options.h"
#include "game/musicplr.h"
#include "game/mixer.h"
#include "game/stub16.h"
#include "game/kernel.h"
#include "game/uidraw.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/textelem.h"
#include <math.h>
#include "game/keycode.h"

// gameloop.cpp (C++ linkage in retail: GetGameModeName__Fv etc., found by linkcheck).
const char* GetGameModeName(void);
void NextEditMode(void);
void PrevEditMode(void);

extern "C" {

extern int gVolumeDashHandle, gVolumeDashSelection;
extern ILayout *gVolumeDashLayout;
extern void *gVolumeDashKeyCallback, *gVolumeDashDrawCallback;
extern char gVolumeDashOpen;
extern float gVolumeDashStartMusicVolume, gVolumeDashStartEffectsVolume,
    gVolumeDashMusicVolume, gVolumeDashEffectsVolume, gVolumeDashLeftTime, gVolumeDashRightTime;
extern float __float_epsilon[];
extern void PlayNextSound(void);
extern void IncreaseVolumeDashValue(int);
extern void SetVolumeClamped(int, float);
extern void ClearSoundPrimaryOnly(void);
extern void SetPrimaryOnlyFlag(void);
extern void *AllocateVolumeHandle(const char *);
extern ILayout *LoadOverlayLayout(const char *);
extern void FreeVolumeHandle(void *);
extern int HasMp3Tracks(void);

int CanSelectSdMusicVolume(void) {
    return HasMp3Tracks();
}

extern void SetMenuMusicVolume(float);
extern void UpdateDashSoundVolume(void);
extern void MoveVolumeDashSelection(int);
extern int gVolumeDashSelection;
extern float gVolumeDashMusicVolume, gVolumeDashEffectsVolume,
    gVolumeDashLeftTime, gVolumeDashRightTime;

// Raises the selected sound-menu value one step (the counterpart of DecreaseVolumeDashValue).
void IncreaseVolumeDashValue(int arg0) {
    switch (arg0) {
    case 0:
        gVolumeDashMusicVolume = MIN(0.1f + gVolumeDashMusicVolume, 1.0f);
        SetMenuMusicVolume(gVolumeDashMusicVolume);
        break;
    case 1:
        gVolumeDashEffectsVolume = MIN(0.1f + gVolumeDashEffectsVolume, 1.0f);
        break;
    case 4:
        NextEditMode();
        break;
    }
}

void DecreaseVolumeDashValue(int arg0) {
    switch (arg0) {
    case 0:
        gVolumeDashMusicVolume = MAX(gVolumeDashMusicVolume - 0.1f, 0.0f);
        SetMenuMusicVolume(gVolumeDashMusicVolume);
        break;
    case 1:
        gVolumeDashEffectsVolume = MAX(gVolumeDashEffectsVolume - 0.1f, 0.0f);
        break;
    case 4:
        PrevEditMode();
        break;
    }
}

void SaveVolumeDashVolumes(void) {
    SetMusicPlayerVolume(gVolumeDashMusicVolume);
    SetMenuMusicVolume(gVolumeDashMusicVolume);
    SetEffectsVolume(gVolumeDashEffectsVolume);
    SetOptionFloatValue(4, "music_volume", gVolumeDashMusicVolume);
    SetOptionFloatValue(4, "effects_volume", gVolumeDashEffectsVolume);
    UpdateDashSoundVolume();
}

void MoveVolumeDashSelection(int step) {
    int value = (gVolumeDashSelection + step + 3) % 3;
    gVolumeDashSelection = value;
    if (value == 2 && CanSelectSdMusicVolume() == 0)
        gVolumeDashSelection = (gVolumeDashSelection + step + 3) % 3;
    UpdateUIPulse(1);
    gVolumeDashRightTime = 0.0f;
    gVolumeDashLeftTime = 0.0f;
}

void InitVolumeDash(void) {
    gVolumeDashHandle = (int)AllocateVolumeHandle("volume-dash");
    SetVolumeClamped(gVolumeDashHandle, 1.0f);
    gVolumeDashKeyCallback = 0;
    gVolumeDashDrawCallback = 0;
    gVolumeDashLayout = LoadOverlayLayout("vollyt.val");
}

void FreeVolumeDash(void) {
    if (gVolumeDashLayout != 0) {
        delete gVolumeDashLayout;
        gVolumeDashLayout = 0;
    }
    FreeVolumeHandle(&gVolumeDashHandle);
    gVolumeDashKeyCallback = 0;
    gVolumeDashDrawCallback = 0;
}
void OpenVolumeDash(void) {
    gVolumeDashOpen = 1;
    gVolumeDashStartEffectsVolume = gVolumeDashEffectsVolume = GetEffectsVolume();
    gVolumeDashStartMusicVolume = gVolumeDashMusicVolume = GetMenuMusicVolume();
    if (IsNetworkSessionActive() == 0)
        PausePhysics();
    SetPrimaryOnlyFlag();
    SetVolumeClamped(gVolumeDashHandle, 0.0f);
    gVolumeDashSelection = 0;
    gVolumeDashRightTime = 0.0f;
    gVolumeDashLeftTime = 0.0f;
    UpdateUIPulse(1);
}

void CloseVolumeDash(void) {
    gVolumeDashOpen = 0;
    SetVolumeClamped(gVolumeDashHandle, 1.0f);
    ClearSoundPrimaryOnly();
    ResumePhysics();
}

typedef struct VolumeDashLabels {
    const char *names[3];
} VolumeDashLabels;

const VolumeDashLabels gVolumeDashLabels = {{"Volume:MUSIC", "Volume:EFFECTS", "Volume:SD_CARD"}};
extern void SetupCameraProjection(float, float, float);
extern void DrawDashSolidRect(unsigned long, float, float, float, float);
extern void DrawLayoutTextF(ILayout *, const char *, const char *, ...);
extern void SafeSprintf(char *, int, const char *, ...);
extern void DrawLayoutArtPart(ILayout *, GartElem *, const char *, int);
extern void DrawTextElementf(TextElem *, const char *, ...);
extern void DrawTextElemDefault(TextElem *);
extern void FlushDashDrawing(void);
extern void ResetTevAlpha(void);

/* Helper name unproven */
static inline unsigned long HalveAlpha(unsigned long color) {
    return ARGB((color >> 24) >> 1, (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
}

// Draws the sound menu: music volume, effects volume and the third item, the selection highlight,
// and the left/right arrows that fade out at the ends of a slider.
/* Helper name unproven */
static inline float Ramp(float now, float start, float delay, float len) {
    float t = (now - start - delay) / len;
    t = 1.0f < t ? 1.0f : t;
    return t > 0.0f ? t : 0.0f;
}
void DrawVolumeDash(void) {
    ValMatrix camera;

    if (gVolumeDashDrawCallback != 0) {
        ((void (*)(void))gVolumeDashDrawCallback)();
    }
    ResetTransformMatrix(&camera);
    SetRenderCamera(&camera);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
    float now = 0.001f * (float)GetMilliseconds();
    DrawDashSolidRect(0x7F000000, (-428.0f), 241.0f, 855.0f, 482.0f);
    if (gVolumeDashLayout != 0) {
        DrawLayoutTextF(gVolumeDashLayout, "title", "%s", GetLocalizedString("Volume:TITLE"));
    }
    VolumeDashLabels labels = gVolumeDashLabels;
    if (gVolumeDashLayout != 0) {
        for (long i = 0; i < sizeof(labels.names) / sizeof(labels.names[0]); i++) {
            char value[0x20] = {0};
            char paneName[0x20];
            char textName[0x20];
            const char *text = GetLocalizedString(labels.names[i]);
            TextElem box;
            GartElem *pane;

            switch (i) {
            case 0:
                SafeSprintf(value, sizeof(value), "%s: %-3d", text, (int)(0.5f + 100.0f * gVolumeDashMusicVolume));
                break;
            case 1:
                SafeSprintf(value, sizeof(value), "%s: %-3d", text, (int)(0.5f + 100.0f * gVolumeDashEffectsVolume));
                break;
            case 4:
                SafeSprintf(value, sizeof(value), "Edit: %s", GetGameModeName());
                break;
            default:
                SafeStrCopy(value, text, sizeof(value));
                break;
            }
            SafeSprintf(paneName, sizeof(paneName), "item%d_button", i);
            SafeSprintf(textName, sizeof(textName), "item%d", i);
            bool selected = i == gVolumeDashSelection;
            box = *gVolumeDashLayout->Find(textName);
            unsigned char alpha = 0xFF;
            float scale = 0.0f;
            if (selected) {
                GetUIPulseGlow(&alpha, &scale, &box.color, 1);
            }
            pane = gVolumeDashLayout->FindBox(paneName);
            if (pane != 0) {
                GartElem back;
                back = *pane;
                if (i == 2 && CanSelectSdMusicVolume() == 0) {
                    back.color = HalveAlpha(back.color);
                }
                DrawLayoutArtPart(gVolumeDashLayout, &back, "menu_artset", selected ? 1 : 2);
                if (selected) {
                    GartElem glow;
                    glow = *pane;
                    glow.pos.x = glow.pos.x - 0.5f * glow.w * scale;
                    glow.pos.y = glow.pos.y - 0.5f * glow.h * scale;
                    glow.w = glow.w * (1.0f + scale);
                    glow.h = glow.h * (1.0f + scale);
                    glow.color = ARGB(alpha, (glow.color >> 16) & 0xFF, (glow.color >> 8) & 0xFF, glow.color & 0xFF);
                    DrawLayoutArtPart(gVolumeDashLayout, &glow, "menu_artset", 1);
                }
            }
            if (selected && i >= 0 && (i < 5 || i == 4)) {
                int canDec = 1;
                int canInc = 1;
                char arrowName[0x20];
                GartElem *arrow;
                float t;

                switch (i) {
                case 0:
                    if ((float)__fabs(gVolumeDashMusicVolume) <= __float_epsilon[0]) canDec = 0;
                    if (1.0f == gVolumeDashMusicVolume) canInc = 0;
                    break;
                case 1:
                    if ((float)__fabs(gVolumeDashEffectsVolume) <= __float_epsilon[0]) canDec = 0;
                    if (1.0f == gVolumeDashEffectsVolume) canInc = 0;
                    break;
                case 2:
                    canInc = 0;
                    canDec = 0;
                    break;
                }
                unsigned long leftColor = 0xFFFFFFFF;
                unsigned long rightColor = 0xFFFFFFFF;
                if (!canDec) {
                    t = Ramp(now, gVolumeDashLeftTime, 0.0f, 0.2f);
                    leftColor = ((unsigned long)(int)Lerp(255.0f, 0.0f, t) << 24) | 0x00FFFFFF;
                }
                if (!canInc) {
                    t = Ramp(now, gVolumeDashRightTime, 0.0f, 0.2f);
                    rightColor = ((unsigned long)(int)Lerp(255.0f, 0.0f, t) << 24) | 0x00FFFFFF;
                }
                SafeSprintf(arrowName, sizeof(arrowName), "%s_left_arrow", textName);
                arrow = gVolumeDashLayout->FindBox(arrowName);
                if (arrow != 0) {
                    GartElem a;
                    a = *arrow;
                    t = Ramp(now, gVolumeDashLeftTime, 0.4f, -0.4f);
                    a.color = leftColor;
                    a.pos.x = a.pos.x - Lerp(0.0f, 10.0f, t);
                    DrawLayoutArtPart(gVolumeDashLayout, &a, "left_arrow_art", 1);
                }
                SafeSprintf(arrowName, sizeof(arrowName), "%s_right_arrow", textName);
                arrow = gVolumeDashLayout->FindBox(arrowName);
                if (arrow != 0) {
                    GartElem a;
                    a = *arrow;
                    t = Ramp(now, gVolumeDashRightTime, 0.4f, -0.4f);
                    a.color = rightColor;
                    a.pos.x += Lerp(0.0f, 10.0f, t);
                    DrawLayoutArtPart(gVolumeDashLayout, &a, "right_arrow_art", 1);
                }
            }
            if (i == 2 && CanSelectSdMusicVolume() == 0) {
                box.color = HalveAlpha(box.color);
            }
            DrawTextElementf(&box, "%s", value);
        }
        DrawTextElemDefault(gVolumeDashLayout->Find("cancel_prompt"));
        if (gVolumeDashSelection == 2) {
            DrawTextElemDefault(gVolumeDashLayout->Find("ok_prompt"));
        }
    }
    FlushDashDrawing();
    ResetTevAlpha();
}

void UpdateVolumeDash(void) {
    SetMenuMusicVolume(gVolumeDashMusicVolume);
    SetEffectsVolume(gVolumeDashEffectsVolume);
    UpdateDashSoundVolume();
    if (gVolumeDashSelection == 2 && CanSelectSdMusicVolume() == 0)
        MoveVolumeDashSelection(-1);
}

int HandleVolumeDashKey(int key) {
    int var_r31 = 1;

    switch (key) {
    case kKeyUp:
        MoveVolumeDashSelection(-1);
        break;
    case kKeyDown:
        MoveVolumeDashSelection(1);
        break;
    case kKeyLeft:
        switch (gVolumeDashSelection) {
        case 0:
            if (!((float)__fabs(gVolumeDashMusicVolume) <= __float_epsilon[0])) {
                gVolumeDashLeftTime = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 1:
            if (!((float)__fabs(gVolumeDashEffectsVolume) <= __float_epsilon[0])) {
                gVolumeDashLeftTime = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 4:
            gVolumeDashLeftTime = 0.001f * (float)GetMilliseconds();
            break;
        default:
            var_r31 = 0;
            break;
        }
        DecreaseVolumeDashValue(gVolumeDashSelection);
        break;
    case kKeyRight:
        switch (gVolumeDashSelection) {
        case 0:
            if (gVolumeDashMusicVolume < 1.0f) {
                gVolumeDashRightTime = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 1:
            if (gVolumeDashEffectsVolume < 1.0f) {
                gVolumeDashRightTime = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 4:
            gVolumeDashRightTime = 0.001f * (float)GetMilliseconds();
            break;
        default:
            var_r31 = 0;
            break;
        }
        IncreaseVolumeDashValue(gVolumeDashSelection);
        break;
    case 0x58:
    case kKeyEnter:
        if (gVolumeDashKeyCallback != 0 && gVolumeDashSelection == 2) {
            ((void (*)(int, int))gVolumeDashKeyCallback)(gVolumeDashSelection, key);
            SaveVolumeDashVolumes();
            break;
        }
        return 0;
    case 0x53:
        if (gVolumeDashKeyCallback != 0) {
            ((void (*)(int, int))gVolumeDashKeyCallback)(gVolumeDashSelection, key);
            SaveVolumeDashVolumes();
        }
        break;
    case kKeyEscape:
    case kKeyPause:
        var_r31 = 0;
        break;
    default:
        return 0;
    }
    if (var_r31 != 0) {
        PlayNextSound();
    }
    return 1;
}
extern void *gVolumeDashKeyCallback;
extern void *gVolumeDashDrawCallback;
void SetVolumeDashCallbacks(void *key_callback, void *draw_callback) {
    gVolumeDashKeyCallback = key_callback;
    gVolumeDashDrawCallback = draw_callback;
}

extern char gVolumeDashOpen;
char IsVolumeDashOpen(void) {
    return gVolumeDashOpen;
}

// The module's statics, the same trio as achview and others: tag, list terminator, marker.
}  // extern "C"

int gVolumeDashHandle;
int gVolumeDashSelection;
void *gVolumeDashKeyCallback;
void *gVolumeDashDrawCallback;
float gVolumeDashStartMusicVolume;
float gVolumeDashStartEffectsVolume;
float gVolumeDashMusicVolume;
float gVolumeDashEffectsVolume;
char gVolumeDashOpen;
float gVolumeDashLeftTime;
float gVolumeDashRightTime;
ILayout *gVolumeDashLayout;
