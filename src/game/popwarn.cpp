// Title screen and main menu. The game requests menu music and waits for Button 2. The title has no timeout.
// The game checks the Wii Remote used to press 2. If a Nunchuk is attached, a warning asks the player to unplug
// it and hides Continue. After the Nunchuk is unplugged the warning closes in two seconds or sooner on pressing 2.
// After profile selection the main menu offers the game modes, Options and Records. Back returns to profiles.
// Excite Race and Challenge each have a difficulty menu.
// Unused: the kiosk demo would show three boot logos, then try to play a movie if its title timed out after
// 30 seconds. Its track picker has a 60-second timer, but the US game lacks the layout needed to open it.
// Unused: a separate screen would remind the player to wear the Wii Remote wrist strap.
// Talks to: mmain (caller), eve, unlocks, ident, profile, tutorial, gart, gtext.
#include "game/round.h"
#include "game/menumus.h"
#include "game/mem.h"
#include "game/dbgflag.h"
#include "game/simplearray.h"
#include "game/common.h"
#include "game/recscreen.h"
#include "game/popwarn.h"
#include "game/profile.h"
#include "game/mroll.h"
#include "game/gart.h"
#include "game/gtext.h"
#include "game/image.h"
#include "game/uidraw.h"
#include "game/credits.h"
#include "game/controls.h"
#include "game/eve.h"
#include "game/league.h"
#include "game/driver.h"
#include "game/ident.h"
#include "game/mcsys.h"
#include "game/musicplr.h"
#include "game/joy.h"
#include "game/sysupdate.h"
#include "game/kernel.h"
#include "game/movieinfo.h"
#include "game/widgetwin.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/menuwidget_inl.h"
#include "macros.h"
#include "game/logomover.h"
#include <string.h>
#include <math.h>
#include "game/keycode.h"
#include "game/rjoy.h"
#include "game/uiapi.h"
#include "game/tutorial.h"
#include "game/keybd.h"
#include "game/pathcareer.h"
#include "game/eventpath.h"
#include "game/carlayout.h"
#include "game/flagguard.h"
#include "game/gamedo.h"
#include "game/tutmenu.h"
#include "game/uioptions.h"
#include "game/unlocks.h"
#include "game/chalpath.h"

// Widget groups this file shows and hides, as the layouts number them.
enum PopWarnGroup {
    kStrapGroupArt = 1,           // "WiiStrap.img" of "WiiStrap.lyt" (hidden in widescreen)
    kStrapGroupWideArt = 2,       // "WiiStrap_ws.img" (hidden otherwise)
    kMainGroupDebugTrack = 0x14,  // the "DEBUG TRACK" item of "main_2.lyt"
    kWarnGroupContinue = 0x1E     // the "Generic:CONTINUE" prompt of "pop_warn.lyt"
};

struct gArtSet;


struct ModeEntry {
    // The menu item selected on the first visit and after the save slot changes.
    s32 a;            // offset 0x0
    const char* lyt;  // offset 0x4
    // SetUpMainMenu disables groups 1 to count - 1.
    s32 count;  // offset 0x8
};

void ShowBootLogoLayout(const char* lyt);
void DisplayThankYouScreen(void);


extern const ModeEntry gMainMenuModes[5];  // defined below

s32 gKioskMenuStartTime;
u8 gCareerModeActive;  // career mode active
f32 gMenuMusicBaseVolume;
u8 gMenuMusicVolumeSaved;


// Unused E3 kiosk path. Accepting a track would stop the game here before it looks up the track.
inline void KioskLoadLog(void) { GamePanic("MenuShowKioskLoadIntoGame!"); }

// A scrolling menu art widget that owns its image ("extruck.art").
class MenuArt : public UICustomControl {
public:
    // Requests extruck.art for the kiosk menu and gets the ugly_x.art fallback in the shipped game.
    MenuArt(void) { image = gArtGet("extruck.art"); }
    // Drops the kiosk menu's reference to the fallback art when the dialog returns.
    virtual ~MenuArt(void) { gArtForget(image); }
    // Would restart the logo scroll at zero. The shipped kiosk layout lacks the excite_truck control.
    virtual void Enter(void) { scroll = 0.0f; }
    // Advances the kiosk logo by 50 units per second until the scroll
    // offset exceeds 370, then by 200 while it stays above that mark.
    virtual void Update(void) {
        s32 rate;
        if (scroll > 370.0f) {
            rate = 200;
        } else {
            rate = 50;
        }
        f32 dt = GetUIFrameTime();
        scroll = scroll + (f32)rate * dt;
    }
    // Draws the scrolling image (extruck.art), wrapping the scroll offset at the box width.
    virtual void Draw(void) {
        f32 sx, sy;
        CalculateScreenPosition(&sx, &sy, x, y);
        f32 fw = w;
        f32 fh = h;
        if (scroll > fw) {
            scroll -= fw;
        }
        int wide = scroll > 370.0f;
        DrawArtPictureAtPosition(image, wide, sx + scroll, (sy - fh) + GetArtHeight(image, wide), 0.0f);
    }

    gArtSet* image;  // offset 0x18
    // Pixels scrolled; past 370 it draws picture 1 and moves 4 times as fast.
    f32 scroll; // offset 0x1C
};

// Waits on a controller channel (or card) while a warning is shown, then counts down before closing.
class PadWait : public UICustomControl {
public:
    // Saves the last key's controller channel so the warning can wait for its Nunchuk to be unplugged.
    PadWait(s32 channel) { chan = channel; }
    // The temporary Nunchuk warning control needs no special cleanup when its dialog closes.
    virtual ~PadWait(void) {}
    // Samples the Nunchuk and sets a two-second timer. Countdown starts after removal and Enter can end it early.
    virtual void Enter(void) {
        timer = 2.0f;
        nunchukAttached = HasNunchuk(chan);
    }
    // Polls HasNunchuk for UICustom during DisplayControllerTypeWarning:
    // resets a 2 s timer while attached, else counts down and closes the popup.
    virtual void Update(void) {
        nunchukAttached = HasNunchuk(chan);
        if (nunchukAttached) {
            timer = 2.0f;
            UIHideGroup(kWarnGroupContinue);
        } else {
            timer -= GetUIFrameTime();
            UIShowGroup(kWarnGroupContinue);
        }
        if (timer < FLT_EPSILON) {
            Finish(0);
        }
    }
    // Only Enter with nunchukAttached clear calls Finish(0) and returns one. Other keys return zero.
    virtual int Key(int key) {
        if (!nunchukAttached && key == kKeyEnter) {
            Finish(0);
            return 1;
        }
        return 0;
    }

    s32 chan;  // offset 0x18
    u8 nunchukAttached; // offset 0x1C
    // Seconds left, counting down while no Nunchuk is attached.
    f32 timer; // offset 0x20
};

// "Wrong controller type" warning, repeated while the bad controller stays connected.
int DisplayControllerTypeWarning(int) {
    int chan = GetLastKeyChannel();
    if (chan >= 0 && chan < 4) {
        UIHideGroup(kUIGroupBehindPopup);
        while (HasNunchuk(chan)) {
            PadWait w(chan);
            MenuItem items[] = {
                MenuItem(0, UIMAP_CONTROL, &w, 0, 0),
                CaptionItem("title", GetLocalizedString("WARN:CAUTION_TITLE"), 0),
                CaptionItem("message", GetLocalizedString("WARN:BAD_CONTROLLER_TYPE_MSG"), 0),
                sMenuEnd,
            };
            MenuDesc desc = {"pop_warn.lyt", 0, 0, 0, 0};
            desc.items = items;
            UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
        }
        UIShowGroup(kUIGroupBehindPopup);
    }
    return 1;
}


char gKioskVersionText[0x40];  // version text buffer


// A read-only menu value: shows the string-table name of the int it points at; Prev/Next do nothing.
class ValueLabel : public MenuWidget {
public:
    // Keeps a pointer to the global warning object's index for a label that no menu binds.
    ValueLabel(int* value) { this->value = value; }
    // The global label has no cleanup of its own and leaves the enclosing object's index alone.
    virtual ~ValueLabel(void) {}
    // Would return the controller layout name at the stored index. No menu uses this label.
    virtual const char* Current(void) { return GetControllerConfigName(*value); }
    // The unbound controller label would leave the index unchanged on a previous choice request.
    virtual void Prev(void) {}
    // The unbound controller label would ignore a request to advance to the next configuration.
    virtual void Next(void) {}

    int* value;  // offset 0x10
};

// A static 0x28-byte record: an int and a ValueLabel showing it. Only the label is constructed (by __sinit); the
// rest stays zero.
struct PopWarnValue {
    // Connects the global warning label to its own index, although no menu binds the label.
    PopWarnValue(void) : label(&index) {}

    int index;         // offset 0x0
    u8 unk4[0x10];     // offset 0x4
    ValueLabel label;  // offset 0x14
};

PopWarnValue gPopWarnValue;

int BlinkKioskGroup(int*);

// Records gKioskMenuStartTime and shows "kiosk.lyt" with the "excite_truck" MenuArt, a "version" caption of the emptied
// gKioskVersionText, Enter running DisplayControllerTypeWarning and BlinkKioskGroup as the poll. Returns 1.
int RunKioskMenu(void) {
    gKioskMenuStartTime = GetMilliseconds();
    MenuArt logo;
    gKioskVersionText[0] = 0;

    const char* logoName = "excite_truck";
    MenuItem items[] = {
        MenuItem(logoName, UIMAP_CONTROL, &logo, 0, 0),
        CaptionItem("version", gKioskVersionText, sizeof(gKioskVersionText)),
        MenuItem(kKeyEnter, -2, DisplayControllerTypeWarning),
        sMenuEnd,
    };
    MenuDesc desc = {"kiosk.lyt", 0, BlinkKioskGroup, 0, 0};
    desc.items = items;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);

    return 1;
}


// The unused E3 menu fades would scale the saved music volume and write the result to the music player.
void SetMenuMusicScale(f32 scale) { SetMusicPlayerVolume(scale * gMenuMusicBaseVolume); }


// Timed menu widget: closes the menu after dur ms.
namespace {
class MenuTimer : public UICustomControl {
public:
    // Starts the timer at the current millisecond count with the given duration and mode, fade zero and kind one.
    MenuTimer(s32 ms, s32 timer_mode) {
        dur = ms;
        mode = timer_mode;
        fade = 0;
        start = GetMilliseconds();
        kind = 1;
    }
    // The unused timed dialogs would destroy their local timers without special cleanup.
    virtual ~MenuTimer(void) {}
    // Black overlay fading out over the first and in over the last 500 ms.
    virtual void Draw(void) {
        int t = GetMilliseconds() - start;
        f32 a = 0.0f;
        if (t < 500) {
            a = MaxF(0.0f, 1.0f - (f32)t / 500.0f);
        }
        if (dur != 0 || kind != 1) {
            if (t > dur - 500) {
                f32 b = 1.0f - (f32)(dur - t) / 500.0f;
                a = MaxF(a, b);
            }
        }
        int c = Round(255.0f * a);
        c = MAX(c, 0);
        c = MIN(c, 255);
        FillScreen((c << 24) | 0xFFFFFF);
    }
    // MenuTimer leaves an untimed dialog open until a choice starts the countdown.
    // A matching fade bit fades playing music over the last 400 ms. Expiry finishes the dialog.
    virtual void Update(void) {
        if (dur == 0 && kind == 1) {
            return;
        }
        int now = GetMilliseconds();
        if ((fade & kind) && IsMusicTrackPlaying()) {
            int t = now - start;
            if (t > dur - 400) {
                f32 f = (f32)(dur - t) / 400.0f;
                f = Clamp(f, 0.0f, 1.0f);
                SetMenuMusicScale(f);
            }
        }
        if (now > start + dur) {
            // The demo's ending type says what the dialog returns when the time is up.
            switch (kind) {
            case 1:
                Finish(kUIDialogTimedOut);
                break;
            case 4:
                Finish(kUIDialogBack);
                break;
            case 2:
                Finish(kUIDialogOk);
                break;
            default:
                GamePanic("mdemo: unhandled ending type %d", kind);
                break;
            }
            if ((fade & kind) && IsMusicTrackPlaying()) {
                StopMusicTrack();
                SetMenuMusicScale(1.0f);
            }
        }
    }
    // After 750 ms, an enabled Enter or Escape starts a waiting dialog's 500 ms screen fade.
    // A timed dialog ignores the key if fewer than 500 ms remain.
    virtual int Key(int key) {
        s32 now = GetMilliseconds();
        if (now < start + 750) {
            return 0;
        }
        if (dur && now - start > dur - 500) {
            return 0;
        }
        if (kind != 1) {
            return 0;
        }
        switch (key) {
        case kKeyEscape:
            if (mode & 2) {
                kind = 4;
                break;
            }
            return 0;
        case kKeyEnter:
            if (mode & 1) {
                kind = 2;
                break;
            }
            return 0;
        default:
            return 0;
        }
        start = now - dur + 500;
        return 1;
    }

    s32 kind;   // offset 0x18: how it ends (1 = timeout)
    // GetMilliseconds at the start; Key moves it back so that 500 ms remain.
    s32 start;  // offset 0x1C
    // Milliseconds to run; 0 with kind 1 waits for a key.
    s32 dur;    // offset 0x20
    // Which keys end it: 1 Enter (kind 2), 2 Escape (kind 4).
    s32 mode;   // offset 0x24
    s32 fade;   // offset 0x28: kinds that also fade the screen
};
}

// The wrist strap notice: leaves by itself after 15 s, or on any key after 1.5 s.
class StrapScreen : public UICustomControl {
public:
    // The unused wrist strap dialog's local control has an empty destructor.
    virtual ~StrapScreen(void) {}
    // The wrist strap notice starts its timer and hides the 4:3 art in
    // widescreen mode or the wide art in 4:3 mode.
    virtual void Enter(void) {
        left = 0;
        start = GetMilliseconds();
        if (IsWidescreen()) {
            UIHideGroup(kStrapGroupArt);
        } else {
            UIHideGroup(kStrapGroupWideArt);
        }
    }
    // Unused strap screen. With left clear, sets the window result to -2 after 15 seconds.
    virtual void Update(void) {
        if (!left && GetMilliseconds() - start >= 15000) {
            SetWidgetWindowResult(-2);
        }
    }
    // Sets the window result to -2 if left is clear and at least 1500 ms have elapsed since entry. Always returns 1.
    virtual int Key(int key) {
        if (!left && GetMilliseconds() - start >= 1500) {
            SetWidgetWindowResult(-2);
        }
        return 1;
    }

    // Unused: ShowWiiStrap is never called. left is only ever 0.
    s32 start;  // offset 0x18
    u8 left;    // offset 0x1C
};


// Shows one boot logo layout for 2.5 s.
void ShowBootLogoLayout(const char* lyt) {
    MenuTimer t(2500, 1);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &t, 0, 0),
        sMenuEnd,
    };
    MenuDesc desc = {lyt, 0, 0, 0, 0};
    desc.items = items;
    SkipWindowCloseSound();
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}


// Never called (stripped from the game); kept because the game has their strings.
void ShowLegal(void) { ShowBootLogoLayout("dd_legal.lyt"); }

// Unused wrapper for showing the demo controls layout with a 2.5-second timer.
void ShowDemoControls(void) { ShowBootLogoLayout("democtl.lyt"); }

// The unused E3 attract loop would start its timed logo sequence with the Nintendo layout.
void ShowNintendoLogo(void) { ShowBootLogoLayout("LogoNint.lyt"); }

// The unused E3 attract loop would show the Monster logo between the Nintendo and Dolby layouts.
void ShowMonsterLogo(void) { ShowBootLogoLayout("LogoMnst.lyt"); }

// The unused E3 attract loop would show the timed Dolby logo just before its kiosk menu.
void ShowDolbyLogo(void) { ShowBootLogoLayout("LogoDlby.lyt"); }

// Sets the colour the next DrawText call uses.
static inline void SetTextColor(GTextStyle* s, u32 c) { s->color = c; }

// Never called: the wrist strap notice. Only its screen's table and destructor are in the game.
void ShowWiiStrap(void) {
    StrapScreen s;
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &s, 0, 0),
        sMenuEnd,
    };
    MenuDesc desc;
    desc.layout = "WiiStrap.lyt";
    desc.items = items;
    desc.poll = 0;
    desc.foreLayout = 0;
    desc.backLayout = 0;
    SkipWindowCloseSound();
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}



// The E3 track picker: cup tiles, track images and their names.
class CupSelect : public UICustomControl {
public:
    // HandleE3TrackSelection builds the E3 track picker here, loading its
    // tile art, track strip and centered 0.7-scale font for two entries.
    CupSelect(int selection) {
        tileSel = gArtGet("tile_cup_s.art");
        tile = gArtGet("tile_cup.art");
        tracks = gxGetImage("e3_trks.img");
        text = new ("font") GTextStyle("uifnt_o.gtx");
        text->scale = 0.7f;
        text->align = (text->align & ~7) | 4;
        text->align = (text->align & ~0x58) | 0x10;
        count = 2;
        sel = selection;
        pos = sel;
    }
    // Forgets both tile art sets, releases the tracks image and deletes the text style.
    virtual ~CupSelect(void) {
        gArtForget(tileSel);
        gArtForget(tile);
        ReleaseImage(tracks);
        delete text;
    }
    // Two cup tiles side by side, the selected one lit; the row slides toward the selection.
    virtual void Draw(void) {
        for (int i = 0; i < count; i++) {
            f32 off = 300.0f * (i - pos) - 100.0f;
            bool cur = i == sel;
            gArtSet* art = cur ? tileSel : tile;
            DrawArtPictureAtPosition(art, 0, 200.0f + off - GetPictureWidth(art, 0), 100.0f, 0.0f);
            DrawArtPictureRect(tracks, 30.0f + off, 70.0f, 0.0f, 140.0f, 140.0f, i, cur ? 0xFFFFFF00 : 0xC0202020);
            SetTextColor(text, cur ? 0xFFFFFF00 : 0xC0202020);
            DrawTextFormatted(text, 100.0f + off - 20.0f, -86.0f, i == 0 ? "FIJI" : "MEXICO");
        }
        pos = Lerp(pos, sel, 0.05f);
    }
    // UICustom sends the E3 cup selector left and right presses. Trying to move
    // past either end plays the error sound and leaves the selection alone.
    virtual int Key(int key) {
        switch (key) {
        case kKeyLeft:
            if (sel > 0) {
                PlayUISound(kUISoundPress);
                sel--;
            } else {
                PlayUISound(kUISoundError);
            }
            break;
        case kKeyRight:
            if (sel + 1 < count) {
                PlayUISound(kUISoundPress);
                sel++;
            } else {
                PlayUISound(kUISoundError);
            }
            break;
        }
        return 0;
    }

    // Unused (E3 demo, never switched on): tile_cup_s.art for the chosen tile, tile_cup.art otherwise.
    gArtSet* tileSel;     // offset 0x18
    gArtSet* tile;        // offset 0x1C
    // e3_trks.img: picture 0 goes with "FIJI", 1 with "MEXICO".
    gArtSet* tracks;      // offset 0x20
    s32 count;       // offset 0x24
    s32 sel;         // offset 0x28
    f32 pos;         // offset 0x2C: eases toward sel
    GTextStyle* text;   // offset 0x30
};

// E3 demo track select; returns the chosen track or -1.
int HandleE3TrackSelection(void) {
    int r;
    ReplaceWithSingleMovie();
    MenuTimer t(60000, 3);
    t.fade = 3;
    CupSelect w(0);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &t, 0, 0),
        MenuItem(0, UIMAP_CONTROL, &w, 0, 0),
        sMenuEnd,
    };
    MenuDesc desc = {"e3_track.lyt", 0, 0, 0, 0};
    desc.items = items;
    int ret = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (ret == kUIDialogOk) {
        r = w.sel;
    } else if (ret == kUIDialogTimedOut) {
        DisplayThankYouScreen();
        r = -1;
    } else {
        r = -1;
    }
    PopSingleMovie();
    return r;
}


// Ramps menu music volume from 1 to 0 over 50 busy-waited 16 ms steps,
// stops the track and restores the scale to 1.
void FadeOutMenuMusic(void) {
    for (int i = 0; i < 50; i++) {
        SetMenuMusicScale(1.0f - i / 49.0f);
        KeepSystemAlive();
        BusyWaitMilliseconds(16);
    }
    StopMusicTrack();
    SetMenuMusicScale(1.0f);
}


int ShowKioskMenuScreen(void);

// Kiosk attract loop: logos, idle menu (or the attract movie), then the E3 track picker; loads the
// chosen demo track with its song.
void HandleKioskAttractLoop(void) {
    if (!gMenuMusicVolumeSaved) {
        gMenuMusicBaseVolume = GetMenuMusicVolume();
        gMenuMusicVolumeSaved = 1;
    }
    gCareerModeActive = 1;
    SetControllerConfig(0);
    UpdateMenuJoyPads();
    ClearKeyQueue();
    ResetAllControls();
    int skip = 0;
    for (;;) {
        if (skip) {
            skip = 0;
        } else {
            ShowNintendoLogo();
            ShowMonsterLogo();
            ShowDolbyLogo();
        }
        if (ShowKioskMenuScreen() == kUIDialogTimedOut) {
            if (!PlayMovieFile("attract.avi")) {
                skip = 1;
            }
            if (!skip) {
                FadeOutMenuMusic();
            }
            continue;
        }
        skip = HandleE3TrackSelection();
        if (skip >= 0) {
            break;
        }
        skip = 1;
    }
    KioskLoadLog();
    int track = -1;
    int song = -1;
    for (int i = 0; i < GetNumTracks(); i++) {
        if (skip == GetTrack(i)->node->GetInt("demo_idx", -1)) {
            track = i;
            song = GetTrack(i)->node->GetInt("song_id", -1);
            break;
        }
    }
    PlayMenuSong(song);
    StopMusicTrack();
    GameDoEve(track, 0);
    DisplayThankYouScreen();
    PlayMenuSong(-1);
    gCareerModeActive = 0;
}

// Never called: the controller-setup screen for the attached controller type.
void ShowWiiConfig(int type) {
    const char* lyt;
    switch (type) {
    case 2:
        lyt = "wiiconf_c.lyt";
        break;
    case 1:
        lyt = "wiiconf_b.lyt";
        break;
    default:
        lyt = "wiiconf_a.lyt";
        break;
    }
    ShowBootLogoLayout(lyt);
}

// Returns zero so polling alone does not close the car, cup or event selection dialog.
int PollFrontEndSelectionMenu(int* item) { return 0; }

class LocString;



int ShowMainMenu(void);
int ShowCareerDifficultyMenu(void);
int ShowChallengeDifficultyMenu(void);

// Demo main menu loop: dispatches the demo menu's choices until the title screen is left.
void MenuDoDemo(void) {
    gCareerModeActive = 1;
    PlayMusicTrack();
    ReplaceWithSingleMovie();
    while (RunKioskMenu()) {
        while (RunDemoProfileMenu()) {
            ClearUnlockAll();
            int stay = 1;
            do {
                SetInputChannel(0);
                // Route the main menu choice to a profile, race mode or other screen.
                switch (ShowMainMenu()) {
                case 1:
                    // Unused: no layout has a "new_game" button, so ShowMainMenu never returns 1.
                    InitializeProfileSlot();
                    break;
                case 2:
                    // Unused: main_2.lyt has no "load" button (only profile.lyt and profile_pop.lyt have one, and
                    // nothing loads them), so ShowMainMenu never returns 2.
                    SelectAndLoadProfile();
                    break;
                case 3:
                    RunCareer(0);
                    break;
                case 4:
                    RunCareer(1);
                    break;
                case 5:
                    RunCareer(2);
                    break;
                case 6:
                    MenuDoChallengeMode(0);
                    break;
                case 7:
                    MenuDoChallengeMode(1);
                    break;
                case 8: {
                    // Two-player races need both of the first two controllers connected.
                    FlagGuard guard;
                    StartHeadToHeadMode();
                    if (!AreFirstTwoControllersConnected()) {
                        static LocString sTitle("UIMain:VERSUS_MISSING_CONTROLLER_TITLE");
                        static LocString sText("UIMain:VERSUS_MISSING_CONTROLLER_TEXT");
                        sTitle.Update();
                        sText.Update();
                        ShowOkDialog(sTitle.text, sText.text);
                    }
                    break;
                }
                case 9:
                    ShowOptionsMenu();
                    if (IdentIsSlotEmpty(IdentGetCurrentSlot())) {
                        MemCardSystemSave();
                        stay = 0;
                    }
                    break;
                case 10:
                    // Unused: no layout has a "save" button, so ShowMainMenu never returns 10.
                    MemCardSystemSave();
                    break;
                case 11: {
                    // Unused: only main_2.lyt's DEBUG TRACK button ("action", group 20) returns 11, and
                    // SetUpMainMenu hides it. Quick single-player race using the active profile slot and last
                    // controller.
                    FlagGuard guard;
                    SetPlayerName(IdentGetDefaultName(0), 0);
                    LeagueSetPlayerCount(1);
                    int slot = IdentGetCurrentSlot();
                    SetPlayerController(GetLastKeyChannel(), slot);
                    SetInputChannel(GetLastKeyChannel());
                    RunPlayerRace();
                    break;
                }
                case 12:
                    HandleTutorialMenu();
                    break;
                case 16:
                    HandleRecordsMenu();
                    break;
                case 13:
                    UnlockAll();
                    break;
                case 14:
                    CompleteAllTutorials();
                    AddSneakerScores();
                    break;
                case 17:
                    ShowCredits(1, 1, 1);
                    break;
                case 15:
                    break;
                case -1:
                    stay = 0;
                    break;
                default:
                    GamePanic("MenuDoDemo: bad return value %s from demo menu!");
                    break;
                }
            } while (stay);
        }
    }
    gCareerModeActive = 0;
}

s32 gMainMenuMode;
u8 gInCareerDifficultyMenu;
u8 gInChallengeDifficultyMenu;
s32 gThankYouStartTime;
LogoMover* gThankYouLogo;

// Never called: other demo menu entries.
void ShowUnavailable(void) { ShowOkDialog("Unavailable", "This option is not available in this demo."); }

// Shows "techdemo.lyt" with two buttons, "invalid1" and "invalid2", and returns the dialog result.
int ShowTechDemo(void) {
    MenuDesc desc;
    desc.layout = "techdemo.lyt";
    MenuItem items[] = {
        MenuItem("invalid1", UIMAP_BUTTON, 0, 1, 0),
        MenuItem("invalid2", UIMAP_BUTTON, 0, 2, 0),
        sMenuEnd,
    };
    desc.items = items;
    desc.poll = 0;
    desc.foreLayout = 0;
    desc.backLayout = 0;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Unused request for a timed home.lyt dialog. That layout is absent from the shipped resources.
void ShowHome(void) { ShowBootLogoLayout("home.lyt"); }

// The unused multiplayer menu would ask for more controllers if the first two are not both connected.
void ShowNeedControllers(void) { ShowOkDialog("", "Please plug in more controllers for Multi-Player"); }

// Needs two controllers: if AreFirstTwoControllersConnected() fails it shows the "Please plug in more controllers for
// Multi-Player" dialog and returns -1; otherwise shows "main_2.lyt" with one "multi" button and returns the result.
int ShowMultiMenu(void) {
    if (!AreFirstTwoControllersConnected()) {
        ShowNeedControllers();
        return -1;
    }
    MenuItem items[] = {
        MenuItem("multi", UIMAP_BUTTON, 0, 8, 0),
        sMenuEnd,
    };
    MenuDesc desc;
    desc.layout = "main_2.lyt";
    desc.items = items;
    desc.poll = 0;
    desc.foreLayout = 0;
    desc.backLayout = 0;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// The main menu for each unlock tier (gMainMenuMode 0..3, set by ShowMainMenu): the menu index to start on, the
// layout, and count (SetUpMainMenu disables groups 1 to count - 1).
const ModeEntry gMainMenuModes[5] = {
    {3, "main_2.lyt", 4},
    {0, "main_2.lyt", 1},
    {0, "main_2.lyt", 1},
    {0, "main_2.lyt", 1},
    {0, 0, 0},
};

// Reports the flag set across the front end. IdentGetSlotName calls this but ignores the result.
int IsCareerModeActive(void) { return gCareerModeActive; }

// The "kiosk.lyt" on the disc has no group 1: its "Splash:PRESS_2_TO_START" line is in group 0x1F.
int BlinkKioskGroup(int*) {
    if (GetMilliseconds() % 1500 > 500) {
        UIShowGroup(1);
    } else {
        UIHideGroup(1);
    }
    return 0;
}

s32 gChallengeMenuMode = 4;
s32 gMainMenuIndex = -1;
s32 gCareerDifficultyIndex = -1;
s32 gChallengeDifficultyIndex = -1;
// Restores the saved menu index if valid, disables groups 1 through count minus one
// for the current mode and hides the debug track group.
void SetUpMainMenu(void) {
    UISetMenuIndex(gMainMenuIndex);
    for (int i = 1; i < gMainMenuModes[gMainMenuMode].count; i++) {
        UIDisableGroup(i);
    }
    UIHideGroup(kMainGroupDebugTrack);
}

// Enables group 4 if the first two controllers are connected and gMainMenuMode is positive. Otherwise disables it.
int UpdateMultiplayerOption(int*) {
    int ok = AreFirstTwoControllersConnected() && gMainMenuMode > 0;
    (ok ? UIEnableGroup : UIDisableGroup)(4);
    return 0;
}

// Saves the main menu's selected row on close for reuse when the same profile returns.
void SaveMainMenuIndex(struct Window*) { gMainMenuIndex = UIGetMenuIndex(); }

// When the career difficulty menu opens: selects gCareerDifficultyIndex, first reset (1 in gMainMenuMode 2, 2 in mode
// 3, else 0) when the mode has changed; mode 1 disables group 2 and hides 3, mode 2 disables group 3 once
// IsCareerPathPassed(1) (else hides it), and groups 11-13 hide for the career paths not done.
void SetupCareerDifficultyMenu(void) {
    static s32 sLastMode = 6;
    if (sLastMode != gMainMenuMode) {
        sLastMode = gMainMenuMode;
        switch (gMainMenuMode) {
        case 2:
            gCareerDifficultyIndex = 1;
            break;
        case 3:
            gCareerDifficultyIndex = 2;
            break;
        default:
            gCareerDifficultyIndex = 0;
            break;
        }
    }
    // In "excite_diff.lyt" groups 1 to 3 are the items "career_0" to "career_2" and groups 11 to 13 their stars
    // ("#star_0"...).
    UISetMenuIndex(gCareerDifficultyIndex);
    switch (gMainMenuMode) {
    case 1:
        UIDisableGroup(2);
        UIHideGroup(3);
        break;
    case 2:
        if (IsCareerPathPassed(1)) {
            UIDisableGroup(3);
        } else {
            UIHideGroup(3);
        }
        break;
    }
    for (int i = 0; i < 3; i++) {
        if (!IsCareerPathDone(i)) {
            UIHideGroup(i + 11);
        }
    }
}

// Remembers the selected career difficulty row when the dialog closes, even on Back.
void StoreCareerDifficultyChoice(struct Window*) { gCareerDifficultyIndex = UIGetMenuIndex(); }

// Career difficulty menu.
int ShowCareerDifficultyMenu(void) {
    MenuItem items[] = {
        MenuItem(SetupCareerDifficultyMenu),
        MenuItem(StoreCareerDifficultyChoice),
        MenuItem("career_0", UIMAP_BUTTON, 0, 3, 0),
        MenuItem("career_1", UIMAP_BUTTON, 0, 4, 0),
        MenuItem("career_2", UIMAP_BUTTON, 0, 5, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"excite_diff.lyt", 0, 0, 0, 0};
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// When the challenge difficulty menu opens: selects gChallengeDifficultyIndex, first reset (1 in mode 5, else 0)
// when gChallengeMenuMode has changed; mode 4 disables group 2, and groups 11-12 hide for the challenge paths not done.
void SetupChallengeDifficultyMenu(void) {
    static s32 sLastMode = 4;
    if (sLastMode != gChallengeMenuMode) {
        sLastMode = gChallengeMenuMode;
        switch (gChallengeMenuMode) {
        case 5:
            gChallengeDifficultyIndex = 1;
            break;
        default:
            gChallengeDifficultyIndex = 0;
            break;
        }
    }
    // In "chaldiff.lyt" groups 1 and 2 are the items "challenge_0" and "challenge_1" and groups 11 and 12 their stars.
    UISetMenuIndex(gChallengeDifficultyIndex);
    switch (sLastMode) {
    case 4:
        UIDisableGroup(2);
        break;
    }
    for (int i = 0; i < 2; i++) {
        if (!IsChallengePathDone(i)) {
            UIHideGroup(i + 11);
        }
    }
}

// Saves the challenge menu row on close so the next visit in the same mode restores the selection.
void SaveChallengeDifficulty(struct Window*) { gChallengeDifficultyIndex = UIGetMenuIndex(); }

s32 gMainMenuLastSlot = -1;

// Challenge difficulty menu.
int ShowChallengeDifficultyMenu(void) {
    MenuItem items[] = {
        MenuItem(SetupChallengeDifficultyMenu),
        MenuItem(SaveChallengeDifficulty),
        MenuItem("challenge_0", UIMAP_BUTTON, 0, 6, 0),
        MenuItem("challenge_1", UIMAP_BUTTON, 0, 7, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"chaldiff.lyt", 0, 0, 0, 0};
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// The demo menu's mode buttons list: up to 10 {menu group id, show} entries.
class ModeList : public UICustomControl {
public:
    struct Entry {
        // A menu group: Enter shows it if on is set and hides it if not.
        s32 id;  // offset 0x0
        u8 on;   // offset 0x4
    };
    // The main menu's list of group visibility settings uses inline storage and needs no special cleanup.
    virtual ~ModeList(void) {}
    // Shows or hides each listed menu group according to its saved flag
    // when the custom control opens.
    virtual void Enter(void) {
        for (int i = 0; i < list.count; i++) {
            Entry* e = &list[i];
            if (e->on) {
                UIShowGroup(e->id);
            } else {
                UIHideGroup(e->id);
            }
        }
    }
    // Appends a group ID and its show or hide flag to the menu list.
    void Add(s32 id, u8 on) {
        Entry* e = list.Add();
        e->id = id;
        e->on = on;
    }
    FixedSimpleArray<Entry, 10> list;  // offset 0x18
};

// After profile selection, checks which modes are open and runs the main menu. Excite Race and Challenge
// open difficulty menus, and Back from either returns to the main menu. Returns the choice or Back.
// Once a difficulty has been chosen, that difficulty menu opens first the next time, before the main menu.
int ShowMainMenu(void) {
    // Determine unlocked career and challenge menu tiers and build the list of active mode badges.
    gMainMenuMode = 0;
    int n = CountMandatoryChallenges();
    bool ok = GetTutorialLevel() > n;
    if (ok) {
        gMainMenuMode = 1;
        if (IsCareerDone(0)) {
            gMainMenuMode = 2;
            if (IsCareerDone(1)) {
                gMainMenuMode = 3;
            }
        }
    }
    gChallengeMenuMode = 4;
    if (IsChallengePathDone(0)) {
        gChallengeMenuMode = 5;
    }
    if (IsUnlockAll()) {
        gMainMenuMode = 3;
        gChallengeMenuMode = 5;
    }
    const ModeEntry* mode = &gMainMenuModes[gMainMenuMode];
    ModeList list;
    int x = IsCareerDone(2);
    list.Add(11, !x && gMainMenuMode >= 2);
    list.Add(12, !x && gMainMenuMode >= 3);
    list.Add(13, x);
    int y = IsChallengePathDone(1);
    list.Add(14, !y && gChallengeMenuMode >= 5);
    list.Add(15, y);
    list.Add(16, 0);
    int slot = IdentGetCurrentSlot();
    if (gMainMenuLastSlot < 0 || gMainMenuLastSlot != slot) {
        gMainMenuIndex = mode->a;
    }
    gMainMenuLastSlot = slot;
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &list, 0, 0),
        MenuItem(SetUpMainMenu),
        MenuItem(SaveMainMenuIndex),
        MenuItem(kKeyEscape, kUIDialogBack),
        // main_2.lyt has no new_game, load or save button, so results 1, 2 and 10 never come.
        MenuItem("new_game", UIMAP_BUTTON, 0, 1, 0),
        MenuItem("load", UIMAP_BUTTON, 0, 2, 0),
        MenuItem("career_0", UIMAP_BUTTON, 0, 3, 0),
        MenuItem("challenge", UIMAP_BUTTON, 0, 6, 0),
        MenuItem("multi", UIMAP_BUTTON, 0, 8, 0),
        MenuItem("tutorial", UIMAP_BUTTON, 0, 12, 0),
        MenuItem("options", UIMAP_BUTTON, 0, 9, 0),
        MenuItem("save", UIMAP_BUTTON, 0, 10, 0),
        MenuItem("action", UIMAP_BUTTON, 0, 11, 0),
        MenuItem("records", UIMAP_BUTTON, 0, 16, 0),
        sMenuEnd,
    };
    // Run the main menu dialog and chain into career or challenge difficulty pickers when selected.
    for (;;) {
        int r;
        if (gInCareerDifficultyMenu) {
            r = 3;
        } else if (gInChallengeDifficultyMenu) {
            r = 6;
        } else {
            MenuDesc desc = {0, 0, UpdateMultiplayerOption, 0, 0};
            desc.layout = mode->lyt;
            desc.items = items;
            r = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
        }
        if (r == 3) {
            int d = ShowCareerDifficultyMenu();
            if (d != -1) {
                gInCareerDifficultyMenu = 1;
                return d;
            }
            gInCareerDifficultyMenu = 0;
        } else if (r == 6) {
            int d = ShowChallengeDifficultyMenu();
            if (d != -1) {
                gInChallengeDifficultyMenu = 1;
                return d;
            }
            gInChallengeDifficultyMenu = 0;
        } else {
            return r;
        }
    }
}

// y of the drift curve at x, scaled by the remaining ease u.
static inline f32 BobCurve(f32 x, f32 y, f32 u) {
    V2 pts[9] = {
        {-200.0f, -66.0f}, {-170.0f, -46.0f}, {-26.0f, -57.0f}, {27.0f, -32.0f}, {67.0f, -35.0f},
        {96.0f, -30.0f},   {116.0f, -20.0f},  {158.0f, -18.0f}, {200.0f, -6.0f},
    };
    int i;
    for (i = 1; i < 8; i++) {
        if (x < pts[i].x) {
            break;
        }
    }
    return y + u * LerpRange(pts[i - 1].x, pts[i].x, pts[i - 1].y, pts[i].y, x);
}

// Attract-mode cursor drift: x eases in with a sway 1.5 s after gThankYouStartTime; y follows a fixed curve over x.
void CalculateAttractModeCursorDrift(f32 x, f32 y, f32* outX, f32* outY) {
    int ms = GetMilliseconds() - gThankYouStartTime - 1500;
    f32 t = Clamp(ms / 1000.0f, 0.0f, 1.0f);
    f32 u = 1.0f - t;
    f32 sway = (f32)sin(956.0f * u);
    *outX = x + 3.0f * sway;
    *outY = BobCurve(x, y, u);
}


// Initial horizontal displacement of the thank-you logo.
s32 gThankYouSlideOffset = 0x352;
f32 gThankYouLogoTime = 0.7f;


// On the unused E3 thank-you screen, jumps the logo to the right and slides it back if present.
void RestartThankYouLogo(void) {
    if (gThankYouLogo) {
        s32 x = gThankYouLogo->GetX();
        s32 y = gThankYouLogo->GetY();
        gThankYouLogo->JumpTo(gThankYouSlideOffset + x, y);
        gThankYouLogo->MoveTo(x, y);
    }
}

void CalculateAttractModeCursorDrift(f32 x, f32 y, f32* outX, f32* outY);

// "Thank you" screen at the end of the demo: the logo drifts in, closes after 5 s.
void DisplayThankYouScreen(void) {
    MenuTimer t(5000, 0);
    LogoMover logo(gThankYouLogoTime);
    MenuItem items[] = {
        MenuItem(RestartThankYouLogo),
        MenuItem("logo_mover", UIMAP_CONTROL, &logo, 0, 0),
        MenuItem(0, UIMAP_CONTROL, &t, 0, 0),
        sMenuEnd,
    };
    gThankYouStartTime = GetMilliseconds();
    gThankYouLogo = &logo;
    MenuDesc desc = {"thankyou.lyt", 0, 0, 0, 0};
    desc.items = items;
    SetTextTransform(CalculateAttractModeCursorDrift);
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    SetTextTransform(0);
    gThankYouLogo = 0;
}


// The unused E3 kiosk menu sets the music scale to zero on Up, Down, Left, Right.
int CheckKioskKeys(int*) {
    u16 keys[5] = {kKeyUp, kKeyDown, kKeyLeft, kKeyRight, 0};
    if (MatchKeySequence(keys)) {
        SetMenuMusicScale(0.0f);
        OnKioskKeySequenceMatched(1);
    }
    return 0;
}


// Starts the music track if none is playing, then shows "kiosk.lyt" with a 30000 ms MenuTimer and CheckKioskKeys as the
// poll, and returns the dialog result (HandleKioskAttractLoop tests it against kUIDialogTimedOut).
int ShowKioskMenuScreen(void) {
    if (!IsMusicTrackPlaying()) {
        PlayMusicTrack();
    }
    MenuTimer t(30000, 1);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &t, 0, 0),
        sMenuEnd,
    };
    MenuDesc desc = {"kiosk.lyt", 0, CheckKioskKeys, 0, 0};
    desc.items = items;
    return UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}
