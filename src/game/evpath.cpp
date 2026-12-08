// Career event path screen (0x8027E908-0x8028777C): the career map ("EventPath:..."), unlock
// announcements ("unlocked_career", "CAREER_DIFFICULTY_%d_UNLOCKED", "CONGRATULATIONS"), the
// bracket/contest selection lists and the animation wait list ("add_anim_to_wait_for"). Written
// against raw field offsets; the large screen routines are still stubs. Names are guesses apart from
// the strings.
#include "game/common.h"
#include "game/mathutil.h"
#include "game/ptrint.h"
#include "game/gamedb.h"
#include "game/gamedb.h"
#include "game/menu.h"
#include "game/logomover.h"
// MWCC: retail evpath expands LogoMover's members inline. A PC build links popwarn's out-of-line definitions
// instead, so the vtable and the members have one definition.
#ifdef __MWERKS__
#include "game/logomover_inl.h"
#endif
#include <string.h>
#include "game/strcopy.h"

// The screen's image/font/sound set (shared UIObjects implementation, see uiobjs.cpp).
class UIObjects {
public:
    virtual ~UIObjects(void);
    virtual void AddImage(const char* name, const char* file, int frame);
    virtual void AddFont(const char* name, const char* file);
    virtual void AddSound(const char* name, const char* file, u8 loop);
    virtual void DrawImage(const char* name, f32 x, f32 y, int z, int frame);                // 0x18
    virtual void DrawImageFade(const char* name, f32 x, f32 y, f32 a, int z, int frame);     // 0x1C
    virtual void s20(void);
    virtual void s24(void);
    virtual const char* GetFile(const char* name);  // 0x28
    virtual int GetFrame(const char* name);         // 0x2C
    virtual void s30(void);
    virtual void s34(void);
    virtual void PlaySound(const char* name);  // 0x38
    virtual void StopSound(const char* name);  // 0x3C
};

// A list with an inline buffer; the base destructor clears the header.
#include "game/arraybase.h"

template <typename T, int N>
class FixedArray : public ArrayBase<T> {
public:
    FixedArray(void) {
        this->data = buf;
        this->cap = N;
        this->count = 0;
    }
    T buf[N];  // offset 0xC
};

const char* GetEventTypeName(u32 type);

extern "C" {
void fn_80236914(int, f32*, f32);
void SuppressKeySound(void);
void DebugPrint(const char* fmt, ...);
void ShowEventRecordsMenu(u8* p, s32 a);
f32 CalculateTimeDelta(void);
void UIHideGroup(int s);
void UIShowGroup(int s);
void LoadScreenAssets(void);
UIObjects* CreateUIObjects(void);
void fn_80286A34(u8* p);
void fn_80287238(u8* p);
}

void operator delete(void* p);


struct AnimName {
    char name[30];
};

ModuleTag lbl_8055F670;

// The "cup unlocked" flash shown in the unlock message box (menu item type 5).
class EventUnlockFx : public MenuState {
public:
    EventUnlockFx(void) { start = 0.0f; }
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);
    f32 start;  // offset 0x18
    u8 done;    // offset 0x1C
};

static UnkStatic123s lbl_804B2FF8;            // this unit's end-of-menu tag
u32 lbl_8055F678 = ARGB(0x7F, 0, 0, 0);
u8 lbl_8055F67C;
UIObjects* gEventPathObjects;
bool lbl_8055F684;
u8 lbl_8055F685;
PtrInt gSelectedCupBar;
PtrInt lbl_8055F68C;
PtrInt lbl_8055F690;
PtrInt lbl_8055F694;
u32 gSelectedEventBar;
s32 lbl_8055F69C;
u8 gAdvanceToNextCup;  // first showing of the cup screen: advance to the next cup
static EventUnlockFx gEventUnlockFx;            // unlock flash widget
static FixedArray<u32, 5> gCupBars;       // events of the current path
// Index of a cup bar in the current path's list (the bar is held as an s32 handle).
static inline int BarIndex(const PtrInt& bar) { return gCupBars.Find((u8*)bar); }
static char gEvPathCupHelp[100];                // the selected cup's help text
static FixedArray<u8*, 5> gEventBars;       // the event browser's events
static char sBrowseTitle[32];                 // gEventBars + 0x20
static char sBrowseDesc[32];                  // gEventBars + 0x40
static char sBrowseBest[20];                  // gEventBars + 0x60

// Career path interfaces (slots used here; see pathcareer.cpp).
class IContest {
public:
    virtual ~IContest(void) {}
    virtual const char* TrackName(void) const = 0;      // 0xC
    virtual const char* Name(void) const = 0;           // 0x10
    virtual const char* TypeName(void) const = 0;       // 0x14
    virtual const char* TypeDisplayName(void) const = 0;  // 0x18
    virtual const char* FriendlyName(void) const = 0;   // 0x1C
    virtual int EventId(void) = 0;                // 0x20
    virtual int Difficulty(void) = 0;             // 0x24
    virtual int Best(void) const = 0;                   // 0x28
    virtual int BestGrade(void) = 0;              // 0x2C
    virtual int GradeOf(int score) = 0;           // 0x30
    virtual int Threshold(int grade) = 0;         // 0x34
    virtual int Passing(void) = 0;                // 0x38
    virtual int PassScore(void) = 0;              // 0x3C
    virtual int Unlocked(void) = 0;               // 0x40
    virtual int Open(void) = 0;                   // 0x44
    virtual int Done(void) = 0;                   // 0x48
    virtual int MaxGrade(void) = 0;               // 0x4C
};

class IBracket {
public:
    virtual ~IBracket(void) {}
    virtual const char* Name(void) = 0;          // 0xC
    virtual const char* Id(void) = 0;            // 0x10
    virtual int Difficulty(void) = 0;            // 0x14
    virtual int Count(void) = 0;                 // 0x18
    virtual IContest* Get(int i) = 0;            // 0x1C
    virtual int Unlocked(void) = 0;              // 0x20
    virtual int Open(void) = 0;                  // 0x24
    virtual int AllDone(void) = 0;               // 0x28
    virtual int Gated(void) = 0;                 // 0x2C
    virtual const char* Text(void) = 0;          // 0x30
};

class EvPath {
public:
    virtual ~EvPath(void);
    virtual int Count(void);           // 0xC
    virtual IBracket* Get(int i);     // 0x10
};

namespace {

// A cup on the event path screen (vtable __vt__EvCupBar, 0xD0 bytes): eases into place, shows the
// cup's icon, its progress and a star per event. Every live marker is listed in gCupBars.
class EvCupBar : public LogoMover {
public:
    EvCupBar(void) : LogoMover(0.25f) {
        cup = 0;
        still = 0;
        style = 0;
        progress[0] = 0;
        gCupBars.AppendSlot() = (u32)this;
        title[0] = 0;
        frame = 0;
    }
    virtual ~EvCupBar(void) {
        if ((UPtrInt)gSelectedCupBar == (UPtrInt)this) {
            gSelectedCupBar = 0;
        }
        gCupBars.Remove(this);
    }
    virtual void Enter(void);
    virtual void Update(void);
    virtual void Draw(void);

    // Shows bracket c; `still` skips the ease-in.
    void SetCup(IBracket* c, u8 s) {
        cup = c;
        still = s;
        for (int i = 0; i < cup->Count(); i++) {
            fill[i] = cup->Get(i)->Unlocked() ? 1.0f : 0.0f;
        }
        perfect = cup->AllDone();
    }

    IBracket* Cup(void) const { return cup; }

    IBracket* cup;    // offset 0x60
    u8 still;          // offset 0x64: no ease-in
    f32 timer;         // offset 0x68
    s32 f6C;           // offset 0x6C
    s32 style;         // offset 0x70
    char progress[10]; // offset 0x74: "done/total"
    char title[50];    // offset 0x7E: icon file
    s32 frame;         // offset 0xB0: icon frame
    f32 fill[5];       // offset 0xB4: star fill per event
    u8 padC8[4];       // offset 0xC8
    u8 perfect;        // offset 0xCC
    u8 showStars;      // offset 0xCD
};

// An event of the bracket screen (vtable __vt__Q220@unnamed@evpath_cpp@10EvEventBar): eases into place and slides out while it is the
// current one; shows "best/pass" and the best grade and plays the passed / perfected / grade-up
// animations when they change. Every live bar is listed in gEventBars.
class EvEventBar : public LogoMover {
public:
    EvEventBar(void);
    virtual ~EvEventBar(void);
    void SetContest(IContest* c) {
        contest = c;
        Reset();
    }
    void Reset(void);
    virtual void Enter(void);
    virtual void Update(void);

    IContest* contest;  // offset 0x60
    f32 slide;           // offset 0x64: 0 in place, 1 slid out
    s32 baseX;           // offset 0x68
    char text[30];       // offset 0x6C: "best/pass"
    char grade[10];      // offset 0x8A: best grade's name
    s32 current;         // offset 0x94
    u8 passed;           // offset 0x98
    u8 perfected;        // offset 0x99
    s32 unlocked;        // offset 0x9C
};

}  // namespace

// (The cup screen reads a bracket's slot 0x2C, Gated, as its done state; Text 0x30 is the help text.)
// Menu slot of an event: the bonus slot (5) or its place in the registry.
static inline int EventSlot(u8* e) { return ((EvCupBar*)e)->still ? 5 : gCupBars.Find(e); }

// Makes event i current (none when out of range) and copies its caption.
static inline void SelectEvent(int i) {
    gEvPathCupHelp[0] = 0;
    if (i >= 0 && i < gCupBars.count) {
        u8* e = (u8*)gCupBars.data[i];
        gSelectedCupBar = (PtrInt)e;
        if (e && ((EvCupBar*)e)->Cup()) {
            SafeStrCopy(gEvPathCupHelp, ((EvCupBar*)e)->cup->Text(), 100);
        }
    } else {
        gSelectedCupBar = 0;
    }
}

extern "C" {

// Loads the screen's images, fonts and sounds.
void LoadScreenAssets(void) {
    gEventPathObjects = CreateUIObjects();
    gEventPathObjects->AddImage("meter_unlockable", "ep_ticker.art", 4);
    gEventPathObjects->AddImage("meter_minor", "ep_ticker.art", 3);
    gEventPathObjects->AddImage("meter_major", "ep_ticker.art", 1);
    gEventPathObjects->AddImage("meter_tick", "ep_ticker.art", 2);
    gEventPathObjects->AddImage("meter_finger", "ep_ticker.art", 4);
    gEventPathObjects->AddImage(GetEventTypeName(0x180201), "event_icons.art", 1);
    gEventPathObjects->AddImage(GetEventTypeName(0x180302), "event_icons.art", 2);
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

void FreeEvPathUIObjects(void) {
    delete gEventPathObjects;
    gEventPathObjects = 0;
}

UIObjects* GetUIObjects(void) { return gEventPathObjects; }

}  // extern "C"

extern char lbl_8055B860[8];

extern "C" {

// Shows the "event unlocked" message box.
void ShowEventUnlockedMessage(const char* title, const char* message) {
    MenuItem items[] = {
        MenuItem("#title", title),
        MenuItem("#message", message),
        MenuItem(lbl_8055B860, 6, 0, -2, 13),
        MenuItem(lbl_804B2FF8),
    };
    MenuDesc desc = {"ep_unlock.lyt", 0, 0, 0, 0};
    desc.items = items;
    UIDoMappedDialog(&desc, -999, -999, 1);
}

void fn_8027EE74(int x, f32* out, f32 t) {
    lbl_8055F684 = x == 2;
    fn_80236914(x, out, t);
}

int CheckCareerUnlockSound(void) {
    if (!lbl_8055F685 && lbl_8055F684) {
        lbl_8055F685 = 1;
        GetUIObjects()->PlaySound("unlocked_career");
    }
    return 0;
}

}  // extern "C"

extern char lbl_8055BAB8[4];  // ""
extern char lbl_8055BAC0[4];  // ""
extern "C" const char* GetLocalizedString(const char* key);
extern "C" int SafeSprintf(char* buf, int n, const char* fmt, ...);

extern "C" {

// Per-difficulty (excite, super, mirror) names and art.
static inline const char* NewModeLayout(int d) {
    const char* names[3] = {"newmode1.lyt", "newmode2.lyt", "newmode3.lyt"};
    return names[d];
}

static inline const char* EventTitle(int d) {
    const char* names[3] = {"EventPath:EXCITE_EVENT", "EventPath:SUPER_EVENT", "EventPath:MIRROR_EVENT"};
    return names[d];
}

static inline const char* CupTitle(int d) {
    const char* names[3] = {"EventPath:EXCITE_CUP", "EventPath:SUPER_CUP", "EventPath:MIRROR_CUP"};
    return names[d];
}

static inline const char* BarBottom(int d) {
    const char* names[3] = {"bar4_bot_e.art", "bar4_bot_s.art", "bar4_bot_m.art"};
    return names[d];
}

static inline const char* BarTop(int d) {
    const char* names[3] = {"bar4_top_e.art", "bar4_top_s.art", "bar4_top_m.art"};
    return names[d];
}

enum CareerLevel { CAREER_EXCITE, CAREER_SUPER, CAREER_MIRROR };  /* Names unproven */

// "Career difficulty N unlocked" box; the layout depends on the new difficulty.
void ShowCareerDifficultyUnlocked(int level) {
    char buf[100];
    SafeSprintf(buf, 100, "EventPath:CAREER_DIFFICULTY_%d_UNLOCKED", level);
    CareerLevel index = (CareerLevel)(level - 1);
    MenuItem items[] = {
        MenuItem(0, 5, &gEventUnlockFx, 0, 0),
        MenuItem("title", GetLocalizedString("EventPath:CONGRATULATIONS")),
        MenuItem("message", GetLocalizedString(buf)),
        MenuItem(lbl_8055B860, 6, 0, -2, 13),
        MenuItem(lbl_8055BAB8, 8, (const void*)fn_8027EE74, 2, 0),
        MenuItem(lbl_804B2FF8),
    };
    // Template name unproven. Install the dynamic layout and items after copying the defaults.
    static const MenuDesc defaults = {0, 0, (int (*)(int*))CheckCareerUnlockSound, 0, 0};
    MenuDesc desc = defaults;
    desc.layout = NewModeLayout(index);
    desc.items = items;
    lbl_8055F684 = 0;
    lbl_8055F685 = 0;
    UIDoMappedDialog(&desc, -999, -999, 1);
}


}  // extern "C"


class EvPath;
class IBracket;
struct EvResult;

extern "C" {

// "Career difficulty N unlocked" message box.
void ShowCareerDifficultyUnlockMessage(int difficulty) {
    char buf[100];
    SafeSprintf(buf, 100, "EventPath:CAREER_DIFFICULTY_%d_UNLOCK_INSTRUCTIONS", difficulty);
    MenuItem items[] = {
        MenuItem(0, 5, &gEventUnlockFx, 0, 0),
        MenuItem("title", GetLocalizedString("EventPath:CHALLENGE")),
        MenuItem("message", GetLocalizedString(buf)),
        MenuItem(lbl_8055B860, 6, 0, -2, 13),
        MenuItem(lbl_804B2FF8),
    };
    MenuDesc desc = {"unlock_crr_chal.lyt", 0, 0, 0, 0};
    desc.items = items;
    GetUIObjects()->PlaySound("passed_career");
    UIDoMappedDialog(&desc, -999, -999, 1);
}

s32 gEvPathTrackMapEvent = -1;  // the browsed event's id (trackmap), -1 for none

int MatchKeySequence(u16* keys);

// Key sequences on the path screens (left/right twice; left, left, right, right). Unused.
static inline int TapLeftRight(void) {
    u16 keys[5] = {0x125, 0x127, 0x125, 0x127, 0};
    return MatchKeySequence(keys);
}

static inline int TapLeftLeftRightRight(void) {
    u16 keys[5] = {0x125, 0x125, 0x127, 0x127, 0};
    return MatchKeySequence(keys);
}

void add_anim_to_wait_for(const char* name) {
    u8* l = (u8*)lbl_8055F69C;
    if (!l) {
        return;
    }
    ArrayBase<AnimName>* anims = (ArrayBase<AnimName>*)(l + 0x40);  // ScoreAccumulator::anims (class defined below)
    if (anims->Count() + 1 <= anims->cap) {
        SafeStrCopy(anims->data[anims->count++].name, name, 30);
        return;
    }
    DebugPrint("add_anim_to_wait_for: can't add, there are %d already!", anims->Count());
}

s32 GetActiveWidgetWindow(void);

// "Cup completed" box: congratulations and the next cup (or what this one unlocked), with the cup's
// marker easing in.
void ShowCupCompletionScreen(IBracket* cup, IBracket* next) {
    char msg[100];
    if (next) {
        SafeSprintf(msg, 100, "EventPath:%s_COMPLETED", cup->Id());
    } else if (cup && cup->AllDone()) {
        SafeSprintf(msg, 100, "EventPath:%s_COMPLETED_NONEXT_PERFECTED", cup->Id());
    } else {
        SafeSprintf(msg, 100, "EventPath:%s_COMPLETED_NONEXT_PASSED", cup->Id());
    }
    s32 shown = GetActiveWidgetWindow();
    if (shown) {
        UIHideGroup(0x1F);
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
    const char* file = GetUIObjects()->GetFile(unlock);
    int frame = GetUIObjects()->GetFrame(unlock);
    MenuItem items[] = {
        MenuItem(0, 5, &gEventUnlockFx, 0, 0),
        MenuItem("bg_image", file),
        MenuItem("bg_image", 2, &frame, 0, 0),
        MenuItem("path", 5, &bar, 0, 0),
        MenuItem("cup_name", bar.cup ? bar.cup->Name() : ""),
        MenuItem("cup_icon", bar.title),
        MenuItem("cup_icon", 2, &bar.frame, 0, 0),
        MenuItem("title", GetLocalizedString("EventPath:CONGRATULATIONS")),
        MenuItem("message", GetLocalizedString(msg)),
        MenuItem(lbl_8055B860, 6, 0, -2, 13),
        MenuItem(lbl_804B2FF8),
    };
    MenuDesc desc = {"ep_completecup.lyt", 0, 0, 0, 0};
    desc.items = items;
    gEventPathObjects->PlaySound("passed_cup");
    UIDoMappedDialog(&desc, -999, -999, 1);
    if (shown) {
        UIShowGroup(0x1F);
    }
}

int fn_8024739C(int* item);
int ConfirmCupSelection(void);
int ValidateEventSlotSelection(void);
int AdvanceToNextUnlockedEvent(void);
int FindNextUnlockedEvent(void);
int SelectNextCupOfSameState(void);
int SelectPrevCupOfSameState(void);
void PlaySlotUnlockAnimation(void);

// A path's cup screen: a marker per cup (at most five) with its name and progress, coloured and titled for
// the path's difficulty. Returns 1 with the picked cup in *sel, 0 when backed out.
/* Helper name unproven: the path difficulty arrives as an inline value. Its extra copy at instruction selection puts the
   >100-pcode statement cut (CodeGen.c newstatement) before bars[1].title like retail (FACTS STATEMENT-BLOCK-CUT-100). */
static inline int PathDifficultyValueOf(const int& v) { return v; }

int ShowCupSelectionScreen(s32* sel, EvPath* path) {
    int diff = PathDifficultyValueOf(path->Get(0)->Difficulty());
    EvCupBar bars[5];
    int count = path->Count();
    int n = count < 5 ? count : 5;
    for (int i = 0; i < n; i++) {
        bars[i].SetCup(path->Get(i), 0);
    }
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (const void*)PlaySlotUnlockAnimation, 0, 0),
        MenuItem("cup_help", gEvPathCupHelp),
        MenuItem("path_1", 5, &bars[0], 0, 0),
        MenuItem("cup_bar_1", 2, &bars[0].style, 0, 0),
        MenuItem("cup_name_1", bars[0].cup ? bars[0].cup->Name() : ""),
        MenuItem("cup_events_passed_1", bars[0].progress),
        MenuItem("path_2", 5, &bars[1], 0, 0),
        MenuItem("cup_bar_2", 2, &bars[1].style, 0, 0),
        MenuItem("cup_name_2", bars[1].cup ? bars[1].cup->Name() : ""),
        MenuItem("cup_events_passed_2", bars[1].progress),
        MenuItem("path_3", 5, &bars[2], 0, 0),
        MenuItem("cup_bar_3", 2, &bars[2].style, 0, 0),
        MenuItem("cup_name_3", bars[2].cup ? bars[2].cup->Name() : ""),
        MenuItem("cup_events_passed_3", bars[2].progress),
        MenuItem("path_4", 5, &bars[3], 0, 0),
        MenuItem("cup_bar_4", 2, &bars[3].style, 0, 0),
        MenuItem("cup_name_4", bars[3].cup ? bars[3].cup->Name() : ""),
        MenuItem("cup_events_passed_4", bars[3].progress),
        MenuItem("path_5", 5, &bars[4], 0, 0),
        MenuItem("cup_bar_5", 2, &bars[4].style, 0, 0),
        MenuItem("cup_name_5", bars[4].cup ? bars[4].cup->Name() : ""),
        MenuItem("cup_events_passed_5", bars[4].progress),
        MenuItem("#bar4_top_color", BarTop(diff)),
        MenuItem("#bar4_bot_color", BarBottom(diff)),
        MenuItem("#screen_title", GetLocalizedString(CupTitle(diff))),
        MenuItem(lbl_8055B860, 6, (const void*)SelectPrevCupOfSameState, 0, 0x125),
        MenuItem(lbl_8055B860, 6, (const void*)SelectNextCupOfSameState, 0, 0x127),
        MenuItem(lbl_8055B860, 6, (const void*)FindNextUnlockedEvent, 0, 0x128),
        MenuItem(lbl_8055B860, 6, (const void*)AdvanceToNextUnlockedEvent, 0, 0x126),
        MenuItem(lbl_8055B860, 6, (const void*)ValidateEventSlotSelection, -2, 13),
        MenuItem(lbl_8055B860, 6, (const void*)ConfirmCupSelection, -1, 0x1B),
        MenuItem(lbl_8055BAB8, 8, (const void*)fn_8027EE74, 2, 0),
        MenuItem(lbl_804B2FF8),
    };
    MenuDesc desc = {"ep_chcup.lyt", 0, (int (*)(int*))fn_8024739C, 0, 0};
    desc.items = items;
    if (gAdvanceToNextCup) {
        gAdvanceToNextCup = 0;
        SelectEvent(*sel);
        if (*sel < path->Count() - 1) {
            (*sel)++;
            lbl_8055F694 = (PtrInt)&bars[*sel];
        }
    } else {
        SelectEvent(*sel);
    }
    int picked = UIDoMappedDialog(&desc, -999, -999, 1) == -2;
    if (picked) {
        *sel = gCupBars.IndexOf(gSelectedCupBar);
    }
    gSelectedCupBar = 0;
    gCupBars.count = 0;
    lbl_8055F68C = 0;
    lbl_8055F690 = 0;
    gEvPathCupHelp[0] = 0;
    lbl_8055F694 = 0;
    return picked;
}

int ConfirmCupSelection(void) {
    if (gSelectedCupBar == 0) {
        SuppressKeySound();
        return 0;
    }
    return 1;
}

}  // extern "C"

int IsUnlockAll(void);

extern "C" {
void StartSpecialUiAnime(const char* name);
void PlayUISound(int s);

// Moves the cursor to the current event's slot; returns whether it is selectable.
int ValidateEventSlotSelection(void) {
    int i = gCupBars.Find((u8*)gSelectedCupBar);
    if (i >= 0) {
        int ok;
        u8* e = (u8*)gCupBars.data[i];
        ok = 0;
        if (((EvCupBar*)e)->Cup() && (IsUnlockAll() || ((EvCupBar*)e)->cup->Open())) {
            ok = 1;
        }
        if (ok) {
            int idx = EventSlot((u8*)gSelectedCupBar);
            char buf[0x1E];
            SafeSprintf(buf, 0x1E, "select_%d", idx + 1);
            StartSpecialUiAnime(buf);
            return 1;
        }
        SuppressKeySound();
        PlayUISound(1);
        return 0;
    }
    SuppressKeySound();
    return 0;
}

}  // extern "C"



extern "C" {

// When the current event is done, picks the first not-yet-done event as the next unlock.
int AdvanceToNextUnlockedEvent(void) {
    u8* cur = (u8*)gSelectedCupBar;
    if (cur && ((EvCupBar*)cur)->Cup() && ((EvCupBar*)cur)->cup->Gated()) {
        lbl_8055F690 = gSelectedCupBar;
        if (!lbl_8055F68C) {
            for (int i = 0; i < gCupBars.count; i++) {
                EvCupBar* e = (EvCupBar*)gCupBars.data[i];
                if (e->cup && !e->cup->Gated()) {
                    lbl_8055F68C = (PtrInt)e;
                    break;
                }
            }
        }
        if (lbl_8055F68C) {
            int i = BarIndex(lbl_8055F68C);
            gEvPathCupHelp[0] = 0;
            if (i >= 0 && i < gCupBars.count) {
                u8* e = (u8*)gCupBars.data[i];
                gSelectedCupBar = (PtrInt)e;
                if (e && ((EvCupBar*)e)->Cup()) {
                    SafeStrCopy(gEvPathCupHelp, ((EvCupBar*)e)->cup->Text(), 100);
                }
            } else {
                gSelectedCupBar = 0;
            }
        }
    }
    return 0;
}

}  // extern "C"


extern "C" {
void SuppressKeySound(void);

// While the current event is not done, picks the first done event as the one to show.
int FindNextUnlockedEvent(void) {
    u8* cur = (u8*)gSelectedCupBar;
    if (cur && ((EvCupBar*)cur)->Cup() && !((EvCupBar*)cur)->cup->Gated()) {
        lbl_8055F68C = gSelectedCupBar;
        if (!lbl_8055F690) {
            for (int i = 0; i < gCupBars.count; i++) {
                EvCupBar* e = (EvCupBar*)gCupBars.data[i];
                if (e->cup && e->cup->Gated()) {
                    lbl_8055F690 = (PtrInt)e;
                    break;
                }
            }
        }
        if (lbl_8055F690) {
            SelectEvent(BarIndex(lbl_8055F690));
        }
    }
    return 0;
}

// Next event in the same state (done/not done) as the current one.
int SelectNextCupOfSameState(void) {
    if (gSelectedCupBar) {
        int i = BarIndex(gSelectedCupBar);
        u8* cur = (u8*)gCupBars.data[i];
        if (((EvCupBar*)cur)->Cup()) {
            u32 done = ((EvCupBar*)cur)->cup->Gated();
            int k;
            for (k = i + 1; k < gCupBars.count; k++) {
                u8* e = (u8*)gCupBars.data[k];
                IBracket* c = ((EvCupBar*)e)->Cup();
                if (c && c->Gated() == done) {
                    break;
                }
            }
            if (k < gCupBars.count) {
                SelectEvent(k);
            }
        }
    } else {
        SuppressKeySound();
    }
    return 0;
}

// Previous event in the same state as the current one.
int SelectPrevCupOfSameState(void) {
    if (gSelectedCupBar) {
        int i = BarIndex(gSelectedCupBar);
        u8* cur = (u8*)gCupBars.data[i];
        if (((EvCupBar*)cur)->Cup()) {
            u32 done = ((EvCupBar*)cur)->cup->Gated();
            int k;
            for (k = i - 1; k >= 0; k--) {
                u8* e = (u8*)gCupBars.data[k];
                IBracket* c = ((EvCupBar*)e)->Cup();
                if (c && c->Gated() == done) {
                    break;
                }
            }
            if (k >= 0) {
                SelectEvent(k);
            }
        }
    } else {
        SuppressKeySound();
    }
    return 0;
}

int fn_802368EC(void);


// Plays the "back to slot" animation, then the unlock animation for the newly opened event.
void PlaySlotUnlockAnimation(void) {
    if (gCupBars.Find((u8*)gSelectedCupBar) >= 0 && fn_802368EC()) {
        char buf[0x1E];
        SafeSprintf(buf, 0x1E, "back_select_%d", EventSlot((u8*)gSelectedCupBar) + 1);
        StartSpecialUiAnime(buf);
    }
    u8* next = (u8*)lbl_8055F694;
    if (next) {
        gSelectedCupBar = 0;
        char buf[0x1E];
        SafeSprintf(buf, 0x1E, "unlock_%d", EventSlot(next) + 1);
        StartSpecialUiAnime(buf);
    }
}

}  // extern "C"

// What a finished event changed.
struct EvResult {
    u8 improved;    // offset 0x0
    s32 delta;      // offset 0x4
    s32 event;      // offset 0x8
    u8 newly[7];    // offset 0xC: [4] tier, [5] path done, [6] career done
};

#include "game/statistic.h"


int IdentGetCurrentSlot(void);

extern "C" void FormatTime(char* buf, s32 size, int fields, f32 secs);  // format a time

// Shows the details of event bar i. When select is true, it also makes that bar current.
// description and best time.
static inline void SelectBar(int i, bool select = true) {
    if (select) {
        if (i >= 0 && i < gEventBars.Count() && ((EvEventBar*)gEventBars.data[i])->contest) {
            gSelectedEventBar = (u32)gEventBars.data[i];
        } else {
            gSelectedEventBar = 0;
        }
    }
    u8* e;
    if (i >= 0 && i < gEventBars.Count() && ((EvEventBar*)(e = (u8*)gEventBars.data[i]))->contest) {
        if (e) {
            SafeStrCopy(sBrowseTitle, ((EvEventBar*)e)->contest->TrackName(), 32);
            SafeStrCopy(sBrowseDesc, ((EvEventBar*)e)->contest->FriendlyName(), 32);
            int difficulty = ((EvEventBar*)e)->contest->Difficulty();
            s32 event = ((EvEventBar*)e)->contest->EventId();
            RealStatistic best(IdentGetCurrentSlot(), 0x20507, event, difficulty);
            if (best.HasValue()) {
                FormatTime(sBrowseBest, 20, 3, best.GetValue());
            } else {
                SafeStrCopy(sBrowseBest, GetLocalizedString("EventPath:NO_BEST_TIME"), 20);
            }
            gEvPathTrackMapEvent = ((EvEventBar*)e)->contest->EventId();
        } else {
            sBrowseDesc[0] = 0;
            sBrowseTitle[0] = 0;
            gEvPathTrackMapEvent = -1;
        }
    } else {
        sBrowseDesc[0] = 0;
        sBrowseTitle[0] = 0;
        gEvPathTrackMapEvent = -1;
    }
}

// SelectBar written a second time with its locals declared first (name unproven): the results screen restores the
// previous selection with it. Retail evidence: its inlined copy in ScoreAccumulator::Update numbers the bar pointer
// above the difficulty/event results, which SelectBar's other three exact callers do not allow.
static inline void ReselectBar(int i) {
    if (i >= 0 && i < gEventBars.Count() && ((EvEventBar*)gEventBars.data[i])->contest) {
        gSelectedEventBar = (u32)gEventBars.data[i];
    } else {
        gSelectedEventBar = 0;
    }
    int difficulty;
    s32 event;
    u8* e;
    if (i >= 0 && i < gEventBars.Count() && ((EvEventBar*)(e = (u8*)gEventBars.data[i]))->contest) {
        if (e) {
            SafeStrCopy(sBrowseTitle, ((EvEventBar*)e)->contest->TrackName(), 32);
            SafeStrCopy(sBrowseDesc, ((EvEventBar*)e)->contest->FriendlyName(), 32);
            difficulty = ((EvEventBar*)e)->contest->Difficulty();
            event = ((EvEventBar*)e)->contest->EventId();
            RealStatistic best(IdentGetCurrentSlot(), 0x20507, event, difficulty);
            if (best.HasValue()) {
                FormatTime(sBrowseBest, 20, 3, best.GetValue());
            } else {
                SafeStrCopy(sBrowseBest, GetLocalizedString("EventPath:NO_BEST_TIME"), 20);
            }
            gEvPathTrackMapEvent = ((EvEventBar*)e)->contest->EventId();
        } else {
            sBrowseDesc[0] = 0;
            sBrowseTitle[0] = 0;
            gEvPathTrackMapEvent = -1;
        }
    } else {
        sBrowseDesc[0] = 0;
        sBrowseTitle[0] = 0;
        gEvPathTrackMapEvent = -1;
    }
}

extern "C" void FormatIntegerBuffer(char* buf, int n, int value);  // format a score
const char* GetGradeDisplayName(int grade);


// Copies s to d, at most n bytes in all, always terminating.

// Appends s to the string in d (n bytes in all), always terminating.
static inline void AppendName(const char* s, int n, char* d) {
    while (*d) {
        n--;
        d++;
    }
    if (n > 0) {
        SafeStrCopy(d, s, n);
    }
}

// The score being counted up (object at ScoreAccumulator + 0x20).
struct ScoreTally {
    s32 from;   // offset 0x0
    s32 to;     // offset 0x4
    f32 rate;   // offset 0x8: points per second
    u8 unlocks; // offset 0xC: announce unlocks passed on the way
    f32 acc;    // offset 0x10: counted so far

    ScoreTally(int from, int to) {
        this->from = from;
        this->to = to;
        unlocks = 0;
        rate = 30.0f;
    }
    ~ScoreTally(void) {}

    // The current value, at most the target.
    s32 Value(void) const {
        s32 m = to;
        s32 v = (s32)((f32)from + acc);
        return v < m ? v : m;
    }
};


namespace {

// The finished event's score while it counts up (vtable __vt__ScoreAccumulator; menu item type 5 through its
// MenuState part at +4). It stands in for the event on the bracket screen, reporting the counted value
// as the best; queued animations (add_anim_to_wait_for) are waited for before the follow-up boxes.
class ScoreAccumulator : public IContest, public MenuState {
public:
    ScoreAccumulator(void) {
        lbl_8055F69C = (s32)this;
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
    virtual ~ScoreAccumulator(void) {
        lbl_8055F69C = 0;
        delete tally;
    }

    virtual const char* TrackName(void) const { return inner->TrackName(); }
    virtual const char* Name(void) const { return inner->Name(); }
    virtual const char* TypeName(void) const { return inner->TypeName(); }
    virtual const char* TypeDisplayName(void) const { return inner->TypeDisplayName(); }
    virtual const char* FriendlyName(void) const { return inner->FriendlyName(); }
    virtual int EventId(void) { return inner->EventId(); }
    virtual int Difficulty(void) { return inner->Difficulty(); }
    virtual int Best(void) const;
    virtual int BestGrade(void) { return GradeOf(Best()); }
    virtual int GradeOf(int score) { return inner->GradeOf(score); }
    virtual int Threshold(int grade) { return inner->Threshold(grade); }
    virtual int Passing(void) { return inner->Passing(); }
    virtual int PassScore(void) { return inner->PassScore(); }
    virtual int Unlocked(void) {
        int a = PassScore();
        return a <= Best();
    }
    virtual int Open(void) { return inner->Open(); }
    virtual int Done(void) {
        int a = MaxGrade();
        return a <= Best();
    }
    virtual int MaxGrade(void) { return inner->MaxGrade(); }
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);

    IContest* inner;          // offset 0x1C
    ScoreTally* tally;         // offset 0x20
    s32 sel;                   // offset 0x24
    u8 perfect;                // offset 0x28
    u8 counted;                // offset 0x29
    u8 shown;                  // offset 0x2A
    u8 showCup;                // offset 0x2B: then the cup-completed box
    IBracket* cup;            // offset 0x2C
    IBracket* nextCup;        // offset 0x30
    u8 showUnlock;             // offset 0x34: then the difficulty-unlocked box
    s32 unlockLevel;           // offset 0x38
    u8 quit;                   // offset 0x3C: then leave the screen
    FixedArray<AnimName, 10> anims;  // offset 0x40
    f32 wait;                  // offset 0x178
    s32 next;                  // offset 0x17C: event to select afterwards
};

// The bar's caption without animations: "best/pass", whether it is passed, its best grade.
inline void EvEventBar::Reset(void) {
    if (contest) {
        FormatIntegerBuffer(text, 30, contest->Best());
        AppendName("/", 30, text);
        char pass[20];
        FormatIntegerBuffer(pass, 20, contest->PassScore());
        AppendName(pass + 1, 30, text);
        if (contest->Unlocked()) {
            unlocked = 1;
        } else {
            unlocked = 0;
        }
        int g = contest->BestGrade();
        if (g >= 0 && g < 5) {
            SafeStrCopy(grade, GetGradeDisplayName(g), 10);
        }
        current = (u8*)this == (u8*)gSelectedEventBar;
    } else {
        text[0] = 0;
        grade[0] = 0;
        current = 0;
        passed = 0;
        perfected = 0;
    }
}

inline EvEventBar::EvEventBar(void) : LogoMover(0.2f, 1) {
    contest = 0;
    gEventBars.AppendSlot() = (u8*)this;
    Reset();
}

inline EvEventBar::~EvEventBar(void) {
    if ((u32)gSelectedEventBar == (u32)this) {
        gSelectedEventBar = 0;
    }
    gEventBars.Remove(this);
}

// The bracket as the event screen shows it (vtable __vt__Q220@unnamed@evpath_cpp@11BracketView): event `index` is replaced by the score
// accumulator while it counts.
class BracketView : public IBracket {
public:
    BracketView(void) : br(0) {}

    virtual const char* Name(void) { return br->Name(); }
    virtual const char* Id(void) { return br->Id(); }
    virtual int Difficulty(void) { return br->Difficulty(); }
    virtual int Count(void) { return br->Count(); }
    virtual IContest* Get(int i) {
        IContest* r = stand;
        if (r && i == index) {
            return r;
        }
        return br->Get(i);
    }
    virtual int Unlocked(void) {
        for (int i = 0; i < Count(); i++) {
            if (!Get(i)->Unlocked()) {
                return 0;
            }
        }
        return 1;
    }
    virtual int Open(void) { return br->Open(); }
    virtual int AllDone(void) {
        for (int i = 0; i < Count(); i++) {
            if (!Get(i)->Done()) {
                return 0;
            }
        }
        return 1;
    }
    virtual int Gated(void) { return br->Gated(); }
    virtual const char* Text(void) { return br->Text(); }

    IBracket* br;     // offset 0x4
    IContest* stand;  // offset 0x8
    s32 index;         // offset 0xC
};

}  // namespace

// A set of named textures, one of which is drawn at a time (gart.cpp).
#include "game/dynotex.h"

extern "C" int GetDifficultyBool(const char* key, int level, int event);


void* operator new(unsigned long n, const char* tag);

extern "C" {
int ConfirmEventBar(void);
int ConfirmEventSelection(void);
int CheckContestEvent(void);
int SelectNextEventBar(void);
int SelectPreviousUnlockedEvent(void);

// The bracket's event screen: a bar per event (at most five) with best/pass and grade, the bracket's cup
// marker, the selected event's title, best time and map; after a result the improved event's score counts
// up first. Returns 1 when an event was picked (its index in *event).
// The improved event counts up from its old best (helper name unproven).
static inline void StartTally(ScoreAccumulator& acc, IContest* c, int delta) {
    if (delta > 0) {
        int best = c->Best();
        ScoreTally* t = new ("ScoreAccumulator") ScoreTally(best - delta, best);
        acc.tally = t;
        t->acc = 0.0f;
    }
}
int ProcessEventPath(s32* event, IBracket* br, const EvResult* res, EvPath* path) {
    int diff = br->Difficulty();
    ScoreAccumulator acc;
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
    int n = count < 5 ? count : 5;
    DynoTex maps(n, GetDifficultyBool("mirror_mode", br->Difficulty(), -1));
    int start = -1;
    int cur = *event;
    if (res->improved) {
        int done;
        if (br->Unlocked()) {
            done = br->Get(cur)->Done();
        } else {
            done = br->Get(cur)->Unlocked();
        }
        if (done && cur < n - 1) {
            cur++;
        }
    }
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
        MenuItem(0, 5, (MenuState*)&acc, 0, 0),
        MenuItem("path_1", 5, &cup, 0, 0),
        MenuItem("cup_name_1", cup.cup ? cup.cup->Name() : ""),
        MenuItem("cup_events_passed_1", cup.progress),
        MenuItem("cup_icon", cup.title),
        MenuItem("cup_icon", 2, &cup.frame, 0, 0),
        MenuItem("#course_name", sBrowseDesc),
        MenuItem("#best_time", sBrowseBest),
        MenuItem("#trackmap", 0x12, &maps, 0, 0),
        MenuItem("#trackmap", 2, &gEvPathTrackMapEvent, 0, 0),
        MenuItem("event_1", 5, &bars[0], 0, 0),
        MenuItem("event_bar_1", 2, &bars[0].current, 0, 0),
        MenuItem("event_name_1", bars[0].contest ? bars[0].contest->TrackName() : ""),
        MenuItem("event_points_1", bars[0].text),
        MenuItem("event_grade_1", bars[0].grade),
        MenuItem("event_grade_1", 2, &bars[0].unlocked, 0, 0),
        MenuItem("event_2", 5, &bars[1], 0, 0),
        MenuItem("event_bar_2", 2, &bars[1].current, 0, 0),
        MenuItem("event_name_2", bars[1].contest ? bars[1].contest->TrackName() : ""),
        MenuItem("event_points_2", bars[1].text),
        MenuItem("event_grade_2", bars[1].grade),
        MenuItem("event_grade_2", 2, &bars[1].unlocked, 0, 0),
        MenuItem("event_3", 5, &bars[2], 0, 0),
        MenuItem("event_bar_3", 2, &bars[2].current, 0, 0),
        MenuItem("event_name_3", bars[2].contest ? bars[2].contest->TrackName() : ""),
        MenuItem("event_points_3", bars[2].text),
        MenuItem("event_grade_3", bars[2].grade),
        MenuItem("event_grade_3", 2, &bars[2].unlocked, 0, 0),
        MenuItem("event_4", 5, &bars[3], 0, 0),
        MenuItem("event_bar_4", 2, &bars[3].current, 0, 0),
        MenuItem("event_name_4", bars[3].contest ? bars[3].contest->TrackName() : ""),
        MenuItem("event_points_4", bars[3].text),
        MenuItem("event_grade_4", bars[3].grade),
        MenuItem("event_grade_4", 2, &bars[3].unlocked, 0, 0),
        MenuItem("event_5", 5, &bars[4], 0, 0),
        MenuItem("event_bar_5", 2, &bars[4].current, 0, 0),
        MenuItem("event_name_5", bars[4].contest ? bars[4].contest->TrackName() : ""),
        MenuItem("event_points_5", bars[4].text),
        MenuItem("event_grade_5", bars[4].grade),
        MenuItem("event_grade_5", 2, &bars[4].unlocked, 0, 0),
        MenuItem("#bar4_top_color", BarTop(diff)),
        MenuItem("#bar4_bot_color", BarBottom(diff)),
        MenuItem("#screen_title", GetLocalizedString(EventTitle(diff))),
        MenuItem(lbl_8055B860, 6, (const void*)SelectPreviousUnlockedEvent, 0, 0x126),
        MenuItem(lbl_8055B860, 6, (const void*)SelectNextEventBar, 0, 0x128),
        MenuItem(lbl_8055B860, 6, (const void*)CheckContestEvent, -2, 13),
        MenuItem(lbl_8055B860, 6, (const void*)ConfirmEventSelection, -1, 0x1B),
        MenuItem(lbl_8055B860, 6, (const void*)ConfirmEventBar, 0, 0x121),
        MenuItem(lbl_8055BAB8, 8, (const void*)fn_8027EE74, 2, 0),
        MenuItem(lbl_804B2FF8),
    };
    const char* layout = "ep_chevent.lyt";
    MenuDesc desc = {layout, items, (int (*)(int*))fn_8024739C, 0, 0};
    if (res->improved) {
        SelectBar(*event, false);
    } else {
        SelectBar(cur);
    }
    int picked = UIDoMappedDialog(&desc, -999, -999, 1) == -2;
    *event = gEventBars.IndexOf(gSelectedEventBar);
    gSelectedEventBar = 0;
    gEventBars.count = 0;
    sBrowseTitle[0] = 0;
    sBrowseDesc[0] = 0;
    sBrowseBest[0] = 0;
    gEvPathTrackMapEvent = -1;
    return picked;
}

int ConfirmEventBar(void) {
    if (lbl_8055F684 && gSelectedEventBar) {
        s32 a = ((EvEventBar*)gSelectedEventBar)->contest->Difficulty();
        ShowEventRecordsMenu((u8*)((EvEventBar*)gSelectedEventBar)->contest->EventId(), a);
    } else {
        SuppressKeySound();
    }
    return 0;
}

int ConfirmEventSelection(void) {
    if (gEventBars.Find((u8*)gSelectedEventBar) >= 0) {
        return 1;
    }
    SuppressKeySound();
    return 0;
}

int CheckContestEvent(void) {
    int i = gEventBars.Find((u8*)gSelectedEventBar);
    if (i >= 0 && ((EvEventBar*)gEventBars.data[i])->contest) {
        return 1;
    }
    SuppressKeySound();
    return 0;
}

}  // extern "C"


extern "C" {

// Selects the next event that has an unlock condition and shows its title, description and best time.
int SelectNextEventBar(void) {
    int cur = gEventBars.Find((u8*)gSelectedEventBar);
    if (cur >= 0) {
        s32 i = cur;
        do {
            if (++i >= gEventBars.Count()) {
                i = 0;
            }
        } while (!((EvEventBar*)gEventBars.At(i))->contest && i != cur);
        SelectBar(i);
    } else {
        SuppressKeySound();
    }
    return 0;
}

// Selects the previous event that has an unlock condition and shows its title, description and best time.
int SelectPreviousUnlockedEvent(void) {
    int cur = gEventBars.Find((u8*)gSelectedEventBar);
    if (cur >= 0) {
        s32 i = cur;
        do {
            if (--i < 0) {
                i += gEventBars.Count();
            }
        } while (!((EvEventBar*)gEventBars.At(i))->contest && i != cur);
        SelectBar(i);
    } else {
        SuppressKeySound();
    }
    return 0;
}

void fn_802840F4(u8* p) { LoadScreenAssets(); }

void fn_802840F8(void) { FreeEvPathUIObjects(); }

}  // extern "C"


#include "game/vehlist.h"

// Extra vehicles an event offers on top of the unlockables.
class ExtraVehicles {
public:
    virtual ~ExtraVehicles(void);  // 0x08 (the VehicleList (lbl_80344384): slot 0 fn_802522A8 is its destructor)
    virtual void v0C(void);
    virtual void v10(void);
    virtual int Count(void);            // 0x14
    virtual const char* Name(int i);    // 0x18
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual const char* Reason(int i);  // 0x28
};



const char* GetCareerCompletedChassis(void);
const char* ShowCareerCompletedReason(void);

extern "C" {
VehicleList* CreateChassisList(int n);
void ShowCredits(int lastTier, int finalTier, int a);
int ShowCupSelectionScreen(s32* bracket, EvPath* path);
int ProcessEventPath(s32* event, IBracket* br, const EvResult* res, EvPath* path);
void ShowUnlockedCarsBetweenPoints(int lo, int hi, ExtraVehicles* extra, u32 arg);

// The career event browser: starts on the selected event (or the first one not yet unlocked), then lets the
// player pick brackets and events; plays the tier/path/career rewards the last result earned. Returns 1 with the
// chosen event in *sel, 0 when backed out.
int BrowseCareerEvent(s32* sel, EvPath* path, const EvResult* res) {
    lbl_8055F67C = 0;
    EvResult r = *res;
    int fresh = *sel == -1;
    s32 b = -1;
    s32 e = -1;
    if (fresh) {
        for (int i = 0; i < path->Count(); i++) {
            IBracket* br = path->Get(i);
            if (!br->Unlocked()) {
                b = i;
                for (int j = 0; j < br->Count(); j++) {
                    if (!br->Get(j)->Unlocked()) {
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
            IBracket* br = path->Get(i);
            for (int j = 0; j < br->Count(); j++) {
                if (*sel == br->Get(j)->EventId()) {
                    b = i;
                    e = j;
                }
            }
        }
    }
    int ok = 0;
    s32 prev = b;
    for (int skip = !fresh; skip || ShowCupSelectionScreen(&b, path); skip = 0) {
        IBracket* br = path->Get(b);
        if (b != prev) {
            e = 0;
        }
        prev = b;
        int go = ProcessEventPath(&e, br, &r, path);
        if (r.newly[5]) {
            ShowCareerDifficultyUnlocked(br->Difficulty() + 1);
        }
        if (r.newly[6]) {
            VehicleList* list = CreateChassisList(1);
            list->Add(GetCareerCompletedChassis(), 1, 0);
            list->SetReason(0, ShowCareerCompletedReason());
            ShowUnlockedCarsBetweenPoints(0, 0, (ExtraVehicles*)list, 0);
            delete list;
        }
        if ((r.newly[4] && br->Difficulty() == 1) || (r.newly[5] && br->Difficulty() == 2)) {
            int last = !r.newly[6];
            ShowCredits(last, br->Difficulty() == 2, 1);
        }
        if (r.newly[5]) {
            return 0;
        }
        if (r.newly[4] && br->Difficulty() < 2) {
            ShowCareerDifficultyUnlockMessage(br->Difficulty() + 1);
        }
        memset(&r, 0, sizeof(r));
        if (go) {
            *sel = br->Get(e)->EventId();
            ok = 1;
            break;
        }
    }
    return ok;
}

}  // extern "C"

extern "C" {
int strcasecmp(const char* a, const char* b);
VehicleList* CreateChassisList(int n);
void DisplayCarUnlockScreen(VehicleList* list, u32 arg);

// Shows the cars unlocked between two point totals (plus the event's extra vehicles).
void ShowUnlockedCarsBetweenPoints(int lo, int hi, ExtraVehicles* extra, u32 arg) {
    VehicleList* list = CreateChassisList(GetUnlockableCount() + (extra ? extra->Count() : 0));
    if (extra) {
        for (int i = 0; i < extra->Count(); i++) {
            list->Add(extra->Name(i), 1, 0);
            list->SetReason(list->Count() - 1, extra->Reason(i));
        }
    }
    for (int i = 0; i < GetUnlockableCount(); i++) {
        Unlockable* u = GetUnlockable(i);
        if (!strcasecmp(u->type, "CAR") && lo < u->points && hi >= u->points) {
            list->Add(u->name, 1, 0);
        }
    }
    if (list->Count() > 0) {
        DisplayCarUnlockScreen(list, arg);
    }
    delete list;
}

int GetSpecialUiAnimeState(const char* name);

// Event screen setup: progress text ("%d/%d" of the cup's parts) and the event's title.
}  // extern "C"

inline void EvCupBar::Enter(void) {
    if (!still) {
        m.active = 1;
        m.idx = fn_80221EA8((u8*)this);
    }
    if (cup) {
        m.vis = 0;
        m.jumpOn = 1;
        s32 y;
        s32 x = this->x;
        y = this->y;
        m.jumpX = x;
        m.jumpY = y;
        f6C = x;
        timer = 0.0f;
        if (cup) {
            if (cup->AllDone() && !perfect) {
                StartSpecialUiAnime("cup_perfected");
                add_anim_to_wait_for("cup_perfected");
            }
            int show = 0;
            style = (u8*)this == (u8*)gSelectedCupBar ? 6 : 7;
            if (cup->Open()) {
                if (!cup->AllDone() || GetSpecialUiAnimeState("cup_perfected")) {
                    show = 1;
                }
            }
            showStars = show;
            if (show) {
                int i;
                int done;
                int n = cup->Count();
                done = 0;
                for (i = 0; i < n; i++) {
                    if (cup->Get(i)->Unlocked()) {
                        done++;
                    }
                }
                SafeSprintf((char*)(u8*)&progress, 10, "%d/%d", done, n);
            } else {
                progress[0] = 0;
            }
        }
        const char* title = GetUIObjects()->GetFile(cup->Id());
        if (title) {
            SafeStrCopy((char*)(u8*)&this->title, title, 50);
        }
        frame = GetUIObjects()->GetFrame(cup->Id());
    } else {
        m.vis = 1;
    }
}

extern "C" {

void fn_80236958(const char* name);

static inline f32 Clamp01F(f32 v) {
    f32 t = 1.0f < v ? 1.0f : v;
    return t > 0.0f ? t : 0.0f;
}

// Menu slot of a cup marker: the bonus slot (5) or its place in the registry.
static inline int CupSlot(EvCupBar* b) { return b->still ? 5 : gCupBars.Find(b); }

// Can the event be picked: it has a bracket that is open (or everything is unlocked).
static inline int Selectable(EvCupBar* e) { return e->Cup() && (IsUnlockAll() || e->cup->Open()); }

// Refreshes the cup's caption: the "perfected" animation once, its style (6 when current), its "done/total"
// progress when it is open, and its icon.
static inline void RefreshCup(EvCupBar* b) {
    if (b->cup) {
        if (b->cup->AllDone() && !b->perfect) {
            StartSpecialUiAnime("cup_perfected");
            add_anim_to_wait_for("cup_perfected");
        }
        b->style = (u8*)b == (u8*)gSelectedCupBar ? 6 : 7;
        int show = b->cup->Open() && (!b->cup->AllDone() || GetSpecialUiAnimeState("cup_perfected"));
        b->showStars = show;
        if (show) {
            int n = b->cup->Count();
            int done = 0;
            for (int i = 0; i < n; i++) {
                if (b->cup->Get(i)->Unlocked()) {
                    done++;
                }
            }
            SafeSprintf(b->progress, 10, "%d/%d", done, n);
        } else {
            b->progress[0] = 0;
        }
    }
    const char* title = GetUIObjects()->GetFile(b->cup->Id());
    if (title) {
        SafeStrCopy(b->title, title, 50);
    }
    b->frame = GetUIObjects()->GetFrame(b->cup->Id());
}

// The cup marker's frame: motion (unless still), caption, its menu items' visibility, the stars easing
// toward done/not done, the highlight fade, and the end of its unlock animation.
}  // extern "C"

inline void EvCupBar::Update(void) {
    if (!still) {
        LogoMover::Update();
    }
    if (cup) {
        RefreshCup(this);
        if (cup->Open()) {
            UIShowGroup(CupSlot(this) + 11);
        } else {
            UIHideGroup(CupSlot(this) + 11);
        }
        if (perfect) {
            UIShowGroup(CupSlot(this) + 21);
        } else {
            UIHideGroup(CupSlot(this) + 21);
        }
        perfect = cup->AllDone();
        f32 step = GetUIFrameTime() / 0.5f;
        for (int i = 0; i < cup->Count(); i++) {
            f32* f = &fill[i];
            *f = Clamp01F(*f + (cup->Get(i)->Unlocked() ? step : -step));
        }
        f32 fade = GetUIFrameTime() / 0.1f;
        if ((u8*)this == (u8*)gSelectedCupBar) {
            f32 t = timer + fade;
            timer = 1.0f < t ? 1.0f : t;
        } else {
            f32 t = timer - fade;
            timer = 0.0f > t ? 0.0f : t;
        }
        if ((u8*)this == (u8*)lbl_8055F694) {
            char buf[30];
            SafeSprintf(buf, 30, "unlock_%d", CupSlot(this) + 1);
            if (GetSpecialUiAnimeState(buf) == 2) {
                fn_80236958(buf);
                lbl_8055F694 = 0;
                SelectEvent(gCupBars.Find(this));
            }
        }
    } else {
        UIHideGroup(CupSlot(this) + 11);
        UIHideGroup(CupSlot(this) + 21);
        UIHideGroup(CupSlot(this) + 1);
    }
    if (CupSlot(this) == 0) {
        EvCupBar* cur = (EvCupBar*)gSelectedCupBar;
        if (cur && Selectable(cur)) {
            UIShowGroup(0x1F);
        } else {
            UIHideGroup(0x1F);
        }
    }
}


extern f32 __float_epsilon[];  // FLT_EPSILON
extern "C" double cos(double x);
extern "C" double sin(double x);

extern "C" {
void CalculateScreenPosition(f32* x, f32* y, s32 lx, s32 ly);

// The fill level of each of an event icon's stars.
// Draws the event's stars on an arc under its icon: full, empty, or empty with the fill fading in.
}  // extern "C"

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
        if (cup->Get(i)->Unlocked()) {
            if (!((f32)__fabs(fill[i] - 1.0f) <= __float_epsilon[0])) {
                GetUIObjects()->DrawImage("star_small_empty", x, y, 20, -1);
                GetUIObjects()->DrawImageFade("star_small_full", x, y, 2.0f - fill[i], 20, -1);
            } else {
                GetUIObjects()->DrawImage("star_small_full", x, y, 20, -1);
            }
        } else {
            GetUIObjects()->DrawImage("star_small_empty", x, y, 20, -1);
        }
    }
}

extern "C" {


// Plays the bar's animation `<anim><slot>` and waits for it.
static inline void PlayBarAnim(EvEventBar* b, const char* anim) {
    char buf[100];
    SafeSprintf(buf, 100, "%s%d", anim, gEventBars.Find(b) + 1);
    StartSpecialUiAnime(buf);
    add_anim_to_wait_for(buf);
}

// Refreshes the bar: "best/pass", the passed / perfected / grade-up animations, the grade.
static inline void RefreshEvent(EvEventBar* b) {
    if (b->contest) {
        FormatIntegerBuffer(b->text, 30, b->contest->Best());
        AppendName("/", 30, b->text);
        char pass[20];
        FormatIntegerBuffer(pass, 20, b->contest->PassScore());
        AppendName(pass + 1, 30, b->text);
        if (!b->passed && b->contest->Unlocked()) {
            GetUIObjects()->PlaySound("scoreup_passevent");
            PlayBarAnim(b, "event_passed_");
        }
        if (!b->perfected && b->contest->Done()) {
            GetUIObjects()->PlaySound("scoreup_perfectevent");
            PlayBarAnim(b, "event_perfected_");
        }
        if (b->contest->Unlocked()) {
            b->unlocked = 1;
        } else {
            b->unlocked = 0;
        }
        int grade = b->contest->BestGrade();
        if (grade >= 0 && grade < 5) {
            const char* name = GetGradeDisplayName(grade);
            if (strcasecmp(name, b->grade) != 0) {
                if (grade == 0) {
                    GetUIObjects()->PlaySound("scoreup_AAA");
                    PlayBarAnim(b, "gradeup_S_");
                } else {
                    GetUIObjects()->PlaySound("scoreup_gradeup");
                    PlayBarAnim(b, "gradeup_");
                }
            }
            SafeStrCopy(b->grade, name, 10);
        }
        b->current = (u8*)b == (u8*)gSelectedEventBar;
    } else {
        b->text[0] = 0;
        b->grade[0] = 0;
        b->current = 0;
        b->passed = 0;
        b->perfected = 0;
    }
}

// Event bar setup: jumps into place and takes the event's passed/perfected state as already seen.
}  // extern "C"

inline void EvEventBar::Enter(void) {
    m.active = 1;
    m.idx = fn_80221EA8((u8*)this);
    if (contest) {
        m.vis = 0;
        m.jumpOn = 1;
        s32 y;
        s32 x = this->x;
        y = this->y;
        m.jumpX = x;
        m.jumpY = y;
        baseX = x;
        slide = 0.0f;
        passed = contest->Unlocked();
        perfected = contest->Done();
        RefreshEvent(this);
    } else {
        m.vis = 1;
    }
}

extern "C" {

// Event bar frame: motion, refresh, slides out while current (its menu items follow), state markers.
}  // extern "C"

inline void EvEventBar::Update(void) {
    LogoMover::Update();
    if (contest) {
        RefreshEvent(this);
        int was = (int)(-27.0f * slide);
        f32 d = GetUIFrameTime() / 0.1f;
        slide = Clamp01F(slide + ((u8*)this == (u8*)gSelectedEventBar ? d : -d));
        int dx = (int)(-27.0f * slide);
        s32 y = this->y;
        s32 baseX = this->baseX;
        m.jumpX = baseX + dx;
        m.jumpY = y;
        m.jumpOn = 1;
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
        passed = contest->Unlocked();
        perfected = contest->Done();
    } else {
        UIHideGroup(gEventBars.Find(this) + 11);
        UIHideGroup(gEventBars.Find(this) + 21);
    }
}


inline int ScoreAccumulator::Best(void) const {
    ScoreTally* o = tally;
    if (o) {
        s32 v = (s32)((f32)o->from + o->acc);
        s32 m = o->to;
        return v < m ? v : m;
    }
    return inner->Best();
}


inline int ScoreAccumulator::Key(int key) {
    switch (key) {
    case 0xD: {
        ScoreTally* o = tally;
        if (o && !counted) {
            o->acc = (f32)(o->to - o->from);
            return 1;
        }
        break;
    }
    }
    return 0;
}

extern "C" {


// While any of the queued animations still plays (or for a moment after), waits.
static inline int AnimsBusy(ScoreAccumulator* a) {
    for (int i = 0; i < a->anims.count; i++) {
        if (GetSpecialUiAnimeState(a->anims.data[i].name)) {
            a->wait = 1.0f;
            return 1;
        }
    }
    f32 t = a->wait - GetUIFrameTime();
    a->wait = 0.0f > t ? 0.0f : t;
    return a->wait > __float_epsilon[0];
}

void SetWidgetWindowResult(int a);
void ShowEventUnlockedMessage(const char* title, const char* msg);

// Score tally frame: counts up (stopping the tally sound at the target), waits for the queued animations,
// then selects the event and shows what the result opened (cup done, difficulty unlocked, career done);
// unlockables whose points the count passes pop up as it goes.
}  // extern "C"

// Pops up every unlockable the count passed (name unproven).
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
                ShowEventUnlockedMessage(title, msg);
            }
        }
    }
}

// Once the animations are done, selects the event and shows what the result opened (name unproven).
static inline void ShowResultsWhenIdle(ScoreAccumulator* a) {
    if (!a->shown && !AnimsBusy(a)) {
        UIShowGroup(0x1F);
        if (a->next >= 0) {
            SelectBar(a->next);
        } else {
            ReselectBar(a->sel);
        }
        a->shown = 1;
        if (a->showCup) {
            ShowCupCompletionScreen(a->cup, a->nextCup);
        }
        if (a->showUnlock) {
            ShowCareerDifficultyUnlockMessage(a->unlockLevel);
        }
        if (a->quit) {
            SetWidgetWindowResult(-1);
        }
    }
}

inline void ScoreAccumulator::Update(void) {
    ScoreTally* t = tally;
    if (!t) {
        return;
    }
    if (!counted) {
        s32 v = t->Value();
        if (v == t->to) {
            counted = 1;
            GetUIObjects()->StopSound("scoreup_tally");
        }
    } else {
        ShowResultsWhenIdle(this);
    }
    if (lbl_8055F684) {
        f32 dt = GetUIFrameTime();
        t = tally;
        s32 lo = t->Value();
        if (lo < t->to) {
            t->acc += t->rate * dt;
            ShowPassedUnlocks(t, lo);
        }
    }
}


inline void ScoreAccumulator::Enter(void) {
    ScoreTally* o = tally;
    if (o) {
        o->acc = 0.0f;
        counted = 0;
        shown = 0;
        perfect = Unlocked();
        GetUIObjects()->PlaySound("scoreup_tally");
        UIHideGroup(0x1F);
        wait = 1.0f;
    } else {
        counted = 1;
        shown = 0;
        wait = 0.0f;
    }
}


inline void EventUnlockFx::Enter(void) {
    start = CalculateTimeDelta();
    done = 0;
    UIHideGroup(0x1D);
}

inline void EventUnlockFx::Update(void) {
    f32 t = CalculateTimeDelta();
    if (t < start || t - start > 1.5f) {
        done = 1;
    }
    if (done) {
        UIShowGroup(0x1D);
    }
}

inline int EventUnlockFx::Key(int key) { return done == 0; }

extern "C" {


}  // extern "C"
