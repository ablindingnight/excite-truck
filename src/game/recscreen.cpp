// Records screen: the records menu ("records.lyt": "achievements", "tricks", "times") and one event's records
// ("ep_records.lyt"), with the car icon textures ("caricons0.tex", ...).
// Picks between achievements, tricks and times and opens the matching screen.
// Talks to: achview, frname, carpick, stats, locale, uidraw.
#include "game/mem.h"
#include "game/widgetwin.h"
#include "game/stats.h"
#include "game/achview.h"
#include "game/frname.h"
#include "game/carpick.h"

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


// Stores the records menu row on close so the menu can return to it after a submenu.
void SaveRecordsMenuIndex(struct Window*) { gRecordsMenuIndex = UIGetMenuIndex(); }

// Restores the saved records menu row on open. The initial -1 leaves the default selection alone.
void RestoreRecordsMenuIndex(void) { UISetMenuIndex(gRecordsMenuIndex); }


// Records menu: achievements, tricks or times until backed out.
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





// A car icon in a records row: a menu state (__vt__10RecordIcon). Constructed and destroyed inline as the stack array
// in the records screen.
#include "game/recordicon.h"

// One high score row: score, grade and time text.
struct ScoreRow {
    char score[20];     // offset 0x0
    const char* grade;  // offset 0x14
    char time[20];      // offset 0x18
};

// HighScore: game/highscore.h.



// The event records screen ("ep_records.lyt"): the five best scores of one event and difficulty with
// their grades, times and cars, the event's best time and its location.

void ShowEventRecordsMenu(int event, int difficulty) {
    CarIconTable::Acquire();
    CarIconTable* set = gCarIcons;
    ScoreRow rows[5];
    RecordIcon icons[5];
    for (int k = 0; k < sizeof(icons) / sizeof(icons[0]); k++) {
        icons[k].icons = set;
        icons[k].visible = 0;
    }
    // Load the top 5 high-score rows (score, grade, time, and vehicle icon) for this event and difficulty.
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
    // Format the track location header and event best-time string, then show the ep_records.lyt modal dialog.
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


// The chosen car icon in a frame, the overlay tinted with the player's colour.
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
