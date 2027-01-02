// Challenge (one player): popwarn.cpp's difficulty pick calls MenuDoChallengeMode, this map, with Normal (0) or
// Super (1, open once Normal is complete; it takes each event's grades_hard table, Normal grades_easy: difficulty.val).
// ep_chal.val: 3 categories of 2 events, each passed only with an S. Score = stars + whole seconds left; one truck:
// Gate (zone.cpp; Canada, China; Wolf): a clock from 6 s, a gate passed 1 star and +2 s (missed -4 s), a ring 1 star.
// Ring (ringchal.cpp; Finland, Fiji; Firefly): 6 rings, 5, 10 or 15 stars each by size, in 120 s (Fiji 130 s).
// Crush (crushmaster.cpp; Mexico, Scotland; Boulder): 240 s; a crush 15 stars (30 "Super!"); seconds + 1 if all 5 fall.
// 1. Up/Down move between the categories and OK opens one; Up/Down then pick one of its 2 events, Records shows that
//    event's high scores at this difficulty, Back goes to the categories, and from there to the difficulty pick.
// 2. OK on an event: the garage (that truck, paint only; Back: the map), then the race (RunEventStart, with Retry).
// 3. After every run, finished or quit: its lifetime and truck counts are dropped (AchievementsClearSession), so no
//    truck unlocks here; a finished race adds to the high scores and records (awards.cpp). Map rebuilt, game saved.
// 4. Complete = every event's top high-score row is an S. Newly complete Normal: "You have unlocked Super Challenge!",
//    then back to the difficulty pick; Super: the Special Race Icon message (uioptions.cpp), and the map stays.
// Unused: gChallengeVehicleOverride (stays -1), special and hadSpecial (no _E message here), the "_m" bars (no
// difficulty 2), the race standings (unread), ep_chal.val's bracket grade tables (LoadEvent drops them).
// Talks to: eventpath, garage, gamedo, achieve, mcsys (save), recscreen, eve, driver, ident, uidraw, gart, gtext.
#include "game/mem.h"
#include "game/simplearray.h"
#include "game/common.h"
#include "game/recscreen.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include "game/gamelistener.h"
#include "game/eventpath.h"
#include "game/uiapi.h"
#include "game/achieve.h"
#include "game/grades.h"
#include "game/eve.h"
#include "game/league.h"
#include "game/driver.h"
#include "game/ident.h"
#include "game/rmemcard.h"
#include "game/mcsys.h"
#include "game/keybd.h"
#include "game/gtime.h"
#include "game/uianime.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/sound.h"
#include "game/gamedb.h"
#include "game/menustate.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/ease.h"
#include "game/evemode.h"
#include "game/haschild.h"
#include "game/sessionscreen.h"
#include "game/keycode.h"
#include "game/pathcareer.h"
#include "game/chalpath.h"

// Widget groups this file shows and hides, as the layouts number them.
enum ChalPathGroup {
    kChalGroupContinue = 0x1D,      // the "Generic:CONTINUE" prompt of "newmode1.lyt"
    kChalGroupRecordsPrompt = 0x1E  // the "Generic:RECORDS_PROMPT" prompt of "challengemode.lyt"
};






namespace {
class EventNode;
class LevelNode;
struct PathScreenBuf;
}  // namespace
extern PathScreenBuf* gChallengeScreen;


namespace {

// An event marker on the challenge map ("eventcontrol").
class EventNode : public UICustomControl {
public:
    // Creates an open, unselected contest node with its art and font for PathScreenBuf::Init.
    EventNode(IContest* e) {
        event = e;
        pulse_pending = 0;
        sel = 0;
        open = 1;
        art = gArtGet("bar7.art");
        font = gTextGetFont("uifnt_o.gtx");
    }
    // Forgets art, releases font and clears both pointers to zero.
    virtual ~EventNode(void) {
        gArtForget(art);
        art = 0;
        ReleaseGTextFont(font);
        font = 0;
    }
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual int Key(int key);
    // New slots, 0x60 on.
    virtual void Dim(void) { open = 1; }
    // Clears the dim flag on the other event in the chosen category. Its unselected tile still draws white.
    virtual void Open(void) { open = 0; }
    // When sel is zero, sets pulse_pending and sel to 1.
    virtual void Select(void) {
        if (!sel) {
            pulse_pending = 1;
            sel = 1;
        }
    }
    // Clears only selection. A pending pulse waits for the map to be visible with records closed.
    virtual void Refresh(void) { sel = 0; }

    // The path contest behind this tile: Draw shows its track name, best grade and best/pass score.
    IContest* event;   // offset 0x18
    // Set by Select while this event is picked, cleared by Refresh: tile part 1, pulsing unless records show.
    u8 sel;     // offset 0x1C
    // 1 after Dim, 0 after Open. Draw sets the same white either way, so it has no visible effect.
    u8 open;    // offset 0x1D
    // A pulse restart asked for by Select; Update does it once the map is shown and records are closed.
    u8 pulse_pending;     // offset 0x1E
    // "bar7.art": Draw uses part 1 for the selected tile and part 0 otherwise.
    gArtSet* art;    // offset 0x20
    // "uifnt_o.gtx", the font of the tile's track name, grade and scores.
    GTextFont* font;   // offset 0x24
};

// A category marker ("pathcontrol"): Gate, Ring or Crush (ep_chal.val identifiers time_attack, freestyle, crush).
class LevelNode : public UICustomControl {
public:
    // Store the Challenge category and its position in the list, then load the bar picture and font.
    // The marker starts unselected and marked for dimming, as other categories are while the player
    // picks an event. The picture keeps its white tint even when marked for dimming.
    LevelNode(IBracket* l, int i) {
        index = i;
        lv = l;
        sel = 0;
        open = 1;
        focus_shown = 0;
        pulse_pending = 0;
        art = gArtGet("bar7.art");
        font = gTextGetFont("uifnt_o.gtx");
    }
    // Forgets art, releases font and clears both pointers to zero.
    virtual ~LevelNode(void) {
        gArtForget(art);
        art = 0;
        ReleaseGTextFont(font);
        font = 0;
    }
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual int Key(int key);
    // New slots, 0x60 on.
    virtual void Dim(void) { open = 1; }
    // Clears the dim flag on the other categories while choosing Gate, Ring or Crush. Tiles stay white.
    virtual void Open(void) { open = 0; }
    // When sel is zero, sets sel and pulse_pending to 1.
    virtual void Select(void) {
        if (!sel) {
            sel = 1;
            pulse_pending = 1;
        }
    }
    // Clears the level node's focus display and selection flags without changing its open flag.
    virtual void Refresh(void) {
        focus_shown = 0;
        sel = 0;
    }
    // Keeps the chosen category highlight large during event choice and shows its bars once the map is visible.
    virtual void Focus(void) { focus_shown = 1; }

    // This marker's category bracket (Gate, Ring or Crush); Draw shows its Name() as the label.
    IBracket* lv;  // offset 0x18
    // Set by Select on the current category, cleared by Refresh: selected tile and highlight frame.
    u8 sel;         // offset 0x1C
    // 1 after Dim, 0 after Open. Draw sets the same white tile either way, so it has no visible effect.
    u8 open;        // offset 0x1D
    // Set by Focus while picking this category's events: frame stays big, label gold, bars once the map shows.
    u8 focus_shown;         // offset 0x1E
    // A pulse restart asked for by Select; Update does it once the map is shown.
    u8 pulse_pending;         // offset 0x1F
    // Category 0 to 2 (Gate, Ring, Crush): picks the gLevelNodePictures parts and bar group index + 10.
    s32 index;      // offset 0x20
    // "bar7.art": part gLevelNodePictures[index] when selected (+1 otherwise), 0x12 for the frame.
    gArtSet* art;        // offset 0x24
    // "uifnt_o.gtx", the font of the marker's label.
    GTextFont* font;       // offset 0x28
};

}  // namespace





// Holds the challenge unlock box for 1.5 s: hides Continue and eats every key until then. Its members (and its
// table) come out after the unit's __sinit, which builds the static instance.
class UnlockAnim : public UICustomControl {
public:
    // Adds no cleanup for the static unlock control, which survives each message box.
    virtual ~UnlockAnim(void) {}
    // Starts the unlock hold and hides the Continue prompt until the hold completes.
    virtual void Enter(void) {
        hold.Begin();
        UIHideGroup(kChalGroupContinue);
    }
    // Shows Continue when the hold exceeds 1.5 seconds or the clock moves before its start time.
    virtual void Update(void) {
        if (hold.Update()) {
            UIShowGroup(kChalGroupContinue);
        }
    }
    // Consumes keys until the unlock hold passes 1.5 seconds or the clock moves before its start.
    virtual int Key(int key) { return hold.done == 0; }

    // Times the 1.5 s hold on the unlock box: until it is done, Continue stays hidden and keys are eaten.
    UnlockHold hold;  // offset 0x18
};

int ResetPathFlags(int*);
IPath* gChallengePath;  // the challenge path
u8 gChallengeUnlockPending;
bool gChallengeScreenShown;
u8 gShowingChallengeRecords;
u8 gChallengePickingEvent;  // event picking (not category picking)
u8 gChallengeUnlockSoundPlayed;
static UnlockAnim sUnlockAnim;

// Per-category "bar7.art" parts (10, 6, 8) for the selected state (+1 otherwise), indexed by LevelNode::Draw.
int gLevelNodePictures[3] = {10, 6, 8};

namespace {

// The map's bars, coloured by difficulty.
class ChallengeBars {
public:
    // Stores the challenge difficulty for the top and bottom bars. Only the e and s artwork is selected.
    ChallengeBars(int d) { difficulty = d; }
    // Does nothing on leaving the map dialog because the bar selector owns only a difficulty index.
    ~ChallengeBars(void) {}
    // Selects top bar art by difficulty. The challenge menu uses e and s (0 and 1). The m entry is unused.
    const char* TopArt(void) {
        const char* art[] = {"bar4_top_e.art", "bar4_top_s.art", "bar4_top_m.art"};
        return art[difficulty];
    }
    // Selects bottom bar art by difficulty. The challenge menu uses e and s (0 and 1). The m entry is unused.
    const char* BottomArt(void) {
        const char* art[] = {"bar4_bot_e.art", "bar4_bot_s.art", "bar4_bot_m.art"};
        return art[difficulty];
    }

    // Challenge difficulty 0 or 1: picks the bar4 top and bottom art ("_e" or "_s"; "_m" is never picked).
    int difficulty;
};

// The challenge map screen (gChallengeScreen).
struct PathScreenBuf {
    // Registers the challenge screen for MenuDoChallengeMode and starts Init with level and event at zero.
    PathScreenBuf(int a) {
        gChallengeScreen = this;
        arg = a;
        level = 0;
        event = 0;
        sound = 0;
        Init();
    }
    // Clears the global challenge screen pointer before freeing the sound and the event and level nodes.
    ~PathScreenBuf(void) {
        gChallengeScreen = 0;
        Free();
    }
    // Deletes the sound and the nodes, and re-arms the unlock sound (Init makes a new one).
    void Free(void) {
        if (sound) {
            delete sound;
            sound = 0;
        }
        gChallengeUnlockSoundPlayed = 0;
        for (int i = 0; i < numEvents; i++) {
            delete events[i];
        }
        for (int i = 0; i < numLevels; i++) {
            delete levels[i];
        }
    }
    // Whether every event of the path is complete: its top high-score row is an S (Contest::Done, read at path load).
    bool AllComplete(void) const {
        for (int i = 0; i < numEvents; i++) {
            if (!evObjs[i]->Done()) {
                return false;
            }
        }
        return true;
    }
    // Shows the event nodes of the selected category (or all dimmed while picking a category).
    // One event node of RedrawNodes.
    static void RedrawEventNode(int i) {
        if (!gChallengePickingEvent) {
            (*gChallengeScreen->events.At(i))->Dim();
            (*gChallengeScreen->events.At(i))->Refresh();
        } else if (i == gChallengeScreen->event) {
            (*gChallengeScreen->events.At(i))->Select();
        } else if (i == gChallengeScreen->level * 2 || i == gChallengeScreen->level * 2 + 1) {
            (*gChallengeScreen->events.At(i))->Open();
            (*gChallengeScreen->events.At(i))->Refresh();
        } else {
            (*gChallengeScreen->events.At(i))->Refresh();
        }
    }

    // Updates one Challenge category. The highlight behind the selected picture pulses while choosing a category
    // and stays enlarged while choosing an event. The picture itself stays the same size. Other categories
    // lose their selection and focus.
    static void RedrawLevelNode(int i) {
        if (!gChallengePickingEvent) {
            if (i == gChallengeScreen->level) {
                (*gChallengeScreen->levels.At(i))->Select();
            } else {
                (*gChallengeScreen->levels.At(i))->Open();
                (*gChallengeScreen->levels.At(i))->Refresh();
            }
        } else if (i == gChallengeScreen->level) {
            (*gChallengeScreen->levels.At(i))->Select();
            (*gChallengeScreen->levels.At(gChallengeScreen->level))->Focus();
        } else {
            (*gChallengeScreen->levels.At(i))->Dim();
            (*gChallengeScreen->levels.At(i))->Refresh();
        }
    }

    // Redraws the challenge screen's event nodes before its level nodes during setup and navigation.
    static void RedrawNodes(void) {
        for (int i = 0; i < gChallengeScreen->numEvents; i++) {
            RedrawEventNode(i);
        }
        for (int i = 0; i < gChallengeScreen->numLevels; i++) {
            RedrawLevelNode(i);
        }
    }

    // Builds the map: a "pathcontrol" node per category (at most 3) and an "eventcontrol" node per event
    // (at most 6 each), and the level-up sound.
    void Init(void) {
        int i;
        int j;
        numEvents = 0;
        numLevels = gChallengePath->Count();
        memset(evObjs, 0, sizeof(evObjs));
        memset(lvObjs, 0, sizeof(lvObjs));
        events.count = 0;
        levels.count = 0;
        for (i = 0; i < MinI(gChallengePath->Count(), 3); i++) {
            lvObjs[i] = gChallengePath->Get(i);
            levels.Push(new ("pathcontrol") LevelNode(gChallengePath->Get(i), i));
            for (j = 0; j < MinI(lvObjs[i]->Count(), 6); j++) {
                evObjs[numEvents] = lvObjs[i]->Get(j);
                events.Push(new ("eventcontrol") EventNode(gChallengePath->Get(i)->Get(j)));
                numEvents++;
            }
        }
        sound = CreateSound2D("a_levelup.sfx", kSndClassUi);
        if (sound) {
            sound->SetVolume(1.0f);
        } else {
            GamePanic("Error creating unlock sound in MCHALLENGEMODE!");
        }
        RedrawNodes();
    }
    // Ticks the UI animation and marks the challenge screen shown only when x is 2.
    static void Fade(int x, f32* out, f32 t) {
        UiAnimeTick(x, out, t);
        gChallengeScreenShown = x == 2;
    }
    // Hides groups 10 up, each category's three "bar7.art" bars in "challengemode.lyt"; LevelNode::Draw shows them.
    static void HideLevels(void) {
        for (int i = 0; i < gChallengeScreen->numLevels; i++) {
            UIHideGroup(i + 10);
        }
    }
    // Previous category, or previous event of the chosen category.
    static int Prev(int) {
        if (!gChallengePickingEvent) {
            gChallengeScreen->level--;
            if (gChallengeScreen->level < 0) {
                gChallengeScreen->level = 0;
            }
        } else {
            gChallengeScreen->event--;
            if (gChallengeScreen->event < gChallengeScreen->level * 2) {
                gChallengeScreen->event = gChallengeScreen->level * 2;
            }
        }
        RedrawNodes();
        return 0;
    }
    // Next category, or next event of the chosen category.
    static int Next(int) {
        if (!gChallengePickingEvent) {
            gChallengeScreen->level++;
            if (gChallengeScreen->level >= gChallengeScreen->numLevels) {
                gChallengeScreen->level = gChallengeScreen->numLevels - 1;
            }
        } else {
            gChallengeScreen->event++;
            if (gChallengeScreen->event > gChallengeScreen->level * 2 + 1) {
                gChallengeScreen->event = gChallengeScreen->level * 2 + 1;
            }
        }
        RedrawNodes();
        return 0;
    }
    // Category chosen: moves to its first event node.
    static int Accept(int) {
        if (gChallengePickingEvent) {
            return 1;
        }
        gChallengePickingEvent = 1;
        gChallengeScreen->event = gChallengeScreen->level * 2;
        RedrawNodes();
        return 0;
    }
    // While the player picks a challenge, PageUp opens the selected event's records.
    // The prompt returns afterward and the UI pulse updates from elapsed time.
    static int ShowRecords(int) {
        if (gChallengePickingEvent) {
            gShowingChallengeRecords = 1;
            UIHideGroup(kChalGroupRecordsPrompt);
            s32 difficulty = gChallengeScreen->evObjs[gChallengeScreen->event]->Difficulty();
            ShowEventRecordsMenu(gChallengeScreen->evObjs[gChallengeScreen->event]->EventId(), difficulty);
            UIShowGroup(kChalGroupRecordsPrompt);
            UpdateUIPulse(0);
            gShowingChallengeRecords = 0;
        }
        return 0;
    }
    // Back from event picking to category picking; while picking a category it returns 1, which leaves the map (-1).
    static int Back(int) {
        if (gChallengePickingEvent) {
            gChallengePickingEvent = 0;
            for (int i = 0; i < gChallengeScreen->numLevels; i++) {
                (*gChallengeScreen->levels.At(i))->Refresh();
            }
            RedrawNodes();
        } else {
            return 1;
        }
        return 0;
    }

    // Unlock box N = arg + 1 (from Run): 1 "You have unlocked Super Challenge!", 2 the Special Race Icon message.
    void ShowUnlockMessage(int difficulty) {
        char buf[100];
        SafeSprintf(buf, 100, "EventPath:CHALLENGE_DIFFICULTY_%d_UNLOCKED", difficulty);
        MenuItem items[] = {
            MenuItem(0, &sUnlockAnim),
            CaptionItem("title", GetLocalizedString("EventPath:CONGRATULATIONS"), 0),
            CaptionItem("message", GetLocalizedString(buf), 0),
            MenuItem(kKeyEnter, kUIDialogOk),
            MenuItem(Fade),
            sMenuEnd,
        };
        MenuDesc desc = {"newmode1.lyt", items, ResetPathFlags, 0, 0};
        UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    }

    // A pending unlock box first (Normal then returns -1, back to the difficulty pick); then the map: -1 when backed
    // out, -2 when an event was picked.
    int Run(void) {
        if (gChallengeUnlockPending) {
            ShowUnlockMessage(arg + 1);
            gChallengeUnlockPending = 0;
            if (arg == 0) {
                gChallengePickingEvent = 0;
                return -1;
            }
        }
        ChallengeBars bars(arg);
        MenuItem items[] = {
            MenuItem(HideLevels),
            MenuItem(Fade),
            MenuItem("path_custom_0", *levels.At(0)),
            MenuItem("path_custom_1", *levels.At(1)),
            MenuItem("path_custom_2", *levels.At(2)),
            MenuItem("button_custom_0", *events.At(0)),
            MenuItem("button_custom_1", *events.At(1)),
            MenuItem("button_custom_2", *events.At(2)),
            MenuItem("button_custom_3", *events.At(3)),
            MenuItem("button_custom_4", *events.At(4)),
            MenuItem("button_custom_5", *events.At(5)),
            MenuItem("#bar4_top_color", bars.TopArt(), 0),
            MenuItem("#bar4_bot_color", bars.BottomArt(), 0),
            MenuItem(kKeyUp, 0, Prev),
            MenuItem(kKeyDown, 0, Next),
            MenuItem(kKeyEnter, -2, Accept),
            MenuItem(kKeyPageUp, 0, ShowRecords),
            MenuItem(kKeyEscape, -1, Back),
            sMenuEnd,
        };
        MenuDesc desc = {"challengemode.lyt", items, 0, 0, 0};
        for (;;) {
            switch (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1)) {
            case -2:
                return -2;
            case -1:
                return -1;
            }
            GamePanic("MenuDoChallengeMode: invalid return value from dialog!");
        }
    }
    // Picked event tile: Prev and Next keep it at level * 2 or level * 2 + 1 (two events a category).
    s32 event;           // offset 0x0
    // Highlighted category: Prev and Next move it while picking one; kept across a race's rebuild.
    s32 level;           // offset 0x4
    // Event tiles that Init made (entries of events and evObjs).
    s32 numEvents;       // offset 0x8
    // Categories (brackets) in the path; bounds Next and the node loops (Init makes nodes for at most 3).
    s32 numLevels;       // offset 0xC
    // Challenge difficulty 0 or 1 from MenuDoChallengeMode: picks the path and bars, and goes to races.
    s32 arg;             // offset 0x10
    GameSound* sound;        // offset 0x14: "a_levelup.sfx"
    // The event tiles, bound to "button_custom_0" to "5"; Free deletes them.
    FixedSimpleArray<EventNode*, 6> events;  // offset 0x18
    // The category markers, bound to "path_custom_0" to "2"; Free deletes them.
    FixedSimpleArray<LevelNode*, 3> levels;  // offset 0x3C
    // Brackets Init read from the path, used only while Init fills evObjs.
    IBracket* lvObjs[3];  // offset 0x54
    // Contests behind the tiles, indexed like events: records screen, race start and AllComplete.
    IContest* evObjs[6];      // offset 0x60
};

}  // namespace

// Switches the loaded eves to a mode for a scope and restores the previous mode after.
class EveModeScope {
public:
    // The challenge menu requests career events. A matching mode stays
    // loaded and a switch from kEveNone skips the unload step.
    EveModeScope(int m) {
        mode = GetEveMode();
        if (mode != m) {
            if (mode != kEveNone) {
                UnloadEves();
            }
            LoadModeEves(m);
        }
    }
    // Restores the event mode from before the challenge menu, leaving no events loaded if it started with none.
    ~EveModeScope(void) { RestoreEventMode(&mode); }
    // The eve mode from before this scope (not the requested one); the destructor restores it.
    int mode;
};

// The unlock box's poll: once the box is shown (Fade), plays "a_levelup.sfx" once; it returns zero on every call.
int ResetPathFlags(int*) {
    if (gChallengeScreenShown && !gChallengeUnlockSoundPlayed) {
        gChallengeScreen->sound->Play();
        gChallengeUnlockSoundPlayed = 1;
    }
    return 0;
}

// Unused: (see top) the override; nothing sets it, so ChooseChallengeVehicle always runs the garage.
s32 gChallengeVehicleOverride = -1;
// The category node's highlight frame (used by LevelNode::Draw).
static f32 sStart = -100.0f;
static f32 kSmall = 0.05f;
static f32 kBig = 0.1f;
static f32 kGrow = 0.5f;
static f32 kShrink = 0.5f;

// One player; the garage offers only the course's vehicle_map default truck, so only its paint dialog shows (no _E).
// Returns 0 when backed out of it.
int ChooseChallengeVehicle(s32* vehicle, u32* color, int track, int bar) {
    if (gChallengeVehicleOverride >= 0) {
        return 1;
    }
    SetNumPlayers(1);
    Track* t = GetTrack(track);
    const char* chassis = 0;
    if (t && t->node && HasChild(t->node, "vehicle_map")) {
        chassis = t->node->FindChild("vehicle_map")->GetString("default_vehicle", 0);
    } else {
        GamePanic("MenuDoChallengeMode::ChooseVehicle - Expecting vehicle_map table and found none!");
    }
    SessionScreen* list = 0;
    if (chassis) {
        list = CreateChassisList(1);
        list->Add(chassis, 1, 0);
    } else {
        GamePanic("MenuDoChallengeMode::ChooseVehicle - Default chassis is NULL!");
    }
    int r = SelectVehicleAndColor(vehicle, color, 0, list, bar);
    delete list;
    return r;
}

// Garage, then the race; afterwards drops the lifetime and truck counts, rebuilds the map from the reloaded path,
// saves, then flags the unlock box when the run completed the path (Run shows it). A quit run is treated the same.
void RunChallengeEvent(void) {
    s32 driver;
    s32 track;
    s32 event;
    s32 arg;
    driver = GetDriver(0)->id;
    s32 vehicle = GetVehicle(GetDriver(0)->vehicle)->id;
    u32 color = GetDriver(0)->color;
    event = gChallengeScreen->evObjs[gChallengeScreen->event]->EventId();
    track = GetEvent(event)->track;
    arg = gChallengeScreen->arg;
    if (ChooseChallengeVehicle(&vehicle, &color, track, arg)) {
        VehicleInfo* v = FindVehicle(vehicle);
        // Unused: (see top) special and hadSpecial, left from the career loop's _E unlock check.
        int special = !(v->flags & 2);
        int hadSpecial = special && IsSpecialChassisUnlocked(v->chassis);
        bool wasComplete = gChallengeScreen->AllComplete();
        gChallengeScreen->Free();
        SetPlayer(0, driver, vehicle, color);
        SetPlayerName(IdentGetSlotName(IdentGetCurrentSlot()), 0);
        SetPlayerController(GetLastKeyChannel(), 0);
        RaceStandings out;
        memset(&out, 0, sizeof(out));
        CareerRun run;
        run.track = track;
        run.index = -1;
        for (int i = GetTrack(track)->events; i-- > 0;) {
            if (event == FindTrackEvent(track, i)->id) {
                run.index = i;
            }
        }
        run.difficulty = arg;
        run.out = &out;
        RunEventStart(&run);
        ClearPlayer(0);
        AchievementsClearSession();
        gChallengePath = GetChallengePath(arg);
        gChallengeScreen->Init();
        bool nowComplete = gChallengeScreen->AllComplete();
        if (IsMemCardPresent()) {
            SaveMemCard();
        }
        if (!wasComplete && nowComplete) {
            gChallengeUnlockPending = 1;
        }
    }
}

// The challenge map of difficulty arg, with races in between, until Run returns -1 (back to popwarn.cpp's pick).
void MenuDoChallengeMode(int arg) {
    EveModeScope eves(kEveCareer);
    gChallengePath = GetChallengePath(arg);
PathScreenBuf scr(arg);
while (scr.Run() != -1) {
    RunChallengeEvent();
}
}

// Opening an event widget preserves the selection already set by the challenge map.
void EventNode::Enter(void) {}

// Leaves the event's art and font in place on dialog close. The node destructor releases them.
void EventNode::Exit(void) {}

// Passes keys on so the challenge map can handle movement and event selection.
int EventNode::Key(int key) { return 0; }

// Restarts the UI pulse once after Select, when the screen is shown, and shows group 0x1E while picking events;
// neither while the records show.
void EventNode::Update(void) {
    if (pulse_pending && gChallengeScreenShown && !gShowingChallengeRecords) {
        UpdateUIPulse(0);
        pulse_pending = 0;
    }
    if (gChallengePickingEvent && !gShowingChallengeRecords) {
        UIShowGroup(kChalGroupRecordsPrompt);
    } else {
        UIHideGroup(kChalGroupRecordsPrompt);
    }
}



// Event node: its tile (pulsing while selected, unless the challenge records are showing), country, grade ("-"
// before a high score) and "best/S score" (S, Normal/Super: Gate 130/145, Ring 105/130, Crush 135/195).
void EventNode::Draw(void) {
    static f32 sTextY = -(f32)h / 2.0f;
    char line[30];
    char target[30];
    int part;
    u32 tile;
    f32 x;
    f32 y;
    u32 color;
    f32 grow;
    u8 alpha;
    u32 gradeColor;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    color = 0xFFFFFFFF;
    part = 0;
    gradeColor = 0xFFFFFFFF;
    tile = 0xFFFFFFFF;  // opaque white
    if (sel) {
        color = 0xFFFFFFFF;
        part = 1;
        gradeColor = 0xFFFFFFFF;
        tile = 0xFFFFFFFF;
    } else if (open) {
        color = 0xFFFFFFFF;
        gradeColor = 0xFFFFFFFF;
        tile = 0xFFFFFFFF;
    }
    DrawArtPictureRect(art, x, y, 0.0f, w, h, part, tile);
    if (sel && !gShowingChallengeRecords) {
        GetUIPulseGlow(&alpha, &grow, &color, 0);
        f32 half = 0.5f;
        f32 hw = half * w;
        f32 hh = half * h;
        u32 draw_color = ARGB(alpha, tile >> 16, tile >> 8, tile);
        f32 nx = x - grow * hw;
        f32 ny = y + grow * hh;
        DrawArtPictureRect(art, nx, ny, 0.0f, (1.0f + grow) * w, (1.0f + grow) * h, part, draw_color);
    }
    DrawColoredText(event->TrackName(), font, 15.0f + x, y + sTextY, color, 0x11, 0.65f, 0.0f, 1.0f);
    const char* grade = event->BestGrade() != -1 ? GetGradeDisplayName(event->BestGrade()) : "-";
    DrawColoredText(grade, font, 205.0f + x, y + sTextY, gradeColor, 0x14, 0.65f, 0.0f, 1.0f);
    // FormatIntegerBuffer's text starts with the byte-1 mark (locale.cpp), which gtext skips only at a string's start:
    // target + 1 leaves it out after the "/".
    FormatIntegerBuffer(target, 30, event->PassScore());
    if (event->Best() <= 0) {
        SafeSprintf(line, 30, "0/%s", target + 1);  // 30 bytes including NUL
    } else {
        FormatIntegerBuffer(line, 30, event->Best());
        SafeSprintf(line, 30, "%s/%s", line, target + 1);
    }
    DrawColoredText(line, font, 350.0f + x, y + sTextY, color, 0x12, 0.65f, 0.0f, 1.0f);
}


// Opening the map leaves the category marker's selection and focus flags as set by the last redraw.
void LevelNode::Enter(void) {}

// Closing the dialog keeps the category marker alive. The map frees it before a race or at teardown.
void LevelNode::Exit(void) {}

// Declines every key so the map's Up and Down bindings can move between categories or the two events in one.
int LevelNode::Key(int key) { return 0; }

// When pulse_pending and gChallengeScreenShown are both nonzero, calls UpdateUIPulse(0) and clears pulse_pending.
void LevelNode::Update(void) {
    if (pulse_pending && gChallengeScreenShown) {
        UpdateUIPulse(0);
        pulse_pending = 0;
    }
}

// Category node: its tile and label; while selected, a highlight frame grows and shrinks around it, unless the
// focus is shown, when it stays big.
void LevelNode::Draw(void) {
    f32 x;
    f32 y;
    u32 color;
    int part;
    u32 tile;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    tile = 0xFFFFFFFF;
    part = gLevelNodePictures[index] + 1;
    color = 0xFFFFFFFF;
    if (sel) {
        part = gLevelNodePictures[index];
        color = 0xFFFFFFFF;
        tile = 0xFFFFFFFF;
    } else if (open) {
        tile = 0xFFFFFFFF;
    }
    static f32 sPeriod = kGrow + kShrink;
    static f32 sSmallW = kSmall * w;
    static f32 sSmallH = kSmall * h;
    static f32 sBigW = kBig * w;
    static f32 sBigH = kBig * h;
    if (focus_shown && gChallengeScreenShown) {
        UIShowGroup(index + 10);
    } else {
        UIHideGroup(index + 10);
    }
    // Center the frame on the tile as it grows and shrinks. The highlight color goes to the label.
    if (sel) {
        f32 fx = x - sBigW / 2.0f;
        f32 fy = y + sBigH / 2.0f;
        f32 fw = sBigW + w;
        f32 fh = sBigH + h;
        if (!focus_shown) {
            f32 now = GetElapsedSeconds();
            if (now - sStart > sPeriod) {
                sStart = now;
            }
            f32 t = now - sStart;
            if (t < kGrow) {
                f32 s = LerpRange(0.0f, kGrow, 0.0f, 1.0f, t);
                fx = Lerp(x - sSmallW / 2.0f, x - sBigW / 2.0f, Ease(s));
                fy = Lerp(y + sSmallH / 2.0f, y + sBigH / 2.0f, Ease(s));
                fw = Lerp(sSmallW + w, sBigW + w, Ease(s));
                fh = Lerp(sSmallH + h, sBigH + h, Ease(s));
            } else {
                f32 s = LerpRange(kGrow, kGrow + kShrink, 0.0f, 1.0f, t);
                fx = Lerp(x - sBigW / 2.0f, x - sSmallW / 2.0f, Ease(s));
                fy = Lerp(y + sBigH / 2.0f, y + sSmallH / 2.0f, Ease(s));
                fw = Lerp(sBigW + w, sSmallW + w, Ease(s));
                fh = Lerp(sBigH + h, sSmallH + h, Ease(s));
            }
            GetUIHighlightColor(&color);
        } else {
            color = 0xFFFFCA44;
        }
        DrawArtPictureRect(art, fx, fy, 0.0f, fw, fh, 0x12, tile);
    }
    DrawArtPictureRect(art, x, y, 0.0f, w, h, part, tile);
    DrawColoredText(lv->Name(), font, 22.0f + x, -16.0f + y, color, 0x11, 0.6f, 0.0f,
                1.0f);
}

// Defined below the functions that own the six static sizes: that gives the game's order of the data.
PathScreenBuf* gChallengeScreen;  // the challenge map screen

