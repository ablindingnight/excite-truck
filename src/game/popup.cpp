// Help popups: boxes that hold the race until the player presses the 2 button. Only the Tutorial's show in the US
// game: each lesson's help pages and the lesson list's "Congratulations!" box, each shown in slot 8 from a queue.
// In every mode, each race's physics start loads popups.val, the sounds and the seen bits (LoadPopupDefinitions).
// Every physics reset (race start, retry, restart, each lesson pick, and the reset RunRace runs after the race) reloads
// the seen bits and empties the queue (SavePopupSeenFlags); then tutorial.cpp queues its popups (QueuePopup) and calls
// TryShowPopup(8), which starts the next one if none is up, seen bit 8 is clear and there is one view (Tutorial: one).
// While one is up: physics stops two ticks later, and the "Popup" volume handle mutes the sound effects (UI-class
// sounds, the built-in music among them, play on); once paused it draws in place of the race overlays; it takes every
// key (no escape menu), and the 2 button shows the next page or closes the last, with a tut_instr.sfx sound.
// Seen bits (bit n: popup n started; bit 0: a popup closed) live in the profile slot's "popups_seen" option but never
// change it: the reset after each race reloads them before race cleanup stores them, so the option stays 0. They hide
// nothing either: the queue is refilled only after a reload, and it is empty again once the last page closes.
// Unused in the US game: ids 1-6, popups.val's six hints (BetaCar::Update, AwardBetaCar and CarBody::PreStep ask;
// TryShowPopup takes only 7 and 8), and 7 (nothing asks). So DrawPopup's plain box with "Press A to continue",
// DrawBuiltinPopup and the repeat flag never act, and LoadPopupLayouts' betalyt.val and zonetex.tex are never drawn.
// Talks to: tutorial (queue, draw callback), options, ident, physics, mixer, sound, world, ovlayout, dashhelper.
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
    // "repeat" in popups.val (false in all six): would show it again once seen. No effect: only 7 and 8 start, and
    // theirs stays 0 (QueuePopup).
    u8 repeat;            // offset 0x0
    // The message: popups.val's text, a help page's desc<n>, or Tutorial:FINISHED_BODY.
    const char* text;     // offset 0x4
    // The title (DrawTutorialPopup's first argument): the lesson's "title" or Tutorial:FINISHED_HEAD; "" in built-ins.
    const char* arg;      // offset 0x8
    // betalyt.val, for built-in popups 1 and 2 (never drawn: see top).
    ILayout* layout;      // offset 0xC
    // A help page's overlay layout (its lyt key; 0 without one), drawn after the page.
    IOverlayCmd* drawer;  // offset 0x10
    // zonetex.tex, drawn on the "stuntbar_bg_circle" art.
    s32 tex;              // offset 0x14
    // DrawTutorialPopup for every queued popup; none for the built-ins, which use the plain box.
    PopupDrawFn draw;     // offset 0x18
};
}  // namespace

void ReleaseBuiltinPopup(int id);
void DrawBuiltinPopup(int id);
void DismissPopup(void);


// Popup slots: 0 = none, 1-6 popups.val's hints (FindPopupIndex), 7 never used, 8 the queued popup being shown.
PopupDef gPopupDefs[9];
FixedSimpleArray<PopupDef, 8> gQueuedPopups;  // queued popups
s32 gPopupsSeen;          // seen bits synchronized through options
s32 gNextQueuedPopup;          // next queued popup
ValueTable* gPopupTable;  // popups.val
s32 gCurrentPopup;          // current popup
VolumeHandle* gPopupVolumeHandle;          // "Popup" effects volume handle: 0 while one is up (built-in music plays on)
Sound2D* gLevelUpSound;     // this file's levelup.sfx: in the US game only for the Congratulations box (see StartPopup)
s32 gNextInstructionSound;
Sound2D* gTutorialInstructionSounds[4];  // tut_instr.sfx
s64 gPopupStartTime = -1;     // last start or close time; only "set" (not -1) is read: a resume is owed

// Adds 12 to the current profile slot to select the option section for popup seen flags.
static inline int Prefs(void) { return IdentGetCurrentSlot() + 0xC; }


// For popup 1 loads the overlay layout "betalyt.val"; for popup 2 the same layout and the texture "zonetex.tex" into
// tex. Other ids do nothing. LoadPopupDefinitions calls it for ids 0 to 8; nothing draws the loads (see top).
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

// Unused: (see top) DrawPopup calls it only for a popup without a draw callback. Would add the built-ins' drawing after
// the box and text: 1 (nice_landing) writes "Nice Landing!" into its layout's "morphs_enabled" text, 2 (morph_enabled)
// blinks the "stuntbar_bg_circle" art every 500 ms with a circle inside it, 3 (morph_activated) calls the empty stub.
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
// Of the asks that start a popup, only ChalList::Update's (the Congratulations box) wants sound; the others pass 0.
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

// At each race's physics start: loads gPopupsSeen from the slot's "popups_seen" option (or creates it from 0), reads
// each "popup" node of "popups.val" (text and repeat, into the def its "name" picks), makes the "Popup" volume handle
// and the "levelup.sfx" and four "tut_instr.sfx" sounds at "effects_volume", clears the current popup and loads popups
// 1 and 2's layouts.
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
// instruction sounds and popups.val, then stores gPopupsSeen in the slot's "popups_seen" option and clears it. The
// value stored is the one RunRace's last reset reloaded, so the option never changes (see top).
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

// Saves nothing, despite its name: at every ResetRacePhysics, reloads gPopupsSeen from the slot's "popups_seen" option
// (LoadPopupDefinitions has made it by then) and empties the popup queue by resetting its index and count.
void SavePopupSeenFlags(void) {
    SyncOptionInt(Prefs(), "popups_seen", &gPopupsSeen);
    gNextQueuedPopup = 0;
    gQueuedPopups.count = 0;
}

// Each physics tick: while a popup is current, asks for a physics pause and sets the "Popup" volume handle to 0 (all
// but UI-class sounds go quiet). Once none is and gPopupStartTime is set (not negative), asks for a resume, sets the
// handle to 1.0f and resets gPopupStartTime to -1.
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

// Starts popup 7 or 8 in single-view mode when no popup is active and it is repeatable or unseen, and returns 1 (also
// for 8 with an empty queue, which starts nothing). Other ids return 0 (popups.val's 1-6 never show); none asks for 7.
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
// its text, "Press A to continue" and DrawBuiltinPopup (never: every popup shown has DrawTutorialPopup); then its
// drawer and the dash drawing. Returns 0 with none.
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

// While a popup is up, takes every key (returns 1); once physics is paused, X (the 2 button) or Enter shows the next
// queued popup or dismisses this one, then plays the next of four copies of "tut_instr.sfx" in turn (the dash accept
// sound if that copy is missing or still playing; the turn resets only at load). Returns 0 with no popup.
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

// ChallengeBase::Start (one per help page) and ChalList::Start (the Congratulations box) queue the popup text and
// drawing data here, with repeat 0; ResetRacePhysics empties the queue first (SavePopupSeenFlags). Add does not check
// the 8-entry limit; a lesson has at most 4 pages (desc1-desc4 in chal_eves.val), so it is never reached.
void QueuePopup(const char* arg, const char* text, PopupDrawFn draw, IOverlayCmd* drawer) {
    PopupDef* d = gQueuedPopups.Add();
    d->draw = draw;
    d->drawer = drawer;
    d->arg = arg;
    d->text = text;
    d->repeat = 0;
}
