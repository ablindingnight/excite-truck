// Achievements viewer (0x80259148-0x8025C028): the trophy cabinet ("trophy", "cnt1".."cnt3",
// "MenuDoAchievementsViewer: bad return value %d ...") with its camera orbit and trophy spin helpers.
// Written against raw field offsets; the large routines and the initialiser are still stubs. Names
// are guesses apart from the strings.
#include "game/common.h"
#include "macros.h"
#include "game/menustate.h"
#include "game/buildquery.h"
#include "game/menu.h"
#include <string.h>
#include "game/vec3_init.h"
#include "game/vpos.h"
#include "game/math_types.h"
#include "game/mat3_inl.h"

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

// Interface of UIObjectsImpl (uiobjs.cpp).
class UIObjects {
public:
    virtual ~UIObjects(void);
    virtual void AddImage(const char* name, const char* file, int frame);
    virtual void AddFont(const char* name, const char* file);
    virtual void AddSound(const char* name, const char* file, u8 loop);
    virtual void s18(void);
    virtual void s1C(void);
    virtual void s20(void);
    virtual void s24(void);
    virtual void s28(void);
    virtual void s2C(void);
    virtual void s30(void);
    virtual void s34(void);
    virtual void PlaySound(const char* name);               // 0x38
    virtual void StopSound(const char* name);               // 0x3C
    virtual void SetSoundVolume(const char* name, f32 v);   // 0x40
};

class VA {
public:
    virtual void v08(void);
    virtual void v0C(u8* q);
};

extern "C" {
void fn_80236914(int, f32*, f32);
void mrModelUnload(s32 h);
void gxForgetTexture(u8* p);
void UIShowGroup(int s);
void UIHideGroup(int s);
f32 PSVECDotProduct(const f32* a, const f32* b);
double sqrt(double x);
double sin(double x);
}

const char* AchievementsGetLevelModel(int cat, int level);

extern "C" int SafeSprintf(char* buf, int n, const char* fmt, ...);

#include "game/strcopy.h"

struct Words9 {
    u32 w[9];
};

extern UIObjects* gAchievementViewObjects;
extern "C" UIObjects* CreateUIObjects(void);
extern bool lbl_8055F3A0;
extern f32 lbl_8055F3A4;

extern "C" {

void LoadAchievementSounds(void) {
    gAchievementViewObjects = CreateUIObjects();
    gAchievementViewObjects->AddSound("achieve_enter", "a_achieve.sfx", 0);
    gAchievementViewObjects->AddSound("achieve_trophy", "a_trophy1.sfx", 0);
    gAchievementViewObjects->AddSound("achieve_tally", "a_tally.sfx", 1);
}

void DeleteAchievementView(void) {
    delete gAchievementViewObjects;
    gAchievementViewObjects = 0;
}

u32 fn_8025921C(void) { return 0; }

}  // extern "C"

// Achievement categories in viewer order.
struct AchCategoryRef {
    s32 category;
    const char* name;
};
AchCategoryRef gAchievementCategories[7] = {
    {1, "ach_1st.art"}, {2, "ach_aaa.art"}, {3, "ach_air.art"}, {4, "ach_trun.art"},
    {5, "ach_drft.art"}, {7, "ach_hits.art"}, {6, "ach_ring.art"},
};

void* operator new(unsigned long n, const char* tag);
extern const char lbl_8055BAB8[4];  // ""
extern const char lbl_8055B860[8];  // ""
s32 AchievementsGetLevelThreshold(int category, int level);
extern "C" {
u8* LoadTextureByName(const char* name, int a);
int SafeSprintf(char* buf, int n, const char* fmt, ...);
}

// Trophy size per level.
struct TrophySizes {
    f32 s[5];
};

extern const TrophySizes lbl_802FA628 = {0.75f, 0.8f, 0.85f, 0.95f, 1.0f};
extern const MenuDesc gTrophyPopupMenu = {"ep_trophy.lyt", 0, 0, 0, 0};

// Item type 0x13 draws one of these. The all-pure interface's vtable (0x28 zero bytes) and IMenuState's (0x60) are what
// follow the vtables below in .data, the same pattern as IMenuState/MenuState. Class names here are reconstructed.
class IMenuCustomView {
public:
    virtual ~IMenuCustomView(void) = 0;
    virtual void Load(const char* name) = 0;  // 0x0C
    virtual void Reset(void) = 0;             // 0x10
    virtual void Update(int x, int y, int w, int h, f32 dt) = 0;  // 0x14, menucustomview.h signature
    virtual void Unk18(void) = 0;
    virtual void Draw(void) = 0;              // 0x1C
    virtual int Unk20(void) = 0;
    virtual void Unk24(void) = 0;
};

inline IMenuCustomView::~IMenuCustomView(void) {}

// Defaults in widgets.cpp (Unk18, Unk20); the vtable with the pure slots left open is at 0x8033FBC0.
class MenuCustomView : public IMenuCustomView {
public:
    MenuCustomView(void) {}
    virtual ~MenuCustomView(void) {}
    virtual void Reset(void);
    virtual void Unk18(void);
    virtual int Unk20(void);
    virtual void Unk24(void);
};

struct AchQuery {
    s32 category;  // offset 0x0
    s32 value;     // offset 0x4
    s32 best;      // offset 0x8
};

void AchievementsQuery(AchQuery* q);
int AchievementsGetLevel(int category, s32 value);
int AchievementsGetLevelCount(int category);
extern "C" void FormatIntWithPrefix(char* buf, s32 size, s32 value);
extern f32 __float_epsilon[];  // FLT_EPSILON
extern "C" int strcasecmp(const char* a, const char* b);
extern "C" void StartSpecialUiAnime(const char* name);
extern "C" void fn_80236958(const char* name);
extern "C" f32 GetUIFrameTime(void);
extern "C" void SetWidgetWindowResult(int);
extern u8 lbl_8055F67C;     // demo: show every category one step ahead
extern f32 lbl_8055F398;     // trophy spin angle
extern f32 lbl_80498EAC[3];  // smoothed view direction

// Fixed-capacity name buffer (original class name unknown).
// CopyFrom is a bounded copy that always terminates.
template<int N> struct NameBuffer {
    char text[N];
    operator char*() { return text; }
    operator const char*() const { return text; }
    void CopyFrom(const char* s) {
        char* d = text;
        int n = N;
        while ((*d++ = *s++) != 0) {
            if (--n <= 0) { d[-1] = 0; break; }
        }
    }
};
typedef char AchievementNameSize20[(sizeof(NameBuffer<20>) == 20) ? 1 : -1];
typedef char AchievementNameSize50[(sizeof(NameBuffer<50>) == 50) ? 1 : -1];

// The class order and the order of the methods inside each class are the target's: vtables flush in reverse class order,
// then the methods from Reset on come out as deferred inlines in declaration order, with their strings after the vtables.
namespace {

// The trophy model shown in the achievement viewer.
class AchievementTrophyModel : public MenuCustomView {
public:
    AchievementTrophyModel(void) {
        handle = -1;
        rot[0] = 1.0f;
        rot[1] = 0.0f;
        rot[2] = 0.0f;
        rot[3] = 0.0f;
        rot[4] = 1.0f;
        rot[5] = 0.0f;
        rot[6] = 0.0f;
        rot[7] = 0.0f;
        rot[8] = 1.0f;
        model[0] = 0;
        level[0] = 0;
        env = LoadTextureByName("tr_env.tex", 0);
        shown = 0;
        levelNum = 5;
    }
    virtual ~AchievementTrophyModel(void) {
        if (handle != -1) {
            mrModelUnload(handle);
            handle = -1;
        }
        gxForgetTexture(env);
    }
    virtual void Reset(void);
    virtual void Unk24(void);
    virtual void Load(const char* name);
    virtual void Update(int x, int y, int w, int h, f32 dt);
    virtual void Draw(void);
    void Turn(f32 dt);  // Helper name unproven: Update's inlined body
    void Place(void);   // Helper name unproven: the first half of Draw

    char model[50];    // offset 0x4
    char level[20];    // offset 0x36
    bool shown;        // offset 0x4A
    s32 levelNum;      // offset 0x4C
    s32 handle;        // offset 0x50
    f32 xform[12];     // offset 0x54
    f32 rot[9];        // offset 0x84
    u8* env;           // offset 0xA8
};

// Shows one trophy: its model name and its level caption.
static inline void SetTrophy(AchievementTrophyModel* m, s32 cat, s32 level) {
    m->levelNum = level;
    const char* name = AchievementsGetLevelModel(cat, level);
    if (name) {
        SafeStrCopy(m->model, name, 50);
    } else {
        m->model[0] = 0;
    }
    if (level > 0) {
        SafeSprintf(m->level, 0x14, "Level %d", level);
    } else {
        m->level[0] = 0;
    }
}

/* Helper name unproven */
class AchView;
struct TrophyRow {
    explicit TrophyRow(const AchView* row);

    s32 category;
    s32 level;
};

// The trophy's menu widget: the viewer, the level and its caption.
class TrophyController : public MenuState {
public:
    TrophyController(AchievementTrophyModel* v, s32 cat, s32 lvl) {
        view = v;
        category = cat;
        level = lvl;
        text[0] = 0;
        shownLevel = lvl;
    }
    TrophyController(AchievementTrophyModel* v, const TrophyRow& row) {
        view = v;
        category = row.category;
        level = row.level;
        text[0] = 0;
        shownLevel = row.level;
    }
    virtual ~TrophyController(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);

    AchievementTrophyModel* view;  // offset 0x18
    s32 level;         // offset 0x1C
    char text[0x50];   // offset 0x20
    s32 category;      // offset 0x70
    s32 shownLevel;    // offset 0x74
};

// One achievement category shown in the viewer.
class AchView : public MenuState {
public:
    AchView(int idx, int cat, f32 rate) {
        index = idx;
        q.category = cat;
        tallyRate = rate;
        tally = 0.0f;
        AchievementsQuery(&q);
        if (lbl_8055F67C) {
            q.best = q.value + 50;
        }
        int bestLevel = AchievementsGetLevel(q.category, q.best);
        int currentLevel = AchievementsGetLevel(q.category, q.value);
        levelUp = currentLevel != bestLevel;
        Refresh();
    }
    virtual ~AchView(void) {}
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Update(void);
    virtual int Key(int key);

    void Refresh(void) {
        shown = (f32)q.value;
        ShowValue();
    }

    // The level-up marker flashes for a moment after the trophy is awarded.
    bool Flashing(void) { return tally < 1.5f && levelUp; }

    // Shows the tallied value, the next level's threshold and the trophy model.
    void ShowValue(void) {
        s32 v;
        int show;
        v = (s32)(shown + __float_epsilon[0]);
        FormatIntWithPrefix(valueText, 0x14, v);
        show = 1;
        if (counting && (started || !levelUp)) {
            show = 0;
        }
        level = AchievementsGetLevel(q.category, v);
        s32 next = AchievementsGetLevelThreshold(q.category, level + 1);
        if (next >= 0) {
            FormatIntWithPrefix(nextText, 0x14, next);
        } else {
            nextText.CopyFrom("");
        }
        const char* model = AchievementsGetLevelModel(q.category, level);
        if (model && show) {
            modelName.CopyFrom(model);
        } else {
            modelName.CopyFrom("");
        }
    }

    AchQuery q;          // offset 0x18
    s32 index;           // offset 0x24
    f32 shown;           // offset 0x28
    char valueText[20];  // offset 0x2C
    NameBuffer<20> nextText;   // offset 0x40
    f32 tallyRate;       // offset 0x54
    bool started;        // offset 0x58
    u8 closing;          // offset 0x59
    u8 pad5A[0x2];
    s32 result;          // offset 0x5C
    NameBuffer<50> modelName;  // offset 0x60
    NameBuffer<50> previousModelName;
    u8 counting;         // offset 0xC4
    u8 levelUp;          // offset 0xC5
    u8 padC6[0x2];
    s32 level;           // offset 0xC8
    f32 tally;           // offset 0xCC
};

inline TrophyRow::TrophyRow(const AchView* row) : category(row->q.category), level(row->level) {}

// The two-sided trophy's menu widget: a view and the row it shows.
class TrophyFace : public MenuState {
public:
    TrophyFace(AchievementTrophyModel* v, AchView* row) {
        view = v;
        owner = row;
        category = row->q.category;
        level = row->level;
    }
    virtual ~TrophyFace(void) {}
    virtual void Enter(void);
    virtual void Update(void);

    AchievementTrophyModel* view;  // offset 0x18
    AchView* owner;    // offset 0x1C
    s32 category;      // offset 0x20
    s32 level;         // offset 0x24
};

}  // namespace

extern UnkStatic123s lbl_80498E98;
const char* AchievementsGetCategoryName(int cat);


extern "C" {
void fn_802368E0(void);
void fn_80216CA8(void);
void fn_80259740(int x, f32* out, f32 v);

// The trophy viewer for one achievement row: its model, level and the five level thresholds.
int DrawAchievementTrophyView(u8* p) {
    AchView* av = (AchView*)p;
    AchievementTrophyModel view;
    TrophyController* ctl;
    if (fn_8025921C()) {
        ctl = new ("trophycontroller") TrophyController(&view, av->q.category, 5);
    } else {
        ctl = new ("trophycontroller") TrophyController(&view, TrophyRow((AchView*)p));
    }
    s32 level = av->level;
    s32 cat = av->q.category;
    view.levelNum = level;
    const char* model = AchievementsGetLevelModel(cat, level);
    if (model) {
        SafeStrCopy(view.model, model, 50);
    } else {
        view.model[0] = 0;
    }
    if (level > 0) {
        SafeSprintf(view.level, 20, "Level %d", level);
    } else {
        view.level[0] = 0;
    }
    view.shown = 1;
    char counts[32][5];
    for (int i = 1; i <= 5; i++) {
        SafeSprintf(counts[i - 1], 0x20, "%d", AchievementsGetLevelThreshold(av->q.category, i));
    }
    MenuItem items[] = {
        MenuItem(lbl_8055BAB8, 8, (const void*)fn_80259740, 2, 0),
        MenuItem(0, 5, ctl, 0, 0),
        MenuItem("trophy", 0x13, &view, 0, 0),
        MenuItem("trophy", ctl->text),
        MenuItem("achievement_title", AchievementsGetCategoryName(av->q.category)),
        MenuItem("achievement_icon", gAchievementCategories[av->index].name),
        MenuItem("cnt1", counts[0]),
        MenuItem("cnt2", counts[1]),
        MenuItem("cnt3", counts[2]),
        MenuItem("cnt4", counts[3]),
        MenuItem("cnt5", counts[4]),
        MenuItem(lbl_8055B860, 6, 0, -1, 27),
        MenuItem(lbl_80498E98),
    };
    MenuDesc desc = gTrophyPopupMenu;
    desc.items = items;
    fn_802368E0();
    fn_80216CA8();
    int r = UIDoMappedDialog(&desc, -999, -999, 1);
    delete ctl;
    return r;
}

void fn_80259740(int x, f32* out, f32 v) {
    fn_80236914(x, out, v);
    lbl_8055F3A4 = v;
    lbl_8055F3A0 = x == 2;
}

}  // extern "C"

// Shows the row's current trophy model and level on a view.
/* Helper name unproven */
static inline void TrophyViewShow(AchievementTrophyModel* v, AchView* row) {
    s32 lvl = row->level;
    s32 cat = row->q.category;
    v->levelNum = lvl;
    const char* model = AchievementsGetLevelModel(cat, lvl);
    if (model) {
        SafeStrCopy(v->model, model, 50);
    } else {
        v->model[0] = 0;
    }
    if (lvl > 0) {
        SafeSprintf(v->level, 20, "Level %d", lvl);
    } else {
        v->level[0] = 0;
    }
}

struct AchQuery3 {
    s32 category;  // offset 0x0
    s32 value;     // offset 0x4
    s32 best;      // offset 0x8
};
int AchievementsGetLevel(int category, s32 value);

extern "C" {
void fn_80236910(const char* name);
const char* GetLocalizedString(const char* key);

// The achievement viewer for one row (with the level-up "new" effect while tallying): the trophy front and
// back, the progress towards the next level and every category's level bar.
int RenderAchievementViewer(u8* p) {
    AchView* av = (AchView*)p;
    s32 cat;
    lbl_8055F3A0 = 0;
    AchievementTrophyModel front;
    front.shown = false;
    AchievementTrophyModel back;
    back.shown = !av->counting;
    TrophyFace frontFace(&front, (AchView*)p);
    TrophyFace backFace(&back, (AchView*)p);
    TrophyViewShow(&front, (AchView*)p);
    TrophyViewShow(&back, (AchView*)p);
    char toNext[0x20];
    SafeSprintf(toNext, 0x20, "%d %s", av->q.best - av->q.value, GetLocalizedString("Achievements:UP") + 1);
    s32 iconColor[7];
    s32 barColor[7];
    s32 levels[7];
    s32* vals[7];
    // Form unproven: the level is written through one walker and its address is taken from a second.
    s32* out;
    s32* lp;
    u32 i;
    out = levels;
    lp = levels;
    for (i = 0; i < 7; i++, out++, lp++) {
        s32 category = gAchievementCategories[i].category;
        cat = category;
        if (cat == av->q.category) {
            iconColor[i] = 9;
            barColor[i] = 8;
            vals[i] = (s32*)&av->level;
        } else {
            iconColor[i] = 10;
            barColor[i] = 11;
            AchQuery q;
            q.category = cat;
            AchievementsQuery(&q);
            *out = AchievementsGetLevel(cat, av->q.category > cat ? q.best : q.value);
            vals[i] = lp;
        }
    }
    if (av->counting && av->levelUp) {
        fn_80236910("a_ep_achieve_new.val");
    }
    MenuItem items[] = {
        MenuItem(lbl_8055BAB8, 8, (const void*)fn_80259740, 2, 0),
        MenuItem("achievement_custom", 5, p, 0, 0),
        MenuItem(0, 5, &frontFace, 0, 0),
        MenuItem(0, 5, &backFace, 0, 0),
        MenuItem("trophy", 0x13, &front, 0, 0),
        MenuItem("trophy", (const char*)&frontFace.owner->modelName, NoCaption()),
        MenuItem("back_trophy", 0x13, &back, 0, 0),
        MenuItem("back_trophy", (const char*)&backFace.owner->modelName, NoCaption()),
        MenuItem("achievement_icon", gAchievementCategories[av->index].name, NoCaption()),
        MenuItem("achievement_title", AchievementsGetCategoryName(av->q.category), NoCaption()),
        MenuItem("achievement_value", (const char*)&av->valueText, NoCaption()),
        MenuItem("next_level_value", (const char*)&av->nextText, NoCaption()),
        MenuItem("increment_amt", toNext, NoCaption()),
        MenuItem("back_1", 0x14, &barColor[0], 0, 0),
        MenuItem("icon_1", 0x14, &iconColor[0], 0, 0),
        MenuItem("bars_1", 2, vals[0], 0, 0),
        MenuItem("icon_1", gAchievementCategories[0].name, NoCaption()),
        MenuItem("title_1", AchievementsGetCategoryName(gAchievementCategories[0].category), NoCaption()),
        MenuItem("back_2", 0x14, &barColor[1], 0, 0),
        MenuItem("icon_2", 0x14, &iconColor[1], 0, 0),
        MenuItem("bars_2", 2, vals[1], 0, 0),
        MenuItem("icon_2", gAchievementCategories[1].name, NoCaption()),
        MenuItem("title_2", AchievementsGetCategoryName(gAchievementCategories[1].category), NoCaption()),
        MenuItem("back_3", 0x14, &barColor[2], 0, 0),
        MenuItem("icon_3", 0x14, &iconColor[2], 0, 0),
        MenuItem("bars_3", 2, vals[2], 0, 0),
        MenuItem("icon_3", gAchievementCategories[2].name, NoCaption()),
        MenuItem("title_3", AchievementsGetCategoryName(gAchievementCategories[2].category), NoCaption()),
        MenuItem("back_4", 0x14, &barColor[3], 0, 0),
        MenuItem("icon_4", 0x14, &iconColor[3], 0, 0),
        MenuItem("bars_4", 2, vals[3], 0, 0),
        MenuItem("icon_4", gAchievementCategories[3].name, NoCaption()),
        MenuItem("title_4", AchievementsGetCategoryName(gAchievementCategories[3].category), NoCaption()),
        MenuItem("back_5", 0x14, &barColor[4], 0, 0),
        MenuItem("icon_5", 0x14, &iconColor[4], 0, 0),
        MenuItem("bars_5", 2, vals[4], 0, 0),
        MenuItem("icon_5", gAchievementCategories[4].name, NoCaption()),
        MenuItem("title_5", AchievementsGetCategoryName(gAchievementCategories[4].category), NoCaption()),
        MenuItem("back_6", 0x14, &barColor[5], 0, 0),
        MenuItem("icon_6", 0x14, &iconColor[5], 0, 0),
        MenuItem("bars_6", 2, vals[5], 0, 0),
        MenuItem("icon_6", gAchievementCategories[5].name, NoCaption()),
        MenuItem("title_6", AchievementsGetCategoryName(gAchievementCategories[5].category), NoCaption()),
        MenuItem("back_7", 0x14, &barColor[6], 0, 0),
        MenuItem("icon_7", 0x14, &iconColor[6], 0, 0),
        MenuItem("bars_7", 2, vals[6], 0, 0),
        MenuItem("icon_7", gAchievementCategories[6].name, NoCaption()),
        MenuItem("title_7", AchievementsGetCategoryName(gAchievementCategories[6].category), NoCaption()),
        MenuItem(lbl_80498E98),
    };
    MenuDesc desc = {av->counting ? "ep_achieve.lyt" : "ach_viewer.lyt", items, 0, 0, 0};
    fn_802368E0();
    if (av->counting) {
        fn_80216CA8();
    }
    int r = UIDoMappedDialog(&desc, -999, -999, 1);
    int wait = 1;
    while (wait) {
        switch (r) {
        case -2: {
            int busy = av->tally < 1.5f && av->levelUp;
            if (!busy) {
                wait = 0;
            }
            break;
        }
        default:
            wait = 0;
            break;
        }
    }
    return r;
}

}  // extern "C"

extern "C" {
void LoadAchievementSounds(void);
void DeleteAchievementView(void);
int RenderAchievementViewer(u8* p);
int DrawAchievementTrophyView(u8* p);
void GamePanic(const char* fmt, ...);

// Tally run: every category that changed since the last visit counts up in turn.
void TallyRunAchievements(void) {
    LoadAchievementSounds();
    lbl_80498EAC[0] = 0.0f;
    lbl_80498EAC[1] = -1.0f;
    lbl_80498EAC[2] = 0.0f;
    lbl_8055F398 = 0.31415927f;
    int i = 0;
    /* PROVISIONAL (game/buildquery.h, FACTS 2026-11-17 02:20 and 13:40): retail scheduled the statements up to
       `i = 0` apart from the loop setup, which puts its `li r26,0` ahead of the table address. Exact with the
       query, 6 rows without it. What the original tested here is unknown. */
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        for (; i < 7; i++) {
            AchView v(i, gAchievementCategories[i].category, gAchievementCategories[i].category == 0 ? 500.0f : 12.0f);
            v.counting = 1;
            if (v.q.best != v.q.value) {
                gAchievementViewObjects->PlaySound("achieve_enter");
                RenderAchievementViewer((u8*)&v);
            }
        }
    }
    DeleteAchievementView();
}

// Browse run: left/right page through the categories until the player backs out.
void MenuDoAchievementsViewer(void) {
    LoadAchievementSounds();
    lbl_80498EAC[0] = 0.0f;
    lbl_80498EAC[1] = -1.0f;
    lbl_80498EAC[2] = 0.0f;
    lbl_8055F398 = 0.31415927f;
    int i = 0;
    int run = 1;
    while (run) {
        AchView v(i, gAchievementCategories[i].category, 0.0f);
        v.counting = 0;
        int r = RenderAchievementViewer((u8*)&v);
        switch (r) {
        case 1:
            i = (i + 6) % 7;
            break;
        case 2:
            i = (i + 1) % 7;
            break;
        case 3:
            while (DrawAchievementTrophyView((u8*)&v) != -1) {
            }
            break;
        case -1:
            run = 0;
            break;
        default:
            GamePanic("MenuDoAchievementsViewer: bad return value %d from do_accumulate_single_achievement", r);
            break;
        }
    }
    DeleteAchievementView();
}

}  // extern "C"

#define IDENTITY(r)  \
    (r)[0] = 1.0f;   \
    (r)[1] = 0.0f;   \
    (r)[2] = 0.0f;   \
    (r)[3] = 0.0f;   \
    (r)[4] = 1.0f;   \
    (r)[5] = 0.0f;   \
    (r)[6] = 0.0f;   \
    (r)[7] = 0.0f;   \
    (r)[8] = 1.0f

inline void AchievementTrophyModel::Reset(void) {
    IDENTITY(rot);
    Load(model);
}

inline void AchievementTrophyModel::Unk24(void) {
    IDENTITY(rot);
    model[0] = 0;
    level[0] = 0;
}

// Appends s to d (n bytes in all), always terminating.
static inline void CatName(const char* s, int n, char* d) {
    while (*d) {
        n--;
        d++;
    }
    if (n > 0) {
        SafeStrCopy(d, s, n);
    }
}


extern "C" {
char* strrchr(const char* s, int c);
int ResourceExists(const char* name);
s32 mrModelLoad(const char* name, int a, int b);
}

// Loads the trophy model "*uiaction.res/<name>.mo0" (replacing the old one) and resets its rotation.
inline void AchievementTrophyModel::Load(const char* name) {
    if (handle != -1) {
        mrModelUnload(handle);
        handle = -1;
    }
    if (*name && strlen(name)) {
        char buf[64];
        SafeStrCopy(buf, "*uiaction.res/", 64);
        CatName(name, 64, buf);
        if (strrchr(buf, '.')) {
            char* dot = strrchr(buf, '.');
            *dot = 0;
        }
        CatName(".mo0", 64, buf);
        if (ResourceExists(buf)) {
            handle = mrModelLoad(buf, 0, 0);
        }
    }
    IDENTITY(rot);
}

// Pad state as read by ReadJoyStatus (partial).
struct ViewPad {
    f32 x;            // offset 0x0
    f32 y;            // offset 0x4
    u8 pad8[0x38];
    u32 hold;         // offset 0x40
    u8 pad44[0xC];
    u32 flags;        // offset 0x50, 0x20: pointer direction valid
    f32 dir[3];       // offset 0x54
    u8 pad60[0x4];
};


f32 Max(f32 a, f32 b);
f32 Remap(f32 lo, f32 hi, f32 a, f32 b, f32 x);

extern f32 lbl_8055F398;     // trophy spin angle
extern f32 lbl_80498EAC[3];  // smoothed view direction

extern "C" {
int ReadJoyStatus(ViewPad* pad, int chan);
void CopyVec3(f32* dst, const f32* src);
f32 SquareFloat(f32 x);
void SetVec3Xyz(f32* v, f32 x, f32 y, f32 z);
void NormalizeVec3(f32* v);
f32 GetAbsoluteValue(f32 x);
void CalculateVectorCrossProduct(f32* out, const f32* a, const f32* b);
Mat3* GetCameraMatrix(void);
inline void LerpVec3(f32* out, const f32* a, const f32* b, f32 t);
inline f32 fn_8025AD88(const f32* a, const f32* b);
inline void fn_8025AD8C(u8* self, f32* out, const f32* a, const f32* b, f32 t);
inline f32 fn_8025ADF4(f32 x);

}  // extern "C"

static inline f32 LerpF(f32 a, f32 b, f32 t) { return a + t * (b - a); }

// The visibility test stays in the virtual; the work is one inline body (Turn). Turn calls Mat3Mul twice, and
// Mat3Mul alone is over MWCC's nested-inline budget (FACTS 2026-11-17 fable-rules2), so every helper Turn uses
// stays a call and the weak copies follow Update in reverse first-use order. No pragma is involved.
inline void AchievementTrophyModel::Update(int x, int y, int w, int h, f32 dt) {
    if (handle == -1 || !shown) {
        return;
    }
    Turn(dt);
}

// Turns the trophy: the +/- buttons spin it, the stick or pointer tilts it, then the frame at p + 0x84
// (right, up, forward) is rebuilt around the tilted up vector. Every vector is declared where it is constructed: an
// inlined body's stack slots ascend in declaration order, which is retail's layout (v 8, side 20, ... r 80, spin 92).
inline void AchievementTrophyModel::Turn(f32 dt) {
    ViewPad pad;
    if (ReadJoyStatus(&pad, 0)) {
        f32 plus = (pad.hold & 2) ? 1.0f : 0.0f;
        f32 minus = (pad.hold & 8) ? -1.0f : 0.0f;
        lbl_8055F398 += dt * (3.1415927f * (minus + plus));
        Vec3Storage v;
        if (pad.flags & 0x20) {
            CopyVec3(&v.x, pad.dir);
        } else {
            SetVec3Xyz(&v.x, pad.x, -fn_8025ADF4(Max(0.0f, 1.0f - SquareFloat(pad.x) + SquareFloat(pad.y))), pad.y);
        }
        fn_8025AD8C((u8*)rot, lbl_80498EAC, lbl_80498EAC, &v.x, dt);
        SetVec3Xyz(&rot[3], lbl_80498EAC[0], -lbl_80498EAC[1], lbl_80498EAC[2]);
        NormalizeVec3(&rot[3]);
    }
    VPos side(1.0f, 0.0f, 0.0f);
    VPos fwd(0.0f, 0.0f, 1.0f);
    f32 tilt = GetAbsoluteValue(fn_8025AD88(&side.x, &rot[3]));
    GetAbsoluteValue(fn_8025AD88(&rot[3], &fwd.x));
    if (tilt > 0.707f) {
        Vec3Storage a;
        Vec3Storage b;
        Vec3Storage c;
        f32 r[3];
        CalculateVectorCrossProduct(&c.x, &side.x, &rot[3]);
        CalculateVectorCrossProduct(&a.x, &rot[3], &c.x);
        CalculateVectorCrossProduct(&b.x, &rot[3], &fwd.x);
        LerpVec3(r, &a.x, &b.x, Remap(0.707f, 0.996f, 0.0f, 1.0f, tilt));
        CalculateVectorCrossProduct(&rot[6], r, &rot[3]);
        NormalizeVec3(&rot[6]);
        CalculateVectorCrossProduct(rot, &rot[3], &rot[6]);
    } else {
        CalculateVectorCrossProduct(&rot[6], &side.x, &rot[3]);
        NormalizeVec3(&rot[6]);
        CalculateVectorCrossProduct(rot, &rot[3], &rot[6]);
    }
    Mat3 spin;
    Mat3RotY(&spin, lbl_8055F398);
    Mat3Mul((Mat3*)rot, &spin, (Mat3*)rot);
    Mat3Mul((Mat3*)rot, (Mat3*)rot, GetCameraMatrix());
}

static inline void SetVec3(f32* v, f32 x, f32 y, f32 z) {
    v[0] = x;
    v[1] = y;
    v[2] = z;
}
extern "C" {
inline void LerpVec3(f32* out, const f32* a, const f32* b, f32 t) {
    SetVec3(out, LerpF(a[0], b[0], t), LerpF(a[1], b[1], t), LerpF(a[2], b[2], t));
}

inline f32 fn_8025AD88(const f32* a, const f32* b) { return PSVECDotProduct(a, b); }

inline void fn_8025AD8C(u8* self, f32* out, const f32* a, const f32* b, f32 t) {
    f32 s = 4.1f * t;
    f32 k = 1.0f < s ? 1.0f : s;
    out[0] = LerpF(a[0], b[0], k);
    out[1] = LerpF(a[1], b[1], k);
    out[2] = LerpF(a[2], b[2], k);
}

inline f32 fn_8025ADF4(f32 x) { return (f32)sqrt(x); }

}  // extern "C"

#include "game/viewport.h"

// LightDir: valvec3.h's ValVec3.
static inline f32 DegToRad(f32 d) { return d * 3.1415927f / 180.0f; }
ModuleTag lbl_8055F388;
UnkStatic123s lbl_80498E98;
UnkStatic7F lbl_8055F390;
UIObjects* gAchievementViewObjects;
f32 lbl_8055F398;
extern const f32 lbl_8055F39C = DegToRad(15.0f);  // trophy view field of view
bool lbl_8055F3A0;
f32 lbl_8055F3A4;
f32 lbl_80498EAC[3];

extern "C" {
inline u8* fn_8025B134(u8* p);
inline void fn_8025B0E8(Words9* d, const Words9* s);
inline f32 GetRangeMidpoint(f32* r);
inline f32 fn_8025B0C4(f32 x);
u8* GetTopUIContext(void);
void fn_80144D80(Mat3* m, f32 x, f32 y, f32 z);
void GetModelBox(s32 model, f32* bounds);
void AddScaledVec3(f32* out, const f32* pos, const f32* dir, f32 d);
void RotateBoneVector(f32* out, const f32* v, const u8* m);
void SubtractVec3(f32* out, const f32* a, const f32* b);
void AddVec3(f32* out, const f32* a, const f32* b);
void DebugPrint(const char* fmt, ...);
u32 SetRenderAmbientColor(u32 c);
u32 SetRenderLightColor(u32 c);
f32 SetRenderLightScale(f32 v);
ValVec3* GetLightDirection(void);
void SetRenderLightDirection(const ValVec3* d);
void fn_802D7554(int on);
void* GetGxTexture(s32 tex);
void LoadEnvironmentMapTexture(void*);
void DrawWholeModel(s32 model, u8* m);

}  // extern "C"

// Places the trophy: scaled to the view and moved in front of the camera so its size class fills the screen.
// An inline body (its locals take the low stack slots in declaration order); its one Mat3Mul puts it over the
// nested-inline budget, so its helpers stay calls and their weak copies follow Draw.
inline void AchievementTrophyModel::Place(void) {
    Mat3 scale;
    f32 bounds[6];
    fn_8025B0E8((Words9*)xform, (Words9*)fn_8025B134((u8*)rot));
    u8* cam = GetTopUIContext();
    fn_80144D80(&scale, F32(cam, 0x38), F32(cam, 0x38), F32(cam, 0x38));
    Mat3Mul((Mat3*)xform, (Mat3*)xform, &scale);
    GetModelBox(handle, bounds);
    TrophySizes sizes = lbl_802FA628;
    int level = levelNum;
    if (level <= 0) {
        DebugPrint("AchievementTrophyModel: bad level value %d", level);
    } else {
        f32 r = 4.3f * sizes.s[level - 1] / 2.0f;
        f32 d = r / fn_8025B0C4(0.5f * lbl_8055F39C);
        f32 nearD = 0.1f + r;
        u8* m = (u8*)GetCameraMatrix();
        AddScaledVec3(&xform[9], (f32*)(m + 0x24), (f32*)(m + 0x18), Max(d, nearD));
        Vec3Storage c;
        SetVec3Xyz(&c.x, GetRangeMidpoint(bounds), GetRangeMidpoint(bounds + 2), GetRangeMidpoint(bounds + 4));
        RotateBoneVector(&c.x, &c.x, (u8*)xform);
        SubtractVec3(&xform[9], &xform[9], &c.x);
        AddVec3(&xform[9], &xform[9], (f32*)(cam + 0x24));
    }
}

// Draws the placed trophy lit from a fixed direction, then restores the lighting and the perspective.
inline void AchievementTrophyModel::Draw(void) {
    if (handle == -1 || !shown) {
        return;
    }
    Place();
    ValVec3 dir;
    dir.x = 0.2f;
    dir.y = -0.7f;
    dir.z = 0.7f;
    u32 oldAmb = SetRenderAmbientColor(0xFF646464);
    u32 oldDiff = SetRenderLightColor(0xFFB4B4B4);
    f32 oldSpec = SetRenderLightScale(1.0f);
    ValVec3 saved = *GetLightDirection();
    SetRenderLightDirection(&dir);
    fn_802D7554(1);
    LoadEnvironmentMapTexture(GetGxTexture((s32)env));
    Perspective persp(0.1f, 100.0f, lbl_8055F39C);
    DrawWholeModel(handle, (u8*)xform);
    fn_802D7554(0);
    SetRenderLightDirection(&saved);
    SetRenderLightScale(oldSpec);
    SetRenderLightColor(oldDiff);
    SetRenderAmbientColor(oldAmb);
}

extern "C" {
static inline f32 ScaleRange(f32 x, f32 scale) { return x * scale; }
inline f32 GetRangeMidpoint(f32* r) {
    f32 d = r[1] - r[0];
    f32 out = r[0];
    out += ScaleRange(d, 0.5f);
    return out;
}

inline f32 fn_8025B0C4(f32 x) { return (f32)sin(x); }

inline void fn_8025B0E8(Words9* d, const Words9* s) { *d = *s; }

inline u8* fn_8025B134(u8* p) { return p; }

}  // extern "C"

inline void TrophyController::Enter(void) {
    s32 lvl = level;
    shownLevel = lvl;
    SetTrophy(view, category, lvl);
    SafeSprintf(text, 0x50, "%s", AchievementsGetLevelModel(category, shownLevel));
}

inline void TrophyController::Update(void) {
    for (int i = 1; i <= 5; i++) {
        if (shownLevel == i) {
            UIShowGroup(i + 5);
        } else {
            UIHideGroup(i + 5);
        }
        if (i <= level) {
            UIShowGroup(i);
            UIHideGroup(i + 10);
        } else {
            UIShowGroup(i + 10);
            UIHideGroup(i);
        }
    }
}

extern "C" void SuppressKeySound(void);
extern "C" void PlayUISound(int s);

static inline int MaxI(int a, int b) { return a > b ? a : b; }
static inline int MinI(int a, int b) { return a < b ? a : b; }

// Moves the shown level by d within [1, unlocked]; a bump sound when it can't move.
static inline void StepLevel(u8* p, int d) {
    TrophyController* tc = (TrophyController*)p;
    int old = tc->shownLevel;
    tc->shownLevel = old + d;
    tc->shownLevel = MinI(MaxI(tc->shownLevel, 1), tc->level);
    if (old != tc->shownLevel) {
        SetTrophy(tc->view, tc->category, tc->shownLevel);
        SafeSprintf((char*)&tc->text, 0x50, "%s", AchievementsGetLevelModel(tc->category, tc->shownLevel));
    } else {
        SuppressKeySound();
        PlayUISound(1);
    }
}

inline int TrophyController::Key(int key) {
    switch (key) {
    case 0x128:
        StepLevel((u8*)this, -1);
        return 1;
    case 0x126:
        StepLevel((u8*)this, 1);
        return 1;
    }
    return 0;
}

// An achievement row: its value, level, next threshold and trophy model name.
inline void AchView::Enter(void) {
    Refresh();
    started = 1;
    closing = 0;
    result = -1000;
    if (counting) {
        gAchievementViewObjects->SetSoundVolume("achieve_tally", 0.0f);
        gAchievementViewObjects->PlaySound("achieve_tally");
    }
    UIHideGroup(0x10);
    UIHideGroup(0xD);
    previousModelName.CopyFrom(modelName);
}

inline void AchView::Exit(void) {}

// Per-frame row update: swaps in a new trophy, counts the value up towards its best (with the tally
// sound), then shows the level arrows and markers.
inline void AchView::Update(void) {
    if (strcasecmp(previousModelName, modelName) != 0 && modelName.text[0]) {
        StartSpecialUiAnime("trophy_present");
        previousModelName.CopyFrom(modelName);
    }
    if (lbl_8055F3A0 && tally >= 0.8f) {
        f32 next = shown + tallyRate * GetUIFrameTime();
        f32 best = q.best;
        shown = best < next ? best : next;
    }
    u8 wasStarted = started;
    started = (s32)(shown + __float_epsilon[0]) < q.best;
    tally += GetUIFrameTime();
    if (started) {
        f32 x = lbl_8055F3A4;
        f32 vol = 1.0f < x ? 1.0f : x;
        gAchievementViewObjects->SetSoundVolume("achieve_tally", vol);
    } else if (wasStarted) {
        gAchievementViewObjects->StopSound("achieve_tally");
        if (counting && levelUp) {
            gAchievementViewObjects->PlaySound("achieve_trophy");
            UIShowGroup(0x10);
            tally = 0.0f;
        }
    }
    if (closing) {
        fn_80236958("trophy_present");
        SetWidgetWindowResult(result);
    }
    ShowValue();
    if (level >= AchievementsGetLevelCount(q.category)) {
        UIShowGroup(0x15);
        UIHideGroup(0x14);
    } else {
        UIShowGroup(0x14);
        UIHideGroup(0x15);
    }
    if (level == 0 || counting) {
        UIHideGroup(0xF);
    } else {
        UIShowGroup(0xF);
    }
    if (counting) {
        UIHideGroup(0xE);
    } else {
        UIShowGroup(0xE);
    }
    if (level < 2 || counting) {
        UIHideGroup(0x11);
    } else {
        UIShowGroup(0x11);
    }
    if (started || Flashing()) {
        UIHideGroup(0xD);
    } else {
        UIShowGroup(0xD);
    }
}

extern "C" void fn_80216CA8(void);

inline int AchView::Key(int key) {
    if (started || Flashing()) {
        SuppressKeySound();
    }
    switch (key) {
    case 0xD:
        if (counting) {
            if (started) {
                shown = (f32)q.best;
            } else if (!Flashing()) {
                closing = 1;
                result = -2;
            }
        } else if ((level > 1 || fn_8025921C()) && !Flashing()) {
            result = 3;
            closing = 1;
        } else {
            PlayUISound(1);
            return 0;
        }
        break;
    case 0x1B:
        if (!counting) {
            closing = 1;
            result = -1;
        } else {
            return 0;
        }
        break;
    case 0x126:
        if (!counting) {
            closing = 1;
            result = 1;
            fn_80216CA8();
        } else {
            return 0;
        }
        break;
    case 0x128:
        if (!counting) {
            closing = 1;
            result = 2;
            fn_80216CA8();
        } else {
            return 0;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

inline void TrophyFace::Enter(void) {
    s32 lvl = level;
    SetTrophy(view, category, lvl);
}

inline void TrophyFace::Update(void) {
    AchView* o = owner;
    if (o->levelUp && !o->started) {
        s32 lvl = o->level;
        level = lvl;
        s32 cat = category = o->q.category;
        SetTrophy(view, cat, lvl);
        view->shown = 1;
    }
}
