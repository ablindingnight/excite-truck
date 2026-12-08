// Front-end popups (0x80246938-0x8024958C): the wireless and caution warnings ("pop_warn.lyt",
// "WARN:CAUTION_TITLE"), the mode/difficulty choice popups, the menu music cues and the attract-mode
// timeouts. Written against raw field offsets; the large screen routines are still stubs. Names are
// guesses apart from the strings.
#include "game/common.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/menuwidget_inl.h"
#include "macros.h"
#include "game/menu.h"
#include "game/logomover.h"
#include <string.h>

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

// A popup that waits for the card, then counts down before closing.
struct WaitPopup {
    u8 pad0[0x18];  // offset 0x0
    u8* card;       // offset 0x18
    u8 done;        // offset 0x1C
    f32 timer;      // offset 0x20
};

struct ModeEntry {
    s32 a;            // offset 0x0
    const char* lyt;  // offset 0x4
    s32 count;  // offset 0x8
};

extern "C" {
int GetMilliseconds(void);
void gArtForget(u8* p);
void SetMusicPlayerVolume(f32 v);
void ShowBootLogoLayout(const char* lyt);
void UIShowGroup(int s);
void UIHideGroup(int s);
void UISetMenuIndex(s32 a);
void UIDisableGroup(int i);
void gArtForget(u8* p);
void ReleaseImage(u8* p);
void ReleaseGTextFont(u8* p);
void fn_80127464(void);
void BusyWaitMilliseconds(int ms);
void StopMusicTrack(void);
int fn_8027B9EC(int i);
int fn_8027B8C0(int a);
int fn_8027B94C(int i);
void UIEnableGroup(int i);
s32 UIGetMenuIndex(void);
int AreFirstTwoControllersConnected(void);
int MatchKeySequence(u16* keys);
void fn_8020C918(int a);
s32 fn_80221EA8(u8* p);
int HasNunchuk(u8* p);
f32 GetUIFrameTime(void);
void PlayUISound(int s);
int IsWidescreen(void);
void SetWidgetWindowResult(int a);
void UIMoveGroup(int i, int dx, int dy);
void FillScreen(u32 color);
int IsMusicTrackPlaying(void);
void fn_802ECEC0(void);
void fn_802ECEC4(void);
void DisplayThankYouScreen(void);
u8* gTextGetFont(const char* name);
u8* gxGetImage(const char* name);
u8* gArtGet(const char* art);
}

void operator delete(void* p);

extern void* lbl_80343780[];
extern "C" const ModeEntry gMainMenuModes[5];  // defined inside the extern "C" block below
extern s32 lbl_8055BEF0;
extern f32 __float_epsilon[];  // FLT_EPSILON

extern "C" s32 lbl_8055BEA8;
extern "C" s32 lbl_8055BEC0;
extern char lbl_8055B860[8];
extern char lbl_8055BAC0[4];  // ""
extern char lbl_8055BABC[4];  // ""

ModuleTag lbl_8055F250;
UnkStatic123 lbl_804988F0;  // this unit's end-of-menu tag
UnkStatic7F lbl_8055F258;
s32 lbl_8055F25C;
u8 lbl_8055F260;  // career mode active
f32 gMenuMusicBaseVolume;
u8 lbl_8055F268;

extern "C" void GamePanic(const char* fmt, ...);

inline void KioskLoadLog(void) { GamePanic("MenuShowKioskLoadIntoGame!"); }

// A scrolling menu art widget that owns its image ("extruck.art").
class MenuArt : public MenuState {
public:
    MenuArt(void) { image = gArtGet("extruck.art"); }
    virtual ~MenuArt(void) { gArtForget(image); }
    virtual void Enter(void);
    virtual void Update(void);
    virtual void Draw(void);

    u8* image;  // offset 0x18
    f32 scroll; // offset 0x1C
};

/* Class name unproven */
// Waits on a controller channel (or card) while a warning is shown, then counts down before closing.
class PadWait : public MenuState {
public:
    PadWait(s32 c) { chan = c; }
    virtual ~PadWait(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);

    s32 chan;  // offset 0x18
    u8 done;   // offset 0x1C
    f32 timer; // offset 0x20
};

extern "C" {
int GetLastKeyChannel(void);
const char* GetLocalizedString(const char* key);

// "Wrong controller type" warning, repeated while the bad controller stays connected.
int DisplayControllerTypeWarning(void) {
    int chan = GetLastKeyChannel();
    if (chan >= 0 && chan < 4) {
        UIHideGroup(0x1F);
        while (HasNunchuk((u8*)chan)) {
            PadWait w(chan);
            MenuItem items[] = {
                MenuItem(0, 5, &w, 0, 0),
                MenuItem("title", GetLocalizedString("WARN:CAUTION_TITLE")),
                MenuItem("message", GetLocalizedString("WARN:BAD_CONTROLLER_TYPE_MSG")),
                MenuItem(lbl_804988F0),
            };
            MenuDesc desc = {"pop_warn.lyt", 0, 0, 0, 0};
            desc.items = items;
            UIDoMappedDialog(&desc, -999, -999, 1);
        }
        UIShowGroup(0x1F);
    }
    return 1;
}

}  // extern "C"



char gKioskVersionText[0x40];  // version text buffer


extern "C" const char* GetControllerConfigName(int index);  // controls.cpp: name from the control-type string table

// A read-only menu value: shows the string-table name of the int it points at; Prev/Next do nothing (vtable
// lbl_803438C0). Its inline methods are emitted at the end of this unit (0x802494F8..0x8024958C).
class ValueLabel : public MenuWidget {
public:
    ValueLabel(int* value) { this->value = value; }
    virtual ~ValueLabel(void) {}
    virtual const char* Current(void) { return GetControllerConfigName(*value); }
    virtual void Prev(void) {}
    virtual void Next(void) {}

    int* value;  // offset 0x10
};

// A static 0x28-byte record (the target .bss: 0x80498958-0x80498980): an int and a ValueLabel showing it. Only the label is constructed (by __sinit); the
// rest stays zero.
struct PopWarnValue {
    PopWarnValue(void) : label(&index) {}

    int index;         // offset 0x0
    u8 unk4[0x10];     // offset 0x4
    ValueLabel label;  // offset 0x14
};

PopWarnValue lbl_80498958;

extern "C" {
int BlinkKioskGroup(void);

/* Helper name unproven */
static inline MenuItem KioskVersionItem(void) {
    const CaptionContext context(sizeof(gKioskVersionText));
    return MenuItem(context, "version", gKioskVersionText);
}

// Kiosk title screen: logo art and version text.
/* Helper name unproven. */
static inline void ShowKioskMenu(MenuArt& logo) {
    const char* logoName = "excite_truck";
    MenuItem items[] = {
        MenuItem(logoName, 5, &logo, 0, 0),
        KioskVersionItem(),
        MenuItem(lbl_8055B860, 6, (const void*)DisplayControllerTypeWarning, -2, 13),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc = {"kiosk.lyt", 0, (int (*)(int*))BlinkKioskGroup, 0, 0};
    desc.items = items;
    UIDoMappedDialog(&desc, -999, -999, 1);
}

int RunKioskMenu(void) {
    lbl_8055F25C = GetMilliseconds();
    MenuArt logo;
    gKioskVersionText[0] = 0;
    ShowKioskMenu(logo);
    return 1;
}


void SetMenuMusicScale(f32 v) { SetMusicPlayerVolume(v * gMenuMusicBaseVolume); }


// Timed menu widget (vtable lbl_803436C0): closes the menu after dur ms.
namespace {
class MenuTimer : public MenuState {
    static const f32 FadeMilliseconds;
public:
    MenuTimer(s32 ms, s32 m) {
        dur = ms;
        mode = m;
        fade = 0;
        start = GetMilliseconds();
        kind = 1;
    }
    virtual ~MenuTimer(void) {}
    virtual void Update(void);
    virtual void Draw(void);
    virtual int Key(int key);

    s32 kind;   // offset 0x18: how it ends (1 = timeout)
    s32 start;  // offset 0x1C
    s32 dur;    // offset 0x20
    s32 mode;   // offset 0x24
    s32 fade;   // offset 0x28: kinds that also fade the screen
};
}

/* Class name unproven */
// The wrist strap notice: leaves by itself after 15 s, or on any key after 1.5 s.
class StrapScreen : public MenuState {
public:
    virtual ~StrapScreen(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);

    s32 start;  // offset 0x18
    u8 left;    // offset 0x1C
};

void fn_80216CA8(void);

// Shows one boot logo layout for 2.5 s.
void ShowBootLogoLayout(const char* lyt) {
    MenuTimer t(2500, 1);
    MenuItem items[] = {
        MenuItem(0, 5, &t, 0, 0),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc = {lyt, 0, 0, 0, 0};
    desc.items = items;
    fn_80216CA8();
    UIDoMappedDialog(&desc, -999, -999, 1);
}


// Not in the DOL (dead-stripped); kept for their strings' places in the pool.
void ShowLegal(void) { ShowBootLogoLayout("dd_legal.lyt"); }

void ShowDemoControls(void) { ShowBootLogoLayout("democtl.lyt"); }

void ShowNintendoLogo(void) { ShowBootLogoLayout("LogoNint.lyt"); }

void fn_80246DF4(void) { ShowBootLogoLayout("LogoMnst.lyt"); }

void ShowDolbyLogo(void) { ShowBootLogoLayout("LogoDlby.lyt"); }

// Not in the DOL (dead-stripped): the wrist strap notice. Its screen's table and destructor are what remain.
void ShowWiiStrap(void) {
    StrapScreen s;
    MenuItem items[] = {
        MenuItem(0, 5, &s, 0, 0),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc;
    desc.layout = "WiiStrap.lyt";
    desc.items = items;
    desc.poll = 0;
    desc.unkC = 0;
    desc.unk10 = 0;
    fn_80216CA8();
    UIDoMappedDialog(&desc, -999, -999, 1);
}

}  // extern "C"

void* operator new(size_t size, const char* tag);

// Track-name text style (0x14, tagged "font").
struct CupText {
    CupText(const char* name) {
        font = 0;
        color = -1;
        flags = 9;
        scale = 1.0f;
        f10 = 1.0f;
        font = gTextGetFont(name);
    }
    ~CupText(void) {
        ReleaseGTextFont(font);
        font = 0;
    }
    u8* font;    // offset 0x0
    s32 color;   // offset 0x4
    u32 flags;   // offset 0x8
    f32 scale;   // offset 0xC
    f32 f10;     // offset 0x10
};

extern "C" {

f32 GetPictureWidth(u8* art, int part);
void DrawArtPictureAtPosition(u8* art, int part, f32 x, f32 y, f32 z);
void DrawArtPictureRect(u8* set, f32 x, f32 y, f32 z, f32 w, f32 h, int idx, u32 color);
#ifdef __MWERKS__
void DrawTextFormatted(CupText* st, f32 x, f32 y, const char* fmt, ...);
#else
// PORT: gtext's definition takes (st, fmt, x, y, ...): reorder for the x86 stack (PPC floats ride in FPRs).
void DrawTextFormatted(CupText* st, const char* fmt, f32 x, f32 y, ...);
#define DrawTextFormatted(st, x, y, fmt, ...) (DrawTextFormatted)(st, fmt, x, y, ##__VA_ARGS__)
#endif

}  // extern "C"

// The E3 track picker: cup tiles, track images and their names.
class CupSelect : public MenuState {
public:
    CupSelect(int s) {
        tileSel = gArtGet("tile_cup_s.art");
        tile = gArtGet("tile_cup.art");
        tracks = gxGetImage("e3_trks.img");
        text = new ("font") CupText("uifnt_o.gtx");
        text->scale = 0.7f;
        text->flags = (text->flags & ~7) | 4;
        text->flags = (text->flags & ~0x58) | 0x10;
        count = 2;
        sel = s;
        pos = (f32)sel;
    }
    virtual ~CupSelect(void) {
        gArtForget(tileSel);
        gArtForget(tile);
        ReleaseImage(tracks);
        delete text;
    }
    // Two cup tiles side by side, the selected one lit; the row slides toward the selection.
    virtual void Draw(void) {
        for (int i = 0; i < count; i++) {
            f32 off = 300.0f * ((f32)i - pos) - 100.0f;
            bool cur = i == sel;
            u8* art = cur ? tileSel : tile;
            DrawArtPictureAtPosition(art, 0, 200.0f + off - GetPictureWidth(art, 0), 100.0f, 0.0f);
            DrawArtPictureRect(tracks, 30.0f + off, 70.0f, 0.0f, 140.0f, 140.0f, i, cur ? 0xFFFFFF00 : 0xC0202020);
            CupText* tx = text;
            tx->color = cur ? 0xFFFFFF00 : 0xC0202020;
            DrawTextFormatted(text, 100.0f + off - 20.0f, -86.0f, i == 0 ? "FIJI" : "MEXICO");
        }
        f32 p = pos;
        pos = p + 0.05f * ((f32)sel - p);
    }
    virtual int Key(int key);

    u8* tileSel;     // offset 0x18
    u8* tile;        // offset 0x1C
    u8* tracks;      // offset 0x20
    s32 count;       // offset 0x24
    s32 sel;         // offset 0x28
    f32 pos;         // offset 0x2C: eases toward sel
    CupText* text;   // offset 0x30
};

extern "C" {

// E3 demo track select; returns the chosen track or -1.
int HandleE3TrackSelection(void) {
    int r;
    fn_802ECEC4();
    {
        MenuTimer t(60000, 3);
        t.fade = 3;
        CupSelect w(0);
        MenuItem items[] = {
            MenuItem(0, 5, &t, 0, 0),
            MenuItem(0, 5, &w, 0, 0),
            MenuItem(lbl_804988F0),
        };
        MenuDesc desc = {"e3_track.lyt", 0, 0, 0, 0};
        desc.items = items;
        int ret = UIDoMappedDialog(&desc, -999, -999, 1);
        if (ret == -2) {
            r = w.sel;
        } else if (ret == -234) {
            DisplayThankYouScreen();
            r = -1;
        } else {
            r = -1;
        }
        fn_802ECEC0();
    }
    return r;
}


void FadeOutMenuMusic(void) {
    for (int i = 0; i < 50; i++) {
        SetMenuMusicScale(1.0f - (f32)i / 49.0f);
        fn_80127464();
        BusyWaitMilliseconds(16);
    }
    StopMusicTrack();
    SetMenuMusicScale(1.0f);
}

}  // extern "C"

int GetNumTracks(void);

extern "C" {
f32 GetMenuMusicVolume(void);
void SetControllerConfig(int a);
void UpdateMenuJoyPads(void);
void ClearInputBuffer(void);
void ResetAllControls(void);
int ShowKioskMenuScreen(void);
int fn_80278A1C(const char* movie);
void fn_8020C91C(int song);
void GameDoEve(int track, int eve);

}  // extern "C"

extern "C" {

// Kiosk attract loop: logos, idle menu (or the attract movie), then the E3 track picker; loads the
// chosen demo track with its song.
void HandleKioskAttractLoop(void) {
    if (!lbl_8055F268) {
        gMenuMusicBaseVolume = GetMenuMusicVolume();
        lbl_8055F268 = 1;
    }
    lbl_8055F260 = 1;
    SetControllerConfig(0);
    UpdateMenuJoyPads();
    ClearInputBuffer();
    ResetAllControls();
    int skip = 0;
    for (;;) {
        if (skip) {
            skip = 0;
        } else {
            ShowNintendoLogo();
            fn_80246DF4();
            ShowDolbyLogo();
        }
        if (ShowKioskMenuScreen() == -234) {
            if (!fn_80278A1C("attract.avi")) {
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
    fn_8020C91C(song);
    StopMusicTrack();
    GameDoEve(track, 0);
    DisplayThankYouScreen();
    fn_8020C91C(-1);
    lbl_8055F260 = 0;
}

// Not in the DOL (dead-stripped): the controller-setup screen for the attached controller type.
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

u32 fn_8024739C(u8* p) { return 0; }

}  // extern "C"

class LocString;
extern "C" {
}

extern u32 lbl_8055D430;

#include "game/flagguard.h"

void ClearUnlockAll(void);
void UnlockAll(void);
int IdentGetCurrentSlot(void);
BOOL IdentIsSlotEmpty(int slot);
char* IdentGetDefaultName(int slot);
void SetPlayerName(const char* name, int slot);

extern "C" {
void SetInputChannel(int a);
void PlayMusicTrack(void);
int CalculateMenuOptions(void);
int DrawCareerDifficultyMenu(void);
int CreateChallengeMenu(void);
void InitializeProfileSlot(void);
void fn_8024CFB4(void);
void fn_8027DDCC(int a);
void MenuDoChallengeMode(int a);
void StartHeadToHeadMode(void);
void ShowOkDialog(const char* title, const char* text);
void ShowOptionsMenu(void);
void MemCardSystemSave(void);
void fn_80137C78(int n);
void SetPlayerController(int pad, int slot);
void RunPlayerRace(void);
void HandleTutorialMenu(void);
void HandleRecordsMenu(void);
void CompleteAllTutorials(void);
void fn_8027DE6C(void);
void ShowCredits(int a, int b, int c);
int fn_8024CF54(void);

// Demo main menu loop: dispatches the demo menu's choices until the title screen is left.
void MenuDoDemo(void) {
    lbl_8055F260 = 1;
    PlayMusicTrack();
    fn_802ECEC4();
    while (RunKioskMenu()) {
        while (fn_8024CF54()) {
            ClearUnlockAll();
            int stay = 1;
            do {
                SetInputChannel(0);
                switch (CalculateMenuOptions()) {
                case 1:
                    InitializeProfileSlot();
                    break;
                case 2:
                    fn_8024CFB4();
                    break;
                case 3:
                    fn_8027DDCC(0);
                    break;
                case 4:
                    fn_8027DDCC(1);
                    break;
                case 5:
                    fn_8027DDCC(2);
                    break;
                case 6:
                    MenuDoChallengeMode(0);
                    break;
                case 7:
                    MenuDoChallengeMode(1);
                    break;
                case 8: {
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
                    MemCardSystemSave();
                    break;
                case 11: {
                    FlagGuard guard;
                    SetPlayerName(IdentGetDefaultName(0), 0);
                    fn_80137C78(1);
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
                    fn_8027DE6C();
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
    lbl_8055F260 = 0;
}

}  // extern "C"

s32 gMainMenuMode;
u8 lbl_8055F270;
u8 lbl_8055F271;
s32 lbl_8055F274;
u8* lbl_8055F278;

extern "C" {

// Not in the DOL (dead-stripped): other demo menu entries.
void ShowUnavailable(void) { ShowOkDialog("Unavailable", "This option is not available in this demo."); }

int ShowTechDemo(void) {
    MenuDesc desc;  // filled field by field: retail keeps no .rodata initializer for this stripped menu
    desc.layout = "techdemo.lyt";  // retail's .data has this literal before the item names
    MenuItem items[] = {
        MenuItem("invalid1", 0, 0, 1, 0),
        MenuItem("invalid2", 0, 0, 2, 0),
        MenuItem(lbl_804988F0),
    };
    desc.items = items;
    desc.poll = 0;
    desc.unkC = 0;
    desc.unk10 = 0;
    return UIDoMappedDialog(&desc, -999, -999, 1);
}

void ShowHome(void) { ShowBootLogoLayout("home.lyt"); }

void ShowNeedControllers(void) { ShowOkDialog(lbl_8055BAC0, "Please plug in more controllers for Multi-Player"); }

int ShowMultiMenu(void) {
    if (!AreFirstTwoControllersConnected()) {
        ShowNeedControllers();
        return -1;
    }
    MenuItem items[] = {
        MenuItem("multi", 0, 0, 8, 0),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc;  // filled field by field: retail keeps no .rodata initializer for this stripped menu
    desc.layout = "main_2.lyt";
    desc.items = items;
    desc.poll = 0;
    desc.unkC = 0;
    desc.unk10 = 0;
    return UIDoMappedDialog(&desc, -999, -999, 1);
}

// Per-mode menu layouts: player count, layout, menu entries (the multiplayer modes all use main_2.lyt).
const ModeEntry gMainMenuModes[5] = {
    {3, "main_2.lyt", 4},
    {0, "main_2.lyt", 1},
    {0, "main_2.lyt", 1},
    {0, "main_2.lyt", 1},
    {0, 0, 0},
};

int fn_80247624(void) { return lbl_8055F260; }

int BlinkKioskGroup(void) {
    if (GetMilliseconds() % 1500 > 500) {
        UIShowGroup(1);
    } else {
        UIHideGroup(1);
    }
    return 0;
}

s32 lbl_8055BEA8 = 4;
s32 lbl_8055BEAC = -1;
s32 lbl_8055BEB0 = -1;
s32 lbl_8055BEB4 = -1;
void fn_8024768C(void) {
    UISetMenuIndex(lbl_8055BEAC);
    for (int i = 1; i < gMainMenuModes[gMainMenuMode].count; i++) {
        UIDisableGroup(i);
    }
    UIHideGroup(0x14);
}

int fn_802476FC(void) {
    int ok = 0;
    if (AreFirstTwoControllersConnected() && gMainMenuMode > 0) {
        ok = 1;
    }
    (ok ? UIEnableGroup : UIDisableGroup)(4);
    return 0;
}

void fn_80247768(void) { lbl_8055BEAC = UIGetMenuIndex(); }

void fn_8024778C(void) {
    static s32 sLastMode = 6;
    if (sLastMode != gMainMenuMode) {
        sLastMode = gMainMenuMode;
        switch (gMainMenuMode) {
        case 2:
            lbl_8055BEB0 = 1;
            break;
        case 3:
            lbl_8055BEB0 = 2;
            break;
        default:
            lbl_8055BEB0 = 0;
            break;
        }
    }
    UISetMenuIndex(lbl_8055BEB0);
    switch (gMainMenuMode) {
    case 1:
        UIDisableGroup(2);
        UIHideGroup(3);
        break;
    case 2:
        if (fn_8027B8C0(1)) {
            UIDisableGroup(3);
        } else {
            UIHideGroup(3);
        }
        break;
    }
    for (int i = 0; i < 3; i++) {
        if (!fn_8027B94C(i)) {
            UIHideGroup(i + 11);
        }
    }
}

void StoreCareerDifficultyChoice(void) { lbl_8055BEB0 = UIGetMenuIndex(); }

// Career difficulty menu.
int DrawCareerDifficultyMenu(void) {
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (const void*)fn_8024778C, 0, 0),
        MenuItem(lbl_8055BABC, 8, (const void*)StoreCareerDifficultyChoice, 1, 0),
        // Literal-pool offsets differ (0x10.. vs 0x2A0..) until the unit's earlier strings are literals too.
        MenuItem("career_0", 0, 0, 3, 0),
        MenuItem("career_1", 0, 0, 4, 0),
        MenuItem("career_2", 0, 0, 5, 0),
        MenuItem(lbl_8055B860, 6, 0, -1, 27),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc = {"excite_diff.lyt", 0, 0, 0, 0};
    desc.items = items;
    return UIDoMappedDialog(&desc, -999, -999, 1);
}

void fn_80247A0C(void) {
    static s32 sLastMode = 4;
    if (sLastMode != lbl_8055BEA8) {
        sLastMode = lbl_8055BEA8;
        switch (lbl_8055BEA8) {
        case 5:
            lbl_8055BEB4 = 1;
            break;
        default:
            lbl_8055BEB4 = 0;
            break;
        }
    }
    UISetMenuIndex(lbl_8055BEB4);
    switch (sLastMode) {
    case 4:
        UIDisableGroup(2);
        break;
    }
    for (int i = 0; i < 2; i++) {
        if (!fn_8027B9EC(i)) {
            UIHideGroup(i + 11);
        }
    }
}

void fn_80247AAC(void) { lbl_8055BEB4 = UIGetMenuIndex(); }

// Challenge difficulty menu.
s32 lbl_8055BEC0 = -1;

int CreateChallengeMenu(void) {
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (const void*)fn_80247A0C, 0, 0),
        MenuItem(lbl_8055BABC, 8, (const void*)fn_80247AAC, 1, 0),
        MenuItem("challenge_0", 0, 0, 6, 0),
        MenuItem("challenge_1", 0, 0, 7, 0),
        MenuItem(lbl_8055B860, 6, 0, -1, 27),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc = {"chaldiff.lyt", 0, 0, 0, 0};
    desc.items = items;
    return UIDoMappedDialog(&desc, -999, -999, 1);
}

}  // extern "C"

// A list header over inline storage; its destructor (and its base's) clears the header.
#include "game/vecref.h"

/* Class name unproven */
template <class T, int N>
struct FixedVec : VecRef<T> {
    FixedVec(void) {
        this->count = 0;
        this->data = buf;
        this->cap = N;
    }
    T buf[N];
};

/* Class name unproven */
// The demo menu's mode buttons list: up to 10 {id, locked} entries.
class ModeList : public MenuState {
public:
    struct Entry {
        s32 id;  // offset 0x0
        u8 on;   // offset 0x4
    };
    virtual ~ModeList(void) {}
    virtual void Enter(void);
    void Add(s32 id, u8 on) {
        Entry& e = list.data[list.count++];
        e.id = id;
        e.on = on;
    }
    FixedVec<Entry, 10> list;  // offset 0x18
};

int IsUnlockAll(void);

extern "C" {
int CountMandatoryChallenges(void);
int GetTutorialLevel(void);
int fn_8027DE68(int a);

// The demo main menu: works out which modes are open, then runs the menu (career and challenge go
// through their difficulty popups). Returns the chosen entry.
int CalculateMenuOptions(void) {
    gMainMenuMode = 0;
    int n = CountMandatoryChallenges();
    bool ok = GetTutorialLevel() > n;
    if (ok) {
        gMainMenuMode = 1;
        if (fn_8027DE68(0)) {
            gMainMenuMode = 2;
            if (fn_8027DE68(1)) {
                gMainMenuMode = 3;
            }
        }
    }
    lbl_8055BEA8 = 4;
    if (fn_8027B9EC(0)) {
        lbl_8055BEA8 = 5;
    }
    if (IsUnlockAll()) {
        gMainMenuMode = 3;
        lbl_8055BEA8 = 5;
    }
    const ModeEntry* mode = &gMainMenuModes[gMainMenuMode];
    ModeList list;
    int x = fn_8027DE68(2);
    list.Add(11, !x && gMainMenuMode >= 2);
    list.Add(12, !x && gMainMenuMode >= 3);
    list.Add(13, x);
    int y = fn_8027B9EC(1);
    list.Add(14, !y && lbl_8055BEA8 >= 5);
    list.Add(15, y);
    list.Add(16, 0);
    int slot = IdentGetCurrentSlot();
    if (lbl_8055BEC0 < 0 || lbl_8055BEC0 != slot) {
        lbl_8055BEAC = mode->a;
    }
    lbl_8055BEC0 = slot;
    MenuItem items[] = {
        MenuItem(0, 5, &list, 0, 0),
        MenuItem(lbl_8055BAC0, 8, (const void*)fn_8024768C, 0, 0),
        MenuItem(lbl_8055BABC, 8, (const void*)fn_80247768, 1, 0),
        MenuItem(lbl_8055B860, 6, 0, -1, 27),
        MenuItem("new_game", 0, 0, 1, 0),
        MenuItem("load", 0, 0, 2, 0),
        MenuItem("career_0", 0, 0, 3, 0),
        MenuItem("challenge", 0, 0, 6, 0),
        MenuItem("multi", 0, 0, 8, 0),
        MenuItem("tutorial", 0, 0, 12, 0),
        MenuItem("options", 0, 0, 9, 0),
        MenuItem("save", 0, 0, 10, 0),
        MenuItem("action", 0, 0, 11, 0),
        MenuItem("records", 0, 0, 16, 0),
        MenuItem(lbl_804988F0),
    };
    for (;;) {
        int r;
        if (lbl_8055F270) {
            r = 3;
        } else if (lbl_8055F271) {
            r = 6;
        } else {
            MenuDesc desc = {0, 0, (int (*)(int*))fn_802476FC, 0, 0};
            desc.layout = mode->lyt;
            desc.items = items;
            r = UIDoMappedDialog(&desc, -999, -999, 1);
        }
        if (r == 3) {
            int d = DrawCareerDifficultyMenu();
            if (d != -1) {
                lbl_8055F270 = 1;
                return d;
            }
            lbl_8055F270 = 0;
        } else if (r == 6) {
            int d = CreateChallengeMenu();
            if (d != -1) {
                lbl_8055F271 = 1;
                return d;
            }
            lbl_8055F271 = 0;
        } else {
            return r;
        }
    }
}


double sin(double x);

}  // extern "C"

struct BobPoint {
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
};

// y of the drift curve at x, scaled by the remaining ease u.
static inline f32 BobCurve(f32 x, f32 y, f32 u) {
    BobPoint pts[9] = {
        {-200.0f, -66.0f}, {-170.0f, -46.0f}, {-26.0f, -57.0f}, {27.0f, -32.0f}, {67.0f, -35.0f},
        {96.0f, -30.0f},   {116.0f, -20.0f},  {158.0f, -18.0f}, {200.0f, -6.0f},
    };
    int i;
    for (i = 1; i < 8; i++) {
        if (x < pts[i].x) {
            break;
        }
    }
    f32 y1 = pts[i].y;
    f32 y0 = pts[i - 1].y;
    f32 x1 = pts[i].x;
    f32 x0 = pts[i - 1].x;
    f32 f = (x - x0) / (x1 - x0);
    f = MIN(1.0f, f);
    f = MAX(f, 0.0f);
    return y + u * (y0 + f * (y1 - y0));
}

extern "C" {

// Attract-mode cursor drift: x eases in with a sway 1.5 s after lbl_8055F274; y follows a fixed curve over x.
void CalculateAttractModeCursorDrift(f32 x, f32 y, f32* outX, f32* outY) {
    int ms = GetMilliseconds() - lbl_8055F274 - 1500;
    f32 t = MIN(1.0f, (f32)ms / 1000.0f);
    t = MAX(t, 0.0f);
    f32 u = 1.0f - t;
    f32 sway = (f32)sin(956.0f * u);
    *outX = x + 3.0f * sway;
    *outY = BobCurve(x, y, u);
}

}  // extern "C"

// Starts a {start, dur, on} ramp.
static inline void SetRamp(u8* r, s32 start, s32 dur) {
    U8(r, 0x8) = 1;
    S32(r, 0x0) = start;
    S32(r, 0x4) = dur;
}

s32 lbl_8055BEF0 = 0x352;
f32 lbl_8055BEF4 = 0.7f;

static inline void RestartRamps(u8* o) {
    s32 b;
    s32 a;
    a = S32(o, 0x4);
    b = S32(o, 0x8);
    SetRamp(o + 0x48, lbl_8055BEF0 + a, b);
    u8* q = lbl_8055F278;
    SetRamp(q + 0x54, a, b);
    U8(q, 0x44) = 0;
}

extern "C" {

void fn_80248398(void) {
    if (lbl_8055F278) {
        RestartRamps(lbl_8055F278);
    }
}

}  // extern "C"


typedef void (*XformFn)(f32 x, f32 y, f32* ox, f32* oy);

extern "C" {
void SetTextTransform(XformFn fn);
void CalculateAttractModeCursorDrift(f32 x, f32 y, f32* outX, f32* outY);

// "Thank you" screen at the end of the demo: the logo drifts in, closes after 5 s.
void DisplayThankYouScreen(void) {
    MenuTimer t(5000, 0);
    LogoMover logo(lbl_8055BEF4);
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (const void*)fn_80248398, 0, 0),
        MenuItem("logo_mover", 5, &logo, 0, 0),
        MenuItem(0, 5, &t, 0, 0),
        MenuItem(lbl_804988F0),
    };
    lbl_8055F274 = GetMilliseconds();
    lbl_8055F278 = (u8*)&logo;
    MenuDesc desc = {"thankyou.lyt", 0, 0, 0, 0};
    desc.items = items;
    SetTextTransform(CalculateAttractModeCursorDrift);
    UIDoMappedDialog(&desc, -999, -999, 1);
    SetTextTransform(0);
    lbl_8055F278 = 0;
}


int CheckKioskKeys(void) {
    u16 keys[5] = {0x126, 0x128, 0x125, 0x127, 0};
    if (MatchKeySequence(keys)) {
        SetMenuMusicScale(0.0f);
        fn_8020C918(1);
    }
    return 0;
}

}  // extern "C"



extern "C" {
int IsMusicTrackPlaying(void);
void PlayMusicTrack(void);

int ShowKioskMenuScreen(void) {
    if (!IsMusicTrackPlaying()) {
        PlayMusicTrack();
    }
    MenuTimer t(30000, 1);
    MenuItem items[] = {
        MenuItem(0, 5, &t, 0, 0),
        MenuItem(lbl_804988F0),
    };
    MenuDesc desc = {"kiosk.lyt", 0, (int (*)(int*))CheckKioskKeys, 0, 0};
    desc.items = items;
    return UIDoMappedDialog(&desc, -999, -999, 1);
}

}  // extern "C"

#define LOGOMOVER_DEFINE
#include "game/logomover_inl.h"



void MenuArt::Enter(void) { scroll = 0.0f; }

void MenuArt::Update(void) {
    s32 rate;
    if (scroll > 370.0f) {
        rate = 200;
    } else {
        rate = 50;
    }
    f32 dt = GetUIFrameTime();
    scroll = scroll + (f32)rate * dt;
}

extern "C" void CalculateScreenPosition(f32* x, f32* y, s32 a, s32 b);
extern "C" f32 GetArtHeight(u8* text, int flag, f32 v);
extern "C" void DrawArtPictureAtPosition(u8* text, int flag, f32 x, f32 y, f32 z);

// Draws the scrolling warning text, wrapping the scroll offset at the box width.
void MenuArt::Draw(void) {
    f32 sx, sy;
    CalculateScreenPosition(&sx, &sy, x, y);
    f32 fw = w;
    f32 fh = h;
    if (scroll > fw) {
        scroll -= fw;
    }
    int wide = scroll > 370.0f;
    DrawArtPictureAtPosition(image, wide, sx + scroll, (sy - fh) + GetArtHeight(image, wide, scroll), 0.0f);
}
extern "C" {


}  // extern "C"

void PadWait::Enter(void) {
    timer = 2.0f;
    done = HasNunchuk((u8*)chan);
}

void PadWait::Update(void) {
    done = HasNunchuk((u8*)chan);
    if (done) {
        timer = 2.0f;
        UIHideGroup(0x1E);
    } else {
        timer -= GetUIFrameTime();
        UIShowGroup(0x1E);
    }
    if (timer < __float_epsilon[0]) {
        Finish(0);
    }
}

int PadWait::Key(int key) {
    if (!done && key == 0xD) {
        Finish(0);
        return 1;
    }
    return 0;
}

// Black overlay fading out over the first and in over the last 500 ms.
void MenuTimer::Draw(void) {
    int t = GetMilliseconds() - start;
    f32 a = 0.0f;
    if (t < 500) {
        a = MAX(0.0f, 1.0f - (f32)t / 500.0f);
    }
    if (dur != 0 || kind != 1) {
        if (t > dur - 500) {
            f32 b = 1.0f - (f32)(dur - t) / 500.0f;
            a = MAX(a, b);
        }
    }
    f32 v = 255.0f * a;
    int c = (int)(v < 0.0f ? v - 0.5f : 0.5f + v);
    c = MAX(c, 0);
    c = MIN(c, 255);
    FillScreen((c << 24) | 0xFFFFFF);
}

inline void MenuTimer::Update(void) {
    if (dur == 0 && kind == 1) {
        return;
    }
    int now = GetMilliseconds();
    if ((fade & kind) && IsMusicTrackPlaying()) {
        int t = now - start;
        if (t > dur - 400) {
            f32 f = (f32)(dur - t) / FadeMilliseconds;
            f = MIN(1.0f, f);
            f = MAX(f, 0.0f);
            SetMenuMusicScale(f);
        }
    }
    if (now > start + dur) {
        switch (kind) {
        case 1:
            Finish(-234);
            break;
        case 4:
            Finish(-1);
            break;
        case 2:
            Finish(-2);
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

const f32 MenuTimer::FadeMilliseconds = 400.0f;

// Every method from MenuTimer::Update to the end of the file is inline: retail emits them, in this order, after the
// first vtable batch (Update sits between Draw and Key in .text while its "mdemo" string follows the tables).
inline int MenuTimer::Key(int key) {
    s32 now = GetMilliseconds();
    s32 t0 = start;
    if (now < t0 + 750) {
        return 0;
    }
    s32 d = dur;
    if (d && now - t0 > d - 500) {
        return 0;
    }
    if (kind != 1) {
        return 0;
    }
    switch (key) {
    case 27:
        if ((u32)mode & 2) {
            kind = 4;
            break;
        }
        return 0;
    case 13:
        if ((u32)mode & 1) {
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

inline void StrapScreen::Enter(void) {
    left = 0;
    start = GetMilliseconds();
    if (IsWidescreen()) {
        UIHideGroup(1);
    } else {
        UIHideGroup(2);
    }
}

inline void StrapScreen::Update(void) {
    if (!left && GetMilliseconds() - start >= 15000) {
        SetWidgetWindowResult(-2);
    }
}

inline int StrapScreen::Key(int key) {
    if (!left && GetMilliseconds() - start >= 1500) {
        SetWidgetWindowResult(-2);
    }
    return 1;
}

inline int CupSelect::Key(int key) {
    switch (key) {
    case 0x125:
        if (sel > 0) {
            PlayUISound(0);
            sel--;
        } else {
            PlayUISound(1);
        }
        break;
    case 0x127:
        if (sel + 1 < count) {
            PlayUISound(0);
            sel++;
        } else {
            PlayUISound(1);
        }
        break;
    }
    return 0;
}

inline void ModeList::Enter(void) {
    for (int i = 0; i < list.count; i++) {
        Entry* e = &list.data[i];
        if (e->on) {
            UIShowGroup(e->id);
        } else {
            UIHideGroup(e->id);
        }
    }
}
