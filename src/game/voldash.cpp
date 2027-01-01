// Sound Options. Choose Options from the pause menu, including when Tutorial allows a pause.
// In Excite Race, Challenge and Versus, player one's Plus also opens it while the loading screen
// waits for the 2 button. The Wii Remote that opened it controls the panel.
// 1. Open pauses physics, selects Music and copies the current music and effects levels. Up and Down
//    wrap through Music, Effects and SD Card. Without MP3 tracks the SD row is dimmed and skipped.
// 2. Left and Right change a volume by 0.1 within 0 to 1. Music goes to the race immediately.
//    Update applies both levels. On SD Card, 2 opens the track music panel. Returning selects Music.
// 3. Press 1 to go back to the pause menu or the previous game mode. Both this and opening track
//    music write the two levels to options after the mode change. There is no rollback on Back.
//    Plus does nothing here. Unused: an extra row that would switch the edit mode.
// Talks to: gameloop switches panels, loading and escape lead here, ovlayout reads vollyt.val,
// mixer, menumus and musicplr set levels, trackmusic checks the SD list and options stores the settings.
// Originally imported from github.com/orangedude27/excite-truck (CC0), now typed C++.
#include "game/voldash.h"
#include "game/menumus.h"
#include "game/trackmusic.h"
#include "game/gameloop.h"

#include "game/common.h"
#include "game/ovlayout.h"
#include "game/layoutart.h"
#include "game/strfunc.h"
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
#include "game/dashhelper.h"
#include "game/sound.h"

// gameloop.cpp (these have C++ linkage).

extern VolumeHandle* gVolumeDashHandle;
extern int gVolumeDashSelection;
extern ILayout *gVolumeDashLayout;
extern "C" {
extern int (*gVolumeDashKeyCallback)(int, int);
extern void (*gVolumeDashDrawCallback)(void);
}
extern bool gVolumeDashOpen;
extern float gVolumeDashStartMusicVolume, gVolumeDashStartEffectsVolume,
    gVolumeDashMusicVolume, gVolumeDashEffectsVolume, gVolumeDashLeftTime, gVolumeDashRightTime;

extern void IncreaseVolumeDashValue(int row);

// Allows the SD music row only when MP3 tracks are available, so navigation and dimming use the same test.
int CanSelectSdMusicVolume(void) {
    return HasMp3Tracks();
}

extern void MoveVolumeDashSelection(int step);
extern int gVolumeDashSelection;
extern float gVolumeDashMusicVolume, gVolumeDashEffectsVolume,
    gVolumeDashLeftTime, gVolumeDashRightTime;

// Raises the selected sound-menu value one step (the counterpart of DecreaseVolumeDashValue).
void IncreaseVolumeDashValue(int row) {
    switch (row) {
    case 0:
        gVolumeDashMusicVolume = MinF(0.1f + gVolumeDashMusicVolume, 1.0f);
        SetRaceMusicVolume(gVolumeDashMusicVolume);
        break;
    case 1:
        gVolumeDashEffectsVolume = MinF(0.1f + gVolumeDashEffectsVolume, 1.0f);
        break;
    case 4:
        NextEditMode();
        break;
    }
}

// Steps row down: row 0 lowers gVolumeDashMusicVolume by 0.1f (not below 0.0f) and applies it with SetRaceMusicVolume,
// row 1 lowers gVolumeDashEffectsVolume the same way but does not apply it, row 4 would call PrevEditMode (never:
// the selection wraps over rows 0 to 2).
void DecreaseVolumeDashValue(int row) {
    switch (row) {
    case 0:
        gVolumeDashMusicVolume = MaxF(gVolumeDashMusicVolume - 0.1f, 0.0f);
        SetRaceMusicVolume(gVolumeDashMusicVolume);
        break;
    case 1:
        gVolumeDashEffectsVolume = MaxF(gVolumeDashEffectsVolume - 0.1f, 0.0f);
        break;
    case 4:
        PrevEditMode();
        break;
    }
}

// Applies music volume to the player and race, sets effects volume, writes both options
// and updates the dash sound volume.
void SaveVolumeDashVolumes(void) {
    SetMusicPlayerVolume(gVolumeDashMusicVolume);
    SetRaceMusicVolume(gVolumeDashMusicVolume);
    SetEffectsVolume(gVolumeDashEffectsVolume);
    SetOptionFloatValue(4, "music_volume", gVolumeDashMusicVolume);
    SetOptionFloatValue(4, "effects_volume", gVolumeDashEffectsVolume);
    UpdateDashSoundVolume();
}

// Wrap through three rows, skipping unavailable SD music. Restart the pulse and clear the arrow animation times.
void MoveVolumeDashSelection(int step) {
    int value = (gVolumeDashSelection + step + 3) % 3;
    gVolumeDashSelection = value;
    if (value == 2 && CanSelectSdMusicVolume() == 0)
        gVolumeDashSelection = (gVolumeDashSelection + step + 3) % 3;
    UpdateUIPulse(1);
    gVolumeDashRightTime = 0.0f;
    gVolumeDashLeftTime = 0.0f;
}

// Allocates the volume handle, sets it to 1.0, clears both callbacks and loads the volume dash layout.
void InitVolumeDash(void) {
    gVolumeDashHandle = AllocateVolumeHandle("volume-dash");
    SetVolumeClamped(gVolumeDashHandle, 1.0f);
    gVolumeDashKeyCallback = 0;
    gVolumeDashDrawCallback = 0;
    gVolumeDashLayout = LoadOverlayLayout("vollyt.val");
}

// Game loop shutdown releases the volume layout and handle and
// clears both the key and draw callbacks.
void FreeVolumeDash(void) {
    if (gVolumeDashLayout != 0) {
        delete gVolumeDashLayout;
        gVolumeDashLayout = 0;
    }
    FreeVolumeHandle(&gVolumeDashHandle);
    gVolumeDashKeyCallback = 0;
    gVolumeDashDrawCallback = 0;
}
// Sets gVolumeDashOpen, takes the effects and menu music volumes as start and working values, pauses the physics unless
// a network session is active, calls SetPrimaryOnlyFlag, sets gVolumeDashHandle's volume to 0.0f and selects row 0.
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

// Closes the volume panel, sets its handle volume to 1, clears primary-only sound and calls ResumePhysics.
void CloseVolumeDash(void) {
    gVolumeDashOpen = 0;
    SetVolumeClamped(gVolumeDashHandle, 1.0f);
    ClearSoundPrimaryOnly();
    ResumePhysics();
}

// Dims the unavailable SD music button and label by halving their alpha while preserving RGB.
static inline unsigned long HalveAlpha(unsigned long color) {
    return ARGB((color >> 24) >> 1, (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
}

// Divides elapsed time after the delay by the signed length and clamps the result to 0 through 1.
static inline float Ramp(float now, float start, float delay, float len) {
    float t = (now - start - delay) / len;
    return Clamp(t, 0.0f, 1.0f);
}
// Draws the volume dashboard: a half-black backdrop, the title and the music, effects (in percent) and SD card rows,
// the selected one glowing, with arrows that fade out at a slider's end; the SD row is dimmed without MP3 tracks.
// Then the cancel prompt, and ok on the SD row.
void DrawVolumeDash(void) {
    ValMatrix camera;

    if (gVolumeDashDrawCallback != 0) {
        gVolumeDashDrawCallback();
    }
    // Set up the overlay camera, dark translucent backdrop, and localized volume menu title.
    ResetTransformMatrix(&camera);
    SetRenderCamera(&camera);
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
    float now = 0.001f * (float)GetMilliseconds();
    DrawDashSolidRect(0x7F000000, (-428.0f), 241.0f, 855.0f, 482.0f);
    if (gVolumeDashLayout != 0) {
        DrawLayoutTextF(gVolumeDashLayout, "title", "%s", GetLocalizedString("Volume:TITLE"));
    }
    // Draw each menu row (Music, Effects, SD Card) with its button panel, pulse glow, and text.
    const char* labels[] = {"Volume:MUSIC", "Volume:EFFECTS", "Volume:SD_CARD"};
    if (gVolumeDashLayout != 0) {
        for (long i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
            char value[0x20] = {0};
            char paneName[0x20];
            char textName[0x20];
            const char *text = GetLocalizedString(labels[i]);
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
            TextElem box = *gVolumeDashLayout->Find(textName);
            unsigned char alpha = 0xFF;
            float scale = 0.0f;
            if (selected) {
                GetUIPulseGlow(&alpha, &scale, &box.color, 1);
            }
            pane = gVolumeDashLayout->FindGart(paneName);
            if (pane != 0) {
                GartElem back = *pane;
                if (i == 2 && CanSelectSdMusicVolume() == 0) {
                    back.color = HalveAlpha(back.color);
                }
                DrawLayoutArtPart(gVolumeDashLayout, &back, "menu_artset", selected ? 1 : 2);
                if (selected) {
                    GartElem glow = *pane;
                    glow.pos.x = glow.pos.x - 0.5f * glow.w * scale;
                    glow.pos.y = glow.pos.y - 0.5f * glow.h * scale;
                    glow.w = glow.w * (1.0f + scale);
                    glow.h = glow.h * (1.0f + scale);
                    glow.color = ARGB(alpha, (glow.color >> 16) & 0xFF, (glow.color >> 8) & 0xFF, glow.color & 0xFF);
                    DrawLayoutArtPart(gVolumeDashLayout, &glow, "menu_artset", 1);
                }
            }
            // Animate and fade the left/right adjustment arrows for the currently selected row.
            if (selected && i >= 0 && (i < 5 || i == 4)) {
                int canDec = 1;
                int canInc = 1;
                char arrowName[0x20];
                GartElem *arrow;
                float t;

                switch (i) {
                case 0:
                    if (FAbs(gVolumeDashMusicVolume) <= FLT_EPSILON) canDec = 0;
                    if (1.0f == gVolumeDashMusicVolume) canInc = 0;
                    break;
                case 1:
                    if (FAbs(gVolumeDashEffectsVolume) <= FLT_EPSILON) canDec = 0;
                    if (1.0f == gVolumeDashEffectsVolume) canInc = 0;
                    break;
                case 2:
                    canInc = 0;
                    canDec = 0;
                    break;
                }
                // Fade only blocked directions, but keep both arrows moving on their own timers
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
                arrow = gVolumeDashLayout->FindGart(arrowName);
                if (arrow != 0) {
                    GartElem a = *arrow;
                    t = Ramp(now, gVolumeDashLeftTime, 0.4f, -0.4f);
                    a.color = leftColor;
                    a.pos.x = a.pos.x - Lerp(0.0f, 10.0f, t);
                    DrawLayoutArtPart(gVolumeDashLayout, &a, "left_arrow_art", 1);
                }
                SafeSprintf(arrowName, sizeof(arrowName), "%s_right_arrow", textName);
                arrow = gVolumeDashLayout->FindGart(arrowName);
                if (arrow != 0) {
                    GartElem a = *arrow;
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

// Updates race music, effects and dash sound volume. With no MP3 tracks, moves from row 2 (SD Card) to Effects.
void UpdateVolumeDash(void) {
    SetRaceMusicVolume(gVolumeDashMusicVolume);
    SetEffectsVolume(gVolumeDashEffectsVolume);
    UpdateDashSoundVolume();
    if (gVolumeDashSelection == 2 && CanSelectSdMusicVolume() == 0)
        MoveVolumeDashSelection(-1);
}

// Handles the owner's keys. Back and the SD choice call the mode switch before saving both levels.
// Left and Right on SD Card and Plus anywhere in this panel consume the key without changing a setting.
int HandleVolumeDashKey(int key) {
    int play_sound = 1;

    // Up and down select a row. Left and right change its value. The SD row has its own callback.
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
            if (!(FAbs(gVolumeDashMusicVolume) <= FLT_EPSILON)) {
                gVolumeDashLeftTime = 0.001f * (float)GetMilliseconds();
            } else {
                play_sound = 0;
            }
            break;
        case 1:
            if (!(FAbs(gVolumeDashEffectsVolume) <= FLT_EPSILON)) {
                gVolumeDashLeftTime = 0.001f * (float)GetMilliseconds();
            } else {
                play_sound = 0;
            }
            break;
        case 4:
            gVolumeDashLeftTime = 0.001f * (float)GetMilliseconds();
            break;
        default:
            play_sound = 0;
            break;
        }
        DecreaseVolumeDashValue(gVolumeDashSelection);
        break;
    case kKeyRight:
        // Right raises a volume (row 4's edit mode cycle is never reached). A volume at its limit gets no arrow flash.
        switch (gVolumeDashSelection) {
        case 0:
            if (gVolumeDashMusicVolume < 1.0f) {
                gVolumeDashRightTime = 0.001f * (float)GetMilliseconds();
            } else {
                play_sound = 0;
            }
            break;
        case 1:
            if (gVolumeDashEffectsVolume < 1.0f) {
                gVolumeDashRightTime = 0.001f * (float)GetMilliseconds();
            } else {
                play_sound = 0;
            }
            break;
        case 4:
            gVolumeDashRightTime = 0.001f * (float)GetMilliseconds();
            break;
        default:
            play_sound = 0;
            break;
        }
        IncreaseVolumeDashValue(gVolumeDashSelection);
        break;
    case 0x58:
    case kKeyEnter:
        if (gVolumeDashKeyCallback != 0 && gVolumeDashSelection == 2) {
            gVolumeDashKeyCallback(gVolumeDashSelection, key);
            SaveVolumeDashVolumes();
            break;
        }
        return 0;
    case 0x53:
        if (gVolumeDashKeyCallback != 0) {
            gVolumeDashKeyCallback(gVolumeDashSelection, key);
            SaveVolumeDashVolumes();
        }
        break;
    case kKeyEscape:
    case kKeyPause:
        play_sound = 0;
        break;
    default:
        return 0;
    }
    if (play_sound != 0) {
        PlayDashPressSound();
    }
    return 1;
}
extern "C" {
extern int (*gVolumeDashKeyCallback)(int, int);
extern void (*gVolumeDashDrawCallback)(void);
}
// Stores the volume menu hooks. Both calls pass a key handler and supply a draw hook only from the escape menu.
void SetVolumeDashCallbacks(int (*key_callback)(int, int), void (*draw_callback)(void)) {
    gVolumeDashKeyCallback = key_callback;
    gVolumeDashDrawCallback = draw_callback;
}

extern bool gVolumeDashOpen;
// Reports whether the volume panel is open so input and loading prompts can yield to it.
bool IsVolumeDashOpen(void) {
    return gVolumeDashOpen;
}

// The module's statics, the same trio as achview and others: tag, list terminator, marker.

VolumeHandle* gVolumeDashHandle;
int gVolumeDashSelection;
int (*gVolumeDashKeyCallback)(int, int);
void (*gVolumeDashDrawCallback)(void);
float gVolumeDashStartMusicVolume;
float gVolumeDashStartEffectsVolume;
float gVolumeDashMusicVolume;
float gVolumeDashEffectsVolume;
bool gVolumeDashOpen;
float gVolumeDashLeftTime;
float gVolumeDashRightTime;
ILayout *gVolumeDashLayout;
