// Tutorials (main menu, tutmenu.cpp): 4 sets of lessons (code: challenge), each an Excite race event (chal_eves.val;
// BetaMaster, the Excite rules) at difficulty 0, Boulder truck. Basics 1: Drive, Turbo, Jump, Short Jump, Air Turning
// (the only mandatory set; passing it opens Excite Race and Challenge). Basics 2: Cooling Down, Turbo Jump, Landing
// Boost, Terrain Morph, Power Item. Stunts 1: Air, Drift, Air Rings, Air Spin. Stunts 2 (plus a computer truck): Tree
// Runs, Truck Throw, Air Spins, Truck Smash. gTutorialLevel = 1 + lessons passed in order (per slot); a set or lesson
// opens once all before it are passed. The race opens on the lesson list (ChalList, task 0): d-pad Up/Down moves, the 2
// button ('X') picks; Exit (last row) ends the race. A pick restarts the physics on that lesson (a StuntChallenge):
// help pages pop up (see ChallengeBase::Update), then in the 5 s intro the truck drives itself at 20 mph. The clock
// (time_limit, 11.5-30 s) counts from the start, intro included. Pass (result 1): Basics 1 and Cooling Down, cross the
// "end" line; Terrain Morph and Power Item, the same after a "?" bubble or a Star token; the other 10 (only_stunts),
// the stunt alone (each lesson's stunt: see StuntChallenge). Fail: a wreck (2), time up (3), the line before the stunt
// (4). A stunt pass waits finish_delay (1 s; 2.5 s for Air Spin and Air Spins) for its results, others come at once;
// after 0.5 s the 2 button returns to the list, a first pass raising the level. Pause menu: Quit = list, Restart =
// retry. HUD: stunts, heat gauge, map, WRONG WAY (overlay bit 0x200), reset prompt, timer. Dead (US):
// FreestyleChallenge (no "freestyle" challenge, no event 5), point tokens (only end lines), the exit prompt (exit never
// 1), CompleteAllTutorials (menu result 14: no button). Talks to: amaster, betarace, stunts, popup, physics.
#include "game/namedcam.h"
#include "game/arenabnd.h"
#include "game/keybd.h"
#include "game/league.h"
#include "game/options.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/gamedo.h"

struct EventInfo;

class IOverlayCmd;
#include "game/loading.h"
#include "game/race.h"
#include "game/phystask.h"
#include "game/ground.h"
#include "game/cammgr.h"
#include "game/carbody.h"
#include "game/v2.h"
#include <string.h>

#include <stdio.h>
#include "game/mathutil.h"
#include "game/lerpv2.h"
#include "game/units.h"
#include "game/common.h"
#include "game/ringchal.h"
#include "game/lightwall.h"
#include "game/placecar.h"
#include "game/layoutart.h"
#include "game/interlude.h"
#include "game/tutorial.h"
#include "game/achieve.h"
#include "game/eve.h"
#include "game/driver.h"
#include "game/physics.h"
#include "game/ident.h"
#include "game/mcsys.h"
#include "game/gameloop.h"
#include "game/mem.h"
#include "game/popup.h"
#include "game/uidraw.h"
#include "game/ovlayout.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/worldstate.h"
#include "game/pathset.h"
#include "game/bound.h"
#include "game/rmtx.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/idealline.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/gart.h"
#include <revolution/MTX/vec.h>
#include "game/rigid.h"
#include "game/stuntwatch.h"
#include "game/gamemode.h"
#include <math.h>
#include "game/haschild.h"
#include "game/dashhelper.h"
#include "game/deity.h"
#include "game/raceresultentry.h"
#include "game/stunts.h"



#include "game/keycode.h"
#include "game/readbound.h"
#include "game/zonelite.h"

// One challenge (and the list screen): the interface the tutorial drives.
class Task {
public:
    // Does nothing; ends each task's destructor when ShutdownTutorialChallenges deletes the tasks.
    virtual ~Task(void) {}                                // 0x08
    virtual void Init(void) = 0;                          // 0x0C
    virtual void Shutdown(void) = 0;                      // 0x10
    virtual void Load(void) = 0;                          // 0x14
    virtual void Unload(void) = 0;                        // 0x18
    virtual void Update(void) = 0;                        // 0x1C
    virtual void Start(void) = 0;                         // 0x20
    virtual int IsDone(void) const = 0;                         // 0x24
    virtual int IsPassed(void) const = 0;                       // 0x28
    virtual int IsLeaving(void) = 0;                      // 0x2C
    virtual int Key(int k) = 0;                           // 0x30
    virtual f32 IntroTime(void) = 0;                      // 0x34
    // The list screen's start speed: returns 0, writing nothing; ChalSubTaskMgr::GetGridTarget asks the selected task.
    virtual int GetStartSpeed(f32* out, int car) { return 0; }  // 0x38
    virtual int Query(void* out, int car, int mode) = 0;  // 0x3C
    virtual void Event(int event, int car, int value) = 0;  // 0x40
    virtual int Draw(int a) = 0;                          // 0x44
    virtual int DrawResults(int a) = 0;                   // 0x48
    virtual void Draw3D(void) = 0;                        // 0x4C
    virtual int AllowStunts(void) = 0;                    // 0x50
    virtual int AllowPause(void) = 0;                     // 0x54
    virtual void Camera(void) = 0;                        // 0x58
    virtual const char* Title(void) = 0;                  // 0x5C
};

const char* gTutorialLevelKey = "tutorial_level";
// gTutorialLevel before the last new pass (InitTutorial and Challenge::Update set it); ChalList::Update uses it to
// show the next queued popup once, on the pass that takes the level past CountMandatoryChallenges.
s32 gTutorialPrevLevel = 1;
s32 gTutorialLevel = 1;  // 1 + the challenges passed, over the tutorial events in order; saved as tutorial_level
s32 gTutorialEvent = -1;  // written by RunTutorialEvent, never read
s32 gTutorialChallengesBefore = -1;

u8 gTutorialPassedNewLevel;     // passed a new level
u8 gTutorialKeyNoClick;     // the key being handled plays no click (HandleTutorialKey reads and clears it)
ILayout* gChallengeListLayout;  // challist.val
ILayout* gTutorialOverlayLayout;  // tutovr.val
s32 gTutorialBarTopTexture;  // bar1_top.tex
s32 gTutorialBarBottomTexture;  // bar1_bot.tex
s32 gTutorialPassTexture;  // tut_pass.tex
s32 gTutorialFailTexture;  // tut_fail.tex
s32 gTutorialTimerTexture;  // tut_timer.tex
gArtSet* gTutorialBoxArt;  // tut_box.art
Task* gCurrentTutorialTask;  // current task
s32 gTutorialChallengeIndex;    // current challenge index
FixedSimpleArray<Task*, 16> gTutorialChallenges;

void DrawTutorialPopup(const char* title, const char* msg);
int GetTutorialLevelInEvent(void);



// A help page: its text and its optional overlay layout.
struct HelpPage {
    // "desc<n>" text of the challenge node, shown in a popup at Start.
    const char* desc;  // offset 0x0
    // The overlay command tutcmd.val holds under the node's "lyt<n>" name, or null.
    IOverlayCmd* lyt;   // offset 0x4
};

// A line to cross (the challenge's "end" line; Challenge::Init makes only that one) or a point (coin), which
// nothing makes.
struct TutorialToken {
    // Leaves the token unset; Challenge::Init adds the one token (the "end" line) and SetLine fills it.
    TutorialToken(void) {}
    void SetLine(Bound* p, const V2* points);
    // Puts the token on the ground and arms it.
    void Place(void) {
        SnapToGround(&pos);
        pos.y += bob;
        if (path) {
            for (int j = 0; j < sizeof(ends) / sizeof(ends[0]); j++) {
                SnapToGround(&ends[j]);
            }
        }
        active = 1;
        if (path) {
            SetLapBannerLine(&mid, &dir);
            SetZoneLiteFreeLaps(1);
        }
    }
    // Unused: a point token's place (nothing makes one); Place still snaps it to the ground.
    ValVec3 pos;      // offset 0x0
    // The line's two ground points, drawn as a light wall when pillars are on.
    RVec3 ends[2];  // offset 0xC
    // Middle of the line (x, z), handed to the lap banner.
    V2 mid;      // offset 0x24
    // Unit normal of the line (x, z): a crossing counts when the car moves along it (dot over 0.1).
    V2 dir;      // offset 0x2C
    // The "end" bound, freed at Shutdown; every token has one, so the point branch never runs.
    Bound* path;    // offset 0x34
    // Unused: never set; Place adds it to pos, which only point tokens use.
    f32 bob;        // offset 0x38
    // Armed until a car crosses or collects it.
    u8 active;      // offset 0x3C
    // Per car: inside the bound last update, so a crossing counts once per entry.
    u8 crossed[kRaceCarSlots];  // offset 0x3D
};

// A challenge required stunt: type and minimum rank.
struct StuntReq {
    // nice_landing, turbo_jump, pow_item, morph_trigger are 0x10-0x13, else FindStuntTypeByName.
    s32 type;  // offset 0x0
    // "rank": the least rank the stunt must score.
    s32 rank;  // offset 0x4
    u8 done;   // offset 0x8
};

namespace {

class Challenge;
class StuntChallenge;
class FreestyleChallenge;

// The challenges' common part: help pages, the result and place targets.
class ChallengeBase : public Task {
public:
    // Keeps the challenge's node; the Challenge constructor runs it.
    ChallengeBase(ValueNode* n) { node = n; }
    // Does nothing; ShutdownTutorialChallenges deletes each challenge.
    virtual ~ChallengeBase(void) {}
    // Unused: Challenge overrides Init and never calls this one. Does nothing.
    virtual void Init(void) {}
    // Unused: Challenge overrides Shutdown and never calls this one. Does nothing.
    virtual void Shutdown(void) {}
    // LoadTutorialAssets calls this to build help pages from the challenge's numbered desc keys.
    // Each optional lyt key names a command in tutcmd.val.
    virtual void Load(void) {
        char buf[0x10];
        ValueTable* cmds;
        int n;
        pages.count = 0;
        cmds = TryLoadValueTable("tutcmd.val");
        n = 0;
        do {
            n++;
            SafeSprintf(buf, sizeof(buf), "desc%d", n);
        } while (node->Has(buf));
        for (int i = 0; i < n - 1; i++) {
            HelpPage* page = pages.Add();
            int k = i + 1;
            SafeSprintf(buf, sizeof(buf), "desc%d", k);
            page->desc = node->GetValue(buf);
            SafeSprintf(buf, sizeof(buf), "lyt%d", k);
            page->lyt = 0;
            if (node->Has(buf)) {
                const char* name = node->GetValue(buf);
                if (cmds) {
                    ValueNode* d = cmds->FindChild(name);
                    if (d) {
                        page->lyt = CreateOverlayLayoutCmd(gTutorialOverlayLayout, d);
                    }
                }
            }
        }
        if (cmds) {
            FreeValueTable(cmds);
        }
    }
    // UnloadTutorialAssets releases each challenge's page layouts here
    // and resets the page count.
    virtual void Unload(void) {
        int i;
        for (i = 0; i < pages.count; i++) {
            if (pages[i].lyt) {
                delete pages[i].lyt;
            }
        }
        pages.count = 0;
    }
    // Challenge::Start resets the result and queues one tutorial popup
    // per page in list order.
    virtual void Start(void) {
        int i;
        result = 0;
        resultSet = 0;
        resultTime = -1000.0f;
        for (i = 0; i < pages.count; i++) {
            QueuePopup(node->GetString("title", ""), pages[i].desc, DrawTutorialPopup, pages[i].lyt);
        }
    }
    // While no interlude plays and no popup is up, starts the lesson's help pages (popup 8, no sound); the 2 button
    // steps through the rest. The help pages and the Congratulations popup are both popup 8, which TryShowPopup starts
    // only while bit 8 of gPopupsSeen ("popup 8 seen") is clear; starting it sets the bit. Every physics reset (a
    // lesson pick, Quit, Restart, continue, and RunRace's StartPhysicsMode(0x1200) after the race) reloads the slot's
    // saved popups_seen, and the race's end stores that reloaded value, so bit 8 never reaches the save: every lesson
    // start shows its pages, also in races after Basics 1's Congratulations popup and Exit.
    virtual void Update(void) {
        if (!IsInterludePlaying()) {
            TryShowPopup(8, 0);
        }
    }
    // Unused: Challenge's own Draw replaces it, and the subclasses call Challenge::Draw. Returns 0.
    virtual int Draw(int a) { return 0; }
    // Unused: Challenge and both subclasses have their own DrawResults. Returns 0.
    virtual int DrawResults(int a) { return 0; }
    // Unused: Challenge::Draw3D replaces it. Does nothing.
    virtual void Draw3D(void) {}
    // Unused: Challenge::Camera replaces it. Does nothing.
    virtual void Camera(void) {}
    // Unused: Challenge::Key replaces it. Returns 0.
    virtual int Key(int k) { return 0; }
    // Always 1, so challenges allow stunts; TutorialAllowsStunts asks the current task (the list says 0).
    virtual int AllowStunts(void) { return 1; }
    // Records the first result and its physics time, ignoring later attempts until resultSet is cleared.
    virtual void SetResult(int r) {  // 0x60
        if (!resultSet) {
            result = r;
            resultSet = 1;
            resultTime = gPhysicsTime;
        }
    }
    // Copies the car's stored start speed to the output and returns 1.
    virtual int GetStartSpeed(f32* out, int car) {
        *out = startSpeed[car];
        return 1;
    }
    virtual int Query(void* out, int car, int mode);
    // Every challenge's intro lasts 5 s; GetTutorialIntroTime passes it on (the list gives 0).
    virtual f32 IntroTime(void) { return 5.0f; }
    // The node's "title" (empty if none); the challenge list draws it on each challenge's row.
    virtual const char* Title(void) { return node->GetString("title", ""); }
    virtual int TimedOut(void) = 0;  // 0x64

    // The challenge's node: its title, desc<n> pages and settings.
    ValueNode* node;           // offset 0x4
    // 0 while running, 1 passed, 2 crashed, 3 out of time, 4 reached the end without every stunt.
    s32 result;                // offset 0x8
    // gPhysicsTime when the result came; -1000 at Start.
    f32 resultTime;            // offset 0xC
    // Set by the first SetResult; later results are ignored until Start.
    u8 resultSet;              // offset 0x10
    // Per car: Query's Mph of place_<car>'s "speed" (20; 0 for the computer truck in Tree Runs and Air Spins), else
    // 0; read back as the intro (grid) speed.
    f32 startSpeed[kRaceCarSlots];  // offset 0x14
    // One page per "desc<n>" key (2 to 4 in chal_eves.val), each queued as a popup at Start.
    FixedSimpleArray<HelpPage, 8> pages;  // offset 0x34
};

// A timed lesson (base of StuntChallenge, the only kind built): crossing the "end" line passes it once the stunts are
// done (stuntsDone); a wreck (2) or time_limit (3) fails it. StuntChallenge adds stunt passes and result 4.
class Challenge : public ChallengeBase {
public:
    // Starts with zero needed, reads time_limit with a 10-second fallback and sets the initial radius to 5.5.
    Challenge(ValueNode* n) : ChallengeBase(n) {
        needed = 0;
        limit = n->GetFloat("time_limit", 10.0f);
        radius = 5.5f;
    }
    // Does nothing; runs inside ~StuntChallenge when ShutdownTutorialChallenges deletes it.
    virtual ~Challenge(void) {}
    virtual void Init(void);
    virtual void Shutdown(void);
    virtual void Update(void);

    // Starts a tutorial challenge for gCurrentTutorialTask and subclasses,
    // resetting progress, timers and flags (with stuntsDone = 1) and placing tokens.
    virtual void Start(void) {
        ChallengeBase::Start();
        got = 0;
        time = 0.0f;
        passed = 0;
        resultsTime = 0.0f;
        cont = 0;
        crashed = 0;
        stuntsDone = 1;
        for (int i = 0; i < tokens.count; i++) {
            tokens[i].Place();
        }
    }

    // Unused: both subclasses replace IsDone, and no plain Challenge is built. Any result counts as done.
    virtual int IsDone(void) const { return result != 0; }
    // Unused: both subclasses replace IsPassed. Result 1 is a pass.
    virtual int IsPassed(void) const { return result == 1; }
    // Ready to leave once done (passed or failed) and continue was pressed; IsTutorialTaskLeaving asks it.
    virtual int IsLeaving(void) {
        return IsDone() && cont;
    }
    // Event 0 (CrashCar: a wreck) for a PCAR marks an unfinished challenge as crashed
    // and sets its result to 2.
    virtual void Event(int event, int car, int value) {
        if (!IsDone()) {
            switch (event) {
            case 0:
                if (gCarBodies[car]->type == 'PCAR') {
                    SetResult(2);
                    crashed = 1;
                }
                break;
            }
        }
    }
    // After the intro (5 s) the timer shows limit minus time until a pass. A failure is done at once, so DrawTutorial
    // draws the results instead.
    virtual int Draw(int a) {
        f32 now = gPhysicsTime;
        if (now > IntroTime() && !IsPassed()) {
            char buf[0x14];
            DrawArtElem(gChallengeListLayout->FindArt("timer_art"), -1, gTutorialTimerTexture);
            DrawTextElemDefault(gChallengeListLayout->Find("timer_title"));
            FormatTime(buf, sizeof(buf), 3, limit - time);
            PrintLayoutText(gChallengeListLayout, "timer", "%s", buf);
        }
        return 0;
    }
    // After resultsTime exceeds 0.5, requests the default continue text. Returns 1 even before that threshold.
    virtual int DrawResults(int a) {
        if (resultsTime > 0.5f) {
            DrawTextElemDefault(gChallengeListLayout->Find("continue"));
        }
        return 1;
    }
    // 1 until 0.5 s into the results; TutorialAllowsPause asks it, which only gates the missing-controller menu.
    virtual int AllowPause(void) { return resultsTime < 0.5f; }
    void DrawResultsText(const char* body);
    virtual void Camera(void);
    virtual void Draw3D(void);
    // HandleTutorialKey forwards results input here. After half a second,
    // X (the 2 button) continues. A repeated X, or Escape (the + button), is taken with no click.
    virtual int Key(int k) {
        if (resultsTime > 0.5f) {
            if (k == 'X') {
                if (cont) {
                    gTutorialKeyNoClick = 1;
                }
                cont = 1;
                return 1;
            }
            if (k == 0x1Bu) {
                gTutorialKeyNoClick = 1;
                return 1;
            }
        }
        return 0;
    }
    // Unused: nothing calls TimedOut. True once time has passed limit.
    virtual int TimedOut(void) { return time > limit; }

    void Collect(void);

    // Lines to cross: Init adds 1 for an "end" child, and all 18 shipped challenges have one.
    s32 needed;      // offset 0x80
    // Seconds allowed ("time_limit", 10 by default; 11.5 to 30 shipped), intro included; result 3 when time reaches it.
    f32 limit;       // offset 0x84
    u8 passed;       // offset 0x88: written, never read (IsPassed reads result)
    // Seconds since IsDone; the first done update finishes the cars, and X and "continue" wait past 0.5.
    f32 resultsTime; // offset 0x8C
    // Set by X on the results (after 0.5 s); the next update then goes back to the challenge list.
    u8 cont;         // offset 0x90
    // Set with result 2 when the player car crashes (event 0); only FreestyleChallenge, never built, reads it.
    u8 crashed;      // offset 0x91
    // Lines crossed this try; reaching needed passes (result 1) if the stunts are done, else fails it (4).
    s32 got;         // offset 0x94
    // Seconds since Start on running ticks (help pages pause it), until done; the timer shows limit - time.
    f32 time;        // offset 0x98
    // 1 at Start; each StuntChallenge update sets it to whether every listed stunt is done.
    u8 stuntsDone;   // offset 0x9C
    // growcoin.mod, or -1 if it fails to load; never drawn: it only gates the pillar walls and sizes radius.
    s32 model;       // offset 0xA0
    u8 padA4[0xCC - 0xA4];
    // Unused: pickup radius of a point token (5.5, then half growcoin.mod's largest side); every token is a line.
    f32 radius;      // offset 0xCC
    // zonelite.tex, drawn on the pillar walls.
    s32 tex;         // offset 0xD0
    // "pillar_color" (#ffffff00 by default, -1 if it does not parse): the pillar walls' color.
    u32 color;       // offset 0xD4
    // "draw_pillars": draw an armed line as a light wall; only one shipped challenge sets it.
    u8 pillars;      // offset 0xD8
    // levelup.sfx, played when a token is collected.
    GameSound* snd;      // offset 0xDC
    // The goal tokens: Init adds one line token from the "end" child; Start places and arms them.
    FixedSimpleArray<TutorialToken, 16> tokens;  // offset 0xE0
};

// A stunt challenge: also do the listed stunts (only stunts: the stunts alone pass it). Crossing the line before
// the stunts are done fails it (result 4). Shipped (lesson: what it needs; stars = the stunt's rank): Terrain Morph a
// "?" bubble, Power Item a Star token, each then the line; alone: Turbo Jump a Turbo Jump, Landing Boost a nice
// landing, Air AIR 2, Drift DRIFT 2, Air Rings RINGS 2, Air Spin AIR SPIN 1 (one spin), Tree Runs TREE RUN 2, Truck
// Throw TRUCK THROW 1, Air Spins AIR SPIN 3 (two spins), Truck Smash TRUCK SMASH 1.
class StuntChallenge : public Challenge, public StuntWatcher {
public:
    // CreateTutorialChallenges builds this stunt challenge, reading its
    // required stunt entries and finish_delay and registering as a StuntWatcher.
    StuntChallenge(ValueNode* n) : Challenge(n) {
        StuntReq* r;
        const char* type;
        int k;
        int i;
        ValueNode* s;
        onlyStunts = n->GetBool("only_stunts", 0);
        i = 0;
        for (s = n->GetChildAt(0); s; s = n->GetChildAt(++i)) {
            if (strcasecmp(s->GetName(), "stunt") == 0) {
                const char* names[4] = {"nice_landing", "turbo_jump", "pow_item", "morph_trigger"};
                r = stunts.Add();
                type = s->GetValue("type");
                r->type = -1;
                for (k = 0; k < 4; k++) {
                    if (strcasecmp(type, names[k]) == 0) {
                        r->type = k + 0x10;
                    }
                }
                if (r->type == -1) {
                    r->type = FindStuntTypeByName(type);
                }
                r->rank = s->GetIntValue("rank");
            }
        }
        finishDelay = n->GetFloat("finish_delay", 1.0f);
        AddStuntWatcher(this);
    }
    // Stops watching stunts (RemoveStuntWatcher); ShutdownTutorialChallenges deletes it.
    virtual ~StuntChallenge(void) { RemoveStuntWatcher(this); }
    // The stunt tutorial runs the common challenge setup first, then
    // resets each stunt flag, the completed count and the stunt timer.
    virtual void Start(void) {
        int i;
        Challenge::Start();
        for (i = 0; i < stunts.count; i++) {
            stunts[i].done = 0;
        }
        done = 0;
        stuntTime = 0.0f;
    }
    // UpdateTutorial checks the required stunts here. A stunts-only challenge
    // can pass before the base challenge checks the course result.
    virtual void Update(void) {
        int all = AllStunts();
        if (all) {
            stuntsDone = 1;
            stuntTime += kFrameTime;
            if (onlyStunts && stunts.count > 0) {
                SetResult(1);
            }
        } else {
            stuntsDone = 0;
        }
        Challenge::Update();
        if (!all && got >= needed) {
            SetResult(4);
        }
    }
    // A pass is done only once stuntTime exceeds finishDelay. Any other nonzero result is done immediately.
    virtual int IsDone(void) const {
        f32 delay = finishDelay;
        if (IsPassed()) {
            return stuntTime > delay;
        }
        return result != 0;
    }
    // Result 1 is a pass; read by IsDone, DrawResults, the timer draw and the level-up check.
    virtual int IsPassed(void) const { return result == 1; }
    // While unfinished, maps TutorialEvent 1 (Turbo Jump), 2 (nice landing), 3 (Star token) and 4 ("?" bubble) to
    // Notify at rank 5; then the base challenge receives every event (0: a wreck).
    virtual void Event(int event, int car, int value) {
        if (!IsDone()) {
            switch (event) {
            case 2:
                Notify(0x10, car, 5);
                break;
            case 1:
                Notify(0x11, car, 5);
                break;
            case 3:
                Notify(0x12, car, 5);
                break;
            case 4:
                Notify(0x13, car, 5);
                break;
            }
        }
        Challenge::Event(event, car, value);
    }
    virtual int Draw(int a);
    virtual int DrawResults(int a);
    // A player stunt completes every matching requirement whose rank (stars) it meets or exceeds. A TRUCK SMASH (type
    // 12) counts for car_hit_car (found as 11); type 5 would count for close_call (4), but no tracker is type 5.
    virtual void Notify(s32 type, int car, int rank) {
        if (gCarBodies[car]->type == 'PCAR' && done < stunts.count && !IsDone()) {
            int i;
            for (i = 0; i < stunts.count; i++) {
                StuntReq* r = &stunts[i];
                if (!r->done && (r->type == type || (r->type == 4 && type == 5) || (r->type == 11 && type == 12)) &&
                    r->rank <= rank) {
                    r->done = 1;
                    done++;
                }
            }
        }
    }

    // StuntChallenge::Update treats an empty list as complete here,
    // but a stunts-only pass still requires at least one stunt.
    int AllStunts(void) {
        int i;
        for (i = 0; i < stunts.count; i++) {
            if (!stunts[i].done) {
                return 0;
            }
        }
        return 1;
    }

    // Required stunts, one per "stunt" child (4 at most); with none, AllStunts counts them all done.
    FixedSimpleArray<StuntReq, 4> stunts;  // offset 0x570
    // Stunts done this try; Notify stops counting once it reaches the list's count.
    s32 done;                   // offset 0x5AC
    // "only_stunts" (10 of 18): all the stunts pass it; crossing the line first still fails it (4).
    u8 onlyStunts;              // offset 0x5B0
    // Seconds the stunts have all been done; a pass is done only once this passes finishDelay.
    f32 stuntTime;              // offset 0x5B4
    // "finish_delay", 1 s by default (2.5 in two challenges): how long a pass waits before it is done.
    f32 finishDelay;            // offset 0x5B8
};

// A freestyle challenge: reach a score in the time. No challenge in the game data has this type, and nothing
// sends event 5, so it can only time out.
class FreestyleChallenge : public Challenge {
public:
    // Unused: (see top) uses the last stunt child's score threshold for the freestyle
    // challenge. With no stunt child the threshold stays zero.
    FreestyleChallenge(ValueNode* n) : Challenge(n) {
        ValueNode* s;
        int i;
        threshold = 0;
        for (i = 0; (s = n->GetChildAt(i)) != 0; i++) {
            if (strcasecmp(s->GetName(), "stunt") == 0) {
                threshold = s->GetIntValue("score_threshold");
            }
        }
    }
    // Unused: no shipped challenge has type "freestyle". Does nothing.
    virtual ~FreestyleChallenge(void) {}
    // Unused: (see top) the freestyle tutorial clears its score and end flags on start.
    // Only positive challenge indices start a ring set, at index minus one.
    virtual void Start(void) {
        Challenge::Start();
        passedScore = 0;
        ended = 0;
        f574 = 0.0f;
        if (gTutorialChallengeIndex > 0) {
            StartRingChalSet(0, 0, gTutorialChallengeIndex - 1);
        }
    }
    // Unused: no freestyle challenge ships. Returns passedScore, which only event 5 (never sent) sets.
    virtual int IsPassed(void) const { return passedScore; }
    // Unused: (see top) event 5 would end an unfinished challenge and pass it at or above the score threshold.
    // The TutorialEvent calls in game code send only events 0 through 4.
    virtual void Event(int event, int car, int value) {
        if (event == 5 && !ended) {
            if (value >= threshold) {
                passedScore = 1;
            }
            ended = 1;
        }
    }
    // Unused: (see top) sets ended once time passes limit, then runs Challenge::Update either way.
    virtual void Update(void) {
        if (OutOfTime()) {
            ended = 1;
        }
        Challenge::Update();
    }
    // Unused: no freestyle challenge ships. True once time has passed limit; its Update and DrawResults test it.
    int OutOfTime(void) { return time > limit; }
    // Unused: (see top) calls Challenge::Draw while freestyle has not ended; returns zero either way.
    virtual int Draw(int a) {
        if (!ended) {
            return Challenge::Draw(a);
        }
        return 0;
    }
    virtual int DrawResults(int a);
    // Unused: no freestyle challenge ships. Returns ended.
    virtual int IsDone(void) const { return ended; }
    // Unused: no freestyle challenge ships. Returns ended as well, without waiting for continue.
    virtual int IsLeaving(void) { return ended; }

    // Unused: set by event 5 at or over the threshold; IsPassed returns it.
    u8 passedScore;  // offset 0x56C
    // Unused: set by event 5 or by running out of time; IsDone and IsLeaving return it.
    u8 ended;        // offset 0x56D
    // Unused: the last "stunt" child's "score_threshold", 0 without one.
    s32 threshold;   // offset 0x570
    // Unused: only zeroed at Start.
    f32 f574;        // offset 0x574
};

// The challenge list screen.
class ChalList : public Task {
    void DrawEntries(TextElem* e1, TextElem* e2, GartElem* but, GartElem* star);
public:
    // Does nothing; CreateTutorialChallenges makes the one list, first in gTutorialChallenges.
    ChalList(void) {}
    // Does nothing; ShutdownTutorialChallenges deletes the list along with the challenges.
    virtual ~ChalList(void) {}
    // Starts the challenge list at selection 1 with pick and done cleared.
    virtual void Init(void) {
        sel = 1;
        pick = 0;
        done = 0;
        exit = 0;
        told = 0;
    }
    // Does nothing; ShutdownTutorialChallenges calls it.
    virtual void Shutdown(void) {}
    // Does nothing; LoadTutorialAssets calls it.
    virtual void Load(void) {}
    // Does nothing; UnloadTutorialAssets calls it.
    virtual void Unload(void) {}
    virtual void Update(void);
    virtual void Start(void);
    // Returns done (a pick started a challenge or left); DrawTutorial and IsTutorialDone ask it.
    virtual int IsDone(void) const { return done; }
    // Unused: nothing asks the list whether it passed. Returns done.
    virtual int IsPassed(void) const { return done; }
    // Returns done as well; IsTutorialTaskLeaving asks it.
    virtual int IsLeaving(void) { return done; }
    virtual int Key(int k);
    // No intro for the list (0 s); GetTutorialIntroTime passes it on.
    virtual f32 IntroTime(void) { return 0.0f; }
    // No start place on the list screen (0); QueryTutorialTask asks it.
    virtual int Query(void* out, int car, int mode) { return 0; }
    // Does nothing; TutorialEvent forwards race events to it while the list is up.
    virtual void Event(int event, int car, int value) {}
    virtual int Draw(int a);
    // Draws nothing and returns 1; DrawTutorial calls it once the list is done.
    virtual int DrawResults(int a) { return 1; }
    // Saves the tips camera pose and field of view for view 0, then queues kCamSavedPose for all views.
    virtual void Camera(void) {
        ValMatrix cam;
        f32 fov;
        GetTipsCamera(&cam, &fov);
        SetSavedCameraPose(&cam, 0, fov);
        SetRacingCamera(kCamSavedPose, -1);
    }
    // Does nothing; DrawTutorial3D calls it while the list is up.
    virtual void Draw3D(void) {}
    // No stunts on the list screen (0); TutorialAllowsStunts asks it.
    virtual int AllowStunts(void) { return 0; }
    // 0 on the list screen; TutorialAllowsPause asks it (it gates only the missing-controller menu).
    virtual int AllowPause(void) { return 0; }
    // Unused: the list draws rows 1 and up, so nothing asks row 0, the list, for its title.
    virtual const char* Title(void) { return "Challenge List"; }

    // Set by X; the next Update clears it and starts challenge sel, or ends the race on the last entry.
    u8 pick;  // offset 0x4
    // Set when a pick starts a challenge or leaves; IsDone, IsPassed and IsLeaving return it.
    u8 done;  // offset 0x5
    // Only ever 0 (Init, Start and the prompt's S clear it), so the exit prompt never shows.
    u8 exit;  // offset 0x6
    // Set when it asks for popup 8, on the pass that takes gTutorialLevel past the mandatory challenges.
    u8 told;  // offset 0x7
    // Highlighted row, 1 to gTutorialChallenges.count (the last is the exit); Up/Down skip locked rows.
    s32 sel;  // offset 0x8
};

class ChalSubTaskMgr : public CSubTaskMgr {
public:
    // Once the lesson is done, sets flags 0x1150 (a full stop, aiflags.h) and returns 1. Otherwise returns 0.
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) {
        if (IsTutorialDone()) {
            *flags |= 0x1150;
            return 1;
        }
        return 0;
    }
    // With a car body, zeroes speed before asking the selected challenge for its start speed. Always returns 0.
    virtual int GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) {
        if (gCarBodies[car]) {
            *speed = 0.0f;
            gTutorialChallenges[gTutorialChallengeIndex]->GetStartSpeed(speed, car);
        }
        return 0;
    }
    // Lets every car count laps (1); as gDeityAI in a challenge event, CanCountCarLapCrossings asks it.
    virtual int CanCountLaps(int car, s32 ai) { return 1; }
    // Unused: nothing calls the subtask manager's vf1C slot. Returns 0.
    virtual int vf1C(int x) { return 0; }
};

}  // namespace

namespace {

}  // namespace

// gTutorialLevel less the challenges of earlier tutorial events (set by RunTutorialEvent): this event's level.
int GetTutorialLevelInEvent(void) { return gTutorialLevel - gTutorialChallengesBefore; }

// Clears gCurrentTutorialTask, pushes a ChalList, then for each "challenge" child of the race event's node pushes a
// StuntChallenge (type "stunt") or a FreestyleChallenge (type "freestyle"); other types add nothing.
void CreateTutorialChallenges(void) {
    int i;
    EventInfo* e = GetEvent(GetPhysicsRaceOpts()->event);
    ValueNode* n;
    gCurrentTutorialTask = 0;
    gTutorialChallenges.Push(new ("ChalList") ChalList);
    i = 0;
    for (n = e->node->GetChildAt(i++); n; n = e->node->GetChildAt(i++)) {
        if (strcasecmp(n->GetName(), "challenge") == 0) {
            const char* type = n->GetValue("type");
            if (strcasecmp(type, "stunt") == 0) {
                gTutorialChallenges.Push(new ("StuntChallenge") StuntChallenge(n));
            } else if (strcasecmp(type, "freestyle") == 0) {
                gTutorialChallenges.Push(new ("FreestyleChallenge") FreestyleChallenge(n));
            }
        }
    }
}

// Escape menu choice 3 (quit) during a tutorial goes back to the challenge list (index 0) and restarts the
// physics; returns 1. Returns 0 otherwise.
int HandleTutorialQuitChoice(int choice) {
    if (IsTutorialTaskActive()) {
        switch (choice) {
        case 3:
            gTutorialChallengeIndex = 0;
            RestartPhysics();
            return 1;
        }
    }
    return 0;
}

// With the challenge list layout loaded, draws the popup_box (0x96FFFFFF) and popup_title boxes with popup_box_art,
// the message at popup_msg wrapped to popup_box's width less 34, the title in popup_title_elem and "continue".
void DrawTutorialPopup(const char* title, const char* msg) {
    if (gChallengeListLayout) {
        GartElem* box = gChallengeListLayout->FindGart("popup_box");
        GartElem* head;
        TextElem* t;
        f32 x;
        f32 y;
        if (box) {
            box->DrawOverlayBox(0x96FFFFFF, gChallengeListLayout->FindSet("popup_box_art"));
        }
        head = gChallengeListLayout->FindGart("popup_title");
        if (head) {
            head->DrawOverlayBox(-1, gChallengeListLayout->FindSet("popup_box_art"));
        }
        t = gChallengeListLayout->Find("popup_msg");
        LayoutToScreenPos(&x, &y, t->pos.x, t->pos.y, t->elemJust);
        DrawFormattedText(t->scale, t->color, t->just, x, y, box->w - 34.0f, "%s", msg);
        DrawLayoutTextF(gChallengeListLayout, "popup_title_elem", "%s", title);
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
    }
}


// The number of challenges in the first n tutorial events.
int CountChallengesBeforeSet(int n) {
    int total = 0;
    int i;
    for (i = 0; i < n; i++) {
        total += CountEventChallenges(FindTutorialEvent(i));
    }
    return total;
}

void CreateTutorialChallenges(void);

// Reads the save slot's tutorial_level (default 1) into gTutorialLevel and gTutorialPrevLevel, clears the new-level
// and no-click flags, creates and inits the challenges; the current task is the list (index 0) when there are
// challenges, otherwise none (index -1).
void InitTutorial(void) {
    int i;
    int slot = IdentGetCurrentSlot();
    gTutorialLevel = 1;
    SyncOptionInt(slot + 0xC, gTutorialLevelKey, &gTutorialLevel);
    gTutorialPassedNewLevel = 0;
    gTutorialPrevLevel = gTutorialLevel;
    gTutorialKeyNoClick = 0;
    CreateTutorialChallenges();
    if (gTutorialChallenges.count > 1) {
        gTutorialChallengeIndex = 0;
        gCurrentTutorialTask = gTutorialChallenges[0];
    } else {
        gCurrentTutorialTask = 0;
        gTutorialChallengeIndex = -1;
    }
    for (i = 0; i < gTutorialChallenges.count; i++) {
        gTutorialChallenges[i]->Init();
    }
}

// Saves the tutorial level in the options, shuts down and deletes each challenge, and clears the current one.
void ShutdownTutorialChallenges(void) {
    int i;
    SetOptionInt(IdentGetCurrentSlot() + 0xC, gTutorialLevelKey, gTutorialLevel);
    for (i = 0; i < gTutorialChallenges.count; i++) {
        gTutorialChallenges[i]->Shutdown();
        delete gTutorialChallenges[i];
    }
    gTutorialChallenges.count = 0;
    gCurrentTutorialTask = 0;
}

// Loads the challenge list and tutorial overlay layouts, the bar, pass, fail and timer textures and the box art, and
// loads each challenge.
void LoadTutorialAssets(void) {
    int i;
    gChallengeListLayout = LoadOverlayLayout("challist.val");
    gTutorialOverlayLayout = LoadOverlayLayout("tutovr.val");
    gTutorialBarTopTexture = LoadTextureByName("bar1_top.tex", 0);
    gTutorialBarBottomTexture = LoadTextureByName("bar1_bot.tex", 0);
    gTutorialPassTexture = LoadTextureByName("tut_pass.tex", 0);
    gTutorialFailTexture = LoadTextureByName("tut_fail.tex", 0);
    gTutorialTimerTexture = LoadTextureByName("tut_timer.tex", 0);
    gTutorialBoxArt = gArtGet("tut_box.art");
    for (i = 0; i < gTutorialChallenges.count; i++) {
        gTutorialChallenges[i]->Load();
    }
}

// Forgets the five tutorial textures (bar top and bottom, pass, fail, timer) and the box art, deletes the challenge
// list and overlay layouts when they are set, and calls Unload on each challenge.
void UnloadTutorialAssets(void) {
    int i;
    gxForgetTexture(gTutorialBarTopTexture);
    gxForgetTexture(gTutorialBarBottomTexture);
    gxForgetTexture(gTutorialPassTexture);
    gxForgetTexture(gTutorialFailTexture);
    gxForgetTexture(gTutorialTimerTexture);
    gArtForget(gTutorialBoxArt);
    if (gChallengeListLayout) {
        delete gChallengeListLayout;
    }
    if (gTutorialOverlayLayout) {
        delete gTutorialOverlayLayout;
    }
    for (i = 0; i < gTutorialChallenges.count; i++) {
        gTutorialChallenges[i]->Unload();
    }
}

// Takes the challenge at the current index (when valid) as the current one; starts the current one, if any; clears the
// no-click flag.
void StartTutorialChallenge(void) {
    if (gTutorialChallengeIndex >= 0 && gTutorialChallengeIndex < gTutorialChallenges.count) {
        gCurrentTutorialTask = gTutorialChallenges[gTutorialChallengeIndex];
    }
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Start();
    }
    gTutorialKeyNoClick = 0;
}

// Updates the current challenge, if any.
void UpdateTutorial(void) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Update();
    }
}

// Passes the event to the current challenge, if any.
void TutorialEvent(int event, int car, int value) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Event(event, car, value);
    }
}

// Draws the current challenge: its results when it is done, else its normal view. 0 without one.
int DrawTutorial(void) {
    if (gCurrentTutorialTask) {
        if (gCurrentTutorialTask->IsDone()) {
            return gCurrentTutorialTask->DrawResults(0);
        }
        return gCurrentTutorialTask->Draw(0);
    }
    return 0;
}

// Draws the current challenge's 3D part, if any.
void DrawTutorial3D(void) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Draw3D();
    }
}

// Gives key to the current task's Key (the first argument is unused). When it handles the key, plays
// PlayDashAcceptSound unless gTutorialKeyNoClick is set, clears that flag and returns 1; returns 0 when there is no
// task or it declines.
int HandleTutorialKey(int unused, int key) {
    if (gCurrentTutorialTask && gCurrentTutorialTask->Key(key)) {
        if (!gTutorialKeyNoClick) {
            PlayDashAcceptSound();
        }
        gTutorialKeyNoClick = 0;
        return 1;
    }
    return 0;
}

// The current task's intro wait before the green flag (GetArenaIntroTime uses it): 5 s for a challenge, 0 for the
// list or with no task.
f32 GetTutorialIntroTime(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->IntroTime();
    }
    return 0.0f;
}

// Returns the current tutorial task's IsLeaving result, or zero without a task.
int IsTutorialTaskLeaving(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->IsLeaving();
    }
    return 0;
}

// Whether the current challenge is done; 0 without one.
int IsTutorialDone(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->IsDone();
    }
    return 0;
}

// Forwards the respawn output, car and mode to the current tutorial task's Query, or returns zero without a task.
int QueryTutorialTask(Respawn* out, int car, int mode) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->Query(out, car, mode);
    }
    return 0;
}

// Lets the current challenge set the camera, if any.
void UpdateTutorialCamera(void) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Camera();
    }
}

// True while a tutorial task is current; race modes, awards, escape menu, intros and start/finish line test it.
int IsTutorialTaskActive(void) { return gCurrentTutorialTask != 0; }

// Returns the current tutorial task's AllowStunts result, defaulting to 1 when no task is active.
int TutorialAllowsStunts(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->AllowStunts();
    }
    return 1;
}

// Returns the current tutorial task's AllowPause result, defaulting to 1 when no task is active.
int TutorialAllowsPause(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->AllowPause();
    }
    return 1;
}

// Returns a new challenge subtask manager if the current event has a challenge child, otherwise null.
CSubTaskMgr* CreateChallengeSubTaskMgr(void) {
    ValueNode* v = GetEvent(GetPhysicsRaceOpts()->event)->node;
    if (HasChild(v, "challenge")) {
        return new ("chalsubtaskmgr") ChalSubTaskMgr;
    }
    return 0;
}

// The saved tutorial level of the current slot; when none is saved, stores and returns 1.
s32 GetTutorialLevel(void) {
    s32 v;
    int slot = IdentGetCurrentSlot();
    v = 1;
    SyncOptionInt(slot + 0xC, gTutorialLevelKey, &v);
    return v;
}


// The number of challenges in the tutorial events marked mandatory (5: only Basics 1 is).
int CountMandatoryChallenges(void) {
    int n = CountTutorialEvents();
    int total = 0;
    int i;
    for (i = 0; i < n; i++) {
        EventInfo* e = GetEvent(FindTutorialEvent(i));
        if (e->node->GetBool("mandatory", 0)) {
            total += CountEventChallenges(e->id);
        }
    }
    return total;
}

// Unused: (see top) stores one past the total challenge count as the current slot's tutorial level.
void CompleteAllTutorials(void) {
    int n;
    int total;
    n = CountChallengesBeforeSet(CountTutorialEvents() - 1);
    total = CountEventChallenges(FindTutorialEvent(CountTutorialEvents() - 1));
    total += n;
    SetOptionInt(IdentGetCurrentSlot() + 0xC, gTutorialLevelKey, total + 1);
}

// The index of the event whose "tutorial" value is n, or -1.
int FindTutorialEvent(int n) {
    int i;
    for (i = 0; i < GetNumEvents(); i++) {
        if (n == GetEvent(i)->node->GetInt("tutorial", -999)) {
            return i;
        }
    }
    return -1;
}

// The number of events with a "tutorial" value 0, 1, 2, ... in a row.
int CountTutorialEvents(void) {
    int n = 0;
    while (FindTutorialEvent(n) >= 0) {
        n++;
    }
    return n;
}

// Runs tutorial event n for one player: the last key channel's pad, the slot's name, and the event's player_car
// and player_color when set. gTutorialEvent and gTutorialChallengesBefore are set while it runs; then it clears
// the player and the achievement session and saves the memory card.
void RunTutorialEvent(int n) {
    EventInfo* e;
    u32 color;
    int ev;
    s32 driver;
    s32 vehicle;
    RaceStandings standings;
    GetTutorialLevel();
    ev = FindTutorialEvent(n);
    e = GetEvent(ev);
    int playerCount = 1;
    LeagueSetPlayerCount(playerCount);
    for (int player = 0; player < playerCount; player++) {
        SetPlayerController(GetLastKeyChannel(), player);
        driver = GetDriver(player)->id;
        vehicle = GetDriverVehicle(driver)->id;
        if (e->node->Has("player_car")) {
            vehicle = FindVehicleNamed(e->node->GetValue("player_car"), 0)->id;
        }
        color = GetDriver(driver)->color;
        if (e->node->Has("player_color")) {
            s32 c = e->node->GetIntValue("player_color");
            color = FindVehicle(vehicle)->colors[c];
        }
        SetPlayerName(IdentGetSlotName(IdentGetCurrentSlot()), player);
        SetPlayer(player, driver, vehicle, color);
    }
    gTutorialEvent = n;
    gTutorialChallengesBefore = CountChallengesBeforeSet(n);
    RunEventByIndex(ev, &standings);
    gTutorialEvent = -1;
    gTutorialChallengesBefore = -1;
    LeagueClearPlayer(0);
    AchievementsClearSession();
    GetTutorialLevel();
    SaveMemCard();
}

// The number of "challenge" children of the event's node.
int CountEventChallenges(int event) {
    EventInfo* e = GetEvent(event);
    int count = 0;
    int i = 0;
    ValueNode* n;
    for (;;) {
        n = e->node->GetChildAt(i++);
        if (!n) {
            break;
        }
        if (strcasecmp(n->GetName(), "challenge") == 0) {
            count++;
        }
    }
    return count;
}

// HandleEscapeMenuChoice's tutorial hook: HandleTutorialQuitChoice, where quit goes back to the list.
int HandleTutorialMenuChoice(int choice) { return HandleTutorialQuitChoice(choice); }

namespace {

// For each player car, the first active line containing it stops the scan; only an entry counts, moving along dir
// (dot over 0.1). The radius pickup branch is for point tokens (none, see top).
inline void Challenge::Collect(void) {
    int n;
    CarBody* car;
    TutorialToken* t;
    int j;
    for (n = 0; n < GetRacerCount(); n++) {
        if (gCarBodies[n]->type == 'PCAR') {
            car = gCarBodies[n];
            for (j = 0; j < tokens.count; j++) {
                t = &tokens[j];
                if (t->active) {
                    if (t->path) {
                        if (IsCarInBound(car, t->path)) {
                            if (!t->crossed[n]) {
                                V2C v;
                                v.SetXZ(car->vel);
                                if (Len2(v.x, v.y) > 0.001f) {
                                    f32 inv = 1.0f / (f32)sqrt(Len2(v.x, v.y));
                                    ScaleVector2f(&v, &v, inv);
                                    if (Dot2D(v.x, v.y, t->dir.x, t->dir.y) > 0.1f) {
                                        got++;
                                        t->active = 0;
                                        snd->Play();
                                    }
                                }
                            }
                            t->crossed[n] = 1;
                            break;
                        } else if (t->active) {
                            t->crossed[n] = 0;
                        }
                    } else if (PSVECSquareDistance(&t->pos, &car->mtx.pos) < radius * radius) {
                        got++;
                        t->active = 0;
                        snd->Play();
                        break;
                    }
                }
            }
        }
    }
}

// After ChallengeBase::Update, until done: collects tokens and counts time, setting result 3 once time reaches limit
// and 1 when got >= needed while stuntsDone. Once done: first returns to the car camera and finishes every car, then
// counts resultsTime; on cont, raises gTutorialLevel if the next level was passed, goes back to the list and restarts
// the physics.
inline void Challenge::Update(void) {
    ChallengeBase::Update();
    if (!IsDone()) {
        Collect();
        time += kFrameTime;
        if (time >= limit) {
            SetResult(3);
        }
        if (got >= needed && stuntsDone) {
            SetResult(1);
            passed = 1;
        }
    } else {
        if (FAbs(resultsTime) <= FLT_EPSILON) {
            StartReturnToCarCam(0);
            for (int i = 0; i < GetRacerCount(); i++) {
                GetGameMode()->OnCarFinish(gCarBodies[i], i);
            }
        }
        resultsTime += kFrameTime;
        if (cont) {
            if (IsPassed() && GetTutorialLevelInEvent() == gTutorialChallengeIndex) {
                gTutorialPassedNewLevel = 1;
                gTutorialPrevLevel = gTutorialLevel;
                gTutorialLevel++;
            } else {
                gTutorialPassedNewLevel = 0;
            }
            gTutorialChallengeIndex = 0;
            if (gTutorialChallenges.count > 0) {
                RestartPhysics();
            }
        }
    }
}

// Wrapped boundary index (index modulo the point count).
static inline int WrapBoundIndex(const Bound* boundary, int index) {
    return index % boundary->n;
}

// Squared length of the boundary edge ending at point index (wrapped).
static inline f32 BoundEdgeLen2(const V2* pts, const Bound* boundary, int index) {
    return CalculateDistanceSquared(&pts[WrapBoundIndex(boundary, index - 1)],
                                    &pts[WrapBoundIndex(boundary, index)]);
}

}  // namespace

// Makes the token a line on the boundary p: ends are the longest edge's end points at height 0 and mid their middle;
// dir is that edge's unit normal, toward the next point's side (for the shipped triangles, the far corner): Collect
// counts an entry only while the car moves along dir. Clears crossed and arms the token.
inline void TutorialToken::SetLine(Bound* p, const V2* points) {
    path = p;
    int best = -1;
    f32 max = -999.0f;
    for (int k = 1; k <= p->n; k++) {
        f32 length = BoundEdgeLen2(points, p, k);
        if (length > max) {
            max = length;
            best = k;
        }
    }
    V2* pa = &p->pts[WrapBoundIndex(p, best - 1)];
    FromGround(&ends[0], pa);
    V2* pb = &path->pts[best % path->n];
    FromGround(&ends[1], pb);
    V2 a;
    a.x = ends[0].x;
    a.y = ends[0].z;
    V2 b;
    b.x = ends[1].x;
    b.y = ends[1].z;
    AddVector2D(&mid, &a, &b);
    mid.x *= 0.5f;
    mid.y *= 0.5f;
    V2* c = &path->pts[(best + 1) % path->n];
    V2 d1;
    CalculateVectorDifference(&d1, c, &b);
    V2 d2;
    d2.x = a.x - b.x;
    d2.y = a.y - b.y;
    ValVec3 e1;
    FromGround(&e1, &d1);
    ValVec3 e2;
    FromGround(&e2, &d2);
    PSVECNormalize(&e1, &e1);
    PSVECNormalize(&e2, &e2);
    ValVec3 n3;
    PSVECCrossProduct(&e1, &e2, &n3);
    if (n3.y > 0.0f) {
        dir.x = a.x - mid.x;
        dir.y = a.y - mid.y;
    } else {
        dir.x = b.x - mid.x;
        dir.y = b.y - mid.y;
    }
    // Turn the direction a quarter turn and make it one long.
    f32 z = dir.x;
    dir.x = -dir.y;
    dir.y = z;
    f32 inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
    dir.x *= inv;
    dir.y *= inv;
    for (int i = 0; i < kRaceCarSlots; i++) {
        crossed[i] = 0;
    }
    active = 1;
}

namespace {

// Loads growcoin.mod (radius is half its largest box dimension), zonelite.tex and levelup.sfx. Model failure
// calls silent DebugPrint. Reads draw_pillars and pillar_color (-1 on parse failure). An end child adds a
// line token from its boundary and increments needed. The model gates Draw3D and sizes coin tokens, which
// nothing creates. The model itself is never drawn.
inline void Challenge::Init(void) {
    ValueNode* n;
    const char* name = "growcoin.mod";
    model = mrModelLoad(name, 0, 0);
    if (model == -1) {
        DebugPrint("Couldn't load challenge token model %s", name);
    } else {
        f32 box[6];
        f32 m;
        f32 w;
        GetModelBox(model, box);
        m = box[5] - box[4];
        w = box[3] - box[2];
        m = MaxF(w, m);
        w = box[1] - box[0];
        m = MaxF(w, m);
        radius = m / 2.0f;
    }
    tex = LoadTextureByName("zonelite.tex", 0);
    snd = CreateSound2D("levelup.sfx", kSndClassCountdown);
    pillars = node->GetBool("draw_pillars", 0);
    if (sscanf(node->GetString("pillar_color", "#ffffff00"), "#%x", &color) != 1) {
        color = -1;
    }
    n = node;
    tokens.count = 0;
    if (n && HasChild(n, "end")) {
        TutorialToken* t = tokens.Add();
        Bound* p = ParseBoundPoints(n->FindChild("end"));
        const V2* points = p->pts;
        t->SetLine(p, points);
        needed++;
    }
}

// Frees the token paths, the sound, the texture and the model.
inline void Challenge::Shutdown(void) {
    int i;
    for (i = 0; i < tokens.count; i++) {
        if (tokens[i].path) {
            MemFreeType1(tokens[i].path);
        }
    }
    delete snd;
    gxForgetTexture(tex);
    mrModelUnload(model);
}

// Once the challenge is done: more than 4.0f after resultTime, saves the tips camera pose and calls
// SetRacingCamera(kCamSavedPose, -1); before that, SetRacingCamera(kCamNamedBlend, -1).
inline void Challenge::Camera(void) {
    if (IsDone()) {
        if (gPhysicsTime - resultTime > 4.0f) {
            ValMatrix cam;
            f32 fov;
            GetTipsCamera(&cam, &fov);
            SetSavedCameraPose(&cam, 0, fov);
            SetRacingCamera(kCamSavedPose, -1);
        } else {
            SetRacingCamera(kCamNamedBlend, -1);
        }
    }
}

// Sets the render ambient color to -0x100 and the light color to 0, restoring both after. When model is not -1 and
// pillars is set, draws a light wall (2 points, color, tex) through the ends of each active token that has a path.
inline void Challenge::Draw3D(void) {
    s32 z = SetRenderAmbientColor(-0x100);
    s32 c = SetRenderLightColor(0);
    if (model != -1) {
        int i;
        for (i = 0; i < tokens.count; i++) {
            TutorialToken* t = &tokens[i];
            if (t->active && t->path && pillars) {
                DrawLightWall(t->ends, 2, color, tex, 0);
            }
        }
    }
    SetRenderAmbientColor(z);
    SetRenderLightColor(c);
}

// Draws the top and bottom challenge bars with their respective tutorial textures.
static inline void DrawBars(void) {
    DrawArtElem(gChallengeListLayout->FindArt("bar_top"), -1, gTutorialBarTopTexture);
    DrawArtElem(gChallengeListLayout->FindArt("bar_bot"), -1, gTutorialBarBottomTexture);
}

// The heads of the results screen: the picture and its title.
static inline void DrawPassedHead(void) {
    DrawArtElem(gChallengeListLayout->FindArt("results_art"), -1, gTutorialPassTexture);
    DrawLayoutTextF(gChallengeListLayout, "results1", GetLocalizedString("Tutorial:PASSED_HEAD"));
}

// Draws the failure art and the localized failed heading in the challenge results layout.
static inline void DrawFailedHead(void) {
    DrawArtElem(gChallengeListLayout->FindArt("results_art"), -1, gTutorialFailTexture);
    DrawLayoutTextF(gChallengeListLayout, "results1", GetLocalizedString("Tutorial:FAILED_HEAD"));
}

// The text of the results screen, and "continue" once it can be left.
inline void Challenge::DrawResultsText(const char* body) {
    TextElem* t = gChallengeListLayout->Find("results2");
    ArtElem* art = gChallengeListLayout->FindArt("results_art");
    if (t && art) {
        f32 y;
        f32 x;
        LayoutToScreenPos(&x, &y, t->pos.x, t->pos.y, t->elemJust);
        DrawFormattedText(t->scale, t->color, t->just, x, y, art->w - 100.0f, "%s", body);
    }
    if (resultsTime > 0.5f) {
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
    }
}

// The countdown timer from Challenge::Draw; DrawTutorial calls it until the stunt challenge is done.
inline int StuntChallenge::Draw(int a) { return Challenge::Draw(a); }

// Draws the bars and the passed head with "Tutorial:PASSED_BODY", or the failed head with "Tutorial:FAILED_BODY_STUNT"
// (result 4), "Tutorial:FAILED_BODY_CRASH" (result 2), else "Tutorial:FAILED_BODY_TIME". Returns 1.
inline int StuntChallenge::DrawResults(int a) {
    const char* body;
    DrawBars();
    if (IsPassed()) {
        DrawPassedHead();
        body = GetLocalizedString("Tutorial:PASSED_BODY");
    } else {
        DrawFailedHead();
        if (result == 4) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_STUNT");
        } else if (result == 2) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_CRASH");
        } else {
            body = GetLocalizedString("Tutorial:FAILED_BODY_TIME");
        }
    }
    DrawResultsText(body);
    return 1;
}

// Unused: (see top) draws the bars and the passed head with "Tutorial:PASSED_BODY", or the failed head with
// "Tutorial:FAILED_BODY_TIME" when out of time, else "..._CRASH" when crashed, else "..._STUNT". Returns 1.
inline int FreestyleChallenge::DrawResults(int a) {
    const char* body;
    DrawBars();
    if (IsPassed()) {
        DrawPassedHead();
        body = GetLocalizedString("Tutorial:PASSED_BODY");
    } else {
        DrawFailedHead();
        if (OutOfTime()) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_TIME");
        } else if (crashed) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_CRASH");
        } else {
            body = GetLocalizedString("Tutorial:FAILED_BODY_STUNT");
        }
    }
    DrawResultsText(body);
    return 1;
}

// HandleTutorialKey sends keys here while the challenge list is active.
// Up and down skip locked rows. The exit prompt's keys never run (see below).
inline int ChalList::Key(int k) {
    // Only when not fading: Up/Down wrap through the unlocked entries plus the last one, 'X' picks; Esc is eaten
    // with no click.
    if (GetWorld()->fade == 0) {
        if (!exit) {
            switch (k) {
            case kKeyUp: {
                int s = --sel;
                if (s < 1) {
                    sel = gTutorialChallenges.count;
                } else if (s > gTutorialChallenges.count) {
                    sel = 1;
                } else if (s > GetTutorialLevelInEvent() && s < gTutorialChallenges.count) {
                    sel = GetTutorialLevelInEvent();
                }
                UpdateUIPulse(1);
                return 1;
            }
            case kKeyDown: {
                int s = ++sel;
                if (s < 1) {
                    sel = gTutorialChallenges.count;
                } else if (s > gTutorialChallenges.count) {
                    sel = 1;
                } else if (s > GetTutorialLevelInEvent() && s < gTutorialChallenges.count) {
                    sel = gTutorialChallenges.count;
                }
                UpdateUIPulse(1);
                return 1;
            }
            case 'X':
                pick = 1;
                return 1;
            case kKeyEscape:
                gTutorialKeyNoClick = 1;
                return 1;
            }
        } else {
            // On the exit prompt, 'X' confirms the final exit slot and 'S' cancels back to the list. Never
            // reached: nothing sets exit to 1 (Init, Start and this branch only clear it).
            switch (k) {
            case 'X':
                sel = gTutorialChallenges.count;
                pick = 1;
                return 1;
            case 'S':
                exit = 0;
                return 1;
            }
        }
    }
    return 0;
}

// Opens the challenge list: selects the level reached when a new tutorial level was passed (not past the count),
// clears pick, exit and done, moves the lap banner line out of the way, switches to the "challist" camera and queues
// the Congratulations popup. Only ChalList::Update shows it, once, after Basics 1 is first completed; any other time
// the next restart empties the popup queue and it is never seen.
inline void ChalList::Start(void) {
    V2 b;
    V2 a;
    SetChalListOpenRequest(1);
    int n = GetTutorialLevelInEvent();
    if (gTutorialPassedNewLevel && n <= gTutorialChallenges.count) {
        sel = n;
    }
    if (sel >= gTutorialChallenges.count) {
        sel = gTutorialChallenges.count;
    }
    pick = 0;
    exit = 0;
    done = 0;
    b.x = 9999.0f;
    b.y = 9999.0f;
    a.x = 1.0f;
    a.y = 0.0f;
    SetLapBannerLine(&b, &a);
    SetNamedCamera("challist", 0);
    QueuePopup(GetLocalizedString("Tutorial:FINISHED_HEAD"), (GetLocalizedString("Tutorial:FINISHED_BODY")),
               DrawTutorialPopup, 0);
}

// Once a race, on the list after the pass that takes gTutorialLevel past CountMandatoryChallenges (Basics 1 done),
// shows the queued Congratulations popup (popup 8). Holds every car braked at rest at (0, 999 + 20 * i, 0). On a
// pick, clears the open request, marks done and starts lesson sel (StartPhysicsMode 0x8002: fade, restart), or for
// the exit entry fades out and ends the race unless a fade is already running.
inline void ChalList::Update(void) {
    int i;
    if (gTutorialPrevLevel <= CountMandatoryChallenges() && gTutorialLevel > CountMandatoryChallenges() && !told) {
        TryShowPopup(8, 1);
        told = 1;
    }
    for (i = 0; i < gCarBodyCount; i++) {
        CarBody* car = gCarBodies[i];
        ValMatrix m;
        car->SetBrake(1.0f);
        car->SetThrottle(0.0f);
        car->SetSteering(0.0f);
        m = car->mtx;
        m.pos.x = 0.0f;
        m.pos.y = 999.0f + 20.0f * (f32)i;
        m.pos.z = 0.0f;
        ((RigidBody*)car)->SetState(&m, RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
    }
    if (pick) {
        SetChalListOpenRequest(0);
        pick = 0;
        done = 1;
        gTutorialChallengeIndex = sel;
        if (gTutorialChallengeIndex < gTutorialChallenges.count) {
            StartPhysicsMode(0x8002, 0);
        } else {
            FadeOutAndEndRaceIfIdle();
        }
    }
}

}  // namespace
u8 gChallengeElemsWarned;
namespace {

// Draws one row for ChalList::DrawEntries, pulsing the selected row and
// marking progress through the challenges.
static inline void DrawEntry(ChalList* list, TextElem* el, int i, TextElem* e1, TextElem* e2, GartElem* but,
                             GartElem* star) {
    TextElem te = *el;
    GartElem b;
    f32 dx = te.pos.x - e1->pos.x;
    f32 dy = te.pos.y - e1->pos.y;
    b = *but;
    int off = i != list->sel;
    u8 alpha;
    f32 pulse;
    if (i > GetTutorialLevelInEvent() && i != gTutorialChallenges.count) {
        b.color = 0x55FFFFFF;
    }
    b.pos.y += dy;
    b.pos.x += dx;
    DrawLayoutArtPart(gChallengeListLayout, &b, "tutbutton_art", off);
    if (i > GetTutorialLevelInEvent() && i < gTutorialChallenges.count) {
        te.color = e2->color;
    } else {
        te.color = e1->color;
    }
    alpha = 0xFF;
    pulse = 0.0f;
    if (i == list->sel) {
        GetUIPulseGlow(&alpha, &pulse, &te.color, 1);
        b.pos.x -= 0.5f * b.w * pulse;
        b.pos.y -= 0.5f * b.h * pulse;
        b.w *= 1.0f + pulse;
        b.h *= 1.0f + pulse;
        b.color = (b.color & 0xFF0000) | (alpha << 24) | (b.color & 0xFFFF);
        DrawLayoutArtPart(gChallengeListLayout, &b, "tutbutton_art", off);
    }
    if (i != gTutorialChallenges.count) {
        if (i < GetTutorialLevelInEvent()) {
            GartElem d = *star;
            d.pos.y += dy;
            d.pos.x += dx;
            DrawLayoutArtPart(gChallengeListLayout, &d, "pass_dot_art", 2);
        } else {
            int open = i <= GetTutorialLevelInEvent();
            GartElem d = *star;
            d.pos.y += dy;
            d.pos.x += dx;
            if (!open) {
                d.color = 0x55FFFFFF;
            }
            DrawLayoutArtPart(gChallengeListLayout, &d, "pass_dot_art", 3);
        }
    }
    if (i < gTutorialChallenges.count) {
        DrawTextElementf(&te, "%s", gTutorialChallenges[i]->Title());
    } else {
        DrawTextElementf(&te, "%s", GetLocalizedString("Tutorial:EXIT_HEAD"));
    }
}

// When e1 and e2 are set, draws entries 1 to gTutorialChallenges.count (the last is the exit entry) at layout elements
// "elem1", "elem2", etc. The first missing element sets gChallengeElemsWarned and calls silent DebugPrint.
inline void ChalList::DrawEntries(TextElem* e1, TextElem* e2, GartElem* but, GartElem* star) {
    if (e1 && e2) {
        for (int i = 1; i <= gTutorialChallenges.count; i++) {
            char name[0xA];
            TextElem* el;
            SafeSprintf(name, sizeof(name), "elem%d", i);
            el = gChallengeListLayout->Find(name);
            if (el) {
                DrawEntry(this, el, i, e1, e2, but, star);
            } else if (!gChallengeElemsWarned) {
                gChallengeElemsWarned = 1;
                DebugPrint("%s", "Challenge: ran out of elems, have someone check challist.txt");
            }
        }
    }
}

// With exit set, draws the "Tutorial:EXIT_HEAD" / "Tutorial:EXIT_BODY" popup; otherwise pulses the UI while the fade
// alpha is above 100, draws the bars, mode_title, the event's friendly_name as list_title, "continue" and the entries.
// Returns 1. The popup is never drawn: nothing sets exit to 1 (Init, Start and Key only clear it).
inline int ChalList::Draw(int a) {
    if (exit) {
        DrawTutorialPopup(GetLocalizedString("Tutorial:EXIT_HEAD"), GetLocalizedString("Tutorial:EXIT_BODY"));
    } else {
        ::EventInfo* e;
        TextElem* e1;
        TextElem* e2;
        GartElem* but;
        GartElem* star;
        if (GetWorldFadeAlpha() > 100) {
            UpdateUIPulse(1);
        }
        DrawBars();
        e = GetEvent(GetPhysicsRaceOpts()->event);
        DrawTextElemDefault(gChallengeListLayout->Find("mode_title"));
        DrawLayoutTextF(gChallengeListLayout, "list_title", "%s",
                        e->node->GetString("friendly_name", GetEventDisplayName(e->id)));
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
        e1 = gChallengeListLayout->Find("elem1");
        e2 = gChallengeListLayout->Find("elem2");
        but = gChallengeListLayout->FindGart("sel_but");
        star = gChallengeListLayout->FindGart("pass_star");
        DrawEntries(e1, e2, but, star);
    }
    return 1;
}

}  // namespace

struct V2;
namespace {

// Gives the car its start place at each race reset (CarBody::Reset; Help respawns go through the deity) from the
// node's "place_%d" triangle: the middle of its longest side facing the far corner, moved onto racing line 0 and turned
// along it (no challenge sets on_racingline off), put on the ground with "speed" mph forward (kept in startSpeed[car]).
// Returns 1, or 0 with startSpeed[car] 0 when there is no such child.
inline int ChallengeBase::Query(void* out, int car, int mode) {
    startSpeed[car] = 0.0f;
    if (node) {
        char buf[0x10];
        ValueNode* place;
        SafeSprintf(buf, sizeof(buf), "place_%d", car);
        place = node->FindChild(buf);
        if (place) {
            V2 pts[3];
            V2 pos;
            V2 dir;
            int best;
            f32 spd;
            pos.x = 0.0f;
            pos.y = 0.0f;
            dir.x = 0.0f;
            dir.y = 0.0f;
            // Start at the midpoint of place_<car>'s longest triangle side, facing the opposite corner.
            best = LongestTriangleSide(place, pts, &pos);
            f32 inv;
            dir.x = pts[(best + 2) % 3].x - pos.x;
            dir.y = pts[(best + 2) % 3].y - pos.y;
            inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
            ScaleVector2f(&dir, &dir, inv);
            // Optionally snap to racing line 0, drop onto the ground, and apply the configured launch speed.
            if (place->GetBool("on_racingline", 1)) {
                CenterLine it;
                f32 inv;
                it.SetLine(GetRacingLines()->GetRacingLine(0));
                ILPos h;
                it.Locate(&pos, 0, &h, 0);
                h.Pos(&pos);
                h.Dir(&dir);
                inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
                ScaleVector2f(&dir, &dir, inv);
            }
            CarPlace* placement = (CarPlace*)out;
            PlaceCarOnGround(placement, &pos, &dir);
            spd = Mph(place->GetFloat("speed", 0.0f));
            ScaleVector(&placement->vel, placement->place.rot.z, spd);
            startSpeed[car] = spd;
            return 1;
        }
    }
    return 0;
}

}  // namespace
