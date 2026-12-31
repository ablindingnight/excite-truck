// Car pick screen: the car icon grid ("caricona.art", "caricons0.tex", ...) with chassis/UV fields
// and time-records vehicle picker. Called by: recscreen.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/pathcareer.h"
#include "game/stattype.h"
#include "game/texture.h"
#include "game/uidraw.h"
#include "game/uiapi.h"
#include "game/eve.h"
#include "game/ident.h"
#include "game/valtable.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/caricontable.h"
#include "game/gamedb.h"
#include "game/menustate.h"
#include "game/evemode.h"
#include "game/eventpath.h"
#include "game/carpick.h"


// One cup name in the header.
struct CupNameSlot {
    // Cup name, shown as #cup_name_1 to 5.
    char name[0x20];  // offset 0x0
    s32 state;        // offset 0x20 (6 = current cup, 7 = other)
};

// One event of the current cup: its best time over the three difficulties.
struct EventRecordRow {
    // The event's track name, shown as #event_location_N.
    char name[0x20];    // offset 0x0
    // The event's friendly name, shown as #event_course_N.
    char course[0x20];  // offset 0x20
    // Best race time across three difficulties for an open cup. An event without a time uses the empty-time format.
    char value[0x14];   // offset 0x40
    s32 best;           // offset 0x54 difficulty the time was set on
};

// "car_icon" widget beside each event row: the car and colour its record was set with.
// One car icon on the pick screen: a menu state (menu items "car_icon_N" point at it) that draws the chosen car's
// icon in a frame.
#include "game/statchoice.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/statistic.h"
#include "game/keycode.h"
class Statistic;
namespace {
class CarIconWidget : public UICustomControl {
public:
    // Starts the icon hidden with no table and loads caricona.art.
    CarIconWidget(void) {
        set = 0;
        visible = 0;
        art = gArtGet("caricona.art");
    }
    // Drops this records icon's reference to the frame artwork when the screen deletes the widget.
    virtual ~CarIconWidget(void) { gArtForget(art); }
    virtual void Draw(void);
    // Points each records widget at the screen's shared table for matching a chassis to its icon.
    void SetTable(CarIconTable* t) { set = t; }
    void SetChoice(StatChoice choice);

    // Car icon table the icon is looked up in.
    CarIconTable* set;  // offset 0x18
    // The chosen car's entry in the table, found by its chassis name.
    s32 index;       // offset 0x1C
    // The choice's colour index into the vehicle's colors.
    s32 color;       // offset 0x20
    // The choice's extreme flag (0 or 1): which caricona.art picture goes behind the icon.
    u8 valid;        // offset 0x24
    // Only visible for an open cup with a saved time on this row. Draw returns before both pictures when clear.
    u8 visible;      // offset 0x25
    u8 pad26[2];
    // Colour the car icon is drawn in: the vehicle's colors[color].
    u32 tint;        // offset 0x28
    gArtSet* art;         // offset 0x2C: "caricona.art", the frame
};

struct CarPickScreen {
    CarPickScreen(void);
    ~CarPickScreen(void);

    // The career path whose cups are listed: lists[2].
    IPath* all;       // offset 0x0
    // The three career paths (GetCareerPath 0 to 2); a cup's records show if any has it open.
    IPath* lists[3];  // offset 0x4
    // Number of the cup shown.
    s32 cur;                  // offset 0x10
    // Car icon table, loaded once and given to every icon widget.
    CarIconTable* set;   // offset 0x14
    // Header entries for up to 6 cups; the menu shows the first 5.
    CupNameSlot names[6];     // offset 0x18
    // Rows for up to 6 events of the cup; the menu shows the first 5.
    EventRecordRow rows[6];   // offset 0xF0
    // Each row's car icon: the car that set the best time.
    CarIconWidget* icons[6];  // offset 0x300
};
}  // namespace

CarPickScreen* gCarPickScreen;

// Returns 1 when one of the three career lists has a cup i that is open or not gated, else 0.
static inline int AnyShown(int i) {
    for (int j = 0; j < 3; j++) {
        if (i < gCarPickScreen->lists[j]->Count()) {
            IBracket* cup = gCarPickScreen->lists[j]->Get(i);
            if (cup->Open() || !cup->Gated()) {
                return 1;
            }
        }
    }
    return 0;
}

// Returns 1 when one of the three career lists has cup i open, else 0.
static inline int AnyOpen(int i) {
    for (int j = 0; j < 3; j++) {
        if (i < gCarPickScreen->lists[j]->Count()) {
            if (gCarPickScreen->lists[j]->Get(i)->Open()) {
                return 1;
            }
        }
    }
    return 0;
}




typedef char CarIconNameSize32[(sizeof(IconName<32>) == 32) ? 1 : -1];







// Sets the car model and colour displayed for a record entry.
inline void CarIconWidget::SetChoice(StatChoice choice) {
    color = choice.color;
    valid = choice.extreme;
    VehicleInfo* v = GetVehicle(choice.vehicle);
    index = set->Find(v->chassis);
    tint = v->colors[color];
}

// Refills the records screen for the current cup: the cup name header and, per event, the best time over
// the three difficulties with the car/colour it was set with.
inline void FillTimeRecordRows(CarPickScreen* s) {
    memset(s->names, 0, sizeof(s->names));
    memset(s->rows, 0, sizeof(s->rows));
    for (int i = 0; i < MinI(s->all->Count(), 6); i++) {
        SafeStrCopy(s->names[i].name, s->all->Get(i)->Name(), 0x20);  // 32 bytes including NUL
        s->names[i].state = i == s->cur ? 6 : 7;
    }
    int unlocked = 0;
    for (int j = 0; j < 3; j++) {
        if (s->lists[j]->Count() > s->cur && s->lists[j]->Get(s->cur)->Open()) {
            unlocked = 1;
        }
    }
    for (int k = 0; k < sizeof(s->icons) / sizeof(s->icons[0]); k++) {
        s->icons[k]->visible = 0;
    }
    if (unlocked) {
        IBracket* cup = s->all->Get(s->cur);
        for (int k = 0; k < MinI(cup->Count(), 6); k++) {
            IContest* event = cup->Get(k);
            SafeStrCopy(s->rows[k].name, event->TrackName(), 0x20);
            SafeStrCopy(s->rows[k].course, event->FriendlyName(), 0x20);
            Statistic s0(IdentGetCurrentSlot(), kStatRaceTime, event->EventId(), 0);
            Statistic s1(IdentGetCurrentSlot(), kStatRaceTime, event->EventId(), 1);
            Statistic s2(IdentGetCurrentSlot(), kStatRaceTime, event->EventId(), 2);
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
                FormatRaceTime(s->rows[k].value, 0x14, -FLT_MAX);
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

// Highlights each event row's best difficulty. ("times.lyt" holds "#event_time_<k+1>" three times, in groups k + 1,
// k + 11 and k + 21.)
static inline void HighlightBest(void) {
    CarPickScreen* t = gCarPickScreen;
    for (int k = 0; k < 5; k++) {
        for (int j = 0; j < 3; j++) {
            if (j == t->rows[k].best) {
                UIShowGroup(k + 1 + j * 10);
            } else {
                UIHideGroup(k + 1 + j * 10);
            }
        }
    }
}

// Runs as the records dialog opens: for each cup i, hides group 0x10 + i when no career list shows it (open or not
// gated) and group 0x1A + i when none has it open, then highlights each row's best difficulty.
// In "times.lyt" group 0x1A + i is "cup_icon_<i+1>"; of the groups 0x10 + i only 0x14 is there ("cup_select_5").
static inline void HideUnavailableCups(void) {
    for (int i = 0; i < gCarPickScreen->all->Count(); i++) {
        if (!AnyShown(i)) {
            UIHideGroup(i + 0x10);
        }
        if (!AnyOpen(i)) {
            UIHideGroup(i + 0x1A);
        }
    }
    HighlightBest();
}

// "Previous cup" on the records screen.
static inline int SelectPreviousRecordsCup(int) {
    if (gCarPickScreen->cur > 0) {
        gCarPickScreen->cur--;
        FillTimeRecordRows(gCarPickScreen);
        HighlightBest();
    }
    return 0;
}

// "Next cup" on the records screen: moves to the next cup any list has unlocked.
static inline int SelectNextRecordsCup(int) {
    if (AnyOpen(gCarPickScreen->cur + 1)) {
        gCarPickScreen->cur++;
        FillTimeRecordRows(gCarPickScreen);
        HighlightBest();
    }
    return 0;
}

// Loads the car icon table on first use; reference counted.
inline CarIconTable* LoadCarIconTable(void) { return CarIconTable::Acquire(); }

// The records screen ("times.lyt"): the best time of each event, one cup at a time, browsed with left/right.
// The screen registers itself, gets the career lists and the icon table, makes the six car icons and fills in
// the rows of the first cup; its destructor gives them back.
inline CarPickScreen::CarPickScreen(void) {
    int i;
    gCarPickScreen = this;
    for (i = 0; i < 3; i++) {
        lists[i] = GetCareerPath(i);
    }
    set = LoadCarIconTable();
    for (i = 0; i < 6; i++) {
        CarIconWidget* w = new ("car_icon") CarIconWidget;
        icons[i] = w;
        w->SetTable(set);
    }
    cur = 0;
    all = lists[2];
    FillTimeRecordRows(this);
}

// Unregisters the screen, deletes its six icon widgets and drops a gCarIcons reference, deleting the table at zero.
inline CarPickScreen::~CarPickScreen(void) {
    gCarPickScreen = 0;
    for (int k = 0; k < 6; k++) {
        delete icons[k];
    }
    if (--gCarIconsRefCount == 0) {
        delete gCarIcons;
        gCarIcons = 0;
    }
}

// Runs the "times.lyt" records dialog: a cup's best event times and cars, left/right to change cup. It loads the
// career eves for it when another mode's are loaded, and puts those back after.
void RunTimeRecordsScreen(void) {
    int mode = GetEveMode();
    if (mode != kEveCareer) {
        UnloadEves();
        LoadModeEves(kEveCareer);
    }
    CarPickScreen screen;
    MenuItem items[] = {
        MenuItem(HideUnavailableCups),
        CaptionItem("#cup_name_1", screen.names[0].name, 0),
        MenuItem("#cup_select_1", UIMAP_INT, &screen.names[0].state, 0, 0),
        CaptionItem("#cup_name_2", screen.names[1].name, 0),
        MenuItem("#cup_select_2", UIMAP_INT, &screen.names[1].state, 0, 0),
        CaptionItem("#cup_name_3", screen.names[2].name, 0),
        MenuItem("#cup_select_3", UIMAP_INT, &screen.names[2].state, 0, 0),
        CaptionItem("#cup_name_4", screen.names[3].name, 0),
        MenuItem("#cup_select_4", UIMAP_INT, &screen.names[3].state, 0, 0),
        CaptionItem("#cup_name_5", screen.names[4].name, 0),
        MenuItem("#cup_select_5", UIMAP_INT, &screen.names[4].state, 0, 0),
        CaptionItem("#event_location_1", screen.rows[0].name, 0),
        CaptionItem("#event_course_1", screen.rows[0].course, 0),
        CaptionItem("#event_time_1", screen.rows[0].value, 0),
        CaptionItem("#event_location_2", screen.rows[1].name, 0),
        CaptionItem("#event_course_2", screen.rows[1].course, 0),
        CaptionItem("#event_time_2", screen.rows[1].value, 0),
        CaptionItem("#event_location_3", screen.rows[2].name, 0),
        CaptionItem("#event_course_3", screen.rows[2].course, 0),
        CaptionItem("#event_time_3", screen.rows[2].value, 0),
        CaptionItem("#event_location_4", screen.rows[3].name, 0),
        CaptionItem("#event_course_4", screen.rows[3].course, 0),
        CaptionItem("#event_time_4", screen.rows[3].value, 0),
        CaptionItem("#event_location_5", screen.rows[4].name, 0),
        CaptionItem("#event_course_5", screen.rows[4].course, 0),
        CaptionItem("#event_time_5", screen.rows[4].value, 0),
        MenuItem("car_icon_1", UIMAP_CONTROL, screen.icons[0], 0, 0),
        MenuItem("car_icon_2", UIMAP_CONTROL, screen.icons[1], 0, 0),
        MenuItem("car_icon_3", UIMAP_CONTROL, screen.icons[2], 0, 0),
        MenuItem("car_icon_4", UIMAP_CONTROL, screen.icons[3], 0, 0),
        MenuItem("car_icon_5", UIMAP_CONTROL, screen.icons[4], 0, 0),
        MenuItem(kKeyLeft, 0, SelectPreviousRecordsCup),
        MenuItem(kKeyRight, 0, SelectNextRecordsCup),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"times.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (mode != kEveCareer) {
        UnloadEves();
        LoadModeEves(mode);
    }
}


// The chosen car icon in a frame, the overlay tinted with the player's colour.
void CarIconWidget::Draw(void) {
    if (!visible) {
        return;
    }
    f32 sx;
    f32 sy;
    CalculateScreenPosition(&sx, &sy, this->x, this->y);
    u32 c = valid;
    f32 fw = (f32)w;
    f32 fh = (f32)h;
    f32 shadowY = 3.0f + sy;
    DrawArtPictureRect(art, sx - 3.0f, shadowY, 0.0f, 6.0f + fw, 6.0f + fh, c, -1);
    CarIcon* icon = &set->icons[index];
    c = tint;
    DrawCarIcon(sx, sy, fw, fh, icon, c);
}
