// Excite Race cup and event menus show progress and rewards for one tier. After a race, the game compares
// the old and new results. The top record for each event counts. B or better passes it and S completes it.
// Bronze has four events. Silver, Gold and Platinum have five each. Super Excite and Mirror also have the
// one-event Diamond Cup. Left and Right move along the row. Down goes to Diamond and Up returns to the row.
// Bronze starts open. Pass every event in a cup to open the next one.
// The event list shows best and passing scores and the best grade. Press A for records. Select an event to pick a truck
// and race. The game shows newly earned trucks before returning to the list. A higher best counts up from the
// old score at 30 points per second. Press 2 to finish counting.
// First passing a cup announces the next cup or, on the last cup, a pass or an all-S finish.
// Getting S in every event unlocks Super Excite, then Mirror. Doing it in Mirror announces completion and
// awards Crazy Monster Truck. Credits follow the first pass of Super Excite or the first all-S finish in Mirror.
// An all-S finish returns to tier selection. Otherwise, first passing Excite or Super Excite explains the
// all-S requirement. Without a new all-S tier, passing a cup for the first time returns to the cup menu and
// shows the next cup opening if there is one. Unused: unlock pop-ups during the count, a challenge box after it,
// hidden button sequences, the override that opens every cup and the achievement demo.
// Talks to: pathcareer, eventpath, unlocks, credits, recscreen, uiobjs, locale, difficulty.
#include "game/credits.h"
#include "game/uiapi.h"
#include "game/keybd.h"
#include "game/evpath.h"

class Window;
#include "game/difficulty.h"
#include "game/mem.h"
#include "game/uiobjs.h"
#include "game/common.h"
#include "game/recscreen.h"
#include "game/pathcareer.h"
#include "game/stattype.h"
#include "game/uidraw.h"
#include "game/eventpath.h"
#include "game/grades.h"
#include "game/race.h"
#include "game/ident.h"
#include "game/gtime.h"
#include "game/window.h"
#include "game/widgetwin.h"
#include "game/uianime.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/ptrint.h"
#include "game/gamedb.h"
#include "game/gamedb.h"
#include "game/logomover.h"
#include <math.h>
#include "game/clamp01.h"
#include <string.h>
#include "game/strcopy.h"
#include "game/strcat.h"

// The screen's image/font/sound set (shared UIObjectsImpl implementation, see uiobjs.cpp).

// A list with an inline buffer; the base destructor clears the header.
#include "game/simplearray.h"
#include "game/eventtype.h"
#include "game/keycode.h"
#include "game/statistic.h"
// A set of named textures, one of which is drawn at a time (gart.cpp).
#include "game/dynotex.h"
#include "game/sessionscreen.h"
#include "game/unlocks.h"

// The "Generic:CONTINUE" prompt of the unlock and completion layouts ("newmode1.lyt" to "newmode3.lyt",
// "ep_completecup.lyt", "unlock_crr_chal.lyt"), as they number it.
enum EvPathGroup { kPathGroupContinue = 0x1D };

void LoadEvPathUIObjects(void);



struct AnimName {
    // Name of a special UI anime the score screen waits for (AnimsBusy).
    char name[30];
};


// Holds a career box for 1.5 s: hides Continue and eats every key until then (menu item type 5).
class UnlockBoxHold : public UICustomControl {
public:
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);
    UnlockHold hold;  // offset 0x18
};

u8 gAchievementDemo;  // Never set: only BrowseCareerEvent writes it, to 0, so achview's demo branch never runs.
UIObjectsImpl* gEventPathObjects;
bool gEvPathScreenShown;
u8 gCareerUnlockSoundPlayed;
namespace {
class EvCupBar;
class EvEventBar;
class ScoreAccumulator;
}  // namespace
EvCupBar* gSelectedCupBar;
EvCupBar* gLastUngatedCupBar;
EvCupBar* gLastGatedCupBar;
EvCupBar* gNextCupBar;
EvEventBar* gSelectedEventBar;
ScoreAccumulator* gScoreAccumulator;
u8 gAdvanceToNextCup;  // a cup was newly passed and has a next one: the cup screen moves on and plays its unlock
static UnlockBoxHold gUnlockBoxHold;            // the career boxes' 1.5 s hold
static FixedSimpleArray<EvCupBar*, 5> gCupBars;      // every live cup bar (EvCupBar)
static char gEvPathCupHelp[100];                // the selected cup's help text
static FixedSimpleArray<EvEventBar*, 5> gEventBars;  // the event browser's events
static char sBrowseTitle[32];                 // the browsed event's track name (written, never read)
static char sBrowseDesc[32];                  // its course name, for #course_name
static char sBrowseBest[20];                  // its best time, for #best_time

namespace {

// A cup on the event path screen (0xD0 bytes): shows the cup's icon, its progress and a star per event. It stays where
// the layout puts it (LogoMover only jumps it to its own place). Every live marker is listed in gCupBars.
class EvCupBar : public LogoMover {
public:
    // The cup screens start each bar with no cup, progress text or icon
    // name. Construction adds it to gCupBars and destruction removes it.
    EvCupBar(void) : LogoMover(0.25f) {
        cup = 0;
        still = 0;
        style = 0;
        progress[0] = 0;
        gCupBars.Push(this);
        iconFile[0] = 0;
        frame = 0;
    }
    // Clears gSelectedCupBar if it points here, then removes this bar from gCupBars.
    virtual ~EvCupBar(void) {
        if (gSelectedCupBar == this) {
            gSelectedCupBar = 0;
        }
        gCupBars.Remove(this);
    }
    virtual void Enter(void);
    virtual void Update(void);
    virtual void Draw(void);

    // Menu slot: the bonus slot (5) or the place in the registry.
    int Slot(void) const { return still ? 5 : gCupBars.Find(this); }

    // Shows bracket c; with `still` (s) the bar skips the LogoMover steps and takes slot 5.
    void SetCup(IBracket* c, u8 s) {
        cup = c;
        still = s;
        for (int i = 0; i < cup->Count(); i++) {
            fill[i] = cup->Get(i)->Passed() ? 1.0f : 0.0f;
        }
        perfect = cup->AllDone();
    }

    // Returns the assigned bracket. The fifth bar has none on tier 0 (easy): Diamond needs medium (tier 1) or above.
    IBracket* Cup(void) const { return cup; }

    // The bracket this bar shows; 0 for none.
    IBracket* cup;    // offset 0x60
    u8 still;          // offset 0x64: no LogoMover steps, slot 5
    // Fades 0 to 1 in 0.1 s while selected and back otherwise; only Update itself reads it.
    f32 timer;         // offset 0x68
    // x position kept by Enter; never read.
    s32 baseX;           // offset 0x6C
    // Int of the menu item cup_bar_N: 6 while selected, else 7; 0 until first refreshed.
    s32 style;         // offset 0x70
    char progress[10]; // offset 0x74: "passed/total" events
    char iconFile[50]; // offset 0x7E: icon file
    s32 frame;         // offset 0xB0: icon frame
    f32 fill[5];       // offset 0xB4: star fill per event
    u8 padC8[4];       // offset 0xC8
    // cup->AllDone() as last seen: shows UI group 21 + Slot(); turning 1 starts the "cup_perfected" anime.
    u8 perfect;        // offset 0xCC
    // Set by RefreshCup: 1 while the cup is open and either not all done or "cup_perfected" plays; Draw needs it.
    u8 showStars;      // offset 0xCD
};

// An event of the event screen: slides 27 to the left in 0.1 s while it is the current one (by jumps; it never eases);
// shows "best/pass" and the best grade and plays the passed / perfected / grade-up animations when they change.
// Every live bar is listed in gEventBars.
class EvEventBar : public LogoMover {
public:
    EvEventBar(void);
    virtual ~EvEventBar(void);
    // Stores the contest pointer before resetting the event bar's display from it.
    void SetContest(IContest* c) {
        contest = c;
        Reset();
    }
    void Reset(void);
    virtual void Enter(void);
    virtual void Update(void);

    // The event shown (the ScoreAccumulator while its score counts up); 0 for an empty bar.
    IContest* contest;  // offset 0x60
    f32 slide;           // offset 0x64: 0 in place, 1 slid out
    // x kept by Enter; Update slides the bar up to 27 left of it.
    s32 baseX;           // offset 0x68
    char text[30];       // offset 0x6C: "best/pass"
    char grade[10];      // offset 0x8A: best grade's name
    // Int of the menu item event_bar_N: 1 for the selected bar, else 0.
    s32 current;         // offset 0x94
    // contest->Passed() as last seen: shows UI group 11 + bar index; turning 1 plays "event_passed_".
    u8 passed;           // offset 0x98
    // contest->Done() as last seen: shows UI group 21 + bar index; turning 1 plays "event_perfected_".
    u8 perfected;        // offset 0x99
    // Int of the menu item event_grade_N: 1 once passed, else 0.
    s32 unlocked;        // offset 0x9C
};

}  // namespace

// Makes cup bar i the selected one (none when out of range) and copies its help text.
static inline void SelectCup(int i) {
    gEvPathCupHelp[0] = 0;
    if (i >= 0 && i < gCupBars.count) {
        EvCupBar* cup_bar = gCupBars[i];
        gSelectedCupBar = cup_bar;
        if (cup_bar && cup_bar->Cup()) {
            SafeStrCopy(gEvPathCupHelp, cup_bar->cup->Text(), 100);
        }
    } else {
        gSelectedCupBar = 0;
    }
}

// Loads the screen's images, fonts and sounds.
void LoadEvPathUIObjects(void) {
    gEventPathObjects = CreateUIObjects();
    gEventPathObjects->AddImage("meter_unlockable", "ep_ticker.art", 4);
    gEventPathObjects->AddImage("meter_minor", "ep_ticker.art", 3);
    gEventPathObjects->AddImage("meter_major", "ep_ticker.art", 1);
    gEventPathObjects->AddImage("meter_tick", "ep_ticker.art", 2);
    gEventPathObjects->AddImage("meter_finger", "ep_ticker.art", 4);
    gEventPathObjects->AddImage(GetEventTypeName(kEventZone), "event_icons.art", 1);
    gEventPathObjects->AddImage(GetEventTypeName(kEventExcite), "event_icons.art", 2);
    gEventPathObjects->AddImage("Time Attack", "event_icons.art", 1);
    gEventPathObjects->AddImage("bronze", "ep_cupicon1.art", 0);
    gEventPathObjects->AddImage("silver", "ep_cupicon1.art", 1);
    gEventPathObjects->AddImage("gold", "ep_cupicon1.art", 2);
    gEventPathObjects->AddImage("platinum", "ep_cupicon1.art", 3);
    gEventPathObjects->AddImage("diamond", "ep_cupicon1.art", 4);
    gEventPathObjects->AddImage("cup_star", "ep_cupicon1.art", 5);
    gEventPathObjects->AddImage("star_small_empty", "star_ab.art", 1);
    gEventPathObjects->AddImage("star_small_full", "star_ab.art", 0);
    gEventPathObjects->AddImage("silver_unlock", "cup_unlk1.art", 0);
    gEventPathObjects->AddImage("gold_unlock", "cup_unlk1.art", 1);
    gEventPathObjects->AddImage("platinum_unlock", "cup_unlk2.art", 0);
    gEventPathObjects->AddImage("diamond_unlock", "cup_unlk2.art", 1);
    gEventPathObjects->AddImage("nocup_unlock", "bar5.art", 6);
    gEventPathObjects->AddFont("normal", "uifnt.gtx");
    gEventPathObjects->AddFont("outline", "uifnt_o.gtx");
    gEventPathObjects->AddSound("scoreup_tally", "a_tally.sfx", 1);
    gEventPathObjects->AddSound("scoreup_gradeup", "a_grade1.sfx", 0);
    gEventPathObjects->AddSound("scoreup_AAA", "a_grade2.sfx", 0);
    gEventPathObjects->AddSound("scoreup_passevent", "a_starfill.sfx", 0);
    gEventPathObjects->AddSound("scoreup_perfectevent", "a_starfill.sfx", 0);
    gEventPathObjects->AddSound("passed_cup", "a_cheerhit.sfx", 0);
    gEventPathObjects->AddSound("passed_career", "a_grade1.sfx", 0);
    gEventPathObjects->AddSound("unlocked_career", "a_levelup.sfx", 0);
}

// Deletes the event path UI objects and clears their global pointer.
void FreeEvPathUIObjects(void) {
    delete gEventPathObjects;
    gEventPathObjects = 0;
}

// Provides the shared career screen images, fonts and sounds while the path assets are loaded.
UIObjectsImpl* GetEvPathUIObjects(void) { return gEventPathObjects; }


// A box for a car unlock or rank up (ep_unlock.lyt). Never shown: its only caller, ShowPassedUnlocks, needs
// ScoreTally::unlocks, which is always 0.
void ShowUnlockableMessage(const char* title, const char* message) {
    MenuItem items[] = {
        CaptionItem("#title", title, 0),
        CaptionItem("#message", message, 0),
        MenuItem(kKeyEnter, kUIDialogOk),
        sMenuEnd,
    };
    MenuDesc desc = {"ep_unlock.lyt", 0, 0, 0, 0};
    desc.items = items;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Marks the event path screen shown only for phase 2, then advances the UI animation.
void EvPathFade(int which, f32* out, f32 t) {
    gEvPathScreenShown = which == 2;
    UiAnimeTick(which, out, t);
}

// Once the career screen is shown, this poll requests the unlock sound once
// per dialog, even if the sound is missing. It always returns zero.
int CheckCareerUnlockSound(void) {
    if (!gCareerUnlockSoundPlayed && gEvPathScreenShown) {
        gCareerUnlockSoundPlayed = 1;
        GetEvPathUIObjects()->PlaySound("unlocked_career");
    }
    return 0;
}


// Per-difficulty (excite, super, mirror) names and art.
static inline const char* NewModeLayout(int difficulty) {
    const char* names[3] = {"newmode1.lyt", "newmode2.lyt", "newmode3.lyt"};
    return names[difficulty];
}

// Selects the EXCITE, SUPER or MIRROR event title key by difficulty index.
static inline const char* EventTitle(int difficulty) {
    const char* names[3] = {"EventPath:EXCITE_EVENT", "EventPath:SUPER_EVENT", "EventPath:MIRROR_EVENT"};
    return names[difficulty];
}

// Selects the EXCITE, SUPER or MIRROR cup title key by difficulty index.
static inline const char* CupTitle(int difficulty) {
    const char* names[3] = {"EventPath:EXCITE_CUP", "EventPath:SUPER_CUP", "EventPath:MIRROR_CUP"};
    return names[difficulty];
}

// Returns the bottom bar art filename for difficulty 0, 1 or 2, respectively using suffix e, s or m.
static inline const char* BarBottom(int difficulty) {
    const char* names[3] = {"bar4_bot_e.art", "bar4_bot_s.art", "bar4_bot_m.art"};
    return names[difficulty];
}

// Returns the top bar art filename for difficulty 0, 1 or 2, respectively using suffix e, s or m.
static inline const char* BarTop(int difficulty) {
    const char* names[3] = {"bar4_top_e.art", "bar4_top_s.art", "bar4_top_m.art"};
    return names[difficulty];
}

enum CareerLevel { CAREER_EXCITE, CAREER_SUPER, CAREER_MIRROR };

// The all-S box (CAREER_DIFFICULTY_N_UNLOCKED, newmodeN.lyt): N 1 "You have unlocked Super Excite!", 2 "... Mirror!",
// 3 "You have completed Mirror with an S!".
void ShowCareerDifficultyUnlocked(int level) {
    char buf[100];
    SafeSprintf(buf, 100, "EventPath:CAREER_DIFFICULTY_%d_UNLOCKED", level);
    CareerLevel index = (CareerLevel)(level - 1);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &gUnlockBoxHold, 0, 0),
        CaptionItem("title", GetLocalizedString("EventPath:CONGRATULATIONS"), 0),
        CaptionItem("message", GetLocalizedString(buf), 0),
        MenuItem(kKeyEnter, kUIDialogOk),
        MenuItem(EvPathFade),
        sMenuEnd,
    };
    // Install the dynamic layout and items.
    MenuDesc desc = {0, 0, (int (*)(int*))CheckCareerUnlockSound, 0, 0};
    desc.layout = NewModeLayout(index);
    desc.items = items;
    gEvPathScreenShown = 0;
    gCareerUnlockSoundPlayed = 0;
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// The score being counted up.
struct ScoreTally {
    // The old best score, where the count starts.
    s32 from;   // offset 0x0
    // The new best score, where it stops.
    s32 to;     // offset 0x4
    f32 rate;   // offset 0x8: points per second
    u8 unlocks; // offset 0xC: announce unlocks passed on the way (never set: always 0)
    f32 acc;    // offset 0x10: counted so far

    // Stores the score range, clears unlocks and starts the rate at 30.
    ScoreTally(int from, int to) {
        this->from = from;
        this->to = to;
        unlocks = 0;
        rate = 30.0f;
    }
    // Empty destructor for the tally allocated on a score increase and deleted when the event screen closes.
    ~ScoreTally(void) {}

    // The current value, at most the target.
    s32 Value(void) const {
        s32 m = to;
        s32 v = (s32)((f32)from + acc);
        return MinI(v, m);
    }
};

namespace {
// The finished event's score while it counts up (menu item type 5 through its UICustomControl part at +4). It
// stands in for the event on the bracket screen, reporting the counted value as the best; queued animations
// (add_anim_to_wait_for) are waited for before the follow-up boxes.
class ScoreAccumulator : public IContest, public UICustomControl {
public:
    // ShowCupEventScreen constructs this control, publishing gScoreAccumulator,
    // setting sel and next to -1 and clearing all tally, cup and unlock flags.
    ScoreAccumulator(void) {
        gScoreAccumulator = this;
        inner = 0;
        tally = 0;
        sel = -1;
        next = -1;
        showCup = 0;
        nextCup = 0;
        cup = 0;
        showUnlock = 0;
        unlockLevel = 0;
        quit = 0;
    }
    // Clears the global score accumulator pointer before deleting this accumulator's tally.
    virtual ~ScoreAccumulator(void) {
        gScoreAccumulator = 0;
        delete tally;
    }

    // Keeps the original track title on the event bar while its improved score counts up.
    virtual const char* TrackName(void) const { return inner->TrackName(); }
    // Unused on the tally screen. Would return the underlying event's internal name.
    virtual const char* Name(void) const { return inner->Name(); }
    // Unused tally lookup for the wrapped contest's event type name.
    virtual const char* TypeName(void) const { return inner->TypeName(); }
    // Would supply the event type's display label, which the score tally never requests.
    virtual const char* TypeDisplayName(void) const { return inner->TypeDisplayName(); }
    // Forwards the improved event's friendly name to #course_name. The bar gets its track title separately.
    virtual const char* FriendlyName(void) const { return inner->FriendlyName(); }
    // Keeps the event ID for the map and best time during counting. Records need a selected bar after the tally.
    virtual int EventId(void) { return inner->EventId(); }
    // Uses the original difficulty for the best time and, once the screen is shown and a bar selected, for records.
    virtual int Difficulty(void) { return inner->Difficulty(); }
    virtual int Best(void) const;
    // Grades the tally's current score, capped at the new best. Enter can jump straight to that score.
    virtual int BestGrade(void) { return GradeOf(Best()); }
    // Applies the original contest's grade table to a score supplied by the tally.
    virtual int GradeOf(int score) { return inner->GradeOf(score); }
    // Unused lookup of a particular grade's score threshold on the wrapped contest.
    virtual int Threshold(int grade) { return inner->Threshold(grade); }
    // Unused on the improved event bar. Would return the passing grade index.
    virtual int Passing(void) { return inner->Passing(); }
    // Gets the fixed score needed to pass, used both in the bar text and to test the running total.
    virtual int PassScore(void) { return inner->PassScore(); }
    // Tests whether the current best score, including any tally in progress, has reached the contest's pass score.
    virtual int Passed(void) {
        int pass_score = PassScore();
        return pass_score <= Best();
    }
    // Unused contest availability query during score counting. Would return the original contest's open flag.
    virtual int Open(void) { return inner->Open(); }
    // Returns true once the current best score reaches the top grade threshold, even during a tally.
    virtual int Done(void) {
        int top_grade_score = TopGradeScore();
        return top_grade_score <= Best();
    }
    // Supplies the first nonnegative grade threshold cached at load. The tally counts equality as done.
    virtual int TopGradeScore(void) { return inner->TopGradeScore(); }
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);

    // The event whose score is being counted; IContest calls are forwarded to it, with Best from the tally.
    IContest* inner;          // offset 0x1C
    // 0 unless the best score went up; Update then does nothing.
    ScoreTally* tally;         // offset 0x20
    // Index of the bar being counted; Update selects it only if next is below 0.
    s32 sel;                   // offset 0x24
    // Set by Enter from Passed(); never read.
    u8 passedAtStart;          // offset 0x28
    // 1 once the count reaches its target (at once with no tally); Key can jump there before that.
    u8 counted;                // offset 0x29
    // 1 once Update, after the count, has selected a bar and opened the boxes.
    u8 shown;                  // offset 0x2A
    u8 showCup;                // offset 0x2B: then the cup-completed box
    // The cup just completed, for the cup-completed box.
    IBracket* cup;            // offset 0x2C
    // The next cup on the path, 0 after the last.
    IBracket* nextCup;        // offset 0x30
    u8 showUnlock;             // offset 0x34: then the career challenge box (never set: always 0)
    // Only 0; read only when showUnlock is set, which never happens.
    s32 unlockLevel;           // offset 0x38
    u8 quit;                   // offset 0x3C: then leave the screen
    // Special UI animes started during the count; Update waits for them before going on.
    FixedSimpleArray<AnimName, 10> anims;  // offset 0x40
    // Seconds AnimsBusy still waits after the last anime ends; 1 while one plays.
    f32 wait;                  // offset 0x178
    s32 next;                  // offset 0x17C: event to select afterwards
    int AnimsBusy(void);
};
}

// The "Challenge!!" box: "Now, complete all courses with an S to unlock" tier N (1 Super Excite, 2 Mirror).
// BrowseCareerEvent shows it once every cup of Excite or Super Excite is newly passed, unless every event also hit S.
void ShowCareerChallengeMessage(int difficulty) {
    char buf[100];
    SafeSprintf(buf, 100, "EventPath:CAREER_DIFFICULTY_%d_UNLOCK_INSTRUCTIONS", difficulty);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &gUnlockBoxHold, 0, 0),
        CaptionItem("title", GetLocalizedString("EventPath:CHALLENGE"), 0),
        CaptionItem("message", GetLocalizedString(buf), 0),
        MenuItem(kKeyEnter, kUIDialogOk),
        sMenuEnd,
    };
    MenuDesc desc = {"unlock_crr_chal.lyt", 0, 0, 0, 0};
    desc.items = items;
    GetEvPathUIObjects()->PlaySound("passed_career");
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

s32 gEvPathTrackMapEvent = -1;  // the browsed event's id (trackmap), -1 for none


// Key sequences on the path screens (left/right twice; left, left, right, right). Unused.
static inline int TapLeftRight(void) {
    u16 keys[5] = {kKeyLeft, kKeyRight, kKeyLeft, kKeyRight, 0};
    return MatchKeySequence(keys);
}

// Unused path helper. Tests the last four keys for Left, Left, Right, Right.
static inline int TapLeftLeftRightRight(void) {
    u16 keys[5] = {kKeyLeft, kKeyLeft, kKeyRight, kKeyRight, 0};
    return MatchKeySequence(keys);
}

// Queues animation name for ShowCupEventScreen's ScoreAccumulator to wait for before its bar selection and follow-up
// boxes; nothing is queued when that screen is not open (gScoreAccumulator 0) or 10 are queued.
void add_anim_to_wait_for(const char* name) {
    ScoreAccumulator* l = gScoreAccumulator;
    if (!l) {
        return;
    }
    SimpleArray<AnimName>* anims = &l->anims;
    if (anims->HasRoom()) {
        SafeStrCopy(anims->Add()->name, name, 30);
        return;
    }
    DebugPrint("add_anim_to_wait_for: can't add, there are %d already!", anims->Count());
}


// "Cup completed" box: with a next cup, "You can now play in the <next> Cup!" and that cup's marker; after the last
// cup, "You have passed the <cup> Cup!" or, all at S, "You have completed" it. Art: <next>_unlock, else <cup>_unlock.
void ShowCupCompletionScreen(IBracket* cup, IBracket* next) {
    char msg[100];
    if (next) {
        SafeSprintf(msg, 100, "EventPath:%s_COMPLETED", cup->Id());
    } else if (cup && cup->AllDone()) {
        SafeSprintf(msg, 100, "EventPath:%s_COMPLETED_NONEXT_PERFECTED", cup->Id());
    } else {
        SafeSprintf(msg, 100, "EventPath:%s_COMPLETED_NONEXT_PASSED", cup->Id());
    }
    Window* shown = GetActiveWidgetWindow();
    if (shown) {
        UIHideGroup(kUIGroupBehindPopup);
    }
    EvCupBar bar;
    if (next) {
        bar.SetCup(next, 1);
    }
    char unlock[100] = "nocup_unlock";
    if (next) {
        SafeSprintf(unlock, 100, "%s_unlock", next->Id());
    } else {
        SafeSprintf(unlock, 100, "%s_unlock", cup->Id());
    }
    const char* file = GetEvPathUIObjects()->GetFile(unlock);
    int frame = GetEvPathUIObjects()->GetFrame(unlock);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &gUnlockBoxHold, 0, 0),
        CaptionItem("bg_image", file, 0),
        MenuItem("bg_image", UIMAP_INT, &frame, 0, 0),
        MenuItem("path", UIMAP_CONTROL, &bar, 0, 0),
        CaptionItem("cup_name", bar.cup ? bar.cup->Name() : "", 0),
        CaptionItem("cup_icon", bar.iconFile, 0),
        MenuItem("cup_icon", UIMAP_INT, &bar.frame, 0, 0),
        CaptionItem("title", GetLocalizedString("EventPath:CONGRATULATIONS"), 0),
        CaptionItem("message", GetLocalizedString(msg), 0),
        MenuItem(kKeyEnter, kUIDialogOk),
        sMenuEnd,
    };
    MenuDesc desc = {"ep_completecup.lyt", 0, 0, 0, 0};
    desc.items = items;
    gEventPathObjects->PlaySound("passed_cup");
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (shown) {
        UIShowGroup(kUIGroupBehindPopup);
    }
}

int CanLeaveCupScreen(int);
int ConfirmCup(int);
int SelectUngatedCup(int);
int SelectGatedCup(int);
int SelectNextCupOfSameState(int);
int SelectPrevCupOfSameState(int);
void PlaySlotUnlockAnimation(void);

// A path's cup screen: a marker per cup (at most five) with its name and progress, coloured and titled for
// the path's difficulty. Returns 1 with the picked cup in *sel, 0 when backed out.

int ShowCupSelectionScreen(s32* sel, IPath* path) {
    int diff = path->Get(0)->Difficulty();
    CareerLevel level = (CareerLevel)diff;
    EvCupBar bars[5];
    int count = path->Count();
    int n = MinI(count, 5);
    // Set up one cup bar per cup in the path (at most five).
    for (int i = 0; i < n; i++) {
        bars[i].SetCup(path->Get(i), 0);
    }
    MenuItem items[] = {
        MenuItem(PlaySlotUnlockAnimation),
        CaptionItem("cup_help", gEvPathCupHelp, 0),
        MenuItem("path_1", UIMAP_CONTROL, &bars[0], 0, 0),
        MenuItem("cup_bar_1", UIMAP_INT, &bars[0].style, 0, 0),
        CaptionItem("cup_name_1", bars[0].cup ? bars[0].cup->Name() : "", 0),
        CaptionItem("cup_events_passed_1", bars[0].progress, 0),
        MenuItem("path_2", UIMAP_CONTROL, &bars[1], 0, 0),
        MenuItem("cup_bar_2", UIMAP_INT, &bars[1].style, 0, 0),
        CaptionItem("cup_name_2", bars[1].cup ? bars[1].cup->Name() : "", 0),
        CaptionItem("cup_events_passed_2", bars[1].progress, 0),
        MenuItem("path_3", UIMAP_CONTROL, &bars[2], 0, 0),
        MenuItem("cup_bar_3", UIMAP_INT, &bars[2].style, 0, 0),
        CaptionItem("cup_name_3", bars[2].cup ? bars[2].cup->Name() : "", 0),
        CaptionItem("cup_events_passed_3", bars[2].progress, 0),
        MenuItem("path_4", UIMAP_CONTROL, &bars[3], 0, 0),
        MenuItem("cup_bar_4", UIMAP_INT, &bars[3].style, 0, 0),
        CaptionItem("cup_name_4", bars[3].cup ? bars[3].cup->Name() : "", 0),
        CaptionItem("cup_events_passed_4", bars[3].progress, 0),
        MenuItem("path_5", UIMAP_CONTROL, &bars[4], 0, 0),
        MenuItem("cup_bar_5", UIMAP_INT, &bars[4].style, 0, 0),
        CaptionItem("cup_name_5", bars[4].cup ? bars[4].cup->Name() : "", 0),
        CaptionItem("cup_events_passed_5", bars[4].progress, 0),
        CaptionItem("#bar4_top_color", BarTop(level), 0),
        CaptionItem("#bar4_bot_color", BarBottom(level), 0),
        CaptionItem("#screen_title", GetLocalizedString(CupTitle(level)), 0),
        MenuItem(kKeyLeft, 0, SelectPrevCupOfSameState),
        MenuItem(kKeyRight, 0, SelectNextCupOfSameState),
        MenuItem(kKeyDown, 0, SelectGatedCup),
        MenuItem(kKeyUp, 0, SelectUngatedCup),
        MenuItem(kKeyEnter, -2, ConfirmCup),
        MenuItem(kKeyEscape, -1, CanLeaveCupScreen),
        MenuItem(EvPathFade),
        sMenuEnd,
    };
    MenuDesc desc = {"ep_chcup.lyt", 0, PollFrontEndSelectionMenu, 0, 0};
    desc.items = items;
    // Highlight or advance to the next cup, run the dialog, and reset temporary cup-bar globals.
    if (gAdvanceToNextCup) {
        gAdvanceToNextCup = 0;
        SelectCup(*sel);
        if (*sel < path->Count() - 1) {
            (*sel)++;
            gNextCupBar = &bars[*sel];
        }
    } else {
        SelectCup(*sel);
    }
    int picked = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
    if (picked) {
        *sel = gCupBars.Find(gSelectedCupBar);
    }
    gSelectedCupBar = 0;
    gCupBars.count = 0;
    gLastUngatedCupBar = 0;
    gLastGatedCupBar = 0;
    gEvPathCupHelp[0] = 0;
    gNextCupBar = 0;
    return picked;
}

// UIHotKey::HandleKey lets Escape leave cup selection only with a selected
// cup bar. Otherwise it suppresses the key sound.
int CanLeaveCupScreen(int) {
    if (gSelectedCupBar == 0) {
        SuppressKeySound();
        return 0;
    }
    return 1;
}

// Moves the cursor to the current cup's slot; returns whether it is selectable.
int ConfirmCup(int) {
    int i = gCupBars.Find(gSelectedCupBar);
    if (i >= 0) {
        int ok;
        EvCupBar* cup_bar = gCupBars[i];
        ok = cup_bar->Cup() && (IsUnlockAll() || cup_bar->cup->Open());
        if (ok) {
            int idx = gSelectedCupBar->Slot();
            char buf[0x1E];
            SafeSprintf(buf, 0x1E, "select_%d", idx + 1);
            StartSpecialUiAnime(buf);
            return 1;
        }
        SuppressKeySound();
        PlayUISound(kUISoundError);
        return 0;
    }
    SuppressKeySound();
    return 0;
}



// From a gated cup (one that needs a minimum difficulty), goes back to the ungated cup selected last, or the first.
int SelectUngatedCup(int) {
    EvCupBar* cur = gSelectedCupBar;
    if (cur && cur->Cup() && cur->cup->Gated()) {
        gLastGatedCupBar = gSelectedCupBar;
        if (!gLastUngatedCupBar) {
            for (int i = 0; i < gCupBars.count; i++) {
                EvCupBar* cup_bar = gCupBars[i];
                if (cup_bar->cup && !cup_bar->cup->Gated()) {
                    gLastUngatedCupBar = cup_bar;
                    break;
                }
            }
        }
        if (gLastUngatedCupBar) {
            SelectCup(gCupBars.Find(gLastUngatedCupBar));
        }
    }
    return 0;
}


// From an ungated cup, goes to the gated cup selected last, or the first.
int SelectGatedCup(int) {
    EvCupBar* cur = gSelectedCupBar;
    if (cur && cur->Cup() && !cur->cup->Gated()) {
        gLastUngatedCupBar = gSelectedCupBar;
        if (!gLastGatedCupBar) {
            for (int i = 0; i < gCupBars.count; i++) {
                EvCupBar* cup_bar = gCupBars[i];
                if (cup_bar->cup && cup_bar->cup->Gated()) {
                    gLastGatedCupBar = cup_bar;
                    break;
                }
            }
        }
        if (gLastGatedCupBar) {
            SelectCup(gCupBars.Find(gLastGatedCupBar));
        }
    }
    return 0;
}

// Next cup in the same state (gated or not) as the current one.
int SelectNextCupOfSameState(int) {
    if (gSelectedCupBar) {
        int i = gCupBars.Find(gSelectedCupBar);
        EvCupBar* cur = gCupBars[i];
        if (cur->Cup()) {
            u32 gated = cur->cup->Gated();
            int k;
            for (k = i + 1; k < gCupBars.count; k++) {
                EvCupBar* cup_bar = gCupBars[k];
                IBracket* c = cup_bar->Cup();
                if (c && c->Gated() == gated) {
                    break;
                }
            }
            if (k < gCupBars.count) {
                SelectCup(k);
            }
        }
    } else {
        SuppressKeySound();
    }
    return 0;
}

// Previous cup in the same state (gated or not) as the current one.
int SelectPrevCupOfSameState(int) {
    if (gSelectedCupBar) {
        int i = gCupBars.Find(gSelectedCupBar);
        EvCupBar* cur = gCupBars[i];
        if (cur->Cup()) {
            u32 gated = cur->cup->Gated();
            int k;
            for (k = i - 1; k >= 0; k--) {
                EvCupBar* cup_bar = gCupBars[k];
                IBracket* c = cup_bar->Cup();
                if (c && c->Gated() == gated) {
                    break;
                }
            }
            if (k >= 0) {
                SelectCup(k);
            }
        }
    } else {
        SuppressKeySound();
    }
    return 0;
}



// Plays the "back to slot" animation, then the unlock animation for the newly opened cup.
void PlaySlotUnlockAnimation(void) {
    if (gCupBars.Find(gSelectedCupBar) >= 0 && IsUiAnimeForward()) {
        char buf[0x1E];
        SafeSprintf(buf, 0x1E, "back_select_%d", gSelectedCupBar->Slot() + 1);
        StartSpecialUiAnime(buf);
    }
    EvCupBar* next = gNextCupBar;
    if (next) {
        gSelectedCupBar = 0;
        char buf[0x1E];
        SafeSprintf(buf, 0x1E, "unlock_%d", next->Slot() + 1);
        StartSpecialUiAnime(buf);
    }
}




// Fills in the track title, description and best time of an event bar, or clears them for 0.
static inline void ShowBar(EvEventBar* bar) {
    if (bar) {
        SafeStrCopy(sBrowseTitle, bar->contest->TrackName(), 32);
        SafeStrCopy(sBrowseDesc, bar->contest->FriendlyName(), 32);
        RealStatistic best(IdentGetCurrentSlot(), kStatRaceTime, bar->contest->EventId(), bar->contest->Difficulty());
        if (best.HasValue()) {
            FormatTime(sBrowseBest, 20, 3, best.GetValue());
        } else {
            SafeStrCopy(sBrowseBest, GetLocalizedString("EventPath:NO_BEST_TIME"), 20);
        }
        gEvPathTrackMapEvent = bar->contest->EventId();
    } else {
        sBrowseDesc[0] = 0;
        sBrowseTitle[0] = 0;
        gEvPathTrackMapEvent = -1;
    }
}

// Shows the details of event bar i; when select is true it also becomes the current bar.
static inline void SelectBar(int i, bool select = true) {
    if (select) {
        if (i >= 0 && i < gEventBars.Count() && gEventBars[i]->contest) {
            gSelectedEventBar = gEventBars[i];
        } else {
            gSelectedEventBar = 0;
        }
    }
    if (i >= 0 && i < gEventBars.Count() && gEventBars[i]->contest) {
        ShowBar(gEventBars[i]);
    } else {
        ShowBar(0);
    }
}



namespace {

// The bar's caption without animations: "best/pass", whether it is passed, its best grade. `pass + 1` skips the control
// byte 1 FormatIntegerBuffer puts first (locale.cpp, as for unit names there), so the caption keeps only the best's.
inline void EvEventBar::Reset(void) {
    if (contest) {
        FormatIntegerBuffer(text, 30, contest->Best());
        StrNCat(text, "/", 30);
        char pass[20];
        FormatIntegerBuffer(pass, 20, contest->PassScore());
        StrNCat(text, pass + 1, 30);
        if (contest->Passed()) {
            unlocked = 1;
        } else {
            unlocked = 0;
        }
        int grade_index = contest->BestGrade();
        if (grade_index >= 0 && grade_index < 5) {
            SafeStrCopy(grade, GetGradeDisplayName(grade_index), 10);
        }
        current = this == gSelectedEventBar;
    } else {
        text[0] = 0;
        grade[0] = 0;
        current = 0;
        passed = 0;
        perfected = 0;
    }
}

// Registers the bar in gEventBars with no contest, then resets its text, grade and status flags.
inline EvEventBar::EvEventBar(void) : LogoMover(0.2f, 1) {
    contest = 0;
    gEventBars.Push(this);
    Reset();
}

// Clears gSelectedEventBar if it points here, then removes this bar from gEventBars.
inline EvEventBar::~EvEventBar(void) {
    if (gSelectedEventBar == this) {
        gSelectedEventBar = 0;
    }
    gEventBars.Remove(this);
}

// The bracket as the event screen shows it: event `index` is replaced by the score accumulator while it counts.
class BracketView : public IBracket {
public:
    // Starts the cup view with no bracket. The event screen supplies the bracket and replacement slot.
    BracketView(void) : br(0) {}

    // Supplies the original cup name for the event screen caption even when one score is being counted up.
    virtual const char* Name(void) { return br->Name(); }
    // Uses the wrapped bracket's ID to find the cup icon and its frame.
    virtual const char* Id(void) { return br->Id(); }
    // Unused view method. Would return the cup difficulty already read directly by the event screen.
    virtual int Difficulty(void) { return br->Difficulty(); }
    // Keeps the cup's original event count when the score tally replaces one entry for progress checks.
    virtual int Count(void) { return br->Count(); }
    // Six callers, all in evpath.cpp. The stand-in replaces the original contest
    // only at its assigned index. Other lookups go to the bracket.
    virtual IContest* Get(int i) {
        IContest* r = stand;
        if (r && i == index) {
            return r;
        }
        return br->Get(i);
    }
    // Unused: the event screen checks each event separately. This cup test would require every event to pass.
    // While an improved score counts up, the test would use the running tally for that event.
    virtual int Passed(void) {
        for (int i = 0; i < Count(); i++) {
            if (!Get(i)->Passed()) {
                return 0;
            }
        }
        return 1;
    }
    // Passes the cup's existing open state to its bar while tally progress changes.
    virtual int Open(void) { return br->Open(); }
    // EvCupBar sets its perfect flag from the Done state of all contests in the view, including any substitute.
    virtual int AllDone(void) {
        for (int i = 0; i < Count(); i++) {
            if (!Get(i)->Done()) {
                return 0;
            }
        }
        return 1;
    }
    // Unused in the event picker. Would report the original cup's gate status for navigation between cups.
    virtual int Gated(void) { return br->Gated(); }
    // Unused help lookup on the event screen's fixed cup. Would return the wrapped bracket's text.
    virtual const char* Text(void) { return br->Text(); }

    // The real bracket behind this view.
    IBracket* br;     // offset 0x4
    // The ScoreAccumulator that stands in for event index; 0 when no score went up.
    IContest* stand;  // offset 0x8
    // Its place in the cup; -1 when no score went up.
    s32 index;         // offset 0xC
};

}  // namespace




int ShowSelectedEventRecords(int);
int CanLeaveEventScreen(int);
int CheckContestEvent(int);
int SelectNextEventBar(int);
int SelectPreviousEventBar(int);

// The improved event counts up from its old best.
static inline void StartTally(ScoreAccumulator& acc, IContest* contest, int delta) {
    if (delta > 0) {
        int best = contest->Best();
        ScoreTally* t = new ("ScoreAccumulator") ScoreTally(best - delta, best);
        acc.tally = t;
        t->acc = 0.0f;
    }
}

// The cup's event screen: a bar per event (at most five) with best/pass and grade, the cup's marker, the selected
// event's course name, best time and map. A better best counts up first; then res->newly[2] (cup passed), [4] (all
// cups) or [5] (all events at S) closes it. Returns 1 when an event was picked; *event gets the bar's index.
int ShowCupEventScreen(s32* event, IBracket* br, const CareerResult* res, IPath* path) {
    int diff = br->Difficulty();
    ScoreAccumulator acc;
    // Flag auto-exit and cup advancement when a newly earned cup or unlock triggers.
    if (res->newly[2]) {
        int i;
        for (i = 0; i < path->Count(); i++) {
            if (path->Get(i) == br) {
                break;
            }
        }
        IBracket* next = i < path->Count() - 1 ? path->Get(i + 1) : 0;
        acc.cup = br;
        acc.nextCup = next;
        acc.showCup = 1;
        acc.quit = 1;
        gAdvanceToNextCup = next != 0;
    }
    if (res->newly[4]) {
        acc.quit = 1;
    }
    if (res->newly[5]) {
        acc.quit = 1;
    }
    EvEventBar bars[5];
    int count = br->Count();
    int n = MinI(count, 5);
    DynoTex maps(n, GetDifficultyBool("mirror_mode", br->Difficulty(), -1));
    int start = -1;
    int cur = *event;
    // After a better score, test Done for a passed cup and Passed otherwise before advancing
    if (res->improved) {
        int done;
        if (br->Passed()) {
            done = br->Get(cur)->Done();
        } else {
            done = br->Get(cur)->Passed();
        }
        if (done && cur < n - 1) {
            cur++;
        }
    }
    // Populate up to five event bars, attach the score tally to an improved event, and queue track maps.
    for (int i = 0; i < n; i++) {
        IContest* c = br->Get(i);
        if (res->improved && c->EventId() == res->event) {
            start = i;
            acc.inner = c;
            acc.sel = i;
            StartTally(acc, c, res->delta);
            acc.next = cur;
            bars[i].SetContest(&acc);
        } else {
            bars[i].SetContest(c);
        }
        char file[33];
        const char* name = (GetEvent(c->EventId())->node)->GetValue("name");
        const char* prefix = "career_";
        if (!strncmp(name, prefix, strlen(prefix))) {
            name += strlen(prefix);
        }
        SafeSprintf(file, 33, "/%s.tex", name);
        maps.Add(c->EventId(), file);
    }
    BracketView view;
    view.stand = res->improved ? &acc : 0;
    view.index = start;
    view.br = br;
    EvCupBar cup;
    cup.SetCup(&view, 1);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, (UICustomControl*)&acc, 0, 0),
        MenuItem("path_1", UIMAP_CONTROL, &cup, 0, 0),
        CaptionItem("cup_name_1", cup.cup ? cup.cup->Name() : "", 0),
        CaptionItem("cup_events_passed_1", cup.progress, 0),
        CaptionItem("cup_icon", cup.iconFile, 0),
        MenuItem("cup_icon", UIMAP_INT, &cup.frame, 0, 0),
        CaptionItem("#course_name", sBrowseDesc, 0),
        CaptionItem("#best_time", sBrowseBest, 0),
        MenuItem("#trackmap", UIMAP_DYNO_TEXTURE, &maps, 0, 0),
        MenuItem("#trackmap", UIMAP_INT, &gEvPathTrackMapEvent, 0, 0),
        MenuItem("event_1", UIMAP_CONTROL, &bars[0], 0, 0),
        MenuItem("event_bar_1", UIMAP_INT, &bars[0].current, 0, 0),
        CaptionItem("event_name_1", bars[0].contest ? bars[0].contest->TrackName() : "", 0),
        CaptionItem("event_points_1", bars[0].text, 0),
        CaptionItem("event_grade_1", bars[0].grade, 0),
        MenuItem("event_grade_1", UIMAP_INT, &bars[0].unlocked, 0, 0),
        MenuItem("event_2", UIMAP_CONTROL, &bars[1], 0, 0),
        MenuItem("event_bar_2", UIMAP_INT, &bars[1].current, 0, 0),
        CaptionItem("event_name_2", bars[1].contest ? bars[1].contest->TrackName() : "", 0),
        CaptionItem("event_points_2", bars[1].text, 0),
        CaptionItem("event_grade_2", bars[1].grade, 0),
        MenuItem("event_grade_2", UIMAP_INT, &bars[1].unlocked, 0, 0),
        MenuItem("event_3", UIMAP_CONTROL, &bars[2], 0, 0),
        MenuItem("event_bar_3", UIMAP_INT, &bars[2].current, 0, 0),
        CaptionItem("event_name_3", bars[2].contest ? bars[2].contest->TrackName() : "", 0),
        CaptionItem("event_points_3", bars[2].text, 0),
        CaptionItem("event_grade_3", bars[2].grade, 0),
        MenuItem("event_grade_3", UIMAP_INT, &bars[2].unlocked, 0, 0),
        MenuItem("event_4", UIMAP_CONTROL, &bars[3], 0, 0),
        MenuItem("event_bar_4", UIMAP_INT, &bars[3].current, 0, 0),
        CaptionItem("event_name_4", bars[3].contest ? bars[3].contest->TrackName() : "", 0),
        CaptionItem("event_points_4", bars[3].text, 0),
        CaptionItem("event_grade_4", bars[3].grade, 0),
        MenuItem("event_grade_4", UIMAP_INT, &bars[3].unlocked, 0, 0),
        MenuItem("event_5", UIMAP_CONTROL, &bars[4], 0, 0),
        MenuItem("event_bar_5", UIMAP_INT, &bars[4].current, 0, 0),
        CaptionItem("event_name_5", bars[4].contest ? bars[4].contest->TrackName() : "", 0),
        CaptionItem("event_points_5", bars[4].text, 0),
        CaptionItem("event_grade_5", bars[4].grade, 0),
        MenuItem("event_grade_5", UIMAP_INT, &bars[4].unlocked, 0, 0),
        CaptionItem("#bar4_top_color", BarTop(diff), 0),
        CaptionItem("#bar4_bot_color", BarBottom(diff), 0),
        CaptionItem("#screen_title", GetLocalizedString(EventTitle(diff)), 0),
        MenuItem(kKeyUp, 0, SelectPreviousEventBar),
        MenuItem(kKeyDown, 0, SelectNextEventBar),
        MenuItem(kKeyEnter, -2, CheckContestEvent),
        MenuItem(kKeyEscape, -1, CanLeaveEventScreen),
        MenuItem(kKeyPageUp, 0, ShowSelectedEventRecords),
        MenuItem(EvPathFade),
        sMenuEnd,
    };
    // Run the cup-event selection dialog, return the chosen slot, and clear browse state.
    const char* layout = "ep_chevent.lyt";
    MenuDesc desc = {layout, items, PollFrontEndSelectionMenu, 0, 0};
    if (res->improved) {
        SelectBar(*event, false);
    } else {
        SelectBar(cur);
    }
    int picked = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) == kUIDialogOk;
    *event = gEventBars.Find(gSelectedEventBar);
    gSelectedEventBar = 0;
    gEventBars.count = 0;
    sBrowseTitle[0] = 0;
    sBrowseDesc[0] = 0;
    sBrowseBest[0] = 0;
    gEvPathTrackMapEvent = -1;
    return picked;
}

// The event screen's kKeyPageUp: the selected event's records at its tier, once the screen is shown and a bar is
// selected; else it suppresses the key sound.
int ShowSelectedEventRecords(int) {
    if (gEvPathScreenShown && gSelectedEventBar) {
        s32 difficulty = gSelectedEventBar->contest->Difficulty();
        ShowEventRecordsMenu(gSelectedEventBar->contest->EventId(), difficulty);
    } else {
        SuppressKeySound();
    }
    return 0;
}

// Escape closes the dialog only for a listed event bar. A miss suppresses
// the sound, but the hotkey still consumes Escape.
int CanLeaveEventScreen(int) {
    if (gEventBars.Find(gSelectedEventBar) >= 0) {
        return 1;
    }
    SuppressKeySound();
    return 0;
}

// Accepts Enter on the cup event screen only when the selected bar is registered and has a contest.
int CheckContestEvent(int) {
    int i = gEventBars.Find(gSelectedEventBar);
    if (i >= 0 && gEventBars[i]->contest) {
        return 1;
    }
    SuppressKeySound();
    return 0;
}


// Selects the next bar that holds an event and shows its title, description and best time.
int SelectNextEventBar(int) {
    int cur = gEventBars.Find(gSelectedEventBar);
    if (cur >= 0) {
        s32 i = cur;
        do {
            if (++i >= gEventBars.Count()) {
                i = 0;
            }
        } while (!gEventBars[i]->contest && i != cur);
        SelectBar(i);
    } else {
        SuppressKeySound();
    }
    return 0;
}

// Selects the previous bar that holds an event and shows its title, description and best time.
int SelectPreviousEventBar(int) {
    int cur = gEventBars.Find(gSelectedEventBar);
    if (cur >= 0) {
        s32 i = cur;
        do {
            if (--i < 0) {
                i += gEventBars.Count();
            }
        } while (!gEventBars[i]->contest && i != cur);
        SelectBar(i);
    } else {
        SuppressKeySound();
    }
    return 0;
}

// Loads the career menu's images, fonts and sounds on entry and again after each race.
void LoadEvPathAssets(void) { LoadEvPathUIObjects(); }

// Releases the shared career screen assets before racing and on leaving the path menu.
void FreeEvPathAssets(void) { FreeEvPathUIObjects(); }


int ShowCupSelectionScreen(s32* sel, IPath* path);
int ShowCupEventScreen(s32* event, IBracket* br, const CareerResult* res, IPath* path);

// The tier's career menu. Fresh (*sel -1) it opens the cup screen on the first cup not passed; with an event (after
// a race or the truck picker) that cup's event screen. Then the boxes res earned (step 3 at the top). Returns 1
// with the picked event in *sel; 0 when backed out, or after a box for every event newly at S.
int BrowseCareerEvent(s32* sel, IPath* path, const CareerResult* res) {
    gAchievementDemo = 0;
    CareerResult result = *res;
    int fresh = *sel == -1;
    s32 b = -1;
    s32 e = -1;
    // Locate the first incomplete cup and event on a fresh entry, or find the previously selected event.
    if (fresh) {
        for (int i = 0; i < path->Count(); i++) {
            IBracket* cup = path->Get(i);
            if (!cup->Passed()) {
                b = i;
                for (int j = 0; j < cup->Count(); j++) {
                    if (!cup->Get(j)->Passed()) {
                        e = j;
                        break;
                    }
                }
                break;
            }
        }
        if (b < 0) {
            b = 0;
        }
        if (e < 0) {
            e = 0;
        }
    } else {
        for (int i = 0; i < path->Count(); i++) {
            IBracket* cup = path->Get(i);
            for (int j = 0; j < cup->Count(); j++) {
                if (*sel == cup->Get(j)->EventId()) {
                    b = i;
                    e = j;
                }
            }
        }
    }
    int ok = 0;
    s32 prev = b;
    // Loop between cup selection and cup events, presenting newly unlocked difficulties, cars, and credits.
    for (int skip = !fresh; skip || ShowCupSelectionScreen(&b, path); skip = 0) {
        IBracket* cup = path->Get(b);
        if (b != prev) {
            e = 0;
        }
        prev = b;
        int go = ShowCupEventScreen(&e, cup, &result, path);
        if (result.newly[5]) {
            ShowCareerDifficultyUnlocked(cup->Difficulty() + 1);
        }
        // newly[6], career complete (IsCareerComplete = Mirror all at S): only with newly[5] on Mirror.
        if (result.newly[6]) {
            SessionScreen* list = CreateChassisList(1);
            list->Add(GetCareerCompletedChassis(), 1, 0);
            list->SetTitle(0, GetCareerCompletedReason());
            ShowUnlockedCarsBetweenPoints(0, 0, list, 0);
            delete list;
        }
        if ((result.newly[4] && cup->Difficulty() == 1) || (result.newly[5] && cup->Difficulty() == 2)) {
            int fadeOutFirst = !result.newly[6];
            ShowCredits(fadeOutFirst, cup->Difficulty() == 2, 1);
        }
        if (result.newly[5]) {
            return 0;
        }
        if (result.newly[4] && cup->Difficulty() < 2) {
            ShowCareerChallengeMessage(cup->Difficulty() + 1);
        }
        memset(&result, 0, sizeof(result));
        if (go) {
            *sel = cup->Get(e)->EventId();
            ok = 1;
            break;
        }
    }
    return ok;
}

// Shows the extra list's trucks first, then each CAR of unlock.val with lo < points <= hi; nothing if none.
void ShowUnlockedCarsBetweenPoints(int lo, int hi, SessionScreen* extra, u32* color) {
    SessionScreen* list = CreateChassisList(GetUnlockableCount() + (extra ? extra->Count() : 0));
    if (extra) {
        for (int i = 0; i < extra->Count(); i++) {
            list->Add(extra->Name(i), 1, 0);
            list->SetTitle(list->Count() - 1, extra->Title(i));
        }
    }
    for (int i = 0; i < GetUnlockableCount(); i++) {
        Unlockable* u = GetUnlockable(i);
        if (!strcasecmp(u->type, "CAR") && lo < u->points && hi >= u->points) {
            list->Add(u->name, 1, 0);
        }
    }
    if (list->Count() > 0) {
        DisplayCarUnlockScreen(list, color);
    }
    delete list;
}

// Refreshes the cup's caption: "cup_perfected" as it turns all S, its style (6 when current, else 7), its
// "passed/total" events while it is open and not all S (or while "cup_perfected" plays), and its icon.
static inline void RefreshCup(EvCupBar* cup_bar) {
    if (cup_bar->cup) {
        if (cup_bar->cup->AllDone() && !cup_bar->perfect) {
            StartSpecialUiAnime("cup_perfected");
            add_anim_to_wait_for("cup_perfected");
        }
        cup_bar->style = cup_bar == gSelectedCupBar ? 6 : 7;
        int show = cup_bar->cup->Open() && (!cup_bar->cup->AllDone() || GetSpecialUiAnimeState("cup_perfected"));
        cup_bar->showStars = show;
        if (show) {
            int n = cup_bar->cup->Count();
            int done = 0;
            for (int i = 0; i < n; i++) {
                if (cup_bar->cup->Get(i)->Passed()) {
                    done++;
                }
            }
            SafeSprintf(cup_bar->progress, 10, "%d/%d", done, n);
        } else {
            cup_bar->progress[0] = 0;
        }
    }
    const char* title = GetEvPathUIObjects()->GetFile(cup_bar->cup->Id());
    if (title) {
        SafeStrCopy(cup_bar->iconFile, title, 50);
    }
    cup_bar->frame = GetEvPathUIObjects()->GetFrame(cup_bar->cup->Id());
}

// Starts the marker: the logo mover's Enter unless still; with a cup it sets m.vis to 0, jumps to its own position,
// keeps it as baseX, clears the timer and refreshes the caption (RefreshCup); without a cup it sets m.vis to 1.
inline void EvCupBar::Enter(void) {
    if (!still) {
        LogoMover::Enter();
    }
    if (cup) {
        m.vis = 0;
        JumpTo(GetX(), GetY());
        baseX = GetX();
        timer = 0.0f;
        RefreshCup(this);
    } else {
        m.vis = 1;
    }
}

// Can the cup be picked: it has a bracket that is open (IsUnlockAll is never true: no menu item returns 13).
static inline int Selectable(EvCupBar* cup_bar) { return cup_bar->Cup() && (IsUnlockAll() || cup_bar->cup->Open()); }

// Updates one cup marker. The marker moves on the cup menu and stays fixed on the event list and unlock notice.
// Refreshes the progress text and shows or hides the cup icons. Selects the next cup when its unlock animation ends.
// When the score being counted reaches an event's pass mark, that event's full star can shrink from twice normal
// size to normal over half a second. Events still below the mark show empty stars. Selection changes the highlight
// immediately. Runs but does nothing: a separate fade timer changes without affecting the display.
inline void EvCupBar::Update(void) {
    if (!still) {
        LogoMover::Update();
    }
    if (cup) {
        RefreshCup(this);
        if (cup->Open()) {
            UIShowGroup(Slot() + 11);
        } else {
            UIHideGroup(Slot() + 11);
        }
        if (perfect) {
            UIShowGroup(Slot() + 21);
        } else {
            UIHideGroup(Slot() + 21);
        }
        perfect = cup->AllDone();
        f32 step = GetUIFrameTime() / 0.5f;
        for (int i = 0; i < cup->Count(); i++) {
            f32* f = &fill[i];
            *f = Clamp(*f + (cup->Get(i)->Passed() ? step : -step), 0.0f, 1.0f);
        }
        f32 fade = GetUIFrameTime() / 0.1f;
        if (this == gSelectedCupBar) {
            f32 t = timer + fade;
            timer = MinF(1.0f, t);
        } else {
            f32 t = timer - fade;
            timer = MaxF(0.0f, t);
        }
        if (this == gNextCupBar) {
            char buf[30];
            SafeSprintf(buf, 30, "unlock_%d", Slot() + 1);
            if (GetSpecialUiAnimeState(buf) == 2) {
                StopSpecialUiAnime(buf);
                gNextCupBar = 0;
                SelectCup(gCupBars.Find(this));
            }
        }
    } else {
        UIHideGroup(Slot() + 11);
        UIHideGroup(Slot() + 21);
        UIHideGroup(Slot() + 1);
    }
    if (Slot() == 0) {
        EvCupBar* cur = gSelectedCupBar;
        if (cur && Selectable(cur)) {
            UIShowGroup(kUIGroupPrompts);
        } else {
            UIHideGroup(kUIGroupPrompts);
        }
    }
}




// When the bar has a cup and shows stars, draws the event's stars on an arc under its icon: a star that is not
// passed is empty; a passed one is full when its fill is 1, else the empty star with the full star drawn over
// it, scaled by 2 - fill.
inline void EvCupBar::Draw(void) {
    if (!cup || !showStars) {
        return;
    }
    f32 x;
    f32 y;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    f32 cx = x + 0.5f * w;
    f32 cy = y - 0.5f * h;
    f32 radius = 0.3f * w;
    f32 step = cup->Count() == 4 ? DegToRad(40.0f) : DegToRad(35.0f);
    f32 start = DegToRad(270.0f);  // 3pi/2: straight down
    for (int i = 0; i < cup->Count(); i++) {
        f32 a = start + step * (i - 0.5f * (cup->Count() - 1));
        x = cx + radius * (f32)cos(a);
        y = cy + radius * (f32)sin(a);
        if (cup->Get(i)->Passed()) {
            if (!(FAbs(fill[i] - 1.0f) <= FLT_EPSILON)) {
                GetEvPathUIObjects()->DrawImage("star_small_empty", 20, -1, x, y);
                GetEvPathUIObjects()->DrawImageScaled("star_small_full", 20, -1, x, y, 2.0f - fill[i]);
            } else {
                GetEvPathUIObjects()->DrawImage("star_small_full", 20, -1, x, y);
            }
        } else {
            GetEvPathUIObjects()->DrawImage("star_small_empty", 20, -1, x, y);
        }
    }
}

// Plays the bar's animation `<anim><slot>` and waits for it.
static inline void PlayBarAnim(EvEventBar* event_bar, const char* anim) {
    char buf[100];
    SafeSprintf(buf, 100, "%s%d", anim, gEventBars.Find(event_bar) + 1);
    StartSpecialUiAnime(buf);
    add_anim_to_wait_for(buf);
}

// Refreshes the bar: "best/pass" (as Reset), the passed / perfected / grade-up animations, the grade.
static inline void RefreshEvent(EvEventBar* event_bar) {
    if (event_bar->contest) {
        FormatIntegerBuffer(event_bar->text, 30, event_bar->contest->Best());
        StrNCat(event_bar->text, "/", 30);
        char pass[20];
        FormatIntegerBuffer(pass, 20, event_bar->contest->PassScore());
        StrNCat(event_bar->text, pass + 1, 30);
        if (!event_bar->passed && event_bar->contest->Passed()) {
            GetEvPathUIObjects()->PlaySound("scoreup_passevent");
            PlayBarAnim(event_bar, "event_passed_");
        }
        if (!event_bar->perfected && event_bar->contest->Done()) {
            GetEvPathUIObjects()->PlaySound("scoreup_perfectevent");
            PlayBarAnim(event_bar, "event_perfected_");
        }
        if (event_bar->contest->Passed()) {
            event_bar->unlocked = 1;
        } else {
            event_bar->unlocked = 0;
        }
        int grade = event_bar->contest->BestGrade();
        if (grade >= 0 && grade < 5) {
            const char* name = GetGradeDisplayName(grade);
            if (strcasecmp(name, event_bar->grade) != 0) {
                if (grade == 0) {
                    GetEvPathUIObjects()->PlaySound("scoreup_AAA");
                    PlayBarAnim(event_bar, "gradeup_S_");
                } else {
                    GetEvPathUIObjects()->PlaySound("scoreup_gradeup");
                    PlayBarAnim(event_bar, "gradeup_");
                }
            }
            SafeStrCopy(event_bar->grade, name, 10);
        }
        event_bar->current = event_bar == gSelectedEventBar;
    } else {
        event_bar->text[0] = 0;
        event_bar->grade[0] = 0;
        event_bar->current = 0;
        event_bar->passed = 0;
        event_bar->perfected = 0;
    }
}

// Event bar setup: jumps into place and takes the event's passed/perfected state as already seen.
inline void EvEventBar::Enter(void) {
    LogoMover::Enter();
    if (contest) {
        m.vis = 0;
        JumpTo(GetX(), GetY());
        baseX = GetX();
        slide = 0.0f;
        passed = contest->Passed();
        perfected = contest->Done();
        RefreshEvent(this);
    } else {
        m.vis = 1;
    }
}


// Apply the event bar's pending move. An empty bar hides both markers. Otherwise refresh the score and
// any valid grade. Selection slides the bar up to 27 pixels left. Deselecting it slides it back.
// Move the pass and perfect markers by this update's slide distance now and request the bar's new position
// for the next update. Show or hide the markers using the previous results, then remember the new results.
inline void EvEventBar::Update(void) {
    LogoMover::Update();
    if (contest) {
        RefreshEvent(this);
        int was = (int)(-27.0f * slide);
        f32 d = GetUIFrameTime() / 0.1f;
        slide = Clamp(slide + (this == gSelectedEventBar ? d : -d), 0.0f, 1.0f);
        int dx = (int)(-27.0f * slide);
        JumpTo(this->baseX + dx, GetY());
        UIMoveGroup(gEventBars.Find(this) + 11, dx - was, 0);
        UIMoveGroup(gEventBars.Find(this) + 21, dx - was, 0);
        if (passed) {
            UIShowGroup(gEventBars.Find(this) + 11);
        } else {
            UIHideGroup(gEventBars.Find(this) + 11);
        }
        if (perfected) {
            UIShowGroup(gEventBars.Find(this) + 21);
        } else {
            UIHideGroup(gEventBars.Find(this) + 21);
        }
        passed = contest->Passed();
        perfected = contest->Done();
    } else {
        UIHideGroup(gEventBars.Find(this) + 11);
        UIHideGroup(gEventBars.Find(this) + 21);
    }
}


// Grade and completion checks use the running score capped at the tally target,
// or the underlying contest's best score without a tally.
inline int ScoreAccumulator::Best(void) const {
    if (tally) {
        s32 v = (s32)((f32)tally->from + tally->acc);
        s32 m = tally->to;
        return MinI(v, m);
    }
    return inner->Best();
}


// Enter while the score is still counting jumps the count to its target and returns 1 (key used); else 0.
inline int ScoreAccumulator::Key(int key) {
    switch (key) {
    case kKeyEnter: {
        if (tally && !counted) {
            tally->acc = (f32)(tally->to - tally->from);
            return 1;
        }
        break;
    }
    }
    return 0;
}

// Whether a queued animation still plays, or played a moment ago.
inline int ScoreAccumulator::AnimsBusy(void) {
    for (int i = 0; i < anims.Count(); i++) {
        if (GetSpecialUiAnimeState(anims[i].name)) {
            wait = 1.0f;
            return 1;
        }
    }
    f32 t = wait - GetUIFrameTime();
    wait = MaxF(0.0f, t);
    return wait > FLT_EPSILON;
}
void ShowUnlockableMessage(const char* title, const char* message);

// Would pop up every unlockable the count passed; never does, as unlocks is always 0.
static inline void ShowPassedUnlocks(ScoreTally* t, s32 lo) {
    s32 hi = t->Value();
    if (t->unlocks) {
        for (int i = 0; i < GetUnlockableCount(); i++) {
            Unlockable* u = GetUnlockable(i);
            if (lo < u->points && hi >= u->points) {
                char title[20];
                char msg[200];
                if (!strcasecmp(u->type, "CAR")) {
                    SafeStrCopy(title, GetLocalizedString("EventPath:UNLOCK_TITLE"), 20);
                    SafeStrCopy(msg, u->name, 200);
                } else if (!strcasecmp(u->type, "RANK")) {
                    SafeStrCopy(title, GetLocalizedString("EventPath:RANK_UP_TITLE"), 20);
                    SafeStrCopy(msg, u->name, 200);
                }
                ShowUnlockableMessage(title, msg);
            }
        }
    }
}

// Score tally frame: counts the score up to its target, then once the animations end selects a bar and, as flagged,
// shows the cup box and closes. With no tally (no better best) it does nothing, so the box and the close need one.
// The career challenge box and the unlockable pop-ups have flags that are never set.
inline void ScoreAccumulator::Update(void) {
    ScoreTally* t = tally;
    if (!t) {
        return;
    }
    if (!counted) {
        s32 v = t->Value();
        if (v == t->to) {
            counted = 1;
            GetEvPathUIObjects()->StopSound("scoreup_tally");
        }
    } else {
        if (!shown && !AnimsBusy()) {
            UIShowGroup(kUIGroupPrompts);
            if (next >= 0) {
                SelectBar(next);
            } else {
                SelectBar(sel);
            }
            shown = 1;
            if (showCup) {
                ShowCupCompletionScreen(cup, nextCup);
            }
            if (showUnlock) {
                ShowCareerChallengeMessage(unlockLevel);
            }
            if (quit) {
                SetWidgetWindowResult(-1);
            }
        }
    }
    if (gEvPathScreenShown) {
        f32 dt = GetUIFrameTime();
        t = tally;
        s32 lo = t->Value();
        if (lo < t->to) {
            t->acc += t->rate * dt;
            ShowPassedUnlocks(t, lo);
        }
    }
}


// As the screen opens, with a tally: starts the count at the old best, plays "scoreup_tally" and hides the prompts
// group (kUIGroupPrompts) until Update shows it; with no tally it marks the count done.
inline void ScoreAccumulator::Enter(void) {
    if (tally) {
        tally->acc = 0.0f;
        counted = 0;
        shown = 0;
        passedAtStart = Passed();
        GetEvPathUIObjects()->PlaySound("scoreup_tally");
        UIHideGroup(kUIGroupPrompts);
        wait = 1.0f;
    } else {
        counted = 1;
        shown = 0;
        wait = 0.0f;
    }
}


// Starts the unlock box hold and hides the Continue prompt until the hold completes.
inline void UnlockBoxHold::Enter(void) {
    hold.Begin();
    UIHideGroup(kPathGroupContinue);
}

// Shows Continue when the hold exceeds 1.5 seconds or the clock moves before the start time.
inline void UnlockBoxHold::Update(void) {
    if (hold.Update()) {
        UIShowGroup(kPathGroupContinue);
    }
}

// Consumes keys that reach the unlock box until its hold finishes, then lets the window try other handlers.
inline int UnlockBoxHold::Key(int key) { return hold.done == 0; }

