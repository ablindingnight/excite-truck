// Tutorial challenges (0x80160CE4-0x801659D0): the challenge list for a tutorial event ("challenge" entries:
// stunt challenges with a list of required stunts, freestyle challenges with a score threshold), their HUD
// pop-ups and results screen, and the save-slot progress through the tutorial events. Names are guesses
// apart from the strings. FIRST DRAFT: the challenge classes' methods are not written yet.
#include "game/mathutil.h"
#include "game/units.h"
#include "game/common.h"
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
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/gart.h"
#include <revolution/MTX/vec.h>
#include "game/rigid.h"
#include "game/gamemode.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
void RestartPhysics(void);
int FindStuntTypeByName(const char* name);  // stunt type by name
void AddStuntWatcher(void* w);          // add stunt watcher
void SyncOptionInt(void* slot, const char* key, s32* value);
void SetOptionInt(void* slot, const char* key, s32 value);
void PlayDashSounds(void);
void fn_80137C78(int a);
void* GetLastKeyChannel(void);
void SetPlayerController(void* a, int b);
void fn_80137C80(int a);
void RunEventByIndex(int event, void* out);
void SaveMemCard(void);
void DrawOverlayBox(GartElem* elem, u32 color, gArtSet* art);
void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, s32 mode);
void DrawFormattedText(f32 scale, u32 color, u32 flags, f32 x, f32 y, f32 w, const char* fmt, ...);
void DrawLayoutTextF(void* layout, const char* elem, const char* fmt, ...);
void DrawTextElemDefault(TextElem* elem);
}

void* operator new(size_t size, const char* tag);
int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int slot);
void SetPlayerName(const char* name, int player);
void SetPlayer(int player, long driver, long vehicle, unsigned long color);
void AchievementsClearSession(void);
int GetNumEvents(void);


VehicleInfo* GetDriverVehicle(long driver);

extern "C" ILayout* LoadOverlayLayout(const char* name);

// Something told about every awarded stunt. These interfaces come before Task because the
// compiler emits vtables in reverse declaration order (target .data: Task, ISubTaskMgr, StuntWatcher).
#include "game/stuntwatch.h"

// The race's per-mode hooks (0x2C vtable, all pure).
class ISubTaskMgr {
public:
    virtual ~ISubTaskMgr(void) = 0;
    virtual int GetDriveTarget(int a, int b, int c, int d, u32* flags) = 0;
    virtual int vf10(int a, f32* out, int car) = 0;
    virtual int vf14(void) = 0;
    virtual void vf18(void) = 0;
    virtual int vf1C(void) = 0;
    virtual void Update(void) = 0;
    virtual void Reset(void) = 0;
    virtual int GetRespawn(void) = 0;
};

inline ISubTaskMgr::~ISubTaskMgr(void) {}

// One challenge (and the list screen): the interface the tutorial drives.
class Task {
public:
    virtual ~Task(void) {}                                // 0x08
    virtual void Init(void) = 0;                          // 0x0C
    virtual void Shutdown(void) = 0;                      // 0x10
    virtual void Load(void) = 0;                          // 0x14
    virtual void Unload(void) = 0;                        // 0x18
    virtual void Update(void) = 0;                        // 0x1C
    virtual void Start(void) = 0;                         // 0x20
    virtual int IsDone(void) const = 0;                         // 0x24
    virtual int IsPassed(void) const = 0;                       // 0x28
    virtual int State(void) = 0;                          // 0x2C
    virtual int Key(int k) = 0;                           // 0x30
    virtual f32 Time(void) = 0;                           // 0x34
    virtual int Get(f32* out, int i) { return 0; }        // 0x38
    virtual int Query(void* car, int i, int c) = 0;       // 0x3C
    virtual void Event(int a, int b, int c) = 0;          // 0x40
    virtual int Draw(int a) = 0;                          // 0x44
    virtual int DrawResults(int a) = 0;                   // 0x48
    virtual void Draw3D(void) = 0;                        // 0x4C
    virtual int AllowPause(void) = 0;                     // 0x50
    virtual int AllowExit(void) = 0;                      // 0x54
    virtual void Camera(void) = 0;                        // 0x58
    virtual const char* Title(void) = 0;                  // 0x5C
};

template <typename T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    T storage[N];
};

struct TaskList : ArrayRef<Task*> {
    TaskList(void) : ArrayRef<Task*>(storage, 16) {}
    void Push(Task* t) {
        Task** p = &data[count++];
        *p = t;
    }
    Task* storage[16];
};

const char* gTutorialLevelKey = "tutorial_level";
s32 gTutorialLevelReached = 1;  // tutorial level reached
s32 gTutorialLevel = 1;  // tutorial level saved
s32 gTutorialEvent = -1;
s32 gTutorialFirstLevel = -1;

u8 gTutorialPassedNewLevel;     // passed a new level
u8 gTutorialSkipRequested;     // skip requested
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
TaskList gTutorialChallenges;

// TVec3: valvec3.h's ValVec3.
typedef V2 TVec2; // Shared actual ParseBoundPoints point storage.
static inline f32 Dot2(f32 ax, f32 bx, f32 az, f32 bz) { return ax * bx + az * bz; }

typedef Bound TPath; // Shared actual producer: n at0, cap at4, points at8.

struct TCar {
    u8 pad0[0x10];
    u32 model;  // offset 0x10
    u8 pad14[0x18 - 0x14];
    ValVec3 fwd;  // offset 0x18
    u8 pad24[0x30 - 0x24];
    ValVec3 vel;  // offset 0x30
    RMtx frame;  // offset 0x3C (origin = position, 0x60)
    u8 pad6C[0x118 - 0x6C];
    ValVec3 v118;  // offset 0x118
};



extern "C" {
void DrawTutorialPopup(const char* title, const char* msg);
int GetTutorialLevelInEvent(void);
int CountMandatoryChallenges(void);
void RemoveStuntWatcher(class StuntWatcher* w);  // remove stunt watcher
void StartRingChalSet(int a, int b, int c);
GameMode* GetGameMode(void);

void UpdateUIPulse(int a);
void SetChalListOpenRequest(int a);
void SetNamedCamera(const char* name, int a);
int GetWorldFadeAlpha(void);
void DrawTextElementf(void* elem, const char* fmt, ...);
void SetCarBrake(TCar* car, f32 v);
void SetCarThrottle(TCar* car, f32 v);
void SetCarSteering(TCar* car, f32 v);
void StartPhysicsMode(int a, int b);
void FadeOutAndEndRaceIfIdle(void);
void PlaceCarOnGround(TCar* car, TVec2* pos, TVec2* dir);
}
const char* GetEventDisplayName(int id);
extern s32 gCarBodyCount;  // car count

extern TCar* gCarBodies[];  // race cars
extern f32 gPhysicsTime;      // race clock
extern f32 __float_epsilon[];    // FLT_EPSILON

extern "C" {
int IsInterludePlaying(void);
void TryShowPopup(int a, int b);
void QueuePopup(const char* title, const char* msg, void (*cb)(const char*, const char*), void* arg);
int GetRacerCount(void);
int IsCarInBound(TCar* car, TPath* path);
void StartReturnToCarCam(int a);
void SnapToGround(void* p);
void fn_802A95A8(const void* a, const void* b);
void SetZoneLiteFreeLaps(int a);
void DrawArtElem(void* art, s32 color, s32 tex);
void FormatTime(char* buf, s32 size, int fields, f32 secs);  // format a time
void PrintLayoutText(ILayout* l, const char* elem, const char* fmt, ...);
const char* GetLocalizedString(const char* key);  // localize
s32 mrModelLoad(const char* name, int a, int b);
void GetModelBox(s32 model, f32* box);
GameSound* CreateSound2D(const char* name, int flags);
int sscanf(const char* s, const char* fmt, ...);
TPath* ParseBoundPoints(ValueNode* n);
double sqrt(double x);
void MemFreeType1(void* p);  // MemFree
void mrModelUnload(s32 model);
}  // extern "C"
void SetRacingCamera(long, int);
extern "C" {
s32 SetRenderAmbientColor(s32 a);
s32 SetRenderLightColor(s32 a);
void DrawLightWall(void* pts, int n, u32 color, s32 tex, int a);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
ILayout* CreateOverlayLayoutCmd(ILayout* l, ValueNode* desc);
}

void GetTipsCamera(RMtx* cam, f32* fov);
extern "C" void SetSavedCameraPose(RMtx* cam, int a, f32 fov);

// A help page: its text and its optional overlay layout.
struct HelpPage {
    const char* desc;  // offset 0x0
    ILayout* lyt;       // offset 0x4
};

// A token to collect: a point (coin) or a line to cross.
// EVec3: rvec.h's RVec3.
struct TutorialToken {
    TutorialToken(void) {}
    ValVec3 pos;      // offset 0x0
    RVec3 ends[2];  // offset 0xC
    TVec2 mid;      // offset 0x24
    TVec2 dir;      // offset 0x2C
    TPath* path;    // offset 0x34
    f32 bob;        // offset 0x38
    u8 active;      // offset 0x3C
    u8 crossed[8];  // offset 0x3D
};

// A challenge required stunt: type and minimum rank.
struct StuntReq {
    s32 type;  // offset 0x0
    s32 rank;  // offset 0x4
    u8 done;   // offset 0x8
};

class CSubTaskMgr : public ISubTaskMgr {
public:
    virtual ~CSubTaskMgr(void) {}
    virtual int GetDriveTarget(int a, int b, int c, int d, u32* flags);
    virtual int vf10(int a, f32* out, int car);
    virtual int vf14(void);
    virtual void vf18(void);
    virtual int vf1C(void);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int GetRespawn(void);
};

extern "C" int IsTutorialDone(void);
namespace {

class Challenge;
class StuntChallenge;
class FreestyleChallenge;
static inline void SetupChallenge(Challenge* c, ValueNode* n);
static inline void SetupStunt(StuntChallenge* c, ValueNode* n);
static inline void SetupFreestyle(FreestyleChallenge* c, ValueNode* n);

// The challenges' common part: help pages, the result and place targets.
class ChallengeBase : public Task {
public:
    ChallengeBase(ValueNode* n) { node = n; }
    virtual ~ChallengeBase(void) {}
    virtual void Init(void) {}
    virtual void Shutdown(void) {}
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
            const struct { HelpPage* page; } entry = {&pages.data[pages.count++]};
            int k = i + 1;
            SafeSprintf(buf, sizeof(buf), "desc%d", k);
            entry.page->desc = node->GetValue(buf);
            SafeSprintf(buf, sizeof(buf), "lyt%d", k);
            entry.page->lyt = 0;
            if (node->Has(buf)) {
                const char* name = node->GetValue(buf);
                if (cmds) {
                    ValueNode* d = cmds->FindChild(name);
                    if (d) {
                        entry.page->lyt = CreateOverlayLayoutCmd(gTutorialOverlayLayout, d);
                    }
                }
            }
        }
        if (cmds) {
            FreeValueTable(cmds);
        }
    }
    virtual void Unload(void) {
        int i;
        for (i = 0; i < pages.count; i++) {
            if (pages.data[i].lyt) {
                delete pages.data[i].lyt;
            }
        }
        pages.count = 0;
    }
    virtual void Start(void) {
        int i;
        result = 0;
        resultSet = 0;
        resultTime = -1000.0f;
        for (i = 0; i < pages.count; i++) {
            QueuePopup(node->GetString("title", ""), pages.data[i].desc, DrawTutorialPopup, pages.data[i].lyt);
        }
    }
    virtual void Update(void) {
        if (!IsInterludePlaying()) {
            TryShowPopup(8, 0);
        }
    }
    virtual int Draw(int a) { return 0; }
    virtual int DrawResults(int a) { return 0; }
    virtual void Draw3D(void) {}
    virtual void Camera(void) {}
    virtual int Key(int k) { return 0; }
    virtual int AllowPause(void) { return 1; }
    virtual void SetResult(int r) {  // 0x60
        if (!resultSet) {
            result = r;
            resultSet = 1;
            resultTime = gPhysicsTime;
        }
    }
    virtual int Get(f32* out, int i) {
        *out = speed[i];
        return 1;
    }
    virtual int Query(void* car, int i, int c);
    virtual f32 Time(void) { return 5.0f; }
    virtual const char* Title(void) { return node->GetString("title", ""); }
    virtual int TimedOut(void) = 0;  // 0x64

    ValueNode* node;           // offset 0x4
    s32 result;                // offset 0x8
    f32 resultTime;            // offset 0xC
    u8 resultSet;              // offset 0x10
    f32 speed[8];              // offset 0x14
    FixedArr<HelpPage, 8> pages;  // offset 0x34
};

// A timed challenge: collect the tokens (and, in the subclasses, do the stunts) before the time runs out.
class Challenge : public ChallengeBase {
public:
    Challenge(ValueNode* n) : ChallengeBase(n) { SetupChallenge(this, n); }
    virtual ~Challenge(void) {}
    virtual void Init(void);
    virtual void Shutdown(void);
    // The end-of-challenge car loop's counter belongs to the virtual and is lent to Collect (as Start lends its
    // counter to StartTokens): here it is Update's own local and is coloured last (r23); in the Stunt/Freestyle
    // Updates, which expand this function, it is an inline's object and is coloured early. That is retail's
    // "walker above the counter only in Challenge::Update" (FACTS 2026-11-17 fable-rules2).
    virtual void Update(void) {
        int i;
        ChallengeBase::Update();
        Collect(i);
    }
    void StartTokens(int& i) {
        TutorialToken* t;
        int j;
        got = 0;
        time = 0.0f;
        passed = 0;
        endTime = 0.0f;
        cont = 0;
        crashed = 0;
        ready = 1;
        for (i = 0; i < tokens.count; i++) {
            t = &tokens.data[i];
            SnapToGround(t);
            t->pos.y += t->bob;
            if (t->path) {
                for (j = 0; j < sizeof(t->ends) / sizeof(t->ends[0]); j++) {
                    SnapToGround(&t->ends[j]);
                }
            }
            t->active = 1;
            if (t->path) {
                fn_802A95A8(&t->mid, &t->dir);
                SetZoneLiteFreeLaps(1);
            }
        }
    }

    virtual void Start(void) {
        int i;
        ChallengeBase::Start();
        StartTokens(i);
    }

    // The derived starts use separate page and token counters.
    void StartDerivedChallenge(void) {
        ChallengeBase::Start();
        int tokenIndex;
        StartTokens(tokenIndex);
    }
    virtual int IsDone(void) const { return result != 0; }
    virtual int IsPassed(void) const { return result == 1; }
    virtual int State(void) {
        int r = 0;
        if (IsDone() && cont) {
            r = 1;
        }
        return r;
    }
    virtual void Event(int a, int b, int c) {
        if (!IsDone()) {
            switch (a) {
            case 0:
                if (gCarBodies[b]->model == 'PCAR') {
                    SetResult(2);
                    crashed = 1;
                }
                break;
            }
        }
    }
    virtual int Draw(int a) {
        f32 now = gPhysicsTime;
        if (now > Time() && !IsPassed()) {
            char buf[0x14];
            DrawArtElem(gChallengeListLayout->FindArt("timer_art"), -1, gTutorialTimerTexture);
            DrawTextElemDefault(gChallengeListLayout->Find("timer_title"));
            FormatTime(buf, sizeof(buf), 3, limit - time);
            PrintLayoutText(gChallengeListLayout, "timer", "%s", buf);
        }
        return 0;
    }
    virtual int DrawResults(int a) {
        if (endTime > 0.5f) {
            DrawTextElemDefault(gChallengeListLayout->Find("continue"));
        }
        return 1;
    }
    virtual int AllowExit(void) { return endTime < 0.5f; }
    virtual void Camera(void);
    virtual void Draw3D(void);
    virtual int Key(int k) {
        if (endTime > 0.5f) {
            if (k == 'X') {
                if (cont) {
                    gTutorialSkipRequested = 1;
                }
                cont = 1;
                return 1;
            }
            if (k == 0x1Bu) {
                gTutorialSkipRequested = 1;
                return 1;
            }
        }
        return 0;
    }
    virtual int TimedOut(void) { return time > limit; }

    void Collect(int& i);

    s32 needed;      // offset 0x80
    f32 limit;       // offset 0x84
    u8 passed;       // offset 0x88
    f32 endTime;     // offset 0x8C
    u8 cont;         // offset 0x90
    u8 crashed;      // offset 0x91
    s32 got;         // offset 0x94
    f32 time;        // offset 0x98
    u8 ready;        // offset 0x9C
    s32 model;       // offset 0xA0
    u8 padA4[0xCC - 0xA4];
    f32 radius;      // offset 0xCC
    s32 tex;         // offset 0xD0
    u32 color;       // offset 0xD4
    u8 pillars;      // offset 0xD8
    GameSound* snd;      // offset 0xDC
    FixedArr<TutorialToken, 16> tokens;  // offset 0xE0
};

// A stunt challenge: also do the listed stunts (only stunts: the stunts alone pass it).
class StuntChallenge : public Challenge, public StuntWatcher {
public:
    StuntChallenge(ValueNode* n) : Challenge(n) { SetupStunt(this, n); }
    virtual ~StuntChallenge(void) { RemoveStuntWatcher(this); }
    virtual void Start(void) {
        int i;
        StartDerivedChallenge();
        for (i = 0; i < stunts.count; i++) {
            stunts.data[i].done = 0;
        }
        done = 0;
        stuntTime = 0.0f;
    }
    virtual void Update(void) {
        int all = AllStunts();
        if (all) {
            ready = 1;
            stuntTime += 0.016683351f;
            if (onlyStunts && stunts.count > 0) {
                SetResult(1);
            }
        } else {
            ready = 0;
        }
        Challenge::Update();
        if (!all && got >= needed) {
            SetResult(4);
        }
    }
    virtual int IsDone(void) const {
        f32 delay = finishDelay;
        if (IsPassed()) {
            return stuntTime > delay;
        }
        return result != 0;
    }
    virtual int IsPassed(void) const { return result == 1; }
    virtual void Event(int a, int b, int c) {
        if (!IsDone()) {
            switch (a) {
            case 2:
                Notify(0x10, b, 5);
                break;
            case 1:
                Notify(0x11, b, 5);
                break;
            case 3:
                Notify(0x12, b, 5);
                break;
            case 4:
                Notify(0x13, b, 5);
                break;
            }
        }
        Challenge::Event(a, b, c);
    }
    virtual int Draw(int a);
    virtual int DrawResults(int a);
    virtual void Notify(s32 type, int car, int rank) {
        if (gCarBodies[car]->model == 'PCAR' && done < stunts.count && !IsDone()) {
            int i;
            for (i = 0; i < stunts.count; i++) {
                StuntReq* r = &stunts.data[i];
                if (!r->done && (r->type == type || (r->type == 4 && type == 5) || (r->type == 11 && type == 12)) &&
                    r->rank <= rank) {
                    r->done = 1;
                    done++;
                }
            }
        }
    }

    int AllStunts(void) {
        int i;
        for (i = 0; i < stunts.count; i++) {
            if (!stunts.data[i].done) {
                return 0;
            }
        }
        return 1;
    }

    FixedArr<StuntReq, 4> stunts;  // offset 0x570
    s32 done;                   // offset 0x5AC
    u8 onlyStunts;              // offset 0x5B0
    f32 stuntTime;              // offset 0x5B4
    f32 finishDelay;            // offset 0x5B8
};

// A freestyle challenge: reach a score in the time.
class FreestyleChallenge : public Challenge {
public:
    FreestyleChallenge(ValueNode* n) : Challenge(n) { SetupFreestyle(this, n); }
    virtual ~FreestyleChallenge(void) {}
    virtual void Start(void) {
        StartDerivedChallenge();
        passedScore = 0;
        ended = 0;
        f574 = 0.0f;
        if (gTutorialChallengeIndex > 0) {
            StartRingChalSet(0, 0, gTutorialChallengeIndex - 1);
        }
    }
    virtual int IsPassed(void) const { return passedScore; }
    virtual void Event(int a, int b, int c) {
        if (a == 5 && !ended) {
            if (c >= threshold) {
                passedScore = 1;
            }
            ended = 1;
        }
    }
    virtual void Update(void) {
        if (OutOfTime()) {
            ended = 1;
        }
        Challenge::Update();
    }
    int OutOfTime(void) { return time > limit; }
    virtual int Draw(int a) {
        if (!ended) {
            return Challenge::Draw(a);
        }
        return 0;
    }
    virtual int DrawResults(int a);
    virtual int IsDone(void) const { return ended; }
    virtual int State(void) { return ended; }

    u8 passedScore;  // offset 0x56C
    u8 ended;        // offset 0x56D
    s32 threshold;   // offset 0x570
    f32 f574;        // offset 0x574
};

// The challenge list screen.
class ChalList : public Task {
public:
    ChalList(void) {}
    virtual ~ChalList(void) {}
    virtual void Init(void) {
        sel = 1;
        pick = 0;
        done = 0;
        exit = 0;
        told = 0;
    }
    virtual void Shutdown(void) {}
    virtual void Load(void) {}
    virtual void Unload(void) {}
    virtual void Update(void);
    virtual void Start(void);
    virtual int IsDone(void) const { return done; }
    virtual int IsPassed(void) const { return done; }
    virtual int State(void) { return done; }
    virtual int Key(int k);
    virtual f32 Time(void) { return 0.0f; }
    virtual int Query(void* car, int i, int c) { return 0; }
    virtual void Event(int a, int b, int c) {}
    virtual int Draw(int a);
    virtual int DrawResults(int a) { return 1; }
    virtual void Camera(void) {
        RMtx cam;
        f32 fov;
        GetTipsCamera(&cam, &fov);
        SetSavedCameraPose(&cam, 0, fov);
        SetRacingCamera(0x15, -1);
    }
    virtual void Draw3D(void) {}
    virtual int AllowPause(void) { return 0; }
    virtual int AllowExit(void) { return 0; }
    virtual const char* Title(void) { return "Challenge List"; }

    u8 pick;  // offset 0x4
    u8 done;  // offset 0x5
    u8 exit;  // offset 0x6
    u8 told;  // offset 0x7
    s32 sel;  // offset 0x8
};



class ChalSubTaskMgr : public CSubTaskMgr {
public:
    virtual int GetDriveTarget(int a, int b, int c, int d, u32* flags) {
        if (IsTutorialDone()) {
            *flags |= 0x1150;
            return 1;
        }
        return 0;
    }
    virtual int vf10(int a, f32* out, int car) {
        if (gCarBodies[car]) {
            *out = 0.0f;
            gTutorialChallenges.data[gTutorialChallengeIndex]->Get(out, car);
        }
        return 0;
    }
    virtual int vf14(void) { return 1; }
    virtual int vf1C(void) { return 0; }
};

}  // namespace

namespace {

static inline void SetupChallenge(Challenge* c, ValueNode* n) {
    c->needed = 0;
    c->limit = n->GetFloat("time_limit", 10.0f);
    c->radius = 5.5f;
}

static inline void SetupStunt(StuntChallenge* c, ValueNode* n) {
    StuntReq* r;
    const char* type;
    int k;
    int i;
    ValueNode* s;
    c->onlyStunts = n->GetBool("only_stunts", 0);
    i = 0;
    for (s = n->GetChildAt(0); s; s = n->GetChildAt(++i)) {
        if (strcasecmp(s->GetName(), "stunt") == 0) {
            const char* names[4] = {"nice_landing", "turbo_jump", "pow_item", "morph_trigger"};
            r = &c->stunts.data[c->stunts.count++];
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
    c->finishDelay = n->GetFloat("finish_delay", 1.0f);
    AddStuntWatcher((StuntWatcher*)c);

}

static inline void SetupFreestyle(FreestyleChallenge* c, ValueNode* n) {
    ValueNode* s;
    int i;
    c->threshold = 0;
    for (i = 0; (s = n->GetChildAt(i)) != 0; i++) {
        if (strcasecmp(s->GetName(), "stunt") == 0) {
            c->threshold = s->GetIntValue("score_threshold");
        }
    }

}

}  // namespace

extern "C" {

int GetTutorialLevelInEvent(void) { return gTutorialLevel - gTutorialFirstLevel; }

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

int IsTutorialTaskActive(void);

int fn_801613E0(int key) {
    if (IsTutorialTaskActive()) {
        switch (key) {
        case 3:
            gTutorialChallengeIndex = 0;
            RestartPhysics();
            return 1;
        }
    }
    return 0;
}

void DrawTutorialPopup(const char* title, const char* msg) {
    if (gChallengeListLayout) {
        GartElem* box = gChallengeListLayout->FindBox("popup_box");
        GartElem* head;
        TextElem* t;
        f32 x;
        f32 y;
        if (box) {
            DrawOverlayBox(box, 0x96FFFFFF, gChallengeListLayout->FindSet("popup_box_art"));
        }
        head = gChallengeListLayout->FindBox("popup_title");
        if (head) {
            DrawOverlayBox(head, -1, gChallengeListLayout->FindSet("popup_box_art"));
        }
        t = gChallengeListLayout->Find("popup_msg");
        LayoutToScreenPos(&x, &y, t->pos.x, t->pos.y, t->elemJust);
        DrawFormattedText(t->scale, t->color, t->just, x, y, box->w - 34.0f, "%s", msg);
        DrawLayoutTextF(gChallengeListLayout, "popup_title_elem", "%s", title);
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
    }
}

EventInfo* FindTutorialEvent(int n);
int CountEventChallenges(int event);

int CountChallengesBeforeSet(int n) {
    int total = 0;
    int i;
    for (i = 0; i < n; i++) {
        total += CountEventChallenges((int)FindTutorialEvent(i));
    }
    return total;
}

void CreateTutorialChallenges(void);

void InitTutorial(void) {
    int i;
    u8* slot = (u8*)IdentGetCurrentSlot();
    gTutorialLevel = 1;
    SyncOptionInt(slot + 0xC, gTutorialLevelKey, &gTutorialLevel);
    gTutorialPassedNewLevel = 0;
    gTutorialLevelReached = gTutorialLevel;
    gTutorialSkipRequested = 0;
    CreateTutorialChallenges();
    if (gTutorialChallenges.count > 1) {
        gTutorialChallengeIndex = 0;
        gCurrentTutorialTask = gTutorialChallenges.data[0];
    } else {
        gCurrentTutorialTask = 0;
        gTutorialChallengeIndex = -1;
    }
    for (i = 0; i < gTutorialChallenges.count; i++) {
        gTutorialChallenges.data[i]->Init();
    }
}

void ShutdownTutorialChallenges(void) {
    int i;
    SetOptionInt((u8*)IdentGetCurrentSlot() + 0xC, gTutorialLevelKey, gTutorialLevel);
    for (i = 0; i < gTutorialChallenges.count; i++) {
        gTutorialChallenges.data[i]->Shutdown();
        delete gTutorialChallenges.data[i];
    }
    gTutorialChallenges.count = 0;
    gCurrentTutorialTask = 0;
}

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
        gTutorialChallenges.data[i]->Load();
    }
}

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
        gTutorialChallenges.data[i]->Unload();
    }
}

void StartTutorialChallenge(void) {
    if (gTutorialChallengeIndex >= 0 && gTutorialChallengeIndex < gTutorialChallenges.count) {
        gCurrentTutorialTask = gTutorialChallenges.data[gTutorialChallengeIndex];
    }
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Start();
    }
    gTutorialSkipRequested = 0;
}

void UpdateTutorial(void) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Update();
    }
}

void TutorialEvent(int a, int b, int c) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Event(a, b, c);
    }
}

int DrawTutorial(void) {
    if (gCurrentTutorialTask) {
        if (gCurrentTutorialTask->IsDone()) {
            return gCurrentTutorialTask->DrawResults(0);
        }
        return gCurrentTutorialTask->Draw(0);
    }
    return 0;
}

void DrawTutorial3D(void) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Draw3D();
    }
}

int HandleTutorialKey(int unused, int key) {
    if (gCurrentTutorialTask && gCurrentTutorialTask->Key(key)) {
        if (!gTutorialSkipRequested) {
            PlayDashSounds();
        }
        gTutorialSkipRequested = 0;
        return 1;
    }
    return 0;
}

f32 GetTutorialTime(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->Time();
    }
    return 0.0f;
}

int GetTutorialTaskState(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->State();
    }
    return 0;
}

int IsTutorialDone(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->IsDone();
    }
    return 0;
}

int QueryTutorialTask(int a, int b, int c) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->Query((void*)a, b, c);
    }
    return 0;
}

void UpdateTutorialCamera(void) {
    if (gCurrentTutorialTask) {
        gCurrentTutorialTask->Camera();
    }
}

int IsTutorialTaskActive(void) { return gCurrentTutorialTask != 0; }

int TutorialAllowsStunts(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->AllowPause();
    }
    return 1;
}

int TutorialAllowsPause(void) {
    if (gCurrentTutorialTask) {
        return gCurrentTutorialTask->AllowExit();
    }
    return 1;
}

}  // extern "C"

static inline int HasNode(ValueNode* n, const char* name) { return n->FindChild(name) != 0; }

extern "C" {

CSubTaskMgr* CreateChallengeSubTaskMgr(void) {
    ValueNode* v = GetEvent(GetPhysicsRaceOpts()->event)->node;
    if (HasNode(v, "challenge")) {
        return new ("chalsubtaskmgr") ChalSubTaskMgr;
    }
    return 0;
}

s32 GetTutorialLevel(void) {
    s32 v;
    u8* slot = (u8*)IdentGetCurrentSlot();
    v = 1;
    SyncOptionInt(slot + 0xC, gTutorialLevelKey, &v);
    return v;
}

int CountTutorialEvents(void);

int CountMandatoryChallenges(void) {
    int n = CountTutorialEvents();
    int total = 0;
    int i;
    for (i = 0; i < n; i++) {
        EventInfo* e = GetEvent((int)FindTutorialEvent(i));
        if (e->node->GetBool("mandatory", 0)) {
            total += CountEventChallenges(e->id);
        }
    }
    return total;
}

void CompleteAllTutorials(void) {
    int n;
    int bonus;
    n = CountChallengesBeforeSet(CountTutorialEvents() - 1);
    bonus = CountEventChallenges((int)FindTutorialEvent(CountTutorialEvents() - 1));
    bonus += n;
    SetOptionInt((u8*)IdentGetCurrentSlot() + 0xC, gTutorialLevelKey, bonus + 1);
}

EventInfo* FindTutorialEvent(int n) {
    int i;
    for (i = 0; i < GetNumEvents(); i++) {
        if (n == GetEvent(i)->node->GetInt("tutorial", -999)) {
            return (EventInfo*)i;
        }
    }
    return (EventInfo*)-1;
}

int CountTutorialEvents(void) {
    int n = 0;
    while ((int)FindTutorialEvent(n) >= 0) {
        n++;
    }
    return n;
}

// Form unproven: per-player setup specializes the actual player count to one here, as in GameDoEve's
// count/slot setup. Native instruction motion hoists the two key high parts from this loop; names and
// the original loop spelling are unknown. The count also configures the real player count.
void RunTutorialEvent(int n) {
    EventInfo* e;
    u32 color;
    int ev;
    s32 driver;
    s32 vehicle;
    u8 buf[0xB8];
    GetTutorialLevel();
    ev = (int)FindTutorialEvent(n);
    e = GetEvent(ev);
    int playerCount = 1;
    fn_80137C78(playerCount);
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
    gTutorialFirstLevel = CountChallengesBeforeSet(n);
    RunEventByIndex(ev, buf);
    gTutorialEvent = -1;
    gTutorialFirstLevel = -1;
    fn_80137C80(0);
    AchievementsClearSession();
    GetTutorialLevel();
    SaveMemCard();
}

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

int HandleTutorialMenuChoice(int key) { return fn_801613E0(key); }


}  // extern "C"

extern "C" {
void DrawLayoutArtPart(ILayout* l, GartElem* e, const char* set, int part);
void GetUIPulseGlow(u8* alpha, f32* pulse, u32* color, int a);
}
namespace {

struct Delta2 {
    f32 x;
    f32 z;
};

inline void Challenge::Collect(int& i) {
    if (!IsDone()) {
        int n;
        TCar* car;
        TutorialToken* t;
        int j;
        for (n = 0; n < GetRacerCount(); n++) {
            // The test reads the table and the car pointer is taken inside. MWCC merges the two loads into one
            // late temporary, so the car is coloured after both loop walkers (retail r23).
            if (gCarBodies[n]->model == 'PCAR') {
                car = gCarBodies[n];
                for (j = 0; j < tokens.count; j++) {
                    t = &tokens.data[j];
                    if (t->active) {
                        if (t->path) {
                            if (IsCarInBound(car, t->path)) {
                                if (!t->crossed[n]) {
                                    Delta2 v;
                                    v.x = car->v118.x;
                                    v.z = car->v118.z;
                                    if (v.x * v.x + v.z * v.z > 0.001f) {
                                        f32 inv = 1.0f / (f32)sqrt(v.x * v.x + v.z * v.z);
                                        v.x *= inv;
                                        v.z *= inv;
                                        if (Dot2(v.x, t->dir.x, v.z, t->dir.y) > 0.1f) {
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
                        } else if (PSVECSquareDistance((const Vec*)t, &car->frame.pos) < radius * radius) {
                            got++;
                            t->active = 0;
                            snd->Play();
                            break;
                        }
                    }
                }
            }
        }
        time += 0.016683351f;
        if (time >= limit) {
            SetResult(3);
        }
        if (got >= needed && ready) {
            SetResult(1);
            passed = 1;
        }
    } else {
        if ((f32)__fabs(endTime) <= __float_epsilon[0]) {
            StartReturnToCarCam(0);
            for (i = 0; i < GetRacerCount(); i++) {
                GetGameMode()->OnCarFinish((RaceCarRec*)gCarBodies[i], i);
            }
        }
        endTime += 0.016683351f;
        if (cont) {
            if (IsPassed() && GetTutorialLevelInEvent() == gTutorialChallengeIndex) {
                gTutorialPassedNewLevel = 1;
                gTutorialLevelReached = gTutorialLevel;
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


// Name unproven: wrapped boundary index (index modulo the point count).
static inline int InitWrappedBoundaryIndex(const TPath* boundary, int index) {
    return index % boundary->n;
}

// Name unproven: squared length of the boundary edge ending at point index (wrapped).
// The Delta2 is a memory object here, so the count is re-read every iteration like retail.
static inline f32 InitBoundaryEdgeSquaredLength(const TVec2* pts, const TPath* boundary, int index) {
    const TVec2* c = &pts[index % boundary->n];
    const TVec2* b = &pts[(index - 1) % boundary->n];
    Delta2 d;
    d.z = b->y - c->y;
    d.x = b->x - c->x;
    return d.x * d.x + d.z * d.z;
}

// Name unproven: index of the longest boundary edge. The point base comes in from the caller's own local, so it
// stays a named value (coloured after the per-iteration count load: retail count r8, base r9).
static inline int InitLongestPathEdge(const TVec2* points, TPath* p) {
    int best = -1;
    f32 max = -999.0f;
    for (int i = 1; i <= p->n; i++) {
        f32 length = InitBoundaryEdgeSquaredLength(points, p, i);
        if (length > max) {
            max = length;
            best = i;
        }
    }
    return best;
}

// PROVISIONAL complete perpendicular unit-direction operation; all original math retained.
static inline void InitPerpendicularUnit(TVec2& dir) {
    f32 x;
    f32 z = dir.x;
    f32 inv;
    dir.x = -dir.y;
    dir.y = z;
    x = dir.x;
    inv = 1.0f / (f32)sqrt(x * x + dir.y * dir.y);
    dir.x *= inv;
    dir.y *= inv;
}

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
        m = w > m ? w : m;
        w = box[1] - box[0];
        m = w > m ? w : m;
        radius = m / 2.0f;
    }
    tex = LoadTextureByName("zonelite.tex", 0);
    snd = CreateSound2D("levelup.sfx", 1);
    pillars = node->GetBool("draw_pillars", 0);
    if (sscanf(node->GetString("pillar_color", "#ffffff00"), "#%x", &color) != 1) {
        color = -1;
    }
    {
        n = node;
        tokens.count = 0;
        if (n && HasNode(n, "end")) {
            TutorialToken* t = &tokens.data[tokens.count++];
            TPath* p;
            int i;
            t->path = p = ParseBoundPoints(n->FindChild("end"));
            const TVec2* points = p->pts;
            int best = InitLongestPathEdge(points, p);
            {
                // PROVISIONAL working-set declaration order, predicted from actual stack-list allocation.
                ValVec3 n3;
                ValVec3 e2;
                ValVec3 e1;
                Delta2 d2;
                Delta2 d1;
                TVec2 b;
                TVec2 a;
                TVec2* pa = &p->pts[InitWrappedBoundaryIndex(p, best - 1)];
                t->ends[0].x = pa->x;
                t->ends[0].y = 0.0f;
                t->ends[0].z = pa->y;
                TVec2* pb = &t->path->pts[best % t->path->n];
                t->ends[1].x = pb->x;
                t->ends[1].y = 0.0f;
                t->ends[1].z = pb->y;
                a.x = t->ends[0].x;
                a.y = t->ends[0].z;
                b.x = t->ends[1].x;
                b.y = t->ends[1].z;
                t->mid.x = a.x + b.x;
                t->mid.y = a.y + b.y;
                t->mid.x *= 0.5f;
                t->mid.y *= 0.5f;
                TVec2* c = &t->path->pts[(best + 1) % t->path->n];
                d1.x = c->x - b.x;
                d1.z = c->y - b.y;
                d2.x = a.x - b.x;
                d2.z = a.y - b.y;
                e1.x = d1.x;
                e1.y = 0.0f;
                e1.z = d1.z;
                e2.x = d2.x;
                e2.y = 0.0f;
                e2.z = d2.z;
                PSVECNormalize((const Vec*)&e1, (Vec*)&e1);
                PSVECNormalize((const Vec*)&e2, (Vec*)&e2);
                PSVECCrossProduct((const Vec*)&e1, (const Vec*)&e2, (Vec*)&n3);
                if (n3.y > 0.0f) {
                    t->dir.x = a.x - t->mid.x;
                    t->dir.y = a.y - t->mid.y;
                } else {
                    t->dir.x = b.x - t->mid.x;
                    t->dir.y = b.y - t->mid.y;
                }
            }
            InitPerpendicularUnit(t->dir);
            for (i = 0; i < 8; i++) {
                t->crossed[i] = 0;
            }
            t->active = 1;
            needed++;
        }
    }
}

inline void Challenge::Shutdown(void) {
    int i;
    for (i = 0; i < tokens.count; i++) {
        if (tokens.data[i].path) {
            MemFreeType1(tokens.data[i].path);
        }
    }
    delete snd;
    gxForgetTexture(tex);
    mrModelUnload(model);
}

inline void Challenge::Camera(void) {
    if (IsDone()) {
        if (gPhysicsTime - resultTime > 4.0f) {
            RMtx cam;
            f32 fov;
            GetTipsCamera(&cam, &fov);
            SetSavedCameraPose(&cam, 0, fov);
            SetRacingCamera(0x15, -1);
        } else {
            SetRacingCamera(0x20, -1);
        }
    }
}

inline void Challenge::Draw3D(void) {
    s32 z = SetRenderAmbientColor(-0x100);
    s32 c = SetRenderLightColor(0);
    if (model != -1) {
        int i;
        for (i = 0; i < tokens.count; i++) {
            TutorialToken* t = &tokens.data[i];
            if (t->active && t->path && pillars) {
                DrawLightWall(t->ends, 2, color, tex, 0);
            }
        }
    }
    SetRenderAmbientColor(z);
    SetRenderLightColor(c);
}

static inline void DrawBars(void) {
    DrawArtElem(gChallengeListLayout->FindArt("bar_top"), -1, gTutorialBarTopTexture);
    DrawArtElem(gChallengeListLayout->FindArt("bar_bot"), -1, gTutorialBarBottomTexture);
}

inline int StuntChallenge::Draw(int a) { return Challenge::Draw(a); }

inline int StuntChallenge::DrawResults(int a) {
    const char* body;
    TextElem* t;
    ArtElem* art;
    DrawBars();
    if (IsPassed()) {
        DrawArtElem(gChallengeListLayout->FindArt("results_art"), -1, gTutorialPassTexture);
        DrawLayoutTextF(gChallengeListLayout, "results1", GetLocalizedString("Tutorial:PASSED_HEAD"));
        body = GetLocalizedString("Tutorial:PASSED_BODY");
    } else {
        DrawArtElem(gChallengeListLayout->FindArt("results_art"), -1, gTutorialFailTexture);
        DrawLayoutTextF(gChallengeListLayout, "results1", GetLocalizedString("Tutorial:FAILED_HEAD"));
        if (result == 4) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_STUNT");
        } else if (result == 2) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_CRASH");
        } else {
            body = GetLocalizedString("Tutorial:FAILED_BODY_TIME");
        }
    }
    t = gChallengeListLayout->Find("results2");
    art = gChallengeListLayout->FindArt("results_art");
    if (t && art) {
        f32 px;
        f32 py;
        LayoutToScreenPos(&px, &py, t->pos.x, t->pos.y, t->elemJust);
        DrawFormattedText(t->scale, t->color, t->just, px, py, art->w - 100.0f, "%s", body);
    }
    if (endTime > 0.5f) {
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
    }
    return 1;
}

inline int FreestyleChallenge::DrawResults(int a) {
    const char* body;
    TextElem* t;
    ArtElem* art;
    DrawBars();
    if (IsPassed()) {
        DrawArtElem(gChallengeListLayout->FindArt("results_art"), -1, gTutorialPassTexture);
        DrawLayoutTextF(gChallengeListLayout, "results1", GetLocalizedString("Tutorial:PASSED_HEAD"));
        body = GetLocalizedString("Tutorial:PASSED_BODY");
    } else {
        DrawArtElem(gChallengeListLayout->FindArt("results_art"), -1, gTutorialFailTexture);
        DrawLayoutTextF(gChallengeListLayout, "results1", GetLocalizedString("Tutorial:FAILED_HEAD"));
        if (OutOfTime()) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_TIME");
        } else if (crashed) {
            body = GetLocalizedString("Tutorial:FAILED_BODY_CRASH");
        } else {
            body = GetLocalizedString("Tutorial:FAILED_BODY_STUNT");
        }
    }
    t = gChallengeListLayout->Find("results2");
    art = gChallengeListLayout->FindArt("results_art");
    if (t && art) {
        f32 px;
        f32 py;
        LayoutToScreenPos(&px, &py, t->pos.x, t->pos.y, t->elemJust);
        DrawFormattedText(t->scale, t->color, t->just, px, py, art->w - 100.0f, "%s", body);
    }
    if (endTime > 0.5f) {
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
    }
    return 1;
}

inline int ChalList::Key(int k) {
    if (GetWorld()->menuState == 0) {
        if (!exit) {
            switch (k) {
            case 0x126: {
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
            case 0x128: {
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
            case 0x1B:
                gTutorialSkipRequested = 1;
                return 1;
            }
        } else {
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

inline void ChalList::Start(void) {
    TVec2 b;
    TVec2 a;
    SetChalListOpenRequest(1);
    {
        int n = GetTutorialLevelInEvent();
        if (gTutorialPassedNewLevel && n <= gTutorialChallenges.count) {
            sel = n;
        }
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
    fn_802A95A8(&b, &a);
    SetNamedCamera("challist", 0);
    {
        QueuePopup(GetLocalizedString("Tutorial:FINISHED_HEAD"), (GetLocalizedString("Tutorial:FINISHED_BODY")), DrawTutorialPopup, 0);
    }
}

inline void ChalList::Update(void) {
    int i;
    if (gTutorialLevelReached <= CountMandatoryChallenges() && gTutorialLevel > CountMandatoryChallenges() && !told) {
        TryShowPopup(8, 1);
        told = 1;
    }
    for (i = 0; i < gCarBodyCount; i++) {
        TCar* car = gCarBodies[i];
        RMtx m;
        SetCarBrake(car, 1.0f);
        SetCarThrottle(car, 0.0f);
        SetCarSteering(car, 0.0f);
        m = car->frame;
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

static inline void DrawEntry(ChalList* list, TextElem* el, int i, TextElem* e1, TextElem* e2, GartElem* but, GartElem* star, int& off) {
    TextElem te = *el;
    GartElem b;
    f32 dx = te.pos.x - e1->pos.x;
    f32 dy = te.pos.y - e1->pos.y;
    b = *but;
    off = i != list->sel;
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
            int done = i <= GetTutorialLevelInEvent();
            GartElem d = *star;
            d.pos.y += dy;
            d.pos.x += dx;
            if (!done) {
                d.color = 0x55FFFFFF;
            }
            DrawLayoutArtPart(gChallengeListLayout, &d, "pass_dot_art", 3);
        }
    }
    if (i < gTutorialChallenges.count) {
        DrawTextElementf(&te, "%s", gTutorialChallenges.data[i]->Title());
    } else {
        DrawTextElementf(&te, "%s", GetLocalizedString("Tutorial:EXIT_HEAD"));
    }
}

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
        DrawLayoutTextF(gChallengeListLayout, "list_title", "%s", e->node->GetString("friendly_name", GetEventDisplayName(e->id)));
        DrawTextElemDefault(gChallengeListLayout->Find("continue"));
        e1 = gChallengeListLayout->Find("elem1");
        e2 = gChallengeListLayout->Find("elem2");
        but = gChallengeListLayout->FindBox("sel_but");
        star = gChallengeListLayout->FindBox("pass_star");
        if (e1 && e2) {
            struct {
                int i;
                int off;
            } entry;
            for (entry.i = 1; entry.i <= gTutorialChallenges.count; entry.i++) {
                char name[0xA];
                TextElem* el;
                SafeSprintf(name, sizeof(name), "elem%d", entry.i);
                el = gChallengeListLayout->Find(name);
                if (el) {
                    DrawEntry(this, el, entry.i, e1, e2, but, star, entry.off);
                } else if (!gChallengeElemsWarned) {
                    gChallengeElemsWarned = 1;
                    DebugPrint("%s", "Challenge: ran out of elems, have someone check challist.txt");
                }
            }
        }
    }
    return 1;
}

}  // namespace

// Ideal-line walker (idealline.cpp).
struct V2;
extern "C" {
PathSet* GetRacingLines(void);
}
namespace {

struct LineNode {
    f32 x;   // offset 0x0
    f32 z;   // offset 0x4
    f32 dx;  // offset 0x8
    f32 dz;  // offset 0xC
    u8 pad10[0x14 - 0x10];
    LineNode* next;  // offset 0x14
};

struct LineHit {
    LineNode* node;  // offset 0x0
    f32 t;           // offset 0x4
    s32 max;         // offset 0x8
};


/* Helper name unproven */
static inline void ReadBound(ValueNode* n, int k, TVec2* w) {
    char key[0x10];
    SafeSprintf(key, sizeof(key), "bound%d", k);
    ValPoint p = n->GetPoint(key);
    w->x = p.x;
    w->y = p.y;
}

// Helper names unproven.
static inline V2C LerpV2(const V2& a, const V2& b, f32 t) {
    return V2C(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t));
}

// name unproven
static inline int QueryLongestSide(const TVec2* points) {
    TVec2 e; // Reused working vector spans the initial edge calculation and loop.
    f32 best;
    f32 dy;
    f32 dx;
    int k = 2;
    {
        TVec2 d;
        f32 firstY = points[2].y - points[0].y;
        f32 firstX = points[2].x - points[0].x;
        d.x = firstX;
        d.y = firstY;
        best = d.x * d.x + d.y * d.y;
    }
    for (int edge = 0; edge < 2; edge++) {
        dy = points[edge].y - points[edge + 1].y;
        dx = points[edge].x - points[edge + 1].x;
        e.x = dx;
        e.y = dy;
        f32 len = e.x * e.x + e.y * e.y;
        if (len > best) {
            best = len;
            k = edge;
        }
    }
    return k;
}

inline int ChallengeBase::Query(void* carp, int idx, int c) {
    speed[idx] = 0.0f;
    if (node) {
        char buf[0x10];
        ValueNode* place;
        SafeSprintf(buf, sizeof(buf), "place_%d", idx);
        place = node->FindChild(buf);
        if (place) {
            TVec2 pts[3];
            TVec2 pos;
            TVec2 dir;
            int k;
            int best;
            f32 spd;
            pos.x = 0.0f;
            pos.y = 0.0f;
            dir.x = 0.0f;
            dir.y = 0.0f;
            TVec2* w = pts;
            for (k = 0; k < 3; w++, k++) {
                ReadBound(place, k, w);
            }
            best = QueryLongestSide(pts);
            {
                f32 inv;
                int next = (best + 1) % 3;
                pos = LerpV2(pts[best], pts[next], 0.5f);
                dir.x = pts[(best + 2) % 3].x - pos.x;
                dir.y = pts[(best + 2) % 3].y - pos.y;
                inv = 1.0f / (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
                dir.x *= inv;
                dir.y *= inv;
            }
            if (place->GetBool("on_racingline", 1)) {
                LineFollower it;
                LineHit h;
                LineNode* n;
                f32 inv;
                it.SetLine((CenterLine*)GetRacingLines()->GetRacingLine(0));
                h.node = 0;
                h.max = 10000;
                h.t = 0.0f;
                it.Locate((V2*)&pos, 0, (ILPos*)&h, 0);
                n = h.node;
                pos.x = Lerp(n->x, n->next->x, h.t);
                pos.y = Lerp(n->z, n->next->z, h.t);
                dir.x = Lerp(n->dx, n->next->dx, h.t);
                dir.y = Lerp(n->dz, n->next->dz, h.t);
                inv = 1.0f / (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
                dir.x *= inv;
                dir.y *= inv;
            }
            PlaceCarOnGround((TCar*)carp, &pos, &dir);
            spd = Mph(place->GetFloat("speed", 0.0f));
            TCar* car = (TCar*)carp;
            car->vel.x = car->fwd.x * spd;
            car->vel.y = car->fwd.y * spd;
            car->vel.z = car->fwd.z * spd;
            speed[idx] = spd;
            return 1;
        }
    }
    return 0;
}

}  // namespace
