// Code 0x8020CF68-0x8020DE24, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8020CF68_.c), where its functions match exactly. Unit name is provisional.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.
// C++ (it has a static initializer and calls through vtables); the fn_ functions keep C linkage.

#include "game/common.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/ilayout.h"

// gameloop.cpp (C++ linkage in retail: fn_8000C69C__Fv etc., found by linkcheck).
const char* fn_8000C69C(void);
void fn_8000C6E4(void);
void fn_8000C730(void);

extern "C" {

extern int gSoundMenuVolumeHandle, gSoundMenuSelection, gSoundMenuLayout;
extern void *lbl_8055EE7C, *lbl_8055EE80;
extern char lbl_8055EE94;
extern float lbl_8055EE84, lbl_8055EE88, gSoundMenuMusicVolume, gSoundMenuEffectsVolume, lbl_8055EE98, lbl_8055EE9C;
extern float __float_epsilon[];
extern int GetMilliseconds(void);
extern void PlayNextSound(void);
extern void IncreaseSoundMenuValue(int);
extern double fabs(double);
extern void SetVolumeClamped(int, float);
extern void ClearSoundPrimaryOnly(void);
extern void ResumePhysics(void);
extern void SetPrimaryOnlyFlag(void);
extern float GetEffectsVolume(void);
extern float GetMenuMusicVolume(void);
extern int fn_80265D64(void);
extern void PausePhysics(void);
extern void UpdateUIPulse(int);
extern void *AllocateVolumeHandle(const char *);
extern void *LoadOverlayLayout(const char *);
extern void ClearAudioHandle(void *);
extern int fn_802104D0(void);

int fn_8020CF68(void) {
    return fn_802104D0();
}

extern void fn_8020A5F8(float);
extern void SetMenuMusicVolume(float);
extern void SetEffectsVolume(float);
extern void SetOptionFloatValue(int, char *, float);
extern void fn_800121F0(void);
extern void MoveSoundMenuSelection(int);
extern int gSoundMenuSelection;
extern float gSoundMenuMusicVolume, gSoundMenuEffectsVolume, lbl_8055EE98, lbl_8055EE9C;

// Raises the selected sound-menu value one step (the counterpart of DecreaseSoundMenuValue).
void IncreaseSoundMenuValue(int arg0) {
    switch (arg0) {
    case 0:
        gSoundMenuMusicVolume = MIN(0.1f + gSoundMenuMusicVolume, 1.0f);
        SetMenuMusicVolume(gSoundMenuMusicVolume);
        break;
    case 1:
        gSoundMenuEffectsVolume = MIN(0.1f + gSoundMenuEffectsVolume, 1.0f);
        break;
    case 4:
        fn_8000C6E4();
        break;
    }
}

void DecreaseSoundMenuValue(int arg0) {
    switch (arg0) {
    case 0:
        gSoundMenuMusicVolume = MAX(gSoundMenuMusicVolume - 0.1f, 0.0f);
        SetMenuMusicVolume(gSoundMenuMusicVolume);
        break;
    case 1:
        gSoundMenuEffectsVolume = MAX(gSoundMenuEffectsVolume - 0.1f, 0.0f);
        break;
    case 4:
        fn_8000C730();
        break;
    }
}

void SaveSoundMenuVolumes(void) {
    fn_8020A5F8(gSoundMenuMusicVolume);
    SetMenuMusicVolume(gSoundMenuMusicVolume);
    SetEffectsVolume(gSoundMenuEffectsVolume);
    SetOptionFloatValue(4, "music_volume", gSoundMenuMusicVolume);
    SetOptionFloatValue(4, "effects_volume", gSoundMenuEffectsVolume);
    fn_800121F0();
}

void MoveSoundMenuSelection(int arg0) {
    int value = (gSoundMenuSelection + arg0 + 3) % 3;
    gSoundMenuSelection = value;
    if (value == 2 && fn_8020CF68() == 0)
        gSoundMenuSelection = (gSoundMenuSelection + arg0 + 3) % 3;
    UpdateUIPulse(1);
    lbl_8055EE9C = 0.0f;
    lbl_8055EE98 = 0.0f;
}

void InitSoundMenu(void) {
    gSoundMenuVolumeHandle = (int)AllocateVolumeHandle("volume-dash");
    SetVolumeClamped(gSoundMenuVolumeHandle, 1.0f);
    lbl_8055EE7C = 0;
    lbl_8055EE80 = 0;
    gSoundMenuLayout = (int)LoadOverlayLayout("vollyt.val");
}

void FreeSoundMenu(void) {
    ILayout *obj = (ILayout *)gSoundMenuLayout;
    if (obj != 0) {
        delete obj;
        gSoundMenuLayout = 0;
    }
    ClearAudioHandle(&gSoundMenuVolumeHandle);
    lbl_8055EE7C = 0;
    lbl_8055EE80 = 0;
}
void OpenSoundMenu(void) {
    lbl_8055EE94 = 1;
    float value = GetEffectsVolume();
    gSoundMenuEffectsVolume = value;
    lbl_8055EE88 = value;
    value = GetMenuMusicVolume();
    gSoundMenuMusicVolume = value;
    lbl_8055EE84 = value;
    if (fn_80265D64() == 0)
        PausePhysics();
    SetPrimaryOnlyFlag();
    SetVolumeClamped(gSoundMenuVolumeHandle, 0.0f);
    gSoundMenuSelection = 0;
    lbl_8055EE9C = 0.0f;
    lbl_8055EE98 = 0.0f;
    UpdateUIPulse(1);
}

void fn_8020D29C(void) {
    lbl_8055EE94 = 0;
    SetVolumeClamped(gSoundMenuVolumeHandle, 1.0f);
    ClearSoundPrimaryOnly();
    ResumePhysics();
}

typedef struct SoundMenuLabels {
    const char *names[3];
} SoundMenuLabels;

const SoundMenuLabels gSoundMenuLabels = {{"Volume:MUSIC", "Volume:EFFECTS", "Volume:SD_CARD"}};
extern void ResetTransformMatrix(void *);
extern void SetRenderCamera(void *);
extern void SetupCameraProjection(float, float, float);
extern void DrawDashSolidRect(unsigned long, float, float, float, float);
extern const char *GetLocalizedString(const char *);
extern void DrawLayoutTextF(int, const char *, const char *, ...);
extern void SafeSprintf(char *, int, const char *, ...);
extern void GetUIPulseGlow(unsigned char *, float *, unsigned long *, int);
extern void DrawLayoutArtPart(int, void *, const char *, int);
extern void DrawTextElementf(void *, const char *, ...);
extern void DrawTextElemDefault(void *);
extern void fn_80011A2C(void);
extern void fn_802C9904(void);

// A text box from the layout (0x20 bytes); color at 0x18.
typedef struct LayoutVec {
    float v[3];
} LayoutVec;

typedef struct LayoutText {
    long unk00;
    LayoutVec pos;
    float unk10;
    long unk14;
    unsigned long color;
    long unk1C;
} LayoutText;

// A picture pane from the layout (0x1C bytes); color at 0x18.
typedef struct LayoutPane {
    long unk00;
    LayoutVec pos;
    float w;
    float h;
    unsigned long color;
} LayoutPane;

// The sound menu layout: slot 0x0C finds a text box, slot 0x14 a picture pane.
class SoundMenuLayout {
public:
    virtual ~SoundMenuLayout(void);  // 0x08 (a Layout: slot 0 is __dt__6Layout)
    virtual LayoutText *FindText(const char *name);
    virtual void vf10(void);
    virtual LayoutPane *FindPane(const char *name);
};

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
void DrawSoundMenu(void) {
    float camera[12];

    if (lbl_8055EE80 != 0) {
        ((void (*)(void))lbl_8055EE80)();
    }
    ResetTransformMatrix(camera);
    SetRenderCamera(camera);
    SetupCameraProjection(1.0f, 1000.0f, 1.4398966f);
    float now = 0.001f * (float)GetMilliseconds();
    DrawDashSolidRect(0x7F000000, (-428.0f), 241.0f, 855.0f, 482.0f);
    if (gSoundMenuLayout != 0) {
        DrawLayoutTextF(gSoundMenuLayout, "title", "%s", GetLocalizedString("Volume:TITLE"));
    }
    SoundMenuLabels labels = gSoundMenuLabels;
    if (gSoundMenuLayout != 0) {
        for (long i = 0; i < sizeof(labels.names) / sizeof(labels.names[0]); i++) {
            char value[0x20] = {0};
            char paneName[0x20];
            char textName[0x20];
            const char *text = GetLocalizedString(labels.names[i]);
            LayoutText box;
            LayoutPane *pane;

            switch (i) {
            case 0:
                SafeSprintf(value, sizeof(value), "%s: %-3d", text, (int)(0.5f + 100.0f * gSoundMenuMusicVolume));
                break;
            case 1:
                SafeSprintf(value, sizeof(value), "%s: %-3d", text, (int)(0.5f + 100.0f * gSoundMenuEffectsVolume));
                break;
            case 4:
                SafeSprintf(value, sizeof(value), "Edit: %s", fn_8000C69C());
                break;
            default:
                SafeStrCopy(value, text, sizeof(value));
                break;
            }
            SafeSprintf(paneName, sizeof(paneName), "item%d_button", i);
            SafeSprintf(textName, sizeof(textName), "item%d", i);
            bool selected = i == gSoundMenuSelection;
            box = *((SoundMenuLayout *)gSoundMenuLayout)->FindText(textName);
            unsigned char alpha = 0xFF;
            float scale = 0.0f;
            if (selected) {
                GetUIPulseGlow(&alpha, &scale, &box.color, 1);
            }
            pane = ((SoundMenuLayout *)gSoundMenuLayout)->FindPane(paneName);
            if (pane != 0) {
                LayoutPane back;
                back = *pane;
                if (i == 2 && fn_8020CF68() == 0) {
                    back.color = HalveAlpha(back.color);
                }
                DrawLayoutArtPart(gSoundMenuLayout, &back, "menu_artset", selected ? 1 : 2);
                if (selected) {
                    LayoutPane glow;
                    glow = *pane;
                    glow.pos.v[0] = glow.pos.v[0] - 0.5f * glow.w * scale;
                    glow.pos.v[1] = glow.pos.v[1] - 0.5f * glow.h * scale;
                    glow.w = glow.w * (1.0f + scale);
                    glow.h = glow.h * (1.0f + scale);
                    glow.color = ARGB(alpha, (glow.color >> 16) & 0xFF, (glow.color >> 8) & 0xFF, glow.color & 0xFF);
                    DrawLayoutArtPart(gSoundMenuLayout, &glow, "menu_artset", 1);
                }
            }
            if (selected && i >= 0 && (i < 5 || i == 4)) {
                int canDec = 1;
                int canInc = 1;
                char arrowName[0x20];
                LayoutPane *arrow;
                float t;

                switch (i) {
                case 0:
                    if ((float)__fabs(gSoundMenuMusicVolume) <= __float_epsilon[0]) canDec = 0;
                    if (1.0f == gSoundMenuMusicVolume) canInc = 0;
                    break;
                case 1:
                    if ((float)__fabs(gSoundMenuEffectsVolume) <= __float_epsilon[0]) canDec = 0;
                    if (1.0f == gSoundMenuEffectsVolume) canInc = 0;
                    break;
                case 2:
                    canInc = 0;
                    canDec = 0;
                    break;
                }
                unsigned long leftColor = 0xFFFFFFFF;
                unsigned long rightColor = 0xFFFFFFFF;
                if (!canDec) {
                    t = Ramp(now, lbl_8055EE98, 0.0f, 0.2f);
                    leftColor = ((unsigned long)(int)AddScaledF(255.0f, -255.0f, t) << 24) | 0x00FFFFFF;
                }
                if (!canInc) {
                    t = Ramp(now, lbl_8055EE9C, 0.0f, 0.2f);
                    rightColor = ((unsigned long)(int)AddScaledF(255.0f, -255.0f, t) << 24) | 0x00FFFFFF;
                }
                SafeSprintf(arrowName, sizeof(arrowName), "%s_left_arrow", textName);
                arrow = ((SoundMenuLayout *)gSoundMenuLayout)->FindPane(arrowName);
                if (arrow != 0) {
                    LayoutPane a;
                    a = *arrow;
                    t = Ramp(now, lbl_8055EE98, 0.4f, -0.4f);
                    a.color = leftColor;
                    a.pos.v[0] = a.pos.v[0] - AddScaledF(0.0f, 10.0f, t);
                    DrawLayoutArtPart(gSoundMenuLayout, &a, "left_arrow_art", 1);
                }
                SafeSprintf(arrowName, sizeof(arrowName), "%s_right_arrow", textName);
                arrow = ((SoundMenuLayout *)gSoundMenuLayout)->FindPane(arrowName);
                if (arrow != 0) {
                    LayoutPane a;
                    a = *arrow;
                    t = Ramp(now, lbl_8055EE9C, 0.4f, -0.4f);
                    a.color = rightColor;
                    a.pos.v[0] += AddScaledF(0.0f, 10.0f, t);
                    DrawLayoutArtPart(gSoundMenuLayout, &a, "right_arrow_art", 1);
                }
            }
            if (i == 2 && fn_8020CF68() == 0) {
                box.color = HalveAlpha(box.color);
            }
            DrawTextElementf(&box, "%s", value);
        }
        DrawTextElemDefault(((SoundMenuLayout *)gSoundMenuLayout)->FindText("cancel_prompt"));
        if (gSoundMenuSelection == 2) {
            DrawTextElemDefault(((SoundMenuLayout *)gSoundMenuLayout)->FindText("ok_prompt"));
        }
    }
    fn_80011A2C();
    fn_802C9904();
}

void fn_8020DABC(void) {
    SetMenuMusicVolume(gSoundMenuMusicVolume);
    SetEffectsVolume(gSoundMenuEffectsVolume);
    fn_800121F0();
    if (gSoundMenuSelection == 2 && fn_8020CF68() == 0)
        MoveSoundMenuSelection(-1);
}

int HandleSoundMenuKey(int arg0) {
    int var_r31 = 1;

    switch (arg0) {
    case 0x126:
        MoveSoundMenuSelection(-1);
        break;
    case 0x128:
        MoveSoundMenuSelection(1);
        break;
    case 0x125:
        switch (gSoundMenuSelection) {
        case 0:
            if (!((float)__fabs(gSoundMenuMusicVolume) <= __float_epsilon[0])) {
                lbl_8055EE98 = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 1:
            if (!((float)__fabs(gSoundMenuEffectsVolume) <= __float_epsilon[0])) {
                lbl_8055EE98 = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 4:
            lbl_8055EE98 = 0.001f * (float)GetMilliseconds();
            break;
        default:
            var_r31 = 0;
            break;
        }
        DecreaseSoundMenuValue(gSoundMenuSelection);
        break;
    case 0x127:
        switch (gSoundMenuSelection) {
        case 0:
            if (gSoundMenuMusicVolume < 1.0f) {
                lbl_8055EE9C = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 1:
            if (gSoundMenuEffectsVolume < 1.0f) {
                lbl_8055EE9C = 0.001f * (float)GetMilliseconds();
            } else {
                var_r31 = 0;
            }
            break;
        case 4:
            lbl_8055EE9C = 0.001f * (float)GetMilliseconds();
            break;
        default:
            var_r31 = 0;
            break;
        }
        IncreaseSoundMenuValue(gSoundMenuSelection);
        break;
    case 0x58:
    case 0xD:
        if (lbl_8055EE7C != 0 && gSoundMenuSelection == 2) {
            ((void (*)(int, int))lbl_8055EE7C)(gSoundMenuSelection, arg0);
            SaveSoundMenuVolumes();
            break;
        }
        return 0;
    case 0x53:
        if (lbl_8055EE7C != 0) {
            ((void (*)(int, int))lbl_8055EE7C)(gSoundMenuSelection, arg0);
            SaveSoundMenuVolumes();
        }
        break;
    case 0x1B:
    case 0x113:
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
extern void *lbl_8055EE7C;
extern void *lbl_8055EE80;
void SetVolumeDashCallbacks(void *arg0, void *arg1) {
    lbl_8055EE7C = arg0;
    lbl_8055EE80 = arg1;
}

extern char lbl_8055EE94;
char fn_8020DE1C(void) {
    return lbl_8055EE94;
}

// The module's statics, the same trio as achview and others: tag, list terminator, marker.
}  // extern "C"

ModuleTag lbl_8055EE68;
UnkStatic123s lbl_80489C70;
UnkStatic7F lbl_8055EE70;
int gSoundMenuVolumeHandle;
int gSoundMenuSelection;
void *lbl_8055EE7C;
void *lbl_8055EE80;
float lbl_8055EE84;
float lbl_8055EE88;
float gSoundMenuMusicVolume;
float gSoundMenuEffectsVolume;
char lbl_8055EE94;
float lbl_8055EE98;
float lbl_8055EE9C;
int gSoundMenuLayout;
