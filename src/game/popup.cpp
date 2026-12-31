// Tutorial popups: the one-time hint screens ("Nice Landing!", morphs, excite
// turbo/jump/overheat...) read from popups.val, remembered per save slot in "popups_seen", shown with a
// box, text and "Press A to continue" (or a caller-supplied draw callback for queued popups), with the
// music ducked while one is up and an instruction sound per press.
// Talks to: ovlayout, dashhelper, options, mixer, sound, tutorial.
#include "game/vidsetup.h"
#include <string.h>
#include "game/common.h"
#include "game/mixer.h"
#include "game/layoutart.h"
#include "game/physics.h"
#include "game/ident.h"
#include "game/options.h"
#include "game/kernel.h"
#include "game/popup.h"
#include "game/ovlayout.h"
#include "game/world.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/dashhelper.h"
#include "game/betarace.h"

typedef void (*PopupDrawFn)(const char* arg, const char* text);

namespace {
struct PopupDef {
    // Initializes a popup definition with empty strings, no callbacks or
    // layout, repeat disabled and texture handle -1.
    PopupDef(void) {
        text = "";
        arg = "";
        draw = 0;
        repeat = 0;
        layout = 0;
        drawer = 0;
        tex = -1;
    }
    // "repeat" in popups.val: shows again even after it has been seen.
    u8 repeat;            // offset 0x0
    const char* text;     // offset 0x4
    const char* arg;      // offset 0x8
    // betalyt.val, which the built-in popups draw from.
    ILayout* layout;      // offset 0xC
    IOverlayCmd* drawer;  // offset 0x10
    // zonetex.tex, drawn on the "stuntbar_bg_circle" art.
    s32 tex;              // offset 0x14
    PopupDrawFn draw;     // offset 0x18
};
}  // namespace

void ReleaseBuiltinPopup(int id);
void DrawBuiltinPopup(int id);
void DismissPopup(void);


PopupDef gPopupDefs[9];
FixedSimpleArray<PopupDef, 8> gQueuedPopups;  // queued popups
s32 gPopupsSeen;          // seen bits synchronized through options
s32 gNextQueuedPopup;          // next queued popup
ValueTable* gPopupTable;  // popups.val
s32 gCurrentPopup;          // current popup
VolumeHandle* gPopupVolumeHandle;          // music volume handle
Sound2D* gLevelUpSound;     // levelup.sfx
s32 gNextInstructionSound;
Sound2D* gTutorialInstructionSounds[4];  // tut_instr.sfx
s64 gPopupStartTime = -1;     // when the current popup came up

// Adds 12 to the current profile slot to select the option section for popup seen flags.
static inline int Prefs(void) { return IdentGetCurrentSlot() + 0xC; }


// For popup 1 loads the overlay layout "betalyt.val"; for popup 2 the same layout and the texture "zonetex.tex" into
// tex. Other ids do nothing. LoadPopupDefinitions calls it for ids 0 to 8.
void LoadPopupLayouts(int id) {
    switch (id) {
    case 1:
        gPopupDefs[id].layout = LoadOverlayLayout("betalyt.val");
        break;
    case 2:
        gPopupDefs[id].layout = LoadOverlayLayout("betalyt.val");
        gPopupDefs[id].tex = LoadTextureByName("zonetex.tex", 0);
        break;
    }
}

// Empty cleanup hook for a built-in popup. The caller already releases its layout and texture.
void ReleaseBuiltinPopup(int id) {}

// The extra drawing of the built-in popups (DrawPopup calls it after the box and text): 1 (nice_landing) writes "Nice
// Landing!" into its layout's "morphs_enabled" text, 2 (morph_enabled) blinks the "stuntbar_bg_circle" art every 500
// ms with a circle inside it, and 3 (morph_activated) calls the empty DrawBetaPopupStub.
void DrawBuiltinPopup(int id) {
    PopupDef* popup = &gPopupDefs[id];
    switch (id) {
    case 1:
        DrawLayoutTextF(popup->layout, "morphs_enabled", "Nice Landing!");
        break;
    case 2:
        if (GetMilliseconds() / 500 % 2) {
            ArtElem* art_elem = popup->layout->FindArt("stuntbar_bg_circle");
            if (art_elem) {
                DrawArtElem(art_elem, -1, popup->tex);
                f32 radius = 0.78f * (art_elem->w / 2.0f);
                f32 cx = art_elem->pos.x + art_elem->w / 2.0f;
                f32 cy = art_elem->pos.y + art_elem->h / 2.0f;
                DrawOverlayArc(cx, cy, radius, 0.0f, 0xFFC8C800, 1000, M_PI / 2.0f, -2.0f * M_PI / 1000.0f, -1, 0.0f,
                               0.0f, 1.0f, 1.0f);
            }
        }
        break;
    case 3:
        DrawBetaPopupStub(gScreenWidth / 2, 0x6E, 0x32);
        break;
    }
}

// Makes popup id current (id 8 first takes the next queued popup, and does nothing if none is left), sets its bit in
// gPopupsSeen, records the start time and, when sound is set, plays "levelup.sfx" at the "effects_volume" option.
void StartPopup(int id, int sound) {
    if (id != 8 || gNextQueuedPopup < gQueuedPopups.count) {
        if (id == 8) {
            memcpy(&gPopupDefs[8], &gQueuedPopups[gNextQueuedPopup], sizeof(PopupDef));
            gNextQueuedPopup++;
        }
        gCurrentPopup = id;
        gPopupsSeen |= 1 << id;
        gPopupStartTime = GetMicroseconds();
        if (gLevelUpSound && sound) {
            f32 vol = 1.0f;
            GetOrSetOptionFloat(4, "effects_volume", &vol);
            gLevelUpSound->SetVolume(vol);
            gLevelUpSound->Play();
        }
    }
}

// Closes the active popup (clearing the queued list if it was popup 8),
// marks bit 0 of gPopupsSeen and records the dismiss timestamp.
void DismissPopup(void) {
    if (gCurrentPopup == 8) {
        gNextQueuedPopup = 0;
        gQueuedPopups.count = 0;
    }
    gCurrentPopup = 0;
    gPopupsSeen |= 1;
    gPopupStartTime = GetMicroseconds();
}

// Returns the position of name (ignoring case) in "none", "nice_landing", "morph_enabled", "morph_activated",
// "excite_turbo", "excite_jump", "excite_overheat" (0 to 6), or 0 when it matches none. LoadPopupDefinitions calls it.
int FindPopupIndex(const char* name) {
    const char* names[7] = {"none", "nice_landing", "morph_enabled", "morph_activated", "excite_turbo", "excite_jump",
                            "excite_overheat"};
    for (u32 i = 0; i < 7; i++) {
        if (strcasecmp(name, names[i]) == 0) {
            return i;
        }
    }
    return 0;
}

// At race physics start: syncs gPopupsSeen with the slot's "popups_seen" option, reads each "popup" node of
// "popups.val" (text and repeat, into the def its "name" picks), makes the "Popup" volume handle and the "levelup.sfx"
// and four "tut_instr.sfx" sounds at "effects_volume", clears the current popup and loads popups 1 and 2's layouts.
void LoadPopupDefinitions(void) {
    PopupDef* d;
    SyncOptionInt(Prefs(), "popups_seen", &gPopupsSeen);
    const char* file = "popups.val";
    gPopupTable = TryLoadValueTable(file);
    if (gPopupTable) {
        int i = 0;
        ValueNode* node = gPopupTable->GetChild(0);
        while (node) {
            if (strcasecmp(node->GetName(), "popup") == 0) {
                d = &gPopupDefs[FindPopupIndex(node->GetValue("name"))];
                d->text = node->GetValue("text");
                d->repeat = node->GetBool("repeat", 0);
            }
            node = gPopupTable->GetChild(++i);
        }
    } else {
        DebugPrint("Popup: Couldn't find file %s", file);
    }
    gPopupVolumeHandle = AllocateVolumeHandle("Popup");
    gLevelUpSound = CreateSound2D("levelup.sfx", kSndClassUi);
    f32 vol = 1.0f;
    GetOrSetOptionFloat(4, "effects_volume", &vol);
    if (gLevelUpSound) {
        gLevelUpSound->SetVolume(vol);
    }
    for (u32 j = 0; j < 4; j++) {
        gTutorialInstructionSounds[j] = CreateSound2D("tut_instr.sfx", kSndClassUi);
        if (gTutorialInstructionSounds[j]) {
            gTutorialInstructionSounds[j]->SetVolume(vol);
        }
    }
    gNextInstructionSound = 0;
    gCurrentPopup = 0;
    gPopupStartTime = -1;
    for (u32 k = 0; k < 9; k++) {
        LoadPopupLayouts(k);
    }
}

// At race physics cleanup: frees each popup's layout and texture, the "Popup" volume handle, the level-up and
// instruction sounds and popups.val, then stores gPopupsSeen in the slot's "popups_seen" option and clears it.
void ClearPopupResources(void) {
    for (u32 i = 0; i < 9; i++) {
        PopupDef* d = &gPopupDefs[i];
        if (d->layout) {
            delete d->layout;
            d->layout = 0;
        }
        if (d->tex != -1) {
            gxForgetTexture(d->tex);
            d->tex = -1;
        }
        ReleaseBuiltinPopup(i);
    }
    FreeVolumeHandle(&gPopupVolumeHandle);
    if (gLevelUpSound) {
        delete gLevelUpSound;
        gLevelUpSound = 0;
    }
    for (u32 j = 0; j < 4; j++) {
        if (gTutorialInstructionSounds[j]) {
            delete gTutorialInstructionSounds[j];
            gTutorialInstructionSounds[j] = 0;
        }
    }
    if (gPopupTable) {
        FreeValueTable(gPopupTable);
        gPopupTable = 0;
    }
    gCurrentPopup = 0;
    SetOptionInt(Prefs(), "popups_seen", gPopupsSeen);
    gPopupsSeen = 0;
}

// Syncs popups_seen with preferences and empties the popup queue by resetting its index and count.
void SavePopupSeenFlags(void) {
    SyncOptionInt(Prefs(), "popups_seen", &gPopupsSeen);
    gNextQueuedPopup = 0;
    gQueuedPopups.count = 0;
}

// While a popup is current, pauses physics and sets the "Popup" volume handle to 0. Once none is and gPopupStartTime is
// set (not negative), resumes physics, sets the handle to 1.0f and resets gPopupStartTime to -1.
void UpdatePopupPause(void) {
    if (gCurrentPopup) {
        PausePhysics();
        SetVolumeClamped(gPopupVolumeHandle, 0.0f);
    } else if (gPopupStartTime >= 0) {
        ResumePhysics();
        SetVolumeClamped(gPopupVolumeHandle, 1.0f);
        gPopupStartTime = -1;
    }
}

// Tests whether a popup is current. A queued popup alone does not count as active.
int IsPopupActive(void) { return gCurrentPopup != 0; }

// Starts popup 7 or 8 in single-view mode when no popup is active and
// it is repeatable or unseen; other IDs always return 0.
int TryShowPopup(int id, int sound) {
    if ((id == 7 || id == 8) && GetViewCount() == 1 && gCurrentPopup == 0) {
        if (gPopupDefs[id].repeat || !(gPopupsSeen & (1 << id))) {
            StartPopup(id, sound);
            return 1;
        }
    }
    return 0;
}

// While a popup is up, returns 1 and, once physics is paused, draws it: its draw callback if it has one, else a box,
// its text, "Press A to continue" and DrawBuiltinPopup; then its drawer and the dash drawing. Returns 0 with none.
int DrawPopup(void) {
    if (gCurrentPopup) {
        if (IsPhysicsPaused()) {
            PopupDef* d = &gPopupDefs[gCurrentPopup];
            if (d->draw) {
                d->draw(d->arg, d->text);
            } else {
                DrawNiceBox(-1, -170.0f, 70.0f, 340.0f, 190.0f);
                DrawFormattedText(1.0f, -1, 0xC, 0.0f, 50.0f, 300.0f, "%s", gPopupDefs[gCurrentPopup].text);
                DrawFormattedString(1.0f, -1, 0xC, 0.0f, -200.0f, "Press A to continue");
                DrawBuiltinPopup(gCurrentPopup);
            }
            if (gPopupDefs[gCurrentPopup].drawer) {
                gPopupDefs[gCurrentPopup].drawer->Draw();
            }
            FlushDashDrawing();
        }
        return 1;
    }
    return 0;
}

// While a popup is up, takes every key (returns 1); once physics is paused, 0x58 or Enter shows the next queued popup
// or dismisses this one, then plays the next of the four "tut_instr.sfx" sounds (dash sounds if it is missing or still
// playing). Returns 0 with no popup.
int HandlePopupInput(int key) {
    if (gCurrentPopup) {
        if (IsPhysicsPaused()) {
            switch (key) {
            case 0x58:
            case 0xD:
                if (gCurrentPopup == 8 && gNextQueuedPopup < gQueuedPopups.count) {
                    StartPopup(8, 0);
                } else {
                    DismissPopup();
                }
                if (gTutorialInstructionSounds[gNextInstructionSound] &&
                    !gTutorialInstructionSounds[gNextInstructionSound]->playing) {
                    f32 vol = 1.0f;
                    GetOrSetOptionFloat(4, "effects_volume", &vol);
                    gTutorialInstructionSounds[gNextInstructionSound]->SetVolume(vol);
                    gTutorialInstructionSounds[gNextInstructionSound]->Play();
                } else {
                    PlayDashAcceptSound();
                }
                gNextInstructionSound = (gNextInstructionSound + 1) % 4u;
                break;
            }
        }
        return 1;
    }
    return 0;
}

// ChallengeBase::Start and ChalList::Start queue the popup text and drawing data here.
void QueuePopup(const char* arg, const char* text, PopupDrawFn draw, IOverlayCmd* drawer) {
    PopupDef* d = gQueuedPopups.Add();
    d->draw = draw;
    d->drawer = drawer;
    d->arg = arg;
    d->text = text;
    d->repeat = 0;
}
