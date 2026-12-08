// Challenge event path screen (0x8025FE8C-0x80262FCC): the challenge map
// ("EventPath:CHALLENGE_DIFFICULTY_%d_UNLOCKED", "EventPath:CONGRATULATIONS"), its title/message
// popup, the "%s/%s" progress counters and the list descriptors behind it. Written against raw field
// offsets; the large screen routines are still stubs. Names are guesses apart from the strings.
#include "game/common.h"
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

struct Words3 {
    u32 w[3];
};

struct Words5 {
    u32 w[5];
};

extern "C" {
void fn_80236914(int, f32*, f32);
void UIHideGroup(int s);
void UpdateUIPulse(int a);
void ShowEventRecordsMenu(u8* p, s32 a);
void ReleaseGTextFont(u8* p);
void UIShowGroup(int s);
}

void operator delete(void* p);

extern u8 lbl_8055B860[8];
extern u8 lbl_8055BAB8[4];
extern u8 lbl_8055BAC0[8];
extern bool lbl_8055F3E9;
extern u8 lbl_8055F3EC;
extern u8 gShowingChallengeRecords;
extern u8 gChallengePickingEvent;
extern u8* gChallengeScreen;

// Per-difficulty values (10, 6, 8), indexed by fn_802625D4.
int lbl_80345B40[3] = {10, 6, 8};

// The bottom and top bar art for each difficulty (easy, standard, master), copied by GetBottomBarTexture and
// GetBarTopArtPath.
// The used assignment copies the complete path record into each helper's local table.
// Class/member names and original API boundaries are unproven.
struct BarArtPaths {
    const char* art[3];
};
struct BarArt {
    BarArtPaths paths;
    BarArt& operator=(const BarArt& other) {
        paths = other.paths;
        return *this;
    }
};
static const BarArt sBarBot = {{{"bar4_bot_e.art", "bar4_bot_s.art", "bar4_bot_m.art"}}};
static const BarArt sBarTop = {{{"bar4_top_e.art", "bar4_top_s.art", "bar4_top_m.art"}}};
extern const MenuDesc gChallengeModeMenu = {"challengemode.lyt", 0, 0, 0, 0};
extern "C" int ResetPathFlags(int*);  // newmode1.lyt's poll callback (retail lbl_802FA6D4+8)
extern const MenuDesc lbl_802FA6D4 = {"newmode1.lyt", 0, ResetPathFlags, 0, 0};

namespace {
class EventNode;
class LevelNode;
}  // namespace

// The challenge map screen (gChallengeScreen).
struct PathScreen {
    s32 event;           // offset 0x0: selected event node
    s32 level;           // offset 0x4: selected difficulty
    s32 numEvents;       // offset 0x8
    s32 numLevels;       // offset 0xC
    s32 arg;             // offset 0x10
    GameSound* sound;    // offset 0x14: "a_levelup.sfx"
    EventNode** events;  // offset 0x18
    u8 pad1C[0x20];      // offset 0x1C
    LevelNode** levels;  // offset 0x3C
};

#define SCREEN ((PathScreen*)gChallengeScreen)

extern "C" {

int ResetPathFlags(int*) {
    if (lbl_8055F3E9 && !lbl_8055F3EC) {
        SCREEN->sound->Play();
        lbl_8055F3EC = 1;
    }
    return 0;
}

}  // extern "C"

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

extern UnkStatic123s lbl_80498F00;  // end-of-menu tag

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

struct PathScreenBuf;
extern "C" void InitializeChallengeMode(PathScreenBuf* s);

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
    LevelNode** data;  // offset 0x0
    s32 count;         // offset 0x4
    s32 cap;           // offset 0x8
    LevelNode* buf[3]; // offset 0xC
};

// The whole screen as it sits on MenuDoChallengeMode's stack (PathScreen is its head).
struct PathScreenBuf {
    PathScreenBuf(int a) {
        gChallengeScreen = (u8*)this;
        arg = a;
        level = 0;
        event = 0;
        sound = 0;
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
        lbl_8055F3EC = 0;
        for (int i = 0; i < numEvents; i++) {
            delete events.data[i];
        }
        for (int i = 0; i < numLevels; i++) {
            delete levels.data[i];
        }
    }
    // Whether every event of the path is complete.
    bool AllComplete(void) {
        for (int i = 0; i < numEvents; i++) {
            if (!((ChalEvent*)evObjs[i])->Complete()) {
                return false;
            }
        }
        return true;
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

// A raw menu record, filled by the out-of-line item initialisers below.
struct PathItem {
    u32 w[5];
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

#define SCREEN_BUF ((PathScreenBuf*)gChallengeScreen)

extern "C" {
ChalPath* GetChallengePath(int a);
void GamePanic(const char* fmt, ...);
int GetLastKeyChannel(void);
void SetPlayerController(int pad, int slot);
void RunEventStart(CareerRun* r);
int fn_802E8D84(void);
void SaveMemCard(void);
extern u8 lbl_8055F3E8;
extern ChalPath* gChallengePath;
}

extern "C" {
void* memset(void* d, int c, u32 n);
u8* gTextGetFont(const char* name);
GameSound* CreateSound2D(const char* name, int flags);
}

// Shows the event nodes of the selected difficulty (or all dimmed while picking a difficulty).
// Name unproven: one event node of RedrawNodes.
static inline void RedrawEventNode(int i) {
    if (!gChallengePickingEvent) {
        SCREEN->events[i]->Dim();
        SCREEN->events[i]->Refresh();
    } else if (i == SCREEN->event) {
        SCREEN->events[i]->Select();
    } else if (i == SCREEN->level * 2 || i == SCREEN->level * 2 + 1) {
        SCREEN->events[i]->Open();
        SCREEN->events[i]->Refresh();
    } else {
        SCREEN->events[i]->Refresh();
    }
}

// Name unproven: one difficulty node of RedrawNodes.
static inline void RedrawLevelNode(int i) {
    if (!gChallengePickingEvent) {
        if (i == SCREEN->level) {
            SCREEN->levels[i]->Select();
        } else {
            SCREEN->levels[i]->Open();
            SCREEN->levels[i]->Refresh();
        }
    } else if (i == SCREEN->level) {
        SCREEN->levels[i]->Select();
        SCREEN->levels[SCREEN->level]->Focus();
    } else {
        SCREEN->levels[i]->Dim();
        SCREEN->levels[i]->Refresh();
    }
}

static inline void RedrawNodes(void) {
    for (int i = 0; i < SCREEN->numEvents; i++) {
        RedrawEventNode(i);
    }
    for (int i = 0; i < SCREEN->numLevels; i++) {
        RedrawLevelNode(i);
    }
}

// Builds the map: a "pathcontrol" node per difficulty (at most 3) and an "eventcontrol" node per event
// (at most 6 each), and the level-up sound.
static inline void BuildMap(PathScreenBuf* s) {
    int j;
    int i;
    s->numEvents = 0;
    s->numLevels = gChallengePath->NumLevels();
    memset(s->evObjs, 0, sizeof(s->evObjs));
    memset(s->lvObjs, 0, sizeof(s->lvObjs));
    s->events.count = 0;
    s->levels.count = 0;
    for (i = 0; i < MinI(gChallengePath->NumLevels(), 3); i++) {
        s->lvObjs[i] = gChallengePath->GetLevel(i);
        s->levels.Push(new ("pathcontrol") LevelNode(gChallengePath->GetLevel(i), i));
        for (j = 0; j < MinI(s->lvObjs[i]->NumEvents(), 6); j++) {
            s->evObjs[s->numEvents] = s->lvObjs[i]->GetEvent(j);
            s->events.Push(new ("eventcontrol") EventNode(gChallengePath->GetLevel(i)->GetEvent(j)));
            s->numEvents++;
        }
    }
    s->sound = CreateSound2D("a_levelup.sfx", 0);
    if (s->sound) {
        s->sound->SetVolume(1.0f);
    } else {
        GamePanic("Error creating unlock sound in MCHALLENGEMODE!");
    }
}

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
static inline void InitMapNodes(u8* p) {  // name unproven (InitializeChallengeMode's body, same int i; int j; order)
    int i;
    int j;
    ((PathScreenBuf*)p)->numEvents = 0;
    ((PathScreenBuf*)p)->numLevels = gChallengePath->NumLevels();
    memset(((PathScreenBuf*)p)->evObjs, 0, sizeof(((PathScreenBuf*)p)->evObjs));
    memset(((PathScreenBuf*)p)->lvObjs, 0, sizeof(((PathScreenBuf*)p)->lvObjs));
    ((PathScreenBuf*)p)->events.count = 0;
    ((PathScreenBuf*)p)->levels.count = 0;
    for (i = 0; i < MinI(gChallengePath->NumLevels(), 3); i++) {
        ((PathScreenBuf*)p)->lvObjs[i] = gChallengePath->GetLevel(i);
        ((PathScreenBuf*)p)->levels.Push(new ("pathcontrol") LevelNode(gChallengePath->GetLevel(i), i));
        for (j = 0; j < MinI(((PathScreenBuf*)p)->lvObjs[i]->NumEvents(), 6); j++) {
            ((PathScreenBuf*)p)->evObjs[((PathScreenBuf*)p)->numEvents] = ((PathScreenBuf*)p)->lvObjs[i]->GetEvent(j);
            ((PathScreenBuf*)p)->events.Push(new ("eventcontrol") EventNode(gChallengePath->GetLevel(i)->GetEvent(j)));
            ((PathScreenBuf*)p)->numEvents++;
        }
    }
    ((PathScreenBuf*)p)->sound = CreateSound2D("a_levelup.sfx", 0);
    if (((PathScreenBuf*)p)->sound) {
        ((PathScreenBuf*)p)->sound->SetVolume(1.0f);
    } else {
        GamePanic("Error creating unlock sound in MCHALLENGEMODE!");
    }
    RedrawNodes();
}

// Name unproven. The u8* formal (gChallengeScreen's own type) is proven by the JP/PAL copy of RunChallengeEvent (exact with it):
// the screen pointer is then a CSE temp, not an inline object (FACTS INLINE-FORMAL-OF-THE-GLOBAL'S-EXACT-TYPE-IS-REBORN-BY-CSE).
static inline void FreeScreen(u8* p) { ((PathScreenBuf*)p)->Free(); }

void RunChallengeEvent(void) {
    // US order; the JP/PAL revision is exact with event, arg, driver, track instead (revisit if the graph changes)
    s32 driver;
    s32 track;
    s32 event;
    s32 arg;
    driver = GetDriver(0)->id;
    s32 vehicle = GetVehicle(GetDriver(0)->vehicle)->id;
    u32 color = GetDriver(0)->color;
    event = ((ChalEvent*)SCREEN_BUF->evObjs[SCREEN_BUF->event])->Id();
    track = GetEvent(event)->track;
    arg = SCREEN_BUF->arg;
    if (ChooseChallengeVehicle((u8*)&vehicle, (u8*)&color, track, arg)) {
        VehicleInfo* v = FindVehicle(vehicle);
        int special = !(v->flags & 2);
        int hadSpecial = special && IsSpecialChassisUnlocked(v->chassis);
        bool wasComplete = SCREEN_BUF->AllComplete();
        FreeScreen(gChallengeScreen);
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
        InitMapNodes(gChallengeScreen);
        bool nowComplete = SCREEN_BUF->AllComplete();
        if (fn_802E8D84()) {
            SaveMemCard();
        }
        if (!wasComplete && nowComplete) {
            lbl_8055F3E8 = 1;
        }
    }
}

}  // extern "C"


extern "C" {
void RunChallengeEvent(void);
void ShowChallengeUnlockMessage(u8* p, int difficulty);
void fn_80261AE8(s32* p, s32 v);
void fn_80261A7C(MenuItem* p, s32 a);
void fn_80261A18(MenuItem* p, s32 a);
LevelNode** fn_80261A08(NodeVec3* v, int i);
EventNode** fn_802619D8(NodeVec6* v, int i);
void SetTextMenuItem(MenuItem* p, s32 a, s32 b);
void SetupMenuItem(MenuItem* p, s32 a, s32 b, s32 c);
const char* GetBottomBarTexture(s32* p);
const char* GetBarTopArtPath(s32* p);
void SetArrowMenuItem(MenuItem* p, s32 a, s32 b, s32 c);
void HideChallengeLevelGroups(void);
void fn_80261A40(int, f32*, f32);
int ShowChallengeRecords(void);
int HandleDifficultyReturn(void);
int SetDifficultyFirstEvent(void);
int AdvanceToNextDifficulty(void);
int DecrementDifficultyEvent(void);
u8* fn_80260DC4(u8* p, int del);
void CopyWords5Data(Words5* d, const Words5* s);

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

// The challenge map screen: unlock popups, then the map menu until backed out.
void MenuDoChallengeMode(int arg) {
    PathItem items[19];
    EveModeScope eves(0x130);
    gChallengePath = GetChallengePath(arg);
    {
    PathScreenBuf scr(arg);
    s32 diff;
    InitializeChallengeMode(&scr);
    int r;
    goto start;
    do {
        RunChallengeEvent();
    start:
        if (lbl_8055F3E8) {
            ShowChallengeUnlockMessage((u8*)&scr, scr.arg + 1);
            lbl_8055F3E8 = 0;
            if (scr.arg == 0) {
                gChallengePickingEvent = 0;
                r = -1;
                continue;
            }
        }
        fn_80261AE8(&diff, scr.arg);
        fn_80261A7C((MenuItem*)&items[0], (s32)HideChallengeLevelGroups);
        fn_80261A18((MenuItem*)&items[1], (s32)fn_80261A40);
        SetTextMenuItem((MenuItem*)&items[2], (s32)"path_custom_0", (s32)*fn_80261A08(&scr.levels, 0));
        SetTextMenuItem((MenuItem*)&items[3], (s32)"path_custom_1", (s32)*fn_80261A08(&scr.levels, 1));
        SetTextMenuItem((MenuItem*)&items[4], (s32)"path_custom_2", (s32)*fn_80261A08(&scr.levels, 2));
        SetTextMenuItem((MenuItem*)&items[5], (s32)"button_custom_0", (s32)*fn_802619D8(&scr.events, 0));
        SetTextMenuItem((MenuItem*)&items[6], (s32)"button_custom_1", (s32)*fn_802619D8(&scr.events, 1));
        SetTextMenuItem((MenuItem*)&items[7], (s32)"button_custom_2", (s32)*fn_802619D8(&scr.events, 2));
        SetTextMenuItem((MenuItem*)&items[8], (s32)"button_custom_3", (s32)*fn_802619D8(&scr.events, 3));
        SetTextMenuItem((MenuItem*)&items[9], (s32)"button_custom_4", (s32)*fn_802619D8(&scr.events, 4));
        SetTextMenuItem((MenuItem*)&items[10], (s32)"button_custom_5", (s32)*fn_802619D8(&scr.events, 5));
        SetupMenuItem((MenuItem*)&items[11], (s32)"#bar4_top_color", (s32)GetBarTopArtPath(&diff), 0);
        SetupMenuItem((MenuItem*)&items[12], (s32)"#bar4_bot_color", (s32)GetBottomBarTexture(&diff), 0);
        SetArrowMenuItem((MenuItem*)&items[13], 0x126, 0, (s32)DecrementDifficultyEvent);
        SetArrowMenuItem((MenuItem*)&items[14], 0x128, 0, (s32)AdvanceToNextDifficulty);
        SetArrowMenuItem((MenuItem*)&items[15], 0xD, -2, (s32)SetDifficultyFirstEvent);
        SetArrowMenuItem((MenuItem*)&items[16], 0x121, 0, (s32)ShowChallengeRecords);
        SetArrowMenuItem((MenuItem*)&items[17], 0x1B, -1, (s32)HandleDifficultyReturn);
        CopyWords5Data((Words5*)&items[18], (const Words5*)&lbl_80498F00);
        MenuDesc desc = *(const MenuDesc*)&gChallengeModeMenu;
        desc.items = (MenuItem*)items;
        for (;;) {
            switch (UIDoMappedDialog(&desc, -999, -999, 1)) {
            case -2:
                fn_80260DC4((u8*)&diff, -1);
                r = -2;
                goto done;
            case -1:
                fn_80260DC4((u8*)&diff, -1);
                r = -1;
                goto done;
            }
            GamePanic("MenuDoChallengeMode: invalid return value from dialog!");
        }
    done:;
    } while (r != -1);
    }
}

u8* fn_80260DC4(u8* p, int del) {
    if (p && del > 0) {
        operator delete(p);
    }
    return p;
}

void CopyWords5Data(Words5* d, const Words5* s) { *d = *s; }

}  // extern "C"




extern "C" {

// Back from event picking to difficulty picking (gChallengePickingEvent set); returns 1 when nothing changed.
int HandleDifficultyReturn(void) {
    if (gChallengePickingEvent) {
        gChallengePickingEvent = 0;
        for (int i = 0; i < SCREEN->numLevels; i++) {
            SCREEN->levels[i]->Refresh();
        }
        RedrawNodes();
    } else {
        return 1;
    }
    return 0;
}

int ShowChallengeRecords(void) {
    if (gChallengePickingEvent) {
        gShowingChallengeRecords = 1;
        UIHideGroup(0x1E);
        s32 a = ((VPage*)((PathScreenBuf*)gChallengeScreen)->evObjs[SCREEN->event])->v24();
        ShowEventRecordsMenu(((VPage*)((PathScreenBuf*)gChallengeScreen)->evObjs[SCREEN->event])->v20(), a);
        UIShowGroup(0x1E);
        UpdateUIPulse(0);
        gShowingChallengeRecords = 0;
    }
    return 0;
}

// Difficulty chosen: moves to its first event node.
int SetDifficultyFirstEvent(void) {
    if (gChallengePickingEvent) {
        return 1;
    }
    gChallengePickingEvent = 1;
    SCREEN->event = SCREEN->level * 2;
    RedrawNodes();
    return 0;
}

// Next difficulty, or next event of the chosen difficulty.
int AdvanceToNextDifficulty(void) {
    if (!gChallengePickingEvent) {
        SCREEN->level++;
        if (SCREEN->level >= SCREEN->numLevels) {
            SCREEN->level = SCREEN->numLevels - 1;
        }
    } else {
        SCREEN->event++;
        if (SCREEN->event > SCREEN->level * 2 + 1) {
            SCREEN->event = SCREEN->level * 2 + 1;
        }
    }
    RedrawNodes();
    return 0;
}

void SetArrowMenuItem(MenuItem* p, s32 a, s32 b, s32 c) {
    p->data = (const void*)c;
    p->type = 6;
    p->name = (const char*)lbl_8055B860;
    p->arg0 = b;
    p->arg1 = a;
}

// Previous difficulty, or previous event of the chosen difficulty.
int DecrementDifficultyEvent(void) {
    if (!gChallengePickingEvent) {
        SCREEN->level--;
        if (SCREEN->level < 0) {
            SCREEN->level = 0;
        }
    } else {
        SCREEN->event--;
        if (SCREEN->event < SCREEN->level * 2) {
            SCREEN->event = SCREEN->level * 2;
        }
    }
    RedrawNodes();
    return 0;
}

const char* GetBottomBarTexture(s32* p) {
    BarArt t;
    t = sBarBot;
    return t.paths.art[*p];
}

void SetupMenuItem(MenuItem* p, s32 a, s32 b, s32 c) {
    p->name = (const char*)a;
    p->type = 3;
    p->data = (const void*)b;
    p->arg0 = c;
    p->arg1 = 0;
}

const char* GetBarTopArtPath(s32* p) {
    BarArt t;
    t = sBarTop;
    return t.paths.art[*p];
}

EventNode** fn_802619D8(NodeVec6* v, int i) { return &v->data[i]; }

void SetTextMenuItem(MenuItem* p, s32 a, s32 b) {
    p->name = (const char*)a;
    p->type = 5;
    p->data = (const void*)b;
    p->arg0 = 0;
    p->arg1 = 0;
}

LevelNode** fn_80261A08(NodeVec3* v, int i) { return &v->data[i]; }

void fn_80261A18(MenuItem* p, s32 a) {
    p->data = (const void*)a;
    p->type = 8;
    p->name = (const char*)lbl_8055BAB8;
    p->arg0 = 2;
    p->arg1 = 0;
}

void fn_80261A40(int x, f32* out, f32 t) {
    fn_80236914(x, out, t);
    lbl_8055F3E9 = x == 2;
}

void fn_80261A7C(MenuItem* p, s32 a) {
    p->data = (const void*)a;
    p->type = 8;
    p->name = (const char*)lbl_8055BAC0;
    p->arg0 = 0;
    p->arg1 = 0;
}

void HideChallengeLevelGroups(void) {
    for (int i = 0; i < SCREEN->numLevels; i++) {
        UIHideGroup(i + 10);
    }
}

void fn_80261AE8(s32* p, s32 v) { *p = v; }

}  // extern "C"


extern "C" f32 CalculateTimeDelta(void);  // seconds

/* Class name unproven */
// The unlock animation shown in the challenge unlock box: it flashes briefly, then lets the box continue. Its
// members (and its table) come out after the unit's __sinit, which builds the static instance.
class UnlockAnim : public MenuState {
public:
    UnlockAnim(void) { start = 0.0f; }
    virtual ~UnlockAnim(void) {}
    virtual void Enter(void) {
        start = CalculateTimeDelta();
        done = 0;
        UIHideGroup(0x1D);
    }
    virtual void Update(void) {
        f32 now = CalculateTimeDelta();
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

ModuleTag lbl_8055F3D8;
UnkStatic123s lbl_80498F00;
u32 lbl_8055F3E0 = ARGB(0x7F, 0, 0, 0);
ChalPath* gChallengePath;  // the challenge path
u8 lbl_8055F3E8;
bool lbl_8055F3E9;
u8 gShowingChallengeRecords;
u8 gChallengePickingEvent;  // event picking (not difficulty picking)
u8 lbl_8055F3EC;
static UnlockAnim sUnlockAnim;  // lbl_80498F20
extern "C" const char* GetLocalizedString(const char* key);
extern "C" int SafeSprintf(char* buf, int n, const char* fmt, ...);

extern "C" {

// "Challenge difficulty N unlocked" message box.
void ShowChallengeUnlockMessage(u8* p, int difficulty) {
    char buf[100];
    SafeSprintf(buf, 100, "EventPath:CHALLENGE_DIFFICULTY_%d_UNLOCKED", difficulty);
    MenuItem items[] = {
        MenuItem(0, 5, &sUnlockAnim, 0, 0),
        MenuItem("title", GetLocalizedString("EventPath:CONGRATULATIONS")),
        MenuItem("message", GetLocalizedString(buf)),
        MenuItem((const char*)lbl_8055B860, 6, 0, -2, 13),
        MenuItem((const char*)lbl_8055BAB8, 8, (const void*)fn_80261A40, 2, 0),
        MenuItem(lbl_80498F00),
    };
    MenuDesc desc = lbl_802FA6D4;
    desc.items = items;
    UIDoMappedDialog(&desc, -999, -999, 1);
}

}  // extern "C"

void* operator new(size_t size, const char* tag);


extern "C" {

void InitializeChallengeMode(PathScreenBuf* s) {
    int i;
    int j;
    s->numEvents = 0;
    s->numLevels = gChallengePath->NumLevels();
    memset(s->evObjs, 0, sizeof(s->evObjs));
    memset(s->lvObjs, 0, sizeof(s->lvObjs));
    s->events.count = 0;
    s->levels.count = 0;
    for (i = 0; i < MinI(gChallengePath->NumLevels(), 3); i++) {
        s->lvObjs[i] = gChallengePath->GetLevel(i);
        s->levels.Push(new ("pathcontrol") LevelNode(gChallengePath->GetLevel(i), i));
        for (j = 0; j < MinI(s->lvObjs[i]->NumEvents(), 6); j++) {
            s->evObjs[s->numEvents] = s->lvObjs[i]->GetEvent(j);
            s->events.Push(new ("eventcontrol") EventNode(gChallengePath->GetLevel(i)->GetEvent(j)));
            s->numEvents++;
        }
    }
    s->sound = CreateSound2D("a_levelup.sfx", 0);
    if (s->sound) {
        s->sound->SetVolume(1.0f);
    } else {
        GamePanic("Error creating unlock sound in MCHALLENGEMODE!");
    }
    RedrawNodes();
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
    if (f1E && lbl_8055F3E9 && !gShowingChallengeRecords) {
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
    if (f1F && lbl_8055F3E9) {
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
f32 CalculateTimeDelta(void);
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
    part = lbl_80345B40[index] + 1;
    color = 0xFFFFFFFF;
    if (sel) {
        part = lbl_80345B40[index];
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
    if (f1E && lbl_8055F3E9) {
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
            f32 now = CalculateTimeDelta();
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
u8* gChallengeScreen;  // the challenge map screen



