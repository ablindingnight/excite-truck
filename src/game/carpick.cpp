// Best Times (times.lyt), the Records menu's Times (recscreen.cpp, the only caller). It picks no truck (that is
// garage.cpp): for the current profile it shows each Excite Race (career) event's best time and the truck that set
// it, one cup at a time. Tiers: 0 Excite, 1 Super Excite, 2 Mirror; each has its own career path (eventpath.cpp).
// 1. Opens on Bronze, with the career event list (eves) loaded for it if need be. Left: the cup before. Right: the
//    next cup, if open (unlocked) on any tier. Back leaves. The cups and events come from the Mirror path, which has
//    all five (ep_career.val: Bronze 4 events; Silver, Gold, Platinum 5 each; Diamond 1, on tiers 1 and 2 only).
// 2. Header: the five cup names, each on picture 7 of ep_cupicon1.art (6, which pulses, for the cup shown) with the
//    cup's icon on it once the cup is open (on any tier). Diamond's name and picture too show only once it is open.
// 3. Rows, per event: track, course and the best finish time of the three tiers (lower wins; a tie goes to the higher
//    tier), drawn in that tier's colour (green, red, light blue), or "-" when it has no time.
// 4. That time is the event's race time record (kStatRaceTime; not the high-score rows of the event's Records box):
//    the player's finish time, not a DNF, in a one-player career race that awards.cpp keeps (run to its end, not quit
//    or restarted). Challenge (XTRA TIME) records sit under their own events; Versus and tutorials keep none.
// 5. Icon, saved with the record (stats.cpp Commit): the truck raced (an _E, a truck's star version, has its own icon),
//    in its trim paint (career garage: the paint raced), on frame 1 when its _E switch was on, else 0 (Mammoth_E too).
// Unused: the 6th name, row and icon (5 cups, 5 events at most). Talks to: eventpath, stats, eve, caricontable, driver.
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
    s32 state;        // offset 0x20: #cup_select_N's picture (6 = the cup shown, pulsing; 7 = other)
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

// One row's truck icon: a layout Custom control (times.lyt car_icon_1 to 5, at the row's right end; "car_icon" is
// its allocation tag) showing the truck and paint of the row's best time on a caricona.art frame. Best Stunts and
// the event records box use RecordIcon (recordicon.h) instead.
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
    // The record's truck in the table, found by its chassis name (an _E finds its own "_e" icon).
    s32 index;       // offset 0x1C
    // The saved paint index (VehicleColor trim when the record was set) into the truck's colors.
    s32 color;       // offset 0x20
    // The saved _E switch (0 or 1): which caricona.art picture goes behind the icon.
    u8 valid;        // offset 0x24
    // Only visible for an open cup with a saved time on this row. Draw returns before both pictures when clear.
    u8 visible;      // offset 0x25
    u8 pad26[2];
    // The paint, colors[color]; DrawCarIcon draws the overlay in it, dimmed (DimColor).
    u32 tint;        // offset 0x28
    gArtSet* art;         // offset 0x2C: "caricona.art", the frame
};

struct CarPickScreen {
    CarPickScreen(void);
    ~CarPickScreen(void);

    // The path whose cups and events are listed: lists[2], Mirror (tier 0's path has no Diamond).
    IPath* all;       // offset 0x0
    // The three career paths (GetCareerPath 0 to 2); a cup's records show if any has it open.
    IPath* lists[3];  // offset 0x4
    // Number of the cup shown.
    s32 cur;                  // offset 0x10
    // Car icon table, loaded once and given to every icon widget.
    CarIconTable* set;   // offset 0x14
    // Header entries for up to 6 cups; the menu shows the first 5 (the Mirror path has 5).
    CupNameSlot names[6];     // offset 0x18
    // Rows for up to 6 events of the cup; the menu shows the first 5 (no cup has more).
    EventRecordRow rows[6];   // offset 0xF0
    // Each row's truck icon; icons[5] is made but has no widget (no car_icon_6) and is never shown.
    CarIconWidget* icons[6];  // offset 0x300
};
}  // namespace

CarPickScreen* gCarPickScreen;

// Returns 1 when some career list has cup i open or ungated (gated: it needs a minimum tier; only Diamond), else 0.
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







// Sets the icon from the best time's saved choice (Statistic::GetChoice): truck, paint index and _E switch.
inline void CarIconWidget::SetChoice(StatChoice choice) {
    color = choice.color;
    valid = choice.extreme;
    VehicleInfo* v = GetVehicle(choice.vehicle);
    index = set->Find(v->chassis);
    tint = v->colors[color];
}

// Refills the screen for the cup shown: the cup names and states and, when the cup is open on any tier, per event its
// track, course and best time of tiers 0-2 (a tie goes to the higher tier) with the truck and paint it was set with.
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

// Shows each row's time in its tier's colour: times.lyt has three #event_time_<k+1>, the same but for colour (green,
// red, light blue), in groups k + 1, k + 11 and k + 21 for tiers 0, 1 and 2. A row with no time uses tier 0's.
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

// The dialog's open hook: hides cup i's icon (group 0x1A + i: cup_icon_<i+1>; for Diamond #cup_name_5 too) unless
// some tier has the cup open, and group 0x10 + i unless some tier has it open or ungated (AnyShown). Only 0x14 exists
// (Diamond's cup_select_5), and Diamond is gated on tiers 1-2 and absent on tier 0, so Diamond's name, icon and
// picture all show only once it is open; the other cups' pictures and names always show. Then colours the times.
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
// the rows of the first cup (Bronze); its destructor gives them back.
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

// Runs Best Times (see top): a cup's best event times and trucks, left/right to change cup. It loads the career
// eves when another mode's are loaded (the paths' event ids and record names are career ones), and puts those back.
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


// Draws the frame (caricona.art picture `valid`, 6 px wider and taller, at x - 3, y + 3), then the truck icon with its
// overlay in the saved paint, dimmed. Nothing for a row with no time.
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
