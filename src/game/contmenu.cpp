// Unused: a menu for rumble and speaker settings on two Wii Remotes. The screen exists in contunified.lyt.
// ShowOptionsMenu would open it on the controller settings result (3). No US Options control, key binding
// or poll returns that result.
// 1. Each remote has a rumble row and a speaker row. Up and Down would move among these and a final
//    Decide row. Left turns a focused option on and Right turns it off.
// 2. Switching rumble on starts a half-second preview. Switching the speaker on queues a sound for
//    the next update. Turning an option off leaves its timer or pending sound alone.
// 3. Confirming on Decide would write the four choices, request a save and stop rumble by channel number.
//    Back skips those steps. Both exits return the selection to the first row.
// Talks to: uioptions, uiapi, options, sound, rjoy, joy, rmemcard.
#include "game/common.h"
#include "game/sound.h"
#include "game/gtext.h"
#include "game/options.h"
#include "game/rmemcard.h"
#include "game/mcsys.h"
#include "game/rjoy.h"
#include "game/kernel.h"
#include "game/uistyle.h"
#include "game/uidraw.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/menustate.h"
#include "game/keycode.h"
#include "game/joy.h"
#include "game/contmenu.h"


// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.

int gControllerRow;      // the selected row
int gLastControllerRow = 4;  // the last row

// Unused: highlight Decide on the last row. The Enter key filter handles confirmation.
class DecideItem : public UICustomControl {
public:
    // Unused controller dialog. Starts the Decide row unselected until its first row check.
    DecideItem(void) { selected = 0; }
    // Unused controller dialog. The local Decide control needs no cleanup beyond its base destructor.
    virtual ~DecideItem(void) {}
    // Unused Decide control. Closing the custom widget would leave selection alone.
    virtual void Exit(void) {}
    // UICustom::Update selects this item on the last controller row and clears
    // the selection on every other row.
    virtual void Update(void) {
        if (gControllerRow == gLastControllerRow) {
            selected = 1;
        } else {
            selected = 0;
        }
    }
    // Unused controller dialog. Would draw the Decide caption with the selection state of the last row.
    virtual void Draw(void) { DrawText(*this, 0x12, 0, 0, "UIOptions:DECIDE", selected); }

    // Unused dialog: 1 on the last controller row, else 0; Draw passes it as the Decide caption's colour.
    int selected;  // offset 0x18
};

// Unused: common focus, input and drawing for the four switches.
class OptionItem : public UICustomControl {
public:
    // Clears selected and focused, sets value to 1 and gets the uifnt_o.gtx font.
    OptionItem(void) {
        selected = 0;
        value = 1;
        focused = 0;
        font = gTextGetFont("uifnt_o.gtx");
    }
    // Releases the option item's text font and clears the font pointer.
    virtual ~OptionItem(void) {
        ReleaseGTextFont(font);
        font = 0;
    }
    // Uncalled option slot. Neither rumble nor speaker settings use it to load or save a value.
    virtual void Unk60(void) {}  // empty; nothing calls it
    // Unused controller dialog. The inherited close hook leaves both option values untouched.
    virtual void Exit(void) {}
    // Unused base save hook. Both controller options provide their own implementations.
    virtual void Save(void) {}
    // RumbleItem and SpeakerItem pass their keys here. Left turns a focused
    // option on and right turns it off. The handler always returns zero.
    virtual int Key(int key) {
        if (focused) {
            switch (key) {
            case kKeyLeft:
                if (!value) {
                    value = 1;
                }
                break;
            case kKeyRight:
                if (value) {
                    value = 0;
                }
                break;
            }
        }
        return 0;
    }
    // The current controller row gets both focus and selection. All
    // other rows clear both flags when they update.
    virtual void Update(void) {
        if (gControllerRow == index) {
            selected = 1;
            focused = 1;
        } else {
            selected = 0;
            focused = 0;
        }
    }
    // Draws one controller rumble or speaker row and its Enable/Disable states
    // for UICustom in MenuDoControlUnified.
    virtual void Draw(void) {
        int on;
        int off;
        if (focused) {
            if (value) {
                on = 3;
                off = 0;
            } else {
                on = 0;
                off = 3;
            }
        } else {
            if (value) {
                on = 2;
                off = 0;
            } else {
                on = 0;
                off = 2;
            }
        }
        if (index % 2 != 0) {
            DrawText(*this, 0xC9, 0, 0, "UIOptions:SPEAKER", selected);
        } else {
            DrawText(*this, 0xC9, 0, 0, "UIOptions:RUMBLE", selected);
        }
        DrawText(*this, 0xCA, 345, 2, "UIOptions:ENABLE", on);
        DrawText(*this, 0xCA, 445, 2, "UIOptions:DISABLE", off);
    }

    // Unused dialog: "uifnt_o.gtx", held while the row exists; Draw never uses it.
    GTextFont* font;      // offset 0x18
    // Unused dialog: 1 on the current row, else 0; Draw passes it as the row caption's colour.
    int selected;  // offset 0x1C
    // Unused dialog: the row, 2 * pad (rumble) or 2 * pad + 1 (speaker), matched with gControllerRow.
    int index;     // offset 0x20
    int pad;       // offset 0x24 (the controller)
    // Unused dialog: the Enable/Disable switch, synced on Load, flipped by left/right, written by Save.
    bool value;    // offset 0x28
    // Unused dialog: set on the current row; only then do left and right change value.
    bool focused;  // offset 0x29
};

// Unused: a change from off to on starts the timer. Right clears the value without cancelling the preview.
class RumbleItem : public OptionItem {
public:
    // Unused rumble row. The old start time keeps the motor off until enabling rumble starts a half-second preview.
    RumbleItem(void) { start = -1000.0f; }
    // Uses the pad's even menu index and syncs force_feedback with option section pad + 8.
    virtual void Load(int pad) {
        this->pad = pad;
        index = pad * 2;
        SyncOptionBool(pad + 8, "force_feedback", &value);
    }
    // Unused controller dialog. Accepting would write force_feedback for this pad in option section 8 or 9.
    virtual void Save(void) { SetOptionBooleanValue(pad + 8, "force_feedback", value); }
    // When UICustom sends left to the focused item, turning rumble on starts
    // a half-second test. Right turns rumble off without resetting the timer.
    virtual int Key(int key) {
        if (focused) {
            switch (key) {
            case kKeyLeft:
                if (!value) {
                    value = 1;
                    start = GetMilliseconds() / 1000.0f;
                }
                break;
            case kKeyRight:
                if (value) {
                    value = 0;
                }
                break;
            }
        }
        return OptionItem::Key(key);
    }
    // The controller menu requests rumble strength 1.0 for half a second after the test starts.
    // It requests zero afterward, then updates the option.
    virtual void Update(void) {
        if (GetMilliseconds() / 1000.0f - start < 0.5f) {
            // Unused rumble preview. Keeping both arguments in locals loads the two floats before the pad number.
            f32 strength = 1.0f;
            f32 stopLevel = 0.0f;
            SetRemoteRumble(pad, strength, stopLevel);
        } else {
            SetRemoteRumble(pad, 0.0f, 0.0f);
        }
        OptionItem::Update();
    }

    // Unused dialog: start of the 0.5 s test rumble, in seconds; -1000 until rumble is switched on.
    f32 start;  // offset 0x2C
};

// Unused: a change from off to on queues a_accept.sfx. Update sets the pad mask before requesting playback.
class SpeakerItem : public OptionItem {
public:
    // Each speaker control starts with a clear change flag and pad mask.
    // It sets the accept sound's volume to 1.0 or panics if creation fails.
    SpeakerItem(void) {
        changed = 0;
        mask = 0;
        sound = CreateSound2D("a_accept.sfx", kSndClassUi);
        if (sound) {
            sound->SetVolume(1.0f);
        } else {
            GamePanic("Invalid sound file in SpeakerControl");
        }
    }
    // Deletes the speaker test's accept sound if present.
    virtual ~SpeakerItem(void) {
        if (sound) {
            delete sound;
        }
    }
    // Stores pad and index 2 * pad + 1, syncs controller_speaker with value in section pad + 8 and sets mask bit pad.
    virtual void Load(int pad) {
        this->pad = pad;
        index = pad * 2 + 1;
        SyncOptionBool(pad + 8, "controller_speaker", &value);
        mask |= 1 << this->pad;
    }
    // Unused controller dialog. Accepting would save this pad's controller_speaker switch in section 8 or 9.
    virtual void Save(void) { SetOptionBooleanValue(pad + 8, "controller_speaker", value); }
    // When UICustom sends left to the focused item, turning the speaker on
    // queues a sample for Update. Right clears the option.
    virtual int Key(int key) {
        if (focused) {
            switch (key) {
            case kKeyLeft:
                if (!value) {
                    value = 1;
                    changed = 1;
                }
                break;
            case kKeyRight:
                if (value) {
                    value = 0;
                }
                break;
            }
        }
        return OptionItem::Key(key);
    }
    // On a UICustom update, plays the queued speaker sample with the pad mask
    // before updating the option row.
    virtual void Update(void) {
        if (changed) {
            changed = 0;
            sound->SetMask(mask);
            sound->Play();
        }
        OptionItem::Update();
    }

    // Unused dialog: set when Key switches the speaker on; Update then plays the test sound once.
    bool changed;  // offset 0x2A
    u32 mask;      // offset 0x2C
    GameSound* sound;  // offset 0x30
};

// Unused: move up one row, stopping at the first.
int SelectPrevControllerRow(int) {
    if (--gControllerRow < 0) {
        gControllerRow = 0;
    }
    UpdateUIPulse(0);
    return 0;
}

// Unused: move down one row, stopping at Decide.
int SelectNextControllerRow(int) {
    if (++gControllerRow > gLastControllerRow) {
        gControllerRow = gLastControllerRow;
    }
    UpdateUIPulse(0);
    return 0;
}

// Unused: accept Enter only on Decide, the last row (index 4).
int IsLastControllerRow(int) { return gControllerRow == gLastControllerRow; }

// Unused: load force_feedback and controller_speaker for the first two remotes (sections 8 and 9).
// Missing settings are created as enabled even if the player later backs out. Confirming writes the choices,
// requests a save and stops rumble on consecutive channels starting at zero, one per connected remote.
// Gaps in the connected channels can leave a remote out. Both confirm and Back reset the row.
void MenuDoControlUnified(void) {
    RumbleItem rumble[2];
    SpeakerItem speaker[2];
    for (int i = 0; i < 2; i++) {
        rumble[i].Load(i);
        speaker[i].Load(i);
    }
    DecideItem decide;
    MenuItem items[] = {
        MenuItem("c1rumble", UIMAP_CONTROL, &rumble[0], 0, 0),
        MenuItem("c1speaker", UIMAP_CONTROL, &speaker[0], 0, 0),
        MenuItem("c2rumble", UIMAP_CONTROL, &rumble[1], 0, 0),
        MenuItem("c2speaker", UIMAP_CONTROL, &speaker[1], 0, 0),
        MenuItem("decide", UIMAP_CONTROL, &decide, 0, 0),
        MenuItem(kKeyUp, 0, SelectPrevControllerRow),
        MenuItem(kKeyDown, 0, SelectNextControllerRow),
        MenuItem(kKeyEnter, -2, IsLastControllerRow),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"contunified.lyt", items, NULL, 0, 0};
    switch (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1)) {
    case -2:
        for (int i = 0; i < 2; i++) {
            rumble[i].Save();
            speaker[i].Save();
        }
        if (IsMemCardPresent()) {
            MemCardSystemSave();
        }
        for (int i = 0; i < CountActiveControllers(); i++) {
            StopRumble(i);
        }
    case -1:
        gControllerRow = 0;
        break;
    default:
        GamePanic("MenuDoControlUnified: invalid return value from dialog!");
        break;
    }
}
