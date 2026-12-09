// Challenge event path screen (0x8025FE8C-0x80262FCC): the challenge map
// ("EventPath:CHALLENGE_DIFFICULTY_%d_UNLOCKED", "EventPath:CONGRATULATIONS"), its title/message
// popup, the "%s/%s" progress counters and the list descriptors behind it. Written against raw field
// offsets; the large screen routines are still stubs. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/gart.h"
#include "game/sound.h"
#include "game/gamedb.h"
#include "game/menu.h"
#include "game/menustate.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/ease.h"

#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

class VPage {
public:
    virtual ~VPage(void);  // 0x08 (pathclass Contest: slot 0 is __dt__7Contest)
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual u8* v20(void);
    virtual s32 v24(void);
};

extern "C" {
void UiAnimeTick(int, f32*, f32);
void UIHideGroup(int s);
void UpdateUIPulse(int a);
void ShowEventRecordsMenu(u8* p, s32 a);
void ReleaseGTextFont(u8* p);
void UIShowGroup(int s);
}

void operator delete(void* p);

extern "C" f32 GetElapsedSeconds(void);  // seconds

namespace {
class EventNode;
class LevelNode;
struct PathScreenBuf;
}  // namespace
extern PathScreenBuf* gChallengeScreen;

extern bool gChallengeScreenShown;
extern u8 gChallengeUnlockSoundPlayed;
extern u8 gShowingChallengeRecords;
extern u8 gChallengePickingEvent;

void SetNumPlayers(int n);

class TrackTable {
public:
    virtual void v08(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual u32 GetString(const char* key, int def);  // 0x18
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void v54(void);
    virtual void v58(void);
    virtual TrackTable* GetTable(const char* key);   // 0x5C
    bool HasTable(const char* key) { return GetTable(key) != 0; }
};

// garage.cpp's ChassisList as chalpath sees it (made by CreateChassisList, filled by SelectVehicleAndColor, deleted here); a
// distinct name until chalpath can include garage's class.
class GarageChassisList {
public:
    virtual ~GarageChassisList(void);                               // 0x08
    virtual void Add(u32 chassis, int a, int b);              // 0x0C
};

// A challenge event as the map shows it.
class ChalEvent {
public:
    virtual ~ChalEvent(void);
    virtual const char* Name(void);  // 0x0C
    virtual void s10(void);
    virtual void s14(void);
    virtual void s18(void);
    virtual void s1C(void);
    virtual s32 Id(void);            // 0x20
    virtual void s24(void);
    virtual s32 Score(void);         // 0x28
    virtual s32 Grade(void);         // 0x2C
    virtual void s30(void);
    virtual void s34(void);
    virtual void s38(void);
    virtual s32 Target(void);        // 0x3C
    virtual void s40(void);
    virtual void s44(void);
    virtual int Complete(void);      // 0x48
};

class ChalLevel;
extern "C" u8* gTextGetFont(const char* name);

namespace {

/* Class name unproven */
// A node on the challenge map (event or difficulty marker). The slot order is this base's; each derived class
// declares its overrides in its own order, which is the order retail emits them in.
// NOTE (verdict: legitimate source, user-approved 2026-12-02; see game/collshape.h): novtable - retail's unit has no
// table for this abstract base (only the two nodes' and IMenuState's), and without it the compiler emits one through the
// nodes' inline constructors, which the link keeps (main.dol 0xA0 longer, chalpath-link lane).
class __declspec(novtable) PathNode : public MenuState {
public:
    virtual void Dim(void) = 0;      // 0x60
    virtual void Open(void) = 0;     // 0x64
    virtual void Select(void) = 0;   // 0x68
    virtual void Refresh(void) = 0;  // 0x6C
};

/* Class name unproven */
// An event marker ("eventcontrol").
class EventNode : public PathNode {
public:
    EventNode(void* e) {
        ev = e;
        f1E = 0;
        sel = 0;
        open = 1;
        art = gArtGet("bar7.art");
        font = gTextGetFont("uifnt_o.gtx");
    }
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
    virtual void Open(void) { open = 0; }
    virtual void Select(void) {
        if (!sel) {
            f1E = 1;
            sel = 1;
        }
    }
    virtual void Refresh(void) { sel = 0; }
    virtual void Dim(void) { open = 1; }

    void* ev;   // offset 0x18
    u8 sel;     // offset 0x1C
    u8 open;    // offset 0x1D
    u8 f1E;     // offset 0x1E
    gArtSet* art;    // offset 0x20
    u8* font;   // offset 0x24
};

/* Class name unproven */
// A difficulty marker ("pathcontrol").
class LevelNode : public PathNode {
public:
    LevelNode(ChalLevel* l, int i) {
        index = i;
        lv = l;
        sel = 0;
        open = 1;
        f1E = 0;
        f1F = 0;
        art = gArtGet("bar7.art");
        font = gTextGetFont("uifnt_o.gtx");
    }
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
    virtual void Dim(void) { open = 1; }
    virtual void Focus(void) { f1E = 1; }  // 0x70
    virtual void Refresh(void) {
        f1E = 0;
        sel = 0;
    }
    virtual void Open(void) { open = 0; }
    virtual void Select(void) {
        if (!sel) {
            sel = 1;
            f1F = 1;
        }
    }

    ChalLevel* lv;  // offset 0x18
    u8 sel;         // offset 0x1C
    u8 open;        // offset 0x1D
    u8 f1E;         // offset 0x1E
    u8 f1F;         // offset 0x1F
    s32 index;      // offset 0x20
    gArtSet* art;        // offset 0x24
    u8* font;       // offset 0x28
};

}  // namespace

int GetEveMode(void);
void UnloadEves(void);
void LoadModeEves(int mode);

// A node pointer list with inline storage (initialised by fn_8026213C / fn_80262120).
struct NodeVec {
    PathNode** data;  // offset 0x0
    s32 count;        // offset 0x4
    s32 cap;          // offset 0x8
};

// A challenge difficulty: its events.
class ChalLevel {
public:
    virtual ~ChalLevel(void);
    virtual void s0C(void);
    virtual void s10(void);
    virtual void s14(void);
    virtual int NumEvents(void);       // 0x18
    virtual void* GetEvent(int i);     // 0x1C
};

// The challenge path (gChallengePath): up to three difficulties.
class ChalPath {
public:
    virtual ~ChalPath(void);
    virtual int NumLevels(void);       // 0x0C
    virtual ChalLevel* GetLevel(int i);  // 0x10
};

// Node lists with inline storage for 6 events / 3 difficulties.
struct NodeVec6 {
    inline NodeVec6(void);  // weak, emitted after use
    ~NodeVec6(void) {
        data = 0;
        count = 0;
        cap = 0;
    }
    EventNode*& Next(void) { return data[count++]; }  /* Helper name unproven */
    void Push(EventNode* p) { Next() = p; }
    EventNode*& operator[](int i) { return data[i]; }
    EventNode** data;  // offset 0x0
    s32 count;         // offset 0x4
    s32 cap;           // offset 0x8
    EventNode* buf[6]; // offset 0xC
};

struct NodeVec3 {
    inline NodeVec3(void);  // weak, emitted after use
    ~NodeVec3(void) {
        data = 0;
        count = 0;
        cap = 0;
    }
    LevelNode*& Next(void) { return data[count++]; }  /* Helper name unproven */
    void Push(LevelNode* p) { Next() = p; }
    LevelNode*& operator[](int i) { return data[i]; }
    LevelNode** data;  // offset 0x0
    s32 count;         // offset 0x4
    s32 cap;           // offset 0x8
    LevelNode* buf[3]; // offset 0xC
};

// What RunEventStart races: the track, the event's index on it, and where the result goes.
struct CareerRun {
    s32 track;  // offset 0x0
    s32 index;  // offset 0x4
    s32 which;  // offset 0x8
    void* out;  // offset 0xC
};

int IsSpecialChassisUnlocked(const char* name);
void SetPlayer(int player, long driver, long vehicle, unsigned long color);
int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int slot);
void SetPlayerName(const char* name, int player);
void ClearPlayer(int i);
void AchievementsClearSession(void);

void* operator new(size_t size, const char* tag);

extern "C" {
ChalPath* GetChallengePath(int a);
void GamePanic(const char* fmt, ...);
int GetLastKeyChannel(void);
void SetPlayerController(int pad, int slot);
void RunEventStart(CareerRun* r);
int IsMemCardPresent(void);
void SaveMemCard(void);
extern u8 gChallengeUnlockPending;
extern ChalPath* gChallengePath;
}

extern "C" {
void* memset(void* d, int c, u32 n);
u8* gTextGetFont(const char* name);
GameSound* CreateSound2D(const char* name, int flags);
}

void* operator new(size_t size, const char* tag);

/* Class name unproven */
// The unlock animation shown in the challenge unlock box: it flashes briefly, then lets the box continue. Its
// members (and its table) come out after the unit's __sinit, which builds the static instance.
class UnlockAnim : public MenuState {
public:
    UnlockAnim(void) { start = 0.0f; }
    virtual ~UnlockAnim(void) {}
    virtual void Enter(void) {
        start = GetElapsedSeconds();
        done = 0;
        UIHideGroup(0x1D);
    }
    virtual void Update(void) {
        f32 now = GetElapsedSeconds();
        f32 t0 = start;
        if (now < t0 || now - t0 > 1.5f) {
            done = 1;
        }
        if (done) {
            UIShowGroup(0x1D);
        }
    }
    virtual int Key(int key) { return done == 0; }

    f32 start;  // offset 0x18
    u8 done;    // offset 0x1C
};

extern "C" int ResetPathFlags(int*);
extern "C" const char* GetLocalizedString(const char* key);
extern "C" int SafeSprintf(char* buf, int n, const char* fmt, ...);
MenuItem lbl_80498F00;
u32 lbl_8055F3E0 = ARGB(0x7F, 0, 0, 0);
ChalPath* gChallengePath;  // the challenge path
u8 gChallengeUnlockPending;
bool gChallengeScreenShown;
u8 gShowingChallengeRecords;
u8 gChallengePickingEvent;  // event picking (not difficulty picking)
u8 gChallengeUnlockSoundPlayed;
static UnlockAnim sUnlockAnim;  // lbl_80498F20

// Per-difficulty values (10, 6, 8), indexed by fn_802625D4.
int gLevelNodePictures[3] = {10, 6, 8};

namespace {

// The map's bars, coloured by difficulty. Class and method names unproven.
class ChallengeBars {
public:
    ChallengeBars(int d) { difficulty = d; }
    ~ChallengeBars(void) {}
    const char* TopArt(void) {
        const char* art[] = {"bar4_top_e.art", "bar4_top_s.art", "bar4_top_m.art"};
        return art[difficulty];
    }
    const char* BottomArt(void) {
        const char* art[] = {"bar4_bot_e.art", "bar4_bot_s.art", "bar4_bot_m.art"};
        return art[difficulty];
    }

    int difficulty;
};

// The challenge map screen (gChallengeScreen). Method names unproven.
struct PathScreenBuf {
    PathScreenBuf(int a) {
        gChallengeScreen = this;
        arg = a;
        level = 0;
        event = 0;
        sound = 0;
        Init();
    }
    ~PathScreenBuf(void) {
        gChallengeScreen = 0;
        Free();
    }
    // Deletes the sound and the nodes.
    void Free(void) {
        if (sound) {
            delete sound;
            sound = 0;
        }
        gChallengeUnlockSoundPlayed = 0;
        for (int i = 0; i < numEvents; i++) {
            delete events.data[i];
        }
        for (int i = 0; i < numLevels; i++) {
            delete levels.data[i];
        }
    }
    // Whether every event of the path is complete.
    bool AllComplete(void) const {
        for (int i = 0; i < numEvents; i++) {
            if (!((ChalEvent*)evObjs[i])->Complete()) {
                return false;
            }
        }
        return true;
    }
    // Shows the event nodes of the selected difficulty (or all dimmed while picking a difficulty).
    // Name unproven: one event node of RedrawNodes.
    static void RedrawEventNode(int i) {
        if (!gChallengePickingEvent) {
            gChallengeScreen->events[i]->Dim();
            gChallengeScreen->events[i]->Refresh();
        } else if (i == gChallengeScreen->event) {
            gChallengeScreen->events[i]->Select();
        } else if (i == gChallengeScreen->level * 2 || i == gChallengeScreen->level * 2 + 1) {
            gChallengeScreen->events[i]->Open();
            gChallengeScreen->events[i]->Refresh();
        } else {
            gChallengeScreen->events[i]->Refresh();
        }
    }

    // Name unproven: one difficulty node of RedrawNodes.
    static void RedrawLevelNode(int i) {
        if (!gChallengePickingEvent) {
            if (i == gChallengeScreen->level) {
                gChallengeScreen->levels[i]->Select();
            } else {
                gChallengeScreen->levels[i]->Open();
                gChallengeScreen->levels[i]->Refresh();
            }
        } else if (i == gChallengeScreen->level) {
            gChallengeScreen->levels[i]->Select();
            gChallengeScreen->levels[gChallengeScreen->level]->Focus();
        } else {
            gChallengeScreen->levels[i]->Dim();
            gChallengeScreen->levels[i]->Refresh();
        }
    }

    static void RedrawNodes(void) {
        for (int i = 0; i < gChallengeScreen->numEvents; i++) {
            RedrawEventNode(i);
        }
        for (int i = 0; i < gChallengeScreen->numLevels; i++) {
            RedrawLevelNode(i);
        }
    }

    // Builds the map: a "pathcontrol" node per difficulty (at most 3) and an "eventcontrol" node per event
    // (at most 6 each), and the level-up sound.
    void Init(void) {
        int i;
        int j;
        numEvents = 0;
        numLevels = gChallengePath->NumLevels();
        memset(evObjs, 0, sizeof(evObjs));
        memset(lvObjs, 0, sizeof(lvObjs));
        events.count = 0;
        levels.count = 0;
        for (i = 0; i < MinI(gChallengePath->NumLevels(), 3); i++) {
            lvObjs[i] = gChallengePath->GetLevel(i);
            levels.Push(new ("pathcontrol") LevelNode(gChallengePath->GetLevel(i), i));
            for (j = 0; j < MinI(lvObjs[i]->NumEvents(), 6); j++) {
                evObjs[numEvents] = lvObjs[i]->GetEvent(j);
                events.Push(new ("eventcontrol") EventNode(gChallengePath->GetLevel(i)->GetEvent(j)));
                numEvents++;
            }
        }
        sound = CreateSound2D("a_levelup.sfx", 0);
        if (sound) {
            sound->SetVolume(1.0f);
        } else {
            GamePanic("Error creating unlock sound in MCHALLENGEMODE!");
        }
        RedrawNodes();
    }
    static void Fade(int x, f32* out, f32 t) {
        UiAnimeTick(x, out, t);
        gChallengeScreenShown = x == 2;
    }
    static void HideLevels(void) {
        for (int i = 0; i < gChallengeScreen->numLevels; i++) {
            UIHideGroup(i + 10);
        }
    }
    // Previous difficulty, or previous event of the chosen difficulty.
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
    // Next difficulty, or next event of the chosen difficulty.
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
    // Difficulty chosen: moves to its first event node.
    static int Accept(int) {
        if (gChallengePickingEvent) {
            return 1;
        }
        gChallengePickingEvent = 1;
        gChallengeScreen->event = gChallengeScreen->level * 2;
        RedrawNodes();
        return 0;
    }
    static int ShowRecords(int) {
        if (gChallengePickingEvent) {
            gShowingChallengeRecords = 1;
            UIHideGroup(0x1E);
            s32 a = ((VPage*)gChallengeScreen->evObjs[gChallengeScreen->event])->v24();
            ShowEventRecordsMenu(((VPage*)gChallengeScreen->evObjs[gChallengeScreen->event])->v20(), a);
            UIShowGroup(0x1E);
            UpdateUIPulse(0);
            gShowingChallengeRecords = 0;
        }
        return 0;
    }
    // Back from event picking to difficulty picking (gChallengePickingEvent set); returns 1 when nothing changed.
    static int Back(int) {
        if (gChallengePickingEvent) {
            gChallengePickingEvent = 0;
            for (int i = 0; i < gChallengeScreen->numLevels; i++) {
                gChallengeScreen->levels[i]->Refresh();
            }
            RedrawNodes();
        } else {
            return 1;
        }
        return 0;
    }

    // The "challenge difficulty N unlocked" message box.
    void ShowUnlockMessage(int difficulty) {
        char buf[100];
        SafeSprintf(buf, 100, "EventPath:CHALLENGE_DIFFICULTY_%d_UNLOCKED", difficulty);
        MenuItem items[] = {
            MenuItem(0, &sUnlockAnim),
            MenuItem("title", GetLocalizedString("EventPath:CONGRATULATIONS")),
            MenuItem("message", GetLocalizedString(buf)),
            MenuItem(13, -2),
            MenuItem(Fade),
            lbl_80498F00,
        };
        MenuDesc desc = {"newmode1.lyt", items, ResetPathFlags, 0, 0};
        UIDoMappedDialog(&desc, -999, -999, 1);
    }

    // Shows the map's menu; returns -1 when backed out, -2 when an event was picked.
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
            MenuItem("path_custom_0", levels[0]),
            MenuItem("path_custom_1", levels[1]),
            MenuItem("path_custom_2", levels[2]),
            MenuItem("button_custom_0", events[0]),
            MenuItem("button_custom_1", events[1]),
            MenuItem("button_custom_2", events[2]),
            MenuItem("button_custom_3", events[3]),
            MenuItem("button_custom_4", events[4]),
            MenuItem("button_custom_5", events[5]),
            MenuItem("#bar4_top_color", bars.TopArt(), 0),
            MenuItem("#bar4_bot_color", bars.BottomArt(), 0),
            MenuItem(0x126, 0, Prev),
            MenuItem(0x128, 0, Next),
            MenuItem(0xD, -2, Accept),
            MenuItem(0x121, 0, ShowRecords),
            MenuItem(0x1B, -1, Back),
            lbl_80498F00,
        };
        MenuDesc desc = {"challengemode.lyt", items, 0, 0, 0};
        for (;;) {
            switch (UIDoMappedDialog(&desc, -999, -999, 1)) {
            case -2:
                return -2;
            case -1:
                return -1;
            }
            GamePanic("MenuDoChallengeMode: invalid return value from dialog!");
        }
    }
    s32 event;           // offset 0x0
    s32 level;           // offset 0x4
    s32 numEvents;       // offset 0x8
    s32 numLevels;       // offset 0xC
    s32 arg;             // offset 0x10
    GameSound* sound;        // offset 0x14: "a_levelup.sfx"
    NodeVec6 events;     // offset 0x18
    NodeVec3 levels;     // offset 0x3C
    ChalLevel* lvObjs[3];  // offset 0x54
    void* evObjs[6];       // offset 0x60
};

}  // namespace

// Name unproven: switches the loaded eves to a mode for a scope and restores the previous mode after.
class EveModeScope {
public:
    EveModeScope(int m) {
        mode = GetEveMode();
        if (mode != m) {
            if (mode != 0x134) {
                UnloadEves();
            }
            LoadModeEves(m);
        }
    }
    ~EveModeScope(void) {
        int now = GetEveMode();
        if (mode != now) {
            if (now != 0x134) {
                UnloadEves();
            }
            if (mode != 0x134) {
                LoadModeEves(mode);
            }
        }
    }
    int mode;
};

extern "C" {

int ResetPathFlags(int*) {
    if (gChallengeScreenShown && !gChallengeUnlockSoundPlayed) {
        gChallengeScreen->sound->Play();
        gChallengeUnlockSoundPlayed = 1;
    }
    return 0;
}

}  // extern "C"

s32 lbl_8055C400 = -1;
// The difficulty node's highlight frame (used by fn_802625D4).
static f32 sStart = -100.0f;
static f32 kSmall = 0.05f;
static f32 kBig = 0.1f;
static f32 kGrow = 0.5f;
static f32 kShrink = 0.5f;

extern "C" {
void GamePanic(const char* fmt, ...);
GarageChassisList* CreateChassisList(int n);
int SelectVehicleAndColor(u8* a, u8* b, int c, GarageChassisList* list, u32 d);

// Challenge mode: picks the vehicle through the garage, limited to the track's default vehicle.
int ChooseChallengeVehicle(u8* a, u8* b, int track, u32 d) {
    if (lbl_8055C400 >= 0) {
        return 1;
    }
    SetNumPlayers(1);
    TrackInfo* t = GetTrack(track);
    u32 chassis = 0;
    if (t && t->node && ((TrackTable*)t->node)->HasTable("vehicle_map")) {
        chassis = ((TrackTable*)t->node)->GetTable("vehicle_map")->GetString("default_vehicle", 0);
    } else {
        GamePanic("MenuDoChallengeMode::ChooseVehicle - Expecting vehicle_map table and found none!");
    }
    GarageChassisList* list = 0;
    if (chassis) {
        list = CreateChassisList(1);
        list->Add(chassis, 1, 0);
    } else {
        GamePanic("MenuDoChallengeMode::ChooseVehicle - Default chassis is NULL!");
    }
    int r = SelectVehicleAndColor(a, b, 0, list, d);
    delete list;
    return r;
}

// Races the selected event (vehicle picked through the garage), then rebuilds the map; flags the
// "difficulty unlocked" popup when that race completed the path.
void RunChallengeEvent(void) {
    s32 driver;
    s32 track;
    s32 event;
    s32 arg;
    driver = GetDriver(0)->id;
    s32 vehicle = GetVehicle(GetDriver(0)->vehicle)->id;
    u32 color = GetDriver(0)->color;
    event = ((ChalEvent*)gChallengeScreen->evObjs[gChallengeScreen->event])->Id();
    track = GetEvent(event)->track;
    arg = gChallengeScreen->arg;
    if (ChooseChallengeVehicle((u8*)&vehicle, (u8*)&color, track, arg)) {
        VehicleInfo* v = FindVehicle(vehicle);
        int special = !(v->flags & 2);
        int hadSpecial = special && IsSpecialChassisUnlocked(v->chassis);
        bool wasComplete = gChallengeScreen->AllComplete();
        gChallengeScreen->Free();
        SetPlayer(0, driver, vehicle, color);
        SetPlayerName(IdentGetSlotName(IdentGetCurrentSlot()), 0);
        SetPlayerController(GetLastKeyChannel(), 0);
        u8 out[0xB0];
        memset(out, 0, sizeof(out));
        CareerRun run;
        run.track = track;
        run.index = -1;
        for (int i = GetTrack(track)->events; i-- > 0;) {
            if (event == FindTrackEvent(track, i)->id) {
                run.index = i;
            }
        }
        run.which = arg;
        run.out = out;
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

}  // extern "C"

extern "C" {
// The challenge map screen: unlock popups, then the map menu until backed out.
void MenuDoChallengeMode(int arg) {
    EveModeScope eves(0x130);
    gChallengePath = GetChallengePath(arg);
    {
    PathScreenBuf scr(arg);
    while (scr.Run() != -1) {
        RunChallengeEvent();
    }
    }
}

}  // extern "C"

inline NodeVec3::NodeVec3(void) {
    data = buf;
    cap = 3;
    count = 0;
}

inline NodeVec6::NodeVec6(void) {
    data = buf;
    cap = 6;
    count = 0;
}

void EventNode::Enter(void) {}

void EventNode::Exit(void) {}

int EventNode::Key(int key) { return 0; }

void EventNode::Update(void) {
    if (f1E && gChallengeScreenShown && !gShowingChallengeRecords) {
        UpdateUIPulse(0);
        f1E = 0;
    }
    if (gChallengePickingEvent && !gShowingChallengeRecords) {
        UIShowGroup(0x1E);
    } else {
        UIHideGroup(0x1E);
    }
}

const char* GetGradeDisplayName(int grade);

extern "C" {
void CalculateScreenPosition(f32* x, f32* y, s32 lx, s32 ly);
void GetUIPulseGlow(u8* alpha, f32* grow, u32* color, int a);
void DrawColoredText(const char* text, u8* font, f32 x, f32 y, u32 color, int align, f32 scale, f32 z, f32 xs);
void FormatIntegerBuffer(char* buf, s32 size, s32 value);

#define EV ((ChalEvent*)ev)

// Event node: its tile (pulsing while selected), name, grade and "score/target".
}  // extern "C"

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
    tile = 0xFFFFFFFF;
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
    DrawArtPictureRect(art, x, y, 0.0f, (f32)w, (f32)h, part, tile);
    if (sel && !gShowingChallengeRecords) {
        GetUIPulseGlow(&alpha, &grow, &color, 0);
        f32 half = 0.5f;
        f32 hw = half * (f32)w;
        f32 hh = half * (f32)h;
        u32 c = ARGB(alpha, tile >> 16, tile >> 8, tile);
        f32 nx = x - grow * hw;
        f32 ny = y + grow * hh;
        DrawArtPictureRect(art, nx, ny, 0.0f, (1.0f + grow) * (f32)w, (1.0f + grow) * (f32)h, part, c);
    }
    DrawColoredText(EV->Name(), font, 15.0f + x, y + sTextY, color, 0x11, 0.65f, 0.0f, 1.0f);
    const char* grade = EV->Grade() != -1 ? GetGradeDisplayName(EV->Grade()) : "-";
    DrawColoredText(grade, font, 205.0f + x, y + sTextY, gradeColor, 0x14, 0.65f, 0.0f, 1.0f);
    FormatIntegerBuffer(target, 30, EV->Target());
    if (EV->Score() <= 0) {
        SafeSprintf(line, 30, "0/%s", target + 1);
    } else {
        FormatIntegerBuffer(line, 30, EV->Score());
        SafeSprintf(line, 30, "%s/%s", line, target + 1);
    }
    DrawColoredText(line, font, 350.0f + x, y + sTextY, color, 0x12, 0.65f, 0.0f, 1.0f);
}

extern "C" {

}  // extern "C"

void LevelNode::Enter(void) {}

void LevelNode::Exit(void) {}

int LevelNode::Key(int key) { return 0; }

void LevelNode::Update(void) {
    if (f1F && gChallengeScreenShown) {
        UpdateUIPulse(0);
        f1F = 0;
    }
}

// The node's label source (slot 0xC returns the text).
class NodeText {
public:
    virtual ~NodeText(void);  // 0x08 (the level's Bracket (ChalLevel): slot 0 is __dt__7Bracket)
    virtual const char* GetText(void);  // 0xC
};

extern "C" {
f32 GetElapsedSeconds(void);
void fn_80230F6C(u32* color);

// Difficulty node: its tile and label; while selected a highlight frame grows and shrinks around it.
}  // extern "C"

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
    static f32 sSmallW = kSmall * (f32)w;
    static f32 sSmallH = kSmall * (f32)h;
    static f32 sBigW = kBig * (f32)w;
    static f32 sBigH = kBig * (f32)h;
    if (f1E && gChallengeScreenShown) {
        UIShowGroup(index + 10);
    } else {
        UIHideGroup(index + 10);
    }
    if (sel) {
        f32 fx = x - sBigW / 2.0f;
        f32 fy = y + sBigH / 2.0f;
        f32 fw = sBigW + (f32)w;
        f32 fh = sBigH + (f32)h;
        if (!f1E) {
            f32 now = GetElapsedSeconds();
            if (now - sStart > sPeriod) {
                sStart = now;
            }
            f32 t = now - sStart;
            if (t < kGrow) {
                t = InvLerp(0.0f, kGrow, t);
                t = MIN(1.0f, t);
                t = MAX(t, 0.0f);
                f32 s = Lerp(0.0f, 1.0f, t);
                fx = Lerp(x - sSmallW / 2.0f, x - sBigW / 2.0f, Ease(s));
                fy = Lerp(y + sSmallH / 2.0f, y + sBigH / 2.0f, Ease(s));
                fw = Lerp(sSmallW + (f32)w, sBigW + (f32)w, Ease(s));
                fh = Lerp(sSmallH + (f32)h, sBigH + (f32)h, Ease(s));
            } else {
                t = InvLerp(kGrow, kGrow + kShrink, t);
                t = MIN(1.0f, t);
                t = MAX(t, 0.0f);
                f32 s = Lerp(0.0f, 1.0f, t);
                fx = Lerp(x - sBigW / 2.0f, x - sSmallW / 2.0f, Ease(s));
                fy = Lerp(y + sBigH / 2.0f, y + sSmallH / 2.0f, Ease(s));
                fw = Lerp(sBigW + (f32)w, sSmallW + (f32)w, Ease(s));
                fh = Lerp(sBigH + (f32)h, sSmallH + (f32)h, Ease(s));
            }
            fn_80230F6C(&color);
        } else {
            color = 0xFFFFCA44;
        }
        DrawArtPictureRect(art, fx, fy, 0.0f, fw, fh, 0x12, tile);
    }
    DrawArtPictureRect(art, x, y, 0.0f, (f32)w, (f32)h, part, tile);
    DrawColoredText(((NodeText*)lv)->GetText(), font, 22.0f + x, -16.0f + y, color, 0x11, 0.6f, 0.0f,
                1.0f);
}

// Defined below the functions that own the six static sizes: retail's .sbss has those between the flags and this.
PathScreenBuf* gChallengeScreen;  // the challenge map screen

