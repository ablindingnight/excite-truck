// The main menu's Options screen lets the player adjust music and effects volume, choose race music,
// choose an icon set, watch the credits or erase the current profile.
// 1. Both volume sliders take effect while the menu is open. Race music offers the game's songs or
//    shuffled MP3s. Custom appears when events have different settings or use a fixed song.
//    Custom keeps those choices. With no MP3s the row shows the game's music and cannot be changed.
// 2. An S in all six Super Challenge events unlocks the icon choice. Passing every Super Excite cup
//    enables the A button for skippable credits. Coming back from the credits reopens Options and puts
//    the race music row back to the profile's saved choice, dropping any change made to it.
// 3. Press 1 to go back. If MP3s are available and the race music choice changed, the player must
//    confirm the change to leave this way. A normal exit writes both volumes and the profile's icon
//    choice, applies the race music choice if MP3s are available and requests a save.
// 4. Press 2 on Erase Data and confirm to clear this profile and reload its event progress. The main
//    menu then requests a save and returns to profile selection. This skips the normal Options exit.
// Unused: the older options.lyt menu and its separate pages for display, sound mode and controls.
// Talks to: popwarn, uiapi, widgets, options, musicplr, trackmusic, eventpath, credits, ident, mcsys.
#include "game/trackmusic.h"
#include "game/mrender.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/mstats.h"
#include "game/opsound.h"
#include "game/nameent.h"
#include "game/profile.h"
#include "game/pathcareer.h"
#include "game/gtext.h"
#include "game/credits.h"
#include "game/uiapi.h"
#include "game/eventpath.h"
#include "game/ident.h"
#include "game/options.h"
#include "game/rmemcard.h"
#include "game/mcsys.h"
#include "game/musicplr.h"
#include "game/mixer.h"
#include "game/widgetwin.h"
#include "game/uistyle.h"
#include "game/uianime.h"
#include "game/uidraw.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include <stdarg.h>
#include "game/menuwidget.h"
#include "game/menuwidget_inl.h"
#include "game/carlayout.h"
#include "game/contmenu.h"

#include "game/menustate.h"

#include "game/slideritem.h"
#include "game/keycode.h"
#include "game/controls.h"
#include "game/setmenu.h"
#include "game/uioptions.h"
#include "game/unitmenu.h"
#include "game/unlkmenu.h"

// Widget groups of "options_uni.lyt", as it numbers them.
enum OptionsGroup {
    kOptGroupAudio = 3,             // the "audio" option ("ascustom")
    kOptGroupIconSet = 6,           // the icon set option ("iconcustom", "iconset")
    kOptGroupCreditsPrompt = 0x1D,  // the "UIOptions:CREDITS_PROMPT" prompt
    kOptGroupContinue = 0x1E        // the "Generic:CONTINUE" prompt
};

int ConfirmEraseBody(int unused);
int AreSpecialIconsUnlocked(void);

// The options values behind the universal page, with the values on entry.
struct OptValues {
    // Does nothing; sCur and sSaved, the options page's current and entry values, are the only objects.
    OptValues(void) {}
    // Display type from GetDisplayType; the "cvideo" list never changes it, so SetDisplayType never runs here.
    s32 aspect;     // offset 0x0
    // The aspect on entry; always equal to aspect (each poll copies it).
    s32 aspectOld;  // offset 0x4
    // Sound mode from GetSoundMode; nothing edits it (the "audio" row shows track), so it never changes.
    s32 audio;      // offset 0x8
    // Copy of audio; always equal to it, so MixerSetSoundMode never runs here.
    s32 audioOld;   // offset 0xC
    // Music volume 0 to 1 ("music_volume", 1 by default); applied every poll and saved on exit.
    f32 music;      // offset 0x10
    // Effects volume 0 to 1 ("effects_volume", 1 by default); applied every poll and saved on exit.
    f32 sfx;        // offset 0x14
    // Track music mode (default, random, customized) on the "audio" row; saved on exit only with MP3s.
    s32 track;      // offset 0x18
    // Track mode on entry; Escape asks to confirm a change when MP3 tracks exist.
    s32 trackOld;   // offset 0x1C
    // Icon set (normal or special 1) for the current identity, "icon_set" in slot + 0xC.
    s32 icon;       // offset 0x20
};

// A choice list drawn with its own font (the aspect ratio).
class VideoList : public UICustomControl {
public:
    // ShowOptionsMenu builds the aspect list from a null-terminated set of
    // labels. The list keeps the label pointers and the selection pointer.
    VideoList(s32* selection, const char* label, ...) {
        va_list ap;
        int i;
        font = gTextGetFont("uifnt_o.gtx");
        dirty = 0;
        va_start(ap, label);
        count = 0;
        do {
            count++;
        } while (va_arg(ap, const char*));
        strs = new ("VideoListCustom") const char*[count];
        va_start(ap, label);
        i = 0;
        do {
            strs[i++] = label;
            label = va_arg(ap, const char*);
        } while (label);
        value = selection;
    }
    // Deletes the label pointer array, releases the font and clears the font pointer.
    virtual ~VideoList(void) {
        delete[] strs;
        ReleaseGTextFont(font);
        font = 0;
    }
    // Draws nothing, so the cvideo control is blank; UICustom::Draw calls it on the options page.
    virtual void Draw(void) {}
    // Unused previous choice. Wraps zero to the last entry, otherwise steps back, and sets the unread dirty flag.
    virtual void Prev(void) {
        dirty = 1;
        *value = (count + *value - 1) % count;
    }
    // Advances the aspect selection with wraparound and sets the unread dirty flag.
    virtual void Next(void) {
        dirty = 1;
        *value = (*value + 1) % count;
    }
    // Unused: VideoList's own slot, and nothing calls it. True above the first label.
    virtual int HasPrev(void) { return *value > 0; }
    // Unused: VideoList's own slot, and nothing calls it. True below the last label.
    virtual int HasNext(void) { return *value < count - 1; }
    // Unused: VideoList's own slot, and nothing calls it. Gives the selected label.
    virtual const char* Get(void) { return strs[*value]; }

    // Unused: the labels (Display:STANDARD, Display:WIDESCREEN); only Get reads them, and nothing calls it.
    const char** strs;  // offset 0x18
    // Unused: label count, 2; only Next, Prev and HasNext read it, and nothing reaches them.
    s32 count;          // offset 0x1C
    // Unused: points at sCur.aspect, but only VideoList's own slots use it and nothing calls them.
    s32* value;         // offset 0x20
    // Unused: uifnt_o.gtx, loaded and released but never drawn with (Draw is empty).
    GTextFont* font;         // offset 0x24
    // Unused: set by Next and Prev, which nothing calls; never read.
    u8 dirty;           // offset 0x28
};

// A list of localized choices for one value.
class ChoiceList : public MenuWidget {
public:
    // ShowOptionsMenu uses this for audio and icon choices. The list keeps
    // the selection pointer and the label pointers up to the null terminator.
    ChoiceList(s32* selection, const char* label, ...) {
        va_list ap;
        int i;
        va_start(ap, label);
        count = 0;
        do {
            count++;
        } while (va_arg(ap, const char*));
        strs = new ("StringMultiCustom") const char*[count];
        va_start(ap, label);
        i = 0;
        do {
            strs[i++] = label;
            label = va_arg(ap, const char*);
        } while (label);
        value = selection;
    }
    // Frees the label array; runs as ShowOptionsMenu returns, for its audio and icon set lists.
    virtual ~ChoiceList(void) { delete[] strs; }
    // Steps back one choice, wrapping 0 to the last; MutableMulti's Left key calls it on the icon set row.
    virtual void Prev(void) { *value = (count + *value - 1) % count; }
    // Steps to the next choice, wrapping at count; MutableMulti's Right key calls it on the icon set row.
    virtual void Next(void) { *value = (*value + 1) % count; }
    // True above the first choice; MutableMulti asks it before a Left step and to draw the left arrow.
    virtual int HasPrevious(void) { return *value > 0; }
    // True below the last choice; MutableMulti asks it before a Right step and to draw the right arrow.
    virtual int HasNext(void) { return *value < count - 1; }
    // The selected label; MutableMulti shows and measures it on the icon set row.
    virtual const char* Current(void) { return strs[*value]; }

    // The labels up to the null; Current gives the selected one.
    const char** strs;  // offset 0x10
    // Label count (3 for audio, 2 for icons); Next and Prev wrap at it.
    s32 count;          // offset 0x14
    // The option it edits: sCur.icon for the "iconset" row; the sCur.audio list is on no row.
    s32* value;         // offset 0x18
};

// A choice list whose visible length can be cut down (the track music list).
class ChoiceListVar : public MenuWidget {
public:
    // ShowOptionsMenu builds the track music choices here. The full label
    // count stays in total when TrackCaption changes the available count.
    ChoiceListVar(s32* selection, const char* label, ...) {
        va_list ap;
        int i;
        va_start(ap, label);
        count = 0;
        do {
            count++;
        } while (va_arg(ap, const char*));
        strs = new ("StringMultiCustom") const char*[count];
        va_start(ap, label);
        i = 0;
        do {
            strs[i++] = label;
            label = va_arg(ap, const char*);
        } while (label);
        total = count;
        value = selection;
    }
    // Frees the label array; runs as ShowOptionsMenu returns.
    virtual ~ChoiceListVar(void) { delete[] strs; }
    // Steps back one music mode, wrapping 0 to the last shown; MutableMulti's Left key on the audio row calls it.
    virtual void Prev(void) { *value = (count + *value - 1) % count; }
    // Steps to the next music mode, wrapping at the shown count; MutableMulti's Right key on the audio row calls it.
    virtual void Next(void) { *value = (*value + 1) % count; }
    // True above the first music mode; MutableMulti asks it before a Left step and to draw the left arrow.
    virtual int HasPrevious(void) { return *value > 0; }
    // True below the last shown music mode; MutableMulti asks it before a Right step and to draw the right arrow.
    virtual int HasNext(void) { return *value < count - 1; }
    // The selected music mode's label; MutableMulti shows and measures it on the audio row.
    virtual const char* Current(void) { return strs[*value]; }
    // Sets how many music modes show (3 per-event, else 2); TrackCaption::Enter calls it.
    virtual void SetCount(s32 n) { count = n; }
    // Writes the selected music mode; TrackCaption sets it at Enter, when MP3 tracks appear and while there are none.
    virtual void Set(s32 v) { *value = v; }
    // Unused: nothing calls it (TrackCaption only uses SetCount and Set). Returns the selected mode.
    virtual s32 Value(void) { return *value; }

    // The three track music labels (default, random, customized); Current gives the selected one.
    const char** strs;  // offset 0x10
    // Choices shown: TrackCaption sets 3 when the mode is per-event, else 2; Next and Prev wrap at it.
    s32 count;          // offset 0x14
    // The full label count (3); never read.
    s32 total;          // offset 0x18
    // Points at sCur.track: the arrows and TrackCaption's Set write it.
    s32* value;         // offset 0x1C
};

// The erase-data button: armed while the layout's cursor is on it.
class EraseButton : public UICustomControl {
public:
    // Starts the erase button with selection zero and the armed flag clear.
    EraseButton(void) {
        sel = 0;
        armed = 0;
    }
    // Sets f18 to -1, which nothing reads; UICustom::Open calls it as the options page opens.
    virtual void Enter(void) { f18 = -1; }
    // Arms the erase button on menu item 4. Entering or leaving that
    // item updates the pulse and the selection together.
    virtual void Update(void) {
        u32 on = UIGetMenuIndex() == 4;
        if (armed != on) {
            UpdateUIPulse(0);
            if (on) {
                sel = 1;
            } else {
                sel = 0;
            }
            armed = on;
        }
    }
    // Handles keys for UICustom in ShowOptionsMenu; Enter while armed runs
    // ConfirmEraseBody and sets widget window result 6 on confirmation.
    virtual int Key(int key) {
        switch (key) {
        case 0xD:
            if (armed && ConfirmEraseBody(0)) {
                SetWidgetWindowResult(6);
                break;
            }
            return 0;
        default:
            return 0;
        }
        return 1;
    }
    // Draws the localized Erase Data label in style 0xCB using the armed row's selection state.
    virtual void Draw(void) {
        DrawText(*this, 0xCB, 0, 0, "UIOptions:ERASEDATA", sel);
    }
    // Whether the cursor is on the erase row; the three option captions and UpdateOptionsScreen ask it.
    virtual int Armed(void) { return armed; }

    // Only set to -1 at Enter; never read.
    s32 f18;   // offset 0x18
    // Text state for Draw: 1 while armed, else 0.
    s32 sel;   // offset 0x1C
    // Cursor on menu row 4: the Enter key then asks to erase, and the options poll shows the continue group.
    u8 armed;  // offset 0x20
};

static OptValues sCur;
static OptValues sSaved;
s32 gOptionsMenuIndex = -1;
EraseButton* gEraseButton;

// The music/sound/icon caption widgets share this base.
class OptCaption : public UICustomControl {
public:
    // Starts sel at 0; the base constructor of the effects, music and icon captions ShowOptionsMenu builds.
    OptCaption(void) { sel = 0; }
    // Does nothing; UICustom::Open calls it for the effects and music captions (IconCaption has its own).
    virtual void Enter(void) {}
    // Does nothing; UICustom::Close calls it for the effects, music and icon captions.
    virtual void Exit(void) {}
    // Unused: the effects, music and icon captions all override it, and no plain OptCaption is made. Does nothing.
    virtual void Update(void) {}
    // Unused: the effects, music and icon captions all override it, and no plain OptCaption is made. Draws nothing.
    virtual void Draw(void) {}
    // Leaves every key unhandled (0); UICustom::HandleKey asks it for the effects, music and icon captions.
    virtual int Key(int key) { return 0; }

    // Text state for Draw: 1 while the cursor is on the caption's row, else 0; left as it was while Erase is armed.
    s32 sel;  // offset 0x18
};

class SfxCaption : public OptCaption {
public:
    // The sound effects caption follows menu item 1 and keeps its
    // selection while the erase button is armed.
    virtual void Update(void) {
        if (!gEraseButton->Armed()) {
            switch (UIGetMenuIndex()) {
            case 1:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
    }
    // Draws the effects volume label in style 0xC9. Its row 1 highlight stays unchanged while Erase is armed.
    virtual void Draw(void) {
        DrawText(*this, 0xC9, 0, 0, "UIOptions:SFXVOLUME", sel);
    }
};

class MusicCaption : public OptCaption {
public:
    // The music caption follows menu item 0 and keeps its selection
    // while the erase button is armed.
    virtual void Update(void) {
        if (!gEraseButton->Armed()) {
            switch (UIGetMenuIndex()) {
            case 0:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
    }
    // Draws the music volume label in style 0xC9. Its row 0 highlight stays unchanged while Erase is armed.
    virtual void Draw(void) {
        DrawText(*this, 0xC9, 0, 0, "UIOptions:MUSICVOLUME", sel);
    }
};

class IconCaption : public OptCaption {
public:
    // Starts special at 0, which nothing changes; ShowOptionsMenu makes the one icon caption.
    IconCaption(void) { special = 0; }
    // On opening Options, the icon group is visible and enabled if
    // special icons are unlocked or the caption's special flag is set.
    virtual void Enter(void) {
        if (AreSpecialIconsUnlocked() || special) {
            UIEnableGroup(kOptGroupIconSet);
            UIShowGroup(kOptGroupIconSet);
        } else {
            UIDisableGroup(kOptGroupIconSet);
            UIHideGroup(kOptGroupIconSet);
        }
    }
    // The icon caption follows menu item 3 and keeps its selection
    // while the erase button is armed.
    virtual void Update(void) {
        if (!gEraseButton->Armed()) {
            switch (UIGetMenuIndex()) {
            case 3:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
    }
    // Draws the icon set heading in style 0xC9. Its row 3 highlight stays unchanged while Erase is armed.
    virtual void Draw(void) {
        DrawText(*this, 0xC9, 0, 0, "UIOptions:ICONS", sel);
    }

    // Only 0, so the icon row shows only once special icons are unlocked.
    u8 special;  // offset 0x1C
};

// The race music caption stays visible when the SD card has no MP3s. The choice is disabled.
class TrackCaption : public UICustomControl {
public:
    // Stores the choice list pointer and starts the track caption enabled.
    TrackCaption(ChoiceListVar* choices) {
        list = choices;
        enabled = 1;
    }
    // Opening Options sets up three music choices in per-event mode
    // and two otherwise, then selects the current mode.
    virtual void Enter(void) {
        s32 m = GetTrackMusicMode();
        if (m == kTrackMusicPerEvent) {
            list->SetCount(3);
        } else {
            list->SetCount(2);
        }
        list->Set(m);
    }
    // Does nothing; UICustom::Close calls it for the race music caption.
    virtual void Exit(void) {}
    // Leaves every key unhandled (0); UICustom::HandleKey asks it for the race music caption.
    virtual int Key(int key) { return 0; }
    // With no MP3s, show the game's music, disable the race music row and move the cursor from that row
    // to effects volume. When MP3s return, restore the profile's music choice. With MP3s present,
    // highlight the caption only while the race music row is selected.
    virtual void Update(void) {
        u32 en = HasMp3Tracks();
        if (en == 1) {
            UIEnableGroup(kOptGroupAudio);
        } else {
            list->Set(kTrackMusicAllOff);
            if (UIGetMenuIndex() == 2) {
                UISetMenuIndex(1);
            }
            UIDisableGroup(kOptGroupAudio);
        }
        if (en == 0) {
            sel = 4;
        } else {
            switch (UIGetMenuIndex()) {
            case 2:
                sel = 1;
                break;
            default:
                sel = 0;
                break;
            }
        }
        if (enabled != en && en != 0) {
            list->Set(GetTrackMusicMode());
        }
        enabled = en;
    }
    // Draws the race music caption in style 0xC9, using the disabled state when no MP3 tracks are available.
    virtual void Draw(void) {
        DrawText(*this, 0xC9, 0, 0, "UIOptions:RACE_MUSIC", sel);
    }

    // Text state for Draw: 4 without MP3 tracks, else 1 on row 2 and 0 elsewhere.
    s32 sel;              // offset 0x18
    // The track music list: cut to 2 or 3 choices at Enter, forced to all off without MP3 tracks.
    ChoiceListVar* list;  // offset 0x1C
    // HasMp3Tracks at the last update (1 at first); when tracks appear, the list goes back to the saved mode.
    u8 enabled;           // offset 0x20
};

class CreditsPrompt;
CreditsPrompt* gCreditsPrompt;

// After the current profile passes every Super Excite cup, show the prompt and let A open credits.
class CreditsPrompt : public UICustomControl {
public:
    // Registers this credits prompt globally and records whether career path 1 has been passed.
    CreditsPrompt(void) {
        gCreditsPrompt = this;
        unlocked = IsCareerPathPassed(1);
    }
    // Clears gCreditsPrompt, so CanOpen refuses again; runs as ShowOptionsMenu returns.
    virtual ~CreditsPrompt(void) { gCreditsPrompt = 0; }
    // On entering Options, show the credits prompt if the player had passed every Super Excite cup
    // when the screen was built. Otherwise hide the prompt.
    virtual void Enter(void) {
        if (unlocked) {
            UIShowGroup(kOptGroupCreditsPrompt);
        } else {
            UIHideGroup(kOptGroupCreditsPrompt);
        }
    }
    // Allows the credits shortcut only while the prompt exists and its saved career check passed.
    static int CanOpen(int) {
        if (gCreditsPrompt && gCreditsPrompt->unlocked) {
            return 1;
        }
        return 0;
    }

    // IsCareerPathPassed(1) when built: shows the credits prompt and lets Page Up open the credits.
    bool unlocked;  // offset 0x18
};

// True when the current profile has an S in every Super Challenge event. This unlocks the icon choice.
int AreSpecialIconsUnlocked(void) { return IsChallengePathDone(1) != 0; }

// Ask whether to erase the named profile, starting on No. Hide the Continue and credits prompts
// while asking, restore whichever were visible and return whether the player chose Yes.
int ConfirmEraseBody(int unused) {
    int a = UIGroupIsVisible(kOptGroupContinue);
    int b = UIGroupIsVisible(kOptGroupCreditsPrompt);
    int r;
    if (a) {
        UIHideGroup(kOptGroupContinue);
    }
    if (b) {
        UIHideGroup(kOptGroupCreditsPrompt);
    }
    r = ShowYesNoDialogSimple(IdentGetSlotName(IdentGetCurrentSlot()),
                              GetLocalizedString("UIOptions:CONFIRM_ERASE_BODY"), 0);
    if (b) {
        UIShowGroup(kOptGroupCreditsPrompt);
    }
    if (a) {
        UIShowGroup(kOptGroupContinue);
    }
    return r;
}

// Unused: only RunOptionsScreen lists it, and nothing calls that. Saves the menu row in gOptionsMenuIndex.
void SaveOptionsMenuIndex(struct Window*) { gOptionsMenuIndex = UIGetMenuIndex(); }

// Unused: only RunOptionsScreen lists it, and nothing calls that. Restores the row saved in gOptionsMenuIndex.
void RestoreOptionsMenuIndex(void) { UISetMenuIndex(gOptionsMenuIndex); }

// Unused: this older menu would open separate pages for sound, display and controls.
// The main menu calls ShowOptionsMenu instead.
void RunOptionsScreen(void) {
    int done = 0;
    do {
        // Each pass builds the options menu items; the loop ends when the player backs out or erases save data.
        MenuItem items[] = {
            MenuItem(RestoreOptionsMenuIndex),
            MenuItem(SaveOptionsMenuIndex),
            MenuItem(kKeyEscape, kUIDialogBack),
            MenuItem("volume", UIMAP_BUTTON, 0, 0, 0),
            MenuItem("screen", UIMAP_BUTTON, 0, 8, 0),
            MenuItem("controller", UIMAP_BUTTON, 0, 3, 0),
            MenuItem("extras", UIMAP_BUTTON, 0, 10, 0),
            MenuItem("soundtracks", UIMAP_BUTTON, 0, 11, 0),
            MenuItem("credits", UIMAP_BUTTON, 0, 16, 0),
            MenuItem("aspectratio", UIMAP_BUTTON, 0, 4, 0),
            MenuItem("audioquality", UIMAP_BUTTON, 0, 5, 0),
            MenuItem("erasedata", ConfirmEraseBody, 6),
            MenuItem("units", UIMAP_BUTTON, 0, 12, 0),
            MenuItem("stats", UIMAP_BUTTON, 0, 13, 0),
            MenuItem(UiAnimeTick),
            sMenuEnd,
        };
        MenuDesc desc = {"options.lyt", 0, 0, 0, 0};
        desc.items = items;
        // Dispatch the selected submenu, exiting on cancel (-1/-2) or save erase (6).
        switch (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1)) {
        case 15:
            EditDefaultPlayerName(IdentGetCurrentSlot());
            break;
        case 0:
            ShowSoundOptions();
            break;
        case 4:
            LoadDisplayLayout();
            break;
        case 6:
            IdentClearSlot();
            done = 1;
            break;
        case 5:
            LoadAudioLayout();
            break;
        case 3:
            ShowControlsMenu(GetLastKeyChannel());
            break;
        case 8:
            ShowAdjustMenu();
            break;
        case 16:
            ShowOptionsCredits();
            break;
        case 9:
            ShowUnlockMenu();
            break;
        case 12:
            ShowUnitsMenu();
            break;
        case 11:
            ShowSoundtrackMenu();
            break;
        case 13:
            ShowStatsMenu();
            break;
        case -2:
        case -1:
            done = 1;
            break;
        case 1:
        case 2:
        case 7:
        case 10:
        case 14:
            break;
        default:
            GamePanic("bad options return");
            break;
        }
    } while (!done);
}

// Returns the yes/no dialog result only if the track setting changed and MP3 tracks exist. Otherwise returns 1.
int ConfirmTrackMusicChange(int) {
    if (sCur.track != sCur.trackOld && HasMp3Tracks()) {
        return ShowYesNoDialogSimple(GetLocalizedString("TrackMusic:CONFIRM_CHANGE_HEAD"),
                                     GetLocalizedString("TrackMusic:CONFIRM_CHANGE_BODY"), 0);
    }
    return 1;
}

// Applies effects and music volume. Sets the display type on aspect change and mixer mode on audio change.
// Force applies both even if unchanged. The display branch calls silent DebugPrint.
void ApplyOptionValues(const OptValues* settings, int force) {
    SetEffectsVolume(settings->sfx);
    SetMusicPlayerVolume(settings->music);
    if (force || settings->aspect != settings->aspectOld) {
        DebugPrint("WSM: %d", settings->aspect);
        SetDisplayType(settings->aspect);
    }
    if (force || settings->audio != settings->audioOld) {
        MixerSetSoundMode(settings->audio);
    }
}

// The poll of the options_uni.lyt dialog: applies sCur without force, stores aspect and audio as their Old values, and
// shows group 0x1E while gEraseButton is armed, else hides it. Returns 0.
int UpdateOptionsScreen(int* result) {
    ApplyOptionValues(&sCur, 0);
    sCur.aspectOld = sCur.aspect;
    sCur.audioOld = sCur.audio;
    if (gEraseButton->Armed()) {
        UIShowGroup(kOptGroupContinue);
    } else {
        UIHideGroup(kOptGroupContinue);
    }
    return 0;
}

static const MenuDesc gOptionsMenuDesc = {"options_uni.lyt", 0, UpdateOptionsScreen, 0, 0};

// Run the main menu's Options page. Back writes the settings and requests a save after any music
// confirmation. Erase clears the profile after confirmation and leaves the save to the caller.
void ShowOptionsMenu(void) {
    int run;
    // Load current display, audio, track-music, volume, and icon-set settings into choice widgets.
    sCur.aspectOld = sCur.aspect = GetDisplayType();
    VideoList aspect(&sCur.aspect, GetLocalizedString("Display:STANDARD"), GetLocalizedString("Display:WIDESCREEN"),
                     0);
    sCur.audioOld = sCur.audio = GetSoundMode();
    ChoiceList audio(&sCur.audio, GetLocalizedString("Audio:MONO"), GetLocalizedString("Audio:STEREO"),
                     GetLocalizedString("Audio:DOLBY_PRO_LOGIC_II"), 0);
    sCur.trackOld = sCur.track = GetTrackMusicMode();
    ChoiceListVar track(&sCur.track, GetLocalizedString("TrackMusic:DEFAULT_ALL"),
                        GetLocalizedString("TrackMusic:RANDOM_ALL"),
                        GetLocalizedString("TrackMusic:CUSTOMIZED"), 0);
    sCur.music = 1.0f;
    GetOrSetOptionFloat(4, "music_volume", &sCur.music);
    sCur.sfx = 1.0f;
    GetOrSetOptionFloat(4, "effects_volume", &sCur.sfx);
    EraseButton erase;
    gEraseButton = &erase;
    sCur.icon = 0;
    SyncOptionInt(IdentGetCurrentSlot() + 0xC, "icon_set", &sCur.icon);
    ChoiceList icons(&sCur.icon, GetLocalizedString("IconSet:NORMAL"),
                     GetLocalizedString("IconSet:SPECIAL1"), 0);
    SfxCaption sfx;
    MusicCaption music;
    TrackCaption trackCap(&track);
    IconCaption iconCap;
    CreditsPrompt credits;
    // Bind all option rows, sliders, erase button, and hotkeys to options_uni.lyt.
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &credits, 0, 0),
        MenuItem("cvideo", UIMAP_CONTROL, &aspect, 0, 0),
        SliderRow("music_volume", &sCur.music, 0.0f, 1.0f),
        MenuItem("mvcustom", UIMAP_CONTROL, &music, 0, 0),
        SliderRow("sfx_volume", &sCur.sfx, 0.0f, 1.0f),
        MenuItem("sfxcustom", UIMAP_CONTROL, &sfx, 0, 0),
        MenuItem("audio", 16, 0, (MenuArg)&track, 0),
        MenuItem("ascustom", UIMAP_CONTROL, &trackCap, 0, 0),
        MenuItem("iconset", 16, 0, (MenuArg)&icons, 0),
        MenuItem("iconcustom", UIMAP_CONTROL, &iconCap, 0, 0),
        MenuItem("cerase", UIMAP_CONTROL, &erase, 0, 0),
        MenuItem("decide", UIMAP_BUTTON, 0, -2, 0),
        MenuItem(kKeyEscape, -1, ConfirmTrackMusicChange),
        MenuItem(kKeyPageUp, 0x10, CreditsPrompt::CanOpen),
        sMenuEnd,
    };
    MenuDesc desc = gOptionsMenuDesc;
    desc.items = items;
    sSaved = sCur;
    run = 1;
    // Keep the menu open for adjustments, controls and credits. Exit on save or profile erase.
    while (run) {
        switch (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1)) {
        case -2:
        case -1:
            SetOptionFloatValue(4, "music_volume", sCur.music);
            SetOptionFloatValue(4, "effects_volume", sCur.sfx);
            SetOptionInt(IdentGetCurrentSlot() + 0xC, "icon_set", sCur.icon);
            if (HasMp3Tracks()) {
                SetTrackMusicMode(sCur.track);
            }
            if (IsMemCardPresent()) {
                MemCardSystemSave();
            }
            run = 0;
            gEraseButton = 0;
            break;
        case 6:
            UnloadAllSlotPaths();
            IdentClearSlot();
            LoadAllSlotPaths();
            run = 0;
            break;
        case 4:
            aspect.Next();
            break;
        case 5:
            audio.Next();
            break;
        case 3:
            MenuDoControlUnified();
            break;
        case 16:
            ShowCredits(0, 1, 0);
            break;
        }
    }
}
