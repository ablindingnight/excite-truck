// Records for the current profile. Passing Basics 1 unlocks Records on the main menu (records.lyt).
// Choose Achievements for the trophy cabinet, Best Stunts for tricks or Best Times for race times.
// Press A at the Records prompt to open the event records box (ep_records.lyt) while choosing an
// Excite, Super Excite or Mirror event or a Challenge on the map. Back closes the box.
// The box shows the track and event names and the event's best time, its own record. Five rows below give score,
// grade, time and truck icon. Empty rows show dashes and no icon. Each record stores the driver's name but never
// displays it here. Rows rank by score, highest first, then by time. Shorter race times win in Excite Race (TIME).
// More time left wins in Gate, Ring and Crush (XTRA TIME). Crush uses its Time Bonus, zero on timeout.
// Rows: awards.cpp adds one when a one-player race (Excite Race or Challenge; not tutorials or Versus) runs to its end
//    with a score not 0 in the top 5. It saves the truck raced and its trim and _E switch as they are then (stats.cpp).
// Terms: _E = a truck's unlockable second version (Wolf_E; own icon); the garage stars a truck once its _E is open.
//    _E switch: Up/Down in the career garage, saved per truck; on, the _E races. Each truck keeps two paint indexes
//    (VehicleColor): trim, set by the career garage and Versus player 1 (mroll.cpp); body, by the Challenge garage.
//    Icon (recordicon.h): truck, trim paint, frame picture 0/1 = _E switch. So a career row matches its race (but
//    Mammoth_E, its own entry: frame 0); a Challenge row (plain truck, body paint) has trim and the career frame.
// Talks to: achview, frname, times, stats, eve, race, caricontable, driver, grades, locale, uidraw.
#include "game/mem.h"
#include "game/widgetwin.h"
#include "game/stats.h"
#include "game/achview.h"
#include "game/frname.h"
#include "game/times.h"

struct HighScore;
#include <string.h>
#include "game/common.h"
#include "game/recscreen.h"
#include "game/stattype.h"
#include "game/texture.h"
#include "game/uidraw.h"
#include "game/vehchoice.h"
#include "game/uiapi.h"
#include "game/grades.h"
#include "game/race.h"
#include "game/ident.h"
#include "game/valtable.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/caricontable.h"
#include "game/gamedb.h"
#include "game/highscore.h"
#include "game/menustate.h"
#include "game/keycode.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/statistic.h"
#include "game/eventtype.h"




s32 gRecordsMenuIndex = -1;


// Stores the records menu row on close, so the menu reopens on it after a submenu and on later visits.
void SaveRecordsMenuIndex(struct Window*) { gRecordsMenuIndex = UIGetMenuIndex(); }

// Restores the saved records menu row on open. The initial -1 leaves the default selection alone.
void RestoreRecordsMenuIndex(void) { UISetMenuIndex(gRecordsMenuIndex); }


// The Records menu (main menu result 16, popwarn.cpp): each pick runs its screen, then the menu shows again, on the
// row last left (gRecordsMenuIndex, never reset); Back ends it.
void HandleRecordsMenu(void) {
    MenuItem items[] = {
        MenuItem(RestoreRecordsMenuIndex),
        MenuItem(SaveRecordsMenuIndex),
        MenuItem("achievements", UIMAP_BUTTON, 0, 0, 0),
        MenuItem("tricks", UIMAP_BUTTON, 0, 1, 0),
        MenuItem("times", UIMAP_BUTTON, 0, 2, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"records.lyt", 0, 0, 0, 0};
    desc.items = items;
    int run = 1;
    while (run) {
        switch (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1)) {
        case 0:
            MenuDoAchievementsViewer();
            break;
        case 1:
            RunStuntRecordsScreen();
            break;
        case 2:
            RunTimeRecordsScreen();
            break;
        case -1:
        default:
            run = 0;
            break;
        }
    }
}





// The truck icon of a records row: a custom control (__vt__10RecordIcon) for ep_records.lyt's car_icon_1-5 widgets,
// five on ShowEventRecordsMenu's stack. frname.cpp includes its own copy.
#include "game/recordicon.h"

// One high score row: score, grade and time text.
struct ScoreRow {
    char score[20];     // offset 0x0
    const char* grade;  // offset 0x14
    char time[20];      // offset 0x18
};

// HighScore: game/highscore.h.



// Press A on the Excite Race event list or while choosing a Challenge event to see the current profile's
// records for that event and difficulty. The course, event and best time appear above five score rows.
// Each result shows the truck icon, grade and time. Excite Race shows race time and Challenge shows extra time.
// Dashes stand in for a missing best time or grade. Empty rows have no truck icon.
// Back closes the box and restores the previous screen's prompts.
void ShowEventRecordsMenu(int event, int difficulty) {
    CarIconTable::Acquire();
    CarIconTable* set = gCarIcons;
    ScoreRow rows[5];
    RecordIcon icons[5];
    for (int k = 0; k < sizeof(icons) / sizeof(icons[0]); k++) {
        icons[k].icons = set;
        icons[k].visible = 0;
    }
    // The top 5 high-score rows (score, grade, time and truck icon) for this event and tier; a missing row shows "-"
    // (its time Locale:EMPTY_TIME_STRING, a dash) and no icon.
    for (int i = 0; i < 5; i++) {
        SafeStrCopy(rows[i].score, "-", 20);
        rows[i].grade = "-";
        f32 time = -FLT_MAX;
        HighScore* hs = StatsGetHighScore(IdentGetCurrentSlot(), event, difficulty, i);
        if (hs) {
            FormatIntegerBuffer(rows[i].score, 20, hs->score);
            if (hs->grade != -1) {
                rows[i].grade = GetGradeDisplayName(hs->grade);
            }
            time = hs->time;
            icons[i].visible = 1;
            VehicleChoice c = StatsUnpackChoice(hs->choice);
            ConfigureRecordChoice(&icons[i], c);
        }
        FormatTime(rows[i].time, 20, 3, time);
    }
    // "track - event" (+ 1 skips the localized name's leading control byte), the time column's head (TIME for an Excite
    // event, else XTRA TIME) and the best time (Excite lowest, else highest: stats.cpp), then the modal dialog.
    EventInfo* e = GetEvent(event);
    const char* track;
    if (e->node->Has("track")) {
        track = GetTrackFriendlyName(e->node->GetValue("track"));
    } else {
        track = GetTrackFriendlyName(GetTrack(e->track)->name);
    }
    char location[1000];
    SafeSprintf(location, 1000, "%s - %s", track, e->node->GetValue("friendly_name") + 1);
    bool extra = GetEvent(event)->type != kEventExcite;
    const char* head = GetLocalizedString("Records:TIME");
    if (extra) {
        head = GetLocalizedString("Records:EXTRA_TIME");
    }
    char best[20];
    RealStatistic stat(IdentGetCurrentSlot(), kStatRaceTime, event, difficulty);
    if (stat.HasValue()) {
        FormatTime(best, 20, 3, stat.GetValue());
    } else {
        SafeStrCopy(best, GetLocalizedString("EventPath:NO_BEST_TIME"), 20);
    }
    MenuItem items[] = {
        CaptionItem("location", location, 0),
        CaptionItem("best_time", best, 0),
        CaptionItem("time_head", head, 0),
        CaptionItem("#score_1", rows[0].score, 0),
        CaptionItem("#grade_1", rows[0].grade, 0),
        CaptionItem("#time_1", rows[0].time, 0),
        MenuItem("car_icon_1", UIMAP_CONTROL, &icons[0], 0, 0),
        CaptionItem("#score_2", rows[1].score, 0),
        CaptionItem("#grade_2", rows[1].grade, 0),
        CaptionItem("#time_2", rows[1].time, 0),
        MenuItem("car_icon_2", UIMAP_CONTROL, &icons[1], 0, 0),
        CaptionItem("#score_3", rows[2].score, 0),
        CaptionItem("#grade_3", rows[2].grade, 0),
        CaptionItem("#time_3", rows[2].time, 0),
        MenuItem("car_icon_3", UIMAP_CONTROL, &icons[2], 0, 0),
        CaptionItem("#score_4", rows[3].score, 0),
        CaptionItem("#grade_4", rows[3].grade, 0),
        CaptionItem("#time_4", rows[3].time, 0),
        MenuItem("car_icon_4", UIMAP_CONTROL, &icons[3], 0, 0),
        CaptionItem("#score_5", rows[4].score, 0),
        CaptionItem("#grade_5", rows[4].grade, 0),
        CaptionItem("#time_5", rows[4].time, 0),
        MenuItem("car_icon_5", UIMAP_CONTROL, &icons[4], 0, 0),
        MenuItem(kKeyEscape, kUIDialogOk),  // the result is not read: Escape just closes
        sMenuEnd,
    };
    MenuDesc desc = {"ep_records.lyt", items, NULL, 0, 0};
    // Hides the calling screen's button prompts (group 31) while the box shows.
    Window* active = GetActiveWidgetWindow();
    if (active) {
        UIHideGroup(kUIGroupBehindPopup);
    }
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (active) {
        UIShowGroup(kUIGroupBehindPopup);
    }
    if (--gCarIconsRefCount == 0) {
        delete gCarIcons;
        gCarIcons = 0;
    }
}


// The row's truck icon: caricona.art picture `valid` (the saved _E switch, 0 or 1) 3 px left and 3 px down, 6 px
// wider and taller, then the icon, its overlay in the saved paint, dimmed (DrawCarIcon).
void RecordIcon::Draw(void) {
    if (!visible) {
        return;
    }
    f32 sx;
    f32 sy;
    CalculateScreenPosition(&sx, &sy, this->x, this->y);
    u32 c = valid;
    f32 fw = w;
    f32 fh = h;
    f32 shadowY = 3.0f + sy;
    DrawArtPictureRect(art, sx - 3.0f, shadowY, 0.0f, 6.0f + fw, 6.0f + fh, c, -1);
    CarIcon* e = &icons->icons[icon];
    c = color;
    DrawCarIcon(sx, sy, fw, fh, e, c);
}
