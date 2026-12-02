// Car pick screen (0x8025E034-0x8025FE8C): the car icon grid ("caricona.art", "caricons0.tex", ...)
// with the chassis/uv fields. Written against raw field offsets; the large screen routines are still
// stubs. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/gart.h"
#include "game/caricontable.h"
#include "game/gamedb.h"
#include "game/menu.h"
#include "game/menustate.h"

#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

extern "C" {
void fn_80214A9C(s32 s);
}

void operator delete(void* p);


ModuleTag lbl_8055F3C8;
UnkStatic123s lbl_80498EE8;
UnkStatic7F lbl_8055F3D0;

// A cup of a car choice.
class CupChoice {
public:
    virtual ~CupChoice(void);  // 0x08 (pathclass Contest: slot 0 is __dt__7Contest)
    virtual const char* Name(void);    // 0x0C
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual const char* Course(void);  // 0x1C
    virtual long Event(void);          // 0x20
};

// A car choice in one of the pick lists.
class CarChoice {
public:
    virtual ~CarChoice(void);  // 0x08 (pathclass Bracket: slot 0 is __dt__7Bracket)
    virtual const char* Name(void);  // 0x0C
    virtual void v10(void);
    virtual void v14(void);
    virtual int CupCount(void);      // 0x18
    virtual CupChoice* Cup(int i);   // 0x1C
    virtual void v20(void);
    virtual int Unlocked(void);  // 0x24
    virtual void v28(void);
    virtual int Hidden(void);    // 0x2C
};

class CarChoiceList {
public:
    virtual ~CarChoiceList(void);  // 0x08 (pathclass Path: slot 0 is __dt__4Path)
    virtual int Count(void);            // 0x0C
    virtual CarChoice* Get(int i);      // 0x10
};

// One car name in the grid header.
struct CarNameSlot {
    char name[0x20];  // offset 0x0
    s32 state;        // offset 0x20 (6 = current car, 7 = other)
};

// One cup of the current car: its best time over the three difficulties.
struct CupRecordRow {
    char name[0x20];    // offset 0x0
    char course[0x20];  // offset 0x20
    char value[0x14];   // offset 0x40
    s32 best;           // offset 0x54 difficulty the time was set on
};

// One icon row entry from the car icon table (0x38 bytes; the name comes first).
struct IconRow {
    char name[0x20];
    u8 pad20[0x18];
};
struct IconTable {
    IconRow* data;  // offset 0x0
    s32 count;      // offset 0x4
};

// "car_icon" widget beside each cup row: the car and colour its record was set with.
// One car icon on the pick screen: a menu state (menu items "car_icon_N" point at it) that draws the chosen car's
// icon in a frame. Its vtable is lbl_80345A30 (__vt__13CarIconWidget), followed in .data by the zero-filled space
// of this unit's weak IMenuState copy.
#include "game/statchoice.h"
class Statistic;
class CarIconWidget : public MenuState {
public:
    CarIconWidget(void);
    virtual ~CarIconWidget(void);
    virtual void Draw(void);
    void SetTable(IconTable* t);
    void SetChoice(StatChoice c);

    IconTable* set;  // offset 0x18
    s32 index;       // offset 0x1C
    s32 color;       // offset 0x20
    u8 valid;        // offset 0x24
    u8 visible;      // offset 0x25
    u8 pad26[2];
    u32 tint;        // offset 0x28
    gArtSet* art;         // offset 0x2C: "caricona.art", the frame
};

struct CarPickScreen {
    CarChoiceList* all;       // offset 0x0
    CarChoiceList* lists[3];  // offset 0x4
    s32 cur;                  // offset 0x10
    struct CarIconTable* set;   // offset 0x14
    CarNameSlot names[6];     // offset 0x18
    CupRecordRow rows[6];     // offset 0xF0
    CarIconWidget* icons[6];  // offset 0x300
};

CarPickScreen* lbl_8055F3D4;

static inline int AnyShown(int i) {
    for (int j = 0; j < 3; j++) {
        if (i < lbl_8055F3D4->lists[j]->Count()) {
            CarChoice* c = lbl_8055F3D4->lists[j]->Get(i);
            if (c->Unlocked() || !c->Hidden()) {
                return 1;
            }
        }
    }
    return 0;
}

static inline int AnyUnlocked(int i) {
    for (int j = 0; j < 3; j++) {
        if (i < lbl_8055F3D4->lists[j]->Count()) {
            if (lbl_8055F3D4->lists[j]->Get(i)->Unlocked()) {
                return 1;
            }
        }
    }
    return 0;
}


extern "C" {
int strcasecmp(const char* a, const char* b);
void* memset(void* d, int c, unsigned long n);
void fn_80130978(char* buf, int n, f32 t);
void fn_80214AF0(s32 s);
}
extern f32 __float_max[];  // FLT_MAX (MSL)

#include "game/strcopy.h"

extern "C" void gxForgetTexture(u8* tex);
void operator delete[](void* p);

typedef char CarIconNameSize32[(sizeof(IconName<32>) == 32) ? 1 : -1];

static inline void AppendName(const char* s, int n, char* d) {
    while (*d) {
        n--;
        d++;
    }
    if (n > 0) {
        SafeStrCopy(d, s, n);
    }
}

void* operator new(size_t n, const char* tag);
void* operator new[](size_t n, const char* tag);
extern "C" ValueTable* fn_80131808(const char* name);
extern "C" void fn_80131818(ValueTable* t);
extern "C" u8* fn_802CAC28(const char* name, int flags);
extern "C" int strcmp(const char* a, const char* b);

extern s32 lbl_8055F2E8;



#include "game/statchoice.h"
#include "game/mathutil.h"

#include "game/statistic.h"

int IdentGetCurrentSlot(void);

// Index of the car icon for chassis `name`, or -1.
static inline int FindIcon(IconTable* icons, const char* name) {
    for (int i = 0; i < icons->count; i++) {
        if (strcasecmp(icons->data[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

int GetEveMode(void);
void UnloadEves(void);
void LoadModeEves(int mode);
extern "C" CarChoiceList* fn_8027B834(int i);
extern "C" CarIconTable* LoadCarIconTable(void);
extern "C" int AdvanceToNextUnlockedVehicle(int* key);
extern "C" int fn_8025ECBC(int* key);
extern "C" void fn_8025F274(u8* p);
extern "C" void PopulateCarSelectionRows(CarPickScreen* s);
extern "C" u8 lbl_8055B860;
extern char lbl_8055BAC0[8];  // "" (shared menu-item name)

extern "C" {

// The records screen ("times.lyt"): best cup and event times for each car, browsed with left/right.
/* Helper name unproven */
static inline void FillLists(CarPickScreen* s) {
    for (int i = 0; i < 3; i++) {
        s->lists[i] = fn_8027B834(i);
    }
}

/* Helper name unproven */
static inline void FreeIcons(CarPickScreen* s) {
    for (int k = 0; k < 6; k++) {
        delete s->icons[k];
    }
}

void InitializeCarSelectionScreen(void) {
    int mode = GetEveMode();
    if (mode != 0x130) {
        UnloadEves();
        LoadModeEves(0x130);
    }
    CarPickScreen screen;
    lbl_8055F3D4 = &screen;
    FillLists(&screen);
    screen.set = LoadCarIconTable();
    for (int k = 0; k < 6; k++) {
        CarIconWidget* w = new ("car_icon") CarIconWidget;
        screen.icons[k] = w;
        w->SetTable((IconTable*)screen.set);
    }
    screen.cur = 0;
    screen.all = screen.lists[2];
    PopulateCarSelectionRows(&screen);
    /* What the text items must reproduce is compiler-verified (handoff FACTS 2026-11-17 03:37 and 05:35). The
       compiler cuts a block every 100 instructions while it selects instructions; a text item costs 12 of them
       (a temporary for the default context, its load, the stores), a five-argument item 10. Retail's second zero
       register (`li r18,0`, from "#cup_name_5"'s arg1 through item 16) appears where a cut falls between a
       context temporary and its load. The NoCaption() default (captionctx.h, names unproven) gives that layout. */
    MenuItem items[] = {
        MenuItem(lbl_8055BAC0, 8, (void*)fn_8025F274, 0, 0),
        MenuItem("#cup_name_1", screen.names[0].name, NoCaption()),
        MenuItem("#cup_select_1", 2, &screen.names[0].state, 0, 0),
        MenuItem("#cup_name_2", screen.names[1].name, NoCaption()),
        MenuItem("#cup_select_2", 2, &screen.names[1].state, 0, 0),
        MenuItem("#cup_name_3", screen.names[2].name, NoCaption()),
        MenuItem("#cup_select_3", 2, &screen.names[2].state, 0, 0),
        MenuItem("#cup_name_4", screen.names[3].name, NoCaption()),
        MenuItem("#cup_select_4", 2, &screen.names[3].state, 0, 0),
        MenuItem("#cup_name_5", screen.names[4].name, NoCaption()),
        MenuItem("#cup_select_5", 2, &screen.names[4].state, 0, 0),
        MenuItem("#event_location_1", screen.rows[0].name, NoCaption()),
        MenuItem("#event_course_1", screen.rows[0].course, NoCaption()),
        MenuItem("#event_time_1", screen.rows[0].value, NoCaption()),
        MenuItem("#event_location_2", screen.rows[1].name, NoCaption()),
        MenuItem("#event_course_2", screen.rows[1].course, NoCaption()),
        MenuItem("#event_time_2", screen.rows[1].value, NoCaption()),
        MenuItem("#event_location_3", screen.rows[2].name, NoCaption()),
        MenuItem("#event_course_3", screen.rows[2].course, NoCaption()),
        MenuItem("#event_time_3", screen.rows[2].value, NoCaption()),
        MenuItem("#event_location_4", screen.rows[3].name, NoCaption()),
        MenuItem("#event_course_4", screen.rows[3].course, NoCaption()),
        MenuItem("#event_time_4", screen.rows[3].value, NoCaption()),
        MenuItem("#event_location_5", screen.rows[4].name, NoCaption()),
        MenuItem("#event_course_5", screen.rows[4].course, NoCaption()),
        MenuItem("#event_time_5", screen.rows[4].value, NoCaption()),
        MenuItem("car_icon_1", 5, screen.icons[0], 0, 0),
        MenuItem("car_icon_2", 5, screen.icons[1], 0, 0),
        MenuItem("car_icon_3", 5, screen.icons[2], 0, 0),
        MenuItem("car_icon_4", 5, screen.icons[3], 0, 0),
        MenuItem("car_icon_5", 5, screen.icons[4], 0, 0),
        MenuItem((const char*)&lbl_8055B860, 6, (void*)fn_8025ECBC, 0, 0x125),
        MenuItem((const char*)&lbl_8055B860, 6, (void*)AdvanceToNextUnlockedVehicle, 0, 0x127),
        MenuItem((const char*)&lbl_8055B860, 6, NULL, -1, 0x1B),
        MenuItem(lbl_80498EE8),
    };
    MenuDesc desc = {"times.lyt", items, NULL, 0, 0};
    fn_802146BC(&desc, -999, -999, 1);
    if (mode != 0x130) {
        UnloadEves();
        LoadModeEves(mode);
    }
    lbl_8055F3D4 = 0;
    FreeIcons(&screen);
    if (--lbl_8055F2E8 == 0) {
        delete lbl_8055F2E4;
        lbl_8055F2E4 = 0;
    }
}

}  // extern "C"

CarIconWidget::~CarIconWidget(void) { fn_80235380(art); }

// Shows the car and colour a record was set with (an inline member: its `this` ranks above the loop walkers).
inline void CarIconWidget::SetChoice(StatChoice c) {
    color = c.color;
    valid = c.flag;
    VehicleInfo* v = GetVehicle(c.vehicle);
    index = FindIcon(set, v->chassis);
    tint = v->colors[color];
}

extern "C" {

void fn_80214AF0(s32 s);

// The four functions below are written callee first (refill, poll, previous car, next car) and generated
// deferred: the compiler then emits them in reverse order, which is where the target has them (next car,
// previous car, poll, refill, the refill copy after the two handlers that expand it).
#pragma defer_codegen on
// Refills the records screen for the current car: the car name header and, per cup, the best time over
// the three difficulties with the car/colour it was set with.
#pragma push
#pragma opt_unroll_loops off
inline void PopulateCarSelectionRows(CarPickScreen* s) {
    memset(s->names, 0, sizeof(s->names));
    memset(s->rows, 0, sizeof(s->rows));
    for (int i = 0; i < MinI(s->all->Count(), 6); i++) {
        SafeStrCopy(s->names[i].name, s->all->Get(i)->Name(), 0x20);
        s->names[i].state = i == s->cur ? 6 : 7;
    }
    int unlocked = 0;
    for (int j = 0; j < 3; j++) {
        if (s->lists[j]->Count() > s->cur && s->lists[j]->Get(s->cur)->Unlocked()) {
            unlocked = 1;
        }
    }
    for (int k = 0; k < 6; k++) {
        s->icons[k]->visible = 0;
    }
    if (unlocked) {
        CarChoice* car = s->all->Get(s->cur);
        for (int k = 0; k < MinI(car->CupCount(), 6); k++) {
            CupChoice* cup = car->Cup(k);
            SafeStrCopy(s->rows[k].name, cup->Name(), 0x20);
            SafeStrCopy(s->rows[k].course, cup->Course(), 0x20);
            Statistic s0(IdentGetCurrentSlot(), 0x20507, cup->Event(), 0);
            Statistic s1(IdentGetCurrentSlot(), 0x20507, cup->Event(), 1);
            Statistic s2(IdentGetCurrentSlot(), 0x20507, cup->Event(), 2);
            s->icons[k]->visible = 1;
            if (s0.IsBetterThan(&s1)) {
                if (s0.IsBetterThan(&s2)) {
                    s0.Format(s->rows[k].value, 0x14);
                    s->rows[k].best = 0;
                } else if (s2.HasValue()) {
                    s2.Format(s->rows[k].value, 0x14);
                    s->rows[k].best = 2;
                }
            } else if (s1.IsBetterThan(&s2)) {
                s1.Format(s->rows[k].value, 0x14);
                s->rows[k].best = 1;
            } else if (s2.HasValue()) {
                s2.Format(s->rows[k].value, 0x14);
                s->rows[k].best = 2;
            } else {
                fn_80130978(s->rows[k].value, 0x14, -__float_max[0]);
                s->rows[k].best = 0;
                s->icons[k]->visible = 0;
            }
            if (s->icons[k]->visible) {
                Statistic* best = 0;
                if (s->rows[k].best == 0) {
                    best = &s0;
                } else if (s->rows[k].best == 1) {
                    best = &s1;
                } else if (s->rows[k].best == 2) {
                    best = &s2;
                }
                s->icons[k]->SetChoice(best->GetChoice());
            }
        }
    }
}
#pragma pop

// Greys out the grid buttons of cars nobody can pick and highlights each column's selection.
static inline void ShowBestRows(CarPickScreen* s) {
    for (int k = 0; k < 5; k++) {
        for (int j = 0; j < 3; j++) {
            if (j == s->rows[k].best) {
                fn_80214AF0(k + 1 + j * 10);
            } else {
                fn_80214A9C(k + 1 + j * 10);
            }
        }
    }
}

void fn_8025F274(u8* p) {
    for (int i = 0; i < lbl_8055F3D4->all->Count(); i++) {
        if (!AnyShown(i)) {
            fn_80214A9C(i + 0x10);
        }
        if (!AnyUnlocked(i)) {
            fn_80214A9C(i + 0x1A);
        }
    }
    CarPickScreen* s = lbl_8055F3D4;
    ShowBestRows(s);
}

// Highlights each cup row's best difficulty.
static inline void HighlightBest(void) {
    CarPickScreen* t = lbl_8055F3D4;
    for (int k = 0; k < 5; k++) {
        for (int j = 0; j < 3; j++) {
            if (j == t->rows[k].best) {
                fn_80214AF0(k + 1 + j * 10);
            } else {
                fn_80214A9C(k + 1 + j * 10);
            }
        }
    }
}

// "Previous car" on the records screen.
#pragma push
#pragma opt_unroll_loops off
int fn_8025ECBC(int* key) {
    if (lbl_8055F3D4->cur > 0) {
        lbl_8055F3D4->cur--;
        PopulateCarSelectionRows(lbl_8055F3D4);
        HighlightBest();
    }
    return 0;
}
#pragma pop

// "Next car" on the records screen: moves to the next car any list has unlocked.
#pragma push
#pragma opt_unroll_loops off
int AdvanceToNextUnlockedVehicle(int* key) {
    if (AnyUnlocked(lbl_8055F3D4->cur + 1)) {
        lbl_8055F3D4->cur++;
        PopulateCarSelectionRows(lbl_8055F3D4);
        HighlightBest();
    }
    return 0;
}
#pragma pop
#pragma defer_codegen reset

}  // extern "C"

void CarIconWidget::SetTable(IconTable* t) { set = t; }

CarIconWidget::CarIconWidget(void) {
    set = 0;
    visible = 0;
    art = fn_8023512C("caricona.art");
}

extern "C" {

}  // extern "C"


extern "C" {

// Loads the car icon table on first use; reference counted.
CarIconTable* LoadCarIconTable(void) { return CarIconTable::Acquire(); }

}  // extern "C"

// One car icon's texture rectangles.
struct IconEntry {
    u8 pad0[0x20];  // offset 0x0
    u8* tex;        // offset 0x20
    u8* overlay;    // offset 0x24
    f32 u0;         // offset 0x28
    f32 v0;         // offset 0x2C
    f32 u1;         // offset 0x30
    f32 v1;         // offset 0x34
};

// Scales each colour channel by 255*255/65536, alpha forced opaque.

static inline u32 DimColor(u32 c) {
    int b = (u8)c * 255 * 255 / 256 / 256;
    int g = (u8)(c >> 8) * 255 * 255 / 256 / 256;
    int r = (u8)(c >> 16) * 255 * 255 / 256 / 256;
    return ARGB(0xFF, r, g, b);
}

extern "C" {
void CalculateScreenPosition(f32* x, f32* y, s32 lx, s32 ly);
void DrawTexturedQuad(f32 x, f32 y, f32 w, f32 h, u8* tex, f32 u0, f32 v0, f32 u1, f32 v1, u32 color);

// The chosen car icon in a frame, the overlay tinted with the player's colour.
}  // extern "C"

void CarIconWidget::Draw(void) {
    if (!visible) {
        return;
    }
    u32 c;
    IconEntry* e;
    f32 sx;
    f32 sy;
    f32 x;
    f32 y;
    f32 v1;
    f32 u1;
    f32 v0;
    f32 u0;
    f32 fw;
    f32 fh;
    CalculateScreenPosition(&sx, &sy, this->x, this->y);
    c = valid;
    fw = (f32)w;
    fh = (f32)h;
    f32 shadowY = 3.0f + sy;
    fn_802354A0(art, sx - 3.0f, shadowY, 0.0f, 6.0f + fw, 6.0f + fh, c, -1);
    e = &(*(IconEntry**)set)[index];
    y = sy;
    x = sx;
    u0 = e->u0;
    v0 = e->v0;
    u1 = e->u1;
    v1 = e->v1;
    c = tint;
    DrawTexturedQuad(x, y, fw, fh, e->tex, u0, v0, u1, v1, -1);
    DrawTexturedQuad(x, y, fw, fh, e->overlay, u0, v0, u1, v1, DimColor(c));
}
